# 02-538: every convex QP of Maros-Meszaros proves

02-537 left seven of Maros-Meszaros's 138 and eight of CBLIB's 29. Each was
held by one thing.

## Quadratic programs

| what held them | models | the change |
|---|---|---|
| a matrix with eigenvalues under double precision | `cvxqp1_l`, `cvxqp2_l`, `cvxqp3_l` | the bounded factor of `src/psd.c` in pairs of doubles: 0.1 seconds, missed by 1.7e-26 of a shift of 1e-14 |
| hundreds or thousands of exact pivots | `cvxqp3_l`, `exdata` | rows the system does not need keep their floating-point multiplier |
| the memory of the solution | `cont-300` | one vector over a common denominator, its decimals written when asked for; each denominator held once; the last try lifts all that fits |

The second is the one that counts. Where more rows and bounds hold than there
are unknowns, the multipliers are not unique, and the exact solve took 0 for
those of the rows it dropped. The rest then moved far from the floating-point
ones: on `cvxqp3_l`, 1,101 bounds had the wrong sign, by up to 5e5, though the
guess of what rests on a side was right. `cvxqp3_l` had not ended in an hour nor
`exdata` in two. Both take no pivot now.

`read` on all of them at 900 seconds, three at a time, `exact_memory` at 3,000
and the two large ones alone at 8,400 and 8,000 (`maros-meszaros.txt`):

| | 02-537 | now |
|---|---|---|
| proved | 132 | 137 |
| seconds on the 131 of both readings | 819 | 228 |
| with exact pivots | not counted | 8, at most 255 (`qsierra`) |

Every objective both prove is the same digit for digit. The one left is
`values`, which is not convex.

| model | seconds before | now |
|---|---|---|
| `stadat1` | 37 | 0.5 |
| `cvxqp1_l` | 600, with the factor in pairs alone | 175 |
| `cvxqp3_l` | over 3,322 | 340 |
| `exdata` | over 6,800 | 160 |
| `dtoc3` | 1,383 and 6.6 GiB | 198 and 2.7 GiB |
| `cont-300` | out of memory | 734 and 13.2 GiB, an objective of 97,815 characters |

## Cones

26 of CBLIB's 29 (`cblib.txt`), where 21 had bounds.

- **`qssp60`, `qssp90`, `qssp180`** in 28, 79 and 518 seconds. The correction
  left 2.8e-45 after five rounds, and the elimination of the remaining system
  multiplied it by 1e76 along the grid, 1e116 on `qssp90`. The rounds now go on
  to 1e-280 when the first point is refused, each worth 5 or 6 digits. The
  least-norm program tried in its place did not end in ten minutes.
- **`nb_L1`** in 8 seconds. It has a free column split in two. Lowering the cost
  of both, to bring the multipliers inside, let them grow together without end.
  Such pairs are found by their opposite rows and costs and treated as free.
- **`nql180`** in 287 seconds. One of its 130,080 equality rows follows from the
  rest. Entries that cancelled in the modular elimination stayed as zeros and
  were counted, no column of them gave a pivot, and the rest went to a dense
  matrix of 135 GiB. They are dropped when they cancel.
- **`nql30`, `nql60`, `nql90`** are left, by their data: 116, 236 and 356
  coefficients of 0.5000000000015, or 0.5000000000009 in `nql90`, where the rest
  are 0.5 and `nql180` has none. With 0.5 some rows follow from others; as
  written they do not, and meeting them exactly moves a column of `nql30` by
  108. With those coefficients at 0.5 the three get their bounds in 1, 6 and 28
  seconds.

## Checks

`jaos check` accepts the proofs of `nb_L1`, `qssp60`, `stadat1`, `cvxqp2_l` and
`exdata`, the last in 136 seconds, 2,268,000 exact products. `jaos check` and
`jaos verify` take `--opt`, so that a proof with numbers past the default limbs
can be judged; one read with too few limbs is now said to need more, where it was
called malformed. `qpfuzz.py`, `cnfuzz.py` and `treefuzz.py` with their two checkers
on 700, 250 and 200 models: no disagreement.

Changing every wrong sign at once before the walk was tried on `cvxqp3_l` and
dropped (`qp-block-pivots`).

## Exact MIPs

02-525's `tree.sh` on the 22 of MIPLIB 2017 that the floating-point tree closes
in 300 seconds (`miplib2017.txt`): ten prove where nine did, and both checkers
hold their trees. `swath1` is the new one, in 144 seconds and 4,973 nodes. The
nine take 8% more to half the time they took (`nw04` 26 seconds against 25,
`app1-1` 20 against 41). The other twelve stop on time with the bounds they had:
what they lack is cuts, not arithmetic.
