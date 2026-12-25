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
  iterations each, where the root's takes 6,267. The dual perturbs its costs and
  ends in 300 to 1,700 iterations; the true costs then leave a few reduced costs
  on the wrong side, and the dual walks 10,000 to 70,000 degenerate steps more
  to set them right.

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

| | nodes | work | at 300 s |
|---|---|---|---|
| as written | 21929 | 5.83e10 | closed, 261 s |
| order 1 | 16480 | 6.41e10 | closed, 284 s |
| order 2 | 37882 | 9.73e10 | open, 987996 / 988586 |

A version with 30 Gomory rounds closed in the three, at 6.75e10, 5.43e10 and
4.26e10. The commit that landed 20 says three orders from that reading: only the
root and the bound at 3e9, which are the same, had been read with its own code.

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

## `neos-957323`: the way back from the perturbed costs

Its optimum is -237.756682 and its root -237.757862. Three attempts, none in the
code:

1. A sub-MIP under a cutoff guessed just above the bound, to fix columns by
   reduced cost. The largest reduced cost is 0.00087 and the optimum lies 0.00118
   above the root, so even the true cutoff fixes nothing.
2. Two reductions in the presolve. Cliques merged over literals widen none of its
   2,204 sets, and comparing columns row by row finds none dominated. On
   `fast0507` and `rail507` the dominated columns are 30,574 of 62,999 and about
   11,950, and at 300 s the points are no better: 177 and 182 with them, 176 and
   177 without, at the same bound of 173.
3. A node's relaxation that goes on with the primal simplex, from the basis the
   perturbed costs end at, and that prices by exact steepest-edge weights once it
   is long. The way back takes 7 to 190 iterations.

The third at 6e10, as written:

| | nodes | bound |
|---|---|---|
| before | 3 | -237.757862 |
| exact weights | 3 | -237.757862 |
| primal way back | 85 | -237.757353 |
| both | 85 | -237.757513 |

With both, at 300 s:

| order | nodes | bound | point |
|---|---|---|---|
| as written | 420 | -237.757139 | -237.756583 |
| 1 | 529 | -237.757094 | -237.756667 |
| 2 | 354 | -237.757103 | -237.756573 |

A hundred times the nodes and still open in the three, and it takes closed
models away. The rule was narrowed twice: to relaxations of 10,000 rows and
columns with 5 and then 10 columns a row, with the primal only when the dual's
way back is longer than its way there. Work to the end, as written:

| model | before | both, by size alone | 5 columns a row | 10 columns a row | 5, no exact weights |
|---|---|---|---|---|---|
| `neos-960392` | 6.81e9 | open at 6e10 | open at 6e10 | open at 6e10 | 6.81e9 |
| `n2seq36q` | 1.84e11 | 2.62e11 | 2.85e11 | open at 2.5e11 | 1.82e11 |
| `neos-2987310-joes` | 3.05e10 | open at 2.1e11 | 3.05e10 | not read | not read |
| `neos-1171448` | 3.98e10 | 9.52e10 | 3.98e10 | not read | not read |
| `supportcase6` | 2.37e10 | 3.03e10 | 3.03e10 | 3.03e10 | 2.37e10 |
| `irp` | 5.05e10 | 1.11e10 | 1.11e10 | 1.11e10 | 5.05e10 |
| `neos-957323`, nodes at 6e10 | 3 | 85 | 92 | 92 | 11 |

The exact weights are what loses `neos-960392`. Without them the narrowed rule
leaves `neos-957323` near where it was, and in order 2 `n2seq36q` takes 3.03e11
against 1.69e11.

## The closed models at 300 s

The 61, `roll3000`, and the two new ones in their three orders, with the code of
`d48497d9`, one thread. The 62 as written all close with the answer they had. 48
do the same work to 1%. The rest:

| model | against `02-573/` |
|---|---|
| `eil33-2`, `neos-3083819-nubu`, `swath1`, `gen-ip054` | 0.63x, 0.64x, 0.67x, 0.79x |
| `piperout-08`, `sp150x300d`, `n5-3`, `neos-1445765` | 1.04x, 1.05x, 1.06x, 1.08x |
| `neos-860300`, `hypothyroid-k1`, `exp-1-500-5-5` | 1.10x, 1.13x, 1.26x |
| `physiciansched6-2`, `enlight_hard`, `nu25-pr12` | 1.52x, 1.75x, 4.94x |

The slowest is `neos-1445765`, at 228 s.

| model | as written | order 1 | order 2 | counted |
|---|---|---|---|---|
| `dano3_5` | closed, 2.42e11, 195 s | closed, 2.74e11, 241 s | closed, 2.36e11, 220 s | yes |
| `neos-3627168-kasai` | closed, 5.83e10, 261 s | closed, 6.41e10, 284 s | open, 5.72e10 | yes |

The 61 become 63. The seconds of these two hang on the machine. None
of the six closed in their first reading, which but for the last ran beside a
render that took 7.3 cores of Windows on average: `dano3_5` did 8.5e10 to 1.8e11
in its 300 s. They were read again one at a time, `dano3_5` with 0.1 to 0.2 cores
in use and `neos-3627168-kasai`
with 2.2 to 3.7. Order 1 of the second stopped at 6.00e10 of its 6.41e10 with 3.7
cores in use and closed on the next reading, with 2.2. Its order 2 needs about
430 s.

### In two other orders

The 61 and `roll3000` again at 300 s with rows and columns in the two other
orders, two at a time, with 4.2 cores of Windows in use on average. With the
reading as written:

| closes in | models |
|---|---|
| the three orders | 56 |
| two | `h80x6320d`, `n2seq36q`, `triptim1` |
| as written alone | `neos-1171448`, `ns1116954`, `roll3000` |

Every closing gives the answer of the file's order. The slowest is
`piperout-08` in order 1, at 223 s. `mik-250-20-75-4`, which `02-571/` closed in
one of two other orders, closes in both.

With the two new models, 61 of the 63 close in at least two orders of three.
`neos-1171448` and `ns1116954` were counted before that was asked of a closing,
and `02-571/` had read the same of them.

The three that miss one order were open there before this folder too, at the
same work:

| model | order | work | before | after |
|---|---|---|---|---|
| `h80x6320d` | 2 | 9.5e10, 9.1e10 | 6380.63 / 6382.10 | 6365.51 / 6382.10 |
| `n2seq36q` | 1 | 2.15e11, 2.14e11 | 52000 / 52600 | 52000 / 52600 |
| `triptim1` | 1 | 1.10e11, 1.06e11 | 22.8681 / none | 22.8681 / none |

`h80x6320d` ends further from closing in that order than it did.
