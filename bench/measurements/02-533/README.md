# 02-533: the conic tree goes on as a linear tree over tangents

J13 asked for cuts and warm starts in the conic tree. An interior point warm
starts badly, and the cuts of `src/mip.c` read rows, not cones
(`conic-linear-cuts`). So the cones become rows: tangents, added where a point
leaves a cone, under the linear tree that has both (`docs/methods.md`).

## CBLIB's 80 mixed-integer instances

At 3e9 work units, `compare.py` on `cblib-before.txt` and `cblib-after.txt`:

| | before | after |
|---|---|---|
| closed | 21 | 33 |
| work where both close, geometric mean | 1 | 0.51 |
| a narrower gap than the other | 5 | 31 |

No objective differs. The `sssd` models move most: `sssd-weak-15-4` closes
where it stood at a gap of 36%, and the eight with 8 servers go from between 3%
and 87% to between 0.07% and 10%. Wider gaps: `classical_50_1` and `_2`,
`shortfall_50_1` and `_3`, and `uflquad-psc-20-100`.

## QPLIB's 14 mixed-integer QCQPs

At 1e10 (`qplib.txt`) none closes. `QPLIB_10004` gets its first incumbent and
`QPLIB_7579` a better one, -0.0984 against -0.0950, with the optimum at
-0.1026.

## What each part does

- Without splitting the wide cones, the portfolio models read worse than the
  conic tree: `robust_50_1` runs into the limit, and with it closes at a third of
  the work.
- From the root, with no conic nodes first (`cblib-linear-alone.txt`), 29
  close, and 13 models end with a wider gap, the `uflquad-psc` ones at up to
  99%. The conic tree closes two of those in 1 and 5 nodes.
- Without the trial budget a model of 600 columns in one ball and 6 integer
  ones took 2e10 work units and did not close; the conic tree takes 2.2e8 and
  the two together 4.7e8.

## Checks

`mixedfuzz.py` writes random models with cones, quadratic rows and integer
columns and compares with the tree before, with the linear tree from the first
node. Since its last change: 2,100 models, no objective differs, and the 12
where the status does are all ones the tree before could not settle.
`02-255/misocp.c` against brute force, 3,000 models: no failure.
`tests/test_conicouter.c` enumerates 60 models.
