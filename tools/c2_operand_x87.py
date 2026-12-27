"""Connect final recursive weights to /FAc lines and x87 arithmetic in COFF."""

import re
from collections import defaultdict
from dataclasses import dataclass
from itertools import permutations

import msvc_probe as mp

ADD, MUL = 0x16D, 0x16F


def line_table(listing, name):
    result = {}
    active = False
    line = 0
    for row in listing.splitlines():
        if re.match(r"\S+\s+PROC\b", row):
            active = row.split()[0] == name
        elif active and re.match(r"\S+\s+ENDP\b", row):
            break
        elif active:
            if m := re.match(r"; Line (\d+)", row):
                line = int(m[1])
            elif m := re.match(r"\s+([0-9a-fA-F]{5,8})\s", row):
                result[int(m[1], 16)] = line
    if not result:
        raise ValueError(f"no listing for {name}")
    return result


@dataclass
class Step:
    addr: int
    op: int
    line: int
    left: str
    right: str
    raw: str

    def key(self):
        return tuple(sorted((self.left, self.right)))


def arithmetic(code, lines):
    """Track loads and stack copies, including fxch and the implicit pop of faddp."""
    try:
        import capstone
    except ImportError:
        raise RuntimeError("--explain needs capstone (pip install capstone)")
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    stack = []
    result = []
    previous = ""
    for ins in decoder.disasm(code, 0):
        op = ins.mnemonic
        if not op.startswith("f"):
            continue
        stack.extend(["?"] * (8 - len(stack)))
        arg = ins.op_str.split("ptr ")[-1].replace(" ", "")
        reg = re.search(r"st\((\d)\)", arg)
        idx = int(reg[1]) if reg else 0
        value = stack[idx] if reg else arg
        if op in ("fld", "fild", "fld1", "fldz"):
            stack.insert(0, value or op)
        elif op == "fxch":
            stack[0], stack[idx] = stack[idx], stack[0]
        elif op.startswith(("fst", "fist")):
            if reg:
                stack[idx] = stack[0]
            elif op == "fst":
                stack[0] = value
        elif op.startswith(("fadd", "fmul")):
            kind = ADD if op.startswith("fadd") else MUL
            left, right = stack[0], value
            if op.endswith("p"):
                left, right = right, left
            result.append(Step(ins.address, kind, lines.get(ins.address), left, right, previous + " " + op + arg))
            stack[idx if op.endswith("p") else 0] = "+" if kind == ADD else "*"
        elif op.startswith(("fsin", "fcos", "fsqrt", "fdiv", "fsub", "fchs")):
            stack[0] = op[:4]
        if op.endswith("p"):
            stack.pop(0)
        previous = op + arg
    return result


def align(trace, obj, target, listing):
    """Pair arithmetic by ordinal only when both operation sequences agree."""
    lines = line_table(listing, trace.name)
    ours, theirs = [], []
    for path, steps in ((obj, ours), (target, theirs)):
        funcs = mp.functions(path)
        if trace.name not in funcs:
            raise ValueError(f"{trace.name} missing from {path}")
        steps.extend(arithmetic(funcs[trace.name][0], lines))
    if not ours or [s.op for s in ours] != [s.op for s in theirs]:
        raise ValueError("x87 add/multiply streams differ or are empty, cannot assume an operand permutation")
    grouped = defaultdict(list)
    for a, b in zip(ours, theirs):
        grouped[a.op].append((a, b))
    candidates = defaultdict(list)
    for n in trace.sorted_nodes():
        if trace.late_start is not None and n.index <= trace.late_start:
            continue
        if n.recursive and n.dtype in (0x4004, 0x4008) and n.op in (ADD, MUL):
            candidates[n.op].append(n)
    # Earlier walks revisit the trees. After optimizer allocation starts,
    # match the recursive walks in order within each opcode. Scheduling can
    # move instructions across /FA line markers. Without a pool 5 marker,
    # a suffix of the walks is all that can be inferred.
    if trace.late_start is not None:
        for op in (ADD, MUL):
            expected = sum(len(n.operands) - 1 for n in candidates[op])
            if expected != len(grouped[op]):
                raise ValueError(f"late walk has {expected} operations for {op:#x}, "
                                 f"object has {len(grouped[op])}. Cannot map reliably")
    matched, unknown = {}, []
    for key, pairs in grouped.items():
        end = len(pairs)
        for n in reversed(candidates[key]):
            start = end - len(n.operands) + 1
            if start < 0 or start == end:
                break
            matched[n.index] = pairs[start:end]
            end = start
            if not end:
                break
        unknown.extend(pairs[:end])
    return matched, unknown


