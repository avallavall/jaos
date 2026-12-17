# The documents in docs/

Start with the [README](../README.md) at the top of the repository: it says
what JAOS solves, how it compares and what it does not do. These pages are the
reference behind it.

| I want to | read |
|---|---|
| solve a model from the command line | [`cli.md`](cli.md) |
| call JAOS from C, or from a binding that mirrors the C calls | [`api.md`](api.md) |
| know whether my file will load | [`format-support.md`](format-support.md) |
| build, install or package it | [`build.md`](build.md) |
| solve a GAMS model with it | [`gams.md`](gams.md) |
| compare its features with other solvers | [`feature-matrix.md`](feature-matrix.md) |
| compare its speed with other solvers | [`../bench/compare/README.md`](../bench/compare/README.md) |
| know which features are done and which are partial | [`../SPECS.md`](../SPECS.md) |
| change the solver | [`../CONTRIBUTING.md`](../CONTRIBUTING.md), then the three pages below |

Four pages describe the solver's inside, for someone changing it:

| file | what it holds |
|---|---|
| [`tolerances.md`](tolerances.md) | every constant in the code and the measurement that set it |
| [`work-units.md`](work-units.md) | the deterministic budget: what each kernel charges |
| [`methods.md`](methods.md) | how the solver does what the longer rows of `SPECS.md` list |
| [`scaling.md`](scaling.md) | Curtis-Reid scaling as JAOS computes it |

## Retired notes

A `D<n>` reference in these pages points at the retired decision log: read it
with `git show 2d3c56b:DECISIONS.md`.

The nine design notes that measurement folders cite as `docs/research/NAME.md`
were retired with the designs they served. Read one with
`git show 65cb27b5:docs/research/NAME.md`.
