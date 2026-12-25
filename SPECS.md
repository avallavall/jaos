# SPECS — everything JAOS must have

JAOS is a solver for linear, mixed-integer, convex quadratic and conic
programs, written from scratch in C23. No dependencies, Apache 2.0,
Linux and GCC, with CI builds on Windows (clang-cl).
This file is the whole target:
one row per feature, with where it stands. **done**, **partial** (says what
is missing), **missing**, or **out of scope**. A row changes status when its
feature lands; nothing else changes here. The readings behind a row are in
the `bench/measurements/` folders it names. A row says what exists and what
is missing; how the longer ones work is in `docs/methods.md`.

Two rules hold on every commit. The answer is bit-identical on every machine
and every run. An independent checker, sharing no algorithm with the
solver, judges every answer against the model as loaded.

`docs/feature-matrix.md` puts the rows the field compares on beside HiGHS,
SoPlex, Clp, SCIP, Gurobi and Hexaly. The rows about JAOS's own tooling
(copy a model, names, statistics, presolve statistics, whether the model is
a MIP, `diff` and `show`) and the one on semidefinite cones
have no counterpart there. A JAOS cell at ◐ or ○
there is a row here that is not done.

## 1. Problem classes

| | status | |
|---|---|---|
| Linear programming | **done** | `min` or `max c'x + offset` over `rl <= Ax <= ru` and `cl <= x <= cu`, loaded from arrays, built by rows and columns, or read from MPS, LP, `.nl`, OSiL, QPLIB or CBF. Solved by the dual simplex by default, or by the primal, the barrier, PDLP or the concurrent solve. The answer is a point, row activities, duals, reduced costs and a basis, or a Farkas ray or an unbounded direction. The Netlib, Kennington and infeasible gates read it (`bench/results/`) |
| Mixed-integer linear | **done** | integer, binary and semi-continuous columns, SOS1/SOS2, indicator constraints |
| Convex quadratic (QP) | **partial** | `c'x + ½ x'Qx` with a full `Q` (`jaos_set_col_quadratic`, `jaos_set_quadratic`), read and written in MPS, LP, QPLIB, OSiL and `.nl`. An indefinite `Q` is refused by name. Solved by the barrier, by pivoting in doubled precision when it leaves a small separable one without an answer (`bench/measurements/02-554/`), or by the conic interior point; every answer is put to the checker before it is called optimal, and an unbounded QP ends `UNBOUNDED` with a ray the checker confirms (`docs/methods.md`). Missing: 7 of QPLIB's 8 largest convex QPs, which reach 1e11 work units; `values` of Maros-Meszaros, refused as not convex |
| Quadratically constrained, second-order cone | **partial** | cones over columns (`jaos_add_cone`, quadratic and rotated) and convex quadratic rows with one finite side (`jaos_set_row_quadratic`), read and written in MPS, LP, QPLIB, OSiL, CBF and `.nl` where the format can. Solved by the conic interior point (`src/conic.c`), and beside integer columns, SOS sets, semi-continuous columns or indicator rows by the conic branch and bound (`src/conictree.c`), which goes on as a linear tree over tangent rows, with cuts and warm starts (`02-533/`). Infeasibility and unboundedness are published only with a certificate or ray the checker confirms. `make cblib` reads CBLIB's 29 continuous instances (`docs/methods.md`). Missing: QPLIB_3312, which reaches 1e11 work units; QPLIB's mixed-integer QCQPs, which reach their work limit, 11 of 14 with no incumbent at 1e10 (`02-533/`); a quadratic row whose matrix ties together more than `CONIC_QC_DENSE` columns and is not sparse |
| Mixed-integer quadratic | **partial** | the linear tree with the barrier at the root and every node, the root heuristics of the conic tree while no incumbent is known, bound propagation at every node, and the incumbent judged with the quadratic gradient (`bench/measurements/02-256/`, `02-259/`). Missing: 13 of QPLIB's 17 convex MIQPs do not finish within 1e11 work units |
| Nonlinear, mixed-integer nonlinear | **out of scope** | |
| Exponential and power cones | **partial** | the exponential cone over continuous columns (`jaos_add_cone` with `JAOS_CONE_EXPONENTIAL`), read and written in CBF (`EXP`) and MPS (`PEXP`), solved by the conic interior point with a scaling of its own (`src/expcone.c`, `docs/methods.md`), its answers, certificates and rays judged by the checker (`bench/measurements/02-558/`). Missing: power cones and CBF's dual cone `EXP*`, both refused by name; the exponential cone beside integer or semi-continuous columns, SOS sets or indicator rows, and in exact solving |
| Semidefinite cones | **out of scope** | refused by name; matrix variables need another solver beside this one |
| Constraint programming, black-box | **out of scope** | |

