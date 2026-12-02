# 02-514 — swath1 since 02-508: its root bound, and two ideas refused

Taken on 2026-12-01 on ebff1f81 (02-513), for J36: `swath1`, one of
02-491's 20 solved, no longer closes in 300 s since 02-508 (`b08f2c17`),
and the root LPs that do not end in 300 s.

## swath1

`sw.sh` runs `swath1` to 4e10 work units on 02-513 (`head`) and on 02-513
with the cut re-solves priced as before 02-508 (`nodx`, `swv.py`), each
with and without the optimum as a cutoff, and `head` with more Gomory
rounds and with `--restart` (`swath1-read.txt`):

| arm | status | nodes | work units | root bound |
|---|---|---|---|---|
| `head` | work limit, 384.68 over 356.86 | 37,335 | 4.0e10 | 334.59 |
| `head --cutoff 379.0713` | closed, nothing under the cutoff | 43,475 | 3.6e10 | 334.59 |
| `nodx` | optimal | 4,868 | 7.7e9 | 334.59 |
| `nodx --cutoff 379.0713` | work limit, bound 346.74 | 50,302 | 4.0e10 | 334.59 |
| `head --restart` | as `head`: no incumbent at the root | 37,335 | 4.0e10 | 334.59 |
| `head --cut-rounds 2` | optimal | 5,833 | 1.11e10 | 337.63 |
| `head --cut-rounds 3` | optimal | 4,946 | 9.5e9 | 338.65 |
| `head --cut-rounds 5` | optimal | 1,936 | 6.5e9 | 339.06 |
| `head --cut-rounds 10` and `20` | optimal | 4,688 | 1.31e10 | 339.77 |
| `head --cut-rounds 20 --cutoff 379.08` | optimal | 2,244 | 7.0e9 | 339.77 |

Given the optimum as a cutoff from the start, both builds still grow
past 43,000 nodes, so what `nodx` found was a path, not a better tree.
What closes `swath1` on every path read is the root's bound: its first
round lifts it from 334.50 to 334.59, and the second Gomory round to
337.63 (`rounds-read.txt`), where `MIP_CUT_ROUNDS` stops at one. HiGHS's
root reaches 340.20 and its tree takes 107 nodes.

## Gomory rounds while they lift, on models of 1,000 columns or more

`gm.py` lets `MIP_GOMORY_MORE`'s rounds run, past `MIP_CUT_ROUNDS` and
while each lifts the bound by `MIP_GOMORY_MORE_STALL`, on a model with at
least 1,000 columns as well as on one with implied integers. Of the
models that `gomory-rounds-while-lifting` and `flat-root-gomory` lost,
all but `neos-3627168-kasai` (1,462 columns) are under 400. On MIPLIB 3 (`gm-read.txt`) the gate passes and reads
1.050x geometric, but `l152lav` reads 3.10x (482 nodes to 943); on the
2017 set nothing moves past 02-474's spread (`binkar10_1` 13,990 nodes to
11,283, `neos-3627168-kasai` 992,248 to 989,693 over a bound 962,231 to
960,772, `tr12-30` 130,610 to 130,649 over 130,261 to 130,266).

Under 02-474's five null offsets (`nulloffset.py`, `null-read.txt`) `l152lav`
reads 0.34e9 to 0.53e9 work units on 02-513, 1.32e9 to 2.35e9 under
`gm.py`, and 0.57e9 to 1.01e9 with two Gomory rounds alone: a second
round costs it on every path, and `swath1` needs one. From the
relaxation, 4656.36, `l152lav`'s first round lifts the bound 0.049% and
its second 0.091%; `swath1`'s first lifts 0.028% from 334.50 and its
second 0.91%. The first round, the one a rule could read before deciding,
lifts `l152lav` more. Refused as `gomory-rounds-large`.

## The aggregator on supportcase10

`supportcase10`'s 165,684 rows hold 9,660 equalities of two binaries and
4,880 rows parallel to an earlier one (`rowstat.py`); HiGHS's presolve
takes it to 105,209 rows and 8,955 columns and ends its relaxation in
206.6 s. JAOS's aggregator substitutes none of the equalities
(`sc10-read.txt`): every nonempty column has 10 entries or more, so a two-entry
row's Markowitz count passes `AGG_FILL_MAX`, though substituting out of a
two-entry row never adds a nonzero. `agd.py` lets such a row pass the cap:
the relaxation's presolve then removes 4,819 columns and rows, to 160,465
rows and 9,775 columns, but in 300 s the dual reaches 59,718 iterations
against 67,351 and neither ends; the merged columns cost each iteration
more. Refused as `agg-doubleton-fill`.

## The 55 still at the root

`root55.txt` lists the 66 instances 02-510's pair left at the root less
those 02-511's and 02-512's pairs took out; in 02-510's reading 18 of them
end 300 s with no root bound, their root LP unfinished, and the other 37
(`root37.txt`) end their root LP. `split514.py` ports 02-501's
`split.patch` to 02-513 for their split, where 02-512 put the dive's cap
beside the root LP's accounting. Run five at a time with 2.7 GB each, the
split ran the machine out of memory and was stopped before any solve
logged its summary.

## The split of the 37

Run again three at a time, then two at 5.5 GB for those that passed 2.7 GB,
on ebff1f81 with `split514.py` (`split37-seconds.txt`, `split37-work.txt`;
`neos-3402454-bohle` gave no summary under either cap). By the piece the
300 s ran out in: the cut rounds' LP re-solves on 14, the root's
heuristics on 10 (the feasibility jump's swaps on 6, the pump on 2, RINS
and a sub-MIP on 1 each), strong branching on 7, and the tree on 5, which
had left the root. Of all seconds the re-solves take 40.6%, the heuristics
25.8%, the root LP 11.9% and strong branching 8.2%.
