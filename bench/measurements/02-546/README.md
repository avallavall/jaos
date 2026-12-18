# 02-546: a sub-MIP every 10 nodes

Of the eight models of `TODO.md` whose bound is the optimum, `02-545/` leaves
two open. Both get their better points from RINS below the root, and below
the root RINS ran every 100 nodes (`MIP_SUBMIP_EVERY`, never swept). Their
nodes take 2 s on `neos-827175` and about 10 s on `n2seq36q`, so in 300 s
RINS ran twice on the first and once on the second.

## What changes

`MIP_SUBMIP_EVERY` goes from 100 to 10. The sub-MIPs below the root still
share `MIP_SUBMIP_SHARE`, a tenth of the tree's work, so a tree with cheap
nodes runs them no more often in all than before; one with dear nodes runs
them as often as that share allows.

| | every 100 | every 10 |
|---|---|---|
| `neos-827175`, 300 s | 114.00153, 164 nodes | optimal at node 71 |
| `n2seq36q`, 300 s | 57000 | 56200 |

On `neos-827175` RINS finds 114.00152 at node 41 and the optimum 112.00152 at
node 71, whose bound it has held since the root. Every 20 and every 30 nodes
close it at node 71 as well.

## The reading

The 39 models solved in `02-544/` and `02-545/` and the two left of `TODO.md`
ran with 02-491's `run.sh`, 300 s each, one thread, three at a time, 13 GB
(`run/record.txt`, `run/list.txt`). 40 of the 41 close, none lost:
`neos-827175` closes in 225.7 s. The times that move by more than a few
seconds:

| | before | now |
|---|---|---|
| `eil33-2` | 40.3 s | 71.6 s |
| `cod105` | 111.0 s | 127.7 s |
| `binkar10_1` | 35.6 s | 45.0 s |
| `mas76` | 29.3 s | 36.9 s |
| `neos-860300` | 50.0 s | 57.1 s |
| `neos5` | 54.8 s | 38.0 s |
| `neos-3083819-nubu` | 32.4 s | 22.5 s |
| `neos-1582420` | 17.0 s | 10.7 s |

Of the 240 this makes 40 solved. A RINS that runs more often moves the trees
of every model that reaches it, open ones too, and those were not read again.

## The MIPLIB 3 baseline

`p0282` stood at 1.97x its MIPLIB 3 baseline after `02-543/` to `02-545/`, and
every 10, 20 and 30 nodes put it at 2.05x, 2.14x and 2.06x, past the gate's
2x. Against `02-545/`'s own results every 10 reads 1.0008x the work geometric
and 1.002x in total, `p0282` 1.04x. The baseline was taken again on
`02-545/`'s committed code, after the diffs of `02-543/` to `02-545/` had
been read (all 24 solved with the same objectives, 0.878x geometric), in its
own commit; this change is gated against it.

## Checks

Three tests that pinned a heuristic's point moved, because RINS now gets
there first: ZI rounding on `knapsack_rows(4, 25, 1)` runs 547 times for one
incumbent, and crossover and DINS take the market splits `(2, 18, 7)` and
`(2, 18, 26)`, where they still find the optimum.

## `n2seq36q`

Two more things were read on `n2seq36q` and neither closes it:

- Local branching (`--local-branching 20`) finds 52600 at node 1 and the
  optimum 52200 at node 2, but its subtrees leave the tree 3 nodes in 300 s.
  The bound is 52000 at the root, and `02-541/` took about 30 nodes to lift
  it to 52200.
- Its node LPs cost 21,000 to 37,000 dual iterations, as many from the
  parent's basis as from none: solved cold, the same LPs take 21,606 to
  37,463 iterations, where the root's LP before cuts takes 3,837. The cost is
  in the LP with the root's 700 cuts, not in the warm start, so a cold start
  when the warm one runs long would not help. A shorter stall before the
  dual perturbs its costs, 1,000 iterations in node solves, leaves 25 nodes in
  300 s against 26.

HiGHS 1.15.1 closes it in 54 s and 698 nodes, which is under 0.1 s a node.

### What closes it, and what that costs elsewhere

Its root bound is 52000, on the objective's grid of 200, and the optimum
52200 one step above. With its 94 rows that repeat others kept, the first
round of root cuts lifts the relaxation to 52199.99999999; the lift comes from
the Gomory cuts alone (with every other family off, 94 Gomory cuts reach it;
with Gomory off it stays at 52000). The repeated rows only move the root's
optimal basis on a degenerate vertex.

Gomory cuts also taken from a second basis, reached by solving the root's LP
again with each cost raised by 1e-6 × (1 + |c|) × a seeded share, lift it to
52099.99999999, which the grid makes 52200; 1e-4 and 1e-2 leave 52000. With
that and local branching at 20 flips the model closes in 170 s, at 10 flips in
229 s; at 3 flips it ends at 54200. Without local branching it ends at 55400.

Neither lands. The second basis puts four MIPLIB 3 models past the gate,
`enigma` at 32.5x, `misc03` at 11.1x, `misc07` at 2.3x and `bell5` at 2.1x
(1.35x geometric), and reads MIPLIB 2017's gap sum (`02-328/m17sum.py`)
8.95 against 8.80 with 9 solved against 10. Local branching at 20 flips reads
8.77, 0.996x, against `mip-local-branching`'s bar of 0.95x; both together read
9.07.

## Gates

On a snapshot of the code: `make test` and `make sanitize` pass; `make miplib
J=2` reads 0 regressed and 10 trees at other nodes against the new baseline;
`make netlib netlib-infeas J=12` and `make netlib-kennington J=2` read 0
regressed. `make miplib2017` solves 10 of 30 as before, but not the same 10:
`neos5` closes at 9.97e9 work units and `binkar10_1`, which closed at 9.70e9,
reaches the limit holding its optimum. Of the others at the limit, 6 end
with better incumbents (`gen-ip002` at its optimum, `mas74` 12156 to 11891,
`neos-2657525-crna` 42.8 to 13.5, `beasleyC3`, `graphdraw-domain`,
`markshare2`) and 4 with worse ones (`csched007` 401 to 405,
`neos-3754480-nidda`, `supportcase26`, `tr12-30`).
