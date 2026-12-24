# 02-572: the eleven models HiGHS or SCIP close in under a minute

## Nodes pruned by rounding (J45)

`unitcal_7`, 300 s, one thread, every node program the tree prunes as
infeasible written out and given to HiGHS 1.15.1:

| run | nodes pruned | HiGHS agrees | HiGHS: optimal | HiGHS: unknown |
|---|---|---|---|---|
| the file's order | 130 | 130 | 0 | 0 |
| the file's order, failed nodes re-solved from nothing | 116 | 114 | 2 | 0 |
| rows and columns in order 1 | 417 | 415 | 0 | 2 |
| rows and columns in order 2 | 394 | 394 | 0 | 0 |

For the four doubtful nodes the original model was solved inside the node's
branching bounds, carried back through the MIP presolve's column map. HiGHS and
SCIP both find all four infeasible, at node 0. As a control, two of the boxes
were moved to where the optimal solution has the same columns: SCIP closes one
at the optimum, 19635558.244, and has that point in the other when its 60 s end.

So no pruned node held a point, and the prune stays as it is. The smallest sum
of violations of the four node programs is 2e-11 to 7e-9, under the feasibility
tolerance, and `jaos verify` proves three of them infeasible in exact
arithmetic.

## A pool of cuts that hold in the whole tree

SCIP closes `neos-911970` in 1,083 nodes. Run without its aggregation cuts or
without its cut pool it does not in 60 s, 12,769 and 75,850 nodes. JAOS took
307,340 nodes to 300 s and its bound stood at 54.239 of 54.76.

The tree now looks for c-MIR, aggregated MIR and tableau MIR cuts at its nodes,
over the root's bounds, and every node reads the pool they fill
(`docs/methods.md`). `node-pool-scan` in the refusals was this with cuts of one
row only.

| `neos-911970`, 300 s | nodes | bound | work units |
|---|---|---|---|
| before, the file's order | 307,340 | 54.239 | open |
| after, the file's order | 2,785 | 54.76 | 1.43e10, closed |
| after, order 1 | 1,593 | 54.76 | 1.23e10, closed |
| after, order 2 | 1,140 | 54.76 | 6.56e9, closed |

The first form summed the Gomory cuts of a node, which hold only below it, into
cuts it then used everywhere. No answer in the table's models was wrong, but of
90 random models of `tests/test_nodepool.c` two were. Those rows stay out now,
and the test fails if they come back in.

What set the rules, all in work units against the code before:

| | MIPLIB 3, 24 models | `neos-911970` in order 2 | `neos5` |
|---|---|---|---|
| from the first node, no local cuts | 1.45x | not read | not read |
| from the first node, with them | 1.19x | not read | not read |
| from node 100, stops at 0.3 after 25 searches | 1.03x | closed or open with the search's share | 1.40x |
| stops at 0.2 after 50 | 1.01x | closed | open at 9.4x |
| stops also when a search finds under two cuts | 1.06x | closed | 1.04x |
| waits as the late root does, and under two cuts must match branching | 0.976x | closed | 1.04x |

Taking only cuts deeper than 0.01, 0.03 or 0.1 leaves `neos-911970` open at
54.49, 54.28 and 54.18. Leaving out cuts of more than 200 or 1,000 coefficients
leaves `neos-2978193-inde` open where it closed: the tableau's cuts, 3,775
coefficients each, are the ones that lift it.

On closed models whose tree passes 100 nodes and has mixed rows:

| | work, times the code before |
|---|---|
| `binkar10_1` | 0.69x |
| `cbs-cta` | 0.80x |
| `h80x6320d` | 0.91x |
| `mas76` | 1.38x |
| `mik-250-20-75-4` | 0.33x |
| `n5-3` | 1.37x |
| `neos-1171448` | 0.63x |
| `neos-860300` | 0.89x |
| `neos17` | 1.14x |
| `neos5` | 1.04x |
| `pg` | 0.54x |
| `swath1` | 0.65x |

`app1-1`, `markshare_4_0`, `pk1` and `rmatr100-p10` read 0.96x to 1.05x.

