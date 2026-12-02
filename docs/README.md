# The documents in docs/

Start with the [README](../README.md) at the top of the repository: it
says what JAOS solves and what it does not. These pages are the reference
behind it.

| I want to | read |
|---|---|
| solve a model from the command line | [`cli.md`](cli.md) |
| call JAOS from C, or from a binding that mirrors the C calls | [`api.md`](api.md) |
| know whether my file will load | [`format-support.md`](format-support.md) |
| build, install or package it | [`build.md`](build.md) |
| compare its features with other solvers | [`feature-matrix.md`](feature-matrix.md) |
| compare its speed with other solvers | [`../bench/compare/README.md`](../bench/compare/README.md) |
| know which features are done and which are partial | [`../SPECS.md`](../SPECS.md) |
| change the solver | [`../CONTRIBUTING.md`](../CONTRIBUTING.md), then the three pages below |

Three pages describe the solver's inside, for someone changing it:

| file | what it holds |
|---|---|
| [`tolerances.md`](tolerances.md) | every constant in the code and the measurement that set it |
| [`work-units.md`](work-units.md) | the deterministic budget: what each kernel charges |
| [`scaling.md`](scaling.md) | Curtis-Reid scaling as JAOS computes it |

## Research notes

`research/` holds designs and literature readings worked out on paper
before a change. Each note was written for one decision and is not
updated after it. In a note, `DECISIONS.md` means
`git show 2d3c56b:DECISIONS.md`, and `TODO.md §N` means the TODO of the
note's date.

| note | status |
|---|---|
| [`approximate-edge-pricing.md`](research/approximate-edge-pricing.md) | built for the primal simplex, measured and refused (D244 in `bench/refusals.txt`, `bench/measurements/02-156/`) |
| [`crash-basis.md`](research/crash-basis.md) | built, measured and refused (`SPECS-crash-basis` in `bench/refusals.txt`) |
| [`dual-postsolve-imposed-bound.md`](research/dual-postsolve-imposed-bound.md) | not built; D97, which needs it, stays refused |
| [`exact-verification.md`](research/exact-verification.md) | built: the exact proof of a basis and its values |
| [`harris-primal.md`](research/harris-primal.md) | built: the primal simplex's two-pass ratio test |
| [`hyper-sparsity.md`](research/hyper-sparsity.md) | built: the hyper-sparse FTRAN and BTRAN |
| [`netlib-campaign.md`](research/netlib-campaign.md) | the first Netlib gate campaign, closed |
| [`postsolve-basis-recovery.md`](research/postsolve-basis-recovery.md) | built: postsolve publishes a basis of `num_row` basics |
| [`primal-simplex.md`](research/primal-simplex.md) | built: the primal simplex; its §5 and §8 predate the barrier and Devex |
