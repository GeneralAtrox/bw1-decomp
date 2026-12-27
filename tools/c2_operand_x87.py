"""Connect final recursive weights to /FAc lines and x87 arithmetic in COFF."""

import re
from collections import defaultdict
from dataclasses import dataclass
from itertools import permutations

import msvc_probe as mp
from c2_operand_stack import Stack, Value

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
    values: tuple

    def resolve(self, other):
        # Match a common producer across addresses. Also distinguish
        # different producers when both sides reused the same address.
        for side, value in zip(("left", "right"), self.values):
            if not value.source:
                continue
            for peer in other.values:
                common = peer.source == value.source and (peer.stores or value.stores)
                reused = value.stores and peer.stores and value.text == peer.text
                if common or reused:
                    setattr(self, side, value.source)
                    break

    def inputs(self):
        return tuple(value.text for value in self.values)

    def display(self):
        sign = "+" if self.op == ADD else "*"
        return f"+{self.addr:#x} {self.values[0].describe()} {sign} {self.values[1].describe()}"

    def key(self):
        return tuple(sorted((self.left, self.right)))


def data_refs(path, name, size):
    """Recover DIR32 data and REL32 call identities erased by msvc_probe.functions."""
    coff = mp.Coff.read(path)
    sym = next(s for s in coff.symbols.values() if s.name == name and s.section > 0)
    refs = {}
    for r in coff.section(sym.section).relocations:
        at = r.offset - sym.value
        if r.type == 20 and 0 <= at < size:
            refs[at] = coff.symbols[r.symbol_index].name
        if r.type == 6 and 0 <= at < size:
            addend = int.from_bytes(coff.bytes(sym.section, r.offset, r.width), "little", signed=True)
            refs[at] = coff.symbols[r.symbol_index].name + (f"{addend:+#x}" if addend else "")
    return refs


