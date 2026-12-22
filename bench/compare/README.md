# The comparison harness

Times JAOS against HiGHS, SoPlex and Clp on the Netlib standard set,
against HiGHS and SCIP on MIPLIB 3 and the MIPLIB 2017 reading, against
HiGHS and Clp on the Maros-Meszaros QPs, and against Clarabel, ECOS and
SCIP on the continuous CBLIB instances. Nothing here is part of what JAOS
ships. Its record is `results/`, and it carries seconds, which
`bench/results/` never does.

The readings below are of 2026-12-22, commit fc22b7bb, on a Ryzen 5 9600X with
nothing else running (`bench/measurements/02-555/`). The QP one is of
2026-12-17, release 0.7.2 (`bench/measurements/02-540/`). `make compare-report`
writes their tables, and the charts of the README, from the records.

## Run it

```
make compare-solvers
make compare
```

`make compare-solvers` runs `fetch-solvers.sh`, whose `build_*` functions
fetch and build each competitor, pinned by checksum in the `*.manifest`
files. Run it once first: `make compare` builds HiGHS alone, so without it
SoPlex and Clp are not timed. JAOS runs with its defaults. The others run
with their own presolve on, the dual simplex forced, no crash basis and one
thread: `highs-P0.opt`, `soplex-P0.args` and `clp-P0.args` hold their
settings, and the record is `results/P0.txt`.

The MIP comparison runs one set at a time:

```
SCIP_PYTHON=/path/to/python bash bench/compare/run-mip.sh \
    -m bench/miplib2017.manifest -d bench/instances-miplib2017 -t 20
```

`SCIP_PYTHON` names a Python that has `pyscipopt`; without it SCIP is left
out. `-x EXT` reads `NAME.EXT` instead of `NAME.mps`. For anything but
`mps` or `mps.gz` HiGHS is left out, since it reads neither CBF nor the
other formats.

The QP comparison is `bash bench/compare/run-qp.sh`, which reads
`bench/maros-meszaros.manifest` by default and takes the same `-m`, `-d`
and `-t`. The conic comparison is `run-mip.sh -x cbf.gz` over
`bench/cblib.manifest`. `CONIC_PYTHON` names a Python that has Clarabel and
ECOS, at the versions `conic-requirements.txt` pins:

```
python3 -m venv build/compare/venv
build/compare/venv/bin/pip install --require-hashes -r bench/compare/conic-requirements.txt
CONIC_PYTHON=build/compare/venv/bin/python3 SCIP_PYTHON=/path/to/python \
    bash bench/compare/run-mip.sh -m bench/cblib.manifest -d bench/instances-cblib -x cbf.gz
```

## The LP reading

`results/P0.txt`, HiGHS 1.15.1, SoPlex 8.0.3 and Clp 1.17.11, geometric mean of
per-instance ratios over the instances above a 0.05 s floor:

<!-- lp -->
| | vs HiGHS | vs Clp | vs SoPlex |
|---|---|---|---|
| time per solve | 1.42x | 1.16x | 0.44x |
| iterations | 1.10x | 0.98x | 0.46x |
| time per iteration | 1.29x | 1.18x | 0.96x |
| JAOS faster on | 2 of 16 | 4 of 14 | 16 of 17 |
| worst instance | `stocfor3` 2.8x | `stocfor3` 2.3x | `truss` 1.8x |
<!-- /lp -->

`summarise.py` recomputes the same figures from the record. SoPlex's and
Clp's objectives on `pilot87` miss the reference, so that instance counts
against HiGHS only.

## The MIP reading

`run-mip.sh` solves each instance with JAOS, HiGHS 1.15.1 and SCIP 10.0
(through `pyscipopt` 6.2.1), 20 s each and one thread. All three stop at
the relative gap JAOS stops at, 1e-6 (`MIP_GAP`): `highs-mip.opt` and
`scip_solve.py` set it for the other two. An instance counts as solved
when the solver ends optimal, or at its gap limit, with the objective at
the reference within `1e-6 * max(|ref|, 1)`. `summarise_mip.py` prints the
solved counts, the shifted geometric mean of the seconds (a shift of 1 s,
an unsolved instance counted at the limit), and the ratio of the shifted
means.

`results/mip-miplib.txt` and `results/mip-miplib2017.txt`:

<!-- mip -->
| set | JAOS | HiGHS | SCIP | JAOS / HiGHS | JAOS / SCIP |
|---|---|---|---|---|---|
| MIPLIB 3, 24 instances | 24 solved, 0.36 s | 24 solved, 0.64 s | 24 solved, 0.61 s | 0.83x | 0.85x |
| MIPLIB 2017, 30 instances | 8 solved, 11.61 s | 8 solved, 13.65 s | 8 solved, 12.23 s | 0.86x | 0.95x |
<!-- /mip -->

On MIPLIB 2017 HiGHS and SCIP solve the same eight. JAOS solves six of them
and two that neither does, `gen-ip054` and `markshare_4_0`. It leaves
`beasleyC3` and `neos-911970` open.

The reading on all 240 instances of the MIPLIB 2017 benchmark set, 300 s
each on one thread, beside Mittelmann's table, is in
`bench/measurements/02-541/`, taken with the `run.sh` of
`bench/measurements/02-491/`. `results/mip-benchmark-240.txt` holds its counts.

## The QP and conic readings

`run-qp.sh` solves the 138 Maros-Meszaros QPs with JAOS (its barrier),
HiGHS 1.15.1 (its QP solver, `highs-qp.opt`: one thread, tolerances 1e-7)
and Clp 1.17.11 (`-barrier`), 20 s each. `summarise_mip.py` judges it and the
conic reading by the MIP one's rule.

`results/qp-maros-meszaros.txt`:

<!-- qp -->
| set | JAOS | HiGHS | Clp | JAOS / HiGHS | JAOS / Clp |
|---|---|---|---|---|---|
| Maros-Meszaros, 138 instances | 132 solved, 0.22 s | 96 solved, 2.06 s | 119 solved, 0.69 s | 0.40x | 0.73x |
<!-- /qp -->

JAOS refuses `values`, whose Q is not positive semi-definite. No solver made
for QPs has been read beside it.

The conic reading runs JAOS, Clarabel 0.11.1, ECOS 2.0.14 and SCIP over the 29
continuous CBLIB instances, each at its default tolerances. `conic_cbf.py` and
`scip_cbf.py` read the file for the others and hand SCIP each cone as a
quadratic constraint. `results/conic-cblib.txt`:

<!-- conic -->
| | JAOS | Clarabel | ECOS | SCIP |
|---|---|---|---|---|
| within 1e-6 of the optimum, of 29 | 27 | 16 | 17 | 2 |
| within 1e-4, answers called almost solved included | 27 | 28 | 20 | 4 |
| JAOS's time over the other's, where both reach 1e-6 | 1 | 1.75× over 14 | 1.83× over 16 |  |
<!-- /conic -->

Clarabel and ECOS take little over half the time where they reach 1e-6, and stop farther
from the optimum on the rest. Over the models both end, JAOS takes 1.25 times
Clarabel's iterations and 1.01 times ECOS's, and an iteration costs it 1.5 and
1.8 times as much. `nql180` and `qssp180` are the two JAOS does not end in 20
s. Six of the references carry values JAOS certified (`bench/cblib.manifest`),
and ECOS agrees with them to 2e-8. SCIP is a mixed-integer nonlinear solver,
for which a cone is one more nonlinear constraint.

## Rules

- A time without a verified answer is discarded. Every competitor's
  objective is checked within the gate's tolerance: against the Koch
  reference on LP, and against the reference in the manifest on MIP.
- On LP all four solvers run at a primal tolerance of 1e-7. The
  competitors' dual tolerance is 1e-7, and JAOS's is its default, 1e-9
  (`DUAL_TOL`). On MIP the three share the relative gap 1e-6 and one
  thread, which JAOS is told (`--threads 1`), since it takes every core by
  default.
- Every solver reads one clock. Under WSL the wall clock can step back, 1.9 s
  every 32 s on the development host, and HiGHS, SoPlex, Clp and SCIP time
  themselves by it, so a solve across a step reads short and at times
  negative. `one_clock.c`, preloaded into each of them, answers from the
  monotonic clock JAOS uses.
- Every result file names the machine in its header, and marks a run under WSL,
  which is a development number, and a tree with uncommitted changes.
- The harness repeats to about 1.4% on the development host (commit
  54737cc).
