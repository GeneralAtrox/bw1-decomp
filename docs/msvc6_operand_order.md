# MSVC6 back end: operand order of commutative operations

This note records how `c2.dll` 12.00.8966 (`build/compilers/MSVC/6.5`, the back end that builds
BW1W120 and BW1W130) decides which operand of a commutative expression it evaluates first. It
explains the x87 "tie-breaks" of [`msvc6_inliner.md`](msvc6_inliner.md#tie-breaks-in-x87-operand-order):
`fld a; fmul b` against `fld b; fmul a`, or the order in which the terms of a sum are added. It was
derived by disassembling the DLL and by hooking the routines named below (see
[`msvc6_scheduler.md`](msvc6_scheduler.md) for the hook framework, `tools/c2_patch.py`).

Confidence markers: **[verified]** read from the disassembly and confirmed by hook logs on
LH3DTech.cpp or by the replay checks below. **[decompiled]** means read from disassembly only.
**[inferred]** describes how a trace is related to emitted code or a hypothetical edit.

## The sort [verified]

After inlining, a pass walks every expression tree (`0x1070d7dd`, called from `0x1070f1ab` and
others). For each node it

1. gives every operand a 32-bit *weight*, stored at node+0xc;
2. if the node's operator is commutative (`0x107062ec`), sorts the operand list with a stable
   bottom-up merge sort (`0x1070f584`, merge `0x1070f65c`) using the comparator `0x1070f6ae`,
   which orders by weight **descending** (ties keep the list order);
3. computes the node's own weight.

The weight (`0x1070da9a`) is

```
height << 24 | size << 16 | hash16
```

- *height* and *size* are Sethi–Ullman style: a leaf has height 0 and size 1; an expression's size is
  the sum of its operands' sizes plus one, and its height grows when a later operand is at least as
  tall as the running maximum.
- *hash16* (`0x1070db59`) identifies the node:
  - symbol leaf of a local or temp (node kind 2): `symbol number << 5` (folded to 16 bits);
  - pointer temp (node kind 3): the symbol number;
  - memory reference with a symbol base and offset 0 (node kind 6): `(base hash << 8) + 7`;
    a non-zero offset makes the reference an expression over an address temp (height 1), whose
    weight is copied from that temp's defining node;
  - constant (node kind 7): the value; constants also lose the `0x10000` size bit, so they sort last;
  - expression: `Σ operand.hash16 << i` over the operands in list order (shift count modulo 8), plus `op − 0x145`.

The *symbol number* is the dword at descriptor+0x1c (see below).

## What the code generator does with the sorted list [verified]

- A sum (op `0x16d`) evaluates its operands first to last, so the heaviest term is computed first
  and the lightest is added last (`positions->x * m[0] + positions->y * m[3] + ...` in
  `Draw3DWorldTriangle` is emitted z-term, y-term, x-term because the hashes order that way).
- A binary operation loads its first (heavier) operand and uses the second as the `fmul`/`fadd`
  memory operand, except when exactly one operand is a memory-reference node: that one becomes the
  memory operand and the other is loaded first.

So two same-shape leaves (`m[1] * x` with `m[1]` held in a temp and `x` a local) are ordered by
their hashes. Comparing raw numbers works for ordinary local slots below 0x800. Above this
boundary the fold matters, and for memory operands the shift can discard most of the hash.

## Where symbol numbers come from [verified]

Symbol descriptors are 0x54-byte records handed out by `0x107017eb`. Locals and parameters
(descriptor kind 4 and 5, allocator class 1) come from a chunk of 32 slots that is carved per
function (`0x107079c3`); each slot's number is taken from the global counter `0x1079bc4c` when the
chunk is carved, so the first 32 class-1 descriptors of a function are `#0..#1f` and the 33rd starts
a new chunk numbered wherever the counter stands by then (`#160` in `LH3DTech::UpdateCamera(2)`,
`#1a0` in `UpdateCamera(3)`). Compiler temps (kind 7, class 2) use a separate pool that advances the
same counter.

Freed descriptors go to a LIFO free list (`0x10706247`, list head `0x1079bc84`) and **keep their
number** when they are handed out again (`0x1070188c`). The inliner frees the descriptors of a
callee's parameters when it binds them (`0x1075c4b6`, frees at `0x1075c526`, `0x1075c534`,
`0x1075c60b`), and the next symbols created — usually the next inline's `this`, parameters and
locals — recycle those slots. A descriptor is created the first time a symbol record is turned into
a leaf node (`0x1071db20`, cached at record+8), i.e. in order of first reference in the IL.

Consequences seen in LH3DTech:

- The same inline's locals can be "low" (recycled slot `< 0x20`) in one function and "late"
  (fresh second-chunk slot) in another, which flips `fld x; fmul m` against `fld m; fmul x`.
- A dead store before a local's first use shifts the numbers of the locals referenced after it
  (`long i = 0;` in `Draw3DWorldTriangle`).
