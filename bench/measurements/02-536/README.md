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

Hadamard's bound gives the most digits a system can need, and so the most
memory they can take:

| model | rows | digits a value | at most |
|---|---|---|---|
| `dtoc3` | 24,995 | 53,325 | 9.9 GiB |
| `cont-201` | 80,593 | 55,051 | 33.1 GiB |

`dtoc3` passes 7,000 MiB. Reading the solution back takes about as much
again, so neither was run to its end on a machine with 15 GiB. What would
help is reading the short values early and keeping the digits of the long
ones alone.
