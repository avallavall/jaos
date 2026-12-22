# 02-550: the aggregator takes equalities of any length

`stocfor3` was JAOS's worst Netlib model against HiGHS: 13305 rows after
presolve where HiGHS leaves 8259. HiGHS with its own aggregator off needs
14788 iterations against JAOS's 12977, so the aggregator is the gap.

The one in `src/aggregate.c` took a column out of equalities of two or three
entries, and only when that row alone implied it free. It now has two stages:

1. The old one.
2. Equalities of any length, with a Markowitz count up to 16, where any row of
   the column may prove one of its bounds redundant.

The second stage stays only if it removes a tenth of the rows the first left.
When it does not, the first runs alone. `bench/refusals.txt` had refused the
second rule on its own (`agg-any-row-implied-free`).

## The residue

With the second stage `make barrier` ended `scorpion` at 1903.98 against
1878.12. The aggregated model held six entries of 3.65e-17. An entry that
several substitutions add to and take from was tested for zero against its last
two terms only, so what was left of a cancellation stayed, and a row
`3.65e-17 x = 0` holds `x` at 0. HiGHS drops those entries from the same model
and reads 1878.12.

Each entry now carries the size of every term that went into it. It is dropped
within 8 units of rounding of that, and is no pivot below 1e-6 of it.

## Readings, against ec6ee05b

| | geometric | total | worst |
|---|---|---|---|
| Netlib, 94 | 0.936x | 0.939x | `sc105` 1.41x |
| Netlib infeasible | 0.982x | 1.002x | `qual` 1.36x |
| Kennington | 0.834x | 0.857x | none above 1x |

No model regresses in the three. On the models the change moves, Netlib reads
0.753x (22) and Kennington 0.484x (4). `stocfor3`: 9605 rows, 7399 iterations
and 0.48 s, where it had 13305, 12977 and 1.11 s; HiGHS takes 0.24 s.

| engine | before | now |
|---|---|---|
| primal | 0 disagreed | 0 disagreed, 89 measured |
| barrier | 14 past the limit | 17 past it, 77 agreed, 0 disagreed |
| PDLP | 27 agreed | 28 agreed, 0 disagreed |
| concurrent | 94 agreed | 94 agreed |
| warm | 0 disagreed | 0 disagreed, 92 measured |

The fill limit, with a share of 0.05: 8 reads 0.968x on Netlib, 12 0.954x with
`greenbea` at 2.64x, 24 0.922x with `cycle` at 4.77x.

`tests/test_aggregate.c` solves 1500 staircase models with and without
presolve, under the dual and the barrier: 4850 columns taken, against 1261
before, and the same answers. When half the columns were free the models were
near singular: values reached 1e11 and the old aggregator missed the optimum
by 1e-6 as well, so the test keeps one column in six free.
