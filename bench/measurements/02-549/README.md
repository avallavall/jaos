# 02-549: where a conic iteration goes

`nql90`, `nb` and `chainsing-50000-1` on 295bc06d, one thread, with a clock
around each phase of `jm_cone_solve` in a copy of the tree. No code changed.

A second per iteration, from `bench/compare/results/conic-cblib.txt`:

| | JAOS | Clarabel | ECOS |
|---|---|---|---|
| `nql90` | 0.244 | 0.101 | 0.070 |
| `nb` | 0.030 | 0.017 | 0.015 |
| `chainsing-50000-1` | 0.584 | 0.309 | 0.288 |

The walk's seconds:

| | `nql90` | `nb` | `chainsing-50000-1` |
|---|---|---|---|
| iterations | 27 | 21 | 16 |
| order of the system | 113,641 | 6,475 | 1,899,928 |
| entries of L | 2.77e6 | 6.00e5 | 5.50e6 |
| walk | 6.74 | 0.59 | 9.48 |
| ordering and symbolic factor | 0.17 | 0.02 | 1.35 |
| numeric factor | 3.11 | 0.41 | 0.75 |
| triangular solves | 3.05 | 0.12 | 3.72 |
| residuals of the refinement | 0.27 | 0.03 | 1.81 |
| residuals of the walk, scaling, `fill_h` | 0.04 | 0.00 | 0.43 |
| the rest (scaling of the model, directions, steps, products) | 0.12 | 0.01 | 1.42 |
| triangular solves an iteration | 28 | 12 | 22 |

Three shapes, two pieces:

- **The solves and their refinement**: 49% of `nql90`'s walk and 58% of
  `chainsing-50000-1`'s, one solve in nine of it the first of its system.
  A system is refined until its residual is under 1e-14 of its right-hand
  side, or ten times. On the ill-conditioned systems of the last iterations
  the residual stops falling after the second or third pass and the other
  seven buy nothing: `chainsing-50000-1` reads 6.3e-8, 8.0e-12, 7.6e-12,
  7.9e-12, 7.8e-12 and so on to the tenth. Had a pass that does not halve the
  residual been the last, the passes would be 4.5 a system on `nql90` against
  8.5, and 3.7 on `chainsing-50000-1` against 6.7.
- **The numeric factor**: 69% of `nb`'s walk and 46% of `nql90`'s. It is a
  scalar up-looking LDL', one entry of L at a time through an index. `nql90`'s
  widest column holds 631 entries.
