# Register allocation in MSVC 6.5

For a register swap, look first at the two live ranges, then at the colours
still available to the second one. For a stack swap, compare the last
references and the groups that share storage. For a swapped x86 base and
index, first check whether the values themselves changed registers.

## Running the trace

Use a configured BW1W120 or BW1W130 tree with the toolchain installed.
The tool replays Ninja's compiler command in a private directory. It leaves
the raw events and object under `build/probe-regalloc/`. It uses
`c2_patch.py`'s compiler hash and instruction checks.

```sh
python tools/c2-regalloc-log.py --source src/Black/EditorPhysics.cpp -f EditorPhysics::Draw --check-object
python tools/c2-regalloc-log.py --unit EditorPhysics -f Draw --bucket PhysicsConstantsTypeNames --count 52 --lt 1 5
python tools/c2-regalloc-log.py --unit EditorPhysics -f Draw --slot-before 16 1b
python tools/c2-regalloc-log.py --unit Object -f SetUpPhysObAsATree --before 11 12 --want 11 esi --detail
python tools/c2-regalloc-log.py --unit Creature3D -f DrawFightSparkles
python tools/c2-regalloc-log.py --unit GameStatsFrontEnd -f StatsBox::UpdateDetails --detail
```

- Omit `-f` for one summary per function. Repeat it for several substrings.
  `--file variant.cpp` substitutes one source under the unit's flags.
  Use the right checkout for changes that also need different headers.
- `--check-object` also compiles with stock c2 into the same private path.
  It compares every byte, reporting a difference confined to the COFF
  TimeDateStamp separately. The logger never edits the object.
- `rN` is a decimal **live-range** number. It can be reused several times
  in one function. `#N` is a hex **descriptor** number. A global's hash
  **key** is a third number. `--detail` prints reuses, observed definition
  keys, block terms, score changes and ordered address pairs.
- `--before A B` calculates the priority increment for A to precede B in
  ordinary insertion. `--want N REG` gives the cost change, an earlier
  conflicting winner or an eligibility restriction. `--slot-before A B`
  uses hex descriptor numbers and predicts frame list order. In a large
  frame it also reports the density threshold with packing held fixed.
- `--bucket SYMBOL --lt A B` calculates when the reused number at position A
  is smaller than the one at B. Positions are one-based. `--count N` gives
  the current count of unit-cost declarations, default zero for deltas.
  This evaluates the hash arithmetic on one trace. It runs no variants.
  It holds the other keys, creation and discard sets and recipient order
  fixed. Changes to other globals or liveness can invalidate the result.

## Verified in c2.dll 12.00.8966

