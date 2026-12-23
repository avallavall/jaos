# 02-564: what a node of neos-911970 costs

`neos-911970` assigns 35 jobs to 24 machines, in eight groups of three alike.
Each machine has two capacity rows, and only the slack of those rows costs
anything. HiGHS and SCIP close it in seconds. JAOS stopped at 1e10 work units
with 3,837 nodes and its bound at 54.17, against the optimum 54.76.

## Where the work goes

A node's relaxation took about 200 dual steps, nearly as many as the root's
from nothing (234), and 80% of them were degenerate: with costs on 48 columns
out of 888, almost every step has a reduced cost of zero to leave by. Strong
branching, which TODO suspected, takes 10% of the work. The relaxations take
46% and the heuristics 43%.

1,500 nodes from the optimal point, without heuristics, one thread:

| what changes | iterations a relaxation | work a relaxation |
|---|---|---|
| nothing | 204 | 1.96e6 |
| perturb after 25 degenerate steps | 53 | 5.34e5 |
| **after 50** | **41** | **3.96e5** |
| after 100 | 83 | 8.6e5 |
| after 200 | 83 | 9.1e5 |
| after 400 | 114 | 1.07e6 |
| exact steepest-edge weights | 189 | 1.94e6 |
| every node from nothing | 1,005 | 6.4e6 |

## What landed

- **The dual perturbs under the root too** (only with an incumbent since
  `02-567/`), after 50 degenerate steps
  (`PERTURB_NODE_STEPS`), in trees whose relaxations average 30 iterations or
  more (`MIP_NODE_PERTURB_ITERS`). A perturbed solve that then stalls for
  `nrow + ncol + 1` iterations starts again without it. That guard is what
  `node-perturb-degenerate` asked for (`02-543/`).
- **Orbital branching also reads the generators' conjugates**
  (`jm_symmetry_close`). The search returns, for three machines alike, the
  exchanges (1 2) and (2 3). A node that has fixed machine 2 loses both, and
  with them the exchange (1 3) that still holds. Conjugating one by the other
  gives it. Only models with 0.9 of their integer columns in orbits do it
  (`MIP_SYMMETRY_CLOSE`).

## Readings

MIPLIB 3 reads 0.969x geometric and 0.992x in total. `stein27` goes from 1,875
nodes to 785 (0.57x) and `misc06` from 60 to 31 (0.82x). `blend2` takes 1.15x
and `l152lav` 1.07x; the other models stay within the baseline's bounds.

Models picked by hand from the 240, to the optimum, 300 s at most, work units:

| model | before | now |
|---|---|---|
| `neos-827175` | 1.19e11, 71 nodes | 3.12e10, 21 nodes |
| `cod105` | 1.45e11, 296 nodes | 1.06e11, 8 nodes |
| `supportcase6` | 4.46e10, 98 nodes | 3.25e10, 93 nodes |
| `neos-1582420` | 4.78e9, 502 nodes | 3.66e9, 360 nodes |
| `irp` | 5.69e10, 19 nodes | 5.41e10, 19 nodes |
| `neos8` | 7.04e10, 3 nodes | 6.80e10, 3 nodes |
| `air05` | 1.43e10, 926 nodes | 1.43e10, 1,352 nodes |
| `rmatr100-p10` | 1.93e10, 2,011 nodes | 1.93e10, 2,054 nodes |
| `cbs-cta` | 1.30e10, 2,701 nodes | 2.84e10, 1,800 nodes |
| `n2seq36q` | 6.93e10, 5 nodes | 2.68e11, 19 nodes |

`eil33-2`, `nw04` and `neos-3083819-nubu` do not change. `n2seq36q` still
closes, in 109 s against 43. That is the order of its rows more than the rule:
with its rows permuted by `02-551/permute.py` under four seeds, neither
version closes it in 300 s. `cbs-cta` under the same four seeds:

| seed | before | now |
|---|---|---|
| 1 | 2.01e10, 1,000 nodes | 2.14e10, 1,000 nodes |
| 2 | 2.15e10, 1,200 nodes | 9.25e9, 400 nodes |
| 3 | open at 300 s | open at 300 s |
| 4 | open at 300 s | 3.26e10, 1,600 nodes |

So the two that read worse in the table above do not read worse in general.

MIPLIB 2017's thirty at 1e10 solve 12 before and now, the same ones, and the
gap sum of `02-328/m17sum.py` goes from 8.722 to 8.696. `neos-911970` goes
through 21,252 nodes where it went through 3,837, and its bound from 54.166 to
54.202 against 54.76. `csched008` goes from 147 nodes to 2,697 with the same
bound. The bounds of `assign1-5-8`, `csched007`, `neos-3627168-kasai` and
`graphdraw-domain` rise; that of `supportcase26` falls. The incumbents of
`mad` and `graphdraw-domain` improve and those of `neos-2657525-crna`,
`tr12-30`, `supportcase26` and `neos-3627168-kasai` get worse.

## What did not

SCIP closes `neos-911970` in about 1,083 nodes. Taking its parts away one at a
time: without symmetry 18,000 nodes do not close it; with cuts at the root
only it does not close; without the pool of global cuts read at the nodes it
does not close either. The family that matters there is the aggregated MIR.

So a pool of global cuts was tried at JAOS's nodes, filled by the single-row
MIR over the global bounds and read every few levels. On `neos-911970` at 4e9
the bound goes from 54.195 to 54.221 at every fourth level, and falls to 52.63
at every second. `p0201` takes 1.28x and `bell5`, before the rule on
symmetry, 1.25x; read at every node `bell5` takes 11.96x. The gap sum of
MIPLIB 2017 goes to 8.769 against 8.748 without it. Refused (`node-pool-scan`).

A cap on the iterations of a perturbed solve, at 0.5 to 4 times the rows,
sends `neos-911970`'s first nodes back to the slow solve. Waiting ten nodes
before perturbing does the same, and local branching, which runs where nodes
are slow, then takes 65% of the work. Neither landed.

The bound of `neos-911970` still moves by its cuts, not by its nodes: six
times the nodes lift it by 0.03.
