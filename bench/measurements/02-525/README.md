# 02-525: the exact tree written to a file and judged by two programs

J19, after 02-524: the exact MIP proved its answers and kept nothing of the
proof. `jaos_set_exact_proof` keeps the tree, `jaos_write_proof` writes it,
and two checkers follow it from the model alone: `jaos_check_proof`
(`src/treeproof.c`) and `tools/proofcheck.py`, one file of Python that reads
the MPS itself and shares no code with JAOS. The format and what makes each
record hold are in `docs/format-support.md`, "Tree proof files".

## What the proofs found

`treefuzz.py` writes random small MIPs with general and binary integers,
semi-continuous columns, SOS sets, indicator rows, free and unbounded columns
and fractional bounds. It solves each with and without `--exact`, writes the
proof, gives it to both checkers, then changes one number of the file up to
three times and asks both again. It found four faults that were there before:

- **The floating-point tree lost optima.** A branch on an SOS set held a
  semi-continuous member at its lower bound instead of 0, so that child was
  infeasible. `tests/data/sos_semi.lp` ended optimal at 3.77 where its
  optimum is 9. Releases 0.4.0 to 0.6.0 have it.
- **The exact tree called bounded models unbounded.** It took the
  relaxation's ray without asking whether the ray keeps the sets, the
  semi-continuous columns and the indicator rows (`sos_line.lp`,
  `ind_both_caps.lp`). A node whose LP is unbounded now branches until its
  ray keeps them.
- **A root cut could leave out an integer point.** An integer column with no
  finite bound took the side its rows imply, and the rounding measured it from
  that side as if it were whole. The side is now rounded inward first.
- **A root fixing could round away** when a tiny reduced cost put it past
  2^53.

After the fixes, 12,000 models (seeds 100000 to 101499 and seven more ranges)
agree: the two solves, both checkers on the proof, and both on each of the
33,000 changed files. About half of the changes still prove the answer, since
most numbers of a proof have room, and the two checkers say the same of each.

## MIPLIB 3

`tree.sh` on the 24, one thread, decimal data (`miplib3.txt`): all proved, and
every tree holds under both checkers. The longest solve is `misc07`'s, 33 s.
The C checker takes 13 s for the 24 together, 5.5 of them on `bell5`'s 384,901
nodes. The 24 files take 183 MB of text, `bell5`'s 114.

## MIPLIB 2017

The 22 models of the 240 that the floating-point tree closes in 300 s
(`02-491/`, with `eil33-2` right since 02-496), at 300 s each with both trees
inside that limit (`miplib2017.txt`): nine proved, and both checkers hold
their trees.

| model | exact optimum | nodes | solve, s | C checker, s | Python, s |
|---|---|---|---|---|---|
| `app1-1` | -3 | 891 | 41 | 0.04 | 0.5 |
| `eil33-2` | 233501979/250000 | 14349 | 162 | 33 | 320 |
| `markshare_4_0` | 1 | 1297709 | 43 | 9 | 121 |
| `pk1` | 11 | 254613 | 100 | 18 | 118 |
| `mas76` | 20002527071/500000 | 283777 | 109 | 45 | 215 |
| `air05` | 26374 | 1667 | 94 | 9 | 67 |
| `nw04` | 16862 | 25 | 25 | 8 | 67 |
| `neos-2987310-joes` | -121540597658181/200000 | 15 | 92 | 0.6 | 5 |
| `rmatr100-p10` | 423 | 939 | 172 | 0.6 | 7 |

The other thirteen stop on time with an exact bound. Their floating-point
trees close by what the exact one does not have: cuts of other families and
fixings. On `sp150x300d`, `p200x1188c`, `exp-1-500-5-5` and
`neos-3381206-awhea`, fixed-charge networks and packings, the exact bound
stays at 38% to 92% of the optimum. `enlight_hard` closes at the
floating-point root by its parity rows, and the exact tree has no such step.

## Gates

`make test`, `make sanitize`, the Python, R, Java and .NET suites, `make netlib
netlib-infeas` and `make miplib`: no record changes.
