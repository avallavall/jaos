# JAOS — Just Another Optimization Solver

[![CI](https://github.com/avallavall/jaos/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/avallavall/jaos/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/avallavall/jaos)](https://github.com/avallavall/jaos/releases/latest)

JAOS solves linear, mixed-integer, convex quadratic, second-order cone and
exponential cone programs. It is one C23 library that needs only libc and libm, under Apache
2.0. It can prove its LP, MIP and convex QP answers in exact arithmetic and
write each proof to a file.

```
min or max   c'x + ½ x'Qx
subject to   rl <= Ax <= ru,  cl <= x <= cu        rows and bounds
             x'Rx + a'x <= b                       convex quadratic rows
             ||(x2, ..., xk)|| <= x1               second-order cones
             x2 exp(x3 / x2) <= x1                 exponential cones
             some x whole                          integer columns
```

The last tagged release is 0.9.0.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/solved-dark.svg">
  <img alt="Models solved within the time limit by JAOS and by other solvers on four public sets: small MIPs, large MIPs, convex QPs and cone programs" src="docs/img/solved-light.svg">
</picture>

One thread each. On the large MIPs the counts of HiGHS and SCIP come from a
public table taken on another machine; [Measured against other
solvers](#measured-against-other-solvers) says how and where JAOS is behind.

## Is it for you?

| You have | JAOS | Read |
|---|---|---|
| Linear programs | Yes. Level with Clp, a little slower than HiGHS, faster than SoPlex | [timings](#measured-against-other-solvers) |
| Small and medium mixed-integer programs | Yes. A little faster than HiGHS and SCIP on the two smaller sets | [timings](#measured-against-other-solvers) |
| Large mixed-integer programs | **No.** Use HiGHS or SCIP: of 240 they solve 82 and 73, and JAOS 63 | [timings](#measured-against-other-solvers) |
| Convex quadratic programs | Yes. It ends more of the standard set than HiGHS and Clp | [timings](#measured-against-other-solvers) |
| Second-order cones or convex quadratic rows | Yes, where HiGHS, Clp and SoPlex take none. Closer answers than Clarabel and ECOS, in 1.1 to 1.2 times their time | [cone programs](#cone-programs) |
| Cones or a quadratic objective beside integer columns | Small ones. Most of QPLIB's do not finish | [cone programs](#cone-programs) |
| An answer you must defend, JAOS's or another solver's | Yes. It writes a proof that a second program checks | [proofs](#proofs-and-checks) |
| Tests that compare results digit by digit | Yes. The same bits on every run and at any thread count | [same answer](#the-same-answer-every-time) |
| Non-convex quadratics, general nonlinear models, constraint programming | No | [limits](#limits) |

## Quick start

From Python, with no compiler: install the Linux or Windows wheel of the
[latest release](https://github.com/avallavall/jaos/releases/latest). JAOS is
not on PyPI. `pip install .` in a clone builds it from source.

```python
import jaos

p = jaos.Problem()
x = p.add_var(ub=4)
y = p.add_var(integer=True)
p.add(x + y <= 4)
p.maximize(x + 2*y)
p.solve()
print(p.objective_value, x.value, y.value)   # 8.0 0.0 4.0
```

From the command line, with GCC 14 on Linux:

```
$ make cli
$ build/cli/jaos solve tests/data/tree_proof.lp
status optimal
objective 49
...
```

The exit code is the verdict. The other commands are `convert`, `check`,
`stats`, `options`, `diff`, `show`, `iis`, `relax`, `verify` and `ranging`
([`docs/cli.md`](docs/cli.md)).

<details>
<summary>From C and from Julia</summary>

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

```julia
using JuMP, JAOS
model = Model(JAOS.Optimizer)
@variable(model, x <= 4)
@variable(model, y, Int)
@constraint(model, x + y <= 4)
@objective(model, Max, x + 2y)
optimize!(model)
```

</details>

## Measured against other solvers

<!-- measured -->
| Set | Limit | JAOS solves | Others solve | Time, JAOS over the other |
|---|---|---|---|---|
| Netlib, 94 LPs | none | 94 | HiGHS 94, Clp 93, SoPlex 93 | HiGHS 1.12×, Clp 1.02×, SoPlex 0.41× |
| MIPLIB 3, 24 small MIPs | 20 s | 24 | HiGHS 24, SCIP 24 | HiGHS 0.82×, SCIP 0.85× |
| MIPLIB 2017, 30 MIPs picked for their size | 20 s | 9 | HiGHS 8, SCIP 8 | HiGHS 0.76×, SCIP 0.84× |
| MIPLIB 2017 benchmark set, 240 MIPs | 300 s | 63 | HiGHS 82, SCIP 73 | not read |
| Maros-Meszaros, 138 QPs | 20 s | 136 | HiGHS 96, Clp 119 | HiGHS 0.38×, Clp 0.69× |
| CBLIB, 29 cone programs | 20 s | 28 | Clarabel 16, ECOS 17, SCIP 2 | Clarabel 0.45×, ECOS 0.46×, SCIP 0.12× |
<!-- /measured -->

A model counts as solved when the solver ends within the limit and its
objective is the reference's to 1e-6. The time is a ratio of means, with an
unsolved model counted at the limit: below 1×, JAOS is the faster one.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/lp-ratio-dark.svg">
  <img alt="JAOS's time divided by that of HiGHS, Clp and SoPlex, one dot per Netlib model, on a log scale, with the geometric mean of each" src="docs/img/lp-ratio-light.svg">
</picture>

- **Machine.** A Ryzen 5 9600X, one solve at a time on one thread, under WSL.
  HiGHS runs there at the speed of the Ryzen 9 5900X behind Mittelmann's
  public benchmark (a factor of 0.995), so a newer machine
  would change the seconds more than the order.
- **LP times** are geometric means over the models where both solvers take
  0.05 s or more. All the others are too short to time.
- **The 240 MIPs.** JAOS solved 32 in the last reading of all 240
  ([`02-541`](bench/measurements/02-541/)). The 63 counts the 32 closed
  since and the one lost, all read again at the same limit in
  [`02-574`](bench/measurements/02-574/). `roll3000` closes there as its file
  is written but not with the rows and columns in another order, and is not
  counted. Of the 63, 61 close in at least two orders of three, and
  `neos-1171448` and `ns1116954` only as their files are written. JAOS ran one to three at a time. The others' counts are
  Mittelmann's table cut at the same time, on his own variants of the models.
- **Not measured:** any commercial solver, and a dedicated QP solver.

[`bench/compare/README.md`](bench/compare/README.md) has every setting and how
to repeat it.

## Cone programs

HiGHS, Clp and SoPlex take no cones. SCIP, Gurobi and Hexaly do, and so do
solvers made for them, such as Clarabel and ECOS. CBLIB's 29 continuous models,
20 s each on one thread, every solver at its own tolerances:

<!-- conic -->
| | JAOS | Clarabel | ECOS | SCIP |
|---|---|---|---|---|
| within 1e-6 of the optimum, of 29 | 28 | 16 | 17 | 2 |
| within 1e-4, answers called almost solved included | 28 | 27 | 20 | 4 |
| JAOS's time over the other's, where both reach 1e-6 | 1 | 1.20× over 15 | 1.09× over 15 |  |
<!-- /conic -->

JAOS gives the closer answer, and Clarabel and ECOS the slightly quicker one.
SCIP takes a cone as a general nonlinear constraint. The one model JAOS leaves
open, `nql180`, finishes without the limit.

| Model | How it is solved | What it reaches |
|---|---|---|
| Continuous: cones, rotated cones, convex quadratic rows | conic interior point | all 29 of CBLIB's continuous models, each answer accepted by the checker ([`cblib.txt`](bench/results/cblib.txt)) |
| The same beside integer or semi-continuous columns, SOS sets and indicator rows | conic branch and bound, which goes on as a linear tree with cuts and warm starts | 33 of CBLIB's 80 within 3e9 work units, and none of QPLIB's 14 within 1e10 ([`02-533`](bench/measurements/02-533/)) |
| A continuous optimum with no tolerance | two exact bounds that enclose it (`--exact`) | 26 of the 29 ([`02-538`](bench/measurements/02-538/)) |

Models come in through CBF, MPS, LP, QPLIB, OSiL and `.nl` files, or from the
API:

```python
p = jaos.Problem()
x = p.add_var(lb=-jaos.INFINITY)
y = p.add_var(lb=-jaos.INFINITY)
r = p.add_var()
p.add(x + 2*y >= 4)
p.add_cone([r, x, y])      # sqrt(x^2 + y^2) <= r
p.minimize(r)
p.solve()                  # the point of the half-plane nearest the origin
```

`p.add_exponential_cone(u, v, w)` holds `u >= v exp(w / v)`, the cone of
geometric programs, entropies and logistic models, over continuous columns.
All 47 of CBLIB's continuous models with that cone get an answer the checker
accepts ([`02-558`](bench/measurements/02-558/)). Semidefinite and power cones
are refused by name.

## Proofs and checks

| You want to know | Run |
|---|---|
| whether a point from any solver holds | `jaos check MODEL --point POINT --duals DUALS` |
| whether a basis from any solver is optimal, with no tolerance | `jaos verify MODEL --basis BASIS` |
| the answer proved, with the proof in a file | `jaos solve MODEL --exact --proof PROOF` |
| whether that file proves it | `jaos check MODEL --proof PROOF`, or [`tools/proofcheck.py`](tools/proofcheck.py), which shares no code with JAOS |
| why a model has no answer | `jaos iis MODEL` |

`check` reads the solution files of Gurobi, CPLEX, SCIP, HiGHS and MIPLIB.

**What `--exact` has proved:**

| Set | Proved |
|---|---|
| Netlib, LPs | 94 of 94 ([`02-537`](bench/measurements/02-537/)) |
| Maros-Meszaros, convex QPs | 137 of 137 ([`02-538`](bench/measurements/02-538/)) |
| MIPLIB 3, small MIPs | 24 of 24 ([`02-539`](bench/measurements/02-539/)) |
| MIPLIB 2017, the 33 MIPs JAOS closed in 300 s when they were last read, with the same limit | 27 of 33 ([`02-541`](bench/measurements/02-541/), [`02-552`](bench/measurements/02-552/)) |

SoPlex and SCIP solve exactly too. HiGHS, Clp, Gurobi and Hexaly do not.

**Without `--exact`,** an independent checker judges each answer against the
model as it was loaded. On LPs, QPs and cone programs it judges the point and
its optimality. On MIPs it judges the point alone: that no better one exists
rests on the tree, unless `--exact` proves it.

## The same answer every time

- The answer is the same to the last bit on every run and at any thread count.
  No clock, address or unseeded random number decides anything.
- The Windows build is compared with Linux's byte for byte. A different
  processor has not been compared yet.
- `--work-limit` stops a solve at the same point on every machine.
  `--time-limit` cannot.

## Which method runs

JAOS reads the model and picks:

| The model has | JAOS runs |
|---|---|
| linear rows and continuous columns | presolve, then the dual simplex |
| integer columns | branch and bound over the dual simplex, with cuts and heuristics |
| a quadratic objective | the barrier |
| cones or quadratic rows | the conic interior point |
| integer columns and a quadratic objective | branch and bound over the barrier |
| integer columns and cones or quadratic rows | the conic branch and bound |

Each default won its measurement on the reference sets, and
[`bench/refusals.txt`](bench/refusals.txt) lists what lost. The 71 options are
for experiments and special cases. There is no time limit unless you set one.

## Languages and modelling systems

| From | How | Modelling layer |
|---|---|---|
| Command line | `jaos solve model.mps` | |
| C | `include/jaos.h`, 219 functions | |
| Python | `python/jaos`, standard library only | `Problem` |
| Julia | `julia/JAOS`, a MathOptInterface optimizer | JuMP |
| .NET 8 | `dotnet/Jaos` | `Problem` |
| Java 22+ | `java/src/org/jaos` | `Problem` |
| R | `R/jaos` | `jaos_solve_lp` |
| AMPL, Pyomo | `jaos STUB -AMPL`, AMPL's solver protocol | theirs |
| GAMS on Linux | `make gams`, a solver link ([`docs/gams.md`](docs/gams.md)) | theirs |

## Limits

- **Large MIPs.** Of the 240, 182 do not finish in 300 s. In the last reading
  of all of them 37 never left the root, and 73 ended with no solution at all.
- **The largest QPs.** 7 of QPLIB's 8 largest convex ones reach their work
  limit, and so do most of its models with a quadratic objective and integers.
- **One thread in the simplex.** Extra cores help the barrier, strong branching
  and the race of LP methods. A MIP tree uses up to 4 by itself, 1.6× as fast
  as one thread where its nodes are expensive and its bound moves, and no
  faster elsewhere ([`02-570`](bench/measurements/02-570/)). `--tree-batch 8` takes 8
  threads to 2.1× ([`02-568`](bench/measurements/02-568/)), for more memory.
- **Exact solving** does not cover cones beside integer columns, and it can take
  far longer than a plain solve, so set a limit.
- **Out of scope:** non-convex quadratics, general nonlinear models, constraint
  programming and GPUs.

<details>
<summary>Features, area by area</summary>

| Area | What it has | What it lacks |
|---|---|---|
| **LP methods** | dual simplex, primal simplex, barrier with crossover, PDLP, a deterministic race between them | a parallel simplex |
| **Presolve** | empty and singleton rows and columns, fixed columns, forcing and redundant rows, implied free columns, duplicate and dominated columns, dual fixing, implied bounds, an aggregator over equalities of any length; postsolve with duals and basis | duplicate rows |
| **MIP search** | reliability branching, symmetry detection, conflict analysis, reduced-cost fixing, primal heuristics (rounding, dives, feasibility pump, feasibility jump, RINS, RENS and more) | probing is off, and restarts are on only for network models |
| **MIP cuts** | Gomory, knapsack cover, MIR, flow cover, clique, hull, network node sets, periodic timetables | zero-half and lifted covers are off |
| **MIP control** | start, cutoff, solution pool, node limit; callbacks for incumbents, lazy constraints, user cuts and branching | a node callback beside cones |
| **After the answer** | ranging, Farkas certificates and rays, irreducible infeasible subsystems, feasibility relaxation | |
| **Editing** | change, add and delete rows, columns, bounds, costs and coefficients; warm start; resume a stopped solve | |
| **Files** | MPS, LP, `.nl`, QPLIB, OSiL, CBF, gzip, MPS bases, and its own solution, point, duals and proof files | |
| **Control** | time and work limits, tolerances, log levels, a progress callback, options by name or from a file | |

</details>

[`SPECS.md`](SPECS.md) has one row per feature with its status, 102 rows:
81 done, 17 partial, 0 missing, 4 out of scope.
[`docs/feature-matrix.md`](docs/feature-matrix.md) sets them beside HiGHS,
SoPlex, Clp, SCIP, Gurobi and Hexaly.

## Documents

| I want to | Read |
|---|---|
| call it from C | [`docs/api.md`](docs/api.md) |
| use the tool | [`docs/cli.md`](docs/cli.md) |
| know whether my file will load | [`docs/format-support.md`](docs/format-support.md) |
| build, install or package it | [`docs/build.md`](docs/build.md) |
| know how it works inside | [`docs/methods.md`](docs/methods.md), and the rest of [`docs/`](docs/README.md) |
| change it, or report a problem | [`CONTRIBUTING.md`](CONTRIBUTING.md) |
| see what comes next | [`TODO.md`](TODO.md) |
| report a vulnerability | [`SECURITY.md`](SECURITY.md) |

Apache 2.0: [`LICENSE`](LICENSE).
