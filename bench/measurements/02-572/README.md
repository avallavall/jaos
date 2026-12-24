# 02-572: the eleven models HiGHS or SCIP close in under a minute

## Nodes pruned by rounding (J45)

`unitcal_7`, 300 s, one thread, every node program the tree prunes as
infeasible written out and given to HiGHS 1.15.1:

| run | nodes pruned | HiGHS agrees | HiGHS: optimal | HiGHS: unknown |
|---|---|---|---|---|
| the file's order | 130 | 130 | 0 | 0 |
| the file's order, failed nodes re-solved from nothing | 116 | 114 | 2 | 0 |
| rows and columns in order 1 | 417 | 415 | 0 | 2 |
| rows and columns in order 2 | 394 | 394 | 0 | 0 |

For the four doubtful nodes the original model was solved inside the node's
branching bounds, carried back through the MIP presolve's column map. HiGHS and
SCIP both find all four infeasible, at node 0. As a control, two of the boxes
were moved to where the optimal solution has the same columns: SCIP closes one
at the optimum, 19635558.244, and has that point in the other when its 60 s end.

So no pruned node held a point, and the prune stays as it is. The smallest sum
of violations of the four node programs is 2e-11 to 7e-9, under the feasibility
tolerance, and `jaos verify` proves three of them infeasible in exact
arithmetic.
