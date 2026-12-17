# 02-541: the 240 of MIPLIB 2017 again, on 0.7.2

The full reading of `02-491/` was of 2026-11-18. This one is of 2026-12-17, with
the same `run.sh`: release 0.7.2 (`9cea19cd`), `--threads 1`, 300 s each, 13 GB,
nothing else on the machine. `full/record.txt` is the record, `bound.txt` the
bound each solve ended with, and `compare.txt` what `compare.py` prints against
November's record and Mittelmann's table.

| | 2026-11-18 | 2026-12-17 |
|---|---|---|
| solved | 20 | 32 |
| at the root after 300 s | 96 | 37 |
| no incumbent after 300 s | 97 | 73 |
| `numerical_error` | 6 | 0 |
| wrong answers | 1, `eil33-2` (fixed in `02-496/`) | 0 |
| shifted mean, 10 s | 251.0 s | 218.6 s |

None of the 20 was lost, and their shifted geometric time (1 s) is 0.52 of
November's. The twelve gained are `cbs-cta`, `cod105`, `decomp2`, `eil33-2`,
`markshare_4_0`, `neos-1171448`, `neos-3004026-krka`, `neos-860300`, `neos5`,
`neos8`, `ns1116954` and `qap10`. Eleven close in under 120 s and
`neos-1171448` in 284.

November ran five solves at once on the six cores and this one three, so a part
of the seconds is the machine's. Of the twelve, only `neos-1171448` is near
enough to the limit for that to decide it.

On Mittelmann's machine, at the factor 0.995 of `02-491/`, his table at 302 s
reads COPT 188, OptVerse 146, SCIP concurrent 97, HiGHS parallel 93, FiberSCIP
90, serial HiGHS 82 and SCIP 73.

## Where the distance is now

Serial HiGHS and SCIP close 94 between them. JAOS closes 29 of those and three
that neither does in that time, `gen-ip054`, `neos-3004026-krka` and
`supportcase6`. By how it ends on the other 65:

| JAOS ends with | models | closed by another inside 60 s |
|---|---|---|
| an incumbent more than 1% off | 28 | 14 |
| the optimum, and no proof of it | 15 | 12 |
| no incumbent, in the tree | 9 | 4 |
| an incumbent within 1% | 8 | 4 |
| nothing past the root | 5 | 2 |

In November the root was the first cause to look at. It now holds 5 of the 65.

On 17 of the 208 that do not finish the bound is the optimum already and the
point is missing (`bound.txt`): `academictimetablesmall`,
`cryptanalysiskb128n5obj16`, `ex10`, `ex9`, `fhnw-binpack4-48`,
`gfd-schedulen180f7d50m30k18`, `n2seq36q`, `neos-1122047`, `neos-1171737`,
`neos-3402294-bobin`, `neos-827175`, `neos-933966`, `neos-960392`,
`ns1952667`, `peg-solitaire-a3`, `supportcase18` and `triptim1`. Eight of them
are among the 65.

Ten of the 37 at the root have no bound: their root LP does not end. They were
18 in `02-514/`.

## What went back

- `ns1830653` is at the root again. In November it stopped there on
  `numerical_error`, after 89 s.
- Five had an incumbent in November and have none now: `mushroom-best`,
  `neos-4387871-tavua`, `neos-5195221-niemur`, `ns1208400` and
  `rococoB10-011000`.
- `swath1` takes 140 s against 61: 68,478 nodes against 6,079, on another path
  (`02-514/`).
- Of the 132 models with an incumbent in both readings it is better on 64 and
  worse on 19. Another 30 have their first one.

## Memory

Six passed the 4.3 GB of three jobs and ran again alone with 13: `glass4`,
`gmu-35-40`, `markshare2`, `neos-3402454-bohle`, `neos-848589` and `swath3`. All
six then reach the time limit. The largest peaks are the last's 8.2 GB and
`neos-848589`'s 6.6, against 3.9 and 1.7 in November, at 2.2 and 5.7 times the
nodes. An open node keeps its own copy of the basis, 4 bytes for each column and
row, and of every bound fixed above it.

## Under `--exact`

`02-539/` proved the 22 that closed then, `eil33-2` and `markshare_4_0` among
them. `exact.txt` is `tree.sh` of `02-525/` on the other ten, 300 s each, one
thread, three at a time, decimal data. Four prove, and `jaos check` and
`tools/proofcheck.py` hold their trees: `decomp2` in 3 s, `neos-3004026-krka` in
35, `neos-860300` in 93 and `cbs-cta` in 108.

The other six stop at the limit with the right point and no proof. Those seconds
include the floating-point tree, so `neos-1171448`, which needs 284 of them, has
none left. `neos8`, `ns1116954` and `qap10` have no exact bound yet, `cod105`
holds -18.29 against -12 and `neos5` 13.46 against 15.

So 26 of the 32 prove inside 300 s.
