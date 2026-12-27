#!/usr/bin/env python3
"""Trace MSVC 6.5 global colouring, local picks, stack packing and two-register addresses.

python tools/c2-regalloc-log.py --source src/Black/EditorPhysics.cpp -f EditorPhysics::Draw
python tools/c2-regalloc-log.py --unit EditorPhysics -f Draw --bucket PhysicsConstantsTypeNames --count 52 --lt 1 5

rN is a live-range number (decimal, reused), #N a descriptor number (hex).
p is queue priority, t the definition sequence, w the weighted saving.
Scores include preferences and interference. Lowest wins, in printed order.
Frame offsets are signed, before rebasing. See docs/msvc6_register_allocation.md.
"""

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

import c2_patch
import cl6_paths
import msvc_probe as mp
from c2_regalloc import REG, Pick, Trace, check, functions, signed
from c2_regalloc_hooks import instrumentation
from decomp_common import ROOT

WORK = Path("build/probe-regalloc")


def compile_logged(unit, variant, verify, *, directory=WORK, instrument=instrumentation):
    # A cl_label edge can also have a shell suffix that renames the Ninja object.
    # Only run the compiler, and keep the variant's object and PDB private.
    argv, source, _ = mp.compile_command(unit)
    if "&&" in argv:
        argv = argv[:argv.index("&&")]
    index = next(i for i, arg in enumerate(argv) if os.path.basename(arg).lower() == "cl.exe")
    compiler = ROOT / argv[index]
    work = mp.make_workdir(directory)
    cc = work / "cc"
    cc.mkdir(exist_ok=True)
    for path in compiler.parent.iterdir():
        if path.is_file() and path.name.lower() != "c2.dll" and not (cc / path.name).exists():
            shutil.copy2(path, cc / path.name)
    c2_patch.patch_c2(ROOT / c2_patch.CLANG, compiler.parent / "c2.dll", cc / "c2.dll", *instrument())

    obj = directory / (Path(source).stem + ".obj")
    compiled = variant or source
    mapping = cl6_paths.launcher_map(argv)
    override = None
    if variant and mapping:
        # Map just the requested file. Remapping its parent would hide the unit's
        # own quoted includes if the variant lives outside the source tree.
        original = cl6_paths.to_original(mapping, cl6_paths.windows_path(ROOT / source))
        if original:
            compiled = source
            override = (cl6_paths.windows_path(Path(variant).resolve()), original)

    def run(logged):
        cmd = mp.retarget(argv, source, compiled, str(obj))
        if override:
            cmd = cl6_paths.with_pairs(cmd, [override])
        if logged:
            cmd[index] = str(cc / "cl.exe")
        proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, errors="replace", timeout=180)
        log = proc.stdout + proc.stderr
        if proc.returncode:
            raise RuntimeError("compile failed:\n" + "\n".join(log.splitlines()[-10:]))
        return log, (ROOT / obj).read_bytes()

    stock = run(False)[1] if verify else None
    log, patched = run(True)
    (ROOT / obj.with_suffix(".log")).write_text(log, encoding="utf-8")
    if verify:
        check(stock[:4] + stock[8:] == patched[:4] + patched[8:], "stock object outside COFF TimeDateStamp")
        print("Stock object identical" if stock == patched else "Stock object identical except COFF TimeDateStamp")
    return log


def short(name):
    if not name.startswith("?"):
        return name.lstrip("_")
    parts = name[1:].split("@@", 1)[0].split("@")
    return "::".join(reversed(parts))


def show_reuse(recycle, args):
    if recycle.entries:
        print("Discarded constants in bucket order")
        for key, _, n, label in recycle.entries:
            print(f"  bucket {key % 64:2}  r{n:<4} {label or 'constant/address'}  key={key:#x}")
        print("Reused by " + ", ".join(f"{i}={label} (r{n})" for i, (n, label) in enumerate(recycle.recipients, 1)))
    if args.bucket:
        a, b = args.lt
        window = recycle.window(args.bucket, args.count, a, b)
        print(f"  {args.bucket} count mod 64 for ID at position {a} < ID at {b}: {window}")
        print("  Assumes other keys, discarded entries and recipient order stay fixed.")


