# 02-574: the models HiGHS or SCIP close between one and five minutes

`02-542/` left 27 models open that HiGHS or SCIP close between 60 and 300 s.
They are read again here with the code of `02-573/`, and the four nearest to
closing are worked on. One thread, at most two processes at a time with builds
and tests in them, on a machine in use: Windows took 2 to 4 cores while the 27
were read. So a comparison of two versions is work units at a work limit, and
seconds appear only where the 300 s decide.

## The 27 at 300 s

As their files are written. The gap is that of the point, relative to it.

| model | ends | nodes | bound | point | gap |
|---|---|---|---|---|---|
| `dano3_5` | **closed, 245 s** | 276 | 576.924915 | 576.924915 | |
| `supportcase7` | **closed, 277 s** | 1043 | -1132.2231 | -1132.2231 | |
| `neos-957323` | open | 4 | -237.75748 | -237.75668 | 3.4e-6 |
| `tr12-30` | open | 40451 | 130484.913 | 130601 | 0.09% |
| `pg5_34` | open | 41374 | -14351.558 | -14329.509 | 0.15% |
| `neos-3627168-kasai` | open | 12870 | 986422.839 | 988585.62 | 0.22% |
| `fast0507` | open | 205 | 173 | 176 | 1.7% |
| `rail507` | open | 613 | 173 | 177 | 2.3% |
| `csched008` | open | 27354 | 171 | 175 | 2.3% |
| `mcsched` | open | 14097 | 200735 | 212797 | 5.7% |
| `swath3` | open | 90221 | 367.207 | 399.394 | 8.1% |
| `rococoC10-001000` | open | 81834 | 10583 | 11518 | 8.1% |
| `wachplan` | open | 7734 | -9 | -8 | 13% |
| `mzzv11` | open | 404 | -22264 | -18978 | 17% |
| `neos-4413714-turia` | open | 3 | 43.852 | 55.859 | 21% |
| `neos-1456979` | open | 1501 | 171 | 223 | 23% |
| `mushroom-best` | open | 1940 | 0.04099 | 0.05533 | 26% |
| `k1mushroom` | open | 7 | -4142 | -3288 | 26% |
| `CMS750_4` | open | 2853 | 250 | 362 | 31% |
| `supportcase33` | open | 3417 | -425 | -305 | 39% |
| `neos-4722843-widden` | open | 575 | 12824.6 | 25343.6 | 49% |
| `nexp-150-20-8-5` | open | 338 | 186 | 593 | 69% |
| `app1-2` | open | 171 | -209 | -41 | 410% |
| `traininstance6` | open | 76487 | 0 | 32230 | 100% |
| `bnatt400` | open | 55337 | 0 | none | |
| `rocI-4-11` | open | 721 | -11110624 | none | |
| `ns1830653` | open | 1 | 11510 | none | |

The two that close, in two other orders of `02-551/permute.py`:

| model | as written | order 1 | order 2 | counted |
|---|---|---|---|---|
| `dano3_5` | closed, 2.42e11, 245 s | open, 576.8515 / 576.9249 | closed, 2.36e11, 266 s | yes |
| `supportcase7` | closed, 2.75e11, 277 s | open, -1505.14 / -1100.96 | open, -1664.46 / -1128.59 | no |

## Why the four nearest stay open

HiGHS stops at a gap of 1e-4 and JAOS at 1e-6. On `tr12-30` and `pg5_34` that
is part of the distance: 13 units of the first one's bound. On `neos-957323` it
is not: HiGHS closes it at 1e-6 too, in 8 nodes and 42 s.

- `neos-3627168-kasai`: its bound. The 73 counts of units have no bound in the
  file, so the presolve reads them as integers under rows with a coefficient of
  25,000, and network mode does not see them as switches.
- `tr12-30`: its bound. It is lot sizing with 12 products and 30 periods, and
  the root had no cut that spans several periods.
- `pg5_34`: its bound. Its flows sit under a binary by rows of several columns,
  so network mode, which reads rows of two, does not start.
- `neos-957323`: the price of a node. Its first two node relaxations take 42,808
  iterations each, where the root's takes 6,267, and the last 1e-6 of the bound
  needs a handful of nodes.

## `neos-3627168-kasai`: counts that end at one

Three steps, all in the code now:

- an integer column whose cost pushes it down ends where its most demanding row
  asks for no more, so the 73 counts become binaries;
- a free column that only carries the cost leaves through its equality row, and
  the cost goes to the columns it adds up;
- network mode counts a binary that bounds several columns in one row, and where
  there is such a row its root takes up to 20 rounds of Gomory cuts, cuts along
  chains of periods and the violated variable bounds.

The root goes from 959,659 to 973,780, where SCIP's gives 969,138, and the bound
at 3e9 from 959,216 to 975,420. To the end:

| | nodes | work | seconds |
|---|---|---|---|
| as written | 30843 | 6.75e10 | 272 |
| order 1 | 16582 | 5.43e10 | 236 |
| order 2 | 13193 | 4.26e10 | 186 |

