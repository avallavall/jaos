# 02-557: cuts for the exact tree of an integer QP

The exact tree of a MIP with a convex quadratic objective took no cuts and
fixed no column at its root. The cuts were always valid there: a rounding of
the rows never reads the objective. What a quadratic node lacks is a vertex.
Its point rests on no basis, so Gomory's cuts have no tableau to come from,
and a cut's basis status does not say whether it is slack; the node's point
says it instead.

`miqpgen.py` writes 40 models, ten of each kind. Both trees prove every one,
to the same objective, and `jaos check` accepts every proof
(`--exact --exact-decimal`, one thread, sums over the ten):

| models | proof's nodes before | now | cuts | proof's bytes before | now |
|---|---|---|---|---|---|
| lot sizing, quadratic production costs | 30,098 | **1,264** | 452 | 10,046,611 | 646,354 |
| facility location with congestion | 266 | 170 | 185 | 51,839 | 66,348 |
| whole-number least squares, knapsacks | 68 | 54 | 9 | 7,674 | 8,015 |
| portfolios with a cardinality row | 3,330 | 3,284 | 49 | 1,177,041 | 1,169,634 |

The portfolios do not move. Their weakness is in the objective: the
relaxation pays `x^2` where a binary column that switches `x` on allows
`x^2 / y`. `TODO.md` keeps that.

The integer combinations of `02-556/` now serve quadratic objectives too.
`tests/data/iqp_open_gap.lp` took both trees past any node limit and is proved
infeasible in 29 nodes.

Nine of QPLIB's convex MIQPs with linear rows, 30 s each: the same answers.
Six stop in the floating-point tree, before the exact one starts.
`QPLIB_10069` is proved. `QPLIB_10050` and `QPLIB_10056` get no exact proof
that their objective is convex.

`02-556/openfuzz.py` with a quadratic objective, 6,400 models (seeds 500000 to
503199 and 510000 to 513199): both solves and both checkers agree on all.
