"""Read the c2 operand log into per-function snapshots. Node addresses are reused."""

from bisect import bisect_right
from dataclasses import dataclass, field
from importlib import import_module

demangle = import_module("c2-inline-log").demangle

# Allocator jump table at 0x10702810, indexed by descriptor kind - 3.
POOL = {3: 3, 4: 1, 5: 1, 6: 3, 7: 2, 8: 2, 9: 4, 10: 4, 11: 4, 15: 5}


@dataclass
class Symbol:
    index: int
    number: int
    kind: int
    owner: str
    line: int
    previous: object = None
    name: str = ""

    @property
    def pool(self):
        return POOL[self.kind]

    def label(self):
        return f"{self.name or 'temp'}#{self.index}"

    def describe(self):
        origin = f"reused {self.previous.label()}" if self.previous else "fresh"
        return f"{self.label()}={self.number:#x} {origin} {self.owner}:{self.line or '?'}"


@dataclass
class Operand:
    addr: int
    op: int
    kind: int
    weight: int
    symbol: Symbol
    definition: object
    offset: int
    base: int
    descriptor: int

    def label(self):
        name = self.symbol.label() if self.symbol else f"k{self.kind}"
        if self.definition:
            name = f"n{self.definition.index}"
        if self.kind in (5, 6):
            name = f"[{name}{self.offset:+}]"
        return name


@dataclass
class Node:
    index: int
    op: int
    kind: int
    weight: int
    line: int
    result: Symbol
    operands: list
    before: list
    dtype: int
    recursive: bool

    def describe(self):
        terms = " ".join(f"{a.label()}({split(a.weight)})" for a in self.operands)
        return f"n{self.index} line {self.line} op={self.op:#x} {split(self.weight)} <- {terms}"


def split(w):
    return f"h{w >> 24}/s{w >> 16 & 255}/{w & 65535:#06x}"


@dataclass
class Trace:
    name: str
    events: list = field(default_factory=list)
    symbols: list = field(default_factory=list)
    nodes: list = field(default_factory=list)
    sites: dict = field(default_factory=dict)
    late_start: int = None

    def sorted_nodes(self):
        return [node for node in self.nodes if node.before]


def parse(log):
    starts, lines = [0], [0]

    def source(i):
        j = bisect_right(starts, i) - 1
        return lines[j] + i - starts[j] if j else 0

    trace = None
    for line in log.splitlines():
        if not line.startswith("@"):
            continue
        tag, *args = line.split()
        if tag == "@L":
            starts.append(hexint(args[0]))
            lines.append(hexint(args[1]))
        elif tag == "@F":
            if trace:
                yield trace
            trace = Trace(args[0])
            base_index = None
            live, released, definitions, sorts = {}, {}, {}, {}
            owner = demangle(trace.name)
        elif not trace:
            continue
        elif tag == "@B":
            if base_index is None:
                base_index = hexint(args[0])
        elif tag == "@I":
            _, lineno, name = args
            owner = f"{demangle(name)}@{source(hexint(lineno))}"
            trace.sites[len(trace.symbols) + 1] = owner
            trace.events.append(("inline", owner))
        elif tag == "@E":
            owner = "optimizer"
        elif tag == "@C":
            number, _ = map(hexint, args)
            trace.events.append(("chunk", number))
        elif tag == "@K":
            kind, _, src = map(hexint, args)
        elif tag == "@A":
            addr, number = map(hexint, args)
            if kind == 15 and trace.late_start is None:
                trace.late_start = len(trace.nodes)
            sym = Symbol(len(trace.symbols) + 1, number, kind, owner,
                         source(src) if base_index is not None else 0, released.pop(addr, None))
            trace.symbols.append(sym)
            live[addr] = sym
            trace.events.append(("create", sym))
        elif tag == "@N":
            live[hexint(args[0])].name = args[1]
        elif tag == "@R":
            addr = hexint(args[0])
            released[addr] = live.pop(addr)
            trace.events.append(("release", released[addr]))
        elif tag == "@S":
            sorts[hexint(args[0])] = list(map(hexint, args[1:]))
        elif tag == "@W":
            addr, op, kind, weight, lineno, out = map(hexint, args[:6])
            operands = []
            for entry in args[6:]:
                ptr, opcode, k, w, desc, ref, offset, base = map(hexint, entry.split("/"))
                descriptor, k = divmod(k, 256)
                definition = definitions.get(ptr if k >= 12 else ref) if w else None
                operands.append(Operand(ptr, opcode, k, w, live.get(desc), definition, offset, base, descriptor))
            before = sorts.pop(addr, [])
            # A shallow re-sort can leave an address that is later
            # recycled for an unrelated noncommutative instruction.
            if op not in (0x16d, 0x16f, 0x172, 0x173, 0x174, 0x17e, 0x17f):
                before = []
            node = Node(len(trace.nodes) + 1, op, kind & 255, weight, source((base_index or 0) + lineno),
                        live.get(out), operands, before, kind >> 8 & 65535, bool(kind >> 24))
            definitions[addr] = node
            trace.nodes.append(node)
    if trace:
        yield trace


def hexint(text):
    return int(text, 16)


def show(trace):
    print("Timeline")
    for tag, data in trace.events:
        if tag == "chunk":
            print(f"  chunk {data:#x}..{data + 31:#x}")
        elif tag == "create":
            print(f"  + pool {data.pool} k{data.kind} {data.describe()}")
        elif tag == "release":
            print(f"  - {data.label()}={data.number:#x}")
        else:
            print(f"  inline {data}")
    print("Commutative nodes in pass order (height/size/hash)")
    # A sorted input may be a noncommutative definition. Include its
    # dependencies so every nINDEX can be followed to the symbol timeline.
    needed = set()
    for node in reversed(trace.nodes):
        if node.before or node.index in needed:
            needed.add(node.index)
            needed.update(a.definition.index for a in node.operands if a.definition)
    for node in trace.nodes:
        if node.index not in needed:
            continue
        print("sort" if node.before else "def ", node.describe())
        for a in node.operands:
            if a.symbol:
                print("   ", a.symbol.describe())
