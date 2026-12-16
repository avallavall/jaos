# 02-520: the factorization and the jump reach only what they need

J36, after 02-519: seven of 02-516's 17 instances stay at the root at 300
s. Two kernels are the largest functions there, the LU factorization and
the feasibility jump. Both now touch less memory and give the same bits,
so the work, the trees and every answer stay the same and only the seconds
move.

## The factorization

`dump6.sh` keeps every 100th basis that six whole roots factorize
(`list6.txt`), and `fb.sh` times `jm_lu_factor` over them with 02-506's
`fbench.c`, which hashes L, U and the permutations. On those bases the old
elimination spent its time reaching memory. A pivot row's values were read
from its columns, one at a time, most of them in rows no pivot had changed.
On `k1mushroom` a column update walked 2042 entries on average to change 57.

- The matrix is kept in one block by columns and one by rows, the second
  with its values. A row no pivot has changed is read from its own copy,
  and its columns are not touched. A changed row keeps the old search.
- A column grows out of the block only when fill needs it.
- A column with one live entry is the pivot as soon as one pass finds it;
  before, four passes over it followed.
- Under a short pivot column, a long column carries a map from its rows to
  their places (`LU_MAP_MIN`, `LU_MAP_ROWS`). An update reaches the entries
  it changes, and the entries that leave stay in place, dead, until half of
  the column is. The order of the live entries does not change.
- U by rows stays where the elimination wrote it, and is not copied to one
  vector a row.

`six.txt`, ms a factorization, the best of three rounds; the hashes agree
on all 228 bases:

| instance | before | after | |
|---|---|---|---|
| `radiationm40-10-02` | 29.4 | 9.4 | 3.14x |
| `k1mushroom` | 373.9 | 124.8 | 3.00x |
| `uccase9` | 14.6 | 8.2 | 1.79x |
| `snp-02-004-104` | 8.9 | 3.5 | 2.51x |
| `triptim1` | 15.6 | 10.9 | 1.43x |
| `ex9` | 18.8 | 12.6 | 1.49x |

`mapsweep.sh` sweeps the two constants (`mapsweep.txt`). `LU_MAP_MIN` at 16
or 24 reads 0.85x on `snp-02-004-104`'s bases, every round, but inside the
solver it is within 3% of 64 there and on four more (`mapmin.sh`,
`mapmin.txt`), so it stays at 64.

Room for L and U reserved a pivot at a time, and not an entry at a time,
read between 0.98x and 1.14x on the same bases, and was left out.

Inside the solver, `cycles.sh` runs the root LP alone with both builds at
once (`cycles.txt`), Mcycles a factorization:

| instance | before | after | ratio |
|---|---|---|---|
| `chromaticindex1024-7` | 73.5 | 29.9 | 0.41 |
| `ns1116954` | 54.9 | 23.9 | 0.44 |
| `ex9` | 52.7 | 28.9 | 0.55 |
| `mzzv11` | 8.7 | 5.2 | 0.60 |
| `supportcase19` | 6.9 | 4.2 | 0.62 |
| `dano3_3` | 11.2 | 9.8 | 0.87 |
| `qap10` | 9.7 | 9.3 | 0.96 |

`chromaticindex1024-7` and `supportcase19` stop at the time limit, the
second build further on; the other five end with the same iterations.

## The jump

A column's jump walks the breakpoints of its piecewise linear cost in
order, from its lower bound, until the slope stops being negative. The old
code sorted them all, and the sort took 94 s of the 130 the jump spends in
`fj_for_point` on `ex9`. Most of them decide nothing by their order:

- At or past the upper bound, reaching any gives the upper bound.
- At or under the lower bound, only the sum of their slopes counts. The
  order moves that sum by rounding alone: with whole coefficients it is
  exact, and otherwise the sign is taken only outside
  `MIP_FJ_SUM_ERROR`'s bound. Inside it, the walk starts again with
  everything sorted.

Only those between the bounds are sorted. `walkcheck.sh` runs both walks at
every evaluation of a root and stops on a value that differs in a bit
(`walkcheck.txt`). `walkfuzz.c` compares them on 20 million random columns
with infinite bounds, ties, signed zeros and activities that overflow: none
differs.

`jumprun.sh` is 02-518's, the root ended after the jumps (`jumpfinal.txt`);
the violated rows left, the operations and the steps agree on every jump.

