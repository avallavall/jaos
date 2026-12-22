# 02-555: the comparison with other solvers after 02-541 to 02-554

The readings of `02-540/` were of release 0.7.2. The LP, MIP and conic ones were
taken again on 2026-12-22 at `fc22b7bb`, on one thread, one solve at a time and
nothing else running. The records say "uncommitted changes" because each run saw
the result files of the one before it; the code was the commit's. The QP one was
not repeated.

| | 0.7.2 | now |
|---|---|---|
| Netlib LPs, time over HiGHS, Clp, SoPlex | 1.55x, 1.31x, 0.50x | 1.42x, 1.16x, 0.44x |
| Netlib LPs, iterations over them | 1.16x, 1.02x, 0.48x | 1.10x, 0.98x, 0.46x |
| `stocfor3`, over HiGHS and Clp | 6.2x, 5.5x | 2.8x, 2.3x |
| MIPLIB 3 at 20 s, time over HiGHS, SCIP | 0.84x, 0.86x | 0.83x, 0.85x |
| MIPLIB 2017's 30 at 20 s, solved | 8; HiGHS 8, SCIP 8 | 8; 8, 8 |
| CBLIB at 20 s, time over Clarabel, ECOS where both reach 1e-6 | 1.86x, 2.06x | 1.75x, 1.83x |

On the 30 of 2017, `binkar10_1` closes in 9.8 s and `pk1` no longer does: it
took 18.8 s, and now reaches the 20 s after 178,222 nodes, of the 181,911 its
tree has had since `02-547/`.

On the models both solvers end, JAOS takes 1.25x Clarabel's iterations and 1.01x
ECOS's, and an iteration costs it 1.49x and 1.77x. JAOS's iterations are those of
`bench/results/cblib.txt`.
