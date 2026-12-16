# 02-530: more reductions in the MIP presolve, and again after a restart

J11's MIP presolve mirrored columns and merged two continuous columns an
equality makes equal. It now also drops rows, fixes columns and takes a column
out of any equality of two that allows it (`docs/methods.md`).

## MIPLIB 3

Against `bench/results/miplib.txt` before it, J=2: 0.930 of the work in total
and 0.874 in geometric mean over the 24.

| model | work | what goes |
|---|---|---|
| `egout` | 0.08x | 86 of 141 columns |
| `misc03` | 0.42x | 6 columns their cost and rows push to 0 |
| `air03` | 0.49x | 2297 of 10757 columns, dearer twins of another |
| `blend2` | 0.65x | 34 columns and 105 rows |
| `misc07`, `p0201`, `flugpl` | 0.70x to 0.83x | 6 columns each, 3 in `flugpl` |
| `dcmulti`, `gen`, `misc06`, `p0282` | 1.44x to 1.72x | another tree: 18 rows in `dcmulti`, 80 columns in `p0282` |

## MIPLIB 2017

At 1e10 work units, `compare17.py` on `m17-mp.txt`. The same 10 close. The
distance of the best point from the optimum:

| model | before | after |
|---|---|---|
| `timtab1` | 31.2% | 2.9% |
| `neos-3046615-murg` | 3.8% | 0, the optimum |
| `supportcase26` | 5.7% | 0.6% |
| `csched007` | 15.4% | 10.8% |
| `mad` | 8.9% | 6.2% |
| `mas74` | 0 | 3.0% |

`beasleyC3`'s bound goes from 1.72% to 1.19% of the optimum.
`neos-3381206-awhea` closes at its root with 2.9x the work, and `markshare2`
holds a worse point.

## After a restart

In network mode the root starts again once its reduced costs fix a fifth of
the integer columns. The reductions now run on the model with those bounds, and
the cuts of the first root are rewritten for the columns that stay. On
`p200x1188c` they leave 424 rows and 660 columns of 1388 and 2376, and the
tree closes in 10 nodes against 634, with 0.45x the work (`m17-mr.txt`).
Nothing else in the two sets restarts but `gen` and `exp-1-500-5-5`, both at
or under 1x.

Restarting everywhere (`m17-rs.txt`) reads 1.023 in total and 1.021 in
geometric mean on MIPLIB 3, `rgn` at 1.38x, and moves one model of the 2017
set. It stays on in network mode alone.

## What did not work first

The second root of `p200x1188c` took 12.3e9 work units at first. A cut had
coefficients of 5e16: each round multiplies earlier cuts by up to
`MIP_MIR_LAMBDA`, and the ratio within the cut stays under `MIP_CUT_DYNAMISM`.
A cut whose largest coefficient passes that constant is now scaled by a power
of 2 to a largest coefficient of 1. The relaxation it ruined showed the first
wrong answer of `02-531/`.

## Checks

`mipfuzz.py` writes random MIPs of up to 9 columns and compares status and
objective with the tree before: 5,700 models, no disagreement, and one that
the tree before never finished. `tests/test_mippresolve.c` compares 400 models
and 120 larger ones under `--restart` with the presolve off.