def show_pick(p, detail):
    scores = " ".join(f"{REG[r]}={score}" for r, score in p.allowed.items())
    best = min(p.allowed.values(), default=None)
    tied = [REG[r] for r, score in p.allowed.items() if score == best]
    why = ""
    if len(tied) > 1:
        why = " (order among " + "/".join(tied) + ")"
    print(f"  r{p.number} {p.name} p={p.priority} t={p.tie} w={p.weight}  {p.reason}")
    if scores:
        print(f"    {scores} -> {p.result}{why}")
    else:
        print(f"    -> {p.result}")
    if p.conflicts:
        print("    interference " + " ".join(f"r{n}" for n in p.conflicts))
    if detail:
        for r, earlier in p.blocked.items():
            if r not in p.allowed:
                print(f"    {REG[r]} excluded by " + ", ".join(f"r{n}" for n in earlier))
        if p.definitions:
            print("    observed definition keys " + " ".join(map(str, p.definitions)))
        if p.terms:
            total = signed(sum(scale * tally for _, scale, tally in p.terms))
            expr = " ".join(f"b{b}:{scale}*{tally}" for b, scale, tally in p.terms)
            print(f"    {expr} = {total}" + (" (partial or reprioritized)" if total != p.priority else ""))
        for other, reg, cost in p.adjustments:
            print(f"    {REG[reg]} {cost:+} from " + (f"r{other}" if other else "own preference"))


def explain(trace, args):
    if args.want:
        number, reg = args.want
        if reg.lower() not in REG[1:]:
            raise ValueError(f"unknown register {reg}")
        r = REG.index(reg.lower())
        hits = [p for p in trace.picks if p.number == int(number) and p.allowed]
        check(hits, "a coloured range with this number")
        for p in hits:
            print(f"r{number} {p.name} -> {reg}  {p.want(r)}")
    if args.before:
        a, b = args.before
        check(a != b, "two distinct ranges")
        x, y = [[p for p in trace.picks if p.number == n and p.allowed] for n in (a, b)]
        check(len(x) == len(y) == 1, "one selection per requested number")
        x, y = x[0], y[0]
        gap = y.priority - x.priority
        need = max(0, gap + (x.tie <= y.tie))
        print(f"r{a} before r{b}, holding both live ranges and the other keys fixed")
        print(f"  +{need} priority guarantees precedence in normal insertion.")
        if x.tie == y.tie and gap >= 0:
            print(f"  +{gap} suffices if r{a} is inserted last on equal keys.")
        if need and x.terms:
            scale = max(s for _, s, t in x.terms if t >= 0) if any(t >= 0 for _, _, t in x.terms) else 0
            if scale:
                uses = (need + 2 * scale - 1) // (2 * scale)
                print(f"  At block multiplier {scale}, {uses} extra saving(s) of 2 suffice if liveness is unchanged.")
    if args.slot_before:
        slots = []
        for number in args.slot_before:
            matches = [s for s in trace.slots if s[3].endswith(f"#{number:x}")]
            check(len(matches) == 1, f"one slot for #{number:x}")
            slots.append(matches[0])
        x, y = slots
        check(x != y, "two distinct slots")
        if x[0] != y[0]:
            print("Size decides this pair. Changing the reference count cannot reverse it.")
        else:
            gap = x[1] - y[1]
            print(f"{x[3]} before {y[3]} in packing order, holding sizes fixed")
            print(f"  +{max(0, gap + 1)} count guarantees precedence.")
            if gap >= 0:
                print(f"  +{gap} suffices if {x[3]} reaches the tied count first.")
        a, b = (trace.group.get(s[4]) for s in slots)
        if a is not None and a == b:
            print(f"Both share group {a}. They cannot move independently in this packing.")
        elif a in trace.density and b in trace.density:
            size, refs = trace.aggregate[a]
            minimum = ((trace.density[b] + 1) * size + 999) // 1000
            print(f"With packing fixed, group {a} needs +{max(0, minimum - refs)} count"
                  f" for strictly higher density than group {b}.")


