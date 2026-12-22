# 02-551: two root reductions for MIPs, and two ideas that stay out

## Columns that follow a binary: `neos-787933` at the first node

`neos-787933` held 14 of 30 after 24 nodes, and SCIP closes it at its root. Its
rows tie many columns to one binary: at one side the binary holds them all at
one end, at the other it lets them all go to the other. A column that nothing
else holds back and whose cost pushes it that way always takes the end the
binary allows, so it is a multiple of the binary and leaves. The MIP presolve
now does so before its equalities.

`neos-787933` closes at node 1 in 0.2 s. MIPLIB 3 reads 0.992x geometric and
MIPLIB 2017 does not move. `tests/test_mippresolve.c` holds 1200 random site
models, with 5552 such columns, to the answers without presolve.

## MIR over every row and cut of the root: `binkar10_1`

02-474 found that complementation and divisor halving on the root's MIR take
`binkar10_1` to SCIP's 6710.3, and refused them for what they do to `gt2`,
`p0201` and `enigma`. They now run on a copy of the root's relaxation, over the
model's rows and the cuts in it, and stay only when they lift the bound by a
tenth of what the cuts before them had. Of MIPLIB 3 and the 30 of 2017 that
happens on `mod008` and `binkar10_1`.

`binkar10_1` closes in 4,054 nodes, 11.9 s against 49.6 s on its own, and at
1e10 work units, where it had stopped at 13,042 nodes.

A dropped trial must leave the tree as it was. Two leaks were found and closed:

- its work moved the tree's schedule (`neos5` stopped closing, `bell5` took
  2.3x), so it is counted apart from the tree's;
- it also ran inside the tree's own sub-MIPs, whose work the tree pays, and
  `neos-911970`'s bound fell from 54.17 to 53.59. It does not run there now.

Both reductions with 02-550: MIPLIB 3 0.998x geometric and 0.994x in total;
MIPLIB 2017 11 of 30 solved against 10, gap sum 8.7404 against 8.7414.

## Refused: `neos-1171448` inside 300 s

The default seed closes it at 325 s. With crossover every 10 nodes it takes
302 s, and with mutation by work too, 101 s and 143 s. Then two other seeds
(`seeds.patch`, `MS`) ran each form for 300 s:

| mutation's work interval | seed 0 | seed 1 | seed 2 |
|---|---|---|---|
| 1e5 | 101 s | -304 | -304 |
| 2e5 | 143 s | -307 | -304 |
| none | 302 s | -304 | -304 |

The optimum is -309. The closing is the seed's, so nothing landed. HiGHS holds
-281 after 100 s. An early reading that closed it in 1 s was of a relaxation: it
had dropped 2,457 rows of side 1200 that are not redundant. With the rows kept
and only their coefficients lowered, three seeds stop at -299.

## Refused: strong branching's cap at 1

| | MIPLIB 3 geometric | total | 2017 gap sum | solved |
|---|---|---|---|---|
| default, 1.5 | 1 | 1 | 8.7414 | 10 |
| cap 1 | 0.984x | 0.997x | 8.7317 | 9 |

`misc03`, the reason it was refused before, no longer moves, but `p0201` takes
1.40x and `neos5` stops 0.033 short of closing.

## The 41 solved models at 300 s, read again

`solved41.txt`, one thread. 40 of 41 still close, and with `neos-787933` the
count stays at 41. Thirty-eight take the same nodes as in 02-547 and
`binkar10_1` takes fewer. Two get worse:

| | before | now | from |
|---|---|---|---|
| `neos859080` | infeasible, 30,631 nodes, 8 s | time limit | the columns that follow a binary |
| `swath1` | 4,887 nodes, 24 s | 32,195 nodes, 78 s | the root's MIR |

`permute.py` writes a model with its rows and columns in another order. Over
five orders:

- `neos859080` does not close in 80 s in any of them, with the reduction or
  without it. Its closing was the file's order, and it is lost.
- `swath1` takes the same nodes on three, 2,775 against 6,488 on one, and does
  not close on the last, where the bound is higher with the MIR.
- `neos-787933` closes at node 1 in all five.

The 40 columns that leave `neos859080` are binaries, as the 61,944 of
`neos-787933` are, so no rule on their kind keeps one and spares the other.

The run was stopped once by the machine's memory and resumed with two jobs
instead of three, so its seconds are not all under the same load.
