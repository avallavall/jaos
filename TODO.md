# TODO — the current milestone

Rows from `SPECS.md`, ordered by how far JAOS is behind other solvers in
`bench/compare/README.md`, farthest first. Each section opens with the figure
it must move and the target. A row says what is wrong, the next step and how
to verify it. What was tried and refused is in `bench/refusals.txt` and the
`bench/measurements/` folders a row names.

A row leaves this file in the commit that lands it, and a section closes when
its figure reaches the target in a new reading: code that does not move the
figure does not close it. When the file is empty, pick the next rows from
SPECS.

A wrong answer goes before everything here. None is known today. Section 7
holds the models that end with no answer.

| | Where | Now | Others | Target |
|---|---|---|---|---|
| 1 | MIPLIB 2017's 240 at 300 s, solved | 63 | HiGHS 82, SCIP 73 | level with SCIP, 73 |
| 2 | Netlib LPs, time | 1 | HiGHS 0.89, Clp 0.98 | level with HiGHS |
| 3 | CBLIB's cone programs, time where all reach 1e-6 | 1 | Clarabel 0.83, ECOS 0.92 | level with both, 29 of 29 in 20 s |
| 4 | CBLIB's 80 with integers, closed at 3e9 work units | 33 | not read | 50 |
| 5 | tree on 4 threads by default, speedup over one on 02-495's ten | 1.23x | not read | 1.8x |

## Next: easy to install and to compare

J46. **What a new user meets.** The maintainer's next goal, once `02-574` is
up, ahead of more closed models: each of the last goals closed one to three of
the 240. The threads are on by default already. What is missing:

- `pip install jaos` from PyPI. The wheels are built by a tag, and the upload
  is off until the maintainer registers the project (`docs/build.md`).
- One public page that compares JAOS with HiGHS and SCIP, weak points
  included, and puts the exact proofs first, since few solvers have them.
- The first five minutes: install, a first model from Python and from the
  command line, and errors that say what to do.

Next: follow the README on a clean Linux and a clean Windows and write down
each place that stops. Verify with that same walk with no stop in it.

## 0. Readings to take first

J42. **Rivals the comparison lacks.** A dedicated QP solver on Maros-Meszaros,
where HiGHS solves 96 and Clp 119, and SCIP on CBLIB's 80 mixed-integer
instances, where JAOS has been read alone (`bench/measurements/02-533/`). The
conic reading got Clarabel and ECOS on 2026-12-17, and section 3 comes from
them (`bench/measurements/02-540/`, `02-555/`). Verify with a record in
`bench/compare/results/` and a row in the README's table.

## 1. Large MIPs

J45. **A node infeasible by rounding alone is pruned.** Of the 1,057 nodes
that four runs of `unitcal_7` prune as infeasible, HiGHS disagrees on four, and
the original model has no point inside any of them, by HiGHS and by SCIP
(`bench/measurements/02-572/`). The prune stays. The presolve and the cuts
still round, so another model could show one. Next, if a wrong answer ever
points here: prune only on a margin over the feasibility tolerance. Verify with
that node, and with `make miplib miplib2017`.

J36. **MIPLIB 2017's 240 benchmark instances at 300 s.** 63 close on one
thread (`bench/measurements/02-541/`, the 54 that `02-542/` changed read
again, and the solved ones read again up to `02-574/`), where
Mittelmann's table at the same time reads serial HiGHS 82 and SCIP 73. Those
two close 33 between them that JAOS leaves open, 8 inside a minute
(`02-542/compare.txt` less what `02-543/` to `02-574/` closed).
Read in three orders in `02-574/`, 57 of the 63 close in all and, with
`neos-3627168-kasai`, `h80x6320d`, `n2seq36q` and `triptim1`, 61 in two or more.
`neos-1171448` and `ns1116954` close only as their files are written.
The 33 as `02-542/` read them:

| JAOS ends with | of the 33 |
|---|---|
| an incumbent more than 1% off | 16 |
| the optimum, and no proof of it | 5 |
| an incumbent within 1% | 5 |
| no incumbent, in the tree | 5 |
| nothing past the root | 2 |

Next, the models another solver closes in under a minute:

- `roll3000`, which closes at 9.8e10 as its file is written and in one order of
  the five others inside 1.5e11 (`bench/measurements/02-573/`). Its root stops
  at 12,494 where SCIP's gives 12,572 and HiGHS's 12,619. Next: zero-half cuts
  over sums of many rows and strong Chvatal-Gomory cuts
  (`late-root-more-families`).
- `mzzv42z`, whose best point is 0.5% off, and `unitcal_7`, 0.3% off. On
  `unitcal_7` a sub-MIP spends its budget in its first relaxation
  (`submip-size-both-ways`).
- `ns1208400`, which has no point after 4,120 nodes. Its bound is 0 and its
  optimum 2, so the search for a point at the bound cannot help (the three
  `ns1208400` refusals). `fhnw-binpack4-4` has none because it is infeasible:
  only a proof closes it, and its bound stays at 0.
- The bound of `seymour1`, 0.2% off, which `02-572/` did not move
  (`seymour1-bound-02-572`), of `istanbul-no-cutoff`, 23% off, and of
  `timtab1`, 3% off, which hold the optimum or nearly. What the late root's cuts
  did not lift is in `02-570/`.

Of those another solver closes in one to five minutes, the nearest
(`bench/measurements/02-574/`):

- `neos-957323`, 2e-6 off with its bound the part that is missing. One run of the
  late root lifts it from -237.757862 to about -237.75706, of -237.756682. Next:
  run the late root again when the tree has not moved the bound since the last.
- `tr12-30`, 91 units off at 3e10. Next: cuts that read more than one product.
- `pg5_34`, 15 units off. Next: cuts over several of its rows at once
  (`pg5_34-network-mode`).
- `neos-3627168-kasai` closes in two orders of three. The third needs 9.7e10,
  about 430 s, and the first two are 261 and 284 s, so a slower machine loses it.

37 models never leave the root, 10 of them with the root LP unfinished. What
landed there, and what was refused, is in `02-501/` to `02-521/`; a cap on the
cut rounds' re-solves and a lower one on the jump lose points
(`root-cut-resolve-cap`, `feasibility-jump-lower-cap`,
`feasibility-jump-stall-stop`), so they wait for a faster LP (J8).

Verify a change on its own models at 300 s with 02-501's `pair.sh`, at most
three solves at once, and the row with 02-491's `run.sh` on all 240 and
02-541's `compare.py`: at least 73 solved, none lost, and no mismatch.

J7. **MIP: MIPLIB 2017, 12 of 30 at 1e10 work units, 29 with an
incumbent** (`bench/results/miplib2017.txt`); of those HiGHS and SCIP both
close in 20 s, JAOS leaves `neos-911970` open (`bench/compare/README.md`), which
now closes just past that, between 1.04e10 and 1.34e10 (`02-572/`).
Open, largest first:

- `markshare2` holds bound 0 at 1e10. `markshare_4_0`, of its family,
  closes under the dual proofs of `bench/measurements/02-500/`.
- `csched008` holds 175 against its
  optimum 173, with its bound at 171 after 2,697 nodes. Next for it: a
  bound that its nodes move (`02-466/`, `02-564/`).
- A point for the timetabling models: `ic97_potential` and
  `icir97_tension` end with none, and `timtab1`'s comes late. Their roots are
  now near the optimum (`bench/measurements/02-565/`). Next: a search that
  fixes one tension at a time and propagates the rest modulo the period.
- Open-pit mines (`bench/measurements/02-562/`): `newman1` is proved, and
  `zuck_small` and `kd`, with about 3M rows, end 10 minutes with no point,
  inside their first linear program. Next: a point before that program ends,
  from the precedences and the capacities alone, and a first program that
  ends. Verify with `read.sh` against the published gaps, 0.6% and 0.4%.
