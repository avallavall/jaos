# 02-571: points for the MIPs whose bound is already there

Eleven models of MIPLIB 2017's 240 that `02-570/` left open for want of a
good point, or of any. One thread, at most three at a time, on a machine in
use, so what closes is given in work units. The rule was that a model counts as
closed when it closes in 300 s on two of the three seeds of
`02-551/seeds.patch`. That patch seeds only crossover, mutation and DINS, which
these models hardly run: on four of the seven the three seeds are one run, to
the last work unit. So each was also read with its rows and columns in two
other orders (`02-551/permute.py`), and that is the reading to trust. Both are
in the table at the end.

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

When the step drops no row and fixes no column, what it added is taken back. It
cost `ns1116954` its close: 102 binaries joined, nothing dropped, 1,667 cuts at
the root where there were 874, and no point in 300 s. Taken back it closes in
4.50e10, as before. The rule changes three of the 36 models known to gain an
entry: that one, `neos-1171737` and `roll3000`. `ns1116954` closes only as its
file is written. In two other orders it stays open, before this folder and
after it.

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

## Rows that say the same, and columns written as the rest of a row

`physiciansched6-2` never had a point, and its root's bound was 46,622 of
49,324. Rows such as `y <= x` and `x <= y`, or `y <= x` and `x <= 2y`, tie
thousands of columns to one another, and nothing in the MIP presolve read them.
Four steps, each the reason for the next:

- the coefficient of a binary in a one-sided row is lowered until the row can
  just be met with it at 0, so `x <= 2y` becomes `x <= y`;
- two opposite rows whose sides meet become one equality;
- an equality that holds the others at one end for each side of a binary makes
  them follow it;
- an integer column with coefficient 1 or -1 in an equality is written as the
  rest of it.

| | rows and columns before | after | |
|---|---|---|---|
| `physiciansched6-2` | 16,365 by 8,405 | 7,015 by 4,475 | the root's bound reaches 49,324 |
| `neos-1445765` | 2,556 by 20,587 | 1,001 by 2,102 | closes in 1.5e11, 17,762 nodes |
| `mzzv42z` | 9,196 by 10,379 | 9,079 by 6,684 | open |

**When the last step runs** decides it. Before the tries of each binary, it
leaves them less to fix, and `piperout-08` falls from a bound of 124991 to
116371. After the rows that exclude each other are joined, those join 23
binaries on `physiciansched6-2` in place of 346, and it closes in one of three
orders. Between the two, both close in all three.

**What it must not touch.** A row that says exactly one of its binaries is 1 is
a clique to the tree and its searches. Written away with no limit, `enigma`
takes 52.7x the work and `csched008` loses its only point at 1e10. The rows
that `physiciansched6-2` needs have 3 or 4 binaries, those that do harm 5 or
more, so the limit is 4. With 3 it closes in one order of three.

## A jump at every node until there is a point

With its bound at the optimum `physiciansched6-2` still had no point: a node
took 12,000 iterations and 100 s went in 19 nodes. A tree with no point did not
perturb its solves, for `app1-1`'s sake (`02-567/`). It now does from a mean of
1,000 iterations, and 113 nodes fit where 19 did. The feasibility jump, which
ran at the root alone, runs at every node until there is a point, under 10% of
the work. It finds the optimum itself on two of the three orders.

| tried first, `physiciansched6-2`'s three orders | |
|---|---|
| a search under a row that holds the objective 0.1% or 1% over the bound | no point |
| RENS at the nodes | infeasible at once, or at its limit |
| a jump every five nodes with no cap | one order of three |

`timtab1` takes another path with it: over five orders at 1e10 its best point
is better on two and worse on three.

## `ns1208400`, which still has no point

| tried | work units | nodes | point |
|---|---|---|---|
| a row that holds the objective at the optimum, 2 | 4.74e10 | 22 | none |
| the same with the objective zero | 4.83e10 | 16 | none |
| both again with all that landed | 3.34e11, 3.30e11 | 2376, 2901 | none |
| the search for a point at the bound, first form, two searches | 2.72e10 of 1.18e11 | 39 | none |
| all that landed: perturbed nodes, a jump at each, four searches | 3.08e11 | 4120 | none |

The bound is 0 from the root and the optimum is 2, so no point sits at the
bound and that search cannot find one. The late root adds 319 to 472 cuts and
leaves the bound where it was. The presolve's new steps change nothing: 1984
rows and 2883 columns with them and without. The nodes did get cheaper, 4,120
in the work that 354 took. `fhnw-binpack4-4` has no point to find,
being infeasible: 57,008 nodes in 1.26e11 work units, against 49,105 in 9.70e10
before, and its bound stays at 0.

## A node solve that fails

