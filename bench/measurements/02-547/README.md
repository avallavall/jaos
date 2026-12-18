# 02-547: no rows joined for repeating each other; local branching where the nodes are slow

`n2seq36q` was the last of the eight models of `TODO.md` whose bound is the
optimum: 56200 at 300 s against 52200 (`02-546/`). It needs two things, a
bound at 52200 and a point at 52200, and two changes give them.

## The bound: the rows that repeat each other stay

Its root LP is 52000, on the objective's grid of 200. Before `02-543/` the
first round of root cuts lifted it to 52199.99999999, which the grid makes
52200, the optimum; since `02-543/` it stays at 52000 through six rounds. The
lift is the Gomory cuts': with every other family off, 94 Gomory cuts reach
it, and with Gomory off it stays at 52000. `02-543/`'s step that joins a row
whose coefficients repeat another's drops 94 of `n2seq36q`'s rows, and that
moves the root's optimal basis on a degenerate vertex to one whose Gomory
cuts lift nothing (`02-546/`).

None of the models `02-543/` was read on needs the step: `ex9`, `ex10` and
`neos-3402294-bobin` close without it, in 4.2 s, 30 s and 32 s, and `cbs-cta`,
which it slowed from 6.8 s to 123 s, takes 43 s. The step is gone
(`bench/refusals.txt`, `mip-presolve-parallel-rows`). Without it MIPLIB 3
reads 0 regressed, 0.9985x the work geometric, and MIPLIB 2017's gap sum
(`02-328/m17sum.py`) 8.742 against 8.798, with the same 10 solved.

## The point: local branching once the nodes cost a whole solve

`n2seq36q`'s node relaxations take 20,000 to 37,000 dual iterations, as many
as solving them from nothing, against 3,371 for the root's first relaxation;
the tree gets about 25 nodes in 300 s. RINS every 10 nodes reaches 56200.
Local branching at 10 flips reaches 52200 within a few nodes, but on by
default it puts 15 of MIPLIB 3's 24 past twice their baseline, where a node
takes a few iterations and its trees of 1000 nodes cost more than the whole
tree.

So it runs, when `--local-branching` is not set, only once the node
relaxations average four times the iterations of the root's first
relaxation and of the relaxation's rows (`MIP_LOCAL_BRANCHING_SLOWER`), at 10
flips (`MIP_LOCAL_BRANCHING_SLOW`). On `n2seq36q` the first node past the
root takes 25,232 iterations against 3,371 and 2,594 rows, 7.5 times, local
branching starts at node 2, and finds 53800, 52600 and the optimum 52200 at
nodes 3 to 5: optimal in 65 s, 5 nodes. At 20 flips it ends at 52400 in 300 s.

The first form asked for once, not four times. It fired on four MIPLIB 3
models whose nodes take 1.02 to 1.3 times their root's first relaxation,
`mod008`, `l152lav`, `dcmulti` and `misc06`, and put them at 3.8x, 2.6x,
2.5x and 2.3x their baseline. At four times it fires on none of MIPLIB 3.

## The reading

The 40 models solved in `02-546/` and `n2seq36q` ran with 02-491's `run.sh`,
300 s each, one thread, three at a time, 13 GB (`run/record.txt`,
`run/list.txt`). All 41 close: `n2seq36q` in 67.6 s, 5 nodes. Against
`02-546/run/record.txt`, the times that move by more than a few seconds:

| | before | now |
|---|---|---|
| `neos-860300` | 57.1 s, 7,527 nodes | 265.9 s, 28,159 nodes |
| `irp` | 13.1 s | 24.4 s |
| `bobin` | 21.4 s | 32.3 s |
| `ex10` | 22.0 s | 30.0 s |
| `cbs-cta` | 122.0 s, 6,011 nodes | 43.4 s, 2,701 nodes |
| `ns1116954` | 133.9 s | 114.7 s |
| `neos-960392` | 19.9 s | 8.0 s |
| `air05` | 23.3 s | 18.5 s |

Local branching does not run on `neos-860300`; its tree moves with the rows
that are no longer joined, as `cbs-cta`'s did the other way, and alone it
closes in 202 s. Of the 240 this makes 41 solved.

## Gates

On a snapshot of the code: `make test`, `make sanitize` and `make
python-test` pass; `make miplib J=2` reads 0 regressed and 12 trees at other
nodes, 0.9985x the work geometric; `make netlib netlib-infeas J=12` and `make
netlib-kennington J=2` read 0 regressed; `make miplib2017` solves the same 10
of 30, with the gap sum at 8.741 against 8.798.

## Checks

`tests/test_mippresolve.c` loses the test of the joined rows; the random
models with repeated rows still agree with and without the MIP presolve.
`tests/test_mip.c`: mutation takes the market split of seed 4, since without
the joins seed 13 closes in 22 nodes before mutation runs.
