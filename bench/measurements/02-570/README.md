# 02-570: the 26 large MIPs another solver closes in a minute and JAOS did not

`models.txt` holds the models of MIPLIB 2017's 240 that HiGHS or SCIP closes
in under a minute and JAOS left open in 300 s. The backlog said 25: it is 26
with `neos-911970` and `timtab1`, which `02-567/` read again and lost.

One thread, 300 s, three at a time, on a 12-thread machine in use.

## What stops them

`before.txt`, the code of 0.8.0:

| cause | models | |
|---|---|---|
| already closes | 3 | `h80x6320d`, `neos-1171448`, `dano3_3` |
| a loose incumbent | 11 | `pg`, `piperout-08`, `piperout-27`, `nursesched-sprint02`, `fiball`, `roll3000`, `mzzv42z`, `neos-1445765`, `unitcal_7`, `neos-911970`, `timtab1` |
| the optimum without its proof | 9 | `nu25-pr12`, `neos17`, `hypothyroid-k1`, `mik-250-20-75-4`, `neos-950242`, `neos-2978193-inde`, `n5-3`, `istanbul-no-cutoff`, `seymour1` |
| no point | 3 | `fhnw-binpack4-4`, `physiciansched6-2`, `ns1208400` |
| stuck at the root | 0 | |

The first two causes share one below them. HiGHS closes `pg`, `piperout-08`,
`piperout-27`, `nursesched-sprint02`, `mzzv42z`, `hypothyroid-k1` and
`physiciansched6-2` at its root, with a bound near the optimum and then a
sub-MIP. JAOS's root bounds are far lower:

| | JAOS, root | HiGHS, root | optimum |
|---|---|---|---|
| `neos17` | 0.0007 | 0.137 | 0.150 |
| `n5-3` | 6756.8 | 7784 | 8105 |
| `nu25-pr12` | 53507.8 | 53766 | 53905 |
| `pg` | -9352.1 | -8680.3 | -8674.3 |
| `piperout-08` | 107719 | 124955 | 125055 |
| `physiciansched6-2` | 46621.9 | 47410.8 | 49324 |

## The late root

More rounds of cuts at the root give the first four. At the root of every
model they cost too much: MIPLIB 3 has 7 of 24 past 2x, `enigma` 7.0x,
`p0201` 4.7x and `misc03` 4.4x. So they wait until the tree has spent what they
may cost (`docs/methods.md`, "The late root").

| | before, 300 s | with the late root |
|---|---|---|
| `n5-3` | bound 7868.9 of 8105 | closes in 13 s, 1,941 nodes |
| `neos17` | bound 0.1439 of 0.1500 | closes in 15 s, 20,760 nodes |
| `nu25-pr12` | bound 53860 of 53905 | closes in 39 s, 6,287 nodes |
| `pg` | -6809.8, bound -9023.8 | closes in 161 s, 32,558 nodes |
| `piperout-27` | 9882, bound 7598 | 8124, the optimum, bound 7790 |
| `nursesched-sprint02` | bound 56 of 58 | bound 58 |
| `roll3000` | 13400, bound 12398.8 | 13145, bound 12491.6 |
| `unitcal_7` | 19723871, bound 19514902 | 19702326, bound 19553243 |

`mik-250-20-75-4` and `neos-911970` drop the new root: their trees are past it
by then. `late-root.txt` has the 26. `sweep.txt` moves each constant alone.

**Checked.** `force.py` makes the late root run at the first chance and take
every result. `fuzz.py` then solves 40,000 small models, lot sizing and mixed
rows, with it and with no cuts at all: 16,211 trees start again and no answer
differs.

## Nodes that cost as much as the root

On `mzzv42z` a branch takes some 300 iterations. The four cuts of a node then
took 19,468, because their solve did not perturb its costs as the node's own
does (`02-564/`). With the same rule it takes 1,930.

The nodes also ran the LP presolve until the 50th, and at 9,360 iterations a
node there was no 50th for a long time. Now the tree stops as soon as the sum
that the 50 would have to reach is reached. In 100 s `mzzv42z` goes from 34 nodes
to 174 and from -11450 to -15110, and `neos-1445765` from 9 nodes to 42 and
from -3677 to -9997.

MIPLIB 3 reads 0.990x geometric and 0.986x in total with nothing past 2x, and
the 30 of MIPLIB 2017 at 1e10 solve the same 12, with the gap sum at 8.566
against 8.560.

## Probing that stopped too soon