Addresses are virtual addresses at image base `0x10700000`. Structure and
pass names here describe their use. The [gta2_re SP4 investigation](https://github.com/CriminalRETeam/gta2_re/blob/master/Scripts/regalloc/README.md)
suggested where to look. The addresses, comparisons and traces below are
from the SP5 binary. The function hook is at `10758099`, global preparation
at `10726d75` and the colouring driver at `1072fb58`.

### How a declaration reaches a register or spill

1. `10727f41` looks up constants and addresses. For operand kind 7 the key
   is the dword at `operand+18`. For kind 3, follow `operand+14`, then `+8`,
   then `+0` and read that record's `+28`. `10728041..56` divides this
   unsigned symbol number by **64** and uses the remainder. The other
   address path reads `+28` directly from the object at `operand+14`.
2. `10728149` prepends a descriptor to `1079d750[bucket]`. This is a
   0x54-byte descriptor of kind 0xd with operand at +28 and link at +2c.
   More than one descriptor can hash the same symbol.
3. `1072f55d` visits buckets 0 through 63 and chains newest first. If
   `descriptor->info(+30)->value(+14) < 1` signed, `1072f5d9` detaches
   its live range. `10724a85` clears the range, preserving its number at
   +1c, and pushes it onto the free list at `107ae038`.
4. `10723758` takes the last range freed or allocates a new 0x44-byte
   record using counter `1079d74c`. Thus the discarded numbers are reused
   by **descending bucket, then ascending creation order**. This explains
   the 64-step cycle for this mechanism. A new declaration after the
   relevant global need not affect it at all.

### Priority queue and colouring

| Live range | Observed use |
| --- | --- |
| +00, +1c | Descriptor pointer and reusable number |
| +0c, +3c, +40 | Signed priority `p`, signed saving `w`, unsigned definition key `t` |
| +10, +20 | Chosen register descriptor and eligible register set |
| +14, +18 | Queue links, also used for the block list and tally in the priority pass |
| +28, +30 | Block bounds |
| +34 | Preferences, each containing next pointer, register pointer and weight |

`1072f780` walks backwards through instructions via +0c. `1072f7bf`
increments a counter and `1072f667` records it at a definition. Split
pieces can inherit it (`10721465` and `10721530`). Constants often have
`t=0`. This sequence is distinct from the declaration number.

`10724b25` builds priority from block terms. On the observed path
`10724c12` forms `1 << block[0x6e]`. `10724c32..6d` multiplies this by a
set population plus list/active range counts. `10725410` and
`10725436..5b` charge this multiplier times the current tally, or subtract
one multiplier for a live-through range. The logger reads the multiplier
and tally directly. An extra use worth two tally units buys `2*multiplier`
**if** the multiplier and liveness stay fixed. This is a conditional
estimate. A source edit can also change the block, split or preferences.

`10733569` scans 1024 range buckets at `1079d88c`. `10731d21` inserts
by descending signed p, then descending unsigned t. On exact equality
the new entry goes **before** the old one. Ascending initial visits by
`id & 1023` therefore favour the larger ID for distinct IDs below 1024.
Later insertions can reverse that. The trace samples the next entry at
the pop from `1079d864` before the winner can change it. Retry entries
from `1072639d` are identified separately.

`10732f7c` zeros the scores at `1079d868`. For each interfering range
with positive w, add its still-eligible preferences (`1073301e`). If only
one register remains for it, also add **100 × w** to that register
(`1073304a..a0`, field +3c). Subtract the candidate's own preference
weights (`10732fb9`). `107330bd..f4` selects the first eligible signed
minimum. Class 0 at `107a09e8` uses this order.

```text
eax  ecx  edx  esi  edi  ebx  ebp
```

`10733114` installs the winner. `10733230` removes that colour from
interfering ranges. The ordinary split path at `107216f1` walks set bits
in ascending number order (`1072171c..3c` via `1070260e`) and calls
`107223d5`. A split can produce several coloured pieces and a stack home.
The frame list marks homes sharing a descriptor with a split range.
`remove` (`10725eed`) can also discard or rematerialize a constant.
It is insufficient evidence of a store.

The later local allocator at `1073c97c` has preference, round-robin,
fallback and eviction paths. `1073cc77` records the pick and the cursor
at `1079d710` for the eax/ecx/edx cycle. These are observed choices.
The tool does not simulate local eviction costs.

### Stack packing

`10733b7b` and `10733bf8` start the frame pass. `1073c7e4` adds each
reference to descriptor +34 and moves the entry ahead of strictly lower
counts within the same size. The resulting list at `10733fcc` sorts by
**increasing size, decreasing count, then first to reach that count**.
For unit increments the last reference encountered in the walk decides
an equal count. `last` is the ordinal of that walk event.

`1074b617` packs the list into 0x14-byte groups at `[1079f228]`.
Members and exclusions are sets at +0 and +4, size at +8 and aggregate
count at +c. Compatible parameter homes are tried in increasing order
(`1074b78d`). `1074bae6` tries local groups newest first. The candidate
must fit within twice the existing size and pass both interference tests
(`1074bbaa`, `1074bb22`). A shared group grows to the maximum size.
`1074b8ab` can discard the first packing and pack the locals again.

Above 0x80 bytes (`1074b829`), `10761bf0` sorts the local groups on
`trunc(1000 * count / size)` descending. It exchanges the middle element
with the first, partitions on strictly greater density, then swaps the
pivot into place. Tied groups can change order. The tool replays the
partition and checks every exchange at `10761cc2`. Group numbers refer
to creation order. The offset writes at `1074b9b6`, `1074ba53` and
`1074bab3` precede final stack rebasing. `input` means the trace saw no
offset write for that candidate.

### Ordered address operands

For the two-child path at `1072ae96`, the first child becomes the base
and its next sibling the index. `1072b028` takes the opposite order.
`1072b827..40` passes the ordered pair to `1070148f` for opcode 0x14d.
The displacement is at +24, base at +28 and index at +2c. The trace
checks the two pointers on construction and separately follows retained
children from binding (`1072f7f9`, `1072f828`) to encoding (`10738b69`).
A missing range number means that identity could not be established.
The optimizer can copy operands between stages.

For ordinary two-register addresses the low nibble at +10 gives the
scale shift. With c2's one-based register numbers the SIB byte is
`(shift << 6) | ((index - 1) << 3) | (base - 1)`. Even at scale one
the encoder preserves the pair's order on this path.

## Worked predictions

These deductions hold for the indicated traces. A source-level change
that will produce a desired earlier IR shape is a separate question.

### EditorPhysics::Draw

The [measured window](msvc6_symbol_numbering.md) is historical. Using
both source and headers (including `include/chlasm/Enum.h`) at `6c6e0adb1`
gives `PhysicsConstantsTypeNames` key `0xfc38` with N=50 enumerators.
The variable bucket is therefore `x = (N + 6) % 64`. The discarded
(bucket, range) pairs are

```text
(30,r12) (48,r14) (50,r5) (58,r2) (60,r13) (x,r6)
```

`textY` takes the first recycled number, `top` the fifth. Both split on
the ascending walk. In this function their split order is also the order
of their final frame references. Both have size 4 and count 2. The 1.20
target needs `textY` first (walk event 31, group 6, offset -0x50), then
`top` (32, group 7, -0x48). Each group subsequently gets an 8-byte member.

- x below 48 gives first r13, fifth r6 or r12. The order is wrong.
- At x=48, r6 was created before r14, so reuse takes r6 first within
  that bucket and r14 is fifth overall. The boundary is inclusive.
- Throughout 48..63 the first is r13 or r6 and the fifth r14.

Thus `ID[1] < ID[5]` requires x=48..63, or **N=42..57 modulo 64**.
The four boundary compilations agreed with the relocation-masked code
prediction at 41 (different), 42 (same), 57 (same) and 58 (different).

At `9ce6cb30a` the key is `0xfc79` at N=52. Now x=N+5 modulo 64, giving
**43..58**. Checks at 42, 43 and 52 respectively differed, matched
and matched. This is a linked report match. Strict objdiff still sees a
relocation identity difference at +0xb0, a string versus the array end.

### Object::SetUpPhysObAsATree

The third and fourth recipients are two `height` ranges. A second reuse
gives their numbers to constants 0 and 2 respectively. Both have p=24
(one term 12×2), t=0 and w=1. Both prefer the first available zero-cost
colour. The later insertion wins esi and blocks it for the other, which
gets edi. At equal t, one more priority point would force precedence,
or the larger number suffices on this initial queue walk.

| Input | Global key | IDs for 0, 2 | Required winner | Predicted buckets for `PhysicsConstants` |
| --- | --- | --- | --- | --- |
| BW1W120 | 0x45c8 | 12, 11 | 0 in esi, position 4 < 3 | 0..30 or 32..63 |
| BW1WCI | 0x2e5e | 2, 11 | 2 in esi, position 3 < 4 | 0..15 or 24..31 |

These are bucket residues, with all other keys and subsequent number
reuse fixed. The first trace is a linked strict object match. For CI a
private compile with CI version defines, PCH and paths agreed with the
1,029 non-padding bytes at VA `0x650280` after masking relocation fields.
This check did not link CI.

### StatsBox::UpdateDetails

At `fork/t3/gamestatsfrontend` commit `5dca65911` only byte +0x1c38
differs among 7,536 relocation-masked bytes. The load at +0x1c36 has
SIB 07 instead of 38. The construction trace at displacement +0x111c
took `1072ae96` and retained the first/second order through `1072b845`.
The binding and emission traces agree on the following roles.

| Role in our build | Value | Range | p | t | Selected |
| --- | --- | --- | --- | --- | --- |
| Base | Loop byte offset | r286 #1533 | 40 | 2291 | edi |
| Index | Package pointer | r269 #c22 | 127 | 2289 | eax |

The target keeps the same register contents and needs the pointer
as base, the offset as index. **Reverse the ordered children before
encoding.** Reprioritizing r286 cannot achieve this with the observed
eligibility set (edi, ebx, ebp). The earlier source of the child order
is unresolved. This unit is unlinked.

### LH3DCreature::DrawFightSparkles

`Creature3D.cpp` at `9ce6cb30a` has 13 global colours and 18 frame
candidates here. The matrix is **one** 48-byte descriptor #4 in group
16, with 22 references, density 458 and offset -0x78. A slot change
would translate every element by the same amount. At +0x1b1 the target
reads esp+68, 5c, 50 (hex), against 50, 68, 5c. The next two rows need
x,z,y against z,x,y. This requires changing the order of x87 operands
within that matrix. The induction address at +0xcb also needs
`edi+0x4da8` instead of `edi+0x4dac`, a four-byte decrease with
corresponding displacement changes. No rank change alone explains it.
This unit remains unlinked.

## What the checks establish

The four BW1W120 unit traces above cover 870 function records. The
logger replayed 2,689 of 2,689 global colour decisions from the observed
masks and score updates, 1,318 frame candidate positions from reference
events and 432 of 432 exchanges in 15 density sorts. The summed block
terms reproduced 2,686 selected priorities. Three selections went
through retry handling and the logged terms alone were insufficient.
Paired stock and instrumented compilations agreed outside the COFF
timestamp for all four units.

This is a replay of decisions on observed inputs. The trace does not
derive liveness, interference, every split, store or reload, the full
retry policy, or all addressing paths from source. The association
between split order and final frame references in Draw is verified at
the tested boundaries and should be rechecked for other functions.