## 2. LP algorithms

| | status | |
|---|---|---|
| Dual simplex | **done** | steepest-edge pricing that falls back to dual Devex, Harris two-pass ratio test with bound flipping, phase 1 by artificial bounds, a cost perturbation on a stall and Bland's rule after it (`docs/methods.md`) |
| Primal simplex | **partial** | steepest-edge pricing (Devex and Dantzig behind switches), composite phase 1, Harris ratio test; `jaos_set_algorithm` selects it. A run that reaches no answer, as phase 1 on an infeasible model, hands the model to the dual simplex, which certifies the verdict (`bench/measurements/02-396/`). Missing: 5 of the 94 standard instances run past 10x the dual's work (`bench/results/primal.txt`); seven remedies are refused (`bench/refusals.txt`, the primal-* lines) |
| Barrier (interior point) | **partial** | Mehrotra's predictor-corrector with bounds (`src/barrier.c`) over the deterministic sparse Cholesky and quasi-definite LDL of `src/chol.c`. `--algorithm barrier`. Infeasible and unbounded models get their verdict from the dual simplex (`bench/results/barrier.txt`, `barrier-infeas.txt`, `docs/methods.md`). Missing: a rule that picks the augmented system for an LP, cheaper than the symbolic factorisation; a crossover cheaper than a crash (the row below) |
| Crossover from an interior point | **partial** | a basis guess ranked by distance against dual slack, repaired by the LU, then the primal push puts every nonbasic column on a bound and the primal simplex finishes (`crash_basis`, `push_basis`; `bench/measurements/02-287/`). Missing: 17 of the 94 standard instances run past 10x the dual's work (`bench/results/barrier.txt`) |
| First-order method (PDLP) | **partial** | primal-dual hybrid gradient on the scaled model (`src/pdlp.c`): Ruiz and Pock-Chambolle scaling, adaptive steps, restarts and primal-weight updates as in Applegate et al. (2021), deterministic, finished by the crash basis and the dual simplex; infeasible, unbounded or stalled models go to the dual simplex. `--algorithm pdlp`; plain LPs only; `--no-crossover` keeps its point, polished until the rows and reduced costs hold to 1e-9 (`02-532/`) (`bench/results/pdlp.txt`, `bench/measurements/02-222/`). Missing: a set too large to factor, where it would pay |
| Concurrent solve, deterministic | **partial** | the dual, the primal and the barrier on three copies, in rounds of growing work budgets, the first to answer winning; the work billed is the sum, and no clock decides (`src/concurrent.c`, `--algorithm concurrent`, `bench/results/concurrent.txt`). Plain LPs only. Missing: a set where the barrier is the arm that wins |
| GPU | **out of scope** | |

## 3. Preparing and handling the model

