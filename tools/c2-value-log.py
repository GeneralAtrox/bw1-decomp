#!/usr/bin/env python3
"""Explain copy propagation and aggregate stack homes in MSVC 6.5 c2.dll.

  python tools/c2-value-log.py --unit JCMisc -f PetitNavire::PostDraw --find _pos
  python tools/c2-value-log.py --log build/probe-value/JCMisc.log -f PreDraw --size 12

The raw log includes repeated optimizer visits. A positive lookup means
the propagator returned a replacement. Later passes can change the input
again. See docs/msvc6_value_flow.md.
"""

import argparse
import subprocess
import sys
from collections import Counter
from importlib import import_module
from pathlib import Path

sys.dont_write_bytecode = True

import msvc_probe as mp
from c2_operand_trace import demangle
from c2_value import parse
from c2_value_hooks import instrumentation

regalloc = import_module("c2-regalloc-log")


def decisions(trace, args):
    for lookup in trace.lookups:
        if args.line and lookup.line != args.line:
            continue
        if args.size:
            home = trace.homes.get(lookup.root)
            if not home or home.size != args.size:
                continue
        if not args.all and not lookup.candidates:
            continue
        name = trace.label(lookup.root, lookup.number, lookup.offset)
        action = "forward" if lookup.forwarded else "keep"
        row = (f"  line {lookup.line or '?'} op {lookup.op:#x} {action} {name} "
               f"({lookup.size} bytes)  {lookup.reason(trace.label)}")
        if not args.find or args.find in row:
            yield row


def show(trace, args):
    rows = decisions(trace, args)
    if args.all:
        for row in rows:
            print(row)
    else:
        for row, count in Counter(rows).items():
            print(row + (f" ({count} visits)" if count > 1 else ""))
    for root, home in trace.homes.items():
        if args.size and home.size != args.size:
            continue
        if args.line and not any(line == args.line for _, line, _ in home.uses):
            continue
        name = trace.label(root, home.number)
        if args.find and args.find not in name:
            continue
        print(f"  {name} size {home.size}  {home.explain()}")
        if home.uses:
            print("   ", " ".join(f"{tag.lower()}@{line or '?'}/{op:#x}" for tag, line, op in home.uses))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = ap.add_mutually_exclusive_group(required=True)
    source.add_argument("--unit")
    source.add_argument("--source")
    source.add_argument("--log", type=Path, help="read a saved trace without compiling")
    ap.add_argument("--file", help="compile a variant in place of the unit source")
    ap.add_argument("--work-dir", type=Path, default=Path("build/probe-value"))
    ap.add_argument("-f", "--function", action="append", help="name substring, repeatable")
    ap.add_argument("--find", help="filter decisions or homes by substring")
    ap.add_argument("--size", type=int, help="only show this aggregate size in bytes")
    ap.add_argument("--line", type=int, help="only show references at this line")
    ap.add_argument("--all", action="store_true", help="include lookups without candidates and repeated visits")
    args = ap.parse_args()
    if args.log and args.file:
        ap.error("--file requires --unit or --source")
    if args.log:
        log = args.log.read_text(encoding="utf-8")
    else:
        unit = mp.unit_for(unit=args.unit, source=args.source)
        log = regalloc.compile_logged(unit, args.file, True, directory=args.work_dir, instrument=instrumentation)
    found = False
    for trace in parse(log):
        name = demangle(trace.name)
        if args.function and not any(f in name or f in trace.name for f in args.function):
            continue
        found = True
        count = sum(r.forwarded for r in trace.lookups)
        kept = sum(bool(h.refs) for h in trace.homes.values())
        print(f"{name}  {count}/{len(trace.lookups)} lookups forwarded, {kept}/{len(trace.homes)} aggregate homes kept")
        if args.function or args.find or args.line or args.size or args.all:
            show(trace, args)
    if not found:
        raise ValueError("no matching function in value log")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
        sys.exit(f"error: {exc}")
