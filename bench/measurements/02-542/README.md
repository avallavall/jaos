# 02-542: binaries that exclude each other, read inside one row; open nodes that share their parent

Both drayage models of MIPLIB 2017 stopped at 300 s far from the optimum in
`02-541/`. `drayage-100-23` had the incumbent 357147 and the bound 63430,
against the optimum 103334. `drayage-25-23` had 422888 and 61973, against
101283. HiGHS 1.15.1 closes them in 0.42 s and 1.08 s on one thread. The model
it writes after its presolve shows why: of 4,630 rows and 11,090 columns it
keeps 686 × 7,716 and 732 × 7,745, and JAOS kept about 3,200 rows.

## The two models

105 places: 40 depots and 65 jobs. A binary for each arc, an assignment row for
each place, and a time for each place with a window `[l, u]` set by two
singleton rows. The time rows are big-M rows:

    a·x_ii − 60000·x_ij − t_i + t_j ≥ a − 60000

`x_ij` and `x_ii` sit in one assignment row, so at most one of them is 1. Read
that way, `x_ij = 1` needs `t_j ≥ t_i + a ≥ l_i + a`, and an arc with
`l_i + a > u_j` cannot be used. Read one binary at a time, the row holds
`x_ii`'s `+a` next to `x_ij`'s `−60000` and shows nothing.

## What the presolve does now

A pack row is a row whose columns are all binary, with coefficients of one
sign, and whose two smallest coefficients add to more than its side: at most
one of its binaries is 1. Each pass lists the pack rows, up to
`MIP_PRESOLVE_PACKS` entries for each nonzero of the model (`docs/tolerances.md`).
A row then reads its binaries by groups. Each binary goes to the pack row it
shares with most of the row's others, and a group adds `max(0, max a)` to the
row's most and `min(0, min a)` to its least. That gives four things the old
reading did not: rows that are redundant, rows that cannot hold, binaries fixed
at 0 or 1, and a coefficient lowered next to a binary that excludes its own, on
a row with one side.

Once the passes end, a binary that forces a bound on a continuous column
(read the same way) is a literal. A literal that forces a lower bound and one
of another group that forces an upper bound below it cannot both be 1. The
presolve takes maximal sets of such literals, and adds each one as the row
`Σ x ≤ 1` when no pack row covers it already. It adds at most as many rows as
the model has live rows.

On the two drayage models:

| | `drayage-100-23` | `drayage-25-23` |
|---|---|---|
| before, 300 s | 357147 / 63430, 1,263 nodes | 422888 / 61973, 963 nodes |
| now | optimal in 0.4 s, 1 node | optimal in 0.4 s, 1 node |
| HiGHS 1.15.1 | 0.42 s | 1.08 s |
| columns fixed by the presolve | 1,116 → 3,374 | 1,066 → 3,345 |
| coefficients lowered | 2,987 | 3,041 |
| rows added | 112 | 116 |
| left | 798 × 7,716 | 848 × 7,745 |
| HiGHS leaves | 686 × 7,716 | 732 × 7,745 |

The root bound of `drayage-25-23` is 101282.647, the optimum.

Under `--exact` neither proves in 10 minutes. The floating-point tree finds
the optimum at node 1, but the exact tree works on the original rows, which
the MIP presolve did not read: on `drayage-100-23` its root bound is 11714
against 103334 after 1,032 cuts proved over the rationals.

## Which models change

`census.py` runs the 240 with the presolve's log line and stops each solve
after the presolve (`census.txt`). 51 change: 17 fix other columns, 26 drop
other rows, 23 lower 92,960 coefficients in all and 12 add 3,889 rows. The
largest are `dws008-01` (1,540 rows added), `neos-1456979` (960) and
`neos-3555904-turama` (82,376 coefficients lowered).

## Checks

- `packfuzz.py` writes random routes with time windows, machines with big-M
  orders, knapsacks over choice groups, and continuous columns with several
  bounds forced by the same binaries. Each is solved with and without the MIP
  presolve, the two must agree, and `jaos check` judges the point. 3 × 400 and
  3 × 500 seeds: none differs.
- It catches five broken versions: a literal entered twice in one added row
  (a binary that forces two bounds on one column made `2x ≤ 1` and fixed it at
  0), a group's least or most read wrong, the second largest forgotten, and a
  coefficient lowered too far. The first was a real bug, found this way.
- `tests/test_mippresolve.c` has five new tests. They catch a literal entered
  twice, a coefficient lowered too far, a row that never fixes, and an
  infeasible relaxation that loses its ray. When the presolve changes rows, the
  Farkas ray of the presolved model does not certify the original one, and the
  root certificate is taken again on the original.

## The reading

The 51 models of the census and three whose memory `02-541/` noted
(`markshare2`, `neos-848589`, `swath3`; `touched.txt`) ran again with
02-491's `run.sh`, 300 s each, one thread, three at a time, 13 GB
(`run/record.txt`). That run had the presolve and the shared blocks of the
first form, before the change of the next section, whose trees are the same.
Against `02-541/full/record.txt`:

| | models |
|---|---|
| solved, and not before | 2: `drayage-100-23`, `drayage-25-23` |
| solved before, not now | 1: `neos-1171448` |
| failed | 1: `traininstance6`, out of memory (next section) |
| a first incumbent | 1: `piperout-27` |
| a better incumbent | 11: `timtab1` 2.2% off to 0.0003%, `cost266-UUE` and `neos-3555904-turama` to the optimum, `piperout-08` 130% to 52%, `s250r10` 0.78% to 0.2% |
| a worse incumbent | 8: `dws008-01` 17% to 41%, `gmu-35-50` 0.29% to 1.7%, `netdiversion` 1327 to 201992 against 242 |
| a first bound | 1: `neos-5104907-jarama`, whose root LP now ends |
| a better bound | 14: `glass4` 33% off to 25%, `piperout-08` 9.6% to 6.9% |
| a worse bound | 13: `rail01` 25% to 30%, `neos-5114902-kasavu` 17% to 21%, `ns1830653` 44% to 50% |

Most of the 54 stop at 300 s on another path, and a path at the limit moves
both ways. `netdiversion` fixes 3 more columns and ends with the same bound;
its LP takes 108,259 iterations in 2 nodes against 86,351 in 7, and the second
incumbent never comes.

`neos-1171448` closed in 284 s in `02-541/`. Alone, it closes in 239 s on
0.7.2 and in 306 s now: 189 rows the packs show redundant go, the relaxation
of the first 50 nodes takes 9,834 iterations against 5,944, and the optimum
comes from the pool's crossover at node 301 instead of 201. The bound is the
optimum on both from the start. A row dropped this way is redundant for the
relaxation too, since a linear function over one pack's simplex is largest at a
vertex, so the drop is valid and the cost is the simplex's path.

On the 240 this reads 33 solved against 32: the other 186 have the same
presolve and, in work units, the same trees. `record240.txt` is 02-541's
record with the lines of `run/` and `mem/` in their place, and `compare.txt`
is 02-541's `compare.py` on it: HiGHS or SCIP close 64 that JAOS leaves open,
against 65.

## Open nodes

An open node of 0.7.2 kept its own basis, 4 bytes for each column and row,
and its own copy of every bound fixed above it. `swath3` peaked at 8.2 GB in
`02-541/` and `neos-848589` at 6.6.

The first form shared one block between two siblings: the parent's whole
list of bounds (a column and a kind byte, and the two values of a bound that
is not 0 or 1), its cuts, and the basis at 2 bits a status. Each child kept
only its own fix, and a node was written out in full when taken. That failed
on `traininstance6`. Its one lowered coefficient sends the tree on another
path, with 4.45 million bounds tightened by 90 s against 2.53, and a waiting
node's list held about 4,000 entries: 2.7 GB at 25,000 open nodes, against
0.43 GB for the same code with the old presolve. At 300 s it ran out of the
13 GB.

Now a block holds only the bounds the parent added to its own parent's list,
and a pointer to the parent's block for the rest. Taking a node walks the
blocks to the root. The two places that change a bound already in the list,
reduced-cost fixing and the move of the branching bound behind the
propagated ones, shorten the part the node shares with its block. The basis
and the cuts go once both siblings are taken. A block is one allocation, and
so is a waiting node.

The trees are the same, bit for bit, at 8e9 work units on `traininstance6`,
`swath3`, `gmu-35-40`, `neos-848589`, `glass4`, `markshare2`, `dws008-01` and
`timtab1`. The peak there, against the first form:

| | first form | now |
|---|---|---|
| `traininstance6` | 398 MB | 92 MB |
| `glass4` | 109 MB | 69 MB |
| `swath3` | 62 MB | 50 MB |
| `markshare2` | 277 MB | 246 MB |

The models whose memory `02-541/` noted, and `traininstance6`, ran again at
300 s on the final code (`memory.txt`, `mem/record.txt`):

| | 0.7.2 | first form | now |
|---|---|---|---|
| `swath3` | 8,370 MB | 1,724 MB | 406 MB |
| `neos-848589` | 6,764 MB | 1,705 MB | 1,700 MB |
| `glass4` | 5,687 MB | 675 MB | 436 MB |
| `markshare2` | 5,475 MB | 2,836 MB | 2,139 MB |
| `gmu-35-40` | 5,143 MB | 787 MB | 482 MB |
| `traininstance6` | 3,612 MB | out of memory | 237 MB |
| `neos-3402454-bohle` | 5,093 MB | | 5,093 MB |

`neos-3402454-bohle` never leaves the root, and its peak is the root's.
`neos-848589` holds 550,000 columns and 1,800 nodes; its peak is the model
and the relaxation.

## Gates

On a copy of the final tree: `make docs-check test sanitize` pass. `make
miplib J=2` keeps MIPLIB 3's 24 trees, node for node, at 1.0009 times the
work: the presolve reads the packs on each. `make netlib netlib-infeas J=12`
and `make netlib-kennington J=2` write the same records. `make miplib2017
J=3` (`bench/results/miplib2017.txt`) keeps its 10 solved; `timtab1` ends at
764774 against 787106, with the optimum 764772, and `glass4` at 1.590e9
against 1.625e9. `ic97_potential` ends with the bound 3869 against 3870 and
still no incumbent. The others end where they did, or one or two nodes off at
the work limit.