| | status | |
|---|---|---|
| Presolve | **partial** | empty rows and columns, singleton rows, cost-0 singleton columns, fixed columns, forcing and redundant rows, implied free column singletons, duplicate and dominated columns, dual fixing and rows dropped by implied bounds (`bench/measurements/02-529/`), and on continuous LPs an aggregator over equalities of any length (`src/aggregate.c`, `bench/measurements/02-550/`). Presolve answers infeasible on its own and never unbounded (`docs/methods.md`). Missing: duplicate rows, and the substitution of a column the equality does not imply free (both measured and refused: `presolve-duplicate-rows`, `agg-doubleton-moves` in `bench/refusals.txt`) |
| Postsolve to the caller's indices, statuses and duals | **done** | every removed row and column comes back at its loaded index with the status and dual it would have had (`bench/measurements/02-229/`) |
| Scaling | **done** | Curtis-Reid, powers of two, each factor clamped to 2^±20 (`EXP_LIMIT`). The conic interior point uses its own Ruiz scaling |
| Sparse LU, Markowitz pivoting, Forrest-Tomlin update | **done** | `src/lu.c`: Markowitz ordering under a threshold, Forrest-Tomlin updates, refactoring when the chain grows or a solve disagrees with itself, hyper-sparse triangular solves. Constants in `docs/tolerances.md`, charges in `docs/work-units.md` |
| Hyper-sparse triangular solves | **done** | both directions, FTRAN behind a density prediction per kind of vector; the dual simplex's solves start from their right-hand side's pattern and clear only the entries they wrote, and the Forrest-Tomlin update touches only the eliminated row's entries (`02-501/`) |
| Modify bounds, costs, coefficients, objective sense and constant | **done** | each reads back |
| Add and delete rows and columns | **done** | SOS sets, indicator rows and cones follow the renumbering; deleting a column in a cone or a column that switches an indicator row is refused by name |
| Copy a model | **done** | `jaos_model_copy` gives back a model that holds what the source held and shares nothing with it (`bench/measurements/02-229/`) |
| Row, column and objective names | **done** | names of 1 to 255 bytes with no whitespace or control character, set and looked up by name; unnamed ones are `C<j+1>`, `R<i+1>` and `COST`. Every format carries the names it can, and every writer that carries names refuses two of one name (`bench/measurements/02-245/`) |
| Warm start from the previous basis | **done** | the basis a solve leaves starts the next solve unless `jaos_clear_basis` drops it; a basis a few basic variables short after presolve is repaired, and a model whose mapped basis is complete is aggregated too (`bench/results/warm.txt`) |
| Read and write a basis in the MPS basis format | **done** | `jaos_write_mps_basis`, `jaos_read_mps_basis`, `--write-basis`, `--basis` |
| Resume after a limit, in-process and from a file | **done** | a solve stopped by a limit or a callback parks its simplex state, and the next solve goes on from exactly there; an edit drops the state and the next solve starts warm. From a file through the basis (`bench/measurements/02-247/`, `02-456/`) |
| Model statistics | **done** | `jaos_model_statistics`, `jaos stats` |
| Presolve statistics | **done** | `jaos_presolve_result`, the `presolve_*` lines of `solve`, `presolve_report()` in Python: the sizes the simplex ran on and how many of each reduction fired (`bench/measurements/02-233/`) |
| Whether the model is a MIP | **done** | `jaos_model_has_integer`, `has_integer()` in Python: an integer column, an SOS set, or a semi-continuous column with a lower bound above zero |

## 4. Mixed-integer machinery

