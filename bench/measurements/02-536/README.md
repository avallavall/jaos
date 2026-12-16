# 02-536: the memory of an exact proof is an option

02-526 and 02-527 lift the digits of a whole system at once and stopped at
512 MiB of them, a constant of the code. `jaos_set_exact_memory` and the
option `exact_memory` now set it, beside `exact_limbs` for the length of one
number, so no size in the exact solves needs a new build. The products a block
may take grow with it (`docs/tolerances.md`).

## A model past the default

`longqp.py 600 100000` writes a convex QP with a chain of 600 columns and
100,000 that stand alone: 100,600 rows of an optimality system whose longest
values set the length of every row's digits.

| `exact_memory` | end |
|---|---|
| 512 (default) | stops: "outgrew its memory budget" |
| 2048 | proves, with an objective of 19,919 characters |

## The two of Maros-Meszaros that stop there

Both prove once they are given more, with the arithmetic of `02-537/`:

| model | rows | `exact_memory` | `exact_limbs` | seconds | characters of the objective |
|---|---|---|---|---|---|
| `cont-201` | 80,593 | 3,000 | 1,000,000 | 475 | 41,924 |
| `dtoc3` | 24,995 | 8,000 | 4,194,304 | 1,383 | 146,691 |

`dtoc3` stops at 7,000. Hadamard's bound says little here: it allows the
digits of `cont-201` 33.1 GiB and those of `dtoc3` 9.9.