- Which of an inline's locals gets the recycled slot depends on the order of their first references
  (the first initialised local of `LHMatrix::TransformVector` takes the slot freed by the preceding
  inline), so reordering those initialisations changes callers and the out-of-line copy together.

## Logging it

Run [c2-operand-log.py](../tools/c2-operand-log.py) in a configured BW1W120 checkout with the
unit's compiler dependencies built. Like the scheduler logger, it uses the Ninja compile command
and patches a private copy of c2.dll 12.00.8966. It writes `.log`, `.asm` and `.obj` under
`build/probe-operand/`. Save all three before reusing the same file stem. `--file variant.cpp`
substitutes a source for this invocation. Use the same headers and PCH as the source being tested.

```
python tools/c2-operand-log.py --unit LH3DSprite
python tools/c2-operand-log.py --source src/Lionhead/LH3DLib/development/LH3DSprite.cpp -f DrawSpecial1
python tools/c2-operand-log.py --log build/probe-operand/LH3DSprite.log -f DrawSpecial1
python tools/c2-operand-log.py --log build/probe-operand/LH3DSprite.log --unit LH3DSprite -f DrawSpecial1 --explain --all
```

Without `-f` the summary gives counts per function. Filters are repeatable substrings of the
readable or decorated name. `Draw@LH3DEye` selects just `Draw`, excluding `DrawPaupe`.
`--log` always runs offline. Only `--explain` needs Capstone (`pip install capstone`, tested
with 5.0.7), an objdiff unit and an extracted target object.

### Reading a trace [verified]

- `#570` is a one-based creation index over **all pools in one function**. The hex number
  following it is the slot number used to compute the hash. A recycled slot names its previous
  occupant. The timeline includes chunk starts, accepted inlines, creation and release.
  Names come from the IL record when available. The owner of an unnamed temporary is inferred
  from the last accepted inline and its call line, or marked as optimizer activity. A line is
  c2's current line, which may differ from the declaration or the final assembly listing.
- `n2843` counts weight computations in execution order. Repeated passes can visit a tree
  several times. `sort` prints a commutative list in **chosen** order, `def` a definition
  needed to follow an operand. Each weight shows height, size and hex hash. The logger reads
  the list before sorting and at the two weight stores (0x1070d86f and 0x1070d997). This
  avoids reconstructing a list from individual comparisons. The counter reset at 0x1071b9d6
  separates functions before any of their chunks are allocated.
- Pools 1 through 4 start at 0, 32, 64 and 96. Creation #1 reserves slot 0. Pool 5 (kind 15)
  is allocated on demand. Its released optimizer descriptors enter pool 3. Replay checks every
  chunk and creation number against the trace, then checks operand weights, stable ordering
  and combined weights. Literal and other opaque leaves retain their logged weights. A failed
  check stops analysis.
- For `fold(x) = (x ^ (x >> 16)) & 0xffff`, an ordinary local hashes to
  `fold(fold(number) << 5)`. A kind-3 pointer leaf uses `fold(number)`. A kind-2 leaf with
  a descriptor of kind 3 uses `(number << 6) & 0xffff`. Distinguish node kind from descriptor
  kind. For example, local slot 0x906 hashes to 0x20c1 and loses to slot 0x241 (0x4820).

### Explaining a target [inferred]

`--explain` compares the two COFF functions. A row represents a sorted expression, so a
three-term sum accounts for two additions. The tool aligns the late recursive float walks
with emitted x87 adds and multiplies in order within each opcode. The first optimizer pool
allocation marks the boundary in the examples below. An absent boundary is flagged. Differing
arithmetic streams or incompatible late counts stop the comparison. The listing and c2 line
numbers are both shown because scheduling can cross source lines.

The disassembler tracks the x87 stack, simple pointer increments and DIR32 symbols with
addends. A sum of products is matched by permuting factor pairs, then checking each pair in
its new position. Ambiguous assignments and changed inputs are reported separately. Check
these by hand, especially across branches, register changes, stack spills and relocation
aliases. Equal opcode counts alone cannot prove correspondence. This is a straight-line
model of the common x87 operations, without full control flow, register allocation or scheduling.

For stack inputs the comparison follows each byte range from a defining store
to its next overlapping write, adjusting for pushes, pops and constant ESP changes.
It follows integer mov copies, x87 spills and reloads, and prints store offsets on
both sides. Producer keys use symbol plus addend, immediate or operation ordinal.
For example, the second cosine in a PetitNavire::PreDraw probe reaches [esp+0x30]
via +0x3bb and [esp+0x38] via +0x3b8 in the target. This exposes the reversed
addition at +0x3c6. These keys assume corresponding producer order. Branches,
direct branch targets and calls discard tracked ranges, except for simple direct
cdecl scalar calls with no local address formed in the block. Indirect aliases
and ambiguous producers still need inspection. For the compiler's decisions
see [copy propagation](msvc6_value_flow.md).

