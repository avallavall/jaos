# 02-528: the optimum of a conic model enclosed between two rationals

J19 had no exact answer for cones and quadratic rows. Their optimum is often
irrational, so `--exact` proves a bound on each side instead: an exact point
and exact multipliers (`docs/methods.md`, `docs/format-support.md`).

## CBLIB

`read.sh` on the 29 continuous instances with `--exact --exact-decimal`, three
at a time, 200 seconds each (`cblib.txt`): 12 get both bounds. The reference value lies between them in 11,
and `qssp30`'s, given to eight digits, is 8e-7 above the upper one.

| instances | distance between the bounds | over 1 + abs(optimum) |
|---|---|---|
| `nb_L2`, `nb_L2_bessel` | 1.5e-6 | 6e-7, 1.4e-6 |
| `qssp30`, `sched_50_50_scaled` | 1.9e-5, 1.4e-5 | 2.5e-6, 1.6e-6 |
| `chainsing-1000` (3) | 1.3e-5 to 4.3e-5 | 4e-7 to 1.4e-6 |
| `nb` | 4.0e-5 | 3.8e-5 |
| `chainsing-10000` (3) | 1.3e-4 to 4.3e-4 | 4e-7 to 1.4e-6 |
| `sched_50_50_orig` | 4.6e-2 | 1.7e-6 |

The seventeen without bounds:

| instances | what stops them |
|---|---|
| `nql30` | no exact point: the equality rows depend on each other but for the rounding of their data |
| `sched_200_100` (2) | no exact point within the five steps |
| `nb_L1` | no exact multipliers: the dual has no interior |
| `chainsing-50000` (3), `nql60`, `nql90`, `nql180`, `qssp60`, `qssp90`, `qssp180`, `sched_100` (4) | 200 seconds |

## What did not work first

Rounding the interior point's answer and correcting the equality rows over any
nonsingular set of columns moves some columns by far more than they have room
for: the correction has to be spread over the columns by their room first, and
only what rounding leaves is solved exactly.

A column of a cone with bounds of its own broke the multipliers at first. Its
slope belongs partly to the cone and partly to the bound, so the file carries
the part a cone member leaves to its own sides.

## Checks

`cnfuzz.py` writes random conic models with an interior on both sides, solves
each with `--exact`, compares the floating-point objective with the bounds,
gives the proof to `jaos check` and to `tools/proofcheck.py`, and changes one
number of it twice: 857 models with an optimum and 1,712 changed proofs, no
disagreement, one model left without multipliers and no gap over 2.9e-6.