These ran at 30 Gomory rounds. At 20, the value kept, the root and the bound at
3e9 are the same.

Which columns of cost leave was read on MIPLIB 3, work against the code before,
all with the same answers:

| leaves | geometric mean | worst |
|---|---|---|
| any in one equality row | 1.076x | `rgn` 2.94x, `misc03` 2.11x, `air03` 1.52x |
| the free ones | 1.003x | `misc03` 2.11x, `bell5` 1.49x |
| **the free ones, where some other column is not a binary** | **0.988x** | `bell5` 1.46x, `gt2` 1.35x |

With a bound of its own the column's bounds become the row's sides, and the
row's cuts are lost. `bell5` goes from 2,915 nodes to 4,143 and `gt2` from 5 to
15; `gen` takes 0.53x and `misc06` 0.69x.

### Where the new cuts run

A first version ran the Gomory rounds, the path cuts and the implied bounds in
every network. `h80x6320d` stopped closing (open at 400 s, 54 s before),
`p200x1188c` took 2.72x and `mc11` 1.66x. Bounds at 3e9 with each piece off:

| Gomory rounds | path cuts | `kasai` | `tr12-30` |
|---|---|---|---|
| 20 | every arc | **975420** | 130415.0 |
| 1 | every arc | 967605 | **130419.0** |
| 20 | stock arcs alone | 972094 | 130398.6 |
| 1 | stock arcs alone | 965596 | 130407.6 |

So the Gomory rounds and the implied bounds need a row that bounds several
columns, and the path cuts need that or an arc of stock. The work to the end, or
the bound at 3e9:

| model | before | after |
|---|---|---|
| `neos-3627168-kasai` | 960636.6 | 975420.4 |
| `tr12-30` | 130152.1 | 130419.6 |
| `pg5_34` | -14364.41 | -14364.19 |
| `exp-1-500-5-5` | 1.93e8 | 2.43e8 |
| `beasleyC3` | 4.03e8 | 4.05e8 |
| `mc11` | 5.70e8 | 5.70e8 |
| `p200x1188c` | 1.07e8 | 1.07e8 |
| `sp150x300d` | 9.1e6 | 9.5e6 |

`h80x6320d`, `cbs-cta` and `neos-1171448` take the same steps as before.

### The other closed models that the presolve changes

Work to the end, as written:

| model | against before |
|---|---|
| `eil33-2` | 0.63x |
| `neos-3083819-nubu` | 0.64x |
| `swath1` | 0.67x |
| `gen-ip054` | 0.79x |
| `neos8` | 1.00x |
| `n5-3` | 1.06x |
| `hypothyroid-k1` | 1.13x |
| `physiciansched6-2` | 1.52x |
| `enlight_hard` | 1.75x, at 4e5 |
| `nu25-pr12` | 4.94x, 72 s |

The two worst in the other orders, work to the end:

| model | order | before | after |
|---|---|---|---|
| `nu25-pr12` | 1 | open at 400 s | 2.35e10 |
| `nu25-pr12` | 2 | 1.64e10 | 1.13e10 |
| `physiciansched6-2` | 1 | 5.87e10 | 3.80e10 |
| `physiciansched6-2` | 2 | 2.65e10 | 2.64e10 |
| `eil33-2` | 1 | 2.36e10 | 2.03e10 |
| `eil33-2` | 2 | 1.97e10 | 1.88e10 |
| `swath1` | 1 and 2 | 1.21e10, 8.36e9 | the same |

As written `nu25-pr12` was lucky before: now it closes in the three orders.

## `tr12-30`: cuts along a chain of periods

Its optimum is 130596. Three attempts, bounds as written:

| | root | 3e10 | 1e11 |
|---|---|---|---|
| before | 129782.6 | 130466.7 | |
| **1. path cuts** | 130280.5 | 130505.4 | |
| 2. the first, conflicts read through the global cuts, no cuts of one node | 130280.5 | 130510.2 | 130564.4 |
| 3. the first, one round of pool cuts a node | 130280.5 | 130513.0 | |
| 3. the first, two rounds | 130272.8 | 130508.7 | |

The path cuts are in the code: they close 498 of the 813 units between the old
root and the optimum. The other two leave 83 of the 91 units that remain at 3e10,
do not close the model, and stay out.

## `pg5_34`: flows under a shared binary

Its optimum is -14339.35. Three attempts, bounds as written at 3e10:

| | bound | nodes |
|---|---|---|
| before | -14355.62 | 12006 |
| 1. network mode through the longer rows | -14355.68 | 1793 |
| 2. the first, conflicts read through the global cuts | -14355.27 | |
| 3. the first, 15 cuts a round at a node | -14355.18 | 3048 |
| 3. the first, 200 cuts | -14355.48 | 1723 |
| 3. the first, one round of cuts a node | -14354.93 | 10652 |
| 3. the first, two rounds | -14355.00 | 4731 |

Every reading ends within 0.75 of the others, 15 units from the optimum. At
1e11 the second has -14351.84. The root is level too: -14369.27 before and
-14369.48 after, so the cuts over longer rows do not reach what holds
this bound.