At 1e10 work units the 2017 set closes the same models and its gap sum goes
from 7.57 to 7.25: `timtab1` from 0.38 to 0.12, with a point at 785,376 where it
had 1,087,616, `graphdraw-domain` from 0.42 to 0.38 and `neos-911970` from 0.014
to 0.008. `glass4`, `supportcase26`, `assign1-5-8` and `neos-3627168-kasai` lose
0.002 to 0.018.

## Local branching has a limit

On `neos-2978193-inde` with its rows and columns in order 2, one slow node
started local branching, whose first tree took 24 times what the solve had
spent, and whose second ran again for a point better by 2e-14: 99.5% of 300 s.
A local branching tree may now take four times what the solve has spent, and it
runs again only for a point that is better by more than the gap. `n2seq36q` and
`irp`, the two models it was made for, take up to 3.1 and 0.4 times.

## Bounds that hold with a binary at 1 and at 0

SCIP lifts the root of `istanbul-no-cutoff` well past JAOS's, and it needs both
its cuts and its probing: 14,700 bounds, then 48,000 lowered coefficients.
JAOS tried binaries at both sides only to rule one side out, and followed only
integer columns. Now it follows the continuous ones too and keeps the bounds
both sides leave.

| `istanbul-no-cutoff`, 300 s | root | bound | nodes |
|---|---|---|---|
| before | 59.26 | 119.68 | 941 |
| after | 76.69 | 149 | 621 |

At 200 s the tree without them stands at 94.26 and with them at 134.40.

Kept on every model, 23 of the 69 change. Two that closed stay open
(`neos-1171448`, `hypothyroid-k1`) and `triptim1` takes 7.3 times its work.
What tells them apart is how many coefficients each bound lowers after the first
round:

| | bounds | coefficients | each |
|---|---|---|---|
| `piperout-08` | 157 | 915 | 5.8 |
| `istanbul-no-cutoff` | 1,634 | 7,690 | 4.7 |
| `roll3000` | 309 | 1,124 | 3.6 |
| `neos-1171448` | 2,457 | 4,914 | 2.0 |
| `piperout-27` | 680 | 797 | 1.2 |
| the other 18 | 1 to 13,296 | 0 to 69 | under 0.6 |

Under 3 the presolve now starts again without them, and the tree is the one of
before: 1.00x, 1.04x and 1.02x on the three above. `piperout-08` takes 0.76x.

`roll3000` closes with them at 12,890, its optimum, in 4,227 nodes and 9.82e10
work units, where 300 s left its bound at 12,588.8. With its rows and columns in
two other orders it stays open, at 12,539.8 and 12,819.3 with points at 13,121
and 12,905, so it does not count as closed.

## The whole symmetry, and ties by rows

`neos-950242` is 24 alike channels. HiGHS closes it in 14 nodes. JAOS's search
for symmetries stopped at 1,000 times the model's size with 9 generators; the
whole group takes 4,792 times and has 23, which put every column in an orbit.
It now goes on when what it has already moves half of the integer columns.

Then the tree still hung on the order of the file. Its columns tie by the
hundred, at 0.5 with no pseudocost, and the first in the file won. As written
those are the columns in 105 to 153 rows. In order 1 they are columns in 7 to
13, and at node 100 the bound was 1.25 against 2.5. On a model nine tenths
symmetric the column in more rows now wins a tie.

| `neos-950242`, 300 s | as written | order 1 | order 2 |
|---|---|---|---|
| before | 597 nodes, bound 2 | 200, bound 1 | 165, bound 2 |
| the whole group | closed at 795, 1.18e11 | 417, bound 2 | 400, bound 3 |
| and ties by rows | closed at 107, 2.40e10 | 225, bound 2 | 237, bound 3 |

It closes in one order of three, so it does not count as closed. The optimum is
4; the other two have it as their point or end at 6.

The open rows stopped on the clock, on a machine in use (Windows at 33 %), so a
free machine would take them further. The closed rows are work and do not change
with the load.

The third search on every model whose second ran out costs `neos-1171448` 3.09x
and `air05` 1.43x and gives `n2seq36q` 0.43x: their columns are hardly
symmetric, and orbital branching over many generators only moves the tree. The
tie rule on every model reads 1.010x on MIPLIB 3, with `p0282` at 1.53x; only on
the very symmetric ones 1.001x, with `misc03` at 1.22x and `stein27` at 0.81x.
`neos-911970` still closes in its three orders (1.34e10, 1.05e10, 1.34e10) and
`cod105` takes the same 8 nodes.

