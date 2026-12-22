# 02-563: cuts over the nodes of a fixed-charge network

`beasleyC3` is Beasley's Steiner tree problem `steinc3`, 500 nodes and 82
terminals, written with one flow: an arc's binary pays its cost, and lets up
to 82 units through. JAOS held it at 745 to 758 after 1e10 work units, against
the optimum 754. Its cuts came from rounding a row, or up to six rows chained
one column at a time. The cut a Steiner tree needs is over a set of nodes:
some arc into any set with a terminal and no source is open.

`net-cutset-mincut` had tried them on `p200x1188c` alone, one cut a terminal,
always the one next to the source, and written without the flow columns
(`02-330/`). `cutset.py` of that folder does as badly on `beasleyC3`: 46.8
after 60 rounds. `cut2.py` takes the cut at both ends and prefers few arcs. It
reaches **754.0000 in 13 rounds**.

`src/netcut.c` finds the sets and the c-MIR that was there writes the cuts
(`docs/methods.md`). They are added to the root's other cuts. One thread:

| model | limit | before | now |
|---|---|---|---|
| `beasleyC3` | 3e9 | 742 to 773, 303 nodes | **optimal, 2 nodes, 3.98e8** |
| `mc11` | 2e9 | 11320 to 11939, 14 nodes | **optimal, 1 node, 5.70e8** |
| `p200x1188c` | 3e9 | optimal, 10 nodes, 1.31e9 | 1 node, 1.07e8 |
| `sp150x300d` | 3e9 | optimal, 5 nodes, 1.59e7 | 2 nodes, 0.87e7 |
| `exp-1-500-5-5` | 3e9 | optimal, 27 nodes, 3.20e8 | 7 nodes, 2.14e8 |

The separator takes 0.7% of the work on `tr12-30` and 10% on `beasleyC3`.

MIPLIB 2017's thirty at 1e10 solve 12 where they solved 11, and the gap sum of
`02-328/m17sum.py` goes from 8.740 to 8.722. Beside the models above,
`neos-3627168-kasai` holds 961,514 to 990,660 where it held 960,599 to 990,910.
`tr12-30` finds 130,655 for 130,717 and its bound goes from 130,295 to 130,283.
`neos-3754480-nidda` takes 4% fewer nodes in the same work and the other
twenty-two do not change.

MIPLIB 3 reads 1.006x geometric with none regressed. All of it is `blend2`,
2,765 nodes to 3,231: it gets no cut from this, and the work the separator
spends at its root moves the turn of the tree's heuristics.

## What the sweep said

Work units on four models at 2e9; `beasleyC3`, `exp-1-500-5-5`, `p200x1188c`
and `sp150x300d` in that order (`sweep.txt`).

- **In place of the other cuts, or with them.** Alone they close `beasleyC3`
  in 5.9e8 against 8.7e8, but `exp-1-500-5-5` and `p200x1188c` stop closing,
  and `tr12-30`'s root falls from 129917 to 100621. They go in with the rest.
- **Several sets a terminal**, raising the cut arcs and asking again: 1, 3, 6
  and 12 close the same models, and 1 takes the least work. The repeat is not
  in the code.
- **How alike two cuts of a round may be:** 0.9. 0.99 is 1.8x dearer on
  `exp-1-500-5-5`, 0.5 1.4x.
- **How many a round keeps:** 200, `MIP_NET_CUT_CAP`'s value. 500 leaves
  `beasleyC3` open at 1e9, 1000 takes it 3.4x the work.

A bound `x <= c + u y` with `c` the column's lower bound, which the presolve
leaves when it merges a node with one arc in and one out, counts for these
cuts: without it `sp150x300d` takes 1.6x the work. In the ordinary c-MIR rounds
it changed nothing on the five models and is not there.

## Validity

A build with `MIP_NET_MIN_COLS` at 1 puts every small model in network mode.
02-539's `cutfuzz.py` read 2,200 of its models that way, 731 of them networks:
the floating-point answer, the exact one and both checkers agree on all but
one. That one, seed 9041, is a knapsack with 0.1 and 3.3 in its data, whose
optimum is -79 over the decimals and -78 over the doubles; the tree before this
change says the same. `tests/test_netcut.c` holds the sets of a small network,
under rows of any sign and size, and 12 Steiner trees solved with the cuts and
without.
