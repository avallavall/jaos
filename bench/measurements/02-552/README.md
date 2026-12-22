# 02-552: the exact root of `qap10`

`qap10`'s floating-point tree takes about 20 s, and its exact tree had no bound
after 300 s. Its root's linear program ran 379,018 iterations, the count 02-503
had cut to 22,721 in the floating-point tree. That rule hands pricing to Devex
when a walk that starts from no basis drifts, and the exact root starts from the
basis of its incumbent, so it never applied.

The root now gets 1e9 work units from the incumbent's basis. Past them it starts
from no basis and the tree is marked heavy. A heavy tree prices its nodes by
dual Devex, gives its cut rounds the settings of the floating-point tree's, and
stops them at the first round dearer than the root.

| `qap10` | iterations at the root | first round of cuts | result |
|---|---|---|---|
| before | 379,018 | not done | no bound at 300 s |
| from no basis | 22,721 | 318,492 | time limit |
| with the cut rounds' settings | 22,721 | 16,272 | time limit, one node at 250,858 |
| as landed | 22,721 | 16,272 | **optimal, 340, 78 s, 9 nodes** |

`jaos check --proof` and `tools/proofcheck.py` both accept the proof, of
0.9 MB. Stopped at 40 s the solve publishes 333.37 as its bound.

The other trees do not move: the 24 of MIPLIB 3 give the same status, value,
nodes, cuts and proof size (`miplib3.txt`). Two forms with no mark were
refused (`exact-node-devex`): Devex in every tree takes `bell5` from 9,237 nodes
to 267,107, and so does a restart at four times the root's work.

`TODO.md` keeps the six that still have no proof.