| | status | |
|---|---|---|
| Branch and bound | **done** | best estimate first with the best bound every fifth pick, each node warm from its parent's basis. Stops at the gap `mip_gap`, absolute or relative (`jaos_set_mip_gap_rule`). An unbounded relaxation ends `UNBOUNDED` only when an integer point exists (`docs/methods.md`). A waiting node keeps its own bounds and shares the rest with its sibling and its ancestors (`bench/measurements/02-542/`) |
| Pseudocost branching | **done** | most-fractional as an option (`--branching`, `jaos_set_mip_branching`); on a small dense model of general integers whose tree outlives 1000 nodes, the tree starts again on an LLL-reduced basis of the improving region, and goes back to the columns when its bound has not passed theirs after as much work (`--lattice`, `jaos_set_mip_lattice`, `bench/measurements/02-476/`, `02-478/`) |
| Strong branching | **done** | reliability branching by default on a linear model, reliability 4 and each child capped at 1.5 times the node's work and at 1000 of its iterations (`--reliability N`, `--probe-cap`, `--probe-depth`). The children run on the node's kept factors, each from the node's own state, on threads when they hold enough work; a capped child gives its Lagrangian bound, and probing pauses past a tenth of the tree's work (`bench/measurements/02-461/`, `02-464/`, `02-492/`, `02-516/`) |
| Gomory, knapsack cover and MIR cuts | **done** | cuts over sets of a network's nodes, found by maximum flows (`src/netcut.c`, `bench/measurements/02-563/`); path cuts along a chain of periods and variable bounds read from longer rows (`bench/measurements/02-574/`); cuts over the cycles of a periodic timetable, at the root and to depth 15 (`src/percut.c`, `--period-rounds`, `bench/measurements/02-565/`); Gomory cuts at the root and to depth 3; more rounds of every family on a copy of the root once the tree grows (the late root, `bench/measurements/02-570/`); knapsack covers and MIR at the root; MIR over each node's bounds on the all-integer rows; a pool of MIR cuts that hold in the whole tree, filled and read at the nodes of mixed models (`bench/measurements/02-572/`); aggregated MIR on rows with a continuous column; a network mode with c-MIR, variable-bound substitution and a cut pool for fixed-charge networks; hull cuts on short all-integer rows (`--hull-rounds`). Slack cuts are dropped (`docs/methods.md`) |
| Clique cuts | **done** | four rounds at the root from the conflicts of the all-binary rows (`--clique-rounds`) |
| Flow cover, zero-half, lifted cover cuts | **partial** | flow covers on at 5 rounds (`bench/measurements/02-317/`); zero-half (`--zero-half-rounds`) and lifted covers (`--cover-lift`) behind switches, off by measurement (`bench/measurements/02-361/`). Missing: a reading that lands zero-half or lifted covers on |
| Rounding heuristic, root dive, feasibility pump | **done** | the relaxation rounded, ZI rounding at every node of the tree until 500 runs pass without a point from it (`bench/measurements/02-489/`, `02-499/`), a dive at the root (`--dive-heuristic`), each of its solves and RINS's stopped at the work of the root's relaxation (`02-512/`), and the feasibility pump (`--feaspump`); every point passes the incumbent's acceptance |
| RINS, local branching, other improvement heuristics | **done** | RINS and RENS as sub-MIPs, RINS with more columns free after one that searched all it had (`02-572/`), lock rounding, a feasibility jump at the root and at each node until there is a point (`02-571/`), and the jump again under a row that holds the objective at the bound or halfway to the incumbent (`02-544/`), searches for models of one structure each (time-indexed schedules, assignment rows, partitioning rows, big-M disjunctions), a dive once 1000 nodes pass with no incumbent, a dive that propagates its roundings at the late root and in the tree (`02-570/`), a search for a point at the bound (`02-571/`), a sub-MIP that holds the few continuous columns most rows hang on (`02-573/`), and crossover over the pool, mutation of the incumbent and DINS as sub-MIPs in the tree; local branching behind `--local-branching`, off by measurement, and on at 10 flips once the nodes cost what a solve from nothing does (`02-547/`) (`docs/methods.md`) |
| Node selection beyond best bound | **done** | lowest pseudocost estimate with the lowest bound every fifth pick (`--node-select`); the plunge behind `--dive` is off by measurement (D289-dive) (`bench/measurements/02-286/`) |
| MIP restarts | **partial** | a restart once the root's reduced costs fix a share of the integer columns, carrying the first root's cuts, with the MIP presolve run again on what is left; on in network mode, behind `--restart` elsewhere (`bench/measurements/02-345/`, `02-530/`). Missing: a reading that lands it outside network mode |
| Solution pool | **done** | `jaos_set_mip_pool_size`, `--pool-size`, `--pool-out`: best first, no two entries with the same integer assignment (`bench/measurements/02-246/`) |
| MIP start and cutoff | **done** | `jaos_set_mip_start`, `jaos_set_mip_cutoff`, `--mip-start`, `--cutoff`; a partial start (NaN entries, `--partial-start`) is completed by a small tree; `start_accepted` says whether the start was taken |
| Node limit, incumbent callback | **done** | `jaos_set_mip_node_limit`, `--node-limit`; `jaos_set_incumbent_callback` hands every new incumbent to the caller, who may stop the solve (`bench/measurements/02-231/`) |
| Bound propagation, reduced-cost fixing | **partial** | reduced-cost fixing on (`--rcfix`), at the root and at every node of a linear MIP (`bench/measurements/02-475/`); bound propagation at each node (`--propagate`) of a linear MIP with a dear root and nearly all its integer columns in orbits (`02-573/`) or, from node 1000, while no incumbent is known, and on for a quadratic objective (`bench/measurements/02-335/`, `02-407/`); off in the other linear trees by measurement (D324). Missing: a reading that lands it in those |
| MIP presolve: probing, clique table, coefficient tightening | **partial** | coefficient tightening with implied bounds and a parity step mod 2 (`--tighten`); a clique table with fixing by conflict at each node; a MIP presolve with singleton, redundant and forcing rows, equalities of two columns, fixed, dominated and equal columns, run again after a restart (`--mip-presolve`, `bench/measurements/02-530/`), which reads a row's binaries by the rows that let only one of them be 1 and adds a row over binaries whose bounds on a continuous column clash (`02-542/`), tries each binary at 1 and at 0 (`02-543/`) and keeps the bounds both sides leave when the rows can use them (`02-572/`), takes out a column of no cost that sits in one row (`02-545/`) and the columns a row ties to a binary (`02-551/`), widens the rows that let one binary be 1, joins opposite rows into an equality and writes an integer column as the rest of its equality (`02-571/`), merges rows that differ only in the integer column that opens them (`02-573/`), ends an integer column where no row needs more of it and takes out a free column of cost through its equality (`02-574/`); probing at the root behind `--probing`, off (`docs/methods.md`). Missing: a reading that lands probing on |
| Semi-continuous variables | **done** | `jaos_set_col_semicontinuous`; MPS `SC` and `SI`, LP `Semi-continuous`, both writers |
| SOS1 and SOS2 constraints | **done** | `jaos_add_sos`, `jaos_sos`; MPS and LP `SOS` sections, both writers; Python `add_sos` |
| Indicator constraints | **done** | `jaos_set_row_indicator`: a row that holds only while an integer column equals 0 or 1. The tree keeps it free until the column is fixed. LP `z = 1 ->`, MPS `INDICATORS`, both writers, Python `add_indicator` |
| Symmetry detection | **done** | automorphisms by colour refinement, each pass sorting each colour class on its own (`02-501/`), and a partition search under a work cap, each row read with one sign so that a negated row matches its twins (`src/symmetry.c`, `02-447/`), searched again under four times the cap before the first branch when the root's search runs out (`02-477/`), and to the end when half of the integer columns already move (`02-572/`); orbital branching and fixing on by default (`--orbital`), over the generators and, in a model almost all symmetric, their conjugates (`02-564/`), `--symmetry` to detect and report |
| Conflict analysis | **done** | an infeasible node's Farkas proof gives a row over the binaries the proof needs, kept for the rest of the search; on by default (`--conflicts`). The duals of node relaxations stopped at the incumbent give dual proofs, up to 600 kept, that cut and tighten nodes before their relaxations (`--dual-proofs`, `bench/measurements/02-500/`) |
| Deterministic parallel tree search | **done** | both trees can take their open nodes in rounds (`--tree-batch N`), the answers taken in the round's order, so the tree and its work are the same at any thread count; the linear tree finds each node's cuts on its thread and runs its sub-MIPs beside the rounds. 2.13x at 8 threads and 2.01x at 4 on ten models (`bench/measurements/02-568/`). A linear tree with dear nodes turns to rounds of 4 by itself (`bench/measurements/02-570/`, `docs/methods.md`) |

