# 02-565: cuts over the cycles of a periodic timetable

A timetable that repeats every hour has rows like
`4 <= x[b] - x[a] + 60 p <= 13`, with `p` an integer. Relaxed, `p` takes a
fraction and every wait sits at its minimum, so the root says little:
`timtab1` stood at 447,894 against its optimum 764,772 and `ic97_potential`
at 3868.5 against 3942. Row by row nothing can be cut. Around a cycle the
`x` cancel and the waits must add up to a multiple of 60, and that can.

The first try summed those rows around cycles and gave the sum to the
single-row MIR (`02-363/`). It was refused, since most cycles sum to nothing
near a rounding gap. This one builds the sum by looking for the gap.

## What landed

`src/percut.c`, called at the root and at nodes to depth 15. How it works is
in `docs/methods.md`, "Cuts over the cycles of a periodic timetable". Two
things made the difference against the first try:

- A tension may be a bounded column or the activity of a row, and each is
  measured from whichever of its bounds violates more.
- A cut starts from one cycle and adds up to eight more, each time the one
  that leaves the point most violated.

Of the 294 models of MIPLIB 3, the thirty of MIPLIB 2017 and its benchmark's
240, six have the shape: `timtab1`, `ic97_potential`, `icir97_tension`,
`neos-2978193-inde`, `rgn` and `exp-1-500-5-5`. The last runs in network mode,
where these cuts are off.

## Readings

One thread. Bounds after the root's cuts:

| model | before | now | optimum | others |
|---|---|---|---|---|
| `timtab1` | 447,894 | 564,454 | 764,772 | HiGHS 569,441 |
| `ic97_potential` | 3868.49 | 3929.55 | 3942 | SCIP 3896 |
| `icir97_tension` | 6336.4 | 6352.7 | 6375 | |
| `rgn` | 71 nodes, 5.70e6 | 1 node, 1.35e6 | 82.2 | |

At 5e9 work units:

| model | bound before | bound now | nodes before | nodes now |
|---|---|---|---|---|
| `timtab1` | 526,085 | 659,093 | 78,475 | 49,373 |
| `ic97_potential` | 3869 | 3930 | 21,140 | 11,562 |
| `icir97_tension` | 6339.4 | 6357.2 | 16,917 | 687 |
| `neos-2978193-inde` | -2.418518 | -2.418518 | 1,207 | 578 |

`neos-2978193-inde` gains nothing at the root, so its nodes do without them;
the root's rounds still cost it half its nodes at that limit.

How deep the nodes look, on `timtab1` at 5e9:

| depth | bound | nodes |
|---|---|---|
| root only | 620,384 | 97,104 |
| 7 | 649,213 | 86,285 |
| 10 | 649,292 | 88,077 |
| **15** | **659,093** | 49,373 |
| 20 | 662,501 | 23,063 |

At 2e9 with cuts at every node the bound was 640,494 in 2,938 nodes, and
608,991 in 33,035 with cuts at the root only.

To repeat a reading:
`jaos solve timtab1.mps --threads 1 --work-limit 5000000000 --log summary`,
with `--period-rounds 0` for the tree without them and `--cut-depth` for the
depth.

## Sets

MIPLIB 3: only `rgn` moves, 0.24x its work. MIPLIB 2017's thirty at 1e10
solve the same 12, and the gap sum of `02-328/m17sum.py` goes from 8.696 to
8.560. Three models move: `timtab1`'s bound from 537,037 to 667,430,
`ic97_potential`'s from 3869 to 3930, and `exp-1-500-5-5` closes in 0.98x the
work. `timtab1`'s incumbent goes from 764,772, its optimum, to 802,673. The
search for the shape bills nothing unless it finds it, so every other tree is
the one it was.

## What it does not do

It gives bounds and no points. `ic97_potential` and `icir97_tension` still
end with none. `timtab1`'s incumbent moves with the order of the tree: the
optimum by luck before, between 780,000 and 1.1 million in the sweep above.

## Checks

`tests/test_percut.c` lists every timetable of small random models and checks
each cut against all of them, in both forms of the model, and solves with and
without them. `fuzz.py` does the same comparison on larger ones:
1,500 random timetables, 1,316 feasible, no difference, and 194,843 nodes
without the cuts against 20,723 with them (`fuzz.py JAOS DIR 1500`).

## Papers

- M. A. Odijk, "A constraint generation algorithm for the construction of
  periodic railway timetables", Transportation Research B 30 (1996).
- K. Nachtigall, "Periodic Network Optimization and Fixed Interval
  Timetables", habilitation, Hildesheim (1998).
- C. Liebchen and L. Peeters, "Integral cycle bases for cyclic timetabling",
  Discrete Optimization 6 (2009).
