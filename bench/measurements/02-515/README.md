# 02-515: what the root's feasibility jump needs when it finds a point

02-514's split reads the jump and the exchanges as the piece the time runs
out in on six of the 37, with no point on any. This folder reads every jump
at the root of MIPLIB 3's 24 and MIPLIB 2017's 240, to see whether a lower
cap would free them without losing a point.

`fjlog.py` adds three summary lines to a copy of `2f3dca0f`'s `src/mip.c`,
`fjrun.sh` runs the root alone (`--node-limit 1`, one thread, 60 s on
MIPLIB 3 and 120 s on the 240, three at a time) and `fjread.py` writes
`read.txt`: per jump, its operations in units of the model's size
(nonzeros + columns + rows) and as a share of its limit, which is
`MIP_FJ_ROOT` of the work before it.

## Reading

264 instances, 167 with a jump, 257 jumps, 98 points. Four gave no status
line (`map10`, `neos-3402454-bohle`, `neos-5114902-kasavu`, `square47`).

- Of the jumps that fail, 10 stop on `MIP_FJ_WORK` sizes
  (`neos-3216931-puriri`, `peg-solitaire-a3`, `dano3_3`, `dano3_5`, both
  starts each, `tbfp-network` and `mzzv11`), those of the instances that
  reach the time limit stop on it, and the rest stop on the root's limit.
- The jumps that give a point spread from 5 sizes to 9990 (`h80x6320d`),
  with 14 past 1000 sizes, and from 0.000 to 0.996 of the limit
  (`neos-5188808-nattai` 0.996, `blend2` 0.922, `splice1k1` 0.906).
- Points come from the second start, at zero, on 14 instances.

So neither a lower `MIP_FJ_WORK` nor a lower `MIP_FJ_ROOT` keeps every
point: no cap was built. Still open: the jump's seconds per work unit run
1x to 5x the LP's (02-514), because the scan of a sampled row's entries
over seen and fixed columns and the sort are not charged.

## A stop on a stall

`stalllog.py` adds to the same copy, for each jump, the fewest violated
rows it reached, the operations at that minimum and the longest run with
no new minimum, and for eight values of K the operation at which a rule
"stop after K sizes with no new minimum" would have stopped it.
`stallrun.sh` runs it on the 167 instances that jump, the solve ended
after the jump, and `stallread.py` writes `stall.txt`.

| K sizes | points lost of 98 | the failed jumps' operations |
|---|---|---|
| 25 | 39 | 0.038x |
| 100 | 26 | 0.081x |
| 400 | 12 | 0.190x |
| 800 | 10 | 0.293x |
| 1600 | 4 | 0.460x |
| 3200 | 2 | 0.628x |

`h80x6320d` finds its point after 8,313 sizes with no new minimum and
`neos-4763324-toguru` after 3,578, so a K that keeps every point is past
8,313 and stops next to nothing: the jumps that fail and the jumps that
succeed stall alike. Both rules are refused (`feasibility-jump-lower-cap`,
`feasibility-jump-stall-stop`).