## 5. Parallelism

| | status | |
|---|---|---|
| Parallel LP solve | **partial** | the concurrent solve on `--threads N`, and the barrier's Cholesky factor on threads, bit-identical at any N (`bench/measurements/02-288/`). Missing: a parallel simplex |
| Parallel MIP solve | **done** | on by default on up to 4 threads: a node's strong-branching probes, each on its own copy of the node's factors (`bench/measurements/02-492/`), and rounds of 4 nodes once a tree's node relaxations cost enough and its bound moves, by a rule in work units that is the same on every machine (`bench/measurements/02-570/`); more threads through `--tree-batch N`; a race of tree setups was refused (`mip-race`) |
| Deterministic under parallelism | **done** | the concurrent solve, the parallel Cholesky factor, the strong-branching probes and the rounds of nodes give the same answer and work at any thread count, and two models solved in two threads at once do not share state (`tests/test_chol.c`, `test_conic.c`, `test_mip.c`, `test_symmetry.c`; `make tsan`) |

## 6. Correctness and verification

| | status | |
|---|---|---|
| Bit-identical across machines | **done** | no clock decides anything, no order depends on an address, no floating point is reassociated (`-ffp-contract=off`), no randomness is unseeded, and rounding avoids the C library's `round`. `tests/windows.sh` compares the mingw-w64 build with Linux byte for byte (`bench/measurements/02-234/`, `02-251/`). Not read: a different processor |
| Independent checker shipped with the solver | **done** | judges an answer against the original, unscaled model; on a model with integer structure it judges the primal half and reports `checked_duals` false |
| Exact rational proof of the final basis | **done** | `jaos_verify` proves a basis optimal over the rationals, and refuses only when a number outgrows the limbs; a quadratic objective and a MIP are refused by name (`bench/measurements/02-358/`) |
| Exact rational values of a proved basis | **done** | `jaos_exact_col_value`, `jaos_exact_row_dual`, `jaos_exact_objective`; `jaos_write_proof` writes the proof file and `jaos_check_proof` judges it from the model alone (`bench/measurements/02-237/`) |
| Proof file, written and checked from the model alone | **done** | optimal, infeasible and unbounded; a MIP's is the tree of its exact solve, judged by `jaos_check_proof` and by `tools/proofcheck.py`, which shares no code with JAOS (`bench/measurements/02-525/`) |
| Certified bound on suboptimality | **partial** | sound. Missing: alone it cannot separate a wrong vertex from a right one |
| Infeasibility and unboundedness certificates, floating and exact | **done** | `jaos_certificate`, `jaos_unbounded_ray`, their checkers and their exact forms; a MIP carries the certificate of an infeasible root relaxation (`bench/measurements/02-235/`) |
| Irreducible infeasible subsystem | **done** | `jaos_iis`, the CLI's `iis`; a subsystem of row and column bound sides of the linear relaxation |
| The IIS written out as a model | **done** | `jaos_iis_model`, `jaos iis --write OUT` (`bench/measurements/02-236/`) |
| Feasibility relaxation | **done** | `jaos_feasrelax` and the CLI's `relax`, over the rows, the columns or both, integer columns included, carrying SOS sets, semi-continuous marks and indicator rows; when its search stops under its caps it may prove that no relaxation holds an integer point (`docs/methods.md`) |
| Prove a basis another solver produced | **done** | `jaos_verify_basis`, `jaos verify FILE --basis BAS`; `broken` names the stage and the first row or column that breaks it (`bench/measurements/02-238/`) |
| Check a point another solver produced | **done** | `jaos_read_point`, `jaos_read_duals`, `jaos check FILE --point POINT [--duals DUALS]`, with the solution shapes of Gurobi, MIPLIB, SCIP, HiGHS and CPLEX (`bench/measurements/02-239/`) |
| Exact solving with no tolerances | **partial** | `jaos_set_exact`, the option `exact`, `jaos solve --exact`. LPs: the floating-point answer is proved over the rationals and repaired by exact pivots where the proof breaks; an infeasible or unbounded answer carries an exact certificate or direction; all 94 of Netlib prove from decimal data in 28 s together (`bench/measurements/02-526/`, `02-537/`). Convex QPs, with or without integer columns, through their optimality conditions and an exact proof of convexity; the 137 convex ones of Maros-Meszaros's 138 prove (`02-527/`, `02-537/`, `02-538/`). MIPs, with integer and semi-continuous columns, SOS sets and indicator rows: a second tree that closes each node by an exact bound, an exact ray or an exact solve, with cuts whose validity is proved over the rationals, at the root and at the nodes (`src/exactmip.c`, `src/exactcut.c`); MIPLIB 3's 24 prove, and so do 27 of the 33 of MIPLIB 2017 that `02-541/` read, in 300 s (`bench/measurements/02-522/` to `02-525/`, `02-539/`, `02-541/`, `02-552/`), after a presolve proved over the rationals (`02-561/`), and integer columns with no bound no longer keep the tree from ending (`02-556/`). `jaos_set_exact_decimal` (`--exact-decimal`) reads each number as the shortest decimal that rounds to it (`docs/methods.md`). A continuous model with cones or quadratic rows gets an exact bound on each side of its optimum (`jaos_exact_bounds`, `02-528/`), 26 of CBLIB's 29 (`02-537/`, `02-538/`). `jaos_set_exact_limbs` sets the largest number and `jaos_set_exact_memory` the memory of a block (`02-536/`). Missing: cones and quadratic rows beside integer columns, and certificates for conic models with no optimum |

