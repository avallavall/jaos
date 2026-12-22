# 02-556: integer columns with no bound on a side

An integer column with no bound could take the exact tree down it for ever.
The model may be infeasible because of two such columns that the rows hold
together, `2x - 2y = 1` in the smallest case, and branching on either one only
moves the pair along.

The remedy is a combination of the columns that the rows keep in a bounded
range, `x - y` above. `src/openform.c` finds them all with one linear program
and an integer elimination, and the tree starts again with each as a row to
branch on (`docs/methods.md`, "Exact solving with no tolerances"). The proof
format already had the record.

## The random models

`gen.py` writes the models of `02-525/treefuzz.py`, and `ends.sh` solves each
under `--exact` with 4 s.

| models | | infeasible | optimal | unbounded | no end |
|---|---|---|---|---|---|
| 2,969 (seeds 0 to 2999) | before | 1,634 | 873 | 442 | 20 |
| | now | 1,646 | 874 | 449 | **0** |
| 9,911 (seeds 200000 to 209999) | before | 5,502 | 2,960 | 1,374 | 75 |
| | now | 5,543 | 2,964 | 1,401 | **3** |

A seed whose model has no integer part is left out. No model that had an
answer changed it. Of the 3 left, 209802 needs more than 4 s,
205312 has no answer from SCIP in 20 s either, and 208170 ends
`numerical_error`, its infeasibility certificate failing the exact test; it was
a time limit before.

9 of the first 20 hung in the floating-point tree and not in the exact one: it
looks for a point when the relaxation is unbounded, with the same dive. It
branches on the same combinations now.

## What else came out

- **A step in a proof that did not hold.** `openfuzz.py` gives every proof to
  both checkers, and they refused one tree of 5,500: a cut deeper than its
  derivation. The exact tree fixes a column by its reduced cost, and it wrote a
  side weaker than the one the rows already imply; a later cut then measured
  from the implied side. A side the tree writes is now never weaker than the
  implied one. The fault was in the released code. The answer of that model was
  right, and `--proof` refused to write the file.
- **A crash in the floating-point tree.** After the diving heuristic the node's
  own point is read again, and a value within 1e-6 of a whole number could land
  on the other side of it. No column was left to branch on and the tree read
  before the start of an array. `tests/data/int_dive_vertex.mps` is the model.

After both, `openfuzz.py` on 11,000 models (seeds 400000 to 405499 and 410000
to 415499): the two solves and the two checkers agree on every model and on
every changed proof.

## The constants

2 s each on the 9,911 (`EXACT_MIP_OPEN_DEPTH` and `MIP_OPEN_NODES`; nodes of
the models that end):

| | no end | nodes |
|---|---|---|
| 20 and 500, as landed | 4 | 62,288 |
| depth 10 | 4 | 60,430 |
| depth 40 | 4 | 65,613 |
| first search at 100 nodes | 4 | 58,783 |
| at 2,000 | 4 | 74,837 |

All of them end the same models. The landed pair keeps both searches out of
MIPLIB 3, whose 24 trees do not move, nodes and digests included.