- `gen-ip002` holds its optimum at 1e10 with its bound at -4806.13, and
  closing it needs -4783.73. Node order and the reduced basis move the
  bound by under 5 (`bench/measurements/02-478/`, `02-500/`;
  `lattice-node-rounding` refused). Next: a relaxation that lifts the bound
  per node. Verify with `gen-ip002` closing inside 1e10.
- `assign1-5-8`: bound 200 at 1e10, optimum 212, and neither HiGHS nor
  SCIP closes it in 600 s. Its gap is the tree's: JAOS's bound gains 0.9 a
  doubling of the nodes and SCIP's 1.3 (`02-477/`, `02-480/`,
  `bench/measurements/02-483/`, `02-500/`; `gomory-equality-slacks`
  refused). Next: reliability branching's probes.
- MIPLIB 3: `l152lav` and `bell3a` trees are far larger than HiGHS's; the
  Gomory family is JAOS's weakest (`bench/measurements/02-351/`, `02-364/`).
- General integers with equality rows: of 02-394's 700 generated MILPs,
  JAOS stops at 2e9 work units on 34 that HiGHS proves, and at 5e8 it
  finds a point on 27 of them (`bench/measurements/02-394/`, `02-399/`,
  `02-406/`, `02-407/`, `02-422/`). The rows that block a first point
  carry continuous columns. Next: a heuristic whose first point satisfies
  such rows, read on those models and on MIPLIB.

Verify with `make miplib J=2`, `make miplib2017` and
`bench/measurements/02-328/m17sum.py`. Read the sum against 02-474's
spread: six readings of one code, with only the root's work moved,
span 10.85 to 11.88, so a change is judged instance by instance.

J32. **MIP: a library of primal heuristics, at least 50.** JAOS has 26:
- for linear MIPs:
  - node rounding, ZI rounding, lock rounding;
  - the search over the starts of a time-indexed schedule, the
    feasibility jump, the jump again under a row that holds the
    objective (`02-544/`), the exchanges between assignment rows, threshold
    accepting over the items of partitioning rows, the same priced by an
    LP over the columns that link rows, moves over the disjunctions of
    big-M rows;
  - the root dive, the feasibility pump, a RENS sub-MIP, a RINS sub-MIP,
    the RINS dive;
  - crossover over the pool, mutation of the incumbent and DINS;
  - local branching (on where the nodes are slow, `02-547/`), the dive from
    node 1000 with no incumbent, the search for a point at the bound
    (`02-571/`), and a sub-MIP that holds the few continuous columns most rows
    hang on (`02-573/`);
- for MIQPs: the relaxation rounded, and a halving dive;
- for the conic tree: rounding and a dive.

The LP, QP and conic solvers need none. SCIP ships about 50. Step 0 is a
scheduler that every heuristic plugs into: each has a detector of where it
applies and a share of the work, and the scheduler keeps the success of
each and picks the next by it, with a seeded rule, so the portfolio stays
deterministic. Two pieces are in: the root's dive and pump share its work
(`MIP_HEUR_ROOT`, `MIP_HEUR_FLOOR`, `bench/measurements/02-466/`), and
mutation and DINS share a slot by their incumbents per run
(`MIP_GH_REWARD`, `bench/measurements/02-488/`). Next: the same pick over
every tree heuristic, RINS among them, scored by work as well as runs,
which 02-490's dives would need. Then, by what each reaches on the open
instances:

- Generic, by family (Berthold's survey of MIP primal heuristics, 2006 and
  2014; Fischetti and Lodi, 2011):
  - rounding: shifting, seeded randomized rounding, shift-and-propagate
    (Berthold and Hendel). ZI rounding's own work is 0.25% of MIPLIB 3's,
    and the rest of what it costs is the path its units send the shares
    that read the tree's work (`bench/measurements/02-499/`). Next: shares
    that read the node relaxations' work alone, then a reading of what
    ZI's points are worth without the path;
  - diving: Farkas, conflict; five dives in the tree were refused
    (`tree-dives`, 02-490) until a dive costs less than its share or the
    scheduler gives the dives work only while they find points;
  - neighbourhoods: a zero-objective sub-MIP, RENS at nodes, variable
    neighbourhood search over local branching; proximity search was
    refused on its own budget (`proximity-search`, 02-467) until the
    scheduler can give it work only while it improves;
  - improvement: 2-opt, polishing by evolution over the pool (Rothberg);
    1-opt with the continuous columns held was refused (`one-opt`,
    02-468) until an LP over them follows the moves;
  - local search: tabu and weighted moves past one flip (lift and
    breakthrough moves), simulated annealing over the jump.
- For MIQP and the conic tree, which have two each: the jump, the pump,
  RINS and RENS carried to quadratic and conic rows.
- Made for a structure. 02-463's `census.py` sorts the open MIPLIB 2017
  instances into families, each with a heuristic in the literature for
  its shape. Five are in and took the 2017 gap sum from 13.36 to 10.85
  (`bench/measurements/02-463/`, `02-469/`, `02-470/`, `02-471/`,
  `02-472/`). The rest, largest first:
  - Partitioning rows with items whose continuous columns link rows:
    02-471's search prices each move by an LP, about 56,000 units on
    `glass4`, 18,000 of them the setup of each solve; `glass4` ends 0.25
    away and `graphdraw-domain` 0.10. Next: an LP that keeps its factors
    between moves, read on those two.
  - Big-M placement: 02-470's moves change one disjunction at a time.
    `supportcase26` ends 0.018 away against 0.011 before: a job there
    moves past several of the other chain's jobs at once, and a single
    flip between them closes a cycle. Next: a move that frees every
    disjunction of one object (a rectangle, a job) and solves them as a
    sub-MIP with the rest held, read on `glass4` and `supportcase26`.
  - Periodic timetables: the modulo network simplex (`ic97_potential` has
    no incumbent, `timtab1` is 0.68 away).
  - Scheduling with one start per job: on `csched007`'s total tardiness
    02-472's search stops at its first point, 407, and the RINS sub-MIP
    takes it to 397 at 1e10 (optimum 351). Next: a neighbourhood over the
    starts that frees the jobs of one time window and searches them again
    under the bound, read on `csched007`.
  - Fixed-charge networks: dynamic slope scaling, then closing and
    opening arcs (`tr12-30`).
  - Market split and general integer equality systems: lattice
    reformulations (`markshare2`, `gen-ip002`, `gen-ip054`, 02-394's 34
    models with no point).
  - Shapes the census marks, outside the open set: set covering by a
    Lagrangian greedy (Beasley; Caprara, Fischetti and Toth), knapsack
    systems by a core greedy (`mas74` 0.08 away), lot sizing by
    relax-and-fix and fix-and-optimize (`tr12-30`), bin packing by first
    fit decreasing, colouring by DSATUR, facility location by opening and
    closing sites.

