# 02-517: the feasibility jump sorts its breakpoints in half the time

J36. 02-514 reads the root's feasibility jump at 1x to 5x the LP's seconds
per work unit. This folder reads why, and makes the jump faster with the
same moves and the same work.

## What the jump does not charge

`billlog.py` counts, in a copy, the operations a jump charges and two it
does not: the entries it scans in the sampled rows, and the sort of each
column's breakpoints, at n times the halvings of n. `billrun.sh` runs it on
the 167 instances of 02-515 that jump, and `billread.py` writes `bill.txt`.

Over the 93 jumps that take a second or more, the scan is 0.02 of the
charged operations at the median and 0.11 at most. The sort is 1.42 at the
median and 6.78 at most (`app1-2`). Of the 60 that start from the LP's
point, 59 run slower than the root before them, 2.6x at the median
(148 million units a second against 459). With the scan and the sort
charged the median is 396.

So the sort is the gap. Charging it would end the jumps earlier, which
loses points (`feasibility-jump-lower-cap`), so the sort was made faster.

## The change

`fjbreak_sort` in `src/mip.c` takes the place of `qsort`: runs of
`MIP_FJ_SORT_RUN` 16 sorted by insertion, then merged bottom up into a
second buffer, the comparison inline. Breakpoints that compare equal are
equal in both fields, so the sorted order, the jump and its work are the
same.

`runsweep.sh` reads the run length on six instances (`runsweep.txt`, CPU
seconds of the jumps, the same operations in every arm):

| instance | 4 | 8 | 16 | 32 |
|---|---|---|---|---|
| neos-2987310-joes | 6.20 | 5.83 | 5.87 | 7.05 |
| mzzv11 | 8.94 | 8.04 | 8.01 | 7.96 |
| physiciansched6-2 | 38.81 | 35.16 | 33.05 | 33.48 |
| splice1k1 | 28.45 | 27.03 | 26.86 | 26.63 |
| atlanta-ip | 35.78 | 32.61 | 29.76 | 28.27 |
| k1mushroom | 16.30 | 15.83 | 15.21 | 15.06 |

## The jump alone

`sortrun.sh` runs HEAD and the change side by side (`sort-read.txt`).
Where the time limit does not stop the jump, every count agrees:

| instance | start | before, s | after, s | |
|---|---|---|---|---|
| k1mushroom | LP | 38.95 | 14.15 | 2.75x |
| splice1k1 | LP | 59.64 | 24.59 | 2.43x |
| neos-2987310-joes | LP | 13.55 | 5.69 | 2.38x |
| mzzv11 | LP | 15.77 | 6.79 | 2.32x |
| physiciansched6-2 | LP | 32.09 | 13.83 | 2.32x |
| physiciansched6-2 | zero | 35.30 | 15.39 | 2.29x |
| atlanta-ip | LP | 27.23 | 12.86 | 2.12x |
| atlanta-ip | zero | 27.93 | 14.83 | 1.88x |

The `DIFFER` lines are `bab6`, `ex9`, `rd-rplusc-21`,
`neos-4413714-turia` and `neos-4647030-tutaki`, whose jump before the
change ran into the 150 s limit. The line prints the operations of the leg
before only, so its ratio of seconds does not read the speed there.

## At 300 s

`pair.sh` runs 02-501's `pair.sh`, HEAD against the change, three solves
at once: 02-516's 17 that stayed at the root (`pair17-record.txt`) and
02-491's 20 that JAOS solved (`pair20-record.txt`).

| instance | nodes before | after | work in 300 s |
|---|---|---|---|
| bab6 | 1 | 2 | 1.96x |
| splice1k1 | 1 | 3 | 1.58x |
| ns1116954 | 1 | 2 | 1.48x |
| square41 | 1 | 2 | 1.19x |
| physiciansched6-2 | 2 | 3 | 1.16x |
| map16715-04 | 2 | 2 | 1.03x |
| chromaticindex512-7 | 2 | 2 | 1.00x |

`neos-4413714-turia` stays at the root and gets its first incumbent, 55.86.
The other nine stay as they were: `ex9` (1.54x the work), `triptim1`
(1.43x), `neos-3988577-wolgan` (1.42x), `uccase9` (1.36x), `rd-rplusc-21`
(1.26x), `radiationm40-10-02` (1.18x), `snp-02-004-104` (1.15x),
`k1mushroom` (1.11x) and `neos-3402294-bobin` (1.02x).

`square41` and `splice1k1` left the root in 02-516's reading and not in
this one's leg before: they end it near the limit, so the load decides.

Of the 20, the 19 that HEAD solves are solved with the same nodes, the
same objective and the same work. `swath1` is open in both legs.

## Gates

`make test`, `make sanitize` and `make python-test` pass. `make netlib
netlib-infeas J=12`, `make netlib-kennington J=2` and `make miplib J=2`
read 0 regressed and 0 at other nodes, and `make miplib2017` writes the
same `bench/results/miplib2017.txt`.
