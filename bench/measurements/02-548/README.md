# 02-548: the tree's speedup on threads, on a quiet machine

Item 8 of `02-495/` asked for its `speedup.sh` again with the load under 1.
Taken twice on 2026-12-21 on 295bc06d, one solve at a time, the load at 0.0
before the first and 0.3 before the second, on a Ryzen 5 9600X (6 cores, 12
threads): `speedup-1.txt` and `speedup-2.txt`. No code changed.

| threads, against one at `--tree-batch 8` | first | second | bar | under load (`02-495/`) |
|---|---|---|---|---|
| 2 | 1.27x | 1.28x | | |
| 4 | 1.45x | 1.47x | 1.5x | 1.47x |
| 8 | 1.46x | 1.48x | 1.8x | 1.52x |

Every status, objective, work, nodes, bound and incumbent agrees at every
count, in both readings. The load was not what held the figure: the bars are
not met.

- By instance at 8 threads: 1.80x on `misc07`, 1.66x to 1.77x on `gen-ip002`,
  1.64x to 1.79x on `neos-2657525-crna`, and 1.14x on `bell5`, 1.22x to 1.27x
  on `mad`, 1.25x to 1.39x on `binkar10_1`.
- 1.46x at 8 lanes is what `02-495/` section 4's bound, `1 / (s + (1 - s)/8)`,
  gives with 64% of a round outside the lanes. Four threads already reach it.
- Peak memory at batch 8 reads 1.56x batch 1 on one thread and 2.30x on eight,
  against a bar of 1.5x; `bell5` is 4.8x, because its tree at batch 8 runs to
  1e9 work units where one node at a time closes it in 1.8e8.
- Against one node at a time on one thread, batch 8 on 8 threads is 1.14x
  faster in wall time.

So rounds stay off by default. By `02-495/`'s plan its stage 3, more of the
node on the lane, comes before stage 2.