Each one runs only where its detector finds its shape. Verify with the
primal side of `m17sum.py`, the first incumbent's node, `make miplib
J=2`, and 02-394's set for the general integer family.

## 2. Linear programs

J8. **Time per iteration and presolve.** JAOS takes 1.10x HiGHS's iterations
and 1.02x its time for each (`bench/compare/README.md`). Against Clp it is
level but for `stocfor3`, 2.5x, `pilot`, 2.0x, and `pilot87`, 1.7x. In
`stocfor3` the aggregator's second stage leaves 9605 rows where HiGHS leaves
8259, and takes it from 1.11 s to 0.48 s against HiGHS's 0.24 s. In the simplex the largest
item left is the dense FTRAN of the steepest-edge `tau` (14% of `stocfor3`'s
instructions); `tau` is dense there, so a density estimate of its own changes
nothing (`bench/measurements/02-423/`). In a MIP node, Curtis-Reid scaling of
the node LP is 22% of `bell5`'s instructions (`bench/measurements/02-353/`,
`02-354/`); the tree's LP scale carried to the node was refused
(`node-scale-from-parent`). Verify with `tools/icount.sh` and `make compare`
on a quiet machine; the gates byte-identical or re-based.

## 3. Cone programs

J43. **A conic iteration costs a little more than Clarabel's and ECOS's.** On
the CBLIB models both end, JAOS takes 1.27x and 1.03x their iterations, and
1.05x and 1.11x their time for each (`bench/compare/results/conic-cblib.txt`).
JAOS's answers are the closer ones and must stay so. The factor and its solves go by blocks of columns
since `bench/measurements/02-560/`, 0.79x the time. What is left: the solves,
about 8.5 for each system because of the refinement, and models whose factor is
too sparse for blocks (`chainsing-*`, `sched_*`). Next: solve the predictor's
and the corrector's right-hand sides together. Verify with `make cblib` and
`run-mip.sh -x cbf.gz` (`bench/compare/README.md`).

J44. **What the exponential cone lacks, and the power cone.** The exponential
cone takes continuous models (`bench/measurements/02-558/`). Missing: the
power cone, which Clarabel and Mosek take and the CBF reader refuses by name;
the exponential cone beside integer columns, where `src/conictree.c` needs its
tangents and its bounds; CBF's `EXP*`; and exact bounds. 13 of 11,200
generated programs with no solution end as a numerical error. Next: the cone
beside integers, since CBLIB has such models. Verify with small programs
against enumeration, and those models against Clarabel's bounds.

## 4. Quadratics and cones beside integers

J9. **The large QPs and MIQPs.** 7 of QPLIB's 8 largest convex QPs reach 1e11
work units, and QPLIB_9008's factor does not fit in memory even with nested
dissection (about 45 GB). Next: a solve that does not factor the whole system,
or one that uses the time steps' structure. 15 of 17 convex MIQPs and 37 of
CBLIB's 80 mixed-integer instances stop at the work limit, and `QPLIB_5543`
ends `numerical_error` at its root (`bench/measurements/02-415/`). QPLIB_3312,
a continuous QCQP, stops at 1e11 work units: its factor takes 7.5 times
nql90's operations at a similar size, because of its 12-entry rows; the disc
rows and dense nodes are ruled out (`bench/measurements/02-375/`). Next for
it: an ordering that beats minimum degree on that system, or a smaller system.

J13. **Cones and quadratic rows.** QPLIB's mixed-integer QCQPs, where all 14
stop at 1e11 work units and 9 have no incumbent (`bench/measurements/02-376/`,
`02-379/`). A bound point at the root and a backtracking dive were refused
(`conic-tree-bound-point`, `conic-dive-backtrack`). Next for them: a first
point that keeps a cardinality row such as QPLIB_10010's, and a dive that does
not cost a full solve per step.

## 5. Cores

J12. **Parallel.** A parallel simplex, and more from the rounds of nodes. The
round size cannot follow the thread count, because the answer must not depend
on the machine. In rounds the linear tree solves each node once, on one of N
copies of its relaxation kept for the tree, and takes the rest of each
node in round order (stage 1 of `bench/measurements/02-495/`): rounds of
8 read 1.026x MIPLIB 3's work on one thread and the same records at 1, 2,
4 and 12 threads. With the sub-MIPs beside the rounds and the node cuts on the
lanes eight threads read 2.13x and four 2.01x (`bench/measurements/02-568/`),
over 02-495's bars of 1.8x and 1.5x. By default a tree with dear nodes and a
bound that has risen turns to rounds of 4 on 4 threads: 1.65x on the four of
ten models it turns on, and 1.33x of the memory over the ten against a bar of
1.5x (`bench/measurements/02-570/`). Rounds on all ten would run 1.59x as fast
at 1.52x of the memory, and rounds of 8 on 8 threads take 2.20x, so memory is
what holds both back. Next: a
node's solve that takes its arrays from one block in place of 390
(`tree-one-arena`). What is left in order is the root, which no lane touches,
and the pump and dives.

## 6. Exact solving

J19. **Exact solving with no tolerances.** MIPLIB 3's 24 prove, and 27 of the
33 of MIPLIB 2017 that `02-541/` read, in 300 s; two checkers follow their
trees (`bench/measurements/02-539/`, `02-541/`, `02-552/`, `02-561/`). Four
stop at the limit with their point and no proof: `neos8` and `ns1116954`
before the exact tree has a bound, `cod105` at -18.3 against -12 and `neos5`
at 13.46 against 15. Two more stop in the floating-point tree, which used to
close them sooner: `neos859080` (`02-551/`) and `neos-860300`, 267 s. LPs
prove on all 94 of Netlib and QPs on the 137 convex ones of Maros-Meszaros's
138 (`02-526/`, `02-537/`, `02-538/`). Conic models get an exact bound on each
side, 26 of CBLIB's 29 (`02-538/`); the other three, `nql30`, `nql60` and
`nql90`, are held by coefficients of their files. Open: an exact tree for
models with cones or quadratic rows beside integer columns, and for an integer
QP the tangent of `x^2` scaled by the binary column that switches `x` on, which
linear cuts do not reach (`02-557/`, the portfolios). Verify with 02-525's
`tree.sh`, 02-539's `cutfuzz.py`, 02-556's `openfuzz.py` and
`tests/test_exactmip.c`.

## 7. Models that end with no answer

J27. **Walks that break at a cone's boundary, and optima no point
reaches. Parked on 2026-11-15 by the maintainer.** Quadratic rows and
cones with no interior are held (`bench/measurements/02-446/`,
`02-452/`). In 02-431's permutation reading 49 of 200,000 continuous
models and 13 of 198,391 mixed ones still end with an answer in one
order and `numerical_error` in the other, and 2 mixed ones at two optima
(`02-452/`). Of 02-452's 71 pairs, 19 have room in every piece
(`02-453/`): in 10 no point attains the optimum and the walk's direction
stops being finite; 9 are walks that break near the end, because a
cone's slack and dual both near its boundary, the NT scaling widens to
|w| ~ 1e5, and the slack direction, recovered through W², grows past
1e+150. 11 of the 41 pairs with a flat cone are left: a cone whose probe
fails because another piece has no interior, a walk that ends with no
answer, and two infeasible models. Next: the slack direction recovered
from the linearised primal rows, read on 02-453's 8 models, then on
every conic gate, since it moves every conic iterate. Verify with
02-452's `read.sh`.

## Parked

None of these moves a figure of the table. Each says what would reopen it.

J10. **The primal's five overruns and the crossover's seventeen**
(`bench/results/primal.txt`, `bench/results/barrier.txt`). Seven primal
remedies are refused; read `bench/refusals.txt` first. The crossover's were
fourteen before `02-550/`: the limit is ten times the dual's work, which the
aggregator lowered.

J11. **MIP switches that are off by measurement**: zero-half and lifted
cover cuts, local branching, restarts outside network
mode, bound propagation and probing. The last reading had none land
(`bench/measurements/02-361/`); propagation runs only in a tree with no
incumbent past node 1000 (`02-407/`). Each needs a form that pays on
MIPLIB 3 and the 2017 set.

J14. **The barrier, PDLP and the concurrent solve.** A rule for an LP to
choose the augmented system; a crossover cheaper than a crash; for PDLP, a set
too large to factor; for the concurrent solve, a set where the barrier wins.

J18. **The certified bound on suboptimality alone cannot separate a wrong
vertex from a right one.**