def show(trace, args):
    show_reuse(trace.recycle, args)
    if args.detail and trace.reuses:
        print("Range number reuse")
        for reuse in trace.reuses:
            print("  " + reuse)
    print("Global allocation")
    for action in trace.actions:
        if isinstance(action, Pick):
            show_pick(action, args.detail)
        else:
            print("  " + action)
    if trace.local:
        print("Local picks")
        for i, text in enumerate(trace.local, 1):
            print(f"  {i:3} {text}")
    if trace.slots:
        print("Frame candidates by size, decreasing references and walk order")
        previous = None
        for size, negative, last, name, sym in trace.slots:
            key = "first"
            if previous:
                key = "size" if size != previous[0] else "count" if negative != previous[1] else "walk order"
            previous = size, negative
            where = f"offset {trace.offset[sym]:+#x}" if sym in trace.offset else f"input {trace.original[sym]:+#x}"
            if sym in trace.splits:
                where += " after split of " + ", ".join(f"r{n}" for n in trace.splits[sym])
            print(f"  {name} size={size} refs={-negative} last={last} ({key})"
                  f" -> group {trace.group.get(sym, '?')} {where}")
    if trace.layout:
        print("Local groups after density sort (group=1000*refs/size, equal keys follow partition swaps)")
        print("  " + " ".join(f"{g}={trace.density[g]}" for g in trace.layout))
    if args.detail and trace.pairs:
        print("Ordered pairs retained at address construction")
        for disp, scale, site in trace.pairs:
            via = f"{site:#x}" if site else "unknown"
            print(f"  {signed(disp):+#x} scale={scale} via {via}")
    if trace.addresses:
        print("Base and index at encoding (rN at binding where the operand survived)")
        for (_, disp, base, index, shift), ids in trace.addresses.items():
            a, b = ids or (None, None)
            print(f"  {signed(disp):+#x} base={REG[base]} (r{a or '?'}) index={REG[index]} (r{b or '?'})"
                  f" scale={1 << shift}")
    explain(trace, args)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = ap.add_mutually_exclusive_group(required=True)
    source.add_argument("--source", help="unit source file")
    source.add_argument("--unit", help="objdiff unit name")
    ap.add_argument("--file", help="compile this source variant with the unit's flags")
    ap.add_argument("-f", "--function", action="append", default=[], help="name substring, repeatable")
    ap.add_argument("--detail", action="store_true", help="show block terms and score updates")
    ap.add_argument("--check-object", action="store_true", help="also compile with the original compiler and compare")
    ap.add_argument("--want", nargs=2, metavar=("N", "REG"), help="explain how rN could get REG")
    ap.add_argument("--before", nargs=2, type=int, metavar=("A", "B"), help="priority needed for rA ahead of rB")
    ap.add_argument("--slot-before", nargs=2, type=lambda s: int(s.lstrip("#"), 16), metavar=("A", "B"),
                    help="count needed for slot #A ahead of #B (hex numbers)")
    ap.add_argument("--bucket", help="vary one symbol key in the model, holding all other keys fixed")
    ap.add_argument("--lt", nargs=2, type=int, metavar=("A", "B"), help="compare two 1-based recycle positions")
    ap.add_argument("--count", type=int, default=0, help="current declaration count for --bucket (default shows deltas)")
    args = ap.parse_args(argv)
    if bool(args.bucket) != bool(args.lt):
        ap.error("--bucket and --lt go together")
    if (args.before or args.slot_before or args.want or args.bucket) and not args.function:
        ap.error("select a function with -f for a prediction")
    try:
        log = compile_logged(mp.unit_for(unit=args.unit, source=args.source), args.file, args.check_object)
        found = False
        for name, rows in functions(log):
            if args.function and not any(q in name or q in short(name) for q in args.function):
                continue
            found = True
            trace = Trace(rows)
            colors = sum(bool(p.allowed) for p in trace.picks)
            print(f"{short(name)}  {colors} colours checked, {len(trace.local)} local picks, {len(trace.slots)} slots ranked")
            if args.function:
                show(trace, args)
        if not found:
            raise ValueError("no matching function in compiler trace")
    except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
