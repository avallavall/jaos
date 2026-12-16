# 02-535: the GAMS link

J16's last link. `gams/gmsjaos.c` reads a GAMS model through GAMS's own
library, loaded when it runs, and hands the answer back (`docs/gams.md`).

## Read against known optima

GAMS 55.1 with its demonstration licence, from the `gamspy_base` package.
`mps2gms` wrote 20 Netlib models and 11 of MIPLIB 3 as GAMS models, the ones
the licence has room for, and GAMS solved each with JAOS at `optcr` 0
(`models.txt`): every objective is the reference's to the digits GAMS prints,
and GAMS's own check of the marginals finds no equation infeasible and no
marginal of the wrong sign.

`tests/gams/` holds what those do not cover: a constant in the objective, a
second solve from the first one's basis, a maximisation, SOS sets,
semi-continuous and semi-integer variables, quadratic objectives and
equations, infeasible and unbounded models, an option file, a node limit, a
cutoff and a quadratic that is not convex.

## Two things GAMS's documentation does not say

`gmoGetMatrixCol` fails once the quadratic mode is on, and `gmoGetMatrixRow`
does not. The quadratic entries come as the lower triangle of `Q` in
`1/2 x'Qx`, so `sqr(x)` is 2.
