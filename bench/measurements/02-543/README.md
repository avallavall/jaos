# 02-543: binaries tried at 1 and at 0 in the MIP presolve; rows that repeat each other

`ex9` and `ex10` of MIPLIB 2017 stopped at 300 s in `02-541/` after one node
and with no point. Their bound was already the optimum, 81 and 100. HiGHS
1.15.1 closes them in 2.2 s and 13.8 s on one thread, at its presolve: it
leaves `ex9` empty and `ex10` at 14 rows and 6 columns.

## The two models

`ex9` has 40,962 rows and 10,404 binaries, `ex10` 69,608 and 17,680. Every
cost is 1. 162 (200) partitioning rows hold each binary twice, so every point
costs half their sum, 81 (100): a point is an optimum. The rest are rows
`x_j ≤ Σ x_k` over 2 to 26 others. The bound can never move, and the search
is for a point alone.

JAOS spent the 300 s in the root's LP. Without the integers, its dual simplex
does not end `ex9`'s LP in 175 s (20,866 iterations, 910 MB) and its primal
ends it in 128 s; HiGHS's simplex takes 11.6 s. The cuts' re-solves are no
faster, and no heuristic ever ran.

## What the presolve does now

When a pass of the MIP presolve changes nothing, it tries each binary at 1
and at 0. A side's bounds go row by row: each row keeps its least and most
values as the bounds change, and a row that can still force something reads
its integer columns for bounds that do not fit. A row left no value ends the
try, and the binary goes to the other side; that side's own consequences are
kept. The rows touched and the bounds moved are undone after each try.

On `ex9`, `x_j = 1` empties the other binaries of its two partitioning rows,
those empty the rows `x_m ≤ Σ x_k` whose `k` they were, and a partitioning
row whose last candidate goes leaves no value. Fixed and dropped columns
then make the next pass's rows shorter, and the next round fixes more.

The binaries in the fewest rows go first, and four limits hold it, in units
of the model's size (nonzeros, columns and rows; `docs/tolerances.md`):

- `MIP_PRESOLVE_PROBE_DRY`, 50: it stops after this much work with no binary
  fixed;
- `MIP_PRESOLVE_PROBE_WORK`, 10,000 in all;
- `MIP_PRESOLVE_PROBE_STEP`, 10 for one try, which then ends with no answer;
- `MIP_PRESOLVE_PROBE_ROUNDS`, 10 rounds, each after the other steps stop.

Each pass also hashes the rows by their columns and their coefficients over
the first, and a row whose coefficients repeat another's up to a factor joins
it with the tighter of the two sides of each. `x − y ≤ 0` and `2y − 2x ≤ 0`
become one row.

| | `ex9` | `ex10` |
|---|---|---|
| before, 300 s | no point, 1 node | no point, 1 node |
| now | optimal in 4.5 s, 1 node | optimal in 31 s, 1 node |
| HiGHS 1.15.1 | 2.2 s | 13.8 s |
| binaries tried | 4,125 | 10,427 |
| fixed by a try | 3,225 | 7,075 |
| rounds | 3 | 3 |
| work of the tries | 6.0e8 | 2.9e9 |
| left | 43 × 16 | 139 × 42 |

## The order and the limits

The first form tried the binaries in the most rows first, and stopped after
2,000 tries in a row with nothing fixed or 200 sizes in all. It fixed 32 of
`ex9`'s binaries before the 200 sizes were gone, and none of `ex10`'s. With no
limit both close, and the work is what the order decides:

| order | `ex9` work | longest dry stretch | `ex10` work | longest dry stretch |
|---|---|---|---|---|
| most rows first | 1.55e9 | 101 tries, 37 sizes | 6.06e9 | 1,445 tries |
| fewest rows first | 0.59e9 | 48 tries, 22 sizes | 3.74e9 | 94 tries; 76 tries, 83 sizes |
| column order | 1.21e9 | 46 tries, 23 sizes | 5.00e9 | 65 tries, 19 sizes |

A size here is the size of the round's model. Against the size the presolve
started from, the longest dry stretch is 16 on `ex9` and 23 on `ex10`, which
set `MIP_PRESOLVE_PROBE_DRY` at 50.

The count of dry tries does not hold `air03`. A try there empties every
column that shares a row with the binary, close to one size each, and 2,000
dry tries put it at 3.2x its tree's work on MIPLIB 3, a regression. Counted in
work it stops after 281 tries, and its tree is 1 node in 0.59x the work.

`MIP_PRESOLVE_PROBE_STEP` came from a test: the first form gave a try one
size, and on a model of four rows the chain of bounds passed it, so the try
ended with no answer and nothing was fixed.