Scoring a column by the sum of its whole orbit, since the zero side of the
branch fixes all of it (Ostrowski and others, 2011), is worse: the bound of
`neos-950242` is still 1 after 500 nodes.

## A sub-MIP that ran out of search frees more columns

RINS fixes the columns on which the incumbent and the relaxation agree. On
`mzzv42z` that is 93% of them, and what is left ends in 1 to 45 nodes at a
tenth of the work it may take, two times in three with nothing. On `unitcal_7`
it is 80%, and the sub-MIP stops at its work limit in its first node.

A sub-MIP that searched all it had and found nothing better now makes the next
one free 1.5 times as many columns, taken along the rows from the ones already
free. One that stops at a limit goes back a step, never under the columns that
disagree.

The first form also went under them, and waited for a budget of twice what the
last sub-MIP spent. The points below are after the same work in each row, so
the load of the machine does not count.

| model, work | order | optimum | before | both ways | only wider |
|---|---|---|---|---|---|
| `mzzv42z`, 1.2e11 | as written | -20540 | -17920 | -18880 | **-19640** |
| | 1 | | -19120 | **-19980** | -19950 |
| | 2 | | **-20370** | -19570 | **-20370** |
| `unitcal_7`, 7.0e10 | as written | 19635558 | **19703764** | 19706454 | **19703764** |
| | 1 | | **19699644** | 19723195 | **19699644** |
| | 2 | | **19732824** | 19752862 | **19732824** |
| `roll3000`, 1.3e11 | as written | 12890 | closed, 9.82e10 | closed, 7.76e10 | closed, 9.82e10 |
| | 1 | | 13132 | not read | 13132 |
| | 2 | | 13114 | not read | 13114 |
| `timtab1`, 3.5e10 | as written | 764772 | 764772 | not read | 764772 |
| | 1 | | 774858 | not read | **764772** |
| | 2 | | 764772 | not read | 764772 |

Only wider is what the tree does. No point is worse. `unitcal_7` and `roll3000`
end at the same nodes, bound and point: at most one of their sub-MIPs widens. The bound of `timtab1` in order 1 pays for its point: 688392
against 702255.

MIPLIB 3 reads 0.983x, `l152lav` 0.53x and `misc07` 1.33x. MIPLIB 2017 closes
the same models at 1e10 and its gap sum goes from 7.2775 to 7.2756.
`neos-911970` still closes in its three orders, at 1.16e10, 1.04e10 and 1.34e10.

Both ways is worse on `unitcal_7` in its three orders and leaves `neos5` open at
1e10, where it closed.

Freeing by reduced cost does not work on `mzzv42z`. With the integer columns of
least reduced cost at the root free, from 15% to 85% of them, and the rest fixed
at the rounded relaxation, all seven models are infeasible: 7,702 of the 11,717
have a reduced cost of 0, so it does not tell them apart.

## Budgets the tree's heuristics do not use

Crossover, and mutation with DINS, may take 5% of the tree's work each. On
`mzzv42z` they take 0.2% between them, since they wait 100 and 200 nodes and its
nodes are dear. The dive that propagates its roundings takes 22% on `unitcal_7`
against a share of 5%: at the late root it may take half of the root's work, and
it finds nothing.

Two changes, each read alone after 7.0e10 of work: a heuristic under a tenth of
its share waits 10 nodes and not 100 or 200, and the late root's dive keeps to
the 5%.

| model | order | now | unused share | shorter dive |
|---|---|---|---|---|
| `unitcal_7` | as written | **19703764** | 19726617 | 19704088 |
| | 1 | 19699644 | **19653695** | 19715029 |
| | 2 | **19732824** | 19764829 | **19732824** |
| `mzzv42z` | as written | -18850 | **-19380** | -18800 |
| | 1 | **-19890** | **-19890** | -18600 |
| | 2 | **-20370** | -20340 | -20340 |

The first is better in two of six and worse in three; the second is better in
none. Neither lands. The point these models end with moves more with the order
of the file than with either change.

## The 69 models at 300 s

The 58 that closed and the 11 that did not, read again with the code of all of
the above, one thread each. The 58 all close, and four of the 11:

