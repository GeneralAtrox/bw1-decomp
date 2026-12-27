"""Read the c2 register trace and replay the comparisons on the observed inputs."""

from collections import Counter, defaultdict
from dataclasses import dataclass, field
from itertools import groupby

REG = "- eax ecx edx ebx esp ebp esi edi".split()
ORDER = (1, 2, 3, 7, 8, 4, 6)


def signed(n):
    return (n + 2**31) % 2**32 - 2**31


def check(condition, what):
    if not condition:
        raise ValueError(f"trace disagrees with {what}")


def functions(log):
    name, rows = None, []
    for line in log.splitlines():
        if line.startswith("@F "):
            if name:
                yield name, rows
            name, rows = line[3:], []
        elif name and line.startswith("@"):
            tag, *args = line[1:].split()
            if tag in ("N", "S", "H"):
                n = dict(N=4, S=5, H=4)[tag]
                label = " ".join(args[n:])
                rows.append((tag, [int(x, 16) for x in args[:n]] + ["" if label == "(null)" else label]))
            else:
                rows.append((tag, [int(x, 16) for x in args]))
    if name:
        yield name, rows


def intervals(values):
    runs = []
    for _, run in groupby(enumerate(values), lambda pair: pair[1] - pair[0]):
        numbers = [n for i, n in run]
        runs.append(str(numbers[0]) if len(numbers) == 1 else f"{numbers[0]}..{numbers[-1]}")
    return ", ".join(runs) or "none"


@dataclass
class Recycling:
    # (hash key, descriptor creation order, initial range number, name)
    entries: list = field(default_factory=list)
    recipients: list = field(default_factory=list)

    def ids(self, symbol="", delta=0):
        # Insertion at the bucket head, then ascending bucket walk and LIFO free list.
        return [n for _, _, n in sorted(
            (-((key + (delta if symbol and symbol in name else 0)) % 64), seq, n)
            for key, seq, n, name in self.entries
        )]

    def window(self, symbol, count, first, second):
        matches = {name for _, _, _, name in self.entries if symbol in name}
        check(len(matches) == 1, "a unique discarded symbol")
        check(1 <= first <= len(self.recipients) and 1 <= second <= len(self.recipients), "recycle positions")
        result = []
        for i in range(64):
            ids = self.ids(symbol, i - count)
            if ids[first - 1] < ids[second - 1]:
                result.append(i)
        return intervals(result)


@dataclass
class Pick:
    number: int
    name: str
    priority: int
    tie: int
    weight: int
    reason: str
    terms: list
    blocked: dict
    definitions: list
    conflicts: list = field(default_factory=list)
    adjustments: list = field(default_factory=list)
    allowed: dict = field(default_factory=dict)
    result: str = "deferred"

    def select(self, n, reg, mask, *scores):
        check(n == self.number, "active live range")
        costs = Counter()
        for other, r, cost in self.adjustments:
            costs[r] += cost
        actual = dict(zip(sorted(ORDER), map(signed, scores)))
        check(all(signed(costs[r]) == actual[r] for r in ORDER), f"score updates for r{n}")
        self.allowed = {r: actual[r] for r in ORDER if mask & (1 << r)}
        winner = min(self.allowed, key=self.allowed.get, default=0)
        check(reg == winner, f"lowest eligible score for r{n}")
        self.result = REG[reg] if reg else "none"

    def want(self, r):
        if r not in self.allowed:
            causes = self.blocked.get(r, [])
            if causes:
                return "excluded by earlier colour(s) " + ", ".join(f"r{n}" for n in causes)
            return "not eligible at selection"
        winner = REG.index(self.result)
        cost = self.allowed[r] - self.allowed[winner] + (ORDER.index(r) > ORDER.index(winner))
        return f"needs {cost} lower score with other scores fixed"


