# 02-529: duplicate and dominated columns, dual fixing and implied bounds in presolve

J15 held these back because the counter of `02-07` found them on under 1% of
Netlib's columns (`02-312/`). Built, they reach further than it counted: a
column that leaves opens others, and a bound a row implies opens more.

## What each one does to the work

Netlib at J=12 against the same tree without them, total and geometric mean of
the work over the 94:

| passes | total | geometric mean |
|---|---|---|
| rows dropped by implied bounds | 1.009 | 0.979 |
| dominated columns and dual fixing | 1.060 | 1.013 |
| duplicate columns | 1.119 | 1.008 |
| all three | 1.152 | 1.012 |

`share.py` puts the share of rows and columns each model loses beside its
work. The models that lose a lot gain, and the ones that lose a column or two
only change the simplex's path, `pilot` to 2.1x and `pilotnov` to 2.0x:

| model | rows and columns lost | work |
|---|---|---|
| `seba` | 45% | 1.12x |
| `standata` | 45% | 0.99x |
| `agg` | 40% | 0.76x |
| `agg2` | 31% | 0.33x |
| `agg3` | 30% | 0.30x |
| `recipe` | 20% | 1.18x |
| `d6cube` | 11% | 0.97x |

The seven read 0.72x in geometric mean. So the passes stay only where they
remove a tenth of the rows and columns, and are undone elsewhere
(`PRESOLVE_COLUMN_SHARE`). At 0.05 `maros-r7` reads 1.20x and the infeasible
set's `bgindy` 2.8x.

With that rule (`ratio.py`): Netlib 1.000 in total and 0.987 in geometric mean
with the worst at 1.13x, Kennington 1.001 and 1.005, the infeasible set 1.003
and 1.056, where `bgindy` pays 1.94x for a solve of two iterations.

## What did not work first

A bound lifted because a row implies it can be the bound another row's
implication used, and lifting both left the model open. Each lift now marks
its column's rows, and no other bound they imply is lifted in that pass.

A column merged into another kept the bounds of the model in the records of
the singleton rows that came after it. Those records now carry the bounds the
column had when the row folded.

Presolve gives up when a column with no row left improves without end. It left
its records behind, and when the aggregator then found something, postsolve
replayed them on the original model. They are dropped now. This was in every
release with the aggregator.

## Checks

`lpfuzz.py` writes random LPs of up to 9 columns, half of them multiples of
another, solves each with this tree and with the one before, compares status
and objective, checks every optimum, proves its basis over the rationals and
checks every certificate and ray. It found the wrong answers of `02-531/`.
After that: 7,200 models with no disagreement but two, where the tree before
was wrong. `tests/test_presolve.c` does the same with 600 models.

`jaos_set_presolve` turns the presolve off. The suites needed it: their models
of three rows are now solved before the simplex runs. And when the new passes
leave a row nothing can meet, the model goes back to what it was before them,
so that the simplex still gives an infeasible model its basis and certificate.
