# 02-522: MIPs solved with no tolerances

J19. `--exact` proved linear programs and refused any model with integer
columns. It now proves a MIP whose only discrete structure is integer
columns, by a second tree (`src/exactmip.c`; the method is in
`docs/methods.md`). The floating-point solver is not touched: the new tree
runs only under `exact`.

## MIPLIB 3

`m3.sh` solves the 24 of `make miplib` with `--exact-decimal`, so that 0.1
is 1/10, one thread, 60 s, two at a time (`miplib3.txt`).

23 of the 24 are proved, and each objective is the known optimum. A node
is closed by a bound, by a ray, or goes to the exact simplex, which may
close it or branch.

| instance | exact objective | nodes | by a bound | by a ray | solved exactly | s |
|---|---|---|---|---|---|---|
| `bell3a` | 219607579/250 | 55959 | 0 | 3 | 27988 | 44.05 |
| `misc07` | 2810 | 45467 | 17602 | 5011 | 122 | 41.05 |
| `stein45` | 30 | 46861 | 23431 | 0 | 1 | 19.02 |
| `blend2` | 1519797/200000 | 5081 | 186 | 96 | 2261 | 14.17 |
| `gen` | 56156681359/500000 | 2691 | 0 | 617 | 735 | 11.11 |
| `egout` | 5681007/10000 | 90395 | 0 | 41135 | 4065 | 8.63 |
| `dcmulti` | 188182 | 1479 | 0 | 27 | 716 | 3.33 |
| `l152lav` | 4722 | 715 | 323 | 35 | 1 | 2.47 |
| `mod008` | 307 | 10735 | 5368 | 0 | 1 | 1.49 |
| `misc06` | a ratio of 41 digits | 109 | 0 | 0 | 57 | 1.43 |
| `rgn` | 2054999981/25000000 | 4293 | 1694 | 0 | 461 | 1.17 |
| `lseu` | 1120 | 22961 | 11220 | 261 | 1 | 1.06 |
| `misc03` | 3360 | 1151 | 428 | 128 | 21 | 0.68 |
| `khb05250` | 106940226 | 1837 | 919 | 0 | 1 | 0.53 |
| `p0201` | 7615 | 865 | 433 | 0 | 1 | 0.48 |
| `mod010` | 6548 | 173 | 87 | 0 | 1 | 0.46 |
| `air03` | 340160 | 3 | 2 | 0 | 1 | 0.44 |
| `stein27` | 18 | 3899 | 1950 | 0 | 1 | 0.41 |
| `p0282` | 258411 | 1807 | 769 | 135 | 1 | 0.36 |
| `gt2` | 21166 | 589 | 295 | 0 | 1 | 0.06 |
| `p0033` | 3089 | 1975 | 332 | 656 | 1 | 0.06 |
| `flugpl` | 1201500 | 3211 | 248 | 1344 | 16 | 0.04 |
| `enigma` | 0 | 1 | 1 | 0 | 1 | 0.01 |

`bell5` stops at 60 s with its exact bound at 8608417.95 against 8966406.49:
the second tree has no cuts. On `bell3a`, `egout`, `gen` and `dcmulti` the
duals never give a bound that closes a node, and the exact simplex closes
every leaf that the ray does not.

Read as doubles, `flugpl` is infeasible: its rows are equations with
coefficients such as 0.9 over whole columns, and the double nearest 0.9 is
not 9/10. The floating-point answer, 1201500, holds only within a
tolerance. Under `--exact-decimal` it is proved.

## Against every integer point

`tests/test_exactmip.c` builds 400 random models of 2 to 5 columns, some
continuous, with coefficients in tenths read as decimals or as doubles, and
solves each integer point's linear program exactly. The tree gives the same
status and the same rational on all, and on 40,000 more with another seed.

## What sets the size of the tree

Branching on the most fractional column, `gt2` did not end in 1,089,111
nodes and 60 s; by pseudocosts it ends in 589. `flugpl` as doubles goes
from 71,441 nodes to 31,625, `p0033` from 7,805 to 1,975 and `lseu` from
67,825 to 22,961; `egout` grows from 60,787 to 90,395.

## Gates

`make test`, `make sanitize` and `make python-test` pass, and `make miplib
J=2` reads 0 regressed and 0 at other nodes.
