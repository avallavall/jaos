# 02-566: the sub-MIPs run beside the rounds

`02-548/` read 1.46x at eight threads with `--tree-batch 8`, against a bar of
1.8x, because most of a round ran in order. `02-495/` proposed to move the
node cuts, their re-solve and the rounding to the lanes.

## What holds the rounds back

Seconds of each part of the tree at 1e9 work units, one thread and eight,
rounds of 8, before the change:

| model | relaxations 1 / 8 | cuts | heuristics 1 / 8 | of which sub-MIPs | probes 1 / 8 |
|---|---|---|---|---|---|
| `misc07` | 0.91 / 0.34 | 0.00 | 0.42 / 0.39 | 0.27 | 0.10 / 0.05 |
| `stein45` | 3.08 / 1.76 | 0.00 | 0.65 / 0.66 | 0.39 | 0.03 / 0.03 |
| `bell5` | 5.64 / 5.11 | 0.00 | 1.31 / 1.40 | 0.85 | 0.03 / 0.04 |
| `binkar10_1` | 2.10 / 1.35 | 0.12 | 0.60 / 0.60 | 0.26 | 0.18 / 0.08 |
| `tr12-30` | 1.20 / 0.56 | 0.23 | 0.77 / 0.76 | 0.12 | 0.29 / 0.10 |
| `mad` | 0.98 / 0.54 | 0.01 | 0.97 / 0.97 | 0.63 | 0.10 / 0.07 |
| `neos-2657525-crna` | 1.73 / 0.59 | 0.03 | 0.86 / 0.85 | 0.48 | 0.19 / 0.07 |
| `gen-ip002` | 2.47 / 1.21 | 0.00 | 0.68 / 0.67 | 0.53 | 0.02 / 0.02 |

The cuts and the rounding are next to nothing: node and root cuts take 0% to
7% of the work, and ZI rounding stops after 500 tries with no point. So they
stay where they were (`02-568/` builds both: the cuts did pay, because this
table files the solve after them under the relaxations). Two other things cost:

- The heuristics run in order, and most of their time in the tree is
  sub-MIPs: RINS, and behind it crossover, mutation and DINS.
- Rounds of cheap nodes last less than waking a thread. `bell5` has 11,821 of
  them, and its relaxations gained 1.1x from eight threads.

## What landed

- **A sub-MIP of a round's node runs beside the rounds that follow.** The
  thread pool now takes jobs as well as lanes (`src/sys.c`): a thread with no
  lane to take runs a waiting job. The tree reads the answer
  `MIP_AHEAD_ROUNDS` rounds later, two, ready or not. If no thread took it by
  then, the tree runs it itself, so one thread builds the same tree. A job
  still waiting when the tree ends is dropped and not billed.
- **The pool's threads look for work before they sleep** (`POOL_SPINS`).

Under the default, one node at a time, nothing changes: the tree is the same
and eight threads take the same time (1.000x on the ten models).

## Readings

`speedup.sh` of `02-495/`, on a Ryzen 5 9600X (6 cores, 12 threads), one solve
at a time, the load that of the solves themselves. Geometric mean over the ten
models of the time on one thread over the time on several, at rounds of 8:

| threads | before (`before.txt`) | now (`now-1.txt`, `now-2.txt`) | bar |
|---|---|---|---|
| 2 | 1.25x | 1.43x, 1.46x | |
| 4 | 1.43x | 1.84x, 1.87x | 1.5x |
| 8 | 1.46x | 1.93x, 1.97x | 1.8x |

- Status, objective, work, nodes, bound and incumbent agree at every count.
- By model at eight threads: 2.68x on `gen-ip002`, 2.44x and 2.50x on
  `misc07`, 2.33x and 2.37x on `neos-2657525-crna`, down to 1.52x and 1.47x on
  `binkar10_1`, whose root takes a third of its time on one thread.
- Against one node at a time on one thread, rounds of 8 on eight threads are
  2.07x and 2.11x as fast; before, 1.29x.
- Peak memory on eight threads is 2.4 times that of one node at a time, as
  before, over `02-495/`'s bar of 1.5x.
- A first reading of the version before was thrown away: `blend2` and
  `neos-2657525-crna` read 2.49x and 4.44x while the machine was still busy
  with the end of another job.

How late the tree reads the answer, MIPLIB 3 at rounds of 8, work against
running the sub-MIP in place:

| rounds | geometric | total |
|---|---|---|
| 1 | 1.000x | 0.991x |
| **2** | 0.877x | 0.579x |
| 3 | 0.866x | 0.575x |
| 4 | 0.867x | 0.580x |

All of the gain is `bell5`, which closes in 0.04x by the order of its tree.
The rest stay near 1. At four rounds half as many sub-MIPs run.

`POOL_SPINS`, the ten models on eight threads, best of three, against no
looking: 1.015x at 3000, 1.089x at 10000, **1.117x at 30000**, 1.105x at
100000.

## Checks

MIPLIB 3 at rounds of 8 and of 3, each on 1, 2, 5 and 8 threads: 192 solves
with 7,800 sub-MIPs beside their rounds, and no digit differs.
`tests/test_pool.c` tests the pool alone and
`test_sub_mips_beside_the_rounds_keep_the_tree` the tree. Both run clean under
`make tsan`.
