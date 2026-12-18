# 02-544: the jump again under a row that holds the objective

On six of the eight models of `TODO.md` whose bound is the optimum, `02-543/`
still stops at 300 s. On two of them the point is one step from the jump's:
`neos-1122047` ends at 162 against 161, `neos-960392` at −229 against −238.

## The two models

`neos-1122047` has 100 binaries with costs 1 to 10, 5,000 continuous columns
and 57,791 rows, 47,960 of them big-M rows `x − y − 10000 b ≥ −c`. The root
LP's value is 161, the optimum, with 16 binaries between 0.81 and 1 and 5 at 1.
HiGHS's optimum is another vertex of that face: 8 of the LP's zeros are 1 and
6 of its near ones are 0. No rounding of the LP point reaches it, and the RENS
subproblem over the 84 integral binaries has no point (`02-543/`).

Each node costs JAOS thousands of dual iterations, as a branch on one binary
moves its 480 big-M rows: 29 nodes in 300 s.

## What the root does now

When the root's first point came from the feasibility jump, and once the
root's other heuristics have run with the incumbent above the bound, the root
runs the jump again on a copy of the model with one more row, `c·x ≤ t`.
`t` is the bound rounded up to the objective's grid, so a point the jump
finds there is an optimum. When that try finds nothing, `t`
goes halfway to the incumbent. A point found makes the incumbent; two misses
in a row end it. The jump starts from the LP's point rounded, as the root's
first one does, and the tries share twice `MIP_FJ_ROOT`'s share of the
root's work, each at most once (`MIP_FJ_CUTOFF_TRIES`, `docs/tolerances.md`).

The row is what the jump needs: solved by hand with `c·x ≤ 161` added to the
file, the root's first jump finds 161 at once.

The copy did not carry the time the tree started, so its jump read the time
limit from the clock's zero and stopped before its first move; it now does.

| | before | now |
|---|---|---|
| `neos-1122047` | 162, 29 nodes in 300 s | optimal in 27.7 s, 1 node |
| `neos-960392` | −229, 9 nodes | optimal in 19.4 s, 1 node |
| `n2seq36q` | 63000 | 57000 |
| `neos-827175` | 116.00153 | 116.00153 |

On `n2seq36q` the try at the bound, 52,000, finds nothing, since the optimum
is 52,200; the try halfway finds 57,600, and the pool's crossover takes it to
57,000. On `neos-827175` neither try finds a point.

The first form ran right after the root's first jump. There it closed
`neos-1122047` and `neos-960392` as well, but its one try spent the whole share
at the bound and left nothing for halfway, and `n2seq36q`'s better point from
RINS came after it. Starting the jump from the incumbent instead of the LP's
point loses `neos-1122047`.

## Only where the jump found the first point

Run after every root, the tries put two MIPLIB 3 models past twice their
baseline's work: `gen` at 2.8x and `misc06` at 2.1x. On both, lock rounding
found the root's first point, and the jump under the row found nothing:
`gen`'s incumbent is already its optimum, 0.23 above the bound, and on
`misc06` neither try finds one. On `neos-1122047`, `neos-960392`,
`n2seq36q` and `neos-827175` the first point is the jump's. A model where
the jump finds the first point is one it can move in, so the tries now run
only there.

## The reading

The 33 models `02-542/` solved and the 8 of `TODO.md` ran with 02-491's
`run.sh`, 300 s each, one thread, three at a time, 13 GB (`run/record.txt`,
`run/list.txt`). 37 of the 41 close: the 33, `ex9` and `ex10` from `02-543/`,
`neos-1122047` in 30.2 s and `neos-960392` in 20.7 s. None of the 33 is lost.
Against `02-542/record240.txt`, the times that move by more than a few
seconds:

| | before | now |
|---|---|---|
| `cbs-cta` | 6.8 s | 123.0 s (`02-543/`'s rows that repeat) |
| `neos-1582420` | 9.5 s | 16.5 s |
| `ns1116954` | 119.6 s | 133.6 s |
| `neos-860300` | 43.9 s | 50.0 s |
| `supportcase6` | 36.5 s | 42.5 s |
| `swath1` | 139.4 s | 129.7 s |
| `air05` | 26.9 s | 19.9 s |
| `neos8` | 46.4 s | 25.9 s |

Of the 240 this makes 37 solved against 33. The other 199 were not read
again; they were open before, so the count can only be higher.

## Checks

`tests/test_mip.c` has a new test: nine binaries under two equality rows,
where the root's jump finds 50 and the jump under `c·x ≤ 36` finds the
optimum, 36, at the root. On a cycle of nine binaries where each pair of
neighbours needs one, lock rounding finds the first point and the tries do not
run. One test that pinned ZI rounding's count on `knapsack_rows(4, 25, 1)`
moved, from 646 runs to 633.

## Gates

On a snapshot of the code: `make test` and `make sanitize` pass. `make
miplib J=2` reads 0 regressed and 14 trees at other nodes, 0.878x the
baseline's work geometric and 0.900x in total; against `02-543/`'s 1.014x
and 0.994x, from `bell5` 0.83x to `gt2` 1.23x, `p0201` and `p0282` 1.14x,
which puts `p0282` at 1.97x its baseline. `make netlib netlib-infeas J=12` and
`make netlib-kennington J=2` read 0 regressed. `make miplib2017` solves the
same 10 of 30, `gen-ip054` in 1.44x the work; of the 20 at the work limit,
`mad`, `neos-2657525-crna` and `tr12-30` end with worse incumbents.

The tries sharing one jump's share in all, instead of two, close both models
as well, but take `bell5` to 3.2x its baseline, 67,983 nodes against 20,389.
