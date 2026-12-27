#!/usr/bin/env python3
"""Log MSVC 6.5 commutative expressions and the symbol allocator (c2.dll 8966).

  python tools/c2-operand-log.py --unit LH3DSprite -f DrawSpecial1
  python tools/c2-operand-log.py --source src/Black/Tree.cpp --file variant.cpp -f Tree::Draw

With no function filter, list functions and decision counts. The private
compiler, object and raw log are in build/probe-operand/. See
docs/msvc6_operand_order.md for the model and its scope.
"""

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True

import c2_patch
import msvc_probe as mp
from c2_operand_hooks import HOOKS, STRINGS
from c2_operand_replay import replay
from c2_operand_trace import demangle, parse, show
from decomp_common import ROOT

WORK = "build/probe-operand"


def compile_logged(unit, variant):
    # The Ninja rule can chain label-objects.py with &&. Only run cl, since
    # relabelling would write to the regular build instead of the probe.
    argv, source, _ = mp.compile_command(unit)
    if "&&" in argv:
        argv = argv[:argv.index("&&")]
    index = next(i for i, a in enumerate(argv) if Path(a).name.lower() == "cl.exe")
    compiler = ROOT / argv[index]
    work = mp.make_workdir(WORK)
    cc = work / "cc"
    cc.mkdir(exist_ok=True)
    for path in compiler.parent.iterdir():
        if path.is_file() and path.name.lower() != "c2.dll" and not (cc / path.name).exists():
            shutil.copy2(path, cc / path.name)
    c2_patch.patch_c2(ROOT / c2_patch.CLANG, compiler.parent / "c2.dll", cc / "c2.dll", HOOKS, STRINGS)
    stem = Path(variant or source).stem
    obj = f"{WORK}/{stem}.obj"
    cmd = mp.retarget(argv, source, variant or source, obj)
    cmd[index] = str(cc / "cl.exe")
    cmd += ["/FAc", f"/Fa{WORK}/{stem}.asm"]
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, errors="replace", timeout=120)
    log = proc.stdout + proc.stderr
    (work / f"{stem}.log").write_text(log, encoding="utf-8")
    if proc.returncode:
        errors = [s for s in log.splitlines() if " error " in s or "fatal error" in s]
        raise RuntimeError("compile failed:\n" + "\n".join(errors or log.splitlines()[-5:]))
    return log, ROOT / obj


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--source", help="source file of the unit")
    ap.add_argument("--unit", help="objdiff unit name instead of --source")
    ap.add_argument("--file", help="compile a variant using this unit's command line")
    ap.add_argument("-f", "--function", action="append", help="decorated or readable substring (repeatable)")
    ap.add_argument("--raw", action="store_true", help="show decorated function names")
    ap.add_argument("--all", action="store_true", help="include functions without sorts in summary")
    ap.add_argument("--log", type=Path, help="read an existing .log instead of compiling")
    args = ap.parse_args()

    if args.log:
        log = args.log.read_text(encoding="utf-8")
    else:
        unit = mp.unit_for(source=args.source, unit=args.unit)
        log, obj = compile_logged(unit, args.file)

    found = False
    for trace in parse(log):
        name = demangle(trace.name)
        if args.function and not any(s in name or s in trace.name for s in args.function):
            continue
        replay(trace)
        found = True
        if args.function or args.all or trace.sorted_nodes():
            print(f"{trace.name if args.raw else name}  {len(trace.symbols)} symbols, "
                  f"{len(trace.sorted_nodes())} sorts")
        if args.function:
            show(trace)
    if not found:
        raise ValueError("no matching function in operand log")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
        sys.exit(f"error: {exc}")
