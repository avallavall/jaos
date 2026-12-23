# 02-569: three things that had got worse since November

A comparison of every reading of `bench/` with those of 2026-11-19 (7b5784ac)
showed three that had gone the wrong way. Two were the code's, and one was the
harness's.

## A solve from a basis paid for presolve it does not use

`make warm` solves a Netlib model, moves one bound and solves again from the
basis. The second solve takes one to three pivots on most models. Its work was
1.286x November's in geometric mean over 92 models, with the same pivots on 88.

The column passes of `02-529/` run on every solve and are undone when they do
not remove a tenth of the model, and the aggregator's second stage of `02-550/`
does the same. A cold solve does not notice them. A re-solve of one pivot did
little else.

Neither runs now when a simplex starts from a basis on the model. The barrier
and PDLP do not use that basis, and keep both. A MIP's nodes never ran them.

| work, geometric mean | over this morning | over November |
|---|---|---|
| Netlib, without the column passes | 0.810 | 1.042 |
| Netlib, without the second stage either | **0.774** | **0.996** |
| Kennington, 12 models | **0.670** | |

No model of Netlib takes another pivot, and no cold solve moves. On Kennington
`pds-20` reads 1.91x: 14 pivots in place of 13, on the larger model that the
second stage would have shortened. That is 5.4e7 where its cold solve is 1.5e9.

## `boyd2` spent four fifths of its time ordering

The convex QP `boyd2` left the 20 s of the comparison between September and
December, with the same 270 iterations and nearly the same work.
`02-540/` blamed the machine. The three versions, one after the other on the
same day, one thread, two readings each:

| code | seconds |
|---|---|
| September, f7b65c9 | 19.1, 19.3 |
| November, 7b5784ac | 23.0, 22.8 |
| this morning, ff9c3cad | 24.9, 24.6 |
| now | 5.3, 5.3 |

A profile gives the minimum degree ordering 82% of September's time, 78% of
November's and 74% of this morning's: two orderings of 10 to 14 s. `boyd2` has
two columns of 93,262 entries and four rows of 5,328 to 10,992. Each stays in
the graph to the end, and the ordering read its whole list again at every pivot
that touched it.

AMD orders such rows and columns last. The conic solver has done it since `02-254/`, with
`CHOL_DENSE`, and the barrier's augmented system did not ask for it. It does
now. The two orderings take 0.5 s.

Work over the 137 models of Maros-Meszaros: 0.970x in geometric mean and 0.951x
in total. Ten models move, all of them down, and no answer does:

| model | work | | model | work |
|---|---|---|---|---|
| `boyd2` | 0.148 | | `qstandat` | 0.849 |
| `dualc8` | 0.452 | | `qforplan` | 0.936 |
| `dualc5` | 0.604 | | `ksip` | 0.944 |
| `dualc2` | 0.679 | | `dual3` | 0.995 |
| `dualc1` | 0.731 | | `exdata` | 0.998 |

## The small QPs are no slower

The comparison of 2026-12-23 read the QPs under 1 ms at six times September's
seconds. The median of 21 solves of each, in milliseconds:

| model | September's code | now | September's, run from `/mnt/c` | now, run from `/mnt/c` |
|---|---|---|---|---|
| `cvxqp1_s` | 0.34 | 0.37 | 1.36 | 1.24 |
| `dual4` | 0.58 | 0.60 | 1.57 | 1.55 |
| `hs21` | 0.01 | 0.07 | 0.87 | 1.27 |

The two codes take the same. A binary on the Windows disk loads its pages during
the solve, which costs about 1 ms. The comparison scripts now warn when they run
from there, and the QP one was taken again from Linux's own disk.

## Gates

Netlib, the infeasible set, Kennington, MIPLIB 3, MIPLIB 2017, CBLIB, and the
barrier, PDLP and concurrent readings come out byte for byte as they were. The
primal reading moves on `pilot87`, by 0.003% of its work.
`warm-kennington.txt` was of September and is taken again.

The QP comparison was read twice. The first time Clp stopped on `cont-101` at
20 s, a model it closed in 17.5 to 17.8 s on four solves in a row afterwards, so
that reading was dropped whole. In the second JAOS solves 136 of the 138, with
`boyd2` the one gained, and the others solve what they did.
