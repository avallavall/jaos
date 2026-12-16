# 02-521: the last two roots, and the dual's loops over every row

J36, after 02-520: of 02-516's 17 instances, `neos-3402294-bobin` and
`neos-4413714-turia` stay at the root at 300 s. `profnow.sh` is 02-519's
profile on the code as it is now (`profa-INSTANCE.txt`). Every change here
keeps the results, the work and the trees: only the seconds move.

## The symmetry search

A refinement pass built and sorted the neighbour keys of every cell that
holds several vertices. After the first pass, a cell can split only if one
of its vertices has a neighbour in a cell that has just split. Of the
pieces of a split cell the largest needs no look: its neighbours count the
same total as before. A pass now keys only the cells next to the other
pieces, and a search that sets one vertex apart starts from that vertex's
neighbours. The work charged is what it was. A refinement can stop on a
partition that still splits, when its count of colours meets the last one;
the next one from there keys every cell.

`symrun.sh` runs the search alone, HEAD against the change (`symbig.txt`):
the generators, the orbits, the work and their hash agree on all 37.

| instance | before, s | after, s | |
|---|---|---|---|
| `ns1116954` | 3.82 | 0.28 | 13.7x |
| `rd-rplusc-21` | 4.38 | 0.34 | 13.0x |
| `neos-3402294-bobin` | 26.2 | 2.6 | 10.0x |
| `map16715-04` | 13.2 | 1.6 | 8.2x |
| `physiciansched6-2` | 3.53 | 0.77 | 4.6x |
| `k1mushroom` | 4.67 | 1.08 | 4.3x |
| `square41` | 5.01 | 3.22 | 1.6x |

Most of them find no generator, so that says little. `symcheck.sh` runs
both refinements at every call and compares the colours, the result and the
budget (`symcheck.txt`): none differs on 63 instances.

## The dual simplex

On `neos-3402294-bobin` an entering column reaches more than half of the
149533 rows, and every loop over the rows had a branch in it. On
`neos-4413714-turia` the pricing row is dense in 190000 columns.

- The solve with L walked every row to find the 574 it changes on average.
  When the column and the last such solve are both short of
  1/`FTRAN_HYPER_DEN` of the rows, it goes by a bitmap of the rows it
  reaches, in the same order, and the update takes the column by that
  pattern too.
- The primal violations, the dual Devex weights and the reduced costs are
  updated over the whole vector with no branch. Where the column is zero
  the same value is written back. The side a row breaks is read when the
  row is chosen, not stored.
- The long step's ratio test looked for the least ratio over all the
  candidates at each step. It keeps the least of each block of
  `BFRT_BLOCK`, and a step looks again at the two blocks it changes.
- Once a pricing row has more entries than its pattern may hold, the rest
  is added with no test for new ones.
- The candidates of a dense pricing row are picked in two passes with no
  branch.

## The jump

A column's value, bounds and kept jump share one cache line, and the loop
over a row's columns fetches them `MIP_FJ_AHEAD` columns ahead.

`jumprun.sh` ends the root after the jumps (`jumpfinal.txt`); the violated
rows left, the operations and the steps agree on every jump.

| instance | before, s | after, s | |
|---|---|---|---|
| `neos-4413714-turia` | 78.2 | 57.1 | 1.37x |
| `ex9` | 29.8 | 27.6 | 1.08x |
| `snp-02-004-104` | 31.2 | 32.0 | 0.98x |
| `k1mushroom` | 3.1 | 3.3 | 0.95x |

The gain is on `neos-4413714-turia`, whose 190402 columns do not fit in the
cache.

## The roots

`root8pair.sh`, HEAD against the working tree, the root alone, one thread
(`pairroots.txt`). Status, work, objective and bound agree.

| instance | before, s | after, s | |
|---|---|---|---|
| `neos-3402294-bobin` | 411 | 280 | 1.47x |
| `neos-4413714-turia` | 368 | 303 | 1.21x |

Other programs were running on the machine: the code before took 324 and
312 s in `02-520/`, so the seconds compare within this table only.

At 300 s on that machine (`leave300.sh`, `leave300.txt`)
`neos-3402294-bobin` leaves its root, 2 nodes, and `neos-4413714-turia`
does not. Read again, the machine still shared, `neos-4413714-turia`'s root
took 303 s against 344 with the two builds side by side, and at 300 s it
reaches 3 nodes. Its root ends so near the limit that the machine's load
decides it.

## Gates

`make test`, `make sanitize` and `make python-test` pass. `make netlib
netlib-infeas J=12`, `make netlib-kennington J=2` and `make miplib J=2`
read 0 regressed and 0 at other nodes. `make miplib2017` and `make primal
barrier pdlp concurrent warm J=12` write the same files in
`bench/results/`. The 37 instances of `02-520/` were not read again at 300 s:
no result, work or tree moves.