| model | as written | order 1 | order 2 | counted |
|---|---|---|---|---|
| `neos-911970` | closed, 1.16e10 | closed, 1.04e10 | closed, 1.34e10 | yes |
| `roll3000` | closed, 9.82e10 | open at 2.5e11, 12550 / 13121 | closed at 1.97e11, open at 300 s | no |
| `neos-950242` | closed, 2.46e10 | open at 2.5e11, 3 / 4 | open at 2.5e11, 3 / 6 | no |
| `neos-2978193-inde` | closed, 1.21e11 | open at 2.5e11, -2.4158 / -2.38806 | open at 2.5e11, -2.4185 / -2.38806 | no |

The open ones give bound / point. A closing counts when two orders of three
repeat it, so the 58 become 59. The other three close as their files are
written, and 62 of the 69 do.

Whether the bound rises where they stay open, against the code of `02-571/`
after the same 2.5e11 of work:

| model, bound | optimum | order | before | now |
|---|---|---|---|---|
| `neos-950242` | 4 | as written | 2 at 1.99e11 | closed at 2.46e10 |
| | | 1 | 1 | 3 |
| | | 2 | 2 | 3 |
| `neos-2978193-inde` | -2.38806 | as written | -2.41852 at 2.36e11 | closed at 1.21e11 |
| | | 1 | -2.41852 | -2.41584 |
| | | 2 | -2.41852 | -2.41852 |

`neos-950242` rises in the three. `neos-2978193-inde` does in two, and in order
1 by a tenth of its gap; its pool takes half of the work or more, and the tree
goes from 58,560 and 9,297 nodes to 2,593 and 1,914. In order 2 the point of
`neos-950242` is worse, 6 against 4.

What is still open, with the reading before this folder's (`02-571/`):

| model | optimum | point before | point now | bound before | bound now | work now |
|---|---|---|---|---|---|---|
| `mzzv42z` | -20540 | -19310 | -20430 | -20922 | -20922 | 1.91e11 |
| `unitcal_7` | 19635558 | 19698224 | 19694713 | 19541788 | 19581200 | 1.15e11 |
| `timtab1` | 764772 | 772421 | 764772 | 696738 | 740846 | 8.92e10 |
| `istanbul-no-cutoff` | 204.0817 | 204.0817 | 204.0817 | 119.68 | 157.70 | 1.38e11 |
| `seymour1` | 410.7637 | 410.7637 | 410.7637 | 409.950 | 409.803 | 1.65e11 |
| `ns1208400` | 2 | none | none | 0 | 0 | 2.92e11 |
| `fhnw-binpack4-4` | infeasible | none | none | 0 | 0 | 1.77e11 |

The bound of `seymour1` is the one of the group that did not move: at the same
1.649e11 of work the code before gives 409.8034 and this one 409.8028. The
earlier 409.950 is after 1.98e11. None of the group's three attempts reaches it:

| attempt | on `seymour1` |
|---|---|
| a pool of cuts | 24 cuts in 50 rounds, 4.2 of lift at 240 nodes against 83.6 from branching; stops at node 436 |
| bounds both sides of a binary leave | the presolve ends with the same 4,699 rows and 1,186 columns |
| the whole symmetry | 0.073 of its integer columns move, under the half that asks for it |

The machine was in use for the first pass: Windows at 69% on average and Blender
running a third of the time, with two or three solves at once. Load can only
cost a closing, never give one, so what closed stands, and the seven that did
not were read again, three at once, with no render running at the start (Windows
at 50% on average, the three solves in it). The table of the open models is that
second pass.

On the 58, the work is 1.050x the reading before in the geometric mean.
`mik-250-20-75-4` takes 0.29x, `pg` 0.58x and `neos-1171448` 0.63x; `neos8`
1.76x, `ex10` 1.68x and `n5-3` 1.55x. `app1-1` takes 28 times. The bounds two
sides of a binary leave do it: its bound still reaches the optimum by node 600,
and the point comes at node 11,009 where it came at 1,067. In the other two
orders it goes from open with no point after 82,057 nodes to closed at 1.43e10,
and from 1.27e9 to 4.60e9. So it closes in three orders where it closed in two,
and costs more in the two.
