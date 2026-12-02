# 02-516: a strong-branching probe also stops at 1000 iterations

J36. Of 02-514's 37 instances that end their root LP and stay at the root
at 300 s, the time runs out in the root's heuristics on 10 and in strong
branching on 7. This folder reads how long those 17 roots take, finds
strong branching the largest piece, and caps each probe in iterations.

## How long the 17 roots take

02-515's `long17.sh` runs 02-514's split build on the 17 with one node and
1200 s, three at a time under 2.7 GB each; `root17.py` writes
`root17-read.txt`, the root's seconds by piece. `k1mushroom`,
`neos-3402294-bobin` and `square41` gave no line under that memory cap.

| instance | root, s | strong branching, s | its work over the root LP's |
|---|---|---|---|
| snp-02-004-104 | 341 | 1 | 0.0 |
| map16715-04 | 406 | 333 | 14.9 |
| radiationm40-10-02 | 445 | 5 | 0.0 |
| splice1k1 | 448 | 260 | 16.4 |
| physiciansched6-2 | 502 | 291 | 24.0 |
| bab6 | 508 | 183 | 7.3 |
| uccase9 | 559 | 23 | 0.6 |
| ns1116954 | 593 | 255 | 24.0 |
| neos-4413714-turia | 628 | 24 | 6.1 |
| rd-rplusc-21 | 751 | 5 | 17.4 |
| ex9 | 879 | 413 | 24.1 |
| chromaticindex512-7 | 993 | 821 | 16.5 |
| neos-3988577-wolgan | over 1200 | 910 | 8.5 |
| triptim1 | over 1200 | 783 | 12.0 |

A node probes up to `MIP_STRONG_CANDIDATES` 8 columns in two directions,
each probe capped at `MIP_PROBE_CAP` 1.5 times the work of the node's own
relaxation. In the tree that relaxation is a warm solve from the parent's
basis. At the root it is the cold solve, so the 16 probes may take 24 times
the root LP, and on `ex9`, `ns1116954` and `physiciansched6-2` every one
of them reaches its cap. A capped probe teaches the Lagrangian bound of
its last basis.

## The change

Under `MIP_PROBE_CAP`, a probe also stops at the work of `MIP_PROBE_ITERS`
iterations, at the work per iteration of the node's own relaxation: the
node's work times `MIP_PROBE_ITERS` over its iterations. With
`--probe-cap 0` there is no cap of either kind.

`probeit.py` writes the cap into a copy with its value read from
`JAOS_PIT` (and `JAOS_PIT_ROOT` to keep it to the root).

| iterations | MIPLIB 3, 24 trees (`arms.sh`, `miplib3-arms.txt`) | MIPLIB 2017's 30 at 1e10 (`arms17.sh`, `miplib2017-arms.txt`) | `neos-3083819-nubu` (`nubu.sh`) |
|---|---|---|---|
| off | | 10 solved, 29 incumbents, gap sum 9.326 | 4.98e10 work units, 232 s |
| 1000 | none moves | 10, 29, 9.313 with the landed code; no solved tree moves | 4.98e10, the same tree |
| 500 | none moves | 10, 29, 9.337; one solved tree moves, 0.991x | 7.07e10, 301 s |
| 250 | 2 move, 0.985x geometric | 10, 29, 9.307; `binkar10_1` 0.698x, `p200x1188c` 1.060x | 7.61e10, 307 s |
| 100 | 6 move, 0.977x; `rgn` 1.120x | 10, 29, 9.259; `binkar10_1` 0.675x | 5.99e10, 248 s |

On `neos-3083819-nubu`, one of the 20 that 02-491 solves, the cap kept to
the root reads the same 7.07e10 as the cap at every node, so its tree
moves through the root's probes; at 500 it passes 300 s. 1000 leaves it
and every MIPLIB 3 tree as they are, and is the value taken. 250 and 100
read better on both sums, inside the spread of 02-474's null readings.

## At 300 s

`pair.sh` runs 02-501's `pair.sh`, HEAD against the change, three solves
at once.

With 500 (`pair17-500-record.txt`, `pair20-500-record.txt`): five of the
17 leave the root, the other 12 stay, and `neos-3083819-nubu` goes from
218 s to 279 s.

With 1000 (`pair5-record.txt`, `pair20-record.txt`):

| instance | nodes before | after | root alone, s (`root5.sh`) |
|---|---|---|---|
| map16715-04 | 1 | 3 | 85 |
| chromaticindex512-7 | 1 | 3 | 174 |
| physiciansched6-2 | 1 | 3 | 219 |
| square41 | 1 | 2 | 265 |
| splice1k1 | 1 | 2 | 288 |

Of 02-491's 20, the 19 that HEAD solves stay solved (`swath1` is open in
both legs, as since 02-508). 15 trees are the same; `supportcase6` reads
1.140x the work in 38.4 s against 39.4 s, `rmatr100-p10` 0.937x,
`neos-2987310-joes` 0.980x and `swath1` 0.998x.

`square41` and `splice1k1` end their root within 35 s of the limit, so
under a heavier load they may not. The 12 that stay are held by the
root's heuristics, the feasibility jump first (70 to 640 s of the roots
above).

## Gates

`make test`, `make sanitize` and `make python-test` pass. `make netlib
netlib-infeas J=12`, `make netlib-kennington J=2` and `make miplib J=2`
read 0 regressed and 0 at other nodes. `make miplib2017` reads 10 solved
and 29 incumbents as before, the ten solved trees the same, and the gap
sum 9.313 against 9.326.

Two checks of `python/test_jaos.py` failed on HEAD as well, their
expectations older than the C tests' since 02-508: the cuts of the stalled
root round (2, not 3) and ZI rounding's first incumbent on the knapsack
(node 4, -1544). They now read what `tests/test_mip.c` reads.
