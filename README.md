# JAOS — Just Another Optimization Solver

A solver for linear, mixed-integer, convex quadratic and conic programs,
written from scratch in C23. It links only libc and libm, builds to one
library with GCC on Linux, and is licensed under Apache 2.0.

The last tagged release is 0.7.2.

## What it solves

| Problem class | Status | Notes |
|---|---|---|
| Linear programs (LP) | ✅ done | all 139 Netlib reference instances answered correctly |
| Mixed-integer linear (MILP) | ✅ done | integer, binary and semi-continuous columns, SOS1/SOS2, indicator rows |
| Convex quadratic objective (QP) | ◐ partial | solves; the largest QPLIB instances do not finish |
| Second-order cones, convex quadratic rows (SOCP, QCQP) | ◐ partial | solves, and encloses the optimum between exact bounds; a few large instances do not finish |
| Integer columns with a quadratic objective, cones or quadratic rows | ◐ partial | solves small ones; most QPLIB instances do not finish |
| Non-convex quadratics | ❌ refused | the model is refused with a message |
| General nonlinear (NLP, MINLP) | ❌ out of scope | |
| Constraint programming, black-box optimisation | ❌ out of scope | |
| GPU | ❌ out of scope | |

[`SPECS.md`](SPECS.md) has one row per feature with its status, 100 rows:
80 done, 17 partial, 3 out of scope.

## Two guarantees

| Guarantee | What it means |
|---|---|
| **Deterministic** | The answer is bit-identical on every machine, every run and every thread count. No clock decides anything. |
| **Checked** | An answer counts only when an independent checker, which shares no algorithm with the solver, accepts it against the model as loaded. |

## You do not tune it

Run it with no options. JAOS reads the model and picks the method:

| The model has | JAOS runs |
|---|---|
| linear rows and continuous columns | presolve, then the dual simplex |
| integer columns | branch and bound over the dual simplex, with cuts and heuristics |
| a quadratic objective | the barrier |
| cones or quadratic rows | the conic interior point |
| integer columns and a quadratic objective | branch and bound over the barrier |
| integer columns and cones or quadratic rows | the conic branch and bound |

Every default was set by measurement on the reference sets, and a switch
that measured worse stays off ([`bench/refusals.txt`](bench/refusals.txt)).
JAOS uses every core by default and gives the same answer at any thread
count. The 70 options exist for experiments and special cases. As in any
solver, one particular model can still run faster under a switch that is
off by default.

The one thing to set is a limit, if you want one: `--time-limit`, or
`--work-limit`, which is deterministic. There is none by default.

## Features

| Area | What it has | What it lacks |
|---|---|---|
| **LP methods** | dual simplex (default), primal simplex, barrier with crossover, PDLP, a deterministic concurrent race | a parallel simplex |
| **Presolve** | empty and singleton rows and columns, fixed columns, forcing and redundant rows, implied free columns, duplicate and dominated columns, dual fixing, implied bounds, an aggregator; full postsolve with duals and basis | duplicate rows |
| **MIP search** | branch and bound, reliability branching, symmetry detection, conflict analysis, reduced-cost fixing, primal heuristics (rounding, dives, feasibility pump, feasibility jump, RINS, RENS and more) | restarts and probing are off by default |
| **MIP cuts** | Gomory, knapsack cover, MIR, flow cover, clique, hull | zero-half and lifted covers are off by default |
| **MIP control** | MIP start, cutoff, solution pool, node limit, callbacks for incumbents, lazy constraints, user cuts and branching | |
| **After the answer** | ranging, Farkas certificates and rays, IIS, feasibility relaxation, exact rational proof of an LP basis, exact solve of LPs, MIPs and convex QPs (`--exact`), exact bounds on conic optima | |
| **Checking others** | checks a point or proves a basis another solver produced; reads Gurobi, CPLEX, SCIP, HiGHS and MIPLIB solution files | |
| **Editing** | change, add and delete rows, columns, bounds, costs and coefficients; warm start; resume a stopped solve | |
| **Parallelism** | concurrent LP, the barrier's factor, strong-branching probes and rounds of tree nodes, all deterministic | a parallel simplex |
| **Files** | reads and writes MPS, LP, `.nl`, QPLIB, OSiL, CBF, gzip, MPS basis files, and its own solution, point, duals and proof files | |
| **Control** | time and work limits, tolerances, log levels, a progress callback that can stop the solve, options by name or from a file | |

## How good it is

| Set | JAOS | Others |
|---|---|---|
| Netlib LP, 139 instances | all correct; a solve takes 1.81x the time of HiGHS, 1.62x of Clp and 0.60x of SoPlex | |
| MIPLIB 3, 24 small MIPs, 20 s | 24 solved | HiGHS 24, SCIP 24, at about the same speed |
| MIPLIB 2017 benchmark, 240 MIPs, 300 s, one thread | 20 solved | HiGHS 82, SCIP 73, from Mittelmann's table |
| Maros-Meszaros, 138 QPs, 20 s | 133 solved | HiGHS 96, Clp 119 |
| CBLIB, 29 conic programs, 20 s | 27 solved | none run here is a conic solver |

In short: reliable on LPs and somewhat slower than HiGHS; level with HiGHS
and SCIP on small MIPs and well behind them on large ones; strong on convex
QPs. [`bench/compare/README.md`](bench/compare/README.md) has the readings
and how to repeat them, and `bench/measurements/02-491/` has the
240-instance one. [`docs/feature-matrix.md`](docs/feature-matrix.md)
compares features with HiGHS, SoPlex, Clp, SCIP, Gurobi and Hexaly.

