# 02-524: cuts proved over the rationals in the exact tree

J19, after 02-523: the exact tree had no cuts, and `bell5` did not end in
60 s with its bound at 8608841 against 8966406.

## The cuts

A Gomory cut is valid for any multipliers of the rows. The multipliers come
from a tableau row in floating point, and the cut is derived from them over
the rationals (`docs/methods.md`). Kept as they come, the first version cut
the trees and lost time: `khb05250` went from 1837 nodes to 63 and from 0.8 s
to 51, because every coefficient brought 53 bits into the exact simplex.
Multipliers of 24 bits and coefficients of 17 keep the sums small, and the
right side of the cut pays for the rounding.

`sweep.sh` moves the bits (`bits.txt`) and the rounds (`rounds.txt`) on 18 of
MIPLIB 3's instances, and both on the five that take the longest
(`hard.txt`). Over the 18, with all their nodes added:

| rounds | 0 | 3 | 6 | 10 | 20 |
|---|---|---|---|---|---|
| nodes | 149882 | 82952 | 47382 | 44114 | 43614 |
| s | 20.8 | 14.8 | 16.5 | 19.2 | 20.8 |

| bits, at 6 rounds | 14 | 17 | 20 |
|---|---|---|---|
| nodes | 47382 | 42394 | 60974 |
| s | 16.9 | 16.0 | 16.8 |

The trees move by chance too: on `bell5`, 17 bits close it in 23 s and 24 in
14, and 20 do not in 60.

## Two costs of the exact arithmetic

- Under `--exact-decimal`, the shortest decimal of a double was found by
  exact arithmetic at every read. A double with a decimal of 15 digits or
  fewer has only one, so it is now looked for in 64-bit numbers first.
  `decfuzz.sh` compares the two on 3 million doubles of five kinds: none
  differs. `rgn` went from 5.9 s to 1.0.
- A node's bound is tried first with its duals rounded to 30 bits.

With no cuts, the 18 take 20.8 s, where 02-523's reading added up to 28.8 on a
more loaded machine.

## A node the floating-point simplex cannot solve

Cuts with coefficients of 2^20 and more left nodes with no answer, and the
solve ended `numerical_error`. The cuts are now written near 1, and such a
node is solved again from scratch and then halved, not given up.

## The cuts are checked

An invalid cut would not show in the comparison with every integer point,
since the tree starts from the optimum. `tests/test_exactmip.c` takes the
root's cuts on 200 random models and minimizes each cut's left side exactly
at every integer point. None goes below its right side, on 6,000 more
models either. With the rounding left unpaid, or one weight of the formula
changed, the test fails.

## Exact values and an edit of the shape

The sanitizer found that adding or deleting rows or columns changed the
model's counts before it freed the exact values of the last proof. A
deletion leaked them, and an addition after `jaos_verify` or an exact solve
read and freed past the end of the array. The four calls now free them
first, with a test in `tests/test_verify.c`.

## MIPLIB 3

`m3.sh` is 02-522's (`miplib3.txt`), 60 s each, two at a time.

The 24 are proved. `bell5`'s optimum is 28020020286/3125, and the other 23 give
the rationals they gave with no cuts. The trees against 02-523's:

| instance | nodes before | after | s before | after |
|---|---|---|---|---|
| `misc07` | 45467 | 29193 | 48.68 | 29.08 |
| `bell5` | open at 60 s | 384901 | 60 | 23.05 |
| `stein45` | 46861 | 47053 | 21.75 | 22.74 |
| `bell3a` | 56575 | 70375 | 9.77 | 9.52 |
| `l152lav` | 527 | 697 | 2.85 | 3.89 |
| `blend2` | 3467 | 5511 | 2.35 | 2.40 |
| `mod010` | 217 | 1 | 0.58 | 1.58 |
| `misc03` | 1151 | 1763 | 0.90 | 1.30 |
| `mod008` | 7379 | 8361 | 1.18 | 1.06 |
| `dcmulti` | 1479 | 257 | 0.98 | 0.81 |
| `rgn` | 4007 | 3159 | 1.23 | 0.72 |
| `misc06` | 109 | 51 | 1.82 | 0.71 |
| `gen` | 4539 | 391 | 8.96 | 0.70 |
| `p0201` | 865 | 339 | 0.60 | 0.52 |
| `p0282` | 1577 | 1337 | 0.44 | 0.45 |
| `stein27` | 3899 | 3833 | 0.41 | 0.44 |
| `egout` | 90395 | 4017 | 4.07 | 0.43 |
| `lseu` | 22733 | 4959 | 1.42 | 0.37 |
| `khb05250` | 1837 | 411 | 0.79 | 0.36 |
| `air03` | 3 | 1 | 0.46 | 0.28 |

The 23 that both close take 189017 nodes against 298789 and 78 s against 109, the
first reading on a more loaded machine.

## Gates

`make test`, `make sanitize` and `make python-test` pass. `make netlib J=12`
and `make miplib J=2` read 0 regressed and 0 at other nodes.