| instance | before, s | after, s | |
|---|---|---|---|
| `ex9` | 116.4 | 24.5 | 4.76x |
| `rd-rplusc-21` | 102.7 | 22.5 | 4.57x |
| `k1mushroom` | 11.8 | 3.1 | 3.84x |
| `splice1k1` | 19.1 | 5.0 | 3.80x |
| `triptim1` | 51.6 | 15.1 | 3.43x |
| `neos-2987310-joes` | 2.8 | 1.0 | 2.80x |
| `uccase9` | 53.6 | 19.9 | 2.70x |
| `atlanta-ip` | 6.9 | 2.9 | 2.41x |
| `bab6` | 80.3 | 42.2 | 1.90x |
| `neos-3988577-wolgan` | 22.4 | 13.6 | 1.65x |
| `mzzv11` | 2.2 | 1.4 | 1.57x |
| `physiciansched6-2` | 9.9 | 6.7 | 1.48x |
| `radiationm40-10-02` | 108.8 | 98.2 | 1.11x |
| `neos-4413714-turia` | 87.1 | 91.3 | 0.95x |
| `snp-02-004-104` | 30.1 | 32.2 | 0.93x |

`l152lav`, `misc07` and `bell5` take 0.02 s or less in both. The gain is
large where a walk meets many breakpoints: 54 on `ex9`, 87 on `uccase9` and
30 on `triptim1`, against 6 on `neos-4413714-turia` and 4 on
`radiationm40-10-02` (`walkcheck.txt`). With so few there is little to sort,
and the first pass over them costs about what it saves.

## The roots

`root8pair.sh`, HEAD against both changes, the root alone, one thread
(`pairroots.txt`). Status, work, objective and bound agree on the eight.

| instance | before, s | after, s | |
|---|---|---|---|
| `k1mushroom` | 314 | 171 | 1.83x |
| `ex9` | 303 | 182 | 1.66x |
| `snp-02-004-104` | 272 | 172 | 1.58x |
| `radiationm40-10-02` | 361 | 256 | 1.41x |
| `uccase9` | 319 | 239 | 1.34x |
| `triptim1` | 288 | 229 | 1.26x |
| `neos-3402294-bobin` | 369 | 324 | 1.14x |
| `neos-4413714-turia` | 310 | 312 | 0.99x |

## At 300 s

`pair.sh`, HEAD against both changes, three solves at once, on 02-516's 17
(`pair17-record.txt`) and 02-491's 20 (`pair20-record.txt`). The work is
what each leg does in the same 300 s.

| instance | nodes before | after | work |
|---|---|---|---|
| `k1mushroom` | 1 | 17 | 1.91x |
| `ex9` | 1 | 2 | 1.67x |
| `snp-02-004-104` | 1 | 9 | 1.62x |
| `triptim1` | 1 | 2 | 1.51x |
| `splice1k1` | 3 | 4 | 1.45x |
| `square41` | 2 | 2 | 1.39x |
| `neos-3988577-wolgan` | 1 | 2 | 1.38x |
| `radiationm40-10-02` | 1 | 2 | 1.36x |
| `chromaticindex512-7` | 3 | 3 | 1.36x |
| `uccase9` | 1 | 2 | 1.31x |
| `map16715-04` | 2 | 3 | 1.26x |
| `rd-rplusc-21` | 10 | 888 | 1.20x |
| `ns1116954` | 2 | 2 | 1.20x |
| `bab6` | 2 | 2 | 1.14x |
| `physiciansched6-2` | 4 | 5 | 1.14x |
| `neos-3402294-bobin` | 1 | 1 | 1.11x |
| `neos-4413714-turia` | 1 | 1 | 1.00x |

Six leave the root: `ex9`, `triptim1`, `uccase9`, `radiationm40-10-02`,
`k1mushroom` and, now well inside the limit, `snp-02-004-104`.
`neos-3988577-wolgan`, which 02-519 read at 2 nodes, ends its root again.
Two of the 17 stay, `neos-4413714-turia` and `neos-3402294-bobin`, whose
roots take 312 and 324 s. No incumbent moves. With the nodes it gains,
`k1mushroom` proves -4140 against -4143 and `snp-02-004-104` 565990979
against 564551387; every other bound is the same but for rounding on
`rd-rplusc-21`.

Of the 20, the 19 that HEAD solves are solved with the same nodes,
objective and work. `app1-1` takes 31.2 s against 57.8,
`neos-2987310-joes` 39.1 against 52.0 and `neos-3083819-nubu` 197.1 against
224.9. `swath1` ends out of memory in both legs, as 02-519 explains.

## Gates

`make test`, `make sanitize` and `make python-test` pass. `make netlib
netlib-infeas J=12`, `make netlib-kennington J=2` and `make miplib J=2`
read 0 regressed and 0 at other nodes. `make miplib2017` and `make primal
barrier pdlp concurrent warm J=12` write the same files in
`bench/results/`.