A row states the target order. `>=` allows the incoming stable order to break a tie. `>`
requires a strictly heavier operand. Compound terms compare full weights. Matched rows
constrain the solution too. A lone explicit memory operand has fixed lowering and imposes
no sort constraint. `--all` prints the unchanged rows. A SAT result covers mapped orders
only. Check any unresolved input diagnostics separately.

### Predicting edits [inferred]

```
python tools/c2-operand-log.py --log build/probe-operand/LH3DEye.log -f Draw@LH3DEye --remove 103
python tools/c2-operand-log.py --log build/probe-operand/LH3DEye.log --unit LH3DEye -f Draw@LH3DEye --explain --shift 568=-2
python tools/c2-operand-log.py --log build/probe-operand/PhysOb.log --unit PhysOb -f TransformVector@@ --explain --point 2 --point 107:5 --joint --radius 7
```

`--insert INDEX[:POOL]` adds a live descriptor before a creation, defaulting to pool 1.
`--remove INDEX` drops that creation and its release. Without a target, nodes depending
on removed inputs are excluded. With a target, removing a needed input is an error.
`--shift INDEX[:POOL]=DELTA` applies a signed count. Negative counts omit the nearest
preceding live creations of that pool outside the mapped trees. The actual indices are printed.
The event sequence, lifetimes of remaining symbols and incoming lists for stable ties stay
fixed. A source edit that changes inlining, definitions or lifetimes needs a fresh trace.

With no explicit edit, `--explain` tries one shift at a time before the first argument,
each recorded inline and the start of pool 5. Use `--point INDEX[:POOL]` to specify other
positions. `--radius` defaults to 32. `--joint` takes the Cartesian product of explicit
ranges, limited to 100000 combinations. This enumerates allocator states offline. The solver
minimizes failed rows, then total absolute shift. A conflict lists a deletion-minimal set of
rows that no tested assignment satisfies together. **Bounded UNSAT only rules out the tested
edits.** An impossible height/size prefix is stronger evidence because renumbering cannot
change it on a fixed tree.

### Checks on BW1W120

**[verified]** All 104 functions from the four original probes passed replay. The instrumented
and stock LH3DSprite objects were identical over all 18238 bytes when compiled in the same
timestamp second. The COFF timestamp changes between seconds. The units below were
`NonMatching`, so the linked executable cannot establish these function results.

**[inferred]** These are fixed-trace calculations, with `--shift` arguments in the last
column. Counts include the matched rows. The indices belong to the stated revisions.

| Function | Revision | Rows needing a change | Shifts satisfying all mapped orders |
| --- | --- | ---: | --- |
| LH3DSprite::DrawSpecial1, RotateY at line 200 | 9ce6cb30a | 0/40 | none |
| LH3DEye::Draw | 8fd638dd6 | 15/121 | no single shift in the default domain |
| PetitNavire::PostDraw | 1052f5892 | 2/26 | `918=4` |
| PhysOb::SetUpPos | cdb1bae97 | 7/51 | `116=-3 119=2 953:5=-1 248=-1 1106:5=-1 1126:5=-2 1135:5=-1 1689:5=1` |
| PhysOb::PrepareForDraw | cdb1bae97 | 4/52 | `229=1 1027:5=-1` |
| TransformVector (free function) | cdb1bae97 | 4/12 | `2=5 107:5=1` |

In Draw, `568=-2` before the first `look.RotateX` changes `_c#570` from 0x241 to 0x1f.
That corrects the multiplies at +0x34e and +0x385. Four required rows change correctly,
three previously satisfied rows break and 14 remain unsatisfied. Keeping +0x341 and reversing
the product sequence at +0x3c0 conflict in the default domain. In PostDraw the two final
RotateY additions can flip while preserving the first. The stack copy versus direct load of
`StartPos+8` at +0x2ac is a separate difference. The logger also flags different relocation
names, including `vtex-4` versus `utex+12` in the report-matching DrawSpecial1.

**[verified]** A separate projection example added a depth scale parameter for the z output.
Inserting one pool-1 creation before #2 and replaying the reverse removal each predicted
342/342 common slot numbers. Insertion predicted 144/144 comparable orders, excluding
four sorts with a changed input. Removal predicted 138/138, excluding ten sorts that
depended directly or indirectly on the removed input. Each direction included four reversals.

On source edits that changed the optimizer trace, predicted orders agreed on 107/121 rows
in Draw (removing a matrix alias), 50/51 in SetUpPos (direct normalization) and 51/51
comparable rows in PrepareForDraw (indexed loop, one row depended on the removed pointer).
These counts include unchanged rows. Of the 17 observed changes in those comparable rows,
replay predicted six. Use these calculations to test hypotheses about source structure.
Adding dummy variables to force the indicated numbers would be a fakematch.
