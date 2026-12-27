# MSVC 6.5 copy propagation and aggregate homes

`tools/c2-value-log.py` instruments a private copy of c2.dll 12.00.8966.
It compiles twice and checks the entire object outside COFF TimeDateStamp.
Use one work directory per concurrent run. With no filter it lists functions.

```
python tools/c2-value-log.py --unit JCMisc -f PetitNavire::PostDraw --find _pos
python tools/c2-value-log.py --unit JCMisc --file inv.cpp -f PreDraw --size 12
python tools/c2-value-log.py --log build/probe-value/JCMisc.log -f PreDraw --find "local#14"
```

Numbers after `#` are hexadecimal descriptor IDs within this compile.
`--line` selects a decoded instruction line. Inlining can give several
operations the same line. `--all` includes repeated visits and operands
without a covering copy. The log records decisions in pass order.

## Observed rules

- `107098ea` calls `10709b5a` per input. For a descriptor read, the
  latter walks views from +08 via +0c. The store interval (offset +24,
  size +20) must cover the read. It scans copies at +3c and takes the
  first whose +14 is zero and whose ID is in the availability set
  `[107ae1b8]` (`10709be2..c06`). A write can invalidate overlapping
  views (`1070a252`, `1070a437`). The log records bits actually removed at
  `107024eb`. A missing bit alone does not identify the invalidating write.
- An available copy still has to pass source, consumer and type checks.
  On the kind-3 path through `10709cae`, an ordinary direct read without
  a +18 definition of opcode 0x15d fails at `10709cc7` unless the consumer
  is 0x17d with an equal operand. A compatible aggregate source can supply
  a scalar field. `1070a946` computes read offset minus covering offset,
  added to the source offset by `10703ba0`. The tool checks this result
  and the acceptance branch against the actual return at `1070990b`.
- The logger inventories local aggregate roots after inline expansion,
  then records surviving reads and writes during the frame walk. Zero
  frame references means no home. A local group can grow to twice its
  size. Both interference tests must pass. At `107254d3` the intersection
  identifies a conflicting member via the table at `[1079f218]`.
  See [frame packing](msvc6_register_allocation.md#stack-packing).

## BW1W120 observations

On JCMisc at `1052f5892`, PostDraw's scalar z copy #7d1 remains
available after the disjoint x write. The add reads StartPos+8 at +0x2a2.
With default construction and assignment, the x write clears the
12-byte copy #722. The add reloads [esp+0x54], as in the target, but
there is an extra x transfer. A component constructor instead hits the
kind-3 guard and emits floating-point copies.

In a PreDraw probe with two by-value scales and a by-value sum, copy
#49b redirects direction fields to the first scale result #14. Its
three subsequent multiply inputs hit the kind-3 guard. Two reads and
two writes survive to packing. #14 conflicts with pos (#f), and #15
conflicts with both. #16 shares #15's slot. Changing both scales to
`*=` reduces the frame from 0x90 to the target 0x84 but changes other
code. Neither function matched.

These are intermediate substitutions. Later passes can remove stores,
retain an x87 value or change the final instruction. The log does not
reconstruct every alias set, the cause of every eliminated reference,
or source intent. The [operand comparison](msvc6_operand_order.md#explaining-a-target-inferred)
infers producer correspondence separately.
