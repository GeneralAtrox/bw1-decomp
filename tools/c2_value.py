"""Read MSVC 6.5 propagation decisions and aggregate frame lifetimes."""

from bisect import bisect_right
from collections import defaultdict
from dataclasses import dataclass, field

from c2_regalloc import check, signed


def span(offset, size):
    return f"[{offset:#x},{offset + size:#x})"


@dataclass
class Lookup:
    line: int
    op: int
    operand: int
    number: int
    root: int
    offset: int
    size: int
    candidates: list = field(default_factory=list)
    path: dict = field(default_factory=dict)
    invalidated: dict = field(default_factory=dict)
    forwarded: bool = False

    def cover(self, number, offset, size, copy, definition):
        start = signed(offset)
        check(start <= self.offset and self.offset + self.size <= start + size, "covering interval")
        self.candidates.append((number, start, size, copy, definition))

    def finish(self, result):
        self.forwarded = bool(result)
        check(self.forwarded == ("ACCEPT" in self.path), "copy lookup return")
        if "AVAILABLE" in self.path:
            check(self.path["AVAILABLE"][0] == self.candidates[-1][3], "selected copy")
        if self.forwarded:
            check("AVAILABLE" in self.path, "forwarding without an available copy")
        if "VIEW" in self.path:
            source = self.path["AVAILABLE"][4]
            delta = self.offset - self.candidates[-1][1]
            check(signed(self.path["VIEW"][2]) == signed(source) + delta, "replacement field offset")

    def reason(self, label):
        path = self.path
        if "SCAN" not in path:
            guard, flags = path["GUARD"]
            if guard:
                return "operand excluded by 10702f99"
            if self.operand & 0x800:
                return "operand flag +9 bit 3"
            return f"instruction class {flags >> 24:#x} excluded"
        if "AVAILABLE" not in path:
            if not self.candidates:
                return "no covering copy"
            notes = [f"#{n:x} cleared by {why}" for n, why in self.invalidated.items()]
            return ", ".join(["no available covering copy", *notes])
        copy, rhs, number, root, offset = path["AVAILABLE"]
        src = label(root, number, signed(offset)) if (rhs & 255) in (1, 2) else f"kind {rhs & 255}"
        reason = f"copy #{copy:x} from {src}"
        if self.forwarded:
            if "VIEW" in path:
                n, r, off = path["VIEW"]
                replacement = label(r, n, signed(off))
                if replacement != src:
                    reason += " -> " + replacement
            return reason + (" (compatible type)" if "COMPAT" in path else " (copy shortcut)")
        if "SAFE" not in path:
            why = "source excluded by 10702f99"
        elif "TEMP" in path and self.op != 0x17D:
            why = "kind-3 source, no 0x15d definition on load, consumer != 0x17d"
        elif "TEMP" in path and "TYPE" not in path and "COMPAT" not in path:
            why = "kind-3 source, no equal operand on 0x17d"
        elif "K7" in path and path["K7"][0] & 255 != 7:
            why = "kind-7 source requires kind-7 destination"
        elif "TYPE" in path and "COMPAT" not in path:
            a, b = path["TYPE"]
            why = f"incompatible types {a & 65535:#x} -> {b & 65535:#x}"
        elif "RESTRICT" in path and "COPY" not in path:
            why = "10748e99 rejects restricted operand"
        elif "INDIRECT" in path and "COMPAT" not in path:
            why = "indirect source requires compatible aggregate"
        else:
            why = "unresolved guard after " + next(reversed(path))
        return reason + ", " + why


@dataclass
class Home:
    number: int
    size: int
    refs: int = 0
    uses: list = field(default_factory=list)
    attempts: dict = field(default_factory=dict)
    group: int = None
    offset: int = None

    def explain(self):
        if not self.refs:
            return "removed from frame (no surviving frame reference)"
        parts = [f"kept, {self.refs} refs"]
        if self.group is not None:
            parts.append(f"group {self.group}")
        if self.offset is not None:
            parts.append(f"offset {self.offset:+#x}")
        for group, guard in self.attempts.items():
            if group != self.group:
                parts.append(f"g{group} rejected ({guard})")
        return ", ".join(parts)


