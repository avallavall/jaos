# 02-537: long numbers in the exact solver

The exact solves of 02-526 to 02-528 that did not end were held by three
things: arithmetic whose cost grows with the square of a number's length, a
pivot choice that looks at every column each time, and a basis that left an
equality row unmet.

## The arithmetic

`src/words.c` works on 64-bit words: Karatsuba's products, recursive division
(Burnikel and Ziegler, 1998), Lehmer's steps on 124 leading bits where they
read 31, and decimals written and read by halves. Nanoseconds of one operation
on numbers of N 32-bit limbs, `natbench.c`, before and after:

| N | product | division of 2N by N | greatest common divisor |
|---|---|---|---|
| 8 | 53 to 20 | 159 to 56 | 1,047 to 951 |
| 64 | 2,448 to 537 | 3,973 to 1,100 | 18,662 to 10,274 |
| 1,024 | 466,050 to 65,922 | 670,447 to 205,270 | 2,029,791 to 730,053 |
| 16,384 | 119 ms to 4.9 ms | 172 ms to 9.5 ms | 500 ms to 116 ms |

## The other two

- `src/dixon.c` scanned every column and row for each pivot. Two heaps give
  the same pivots: `chainsing-10000-1` gives the same bounds in 14 seconds
  where it took 88.
- The exact correction of a conic point can be taken from the basis of a
  least-norm linear program. When that basis kept an equality row's slack, the
  row stayed unmet by its tolerance and the point was refused. It is solved
  again with its sides moved (`CONE_NUDGE`), so that no slack can stay. The six
  larger `sched` models get their bounds.

`QP_PIVOT_CAP` goes from 1,000 to 100,000: `stadat1` takes 2,638.

## Readings

`read.sh`, 600 seconds each, three at a time except Netlib:

| set | before | after |
|---|---|---|
| Netlib, 94 (`netlib.txt`) | 94 in 47 s | 94 in 28 s, the same objectives digit for digit |
| Maros-Meszaros, 138 (`maros-meszaros.txt`) | 128 | 131; the 128 in 208 s where they took 454, with the same objectives |
| CBLIB, 29 continuous (`cblib.txt`) | 12 | 21 |

`dtoc3` makes 132 with `exact_memory` at 8,000 (`02-536/`). The LPs also prove
from their binary values, where numbers are three times longer: `pilot87`, not
done in 370 seconds before, takes 94.

What is left:

| model | what stops it |
|---|---|
| `values` | not convex, refused before the solve |
| `cvxqp1_l`, `cvxqp2_l`, `cvxqp3_l` | no exact proof of convexity. The scaled matrix of `cvxqp1_l` has eigenvalues down to 3.5e-14 beside its null ones, below what a double-precision factor can bound |
| `cont-300` | passes 5,000 MiB of digits |
| `exdata` | 1,384 seconds were not enough, a dense block of 3,000 rows |
| `nql` (4) | the equality rows are independent only by the rounding of their data: meeting them exactly moves a column of `nql30` by 108 |
| `nb_L1` | the dual has no interior |
| `qssp60`, `qssp90`, `qssp180` | 600 seconds |

## Checks

`natfuzz.py` gives `natcheck.c` random and awkward numbers, all ones, powers
of two, long runs of one bit, and compares with Python's integers:
206,200 products, divisions, exact divisions, greatest common divisors and
rational reconstructions, up to 2,000,000 bits, none different, the last 96,000
on the code as it stands. 12,700 of them ran under the address and
undefined-behaviour sanitizers. `jaos check` accepts the proofs
of `stadat1` and `sched_100_50_scaled`, and `tools/proofcheck.py` that of
`stadat1`.

Choosing the columns of the convexity proof's independent part by the null
vectors was built for `cvxqp1_l` and dropped: the part is as badly conditioned.
