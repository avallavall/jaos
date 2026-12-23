# 02-567: the large MIPs JAOS closes, read again

`02-559/` to `02-566/` changed the simplex, the cuts and the tree. The gates
read MIPLIB 3 and thirty models of MIPLIB 2017, so the models of the benchmark
set that JAOS closed in 300 s were read again, with four that those changes
aimed at. The other 195 were not.

## `app1-1` was lost, and is back

It closed in 15 s and 9,091 nodes, and after `02-564/` it did not close in 300 s.
Its root bound is already the optimum, -3, and no node can raise it: the tree
only looks for a first integer point, and the points it tries are the vertices
its relaxations end at. The perturbation of the node solves sends each of them
to another vertex of a face where all cost the same.

100 s each, with the rows and columns permuted by `02-551/permute.py`, nodes:

| seed | before `02-564/` | with it | now |
|---|---|---|---|
| none | 9,091 | open | 9,091 |
| 1 | 4,363 | open | 4,363 |
| 2 | 2,805 | 14,294 | 2,805 |
| 3 | 647 | 279 | 279 |
| 4 | open | 15,678 | open |

The two halves of `02-564/` apart: without the perturbation it closes in the
same 9,091 nodes, and without the conjugates it stays open.

**The rule now:** a tree with no incumbent does not perturb its nodes. The
twelve models read beside it (`neos-827175`, `cod105`, `supportcase6`, `irp`,
`neos8`, `neos-1582420`, `cbs-cta`, `n2seq36q`, `air05`, `rmatr100-p10`,
`swath1`, `neos-860300`) keep what `02-564/` gave them: eleven take the same
nodes, with 1.0006x the work at most, and `swath1` 0.989x the work.

MIPLIB 3 moves by 579 work units on `gen`. MIPLIB 2017 at 1e10 solves the same
12, with the same bounds and incumbents.

## The reading

`solved.txt`: 300 s each, one thread, three at a time. The 41 all close, and so
do `beasleyC3` and `mc11`, in a second each, by the cuts of `02-563/`. The count
of the 240 goes to 43. `neos-911970` stops at a bound of 54.264 against 54.76,
and `timtab1` at 688,845 against 764,772, where `02-541/` read 54.193 and
577,765. None of the 45 answers misses its reference.
