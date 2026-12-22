# 02-558: the exponential cone

`u >= v exp(w / v)` over continuous columns, in the conic interior point. It
is the cone of geometric programs, entropies and logistic models. `docs/methods.md`
says how it works, and `docs/tolerances.md` has its constants.

## Programs of known optimum

`gpgen.py` draws the answer first and writes a geometric program around it:
the point, the weights of each posynomial and the multipliers fix the data,
and the program is convex, so the point is optimal. `gpfuzz.py` solves them
and compares. Seeds 1 to 9600, one thread:

| | JAOS |
|---|---|
| optimal, within 1e-7 | 9,600 of 9,600 |
| median relative error | 9e-17 |
| largest | 2.6e-8 |
| iterations each | 13.7 |

Clarabel at its own tolerances, on the first 800: 20 not solved, median error
1e-9, largest 5.3e-8.

The same programs spoilt, so that no point meets them or the objective has no
end:

| | with no answer | wrong answers |
|---|---|---|
| infeasible, 5,600 | 11 | 0 |
| unbounded, 5,600 | 2 | 0 |

The 13 end `numerical_error`: the walk ends at a certificate the checker does
not take at 1e-7, or stops short of one. Before the certificate was closed onto
the dual cone, 361 and 286 of the first 800 of each ended so.

## CBLIB

`cblib.sh`, the 47 continuous models with exponential cones, JAOS and Clarabel
in turn, one thread (`cblib.txt`):

| | JAOS | Clarabel |
|---|---|---|
| optimal, or infeasible (`isil01`) | 47 | 46, and 1 almost solved |
| iterations | 973 | 984 |
| seconds, all | 40.4 | 47.3 |

A model takes JAOS 0.82x Clarabel's time, geometric, with 10 ms added to
both. Where the two disagree in the last digits, JAOS's is the point the
checker accepts at 1e-7.

## The order of the factor

`LogExpCR-n500-m1600` and `m2000` first took 48 and 68 s, seven times
Clarabel's. The ordering leaves the nodes with more than `10 sqrt(n)`
neighbours for last (`CHOL_DENSE`), and it forgot them: a node tied to
hundreds of them counted as one of a few neighbours. Chains were then eliminated from the wrong
end, and each elimination carried the 500 along. Below about 1,400 cones the
500 columns were under the limit and nothing showed.

Taking the limit away is no answer. The degree now counts the neighbours left
for last, which costs one number a node. Work units, in 1e9:

| | before | no limit | counted |
|---|---|---|---|
| `LogExpCR-n500-m1200` | 14.71 | 14.73 | 14.71 |
| `LogExpCR-n500-m1600` | 87.91 | 20.35 | **18.91** |
| `LogExpCR-n500-m2000` | 109.28 | 26.72 | **23.18** |
| `LogExpCR-n100-m2000` | 4.09 | 1.34 | **1.08** |
| `LogExpCR-n20-m2000` | 0.45 | 0.35 | **0.22** |
| `cx02-200` | 1.89 | 10.31 | **1.60** |
| `mra02` | **0.33** | 0.50 | 0.36 |

## The constants

`sweep.sh` builds one variant at a time and runs 2,000 programs of each kind
and the 34 CBLIB files under 400 KB (`sweep.txt`). None beats the values taken
on both answers and iterations. Scaling always with the dual barrier's
Hessian, the simple way, leaves 674 of the 6,000 with no answer.

## What it does not do

- Integer or semi-continuous columns, SOS sets, indicator rows and exact
  solving beside the cone: refused by name.
- `min -w` over `u >= exp(w)` with `u` free improves only along a curve. There
  is no ray, and it ends `numerical_error` after 206 iterations.

`TODO.md` J44 has what is next.