## 7. Input and output

| | status | |
|---|---|---|
| Read fixed and free MPS | **done** | `OBJNAME`, `RANGES`, all bound types, `MARKER` for integers |
| Read LP | **done** | the CPLEX-style dialect: objective, constraints, ranges, bounds, General, Binary, Semi-continuous, SOS, indicators, lazy constraints, user cuts, and the quadratic block (`docs/format-support.md`) |
| Read and write gzip | **done** | inflate and deflate written here |
| Direct load from arrays | **done** | `jaos_load_lp`, compressed columns (`bench/measurements/02-229/`) |
| Write MPS | **done** | every field the model holds that MPS can carry; a semi-continuous column with no upper bound is refused by name |
| Write LP | **done** | names LP cannot spell go under positional names with a comment map; free and ranged rows in the forms HiGHS reads (`bench/measurements/02-252/`) |
| Own solution file, written and read | **done** | `jaos_write_solution`, `jaos_read_solution`; every value reads back the same double |
| Point and duals files | **done** | `jaos_write_point`, `jaos_write_duals`, `--write-point`, `--write-duals`, read back by `jaos_read_point` and `jaos_read_duals` |
| Read other solvers' solution files | **done** | Gurobi, MIPLIB, SCIP, HiGHS and CPLEX XML, detected from the file |
| Reject unsupported constructs with a line number | **done** | every reader names the line of a construct it does not take; the tool exits 5 (`bench/measurements/02-240/`) |
| `diff` and `show` commands | **done** | `diff A B` lists every difference between two models; `show FILE --row NAME` or `--col NAME` prints one (`bench/measurements/02-241/`) |
| Indicator constraints in MPS and LP | **done** | MPS `INDICATORS`, LP `name: z = 1 -> ...`, read and written; `.nl`, OSiL and QPLIB refuse them by name |
| Other formats (`.nl`, OSiL, QPLIB, CBF) | **done** | `.nl` text form read and written: bodies of degree two and the bodies a cone holds read, quadratic parts and cones written (`bench/measurements/02-487/`); QPLIB read and written with quadratic objectives and rows; OSiL read and written; CBF read and written with its cones. What each takes and refuses is in `docs/format-support.md` |

