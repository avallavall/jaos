# Contributing to JAOS

## Build and test

GCC 14 or later on Linux, or under WSL on Windows.

```
make              # build/release/libjaos.a
make test         # the unit suite, the CLI's test, and the exports, install,
                  # CMake, Windows, docs and version checks
make sanitize     # the unit suite under ASan and UBSan
make tsan         # the suites that start threads, under ThreadSanitizer
make python-test  # the Python binding, when python/ changed
```

A change that touches the solver itself (`src/simplex.c`, `src/lu.c`,
`src/presolve.c`, `src/aggregate.c`, `src/scale.c`, `src/mip.c`) also runs
the gates and reads their results against the committed baselines:

```
make netlib netlib-infeas J=12
make netlib-kennington J=2
make miplib J=2              # when src/mip.c changed
```

Kennington and MIPLIB run at `J=2`, each in its own job, because a MIPLIB
tree can grow past 8 GB at a higher `J`. Two more sets have committed
baselines: `make maros-meszaros` runs when `src/barrier.c` or `src/chol.c`
changed, and `make cblib` when `src/conic.c`, `src/conictree.c` or
`src/chol.c` changed. No instance may regress. A baseline is rewritten
only with its `*-baseline` target, and only after the diff has been read.
[`bench/README.md`](bench/README.md) says what each set judges.

The other targets a change may need:

| Command | What it does |
|---|---|
| `make cli` | builds the tool, `build/cli/jaos` |
| `make shared` | builds `libjaos.so`, which the bindings load |
| `make julia-test`, `dotnet-test`, `java-test`, `r-test` | the other bindings |
| `make compare-solvers`, then `make compare` | times JAOS against HiGHS, SoPlex and Clp ([`bench/compare/README.md`](bench/compare/README.md)) |
| `make compare-report` | writes the README's charts and tables from `bench/compare/results/`; `make docs-check` fails while they are out of date |

## Where things are

| Path | What it holds |
|---|---|
| `include/jaos.h` | the public header, the only one |
| `src/` | the library |
| `cli/` | the command-line tool, over the public header only |
| `python/`, `julia/`, `dotnet/`, `java/`, `R/` | the language bindings |
| `gams/` | the GAMS link |
| `tests/` | the unit suite; `tests/vendor/unity/` is the one vendored dependency |
| `bench/` | the reference sets, the gate runner, baselines and results |
| `bench/compare/` | the harness that times JAOS against other solvers |
| `bench/measurements/` | the raw readings behind every measured decision |
| `docs/` | the reference pages, listed in [`docs/README.md`](docs/README.md) |

## The checks outside `make test`

```
make coverage     # the share of each src/ file's lines the unit suite runs
make valgrind     # the unit suite under valgrind's memcheck
make fuzz         # one libFuzzer target per model reader, under clang-20
```

`make coverage` builds the library and the unit suite at `-O0` with
`--coverage` in `build/cov/`, runs the suite, and prints one line per
`src/` file (gcov-14; `GCOV=` names another). A file with a low figure is
where a new test reaches the most untested code. A reading is in
`bench/measurements/02-276/`.

`make valgrind` runs every unit-test program under valgrind with
`--leak-check=full`, and an invalid access, an uninitialised value or a
definite leak fails it. It takes about a minute and a half, so it is not
part of `make test`.

`make fuzz` builds `build/fuzz/fuzz_mps`, `fuzz_lp`, `fuzz_nl`,
`fuzz_osil`, `fuzz_qplib` and `fuzz_cbf` from `tests/fuzz_readers.c`, with
libFuzzer, ASan and UBSan (`FUZZ_CC=` names another clang). Each writes its
input to a file and calls one reader. Seed a corpus from `tests/data/` and
run one:

```
mkdir -p corpus/nl && cp tests/data/*.nl corpus/nl/
build/fuzz/fuzz_nl corpus/nl -max_total_time=600 -rss_limit_mb=2048
```

A finding is fixed with a test that reads the smallest file showing it.
A run of all six is in `bench/measurements/02-277/`.

## The rules a change must hold

- **Bit-identical results on every machine and every run.** No clock
  decides anything, no iteration order depends on an address, no floating
  point is reassociated, no randomness is unseeded. `-ffp-contract=off` is
  load-bearing.
- **No dependencies, and no code read from other solvers.** Papers and
  textbooks only. Unity in `tests/vendor/` is the one exception.
- **A new constant goes in `docs/tolerances.md`** with the measurement that
  set it.
- **Work units are the cost.** Seconds never go in `bench/results/` or a
  baseline; `docs/work-units.md` says what each kernel charges.
- **Code carries no comments.** What a change does and why goes in its
  commit message; a constant's reason goes in `docs/tolerances.md`. The
  exceptions are the SPDX line, a script's `#!` line, and documentation a
  tool reads: Python docstrings, .NET XML comments, Java's Javadoc and
  Julia docstrings.

## Where a feature has to reach

A feature is done when it reaches all of these, in one batch:

1. the C API in `include/jaos.h`, and a test in `tests/`;
2. the tool in `cli/jaos.c`, with a check in `tests/cli.sh`;
3. `python/jaos` at both layers (the ctypes calls and the modelling
   layer), with a test in `python/test_jaos.py`;
4. the documents it changes: `docs/api.md`, `docs/cli.md`,
   `docs/format-support.md` and the README.

## The record

- `SPECS.md` lists every feature JAOS must have, with its status. A row
  changes status when its feature lands.
- `TODO.md` is the current backlog. A row leaves it in the commit that
  lands it.
- `bench/refusals.txt` lists ideas that were built, measured and found
  worse, each with what would make it worth trying again. Read it before
  trying a performance idea.

There is no changelog. The git history is the log, so a commit message
says what changed, what was measured and what the numbers were.

## Reporting a problem

Open an issue on GitHub with the model file (or the smallest one that
shows the problem), the command, and what `jaos --version` and
`jaos --commit` print. The version names the last tagged release, and the
commit names the build (`jaos.version()` and `jaos.build_commit()` in
Python). A security problem goes through `SECURITY.md` instead.
