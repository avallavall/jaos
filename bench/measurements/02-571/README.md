# 02-571: points for the MIPs whose bound is already there

Eleven models of MIPLIB 2017's 240 that `02-570/` left open for want of a
good point, or of any. One thread, at most three at a time, on a machine in
use, so what closes is given in work units. A model counts as closed when it
closes in 300 s on two of the three seeds of `02-551/seeds.patch`.

## A cost that an equality defines

The cost of `fiball` is one continuous column, and an equality gives it as a
sum of whole columns. The objective step did not see it was whole, so the
root's jump looked for a point at 137.07 instead of 138, the optimum. A
continuous column that an equality gives from whole columns, with a whole side
and whole coefficients over its own, now counts as whole.

`fiball` closes at node 1 in 1.78e9 work units. It ended at 142 after 300 s, with its bound at 137.07.

MIPLIB 3 changes the trees of `bell3a` (0.99x), `bell5` (1.07x) and `misc07`
(1.19x). On `mas76` nothing new is found, but the work of looking moves the
moment its late root is tried from node 957 to 859, and the tree goes from
340,785 nodes to 526,204: 1.53x.

## Rows that exclude each other's binaries

HiGHS closes `nursesched-sprint02` at its root. Its presolve widens the rows
that let one binary be 1 with every binary that other rows exclude from all of
theirs, and drops the rows that end inside another. JAOS did not. A Python
script that rewrote the file showed what it was worth before the C was written:
`nursesched-sprint02` and `neos-1171448`, both a point away for 300 s, closed.

| | rows joined | rows dropped | before | after |
|---|---|---|---|---|
| `nursesched-sprint02` | 291,320 binaries | 330 | 72, bound 58 | 58, 6.5e10, 137 nodes |
| `neos-1171448` | 252 binaries | 693 | -308, bound -309 | -309, 6.3e10, 600 nodes |

`merge.txt` has what the step does and costs on the 33 of the 240 where it adds
an entry: the presolve alone, without the solve. MIPLIB 3 changes one tree,
`p0201`, at 0.81x.

## A search for a point at the bound

Both `piperout` reach a bound equal to the optimum and stay a point away. With
one more row, the objective at most the bound, any point is an optimum, and the
reduced costs of the new root narrow most columns to one value. The MIP
presolve of what is left does the rest: `piperout-08` goes from 6,072 columns to
336, and the search takes 6.4e7 work units of 4.8e9.

What was tried on the way:

| | |
|---|---|
| the objective at zero in that model, with the row | closes 1 of 6 permuted files in 2e10, against 6 of 6 with the objective kept |
| columns not narrowed by reduced costs | 8.9e8 work units instead of 6.2e7 |
| rounding with propagation, 3,000 tries, the columns that failed first tried first | none on `nursesched-sprint02`: they die at 80% to 90% of the columns |
| fixing what is fixed on the whole optimal face | 2.7e9 work units and not done after four of its LPs |
| a second search inside the first, from its own late root | no point in 2.7e9 |

The solves of the late root did not perturb their costs, and on
`nursesched-sprint02` each took 2,000 to 25,000 iterations, most of them on
the same objective. Perturbing after 50 such steps, as the nodes do, takes that
late root from 5.4e10 to 1.13e10 work units, `piperout-08`'s from 1.79e9 to
6.5e8 and `piperout-27`'s from 1.16e9 to 9.4e8.

| | before | after |
|---|---|---|
| `piperout-08` | 159621, bound 125055 | 125055, 4.8e9, 843 nodes |
| `piperout-27` | 11862, bound 8124 | 8124, 5.7e9, 587 nodes |

MIPLIB 3 reads 1.08x on `misc07` and 1.03x on `stein45` with the search against
without it. The 30 of MIPLIB 2017 at 1e10 solve the same 12, the gap sum goes
from 8.532 to 8.608 with the three changes, and the solved ones take 1.06x,
half of it `mas76`.

## Checked

`fuzz.py` solves small covering, packing, assignment and defined-cost models
with everything on, against no cuts, no heuristics and no MIP presolve. 8,000
models agree, 888 of them with rows widened and 1,810 with a cost found whole.
With the late root forced and the search at every node, 12,000 more agree: the
search ran on 102 and found the point on 48.