class Trace:
    def __init__(self, name, starts, lines):
        self.name = name
        self.starts, self.lines = starts, lines
        self.base = None
        self.names = {}
        self.lookups = []
        self.current = None
        self.homes = {}
        self.uses = defaultdict(list)
        self.second = None
        self.overlap = None
        self.kills = {}

    def source(self, index):
        if self.base is None or not (index & 65535):
            return 0
        index = self.base + (index & 65535)
        i = bisect_right(self.starts, index) - 1
        return self.lines[i] + index - self.starts[i] if i >= 0 else 0

    def label(self, root, number, offset=0):
        name = self.names.get(root, "")
        disp = f"{offset:+#x}" if offset else ""
        if home := self.homes.get(root):
            if number != home.number:
                base = name or f"local#{home.number:x}"
                return f"{base}{disp} (view #{number:x})"
            name = name or "local"
        return f"{name}{disp}#{number:x}"

    def event(self, tag, args):
        if tag == "B" and self.base is None:
            self.base = args[0]
        elif tag == "USE":
            line, op, operand, n, root, off, size = args
            check(self.current is None, "nested copy lookup")
            self.current = Lookup(self.source(line), op, operand, n, root, signed(off), size)
        elif tag == "R":
            # Non-memory operands return without ever starting a lookup.
            if self.current:
                self.current.finish(args[0])
                self.lookups.append(self.current)
                self.current = None
            else:
                check(not args[0], "untracked forwarding")
        elif self.current:
            if tag == "C":
                self.current.cover(*args)
                copy = args[3]
                root, why = self.kills.get(copy, (None, ""))
                if root == self.current.root:
                    self.current.invalidated[copy] = why
            else:
                self.current.path[tag] = args
        elif tag == "BLOCK":
            self.kills.clear()
        elif tag == "OVERLAP":
            self.overlap = args
        elif tag == "KILL":
            first, bits, caller = args
            if self.overlap and caller in (0x10751001, 0x1070A42C):
                root, off, size, view, start, width, _ = self.overlap
                why = f"write {span(signed(off), size)} overlaps #{view:x}{span(signed(start), width)}"
                for bit in range(32):
                    if bits & (1 << bit):
                        self.kills[first + bit] = (root, why)
        elif tag == "LOCAL":
            root, number, size = args
            self.homes[root] = Home(number, size)
        elif tag in ("READ", "WRITE"):
            root, line, op = args
            self.uses[root].append((tag, self.source(line), op))
        elif tag == "HOME":
            root, number, size, refs, dtype = args
            if root in self.homes or (dtype & 0xF000) == 0x5000:
                home = self.homes.setdefault(root, Home(number, size))
                check((home.number, home.size) == (number, size), "frame descriptor identity")
                home.refs = refs
                home.uses = self.uses[root]
        elif tag == "CONFLICT":
            check(self.second is not None, "frame intersection outside second probe")
            root, group = self.second
            if root in self.homes:
                self.homes[root].attempts[group] = f"interference with #{args[0]:x}"
        elif tag == "RESET":
            for home in self.homes.values():
                home.attempts.clear()
                home.group = None
        elif tag in ("TRY", "SECOND", "GROUP", "O") and args[0] in self.homes:
            home = self.homes[args[0]]
            group = args[1]
            if tag == "TRY":
                limit = 2 * args[2]
                home.attempts[group] = f"size > {limit}" if home.size > limit else "group excludes home"
            elif tag == "SECOND":
                check(group in home.attempts, "missing first frame probe")
                home.attempts[group] = "home excludes group member"
            elif tag == "GROUP":
                home.group = group
            else:
                home.offset = signed(group)
        self.second = args if tag == "SECOND" else None
        if tag not in ("OVERLAP", "KILL"):
            self.overlap = None


def parse(log):
    starts, lines = [], []
    trace = None
    for row in log.splitlines():
        if not row.startswith("@"):
            continue
        tag, _, fields = row[1:].partition(" ")
        if tag == "L":
            start, line = (int(x, 16) for x in fields.split())
            starts.append(start)
            lines.append(line)
        elif tag == "F":
            if trace:
                check(trace.current is None, "incomplete lookup")
                yield trace
            trace = Trace(fields, starts, lines)
        elif trace and tag == "N":
            ptr, _, name = fields.partition(" ")
            trace.names[int(ptr, 16)] = name
        elif trace:
            trace.event(tag, [int(x, 16) for x in fields.split()])
    if trace:
        check(trace.current is None, "incomplete lookup")
        yield trace