HiGHS closes both `piperout` at its root, from a presolve that fixes 800
binaries ours leaves free. Ours tried them and gave up: it stops after 50
sizes of work with nothing fixed, and `piperout-08` goes 555 before the fix
that opens the rest, `piperout-27` 479. The limit is now 600 where a row mixes
a free binary with another kind of column. On pure set partitioning it stays
at 50, because there probing fixes nothing and `air03` would take 4.8x.

| | root before | root now | late root now | optimum |
|---|---|---|---|---|
| `piperout-08` | 107719 | 124991 | 125055 | 125055 |
| `piperout-27` | 7539.3 | 8058.7 | 8124 | 8124 |

## A point for a root that is already right

With the bound at the optimum the tree only lacks the point. Three tries, on
`piperout-08`, `piperout-27` and `nursesched-sprint02`:

| | what it does | what it gives |
|---|---|---|
| RENS at the new root | fixes every column the relaxation leaves whole | infeasible at once on the three |
| guided sub-MIP | fixes them one at a time, each followed through the rows, up to 80% | no point in six tries on any |
| dive that propagates | fixes the binaries at 1, moves a tenth of the fractional ones up, follows each through the rows, solves again | 125055, the optimum; 10536 of 8124; 76 of 58 |

The third landed. With it `piperout-08` closed in 3.5e9 work units, where it
had 216447 after 3.3e10. The other two still missed the optimum. The sub-MIPs that
should improve their points fix 80% to 95% of the columns and end infeasible
on under 1% of their budget.

**Checked.** With the late root forced and the dive at every node, 30,000 small
models solve against no cuts at all: 12,237 trees start again and no answer
differs. MIPLIB 3 reads 1.011x geometric and 1.035x in total with nothing past
2x, most of it `dcmulti` (1.12x) and `bell5` (1.09x), and the 30 of MIPLIB 2017
at 1e10 solve the same 12 in 0.999x of the work.

## The tableau's rows through MIR

HiGHS leaves the root of `mik-250-20-75-4`, `neos-911970`, `roll3000` and
`timtab1` with a bound far above ours. The late root rounded its tableau rows
by the plain Gomory formula and gave MIR only the model's rows and their
aggregations. Now each fractional tableau row also goes to c-MIR, with the
variable bounds and several divisors. The filter that drops near parallel cuts
was also letting in 2 or 3 of 400 on `mik-250-20-75-4`; it goes from 0.5 to 0.8.

One thread, stopped at 100 s, three at a time. The machine was also rendering,
so what closes is given in work units, which do not depend on the load. The
bounds of what does not close are where the clock stopped it:

| | without | with |
|---|---|---|
| `nu25-pr12` | 2.31e10, 15,556 nodes | 9.6e9, 7,482 nodes |
| `pg` | 4.20e10, 16,235 nodes | 3.71e10, 14,536 nodes |
| `neos17` | 3.06e9, 15,339 nodes | 2.66e9, 13,934 nodes |
| `n5-3` | 6.07e9, 1,559 nodes | 5.55e9, 1,406 nodes |
| `roll3000` | bound 12438.2, 1,809 nodes | bound 12491.4, 9,900 nodes |
| `neos-911970` | bound 54.2132 of 54.76 | bound 54.2134 |
| `mik-250-20-75-4` | bound -52840 of -52301 | bound -52856 |
| `timtab1` | bound 681412 of 764772 | bound 681740 |

The last three do not close. Their trees are already past what the new root
gives, or restart from it and end at the same place. Three more ideas on the
same rows were refused: lifted covers, reduced costs inside the rounds, and the
complementing step of c-MIR (`late-root-*` in `bench/refusals.txt`).

**Checked.** With the late root forced, 30,000 small models against no cuts at
all: 12,440 trees start again and no answer differs. MIPLIB 3 reads 1.015x
geometric with the same trees; `l152lav` pays 1.35x for a late root it drops,
which is within the price its tree had already paid.

Two models are lost on the way. `piperout-08`, which the dive closed in 3.5e9
work units, misses the optimum with these cuts: its bound is the optimum,
125055, but its point is 159621 at 5e9 and 145803 at 1.2e11.
`neos-1171448`, which 0.8.0 closed in 3.4e10, is open at 4e10 since the first
version of the late root and at 1.3e11 with this one, a point away (-308 of
-309). Neither was among the 43.

## The parallel tree's memory

