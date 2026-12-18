# 02-545: a column of no cost that sits in one row leaves the MIP presolve

Two of the eight models of `TODO.md` whose bound is the optimum hinge on one
reduction the MIP presolve did not make: a column with no cost that appears in
a single row.

## The two models

`neos-3402294-bobin` has 591,076 rows, 2,616 binaries and 288 continuous
columns. 132 equality rows each read `s − t − Σ x = −1` over 14 binaries in
a chain, `x₁ ≥ x₂ ≥ … ≥ x₁₄`, written as 91 pairs twice, and `t` is a
continuous column of no cost in no other row. With `t` gone the row is
`Σ x − s ≤ 1`, the last binary of the chain only tightens rows and costs
nothing, and the MIP presolve's step by cost and rows fixes it at 0, then the
next one up, to the head of the chain. With all 1,848 such binaries at 0 the
532,224 rows `x + y + z ≤ 2` that join them are empty. HiGHS 1.15.1 leaves
32,932 rows and 792 columns and closes the model in 111 s and 899 nodes.

`triptim1` has 30,055 columns, 9,597 of them general integers, and 9,579
equality rows of integer columns. 4,808 of its integer columns of no cost sit
in one equality row with coefficient ±1, among integer columns with whole
coefficients, so the row makes them whole by itself. JAOS never had a point
in 300 s; HiGHS finds one at its root after 66.7 s.

## What the presolve does now

At the start of each pass, a column of no cost with one live entry leaves,
and its bounds move to the row's sides: with `a > 0` the row `l ≤ a·x + r ≤ u`
becomes `l − a·hi ≤ r ≤ u − a·lo`, a side going to infinity with the bound.
A continuous column always leaves; an integer one only when its coefficient
is ±1 and the rest of the row are integer columns with whole coefficients and
whole sides, so that any value the row allows it is whole. One column leaves
a row per pass, and the rows are read again after the step.

The presolve keeps the row as it was, its entries and sides. On the way back,
once every column of that row has its value, the column takes the value
closest to 0 that the row and its bounds allow. A cut carried over a restart
that holds such a column is dropped, since it cannot be written without it.

| | before | now | HiGHS 1.15.1 |
|---|---|---|---|
| `neos-3402294-bobin`, 300 s | 0.355 | optimal in 22 s, 1 node | 111 s |
| left | 577,300 × 2,904 | 32,932 × 792 | 32,932 × 792 |
| columns taken out | | 264 | |
| binaries fixed by cost and rows | 0 | 1,848 | |
| `triptim1`, 300 s | no point | optimal in 29 s, 1 node | 66.7 s |
| columns taken out | | 4,808 | |
| `neos-827175`, 300 s | 116.00153 | 114.00153 | |
| left | 14,103 × 32,420 | 14,039 × 31,598 | 14,039 × 31,624 |

On `bobin` the root then finds 0.22 by the jump, 0.1205 by the jump under the
objective row of `02-544/`, and the optimum 0.06725 by threshold accepting
over the partitioning rows. On `triptim1` the root's LP is integral.

## A sign that went the wrong way

The first form computed the column's interval for a negative coefficient by
swapping the row's sides twice, so it read `[hi, lo]`. For a continuous
column the end it then took was still feasible, and 600 random models of rows
with a slack passed. With integer columns a random model failed: a value of 4
above its bound 3. The interval now follows the coefficient's sign once.

## The schedule search

The MIP 2017 gate read `csched008` with no point and `csched007` at 480
against 389. The search over the jobs' starts of `02-472/` looks for a chain
of equality rows linked by profile columns, and takes the capacity of the
last one from a continuous column in that row alone. That column is one the
presolve now takes out, and the last row becomes one with two sides. The
search now also takes a chain whose last row has two finite sides and no
such column: the sides give the same capacity a column with bounds
`[l − u, 0]` would. Both models find their point again, 175 and 407 at the
root.

## Which models change

`census.py` runs the 240 with each binary and stops each solve after the
presolve (`census.txt`). The presolve takes such columns out of 81.

## The reading

The 7 models of the census that `02-544/` solved and the 8 of `TODO.md` ran
with 02-491's `run.sh`, 300 s each, one thread, three at a time, 13 GB
(`run/record.txt`, `run/list.txt`); `neos-960392` is in both. 12 of the 14
close, none lost. Against `02-544/run/record.txt`:

| | before | now |
|---|---|---|
| `neos-3402294-bobin` | 0.355 | 22.9 s, 1 node |
| `triptim1` | no point | 34.3 s, 1 node |
| `swath1` | 129.7 s, 68,478 nodes | 22.5 s, 4,820 nodes |
| `supportcase6` | 42.5 s | 51.8 s |
| `neos-3083819-nubu` | 16.4 s, 5,737 nodes | 32.4 s, 15,513 nodes |
| `neos-827175` | 116.00153 | 114.00153 |
| `n2seq36q` | 57000 | 57000 |

The others move by under a second. Of the 240 this makes 39 solved. The 74
other models of the census were open before and were not read again.

## Checks

`tests/test_mippresolve.c` has two new tests: a row with a slack of no cost,
which leaves and comes back inside its bounds, and 600 random models whose
rows each hold a slack of no cost, continuous, with a random sign and bounds
that may be infinite, beside binaries and small integers. Each is solved with
and without the MIP presolve, the two agree, and `jaos check` passes the
point on the original model; 2,100 slacks leave.

## Gates

On a snapshot of the code: `make test` and `make sanitize` pass; `make miplib
J=2` reads 0 regressed and the trees of `02-544/`, 0.9999x the work; `make
netlib netlib-infeas J=12` and `make netlib-kennington J=2` read 0 regressed;
`make miplib2017` solves the same 10 of 30, `csched007` ends at 401 against
389 and `timtab1` at 764772 against 764774.