`unitcal_7`'s tree ends at node 692, where a solve of strong branching fails,
and the model starts again without the MIP presolve. Setting the node aside
with its bound, after solving it once more from nothing, keeps the tree going
to node 773 in 300 s, with a worse point and a worse bound (19703849 and
19521734, against 19698224 and 19541787). It is refused
(`node-solve-again-from-nothing`).

Three of the node programs that fail there show why. JAOS calls all three
infeasible and HiGHS ends all three optimal. `jaos verify` proves two of them
infeasible in exact arithmetic, and `jaos relax` finds at most 1e-10 to give.
So the answer is exact and the margin is rounding. A node pruned on such a
margin could hold the optimum. That is `TODO.md`'s J45.

## The reading

300 s, one thread. Work units, nodes.

| | as written | order 1 | order 2 | seeds 0, 1, 2 |
|---|---|---|---|---|
| `fiball` | 1.11e9, 1 | 1.38e9, 1 | 1.19e9, 1 | all, one run |
| `piperout-08` | 8.99e9, 693 | 6.10e9, 714 | 5.90e9, 202 | all, one run |
| `piperout-27` | 5.64e9, 584 | 6.17e9, 673 | 7.09e9, 453 | all |
| `nursesched-sprint02` | 4.10e10, 73 | 3.55e10, 55 | 4.46e10, 54 | all, one run |
| `physiciansched6-2` | 2.17e10, 6 | 5.87e10, 57 | 2.65e10, 25 | all, one run |
| `neos-1445765` | 1.50e11, 17762 | 1.67e11, 17306 | 9.31e10, 9689 | all, two runs |
| `neos-1171448` | 6.28e10, 600 | -308.33, bound -309 | -307.5, bound -309 | all, 600 nodes each |
| `mik-250-20-75-4` | 5.11e10, 525874 | 5.41e10, 558524 | -52301, bound -52413 | all, three runs of 3.1e10 to 7.6e10 |

So six close in any order. `neos-1171448` closes by the rule and not by the
orders: its bound is -309 from the root and its points come from sub-MIPs, one
step at a time, so it is one good path and not a fix. Nothing here was aimed at
`mik-250-20-75-4`. In `02-570/` it ended at 4.19e10 work units, short of the
5.11e10 it takes, on a machine with more to do.

`after.txt` has the 50 that closed and the 19 that HiGHS or SCIP close inside a
minute, read again at 300 s, three at a time. The rest of the machine used 0.06
cores on average and at most 1.05. All 50 close, and 8 of the 19: 58 of the 240.
`ns1116954` and `roll3000` were read again after the merge learnt to take back
what drops nothing.

| still open | best point, bound | in `02-570/` |
|---|---|---|
| `mzzv42z` | -19310, -20922 | -15202 |
| `unitcal_7` | 19698224, 19541788 | 19768533, 19468459 |
| `fhnw-binpack4-4` | none: it is infeasible, and only a proof closes it | the same |
| `ns1208400` | none, bound 0 | the same |

`mzzv42z`'s point hangs on the order of the file. The presolve's four steps and
the jump at every node lose it 1,140 as written and gain it on the other two,
and the bound is better on all three. The optimum is -20540:

| `mzzv42z`, 300 s | as written | order 1 | order 2 |
|---|---|---|---|
| before those steps | -20450, bound -20942 | -19270, -21002 | -16452, -21012 |
| with them | -19310, bound -20922 | -19510, -20904 | -20370, -20972 |

## Checked

`fuzz.py` solves small covering, packing, assignment and defined-cost models
with everything on, against no cuts, no heuristics and no MIP presolve. 8,000
models agree, 888 of them with rows widened and 1,810 with a cost found whole.
With the late root forced and the search at every node, 12,000 more agree: the
search ran on 102 and found the point on 48.

The presolve's four steps have their own family there, small whole models with
opposite rows, equalities and loose knapsacks: 2,500 agree, 1,462 with rows
joined, 557 with columns replaced, 1,223 with coefficients lowered and 718 with
columns that follow. 2,500 more over every family agree too.

MIPLIB 3 has none regressed and reads 1.00x over its 24. The presolve costs more
where the root closes the model, 1.62x on `air03` and 1.51x on `mod010`, and
eight trees change: `dcmulti` 0.58x, `l152lav`
0.71x, `p0201` 0.73x, `blend2` 0.74x, `bell3a` 1.00x, `stein45` 1.06x, `bell5`
1.07x and `misc07` 1.33x. The 30 of MIPLIB 2017 at 1e10 solve the same 12, at
1.16x of the work, most of it `enlight_hard`, which goes from 46,000 units to
234,000; `mas76` is back at 1.00x.

Taking back a merge that drops nothing leaves the records of MIPLIB 3, of those
30 and of Netlib as they were, and 2,000 more models of `fuzz.py` agree.