Peak memory over the ten models of `02-495/`, at 1e9 work units, as a ratio to
one node at a time on one thread (geometric mean, one run each; a run moves 5%
to 8% with how the threads fall):

| nodes per round / threads | before | after |
|---|---|---|
| 8 / 8 | 2.46x | 2.20x |
| 8 / 4 | 1.93x | 1.72x |
| 4 / 4 | 1.54x | 1.43x |

Three things were held longer than needed. A solve freed the node's previous
simplex when it ended and not when it began, so a round held two per position.
The simplex kept for the probes carried its work arrays and its factor, which
each probe builds again. And every position kept its probes' copies until its
next node. The tree, its work and every record of the gates are the same
byte for byte.

Most of what is left is `malloc`: each thread gets its own arena, and a node
asks for about 390 blocks. One arena for the whole tool took 8 / 8 to 1.62x and
was refused (`tree-one-arena` in `bench/refusals.txt`).

## Rounds by default

The stage 2 of `02-495/`, with rounds of 4 in place of 8 and at most 4 threads.
A linear tree turns to rounds once 20 nodes past the root are solved, their
relaxations have taken 5e7 work units and `MIP_ROUND_NODE_WORK` each, and the
tree's bound has risen past the root's. The ten models at 1e9 work units, 12
threads allowed, against one node at a time on one thread: seconds per work
unit, the least of three to five runs, and peak memory:

| | turns on | speed | memory |
|---|---|---|---|
| no rounds, the default before | 0 | 1.00x | 1.56x |
| at 0 | 10 | 1.59x | 1.51x to 1.53x |
| at 3e4 | 9 | 1.55x | 1.50x |
| at 1e5 | 6 | 1.33x | 1.43x |
| at 1e5 once the bound has risen, the default now | 4 | 1.23x | 1.33x |

The default before spent its memory on the copies of up to 12 probes and gained
nothing from them here. The four models the rule turns on, `misc07`, `l152lav`,
`binkar10_1` and `tr12-30`, run 1.65x as fast, the least 1.35x, at 1.66x of the
memory; the other six stay as they were. So the bar of 1.5x of memory is met
over the ten and not on those four, and the bar of 1.5x of speed the other way
round. At 3e4 the median of five runs reads 1.500x of memory, which leaves no
margin, so the rule takes 1e5.

The bound is in the rule because of `n2seq36q`. Its root's bound is the optimum
and what closes it is a point. One node at a time it finds it in 2.57e11 work
units; in rounds it is open at 6e11 (`rounds-by-node-cost-alone` in
`bench/refusals.txt`). With the bound in the rule its tree is the one it was.
Rounds change 10 of the 43 trees, from 0.37x of the work on `app1-1` to 2.53x
on `nw04`, and all 43 close.

The machine was idle but for a browser and, at the end, a render: median 0.1
cores, up to 6 for ten seconds.

**Checked.** The ten trees are the same on 1 and 12 threads. On one thread the
default costs 0.999x of MIPLIB 3's work and 0.997x of MIPLIB 2017's 30 at 1e10,
with the same 24 and 12 solved.

## The count

`after.txt`, the 43 and the 26 read again at 300 s, one thread, two or three at
a time, with rounds by default. The machine was also rendering, which can only
cost closings.

The 43 all close, the slowest `n2seq36q` in 234 s, and 7 of the 26 close too:
`nu25-pr12`, `pg`, `neos17`, `n5-3`, `hypothyroid-k1`, `h80x6320d` and
`dano3_3`. That is 50 of the 240, every one at its published optimum. The other
171 were not read, so none of them is counted.

One node at a time it was 51. `piperout-27` closed in 2.9e10 work units, and in
rounds it is open at 8.5e10: its bound rises to the optimum, the tree turns to
rounds, and then only a point is missing. `--tree-batch 1` still closes it.

HiGHS or SCIP close 46 that stay open here, 19 of them inside a minute:

| cause | models | |
|---|---|---|
| a loose incumbent | 10 | `piperout-08`, `piperout-27`, `nursesched-sprint02`, `fiball`, `roll3000`, `mzzv42z`, `neos-1445765`, `unitcal_7`, `timtab1`, `neos-1171448` |
| the optimum without its proof | 6 | `neos-911970`, `mik-250-20-75-4`, `neos-950242`, `neos-2978193-inde`, `istanbul-no-cutoff`, `seymour1` |
| no point | 3 | `fhnw-binpack4-4`, `physiciansched6-2`, `ns1208400` |