## 8. Using it from another language

| | status | |
|---|---|---|
| C API, one header | **done** | `include/jaos.h`, 219 functions, each returning a `jaos_status` the caller must read or a plain value; the model an opaque `jaos_model`, its last message in `jaos_model_error`. C23, linking libc and libm only (`docs/api.md`) |
| Command-line tool | **done** | `docs/cli.md` |
| Python: ctypes wrapper and modeling layer | **done** | `python/jaos/`, standard library only: `Model` over every C call and `Problem` on top, which edits the model in place and re-solves warm |
| Python package installable with pip | **done** | `pyproject.toml` and `setup.py`; a tag builds the wheels and the sdist into a GitHub Release, and the PyPI upload is off until the project is registered (`docs/build.md`) |
| Julia | **done** | `julia/JAOS`: every C call through `ccall`, and `JAOS.Optimizer` for MathOptInterface and JuMP, with lazy and user-cut callbacks; `make julia-test` runs MathOptInterface's conformance suite. Callbacks run on the calling thread (`docs/api.md`, Threads) |
| Java, .NET | **done** | `java/src/org/jaos` (foreign-function API, Java 22+) and `dotnet/Jaos` (.NET 8), every C call, callbacks, and a `Problem` layer; `make java-test`, `make dotnet-test` |
| R | **done** | `R/jaos`: every C call, directly or through the options by name; `jaos_solve_lp` takes dense and sparse matrices; `make r-test` |
| Modelling-system links (JuMP, Pyomo, AMPL, GAMS) | **done** | AMPL's solver protocol (`jaos STUB -AMPL`, `jaos_write_sol_ampl`), read back by Pyomo and JuMP's AmplNLWriter; JuMP also through `JAOS.Optimizer`. Pyomo's `.nl` bodies of degree two, and those above it that a cone holds, solve and come back with their duals; other functions are refused by name (`docs/methods.md`). GAMS through `make gams`, a solver link for LP, MIP, QCP and MIQCP models on Linux (`docs/gams.md`, `bench/measurements/02-535/`) |
| `make install` and pkg-config | **done** | `make install` and `make uninstall` under `PREFIX`, honouring `DESTDIR`; `jaos.pc`; `tests/install.sh` builds a consumer against the install |
| CMake package | **done** | `CMakeLists.txt` with `jaosConfig.cmake`; `tests/cmake.sh` checks a `find_package` consumer |
| Windows and macOS builds | **done** | POSIX calls behind `src/jaos_sys.h`; mingw-w64 and wine in `tests/windows.sh`, native Windows runs, and CI on clang-cl; macOS builds with GCC 14, and CI does not test it (`docs/build.md`) |

