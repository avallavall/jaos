# 02-568: node cuts on the lanes, and rounding that stays off them

`02-566/` left the node cuts and the ZI rounding in the ordered part of a
round, on a reading that gave the cuts 0% to 7% of the work. That reading did
not count the relaxation solved again after the cuts, which it filed with the
other relaxations. Both are built here, as stage 3 of `02-495/` describes.

## What each does

- **Node cuts.** The lane that solves a node's relaxation also looks for its
  Gomory and MIR cuts, adds them and solves again. The tree puts the cuts into
  its pool in the round's order before it takes the first node, so their order
  does not depend on which thread ended first. Whether MIR is still on is read when the
  round starts. Cuts over a timetable's cycles, and every cut under a node
  callback, stay in the ordered part.
- **ZI rounding.** The lane rounds its node's point, and the tree offers the
  candidates in order.

## Time

Rounds of 8 on eight threads, 1e9 work units, the ten models of `02-495/`, six
readings of each in six orders (`lanes.txt`), the least of each over the least
of `02-566/`:

| model | cuts | rounding | both |
|---|---|---|---|
| `binkar10_1` | 0.619 | 0.996 | 0.613 |
| `neos-2657525-crna` | 0.901 | 0.998 | 0.888 |
| `misc07` | 0.939 | 0.994 | 0.921 |
| `l152lav` | 0.940 | 1.011 | 0.927 |
| `blend2` | 0.955 | 0.901 | 0.951 |
| `stein45` | 0.962 | 0.999 | 0.966 |
| `tr12-30` | 0.964 | 1.000 | 0.974 |
| `gen-ip002` | 0.988 | 1.159 | 0.985 |
| `mad` | 0.989 | 1.002 | 0.979 |
| `bell5` | 0.994 | 0.986 | 0.910 |
| **geometric** | **0.917** | **1.003** | **0.904** |

**The cuts land. The rounding does not** (`tree-rounding-on-lanes` in
`bench/refusals.txt`). Alone it saves nothing. Beside the cuts it reads 0.985x,
and that is `bell5`, whose tree does 0.910x of the work: without it the other
nine read 0.993x. The rounding is too short to be worth moving.

`speedup.sh` of `02-495/` with the cuts, twice (`now-1.txt`, `now-2.txt`), the
time on one thread over the time on several:

| threads | `02-566/` | now | bar |
|---|---|---|---|
| 2 | 1.43x, 1.46x | 1.51x, 1.51x | |
| 4 | 1.84x, 1.87x | 2.01x, 2.00x | 1.5x |
| 8 | 1.93x, 1.97x | **2.13x, 2.12x** | 1.8x |

From 2.75x on `gen-ip002` to 1.66x on `mad` at eight threads. Against one node
at a time on one thread, 2.31x and 2.28x. Peak memory is 2.35 times that of one
node at a time, over the bar of 1.5x as before.

## Work

MIPLIB 3 at rounds of 8, one thread, 5e9 work units: 1.002x geometric with the
cuts, from 0.950x on `misc07` to 1.085x on `p0282`; 0.993x with the rounding;
1.003x with both. Rounds stay off by default, and one node at a time nothing
changes.

## Checks

MIPLIB 3 at rounds of 8 and of 3, each on 1, 2, 5 and 8 threads: 192 solves,
16,728 cuts found on the lanes, no digit differs and every optimum is the
reference's. `test_node_cuts_on_the_lanes_keep_the_tree` holds it in `make test`
and `make tsan`.
