# 02-562: three open-pit mines, beside Hexaly's published figures

Taken on 2026-12-22 on the tree of 6fbd50f7, for TODO row J7. No code changed.

Hexaly publishes a comparison with Gurobi on the constrained pit limit problem
(CPIT): which blocks of a mine to dig in which year, each after the blocks
above it, within each year's capacity. The models are MineLib's. Its page is
dated December 21, 2026 and reads Hexaly 16.0 and Gurobi 12.0 for 10 minutes
on a Ryzen 7 7700. Its gaps are to the solutions of Jélvez et al. (2016).

`cpit.py` writes the model with one binary `w<b>_<t>` per block and year,
1 when the block is dug by then, a row per precedence and year, and the
capacities. It uses nothing special to mines. It also judges a point from
MineLib's own files. `read.sh` runs the three.

| Model | Blocks | Columns | Rows | JAOS | Hexaly 16.0 | Gurobi 12.0 |
|---|---|---|---|---|---|---|
| `newman1` | 1,060 | 6,360 | 28,844 | optimal, 24,176,864.82, 0.014% above the reference | 0.0% | 0.0% |
| `zuck_small` | 9,400 | 188,000 | 3.09M | no point, no bound | 0.6% | 86.9% |
| `kd` | 14,153 | 169,836 | 2.79M | no point, no bound | 0.4% | 25.4% |

The columns of Hexaly and Gurobi are gaps to the reference, as published.

- `newman1` is proved in 2,270 nodes and 45 s. The point breaks no precedence
  and no capacity, and the relaxation, 24,486,184, is the one MineLib
  publishes.
- On the other two the limit arrives inside the first linear program: node
  relaxations take 100.0% and 99.3% of the work. No heuristic runs before
  that program ends, so there is not even the point that digs nothing.

What the comparison is not: the machine is another one (Ryzen 5 9600X), it was
running other programs at about two of its twelve threads, and the problem was
chosen by Hexaly for its own page. JAOS could take all twelve threads and used
one: its first linear program and its tree run on one. The solver's clock,
`CLOCK_MONOTONIC`, ran 6 to 8% fast in that WSL session, so the limit of 600
came at 561 real seconds. None of this changes the second and third rows.

Sources: <https://www.hexaly.com/benchmarks/hexaly-vs-gurobi-on-the-constrained-pit-limit-problem-cpit>,
<https://minelib.org/v1/Datasets.xhtml>.
