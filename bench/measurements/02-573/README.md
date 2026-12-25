# 02-573: a second order for the models that close in one

`02-572/` left `app1-1` closing at 28 times the work it took, and three models
that close as their files are written and not in the two other orders of
`02-551/permute.py`: `neos-950242`, `roll3000` and `neos-2978193-inde`. One
thread, at most two processes at a time with builds and tests in them, on a
machine in use, so everything here is work units.

## `app1-1`: a point from its five columns

Its bound reaches the optimum, -3, by node 600, and its point came at node
11,009. Every row hangs on five continuous columns that sum to 1: 1,225 linear
functions of them fall in 25 groups, and a binary is 1 when its function is the
least of its group. With the five held the rest is settled. Of 4,000 random
values of the five, 75% complete to a point and 7.7% to an optimum.

What was tried after the bound has stood still for some nodes, 6e9 at most each (the first row has no limit):

| | as written | order 1 | order 2 |
|---|---|---|---|
| before | 3.50e10 | 1.43e10 | 4.60e9 |
| the tree dives, 200 nodes after | open | open | open |
| the tree dives, 500 nodes after | open | open | open |
| the feasibility jump at each node, the objective held at the bound | open | 2.87e9 | open |
| the same, a tenth of the work each | open | 3.61e9 | 3.50e9 |
| the same, inside the node's bounds | open | 1.39e9 | 3.55e9 |
| the same, and an LP ends the jump's best point | open | 1.35e9 | open |
| **the five columns held at the relaxation's values** | **9.6e8** | **8.0e8** | **9.2e8** |

The jump spends its budget in 200 moves: each one prices five columns that sit
in 1,175 rows. It ends with 8 to 17 of the 25 groups unsettled.

The sub-MIP that holds them runs on a model where at most 1% of the columns are
continuous, have no cost and sit in 5% of the rows each. By the files of
MIPLIB 3 and the two sets of MIPLIB 2017 those are `app1-1` and `app1-2`, once
the presolve has left its integer columns as such: `traininstance2` and
`traininstance6` have such columns in their files, and the tree finds that they
are whole. Eleven models with a column like that were read with it and without
it at 2e10, and the answer is the same on all.

`swath1` meets it too, after its presolve. There the sub-MIP runs its 500 times
for nothing and moves the path:

| `swath1`, closed in all | as written | order 1 | order 2 | order 3 |
|---|---|---|---|---|
| before | 1.08e10 | 1.43e10 | 7.94e9 | 1.28e10 |
| with it | 1.83e10 | 1.21e10 | 8.36e9 | 1.33e10 |

The runs themselves take 2.6% of the work as written. Of the 62 models of the
last section, it runs on `app1-1` and `swath1` alone.

On random models of the shape, 20 to 25 groups of 15 to 49, it gives the
incumbent in 18 of 24.

## `neos-2978193-inde`: eight centres that are one

324 customers are served by 64 centres of capacity 10, five to three of them
open in each of eight sets of eight. The centres come in eight groups of eight
that charge every customer the same. Only how much a group sends counts, so
its eight capacity rows add up to one, and 20,736 flows become 2,592.

| | as written | order 1 | order 2 |
|---|---|---|---|
| before, to 2.5e11 | 1.19e11 at 300 s | open | open |
| propagation at every node (attempt 1), to 1.5e11 | 1.19e11, 2,059 nodes | open, 1,683 nodes | open, 1,069 nodes |
| **the alike rows merged in the presolve (attempt 2)** | **1.29e7, 1 node** | **9.83e6, 1 node** | **9.77e6, 1 node** |

HiGHS 1.15.1 takes 1,720 nodes; its root's bound does not leave the first
relaxation, -2.4185, and neither did JAOS's. With the rows merged the MIR cuts
over the eight rows lift it to the optimum, -2.388062: a cut over one centre in
place of eight says how many of the group must open.

Merging moves nothing: a sum split by the share of each open centre meets every
row again, whole or not. The presolve alone was run on every file of MIPLIB 3
and of the two sets of MIPLIB 2017, 50 s each. Besides this model it merges
rows of `neos-848589`, 81 to 34, whose point at 3e10 goes from 5,636,297 to
5,181,063 with the bound at 0 in both. 25 files do not finish their presolve in
that time.

A first form merged rows with one continuous column as well, in
`irish-electricity`, `physiciansched3-3`, `physiciansched6-2`, `sp150x300d` and
`uccase9`. Those are parallel arcs with a variable upper bound each, and the
network cuts read them one by one: on random Steiner trees with parallel arcs
the cuts stopped appearing. Those rows stay.

## `neos-950242`: a branch's orbit, carried through the rows

It is 24 alike channels, and every integer column is in an orbit. A branch
fixes a whole orbit, and until now each node learnt what follows from that by
solving its relaxation. Four passes of the bounds through the rows say it
first.