def compare(n, p, tie, other, op, ot, inserted, deferred):
    if not other:
        return "only entry"
    if n in deferred or other in deferred:
        return f"retry list vs r{other}"
    if (p, tie) < (op, ot):
        return f"queue override vs r{other}"
    if p != op:
        return f"priority vs r{other} ({op})"
    if tie != ot:
        return f"definition sequence vs r{other} ({ot})"
    if inserted.get(n, 0) > inserted.get(other, 0):
        return f"equal keys, later insertion vs r{other}"
    return f"equal keys, queue order vs r{other}"


def descriptor(num, name):
    return f"{name or 'temp'}#{num:x}"


def density_order(groups):
    """Replay c2's unstable partition, including self-swaps and equal keys."""
    order, swaps = list(groups), []
    if not order:
        return order, swaps
    start = order[0]

    def swap(i, j):
        swaps.append((start + i, start + j))
        order[i], order[j] = order[j], order[i]

    stack = [(0, len(order) - 1)]
    while stack:
        lo, hi = stack.pop()
        if lo >= hi:
            continue
        swap(lo, (lo + hi) // 2)
        pivot = groups[order[lo]]
        last = lo
        for i in range(lo + 1, hi + 1):
            if groups[order[i]] > pivot:
                last += 1
                swap(last, i)
        swap(lo, last)
        stack.extend([(last + 1, hi), (lo, last - 1)])
    return order, swaps


class Trace:
    def __init__(self, rows):
        self.picks, self.actions, self.local = [], [], []
        self.slots, self.addresses, self.pairs = [], {}, []
        self.original, self.reuses = {}, []
        self.density, self.layout, self.aggregate = {}, [], {}
        self.splits = defaultdict(list)
        self.recycle = Recycling()
        self.read(rows)

    def read(self, rows):
        constants, names, bucket_order, free = {}, {}, [], []
        terms, blocks, inserted, deferred = defaultdict(list), {}, {}, set()
        totals, definitions, owners = Counter(), defaultdict(list), {}
        blocked = defaultdict(lambda: defaultdict(list))
        offset, group, count, last = {}, {}, Counter(), {}
        operands, bindings = {}, {}
        swaps, expected = [], []
        current = pending = source_pair = pair = None
        ref_index = 0
        for seq, (tag, a) in enumerate(rows, 1):
            if tag == "H":
                sym, bucket, kind, key, label = a
                check(key % 64 == bucket, "constant bucket")
                constants[sym] = key, seq, label
                names[sym] = label or (f"const({signed(key)})" if kind == 7 else f"address({key:x})")
            elif tag == "D":
                sym, n = a
                key, order, label = constants[sym]
                self.recycle.entries.append((key, order, n, label))
                bucket_order.append(n)
                pending = n
            elif tag == "FREED":
                free.append((a[0], pending))
                pending = None
            elif tag == "N":
                n, sym, kind, num, label = a
                if kind != 13:
                    names[sym] = descriptor(num, label)
                if free:
                    reused, original = free.pop()
                    check(reused == n, "LIFO reuse")
                    if original is not None:
                        self.recycle.recipients.append((n, names[sym]))
                    self.reuses.append(f"r{n} {owners.get(n, '?')} -> {names[sym]}")
                owners[n] = names[sym]
                definitions[n].clear()
                terms[n].clear()
                totals[n] = 0
                blocked.pop(n, None)
                inserted.pop(n, None)
                deferred.discard(n)
            elif tag == "T":
                definitions[a[0]].append(a[1])
            elif tag == "P":
                n, before, scale, tally, block = a
                if signed(before) != signed(totals[n]):
                    terms[n].clear()
                    totals[n] = 0
                blocks.setdefault(block, len(blocks) + 1)
                terms[n].append((blocks[block], scale, signed(tally)))
                totals[n] += scale * signed(tally)
            elif tag == "I":
                inserted[a[0]] = seq
                deferred.discard(a[0])
            elif tag == "Y":
                deferred.add(a[0])
            elif tag == "R":
                n, sym, p, tie, w, other, op, ot = a
                why = compare(n, signed(p), tie, other, signed(op), ot, inserted, deferred)
                current = Pick(n, names.get(sym, "?"), signed(p), tie, signed(w), why,
                               list(terms[n]), {r: list(ids) for r, ids in blocked[n].items()}, list(definitions[n]))
                self.picks.append(current)
                self.actions.append(current)
            elif tag == "J":
                current.conflicts.append(a[0])
            elif tag in ("A", "K"):
                other, r, amount = a
                current.adjustments.append((other, r, signed(amount) * (100 if tag == "K" else 1)))
            elif tag == "C":
                current.select(*a)
            elif tag == "LOST":
                n, r, other = a
                blocked[n][r].append(other)
            elif tag in ("X", "Z", "W"):
                n = a[0]
                if tag == "X":
                    _, sym, p, w = a
                    self.actions.append(f"remove r{n} {names.get(sym, '?')} p={signed(p)} w={signed(w)}")
                elif tag == "W":
                    self.splits[a[1]].append(n)
                    self.actions.append(f"split r{n} {names.get(a[1], '?')}")
                else:
                    current.result = "no colour, split"
            elif tag == "L":
                reg, temp, via, cursor = a
                path = {0x1073CA49: "round robin", 0x1073CAF8: "preference", 0x1073CC6C: "fallback/evict",
                        0x1073CC19: "fallback"}.get(via, f"via {via:#x}")
                next_reg = (cursor - 0x107ADFF4) // 4 + 1
                turn = REG[next_reg] if 1 <= next_reg <= 3 else "?"
                self.local.append(f"{REG[reg]} ({path}, next {turn})")
            elif tag == "M":
                sym, inc = a
                count[sym] += inc
                ref_index += 1
                last[sym] = ref_index
            elif tag == "S":
                sym, num, size, refs, original, name = a
                check(count[sym] == refs, f"reference count for #{num:x}")
                self.slots.append((size, -refs, last[sym], descriptor(num, name), sym))
                self.original[sym] = signed(original)
            elif tag == "O":
                offset[a[0]] = signed(a[1])
            elif tag == "G":
                group[a[0]] = a[1]
            elif tag == "RESET":
                group.clear()
            elif tag == "Q":
                index, size, refs = a
                self.aggregate[index] = size, refs
                numerator = signed(refs * 1000)
                self.density[index] = (abs(numerator) // size) * (-1 if numerator < 0 else 1)
            elif tag == "SORT":
                self.layout, expected = density_order(self.density)
            elif tag == "SWAP":
                swaps.append(tuple(a))
            elif tag == "SRC":
                source_pair = a
            elif tag == "PAIR":
                disp, b, i, scale = a
                site = source_pair[0] if source_pair and source_pair[1:] == [b, i] else None
                pair = disp, b, i, scale, site
                source_pair = None
            elif tag == "E" and a[4] == 0x1072B845 and pair:
                disp, b, i, scale, site = pair
                if a[1:4] == [disp, b, i]:
                    self.pairs.append((disp, scale, site))
                pair = None
            elif tag == "U":
                address, disp, base, index, b, i = a
                operands[address] = disp, b, i
            elif tag == "V":
                bindings[a[0]] = a[1]
            elif tag == "B":
                address, disp, base, index, b, i, scale = a
                ids = ()
                if operands.get(address) == (disp, b, i):
                    ids = bindings.get(b), bindings.get(i)
                self.addresses[address, disp, base, index, scale & 15] = ids

        ids = self.recycle.ids()
        check(ids == bucket_order[::-1], "bucket traversal")
        check([n for n, _ in self.recycle.recipients] == ids[:len(self.recycle.recipients)], "recycled numbers")
        check(self.slots == sorted(self.slots, key=lambda s: s[:3]), "stack order")
        if self.density or swaps:
            check(swaps == expected, "frame group quicksort")
        self.offset, self.group = offset, group
