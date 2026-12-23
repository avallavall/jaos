# 02-540: the comparison with other solvers, taken again on 0.7.2

The readings of `bench/compare/` were of September and November, and the conic
one had no solver made for cones beside JAOS. They were taken again on
2026-12-17, on one thread with nothing else running. The tables are in
`bench/compare/README.md`, written from `bench/compare/results/`.

| | before | 0.7.2 |
|---|---|---|
| Netlib LPs, time over HiGHS, Clp, SoPlex | 1.81x, 1.62x, 0.60x | 1.55x, 1.31x, 0.50x |
| MIPLIB 3 at 20 s, time over HiGHS, SCIP | 1.02x, 1.07x | 0.84x, 0.86x |
| MIPLIB 2017's 30 at 20 s, solved | 5; HiGHS 8, SCIP 8 | 8; 8, 8 |
| Maros-Meszaros at 20 s, solved | 133; HiGHS 96, Clp 119 | 132; HiGHS 96, Clp 119 |
| CBLIB's 29 at 20 s, within 1e-6 | 27; SCIP 2 | 27; Clarabel 16, ECOS 17, SCIP 2 |

The three MIPs of 2017 that closed since are `markshare_4_0`, `pk1` and
`gen-ip054`, which neither HiGHS nor SCIP closes in 20 s.

The QP that went is `boyd2`. It took 19.1 s in September and takes 23 now, for the
same 270 iterations and the same work units. This note blamed the machine, and
it was the code: September's takes 19.1 s on the same day that this one takes 24
(`02-569/`).

## What was wrong with the harness

- **The clock.** WSL's wall clock ran ahead and was set back 1.9 s every 32 s
  (`clock.py`: three steps in 100 s, and none of the monotonic clock). JAOS
  reads the monotonic one and the others the wall one. By the host's time the
  monotonic one runs some 6% fast, for every solver alike. The first LP run gave
  HiGHS -1.30 s on `fit2p` and -0.17 on `pilot87`, and the minimum of three runs
  picks such a time out. `bench/compare/one_clock.c` is preloaded into every
  other solver and answers with the monotonic clock: no step in 100 s.
- **The threads.** `run-mip.sh` and `run-qp.sh` promise one thread, and JAOS has
  taken every core by default since `02-492/`. Both now pass `--threads 1`. The
  November readings are older than that default.

## The cones

Clarabel 0.11.1 and ECOS 2.0.14, at their default tolerances of 1e-8. Both are
faster than JAOS where all reach 1e-6 of the reference. On the others they stop
farther off, or say they are almost done: Clarabel on `nql`, `qssp` and
`sched`, and ECOS on `chainsing` and `sched`. Counting an answer within 1e-4,
and those called almost solved, Clarabel has 28.

Over the models both end, JAOS takes 1.26x Clarabel's iterations (24 models) and
1.02x ECOS's (17), and an iteration costs it 1.6x and 2.0x. The gap is in the
iteration.

## A reader that scanned every pair

The first QP run stopped `exdata` on its 20 seconds after 0.4 s of solving. Its
file has 1.1 million pairs, and for each one the MPS reader scanned all those
before it: 157 seconds to read 40 MB. The LP, QPLIB and OSiL readers did the
same, and `jaos_set_quadratic` compared every two entries of a column. A hash of
the pairs and one mark per row replace them, and the file reads in 0.5 s. No
answer was wrong. Before `02-494/` the limit did not count the read, so the
September reading did not show it.

`tests/test_quadratic.c` writes and reads a dense Q of 400 columns in the four
formats.