| | as written | order 1 | order 2 | order 3 | order 4 | order 5 |
|---|---|---|---|---|---|---|
| before | 2.46e10 | open at 2.5e11, 3 / 4 | open at 2.5e11, 3 / 6 | open at 1.2e11, 2 / 4 | open at 1.2e11, 3 / 4 | open at 1.2e11, 3 / 7 |
| **four passes at each node** | **8.75e10, 385 nodes** | **3.91e10, 131** | **5.06e10, 126** | **1.81e10, 55** | **3.51e10, 95** | **4.49e10, 105** |

The order it already closed in costs 3.6 times more; the other five close. Its
root still ends at 1 where HiGHS's gives 2: the late root adds 93 to 3,614 cuts
and does not move it in any order. That gap was left as it is.

Which trees propagate took two attempts:

| propagates when | what it does elsewhere |
|---|---|
| the root's first relaxation takes 1e7 or more (attempt 1) | loses `neos-1445765`, 1.50e11, and `roll3000`, 9.82e10, both open at 2e11; `neos-1171448` 1.74x, `supportcase6` 1.32x; `n2seq36q` 0.38x, `neos-860300` 0.69x |
| nine tenths of the integer columns are in orbits (attempt 2) | `neos-911970` 1.78x, 1.17x and 1.36x in three orders; MIPLIB 3 0.989x |
| **both** | nothing in the closed models: only `cod105` meets the two, in the same 8 nodes |

`ns1208400`, open, meets them too: at 4e10 it has no point with the passes or
without. The other open models of the 240 were not read.

## `roll3000`: three attempts, and it stays

It closes as written at 9.82e10 and in order 2 at 1.97e11. Read in three more
orders, it closes in order 3 at 9.87e10 and is open at 1.2e11 in orders 4 and 5.

**Propagation at each node.** With `--propagate 4` it closes as written at
9.14e10 and in order 2 at 7.95e10, which is a second order inside 1.5e11. It
does not count: order 3, which closed, ends open at 1.2e11, and so do 4 and 5;
order 1 is open at 1.5e11. That is two of six, as before. With the passes
starting one node later the file as written stays open at 2e11; with the
sub-MIPs left out as well, it and order 2 stay open at 1.2e11. Which orders
close changes with each form and how many does not grow.

**More strong branching**, `MIP_PROBE_SHARE` at 30 and 60% in place of 10%, all
with the propagation, at 1.2e11 (order 1 at 10% ran to 1.5e11):

| bound of 12,890 | order 1 | order 3 | order 5 |
|---|---|---|---|
| 10% | 12843 | 12645 | 12585 |
| 30% | 12622 | 12808 | 12666 |
| 60% | 12599 | 12727 | 12653 |
| 10%, the optimum given as the cutoff | 12571 | 12556 | 12537 |

The last row says that the point is not what is missing: the bound is.

**More families in the late root.** Where it ends, by what it separates beside
Gomory and MIR cuts:

| | as written | order 1 | order 3 |
|---|---|---|---|
| nothing | 12494 | 12425 | 12483 |
| cliques | 12443 | 12468 | 12494 |
| zero-half | 12494 | 12411 | 12397 |
| flow covers | 12494 | 12425 | 12483 |
| hull cuts | 12490 | 12460 | 12503 |
| the bounds a binary at 0 and at 1 implies on the other columns | 12494 | 12428 | 12479 |
| the five | 12488 | 12460 | 12405 |
| the five, 100 rounds | 12501 | 12460 | 12466 |

HiGHS 1.15.1 ends its root at 12,619 and closes in 616 nodes. SCIP's root gives
12,572, and without one family at a time it falls most without its MIR cuts
(12,276), its Gomory cuts (12,322) and its aggregation (12,323), all of which
JAOS has. Its zero-half cuts (12,524) and strong Chvatal-Gomory cuts (12,508)
give less each; JAOS's zero-half cuts add two or three rows at most, and it has
no strong Chvatal-Gomory cuts.

## The closed models at 300 s

The 59, and the three models in their three orders, read again with the code of
all of the above. One thread, one solve at a time and nothing else of ours
running; Windows took 1.07 cores on average.

The 59 all close with the answer they had. 57 do the same work to 1%; `app1-1`
takes 0.028x and `swath1` 1.69x.

| model | as written | order 1 | order 2 | counted |
|---|---|---|---|---|
| `neos-950242` | closed, 8.75e10, 126 s | closed, 3.91e10, 60 s | closed, 5.06e10, 77 s | yes |
| `neos-2978193-inde` | closed, 1.29e7, 0.03 s | closed, 9.83e6, 0.03 s | closed, 9.77e6, 0.03 s | yes |
| `roll3000` | closed, 9.82e10, 147 s | open, 12542 / 13121 | open, 12854 / 12897 | no |

The open ones give bound / point. A closing counts when two orders of three
repeat it, so the 59 become 61. The closest to the limit is `neos-1445765`, at
187 s. On the 43 models with the same work and 10 s or more, the seconds are
0.72x those of `02-572/` in the geometric mean: a machine less in use, not a
faster solver.
