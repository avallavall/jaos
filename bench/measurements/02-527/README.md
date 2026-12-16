# 02-527: convex quadratic programs solved over the rationals

J19 had no exact answer for a quadratic objective. `--exact` now proves one,
with or without integer columns, and writes the proof
(`docs/methods.md`, `docs/format-support.md`).

## Maros-Meszaros

`read.sh` on the 138 with `--exact --exact-decimal`, three at a time, 120
seconds each (`maros-meszaros.txt`): 128 prove, 107 of them in under a second
and all together in 454 seconds. Every exact objective agrees with the
catalogue's to its digits. On `hs51`, `hs268` and `s268` the catalogue has
8.9e-16 and 5.7e-7, and the optimum is 0.

The floating-point answer names the right sides on 77 of the 128. 10 take 1
to 10 exact pivots, 27 take 11 to 100, and 14 more, 452 at most (`boyd2`).

The ten without a proof:

| model | what stops it |
|---|---|
| `values` | not convex, refused before the solve |
| `cvxqp1_l`, `cvxqp2_l`, `cvxqp3_l` | a singular matrix in one piece of 10,000 rows, with no exact proof of convexity |
| `cont-201`, `dtoc3` | the digits of the optimality system pass 512 MiB |
| `cont-200`, `cont-300`, `exdata` | 120 seconds |
| `stadat1` | 1000 exact pivots |

## What did not work first

Two ways to repair a wrong guess were built and dropped on the way. Principal
pivots on the least index that fails (the criss-cross rule) went round on
`qadlittl`, 1000 pivots from a guess with three wrong signs. Pivots on the
largest failure with a ratio test solved it in 10 and stalled on `qbrandy`,
`qcapri`, `qstair`, `qetamacr` and `stadat1`. The parametric walk takes 6 on
`qadlittl`, 51 on `qbrandy` and 14 on `qstair`, and leaves `stadat1` alone.

## Checks

`qpfuzz.py` writes random QPs with free, boxed and fixed columns, ranges and
singular matrices, solves each with and without `--exact`, gives the proof to
`jaos check` and to `tools/proofcheck.py`, and changes one number of it twice:
1,200 models, no disagreement. `02-525/treefuzz.py` with a third argument adds
a quadratic objective to its MIPs: 480 models, none either.
`tests/test_exactqp.c` compares integer QPs with the exact solve of every
integer point, to the last bit of the objective.

`tests/data/mip_prop_window.mps` ends optimal in floating point and infeasible
over the rationals: one of its equality rows misses by 4.1e-8 at the only
integer point near it.
