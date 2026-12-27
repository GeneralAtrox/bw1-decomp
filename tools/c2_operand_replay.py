"""Replay a fixed c2 descriptor lifetime sequence and re-evaluate expression weights."""

# Pools initially provisioned at 0x1071b9e8, in allocation order.
INITIAL = (1, 2, 3, 4)
CHUNK = 32


def allocate(trace, insert=None, remove=()):
    """Map creation indices to numbers. Inserts are live through the end of the trace."""
    counter = 0
    fresh = {}
    free = {pool: [] for pool in range(1, 6)}
    numbers = {}
    chunks = []

    def carve(pool):
        nonlocal counter
        fresh[pool] = list(reversed(range(counter, counter + CHUNK)))
        chunks.append(counter)
        counter += CHUNK

    def take(pool):
        if free[pool]:
            return free[pool].pop()
        if not fresh.get(pool):
            carve(pool)
        return fresh[pool].pop()

    for pool in INITIAL:
        carve(pool)
    for tag, sym in trace.events:
        if tag == "create":
            for pool in (insert or {}).get(sym.index, ()):
                take(pool)
            if sym.index not in remove:
                numbers[sym.index] = take(sym.pool)
                if not insert and not remove and numbers[sym.index] != sym.number:
                    raise ValueError(f"allocator diverged at {sym.describe()}, got {numbers[sym.index]:#x}")
        elif tag == "release" and sym.index not in remove:
            # Optimizer pool 5 descriptors become kind 3 and go to its free list.
            free[3 if sym.pool == 5 else sym.pool].append(numbers[sym.index])
    if not insert and not remove and chunks != [n for tag, n in trace.events if tag == "chunk"]:
        raise ValueError("allocator chunk sequence differs from c2")
    return numbers


def fold(n):
    return (n ^ (n >> 16)) & 65535


def leaf(a, numbers, weights):
    # Undefined inputs can still carry zero at a partial walk.
    if not a.weight:
        return 0
    if a.definition:
        return weights[a.definition.index]
    if not a.symbol:
        return a.weight
    n = numbers.get(a.symbol.index, a.symbol.number)
    if a.base == 3:
        h = fold(n)
    elif a.descriptor == 3:
        h = n << 6
    else:
        h = fold(fold(n) << 5)
    if a.kind in (5, 6):
        h = (h << 8) + fold(a.offset) + a.op - 0x145
    return 0x10000 | (h & 65535)


def combined(node, values):
    height = values[0] >> 24
    for w in values[1:]:
        if w >> 24 >= height:
            height = (w >> 24) + 1
    height += {14: 7, 18: 5}.get(node.kind, 0)
    size = 1 + sum(w >> 16 & 255 for w in values)
    h = node.op - 0x145 + sum((w & 65535) << (i % 8) for i, w in enumerate(values))
    return ((height & 255) << 24) | ((size & 255) << 16) | (h & 65535)


def replay(trace, numbers=None, nodes=None):
    check = numbers is None
    if check:
        numbers = allocate(trace)
    weights, orders = {}, {}
    for node in trace.nodes if nodes is None else nodes:
        items = {a.addr: leaf(a, numbers, weights) for a in node.operands}
        original = [a.addr for a in node.operands]
        order = sorted(node.before, key=items.get, reverse=True) if node.before else original
        if check:
            for a in node.operands:
                if items[a.addr] != a.weight:
                    raise ValueError(f"{node.describe()} {a.label()} replayed as {items[a.addr]:#x}")
            if original != order:
                raise ValueError(f"sort order differs at {node.describe()}")
        weight = combined(node, [items[k] for k in order])
        if check and weight != node.weight:
            raise ValueError(f"{node.describe()} replayed as {weight:#x}")
        weights[node.index] = weight
        if node.before:
            orders[node.index] = tuple(original.index(k) for k in order)
    return orders