## Use it from

| From | How | Modelling layer |
|---|---|---|
| Command line | `jaos solve model.mps` | |
| C | `include/jaos.h`, the one public header, 218 functions | |
| Python | `python/jaos`, standard library only; `pip install .` from a clone | `Problem` |
| Julia | `julia/JAOS`, a MathOptInterface optimizer | JuMP |
| .NET 8 | `dotnet/Jaos` | `Problem` |
| Java 22+ | `java/src/org/jaos` | `Problem` |
| R | `R/jaos` | `jaos_solve_lp` |
| AMPL, Pyomo | `jaos STUB -AMPL`, AMPL's solver protocol | theirs |
| GAMS | `make gams`, a solver link (`docs/gams.md`) | theirs |

## Quick start

Command line:

```
make cli
build/cli/jaos solve model.mps
```

```
status optimal
objective 29
iterations 3
work_units 412
time 0.000087
```

The exit code is the verdict. The other commands are `convert`, `check`,
`stats`, `options`, `diff`, `show`, `iis`, `relax`, `verify` and `ranging`
([`docs/cli.md`](docs/cli.md)).

Python. JAOS is not on PyPI: `pip install .` in a clone builds the library
and installs the package ([`docs/build.md`](docs/build.md) describes the
wheels).

```python
import jaos

p = jaos.Problem()
x = p.add_var(ub=4)
y = p.add_var(integer=True)
p.add(x + y <= 4)
p.maximize(x + 2*y)
p.solve()
print(p.objective_value, x.value, y.value)
```

C:

```c
#include <stdio.h>
#include "jaos.h"

int main(void)
{
    jaos_model *m;
    double obj;
    if (jaos_model_new(&m) != JAOS_OK)
        return 1;
    if (jaos_read_mps(m, "model.mps") == JAOS_OK && jaos_solve(m) == JAOS_OK &&
        jaos_status_of(m) == JAOS_SOLVE_OPTIMAL &&
        jaos_objective(m, &obj) == JAOS_OK)
        printf("objective %.17g\n", obj);
    else
        fprintf(stderr, "%s\n", jaos_model_error(m));
    jaos_model_free(m);
    return 0;
}
```

Julia, through JuMP:

```julia
using JuMP, JAOS
model = Model(JAOS.Optimizer)
@variable(model, x <= 4)
@variable(model, y, Int)
@constraint(model, x + y <= 4)
@objective(model, Max, x + 2y)
optimize!(model)
```

## Build and test

GCC 14 or later on Linux. Windows and macOS builds run in CI
([`docs/build.md`](docs/build.md)).

| Command | What it does |
|---|---|
| `make` | builds `build/release/libjaos.a` |
| `make cli` | builds the tool, `build/cli/jaos` |
| `make shared` | builds `libjaos.so`, which the language bindings load |
| `make test` | the unit suite and the tool's, install, CMake and Windows checks |
| `make sanitize` | the unit suite under ASan and UBSan |
| `make install PREFIX=$HOME/.local` | header, libraries, tool and a pkg-config file |
| `make netlib` | the 94-instance LP gate; it fetches the instances first |
| `make miplib` | the 24-instance MIP gate |
| `make compare` | times JAOS against HiGHS, SoPlex and Clp |

Each binding has its own test target: `python-test`, `julia-test`,
`dotnet-test`, `java-test`, `r-test`. CMake consumers use
`find_package(jaos REQUIRED)` and link `jaos::jaos`.
[`CONTRIBUTING.md`](CONTRIBUTING.md) lists the checks a change must pass.

## Where things are

| Path | What it holds |
|---|---|
| `include/jaos.h` | the public header, the only one |
| `src/` | the library |
| `cli/` | the command-line tool, over the public header only |
| `python/`, `julia/`, `dotnet/`, `java/`, `R/` | the language bindings |
| `tests/` | the unit suite; `tests/vendor/unity/` is the one vendored dependency |
| `bench/` | the reference sets, the gate runner, baselines and results |
| `bench/compare/` | the harness that times JAOS against other solvers |
| `bench/measurements/` | the raw readings behind every measured decision |
| `docs/` | the reference pages, listed in [`docs/README.md`](docs/README.md) |

| Document | What it answers |
|---|---|
| [`SPECS.md`](SPECS.md) | which features exist, and what each partial one lacks |
| [`TODO.md`](TODO.md) | what is being worked on now |
| [`bench/refusals.txt`](bench/refusals.txt) | which ideas were measured as worse, and what would reopen each |
| [`docs/api.md`](docs/api.md) | every C function |
| [`docs/cli.md`](docs/cli.md) | every command and flag of the tool |
| [`docs/format-support.md`](docs/format-support.md) | what each file reader takes and refuses |
| [`docs/tolerances.md`](docs/tolerances.md) | every constant and the measurement that set it |
| [`CONTRIBUTING.md`](CONTRIBUTING.md) | how to build, test and send a change |
| [`SECURITY.md`](SECURITY.md) | how to report a vulnerability |

A `D<n>` reference in `docs/` points at the retired decision log:
`git show 2d3c56b:DECISIONS.md`.

## Licence

Apache 2.0. See [`LICENSE`](LICENSE).
