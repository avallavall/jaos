# 02-539: the 22 of MIPLIB 2017 prove exactly

02-538 left 12 of the 22 models of MIPLIB 2017 that the floating-point tree
closes in 300 seconds without an exact proof. All 12 close there in under 45
seconds and five of them in a handful of nodes, so what the exact tree lacked was
the floating-point one's cuts, its fixings and its branching, each with a proof.

`tree.sh` of 02-525 on the 22 at 300 seconds and on MIPLIB 3's 24, one thread,
three at a time, decimal data (`miplib2017.txt`, `miplib3.txt`): all 46 prove, and
`jaos check` and `tools/proofcheck.py` hold every tree.

| | 02-538 | now |
|---|---|---|
| MIPLIB 2017 proved, of 22 | 10 | 22 |
| seconds on the 10 of both readings | 813 | 631 |
| MIPLIB 3 proved, of 24 | 24 (02-525) | 24 |
| nodes of its exact trees | 582,448 | 124,726 |
| seconds | 111 | 44 |

`eil33-2`, one of the ten, spends 62 seconds in the C checker and 464 in Python
on numbers the exact simplex wrote for some leaves; its solve takes 65.

## What closed each

Seconds are those of the whole solve, the floating-point tree included.

| model | bound at 300 s before | exact optimum | nodes | seconds | what it needed |
|---|---|---|---|---|---|
| `enlight_hard` | 18.5 | 37 | 1 | 0.01 | parity rows |
| `sp150x300d` | 32.5 | 69 | 93 | 0.6 | aggregated rows |
| `exp-1-500-5-5` | 36,631 | 65887 | 399 | 5 | aggregated rows |
| `p200x1188c` | 5,679 | 15078 | 475 | 7 | aggregated rows |
| `neos-3381206-awhea` | 415.24 | 453 | 1 | 7 | hull cuts |
| `neos859080` | 1 | infeasible | 247 | 7 | no Gomory cuts |
| `gen-ip054` | 6,767 | 106890088153/15625000 | 45,563 | 13 | branching on integer combinations |
| `neos-1582420` | 87.9 | 91 | 43 | 17 | fixings and probes at the nodes |
| `irp` | 12,142.7 | 3039873209/250000 | 439 | 18 | the same |
| `binkar10_1` | 6,653 | 842775003/125000 | 1,769 | 46 | cuts at the nodes |
| `neos-3083819-nubu` | 6,297,886 | 6307996 | 5,543 | 84 | fixings, and the pseudocosts of the first tree |
| `supportcase6` | 51,587 | 51906.477370251785 | 47 | 118 | the rounding of a cut's coefficients |

`binkar10_1` takes 1,769 nodes where the floating-point tree takes 14,434, and
`neos859080` 247 against 30,631.

## What landed

`docs/methods.md`, "Exact solving with no tolerances", says how each works.

- **Aggregated rows** (`src/exactcut.c`). The floating-point search works on the
  equality with the slacks as terms, so one form covers both signs and
  flow covers come out by adding the variable bound's row. It hands over which
  rows eliminate which columns, and the multipliers are derived again in
  rationals.
- **The rounding of a cut.** Each coefficient was rounded to the nearest of 17
  bits, and the right side paid the most that could cost over the box. Where a
  column rests at a bound, rounding toward that side costs nothing at the point,
  and the nearest costs up to 2^-18 a column. Over `supportcase6`'s 130,052
  columns that was most of the cut: its first round reached 51,366.8, and
  51,891.1 since, where the floating-point root's reaches 51,891.4.
- **A cut in whole multiples.** When the coefficients share a divisor the cut is
  written in it, with no rounding at all.
- **Parity rows, hull cuts and cuts at the nodes**, each with its record.
- **Fixings at every node**, by the exact reduced costs of its duals.
- **Branching.** Pseudocosts start from the floating-point tree's, and unsure
  columns are tried first. `gen-ip054` closes on the 30 integer combinations its
  lattice run had branched on.
- **The node's bound in 128-bit whole numbers**, over one denominator: the same
  number as before, checked against the rational sum by an assert in every debug
  build. `gen-ip054` went from 6,000 nodes a second to 16,000.

A fixed column the simplex left 1.2e-6 off its value could be branched on again
and again, with no end: the tests found it while this was built, on a model of six
columns. Values are now held to their bounds first. 0.7.0 and 0.7.1 branch the
same way, and no model was seen to loop in them.

## What is left

An integer column with no bound on one side can still take the depth-first tree
down it without an end. Of 3,000 of `treefuzz.py`'s models at 4 seconds, half of
them with such columns, 19 do not end, 23 in 0.7.1; the floating-point tree ends on
10 of the 19.

## Gomory cuts

They stay while an optimum is known and go when none is (`gomory.txt`). On
`neos859080`, which is infeasible, the tree takes 183 nodes without them and has
no end after 1,300,000 with them. On `sp150x300d` it is 207,501 nodes without
and 53 with.

## Sweeps

`sweep.txt`, 15 models at 150 seconds, and `prior.txt` for the weight of the
inherited pseudocosts. Without rows added to the first (`MIR_PATH` 0),
`sp150x300d` does not close; without cuts at the nodes, `binkar10_1` does not.
Two cuts of a round may share half their direction: at 0.1 `p200x1188c` takes
3,379 nodes against 475, and at 0.9 the networks gain and `sp150x300d`, `irp` and
`blend2` lose. The other values read within the noise of one tree to the next,
which on `sp150x300d` goes from 1 node to 881.

## The proof format

Format 2 (`docs/format-support.md`): `hull`, `form` and `split r` are new, records
may come at any node, and a column fixed in the box drops out of a rounding.
Format 1 is still read, and `tests/data/tree_proof.tree`, written by 0.7.1, is in
the tests.

## Checks

- `cutfuzz.py` writes small networks, lot sizings, parity systems, knapsacks and
  packings and solves each with and without `--exact`; both checkers judge the
  proof, then four copies with one number changed. 2,100 models, and 300 more with
  `treefuzz.py`, and as many again with no root cuts so that the nodes take them:
  the answers agree and so do the checkers, on every file. 800 of them ran under
  the address and undefined sanitizers.
- `tests/test_exactmip.c` holds each root cut of 120 networks and parity systems
  against every integer point.
