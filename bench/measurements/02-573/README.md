# 02-573: a second order for the models that close in one

`02-572/` left `app1-1` closing at 28 times the work it took, and three models
that close as their files are written and not in the two other orders of
`02-551/permute.py`: `neos-950242`, `roll3000` and `neos-2978193-inde`. One
thread, at most two processes at a time with builds and tests in them, on a
machine in use, so everything here is work units.

## `app1-1`: a point from its five columns

Its bound reaches the optimum, -3, by node 600, and its point came at node
11,009. Every row hangs on five continuous columns that sum to 1: 1,225 linear
functions of them fall in 25 groups, and a binary is 1 when its function is the
least of its group. With the five held the rest is settled. Of 4,000 random
values of the five, 75% complete to a point and 7.7% to an optimum.

What was tried after the bound has stood still for some nodes, 6e9 at most each (the first row has no limit):

| | as written | order 1 | order 2 |
|---|---|---|---|
| before | 3.50e10 | 1.43e10 | 4.60e9 |
| the tree dives, 200 nodes after | open | open | open |
| the tree dives, 500 nodes after | open | open | open |
| the feasibility jump at each node, the objective held at the bound | open | 2.87e9 | open |
| the same, a tenth of the work each | open | 3.61e9 | 3.50e9 |
| the same, inside the node's bounds | open | 1.39e9 | 3.55e9 |
| the same, and an LP ends the jump's best point | open | 1.35e9 | open |
| **the five columns held at the relaxation's values** | **9.6e8** | **8.0e8** | **9.2e8** |

The jump spends its budget in 200 moves: each one prices five columns that sit
in 1,175 rows. It ends with 8 to 17 of the 25 groups unsettled.

The sub-MIP that holds them runs on a model where at most 1% of the columns are
continuous, have no cost and sit in 5% of the rows each. In MIPLIB 3 and the
two sets of MIPLIB 2017 those are `app1-1` and `app1-2`, once the presolve has
left its integer columns as such: `traininstance2` and `traininstance6` have
such columns in their files, and the tree finds that they are whole. Eleven
models with a column like that were read with it and without it at 2e10, and the
answer is the same on all.

On random models of the shape, 20 to 25 groups of 15 to 49, it gives the
incumbent in 18 of 24.