def arithmetic(code, lines, refs):
    """Track loads and stack copies, including fxch and the implicit pop of faddp."""
    try:
        import capstone
    except ImportError:
        raise RuntimeError("--explain needs capstone (pip install capstone)")
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    decoder.detail = True
    advances = {}
    stack = []
    result = []
    memory = Stack(refs)
    instructions = list(decoder.disasm(code, 0))
    targets = {ins.operands[0].imm for ins in instructions if ins.mnemonic.startswith(("j", "loop"))
               and ins.operands and ins.operands[0].type == capstone.CS_OP_IMM}
    for ins in instructions:
        if ins.address in targets:
            memory.clear()
            stack.clear()
            advances.clear()
        op = ins.mnemonic
        if not op.startswith("f"):
            memory.integer(ins, capstone)
            if op.startswith(("j", "loop", "ret", "call")):
                stack.clear()
            # A scheduled pointer increment can fall on either side of a load.
            # Normalize simple [reg+disp] uses within one straight-line block.
            if op.startswith(("j", "call", "ret")):
                advances.clear()
            elif (op in ("add", "sub") and len(ins.operands) == 2
                  and ins.operands[0].type == capstone.CS_OP_REG and ins.operands[1].type == capstone.CS_OP_IMM
                  and ins.reg_name(ins.operands[0].reg) not in ("esp", "ebp")):
                reg = ins.operands[0].reg
                advances[reg] = advances.get(reg, 0) + ins.operands[1].imm * (1 if op == "add" else -1)
            else:
                for reg in ins.regs_access()[1]:
                    advances.pop(reg, None)
            continue
        stack.extend([Value("?")] * (8 - len(stack)))
        arg = ins.op_str.split("ptr ")[-1].replace(" ", "")
        if ins.operands and ins.operands[-1].type == capstone.CS_OP_MEM:
            mem = ins.operands[-1].mem
            ref = refs.get(ins.address + ins.disp_offset)
            if ref:
                arg = f"[{ref}]" if arg == "[0]" else f"{ref}{arg}"
            elif mem.base and not mem.index:
                disp = mem.disp + advances.get(mem.base, 0)
                sign = f"{disp:+#x}" if disp else ""
                arg = f"[{ins.reg_name(mem.base)}{sign}]"
        reg = re.search(r"st\((\d)\)", arg)
        idx = int(reg[1]) if reg else 0
        value = stack[idx] if reg else Value(arg or op)
        if ins.operands and ins.operands[-1].type == capstone.CS_OP_MEM:
            value = memory.read(ins, ins.operands[-1], arg)
        if op in ("fld", "fild", "fld1", "fldz"):
            if op == "fild" and value.source:
                value = Value(value.text, f"fild({value.source})", value.stores)
            if op in ("fldz", "fld1"):
                value = Value(op, op)
            stack.insert(0, value)
        elif op == "fxch":
            stack[0], stack[idx] = stack[idx], stack[0]
        elif op.startswith(("fst", "fist")):
            if reg:
                stack[idx] = stack[0]
            elif ins.operands and ins.operands[0].type == capstone.CS_OP_MEM:
                place = memory.location(ins, ins.operands[0])
                memory.write(place, ins.address, stack[0] if op in ("fst", "fstp") else None)
                if op == "fst":
                    stack[0] = memory.read(ins, ins.operands[0], arg)
        elif op.startswith(("fadd", "fmul")):
            kind = ADD if op.startswith("fadd") else MUL
            left, right = stack[0], value
            writes_other = op.endswith("p") or (ins.op_str.startswith("st(") and "," in ins.op_str)
            if writes_other:
                left, right = right, left
            result.append(Step(ins.address, kind, lines.get(ins.address), left.text, right.text, (left, right)))
            dest = idx if writes_other else 0
            stack[dest] = memory.result("sum" if kind == ADD else "product")
        elif op.startswith(("fsin", "fcos", "fsqrt", "fdiv", "fsub", "fchs")):
            writes_other = op.endswith("p") or (ins.op_str.startswith("st(") and "," in ins.op_str)
            stack[idx if writes_other else 0] = memory.result(op[:4])
        elif op.startswith(("fcom", "fucom")):
            pass
        elif op not in ("fnstsw", "fnstcw", "fldcw", "fwait"):
            # Unsupported x87 transformations must not pass a stale
            # producer through to the next spill.
            stack.clear()
            continue
        if op.endswith("p"):
            stack.pop(0)
            if op.endswith("pp"):
                stack.pop(0)
    return result


def align(trace, obj, target, listing):
    """Pair arithmetic by ordinal only when both operation sequences agree."""
    lines = line_table(listing, trace.name)
    ours, theirs = [], []
    for path, steps in ((obj, ours), (target, theirs)):
        funcs = mp.functions(path)
        if trace.name not in funcs:
            raise ValueError(f"{trace.name} missing from {path}")
        code = funcs[trace.name][0]
        steps.extend(arithmetic(code, lines, data_refs(path, trace.name, len(code))))
    if not ours or [s.op for s in ours] != [s.op for s in theirs]:
        raise ValueError("x87 add/multiply streams differ or are empty, cannot assume an operand permutation")
    grouped = defaultdict(list)
    for a, b in zip(ours, theirs):
        a.resolve(b)
        b.resolve(a)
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
    moved: bool = False

    @property
    def changed(self):
        return self.wanted != tuple(range(len(self.node.operands)))

    def accepts(self, order):
        return self.wanted == order or self.note == "memory operand fixed"

    def label(self):
        return f"n{self.node.index} line {self.node.line} target +{self.steps[0][1].addr:#x}"

    def describe(self):
        def term(a):
            if a.symbol and not a.definition and a.kind == 2 and a.descriptor != 3 and a.base != 3:
                return f"hash({a.label()}={a.symbol.number:#x})"
            if a.symbol and not a.definition:
                return f"{a.label()}(slot {a.symbol.number:#x})"
            return a.label()

        args = [self.node.operands[i] for i in self.wanted]
        simple = all(a.kind == 2 and a.symbol and not a.definition and a.descriptor != 3
                     and a.base != 3 and a.symbol.number < 2048 for a in args)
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
        row.moved = n.index in products and products[n.index] is not b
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
