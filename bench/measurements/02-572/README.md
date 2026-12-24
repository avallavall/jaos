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

## A pool of cuts that hold in the whole tree

SCIP closes `neos-911970` in 1,083 nodes. Run without its aggregation cuts or
without its cut pool it does not in 60 s, 12,769 and 75,850 nodes. JAOS took
307,340 nodes to 300 s and its bound stood at 54.239 of 54.76.

The tree now looks for c-MIR, aggregated MIR and tableau MIR cuts at its nodes,
over the root's bounds, and every node reads the pool they fill
(`docs/methods.md`). `node-pool-scan` in the refusals was this with cuts of one
row only.

| `neos-911970`, 300 s | nodes | bound | work units |
|---|---|---|---|
| before, the file's order | 307,340 | 54.239 | open |
| after, the file's order | 2,785 | 54.76 | 1.43e10, closed |
| after, order 1 | 1,593 | 54.76 | 1.23e10, closed |
| after, order 2 | 1,140 | 54.76 | 6.56e9, closed |

The first form summed the Gomory cuts of a node, which hold only below it, into
cuts it then used everywhere. No answer in the table's models was wrong, but of
90 random models of `tests/test_nodepool.c` two were. Those rows stay out now,
and the test fails if they come back in.

What set the rules, all in work units against the code before:

| | MIPLIB 3, 24 models | `neos-911970` in order 2 | `neos5` |
|---|---|---|---|
| from the first node, no local cuts | 1.45x | not read | not read |
| from the first node, with them | 1.19x | not read | not read |
| from node 100, stops at 0.3 after 25 searches | 1.03x | closed or open with the search's share | 1.40x |
| stops at 0.2 after 50 | 1.01x | closed | open at 9.4x |
| stops also when a search finds under two cuts | 1.06x | closed | 1.04x |
| waits as the late root does, and under two cuts must match branching | 0.976x | closed | 1.04x |

Taking only cuts deeper than 0.01, 0.03 or 0.1 leaves `neos-911970` open at
54.49, 54.28 and 54.18. Leaving out cuts of more than 200 or 1,000 coefficients
leaves `neos-2978193-inde` open where it closed: the tableau's cuts, 3,775
coefficients each, are the ones that lift it.

On closed models whose tree passes 100 nodes and has mixed rows:

| | work, times the code before |
|---|---|
| `binkar10_1` | 0.69x |
| `cbs-cta` | 0.80x |
| `h80x6320d` | 0.91x |
| `mas76` | 1.38x |
| `mik-250-20-75-4` | 0.33x |
| `n5-3` | 1.37x |
| `neos-1171448` | 0.63x |
| `neos-860300` | 0.89x |
| `neos17` | 1.14x |
| `neos5` | 1.04x |
| `pg` | 0.54x |
| `swath1` | 0.65x |

`app1-1`, `markshare_4_0`, `pk1` and `rmatr100-p10` read 0.96x to 1.05x.

At 1e10 work units the 2017 set closes the same models and its gap sum goes
from 7.57 to 7.25: `timtab1` from 0.38 to 0.12, with a point at 785,376 where it
had 1,087,616, `graphdraw-domain` from 0.42 to 0.38 and `neos-911970` from 0.014
to 0.008. `glass4`, `supportcase26`, `assign1-5-8` and `neos-3627168-kasai` lose
0.002 to 0.018.

## Local branching has a limit

On `neos-2978193-inde` with its rows and columns in order 2, one slow node
started local branching, whose first tree took 24 times what the solve had
spent, and whose second ran again for a point better by 2e-14: 99.5% of 300 s.
A local branching tree may now take four times what the solve has spent, and it
runs again only for a point that is better by more than the gap. `n2seq36q` and
`irp`, the two models it was made for, take up to 3.1 and 0.4 times.

## Bounds that hold with a binary at 1 and at 0

SCIP lifts the root of `istanbul-no-cutoff` well past JAOS's, and it needs both
its cuts and its probing: 14,700 bounds, then 48,000 lowered coefficients.
JAOS tried binaries at both sides only to rule one side out, and followed only
integer columns. Now it follows the continuous ones too and keeps the bounds
both sides leave.

| `istanbul-no-cutoff`, 300 s | root | bound | nodes |
|---|---|---|---|
| before | 59.26 | 119.68 | 941 |
| after | 76.69 | 149 | 621 |

At 200 s the tree without them stands at 94.26 and with them at 134.40.

Kept on every model, 23 of the 69 change. Two that closed stay open
(`neos-1171448`, `hypothyroid-k1`) and `triptim1` takes 7.3 times its work.
What tells them apart is how many coefficients each bound lowers after the first
round:

| | bounds | coefficients | each |
|---|---|---|---|
| `piperout-08` | 157 | 915 | 5.8 |
| `istanbul-no-cutoff` | 1,634 | 7,690 | 4.7 |
| `roll3000` | 309 | 1,124 | 3.6 |
| `neos-1171448` | 2,457 | 4,914 | 2.0 |
| `piperout-27` | 680 | 797 | 1.2 |
| the other 18 | 1 to 13,296 | 0 to 69 | under 0.6 |

Under 3 the presolve now starts again without them, and the tree is the one of
before: 1.00x, 1.04x and 1.02x on the three above. `piperout-08` takes 0.76x.

`roll3000` closes with them at 12,890, its optimum, in 4,227 nodes and 9.82e10
work units, where 300 s left its bound at 12,588.8. With its rows and columns in
two other orders it stays open, at 12,539.8 and 12,819.3 with points at 13,121
and 12,905, so it does not count as closed.
