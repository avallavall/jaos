# 02-519: three costs the work units did not show at the root

J36. 02-518 leaves eight of 02-516's 17 instances at the root at 300 s
(`list8.txt`). This folder splits their roots by piece and by function,
and takes out three costs that no work unit charged. Every change keeps
the results, the work and the trees: only the seconds move.

## The eight roots

`root8.sh` runs 02-514's split build on them with one node and 1200 s,
three at a time (`root8-read.txt`, seconds; `root8-pieces.txt` adds each
piece's work).

| instance | root | largest pieces |
|---|---|---|
| snp-02-004-104 | 305 | cut rounds' re-solves 105, jump 62, sub-MIP 44 |
| triptim1 | 338 | root LP 86, re-solves 77, pump 56 |
| ex9 | 364 | jump 139, re-solves 65 |
| uccase9 | 374 | re-solves 116, pump 71, jump 60 |
| radiationm40-10-02 | 423 | jump 113, dive 94, root LP 74, pump 70 |
| k1mushroom | 429 | strong branching 80, sub-MIP 66, dive 65, symmetry 65 |
| neos-3402294-bobin | 437 | strong branching 127, sub-MIP 125, re-solves 90, symmetry 69 |
| neos-4413714-turia | 563 | sub-MIP 321, re-solves 101, jump 97 |

WSL has no `perf`, so `prof.c` is a sampling profiler loaded with
`LD_PRELOAD`: it takes a backtrace every 10 ms of CPU time, and
`profread.py` counts the samples by function, on its own and with its
calls. `profrun.sh` runs it; `profile-INSTANCE.txt` is each root.

## The mean of the pseudocosts

A column with no pseudocost yet takes the mean of the columns that have
one. `pseudocost` computed that mean again for every such column, which
is quadratic in the columns. On `neos-4413714-turia`'s root
`select_branch` and `pseudocost` took 220 s of 602, almost all inside its
sub-MIP. The mean is now computed once per selection, and only when a
column asks for it.

## The symmetry search's keys

A refinement pass sorts the keys of every vertex's neighbours, to split
the cells that hold several vertices. A vertex alone in its cell cannot
be split, so its keys are no longer built; the work charged stays what it
was. The keys are sorted by runs and merges (`key_sort`,
`SYM_SORT_RUN`) and not by `qsort`.

`symrun.sh` runs the search alone, HEAD against the change, on 21
instances (`symsmall.txt`, `symbig.txt`): the generators, the orbits, the
work and their hash agree on all, and none is slower.

| instance | before, s | after, s | |
|---|---|---|---|
| uccase9 | 3.97 | 0.17 | 23x |
| air03 | 0.88 | 0.04 | 20x |
| ex9 | 5.99 | 0.36 | 17x |
| k1mushroom | 46.3 | 4.0 | 11.7x |
| square41 | 12.6 | 4.6 | 2.7x |
| neos-3402294-bobin | 49.7 | 21.8 | 2.3x |

`symsweep.sh` sweeps the run length (`symsweep.txt`).

## The Gomory round

A tableau row and the cut it gives were kept dense: each cut cleared and
walked all the columns about nine times, whatever it touched.
`jm_tableau_row` now marks the positions it writes, and `gomory_round`
walks and clears only those and the columns of the cut. The order of the
sums is the same, ascending.

On `neos-4413714-turia` the round took 50 s of the root's 602, 20 of them
in `cut_finish`.

## The roots

`root8pair.sh`, HEAD against the three changes, the root alone, one
thread (`pairroots.txt`). Status, work, objective and bound agree.

| instance | before, s | after, s | |
|---|---|---|---|
| neos-4413714-turia | 530 | 315 | 1.69x |
| neos-3402294-bobin | 465 | 364 | 1.28x |
| k1mushroom | 385 | 329 | 1.17x |

## At 300 s

`pair.sh`, HEAD against the change, three solves at once, on 02-516's 17
(`pair17-record.txt`) and 02-491's 20 (`pair20-record.txt`).

`neos-3988577-wolgan` reaches 2 nodes against 1 and `rd-rplusc-21` 10
against 8. `snp-02-004-104` leaves the root in both legs: its root takes
305 s in `root8-read.txt` and 288 under the profiler, so it ends about
where the limit falls. Seven of the 17 stay: `ex9`, `triptim1`, `uccase9`,
`radiationm40-10-02`, `k1mushroom`, `neos-4413714-turia` and
`neos-3402294-bobin`. In the same 300 s `square41` does 1.42x the work,
`neos-3402294-bobin` 1.33x, `neos-3988577-wolgan` 1.14x,
`neos-4413714-turia` 1.12x and `k1mushroom` 1.10x; the lowest, `ex9`,
reads 0.989x.

Of the 20, the 19 that HEAD solves are solved with the same nodes,
objective and work. `nw04` takes 5.7 s against 43.6, `irp` 38.9 against
87.2, `neos-2987310-joes` 43.9 against 59.1 and `air05` 35.6 against 46.9.

`swath1`, open in HEAD's leg, ends out of memory in the other: the tree
goes faster and reaches `pair.sh`'s cap of memory at 271 s. `swath.sh` runs
both to the same node with no cap (`swath.txt`): at 20,000 and at 59,741
nodes the two print the same and peak at the same memory, 1.11 and 3.30
GB, in 58 s against 96 and 164 against 266.

## Gates

`make test`, `make sanitize` and `make python-test` pass. `make netlib
netlib-infeas J=12`, `make netlib-kennington J=2` and `make miplib J=2`
read 0 regressed and 0 at other nodes, and `make miplib2017` writes the
same `bench/results/miplib2017.txt`.

## What is left on the eight

With the calls it makes, the LU factorization is the largest function on
three of the roots: 135 s of 288 on `snp-02-004-104`, 158 of 393 on
`radiationm40-10-02` and 215 of 442 on `k1mushroom`. `proflines.py` gives
a function's own samples by source line. On the first two more than half
of the factorization's own time is `compact_pivot_row`, reaching the
columns of the pivot row to read one value in each; on `k1mushroom`
`col_update` takes 119 s. The jump is the largest on `ex9`, 141 s of 351.