## Which models change

`census.py` runs the 240 with each binary and stops each solve after the
presolve (`census.txt`). On 132 the tries fix a binary or a row joins
another. The largest:

| | before | after |
|---|---|---|
| `ex9` | 33,846 × 8,560 | 43 × 16 |
| `ex10` | 63,016 × 15,936 | 139 × 42 |
| `rd-rplusc-21` | 125,471 × 539 | 54,175 × 540 |
| `physiciansched3-3` | 99,541 × 32,385 | 56,795 × 18,078 |
| `neos-3555904-turama` | 118,383 × 32,029 | 61,253 × 20,729 |
| `highschool1-aigio` | 79,866 × 300,020 | 68,990 × 289,910 |

`neos-3402294-bobin` joins 13,776 rows: its 12,012 rows `x − y ≤ 0` are
written again as `y − x ≥ 0`. That is not what HiGHS reads there; the model
is in `TODO.md`.

## The reading

The 10 models of the census that `02-542/` solved and the 8 of `TODO.md`
whose bound is the optimum ran with 02-491's `run.sh`, 300 s each, one
thread, three at a time, 13 GB (`run/record.txt`, `run/list.txt`). 12 of the
18 close: the 10, `ex9` and `ex10`. Against `02-542/record240.txt`:

| | before | now |
|---|---|---|
| `ex9` | no point | 4.5 s |
| `ex10` | no point | 31 s |
| `air05` | 26.9 s, 1,199 nodes | 18.1 s, 1,221 nodes |
| `neos8` | 46.4 s | 46.6 s |
| `neos-860300` | 43.9 s, 3,103 nodes | 57.6 s, 8,248 nodes |
| `ns1116954` | 119.6 s | 137.9 s |
| `cbs-cta` | 6.8 s, 101 nodes | 129.5 s, 10,701 nodes |
| `n2seq36q` | 106800 | 63000 |
| `neos-960392` | −236 | −229 |
| `neos-3402294-bobin` | 0.277 | 0.355 |

The other five move by under a second. `neos-827175` (116.00153),
`neos-1122047` (162) and `triptim1` (no point) end as they did.

On `cbs-cta` only its 69 rows that repeat others go, and the tree moves with
them. Joining rows only when one already holds the other gives the same
10,701 nodes, since the 69 are repeats.

The other models of the 240 pay for the tries too, and a tree that reads its
work can move with them, as 15 of MIPLIB 3's do. Their count waits for a full
reading.

## Checks

- `tests/test_mippresolve.c` has three new tests: a binary fixed because its
  other side leaves a row no value, two rows that repeat each other becoming
  one, and 600 random models of partitioning rows, rows of implications and
  pairs of rows that repeat each other, each solved with and without the MIP
  presolve. The two agree on all 600, and `jaos check` passes the points;
  the tries fix 123 binaries and 900 rows join others.
- `tests/test_mip.c`: a work limit now holds through the tries, which read
  the work left before each one. The test of `--probing` at the root turns the
  MIP presolve off, since the tries now fix its binary first.

## What did not help

Three other things were read on the eight models of `TODO.md` whose bound is
the optimum (`bench/refusals.txt`):

- The node presolve's trial decided as soon as its iterations pass 50 times
  20, the most 50 nodes may take, instead of at node 50. The nodes after it
  take as many iterations without the presolve: `neos-1122047` 26 nodes in
  300 s against 29, `neos-827175` 175 against 161.
- The dual's perturbation after 200 degenerate steps, which the root has, at
  every node and every node's cut re-solve. On `n2seq36q` a node's re-solve
  goes 22,500 iterations without a new least primal infeasibility before the
  dual perturbs, then ends in a few hundred: node 2 drops from 23,497 to
  1,416. But node 9 goes from 42,086 to 245,511: the early perturbation
  stalls for 224,471 iterations and the solve starts again without it.
- RENS at the root after the jump's incumbent. On `neos-1122047` the binaries
  the LP leaves integral make a subproblem with no point: the optimum turns
  8 of the LP's zeros into ones.

## Gates

On a snapshot of the code: `make test` and `make sanitize` pass; `make miplib
J=2` reads 0 regressed and 15 trees at other nodes, 0.865x the work
geometric and 0.905x in total, from `egout` 0.09x, `misc03` 0.28x and
`air03` 0.59x to `p0282` 1.72x, `misc06` 1.67x, `gen` 1.53x and `lseu`
1.50x; `make netlib netlib-infeas J=12` and `make netlib-kennington J=2` read
0 regressed; `make miplib2017` solves the same 10 of 30 with the same
objectives.
