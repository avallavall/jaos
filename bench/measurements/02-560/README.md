# 02-560: the quasi-definite factor and its solves go by blocks of columns

The conic interior point spent half of its time in the triangular solves and
most of the rest in the numeric factor, both one column at a time
(`02-549/`, `02-553/`). On the CBLIB models that JAOS and the others end, an
iteration cost 1.5 times Clarabel's and 1.8 times ECOS's.

## What changed

`jm_ldlt_symbolic` (`src/chol.c`) orders by minimum degree, as before, and
then groups columns whose entries below them are the same, or nearly. A group
stores its columns as one dense block of up to `LDLT_BLOCK`. The factor is
left-looking: a block gathers the updates of the earlier blocks that reach it,
four columns at a time, and then factors its own columns. The solves read a
block eight columns at a time over a gathered vector. The loops are
`jm_vec_four`, `jm_vec_sum` and `jm_vec_dots` of `src/vec.c`, in the plain and
the AVX2 form with the same bits (`02-559/`).

Three things decided whether it paid on models with small blocks:

- **The order of the blocks.** A postorder of the tree mixes columns of
  different lengths, and the end of each short loop is then mispredicted. The
  blocks keep the place the minimum degree gave them, which puts columns of
  equal length side by side.
- **Blocks of few entries** (`LDLT_SMALL`) are solved column by column.
- **Runs.** Consecutive columns with no block share one loop.

A factor under `LDLT_MIN` entries keeps the old row by row code, its bits and
its symbolic cost.

## Time

`seconds.txt`, `ct.sh`: seconds of a whole solve on one thread, the least of
five for the conic models and of three for the QPs, before (`ef2882ce`) and
now. Another program was using the machine during part of the reading, so the
ratios count and the seconds do not.

| conic model | now over before | | QP | now over before |
|---|---|---|---|---|
| `nql60` | 0.43 | | `cvxqp1_l` | 0.12 |
| `nql90` | 0.59 | | `cvxqp3_l` | 0.18 |
| `nb` | 0.64 | | `cvxqp2_l` | 0.20 |
| `nql30` | 0.67 | | `exdata` | 0.33 |
| `nb_L1` | 0.67 | | `q25fv47` | 0.47 |
| `qssp90` | 0.70 | | `qship12l` | 0.52 |
| `qssp30` | 0.83 | | `stcqp2` | 0.56 |
| `sched_100_50_orig` | 0.95 | | `cont-201` | 0.99 |
| `sched_50_50_orig` | 0.97 | | `cont-200` | 1.00 |
| `nb_L2` | 0.98 | | `boyd2` | 1.01 |
| `chainsing-10000-1` | 1.01 | | `stadat1` | 1.01 |
| `sched_200_100_orig` | 1.05 | | `ubh1` | 1.05 |
| `chainsing-1000-1` | 1.23 | | | |
| **geometric, 13** | **0.79** | | | |

`chainsing-1000-1` takes 17 iterations instead of 14. The QPs at 1.0 use the
normal equations, or a factor too sparse to have blocks.

## Work and answers

- `make cblib`: 0 regressed. Work 1.038x geometric and 1.052x in all, 699
  iterations against 690. The zeros the joined columns store are counted.
- `make maros-meszaros`: 0 regressed. 13 of 137 change their work, 1.001x
  geometric, with the same iterations on all.
- `make barrier`: identical.

The suboptimality bounds of CBLIB move both ways between 1e-13 and 1e-8 with
the last bits of the factor (`bounds.py`), with no trend.

## The constants

Read over the same 13 conic models with the blocks from 1,000 rows, against
before:

| zeros a block may store | small block | time | work, 29 models |
|---|---|---|---|
| none | 64 | 0.838x | 1.014x |
| 0.1 of its entries | 64 | 0.805x | 1.036x |
| **0.1** | **128** | **0.786x** | |
| 0.25 | 64 | 0.785x | 1.066x |

`LDLT_MIN` was 1,000 rows first. `qgfrdxpn` of Maros-Meszaros, 5,859 entries,
then ended in a numerical error: its push settles or not by the last bits of
the walk's end. Four unit tests that need a small model to stumble at one
place failed for the same reason below 1,000 rows. Models that small gain
nothing from blocks, so the limit is now 100,000 entries of L.

## What did not pay

Two other ways to spend less in the solves, which refine about 8.5 times for
each system (`bench/refusals.txt`):

| | iterations | work, geometric | regressed |
|---|---|---|---|
| now | 690 | 1 | 0 |
| a flexible GMRES of five directions (`gmres.py`) | 588 | 1.079x | 14 |
| refinement judged row by row (`rowwise.py`) | 699 | 1.354x | 3 |