@dataclass
class Row:
    node: object
    steps: list
    wanted: tuple
    note: str = ""

    @property
    def changed(self):
        return self.wanted != tuple(range(len(self.node.operands)))

    def accepts(self, order):
        return self.wanted == order or self.note == "memory operand fixed"

    def label(self):
        return f"n{self.node.index} line {self.node.line} target +{self.steps[0][1].addr:#x}"

    def describe(self):
        def term(a):
            if a.symbol and not a.definition and a.kind == 2 and a.descriptor != 3:
                return f"hash({a.label()}={a.symbol.number:#x})"
            if a.symbol and not a.definition:
                return f"{a.label()}(slot {a.symbol.number:#x})"
            return a.label()

        args = [self.node.operands[i] for i in self.wanted]
        simple = all(a.kind == 2 and a.symbol and not a.definition and a.descriptor != 3
                     and a.symbol.number < 2048 for a in args)
        if simple:
            terms = [f"num({a.label()})" for a in args]
            values = [hex(a.symbol.number) for a in args]
        else:
            terms = [term(a) for a in args]
            values = [f"{a.weight:#010x}" for a in args]
        need = terms[0]
        for i in range(1, len(args)):
            stable = self.node.before.index(args[i - 1].addr) < self.node.before.index(args[i].addr)
            need += (" >= " if stable else " > ") + terms[i]
        if self.note == "memory operand fixed":
            need = self.note
        return f"{self.label()}  {need}  (now {', '.join(values)})"


def permutation(ours, target):
    """Find a unique permutation of products. Allow one address change if the
    other factor identifies the term. Keep such inferences visible to callers."""
    if ours == target:
        return tuple(range(len(ours))), ""
    if len(ours) > 6:
        return None, "large permutation"
    options = []
    for order in permutations(range(len(ours))):
        scores = [2 if ours[i] == key else int(bool(set(ours[i]) & set(key))) for i, key in zip(order, target)]
        if min(scores):
            options.append((sum(scores), order))
    options.sort(reverse=True)
    if not options or len(options) > 1 and options[0][0] == options[1][0]:
        return None, "no unique permutation"
    score, order = options[0]
    return order, "" if score == 2 * len(ours) else "inferred from one factor"


def constraints(trace, obj, target, listing):
    matched, unmapped = align(trace, obj, target, listing)
    issues = [f"unmapped +{t.addr:#x}" for _, t in unmapped]
    if trace.late_start is None:
        issues.append("no optimizer pool marker, mapping inferred from the suffix only")
    rows, products = [], {}
    for i in sorted(matched):
        n = trace.nodes[i - 1]
        steps = matched[i]
        args = n.operands
        identity = tuple(range(len(args)))
        if n.op == ADD and all(a.definition and a.definition.op == MUL and a.definition.index in matched
                               and len(matched[a.definition.index]) == 1 for a in args):
            children = [a.definition.index for a in args]
            pairs = [matched[k][0] for k in children]
            order, note = permutation([s.key() for s, _ in pairs], [t.key() for _, t in pairs])
            if order is None or note:
                issues.append(f"n{i} +{steps[0][1].addr:#x} {note}")
            if order is not None:
                for j, k in enumerate(order):
                    products[children[k]] = pairs[j][1]
                rows.append(Row(n, steps, order))
            continue
        rows.append(Row(n, steps, identity))

    for row in rows:
        n = row.node
        if n.op == ADD and all(a.definition and a.definition.index in products for a in n.operands):
            continue
        if len(row.steps) != 1:
            for s, t in row.steps:
                if (s.left, s.right) != (t.left, t.right):
                    issues.append(f"n{n.index} +{t.addr:#x} changed input {s.right} -> {t.right}")
            continue
        a, b = row.steps[0]
        b = products.get(n.index, b)
        row.steps = [(a, b)]
        fixed = sum(x.kind in (5, 6) for x in n.operands) == 1
        if fixed:
            row.note = "memory operand fixed"
        if (a.left, a.right) == (b.left, b.right):
            continue
        if a.key() == b.key() and not fixed:
            row.wanted = (1, 0)
        else:
            if (not fixed and n.index in products and (a.left == b.right or a.right == b.left)
                    and a.left != b.left and a.right != b.right):
                row.wanted = (1, 0)
            issues.append(f"{row.label()} input or lowering differs {a.left} {a.right} -> {b.left} {b.right}")
    return rows, issues
