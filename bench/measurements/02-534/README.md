# 02-534: quadratic rows over many columns

A quadratic row was factored dense, so one over more than 3,000 columns was
refused and one just under took seconds. It is now split first: where its
matrix falls apart each group of at most 64 columns gets a row and a bound of
its own, and a matrix in one piece goes through its sparse factor.

`widegen.py` writes a linear objective over a ball whose matrix is diagonal
(`diag`) or a chain of neighbours (`chain`). Wall seconds on one machine, with
the work of both in `wide.txt`:

| model | before | after |
|---|---|---|
| `diag`, 1,000 columns | 0.17 | 0.02 |
| `diag`, 2,900 | 5.6 | 0.05 |
| `diag`, 20,000 | refused | 0.35 |
| `chain`, 2,900 | 5.5 | 0.13 |
| `chain`, 20,000 | refused | 3.6 |

The work units do not show it: the dense factor was never charged for its
cube. The objectives agree to the sixth digit for a chain, whose factor adds
`CONIC_QC_RIDGE` to the diagonal, and to the last for a diagonal.

A matrix that ties more than 3,000 columns together with more than 8 entries a
column goes through the same sparse factor, however full it comes out.