## 9. Controlling a solve

| | status | |
|---|---|---|
| Work limit and time limit | **done** | `jaos_set_work_limit`, `jaos_set_time_limit`, `--work-limit`, `--time-limit`; every step of a solve and every sub-solve of a tree reads both and runs under what is left, and a time limit the solve does not reach leaves its answer, work and nodes as they are without one (`docs/methods.md`) |
| Primal and dual tolerances | **done** | `jaos_set_primal_tolerance`, `jaos_set_dual_tolerance`, `--primal-tol`, `--dual-tol`; zero means the default (`docs/tolerances.md`, `bench/measurements/02-244/`) |
| Logging with levels | **done** | `jaos_set_log_callback`, `jaos_set_log_level` (`off`, `summary`, `progress`, `detail`), `--log`, `--quiet` (`bench/measurements/02-243/`) |
| Progress callback that can stop | **done** | `jaos_set_progress_callback`: iterations, work, primal infeasibility, and for a MIP nodes, bound and incumbent; a `STOP` ends the solve `INTERRUPTED` and the next solve continues (`bench/measurements/02-232/`) |
| Choose the algorithm | **done** | `jaos_set_algorithm`, `--algorithm dual|primal|barrier|pdlp|concurrent` |
| Options as name-value strings, parameter file | **done** | `jaos_set_option`, `jaos_get_option`, `jaos_read_options`; 71 options; `--opt NAME=VALUE`, `--params FILE`, `jaos options` |
| Steering callbacks: user cuts, lazy constraints, branching, solutions | **done** | `jaos_set_node_callback`: rows through `jaos_node_add_row`, the branching column, and points through `jaos_node_add_solution` |
| Thread count | **done** | `jaos_set_threads`, `--threads N`; every core by default, and 0 means every core; the answer is the same at every count |
| Sensitivity and ranging | **done** | `jaos_cost_ranging`, `jaos_rhs_ranging`, `jaos_bound_ranging`, the CLI's `ranging`; a QP and a MIP are refused by name |

## 10. Licence and distribution

| | status | |
|---|---|---|
| Apache 2.0, free for commercial use, no dependencies | **done** | `LICENSE` and an SPDX line in every source file; libc and libm only; no code from another solver. The one vendored file is Unity, used by the tests alone |

## The bars

- Netlib: 94 standard, 16 Kennington, 29 infeasible. Every answer checked,
  every objective against the Koch reference, two solves identical.
  `make netlib netlib-infeas netlib-kennington J=12`; results in
  `bench/results/`, baselines in `bench/*.baseline`.
- MIPLIB 3: 24 instances to the catalogue optimum. `make miplib`.
- Speed and solved counts against HiGHS, SoPlex, Clp, SCIP, Clarabel and ECOS:
  `bench/compare/README.md`. `TODO.md` sets a target for each figure where JAOS
  is behind.
- MIPLIB 2017: the 30 smallest benchmark instances with a proven optimum,
  each stopped at 1e10 work units. A reading, not a gate:
  `make miplib2017`, `bench/results/miplib2017.txt`.
- MIPLIB 2017's 240 benchmark instances, 300 s on one thread. A reading too:
  `bench/measurements/02-491/` has the script, `02-541/` the last record of
  all 240 and `02-574/` the last of the 63 it closes, in three
  orders.
