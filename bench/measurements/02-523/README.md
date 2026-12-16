# 02-523: the exact tree takes every discrete structure, and sends fewer nodes to the exact simplex

J19, after 02-522. The exact tree refused SOS sets, semi-continuous columns
and indicator rows, and on `bell3a`, `egout`, `gen` and `dcmulti` no bound
from the duals ever closed a node.

## A side for the columns with none

Those four have columns with no upper bound. A dual that is off by rounding
leaves such a column a tiny reduced cost of the wrong sign, its least over
the box is minus infinity, and the node goes to the exact simplex. The rows do bound these columns. Before the tree starts, passes over
the rows derive the missing sides over the rationals and round them outward
to a double (`EXACT_MIP_IMPLIED`). They hold at every integer point, so they
serve the bound and the ray of any node; the nodes' linear programs do not
change.

## Fixing by the root's reduced costs

With an incumbent, an integer column whose exact reduced cost takes the
root's exact bound past the incumbent within k steps is held within k steps
of its side.

## The structure

A semi-continuous column branches on zero or its range, and a set on one of
its members. An undecided indicator row is out of the linear program, and
its column branches when the point breaks the row. A node's exact vertex is
taken as an incumbent only when all of it holds with no tolerance.

## MIPLIB 3

`m3.sh` is 02-522's, on the same 24 at 60 s (`miplib3.txt`). Those whose
time or exact solves move the most, 02-522 against this:

| instance | nodes | solved exactly | s |
|---|---|---|---|
| `bell3a` | 55959 to 56575 | 27988 to 15 | 44.05 to 9.77 |
| `blend2` | 5081 to 3467 | 2261 to 1 | 14.17 to 2.35 |
| `egout` | 90395 to 90395 | 4065 to 2 | 8.63 to 4.07 |
| `gen` | 2691 to 4539 | 735 to 9 | 11.11 to 8.96 |
| `dcmulti` | 1479 to 1479 | 716 to 4 | 3.33 to 0.98 |
| `l152lav` | 715 to 527 | 1 to 1 | 2.47 to 2.85 |
| `mod008` | 10735 to 7379 | 1 to 1 | 1.49 to 1.18 |

The machine was shared and more loaded in this reading than in 02-522's.
23 of the 24 are proved with the same rationals as there, and `bell5` is
open with its bound at 8608841.32. `gen` takes more nodes in less time; what
moves its tree was not read.

## Against every choice

`tests/test_exactmip.c` builds 300 more random models, each with a
semi-continuous column, a set of type 1 or 2 over three columns and an
indicator row, and solves every choice of them exactly. The tree gives the
same status and the same rational on all, and on 20,000 more with another
seed; the 400 models with integer columns alone still agree, and 10,000 more.

## Gates

`make test`, `make sanitize` and `make python-test` pass, and `make miplib
J=2` reads 0 regressed and 0 at other nodes.
