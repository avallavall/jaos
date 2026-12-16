# 02-531: answers the simplex should not have published

Reading `02-529` and `02-530` turned up three wrong answers of the simplex.
All three are in the releases up to 0.6.0.

## An optimum outside the model

`root-cuts.mps.gz` is the root relaxation of `p200x1188c` with its cuts,
`root-cuts.statuses` the basis it starts from, and `warm.c` solves one from the
other. The dual simplex settles with a reduced cost of the wrong sign, the
primal simplex goes on from there, and it ended `optimal` at 6169.76 with a
bound broken by 41741. The optimum is 14228.41.

Nothing looked at the point before publishing it. Now its bounds are checked
(`PRIMAL_LEFT`), and so are its rows in the model's units (`ROW_LEFT`). When
either fails, the primal simplex goes on from the point with stricter pivots,
and after `PRIMAL_TRIES` the answer is a numerical failure.

It does not take a large model. `wild.c` solves random LPs of at most 30 rows
and 40 columns with entries from 1e-7 to 1e14: of 12,773 optima, 7 were
outside the model, one by 1364 on a bound and 41% off in the objective. Of
38,167 with the checks, none breaks a bound and 2 leave a row whose terms are
under 1 by 0.005 and 0.07. Two of the seven are in
`tests/data/lp_false_optimum*.mps`.

## A feasible model called infeasible

Dual phase 1 lends a bound of 1e10 to a column without one. At that size
rounding alone leaves a row 1e-6 outside its bound, no column can bring it
back, and the model was called infeasible, with a certificate the checker
refused. `tests/data/lp_false_infeasible.mps` has 4 columns, integer data and
an optimum of -1. It happened on 2 of 4,200 random LPs.

Such a row now has to prove the model infeasible over the model's own bounds
(`INFEAS_CHECK_UNDER`, `INFEAS_ROUND_ULPS`). When it does not, the primal
simplex starts again with no bound lent.

## A column left at a bound that does not exist

The same loan stayed on a column whose reduced cost was 8.9e-16 and not 0,
because 1e10 times that counts in the objective. The answer put the column at
-1e10 and its basis was refused by `jaos verify`. A reduced cost under
`LOAN_ROUND_ULPS` of its terms is 0 here.

## What it costs

Nothing on the sets: Netlib, Kennington and MIPLIB 3 give the same results bit
for bit, and the infeasible set adds at most 1% of work.
