# 02-559: the dense loops of the dual simplex four doubles at a time, and a BTRAN that skips its search

A callgrind profile put `admit_all`, `update_all_duals` and `price_all` at 59%
of `truss`'s instructions and 38% of `d2q06c`'s: loops over every column or
every row, one element at a time.

## What changed

- `src/vec.c` holds ten of those loops: the ratio test's candidates, window,
  widest pivot, ratios and least breakpoint, the update of the duals, the
  violations, the weights, their raise and the sum of squares. Each has a plain
  form and an AVX2 one, chosen when the program runs. Both do the same
  operations on each element, so the bits are the same.
- A BTRAN whose recent solves reached more than `BTRAN_FULL` of the basis goes
  through every slot in order, with no search for the ones it needs. It counts
  the same work.

`netlib`, `netlib-infeas`, `netlib-kennington`, `miplib`, `primal`, `barrier`,
`pdlp`, `concurrent` and `warm` give the same files, byte for byte.

## Seconds

`ab.sh 5 before after`, the least of five alternated runs of the shipped build,
on a machine another project's tests shared:

| model | after / before | model | after / before |
|---|---|---|---|
| `25fv47` | 0.693 | `pilot` | 0.745 |
| `80bau3b` | 0.795 | `pilot-ja` | 0.801 |
| `d2q06c` | 0.685 | `pilot-we` | 0.698 |
| `degen3` | 0.855 | `pilot87` | 0.918 |
| `dfl001` | 0.690 | `stocfor3` | 0.927 |
| `fit2p` | 0.919 | `truss` | 0.638 |
| `greenbea` | 0.715 | `maros-r7` | 0.874 |
| `greenbeb` | 0.736 | **geometric** | **0.774** |

The loops alone give 0.850x on the same fifteen. The threshold of the full
BTRAN, on six large models over the loops: 0.899x at 0.2, 0.902x at 0.35 and
0.892x at 0.5. Without AVX2, 11 models take 1.19 times as long.

## Against Clp and HiGHS

`make compare` (`P0-shared-machine.txt`) builds JAOS with `-march=native`, which
already used wide instructions in some of these loops, so the gain there is
0.90x. On the 15 models above the floor in the record of 02-555, JAOS goes from
1.19x to 1.06x Clp's time (`p0.py`), and the summary reads 1.04x over the 12
above it now. Without `stocfor3`, at 2.5x, the two are level. `pilot` 2.1x,
`pilot-we` and `pilot87` 1.7x and `degen3` 1.5x are the next.

HiGHS took 1.14x its earlier time in this reading, so the machine was not quiet
and its ratio is not used. `bench/compare/results/P0.txt` keeps the reading of
02-555.

## Windows

The mingw-w64 build leaves the plain loops. GCC there does not align the stack
to 32 bytes, which the assembler's `-muse-unaligned-vector-move` gets round.
With it every test passes and the answers are the same, and `loops.c` times the two
heaviest loops alone at 3x to 5x faster, as on Linux. Whole solves do not follow
(`win.sh`, 11 models, least of 5, AVX2 over plain): 1.01x geometric on Windows,
from 0.84x on `dfl001` to 1.25x on `pilot`, where Linux reads 0.84x. GCC 13 on
Linux gains as GCC 14 does, so it is not the compiler. Refused
(`vec-avx2-windows`).
