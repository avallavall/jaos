# 02-532: PDLP's point kept, and polished until it is feasible

J14 asked for PDLP's feasibility polishing. JAOS always crossed over to the
simplex after PDLP, where a polish has nothing to do, so `jaos_set_crossover`
comes with it: off, the model keeps the point and the polish is what makes it
usable.

## Netlib without the crossover

`point.c` solves each of the 94 at 2e10 work units, checks the point against
the model as loaded (`netlib.txt`, one line each: the status, PDLP's and all
iterations, the work, the largest column, row and dual violation, the relative
gap, and whether the rows hold to 1e-6):

| outcome | models |
|---|---|
| polished, rows to 1e-6 and relative gap to 1e-5 | 69 |
| of them, every price on its side as well | 21 |
| 200,000 iterations, handed to the dual simplex | 19 |
| stopped at 2e10 work units | 6 |

No polished point leaves a row by more than that. The polish itself takes 450
to 2,400 iterations on the models tried one by one, against 1,000 to 120,000
of the method.

Guessing the active bounds first is not in the papers. When both walks end
there, the answer meets every optimality condition and not only a gap: `afiro`
gives -464.753143, all its digits, where the plain polish gives -464.7528.

A plain polish accepted at a gap of 1e-4, the method's own tolerance, takes
about half the iterations on most of nine models, and leaves `afiro` and
`sc105` with four right digits. At 1e-6 they have six.

## With the crossover it does not pay

On the gate's 94, at ten times the dual's work, 27 finish without the polish
(`crossed.txt`) and 5 with it (`crossed-polished.txt`). The crash basis takes
the rough point just as well, so the polish runs only without a crossover.

## What had to change in postsolve

Presolve's postsolve reads a basis. A point off its bounds lost up to 2.4 on a
row of `grow7` and the whole gap of `scorpion` and `finnis`: a singleton
column went to its bound because its row was said to be at one, and a folded
row got no price unless its column sat exactly on the fold. Without a
crossover the column now takes what its row needs, and the row its price by
the sign of the reduced cost.
