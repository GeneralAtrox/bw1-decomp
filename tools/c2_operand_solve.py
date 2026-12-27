"""Bounded constraints over a recorded c2 allocator trace. No compiler calls."""

from itertools import product

from c2_operand_replay import allocate, replay
from c2_operand_x87 import constraints


def scope(rows):
    """Just the definitions feeding the observed rows, in evaluation order."""
    todo = [r.node for r in rows]
    nodes, used = {}, set()
    while todo:
        n = todo.pop()
        if n.index in nodes:
            continue
        nodes[n.index] = n
        for a in n.operands:
            if a.definition:
                todo.append(a.definition)
            elif a.symbol:
                used.add(a.symbol.index)
    return [nodes[i] for i in sorted(nodes)], used


def point(spec, trace):
    parts = spec.split(":")
    if len(parts) > 2:
        raise ValueError("expected INDEX[:POOL]")
    index = int(parts[0])
    pool = int(parts[1]) if len(parts) == 2 else 1
    if not 1 < index <= len(trace.symbols) or not 1 <= pool <= 5:
        raise ValueError(f"invalid point {spec}")
    return index, pool


def shifts(trace, points, used, radius):
    """Negative counts omit prior live descriptors outside the observed expressions."""
    domains = {}
    live = {}
    for tag, s in trace.events:
        if tag == "release":
            live.pop(s.index)
        if tag != "create":
            continue
        for index, pool in points:
            if index == s.index:
                available = [i for i in reversed(live) if live[i] == pool and i not in used and i != 1]
                domains[index, pool] = available[:radius]
        live[s.index] = s.pool
    return domains


def assignments(trace, points, used, radius, joint):
    domains = shifts(trace, points, used, radius)
    for group in ([points] if joint else [[p] for p in points]):
        choices = [range(-len(domains[p]), radius + 1) for p in group]
        for counts in product(*choices):
            insert, remove, moves = {}, set(), []
            for (index, pool), count in zip(group, counts):
                if count > 0:
                    insert.setdefault(index, []).extend([pool] * count)
                elif count < 0:
                    remove.update(domains[index, pool][:-count])
                if count:
                    moves.append((index, pool, count))
            if moves and len(remove) == sum(-n for n in counts if n < 0):
                yield moves, insert, remove


def describe(trace, moves):
    return ", ".join(f"{count:+} pool {pool} before #{i} ({trace.sites.get(i, trace.symbols[i - 1].owner)})"
                     for i, pool, count in moves) or "no shift"


def conflicts(failures):
    """Deletion-minimal unsatisfied subset. Each bit mask is one assignment's failed rows."""
    active = 0
    for mask in failures:
        active |= mask
    for bit in reversed(range(active.bit_length())):
        trial = active & ~(1 << bit)
        if all(mask & trial for mask in failures):
            active = trial
    return active


def solve(trace, rows, specs, radius, joint):
    nodes, used = scope(rows)
    points = [point(s, trace) for s in specs] if specs else [(2, 1)] + [(i, 1) for i in trace.sites]
    if not specs:
        first = next((s for s in trace.symbols if s.pool == 5), None)
        if first:
            points.append((first.index, 5))
    if joint and (not specs or (2 * radius + 1) ** len(points) > 100000):
        raise ValueError("--joint needs explicit points and at most 100000 combinations")
    if len(set(points)) != len(points) or radius < 0:
        raise ValueError("duplicate points or negative radius")
    initial = sum(1 << i for i, row in enumerate(rows) if row.changed)
    if not initial:
        print("SAT for all mapped rows with no shift")
        return
    failures = {initial}
    best = (initial.bit_count(), 0, [], initial)
    visited = 1
    for moves, insert, remove in assignments(trace, points, used, radius, joint):
        numbers = allocate(trace, insert, remove)
        orders = replay(trace, numbers, nodes)
        mask = sum(1 << i for i, row in enumerate(rows) if not row.accepts(orders[row.node.index]))
        failures.add(mask)
        visited += 1
        best = min(best, (mask.bit_count(), sum(abs(n) for _, _, n in moves), moves, mask))
    count, _, moves, mask = best
    print(f"{visited} allocator replays, radius {radius}, {'joint' if joint else 'one point at a time'}, "
          f"{len(points)} point(s)")
    if not count:
        print(f"SAT for mapped rows with {describe(trace, moves)}")
        return
    print(f"UNSAT in this domain. Closest {describe(trace, moves)} leaves {count} row(s)")
    core = conflicts(failures)
    print("Conflict in the tested shifts")
    for i, row in enumerate(rows):
        if core & (1 << i):
            print(" ", row.describe())


def explain(trace, obj, target, args):
    listing = obj.with_suffix(".asm").read_text(errors="replace")
    rows, issues = constraints(trace, obj, target, listing)
    print(f"{len(rows)} rows ({sum(len(r.steps) for r in rows)} x87 operations), "
          f"{sum(r.changed for r in rows)} require reordering")
    for row in rows:
        if row.changed or args.all:
            print("flip" if row.changed else "keep", row.describe())
    for issue in issues:
        print("unresolved:", issue)
    if rows:
        solve(trace, rows, args.point, args.radius, args.joint)
    if issues:
        print("Partial result. Resolve the input or mapping differences separately.")
