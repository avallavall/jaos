# 02-553: a conic refinement that stops, and a factor four columns at a time

02-549 found two pieces in a conic iteration: the refinement of each system,
most of whose passes no longer lower the residual, and the scalar numeric
factor.

## The refinement

It ran until the residual was under 1e-14 of the right-hand side, or ten times.
It now also stops at a pass that does not halve the residual, once that is under
1e-12 of the right-hand side. A pass that raises it is undone. This holds from
1000 columns and rows together; a smaller model runs every pass as before.

`make cblib`, 29 models, against ec6ee05b:

| rule | work, geometric | total | regressed |
|---|---|---|---|
| any pass above 0.5 of the last | 0.683x | 0.898x | 4 |
| above 0.8 | 0.721x | 0.885x | 1 |
| above 0.95 | 0.735x | 0.955x | 1 |
| above 1 | 0.771x | 0.942x | 5, one unsolved |
| two passes above 0.5 | 0.768x | 0.956x | 1 |
| three passes above 0.5 | 0.824x | 0.959x | 2 |
| above 0.5, under 1e-11 | 0.857x | 0.953x | 1 |
| **above 0.5, under 1e-12** | **0.881x** | **0.952x** | **0** |

The one that regresses in all the others is `qssp180`, whose bound goes from
1.8e-9 to between 8e-9 and 1.8e-8 of its objective.

The sweep ran with no size limit. With the stop on every size, small models with
no interior point lost their answer: `mip_prop_window.mps` and
`cone_mirror_fallback.mps` of `tests/data/` ended `numerical_error`. Applying it
only far from the optimum, at merits from 1e-8 to 1e-2, still broke one to three
tests. All of CBLIB's 29 are above the limit, and their figures are the same with
it.

## The factor

Where four columns of L in a row have the same entries below them, the factor
and the forward solve now apply the four in one pass over those entries. Each
entry takes its four subtractions in the order it had, so the bits do not
change. Seconds of a whole solve, the least of four on a quiet machine, with
the refinement as it was:

| | before | now |
|---|---|---|
| `nql90` | 7.25 | 6.39 |
| `qssp90` | 6.78 | 6.44 |
| `nb` | 0.64 | 0.64 |
| `chainsing-50000-1` | 10.53 | 10.41 |

`make maros-meszaros`, whose QPs share the code, reads 0 regressed. Only `ubh1`
moves, by 0.02% of its work.
