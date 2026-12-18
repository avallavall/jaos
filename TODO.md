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
| 1 | MIPLIB 2017's 240 at 300 s, solved | 40 | HiGHS 82, SCIP 73 | 50 |
| 2 | Netlib LPs, time | 1 | HiGHS 0.65, Clp 0.76 | level with Clp |
| 3 | CBLIB's cone programs, time where all reach 1e-6 | 1 | Clarabel 0.54, ECOS 0.49 | level with both, 29 of 29 in 20 s |
| 4 | CBLIB's 80 with integers, closed at 3e9 work units | 33 | not read | 50 |
| 5 | tree on 8 threads, speedup over one | 1.5x | not read | 1.8x, on by default |

## 0. Readings to take first

J42. **Rivals the comparison lacks.** A dedicated QP solver on Maros-Meszaros,
where HiGHS solves 96 and Clp 119, and SCIP on CBLIB's 80 mixed-integer
instances, where JAOS has been read alone (`bench/measurements/02-533/`). The
conic reading got Clarabel and ECOS on 2026-12-17, and section 3 comes from
them (`bench/measurements/02-540/`). Verify with a record in
`bench/compare/results/` and a row in the README's table.

## 1. Large MIPs

J36. **MIPLIB 2017's 240 benchmark instances at 300 s.** 40 close on one
thread (`bench/measurements/02-541/`, the 54 that `02-542/` changed read
again, and the solved ones read again in `02-544/` to `02-546/`), where
Mittelmann's table at the same time reads serial HiGHS 82 and SCIP 73. Those
two close 57 between them that JAOS leaves open, 29 inside a minute
(`02-542/compare.txt` less the seven of `02-543/` to `02-546/`). The root is no longer what holds them; as
`02-542/` read the 64:

| JAOS ends with | of the 64 |
|---|---|
| an incumbent more than 1% off | 26 |
| the optimum, and no proof of it | 15 |
| an incumbent within 1% | 10 |
| no incumbent, in the tree | 8 |
| nothing past the root | 5 |

On 8 of them the bound is the optimum already and only a point is missing
(`02-541/bound.txt`). `ex9` and `ex10` close at their root since the MIP
presolve tries binaries at 1 and at 0 (`02-543/`), `neos-1122047` and
`neos-960392` since the root runs the jump again under a row that holds the
objective (`02-544/`), `neos-3402294-bobin` and `triptim1` since it takes
out columns of no cost that sit in one row (`02-545/`), `neos-827175` since
RINS runs every 10 nodes (`02-546/`). Left: `n2seq36q`, at 56200 against
52200. Its node LPs take 20,000 to 37,000 dual iterations with the root's
cuts, cold or warm (`02-546/`). Local branching at 5 flips finds 52200 at node
3, but the bound stays at 52000. With its 94 rows that repeat others kept, as
before `02-543/`, the first round of root cuts lifts the relaxation to
52199.99999999, the optimum on the objective's grid of 200, and without them
it stays at 52000 through six rounds (637 cuts against 657, 364 MIR against
376). The lift is the Gomory cuts' of that basis; a second basis lifts it
too, and with local branching at 20 flips the model closes in 170 s, but both
read worse on MIPLIB 3 and 2017 (`02-546/`, `gomory-second-basis`,
`mip-local-branching`). Next for it: a rule for when a degenerate root is
worth a second basis, then a point by local branching or RINS.

Next, the models another solver closes at its root or in seconds:

- A point and a proof for `n2seq36q`; HiGHS finds the point by a sub-MIP
  at its root and proves it in 698 nodes, under 0.1 s each.
- `neos-1171448`, which closed in 284 s and now takes 306: 189 rows the MIP
  presolve drops as redundant make each node's relaxation 1.65 times longer
  (`02-542/`). HiGHS and SCIP close it in under a minute.
- `neos-787933`, whose bound is 14 of 30 after 24 nodes, and SCIP closes it at
  its root.
- The bound of `nu25-pr12`, `neos17`, `neos-911970` and `mik-250-20-75-4`,
  which hold their optimum for 90,000 to 800,000 nodes.

37 models never leave the root, 10 of them with the root LP unfinished. What
landed there, and what was refused, is in `02-501/` to `02-521/`; a cap on the
cut rounds' re-solves and a lower one on the jump lose points
(`root-cut-resolve-cap`, `feasibility-jump-lower-cap`,
`feasibility-jump-stall-stop`), so they wait for a faster LP (J8).

Verify a change on its own models at 300 s with 02-501's `pair.sh`, at most
three solves at once, and the row with 02-491's `run.sh` on all 240 and
02-541's `compare.py`: at least 50 solved, none lost, and no mismatch.

J7. **MIP: MIPLIB 2017, 10 of 30 at 1e10 work units, 29 with an
incumbent** (`bench/results/miplib2017.txt`); in 20 s JAOS, HiGHS
and SCIP solve 8 each, and JAOS leaves open three that both close, `beasleyC3`,
`binkar10_1` and `neos-911970` (`bench/compare/README.md`). Open, largest
first:

- `markshare2` holds bound 0 at 1e10. `markshare_4_0`, of its family,
  closes under the dual proofs of `bench/measurements/02-500/`.
- `ic97_potential` has no incumbent. `csched008` holds 175 against its
  optimum 173, with its bound at 171 after 96 nodes. Next for it: the node
  cost, about 6e7 work units a node (`02-466/`).
- Weak roots on the timetabling models: `timtab1` 427178 against HiGHS's
  569441, `ic97_potential` 3868 against SCIP's 3896. Their cuts come from
  rows summed around cycles of the event graph; the simple form was
  refused (`cycle-cuts-two-potentials`). Next: a separation that aims at
  the cycle's rounding gap.
- `beasleyC3`: bound 742 and incumbent 830 at 1e10. HiGHS's presolve
  removes 597 of its 1750 rows against 161, but that is not what keeps it
  open (`bench/measurements/02-387/`). Next: the root bound and the
  incumbent.
- `gen-ip002` holds its optimum at 1e10 with its bound at -4806.13, and
  closing it needs -4783.73. Node order and the reduced basis move the
  bound by under 5 (`bench/measurements/02-478/`, `02-500/`;
  `lattice-node-rounding` refused). Next: a relaxation that lifts the bound
  per node. Verify with `gen-ip002` closing inside 1e10.
- `neos5` holds 15 against a bound of 14.29 at 1e10 since 02-508's root
  cut rounds; under 02-500's dual proofs it closed at 7.4e9. Next: orbital
  fixing's bounds written after the branching bound, as the proofs' are,
  read on the models with symmetries.
- `assign1-5-8`: bound 200 at 1e10, optimum 212, and neither HiGHS nor
  SCIP closes it in 600 s. Its gap is the tree's: JAOS's bound gains 0.9 a
  doubling of the nodes and SCIP's 1.3 (`02-477/`, `02-480/`,
  `bench/measurements/02-483/`, `02-500/`; `gomory-equality-slacks`
  refused). Next: reliability branching's probes.
- Strong branching's cap: cap 1 reads 13.36 on the 2017 gap sum against
  the default's 13.52 but takes `misc03` to 2.9x (`02-462/`). On
  `neos-911970` a JAOS node takes about 200 LP iterations against HiGHS's
  72. Next: what makes cap 1 cheaper on 2017 without growing `misc03`,
  read probe by probe.
- `binkar10_1` closes with MIR over each node's bounds
  (`bench/measurements/02-474/`). The same steps at the root reach SCIP's
  6710.3 but grow `gt2` and `p0201` (`mir-root-cmir-steps`). Next: the
  root's steps on the rows where they lift, read on `gt2` and `p0201`.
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

J32. **MIP: a library of primal heuristics, at least 50.** JAOS has 24:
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
  - local branching (off), and the dive from node 1000 with no
    incumbent;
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
    opening arcs (`beasleyC3` 0.10 away).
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

J8. **Time per iteration and presolve.** JAOS takes 1.16x HiGHS's iterations
and 1.34x its time for each. `stocfor3` is the worst, 6.2x HiGHS. Half of that
is presolve: HiGHS leaves 8259 rows, JAOS 13305. In the simplex the largest
item left is the dense FTRAN of the steepest-edge `tau` (14% of `stocfor3`'s
instructions); `tau` is dense there, so a density estimate of its own changes
nothing (`bench/measurements/02-423/`). In a MIP node, Curtis-Reid scaling of
the node LP is 22% of `bell5`'s instructions (`bench/measurements/02-353/`,
`02-354/`); the tree's LP scale carried to the node was refused
(`node-scale-from-parent`). Verify with `tools/icount.sh` and `make compare`
on a quiet machine; the gates byte-identical or re-based.

## 3. Cone programs

J43. **A conic iteration costs 1.6x Clarabel's and 2.0x ECOS's.** On the CBLIB
models both end, JAOS takes 1.26x and 1.02x their iterations, so the time is in
the iteration (`bench/compare/results/conic-cblib.txt`). `nql180` and `qssp180`
do not end in 20 s, and Clarabel ends both, to 1e-5 and 7e-5. JAOS's answers
are the closer ones, 27 within 1e-6 against 16 and 17, and must stay so.
02-375 put 61% of an iteration of `QPLIB_3312` in `jm_ldlt_numeric`. Next: the
same split on `nql90`, `nb` and `chainsing-50000-1`, which are three different
shapes, then the largest piece. Verify with `make cblib` and
`run-mip.sh -x cbf.gz` (`bench/compare/README.md`).

J44. **Exponential and power cones.** The reader refuses them by name
(`docs/format-support.md`, CBF), and Clarabel and Mosek take them.
`src/conic.c` scales by Nesterov and Todd, which needs a symmetric cone, so
these need another scaling and a third-order correction. Next: the method,
from the papers on interior point for non-symmetric cones, on the exponential
cone alone. Verify with geometric programs whose optimum is known in closed
form, against Clarabel, and with the checker extended to the cone and its
dual.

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

J12. **Parallel.** A parallel simplex; a round of nodes cheap enough to be
the default where a node takes a few pivots. The round size cannot follow
the thread count, because the answer must not depend on the machine.
Under `--tree-batch N` the linear tree solves each node once, on one of N
copies of its relaxation kept for the tree, and takes the rest of each
node in round order (stage 1 of `bench/measurements/02-495/`): rounds of
8 read 1.026x MIPLIB 3's work on one thread and the same records at 1, 2,
4 and 12 threads. Next: 02-495's `speedup.sh` on a quiet machine (load
under 1), for its item 8: at least 1.8x geometric at 8 threads, 1.5x at
4, peak RSS at most 1.5x batch 1; under a load of 5 it read 1.52x and
1.47x. Then stage 2: rounds of 8 by default where a tree's node
relaxations are expensive, by the rule in work units of 02-495's section
4, verified with its items 9 to 11.

## 6. Exact solving

J19. **Exact solving with no tolerances.** MIPLIB 3's 24 prove, and 26 of the
33 of MIPLIB 2017 that the floating-point tree closes in 300 s do in the same
time; two checkers follow their trees (`bench/measurements/02-539/`,
`02-541/`). The other seven stop at the limit with their point and no proof:
`neos8`, `ns1116954` and `qap10` before the exact tree has a bound, `cod105`
at -18.3 against -12, `neos5` at 13.46 against 15, and the two drayage
models, whose exact tree works on the rows the MIP presolve did not read and
holds 11714 against 103334 at its root (`02-542/`). Next for them: the exact
root of `qap10`, whose floating-point tree takes 22 s, and the MIP presolve's
reductions proved over the rationals for the exact tree. LPs
prove on all 94 of Netlib and QPs on the 137 convex ones of Maros-Meszaros's
138 (`02-526/`, `02-537/`, `02-538/`). Conic models get an exact bound on each
side, 26 of CBLIB's 29 (`02-538/`); the other three, `nql30`, `nql60` and
`nql90`, are held by coefficients of their files. Open: cuts for the exact
tree of an integer QP, which has none, and an exact tree for models with cones
or quadratic rows beside integer columns. An integer column with no bound on a
side can take the depth-first tree down it with no end, 19 of 3,000 random
models; next for those: a bound on how deep a dive goes before the other open
nodes get their turn, which the proof's depth-first order has to allow. Verify
with 02-525's `tree.sh`, 02-539's `cutfuzz.py` and `tests/test_exactmip.c`.

## 7. Models that end with no answer

J24. **QPs whose optimum lies far out.** 02-365's `netqp.py` circulations
carry cycles of arcs bounded only above, with curvatures down to 1e-11, so
their optimum can carry flows of 1e11 to 1e13. Twelve end `numerical_error`: 3
of seeds 1 to 400 and 8 of seeds 1001 to 1800 at 12 nodes, and 1 of seeds 1001
to 1200 at 40 nodes (`bench/measurements/02-484/`,
`bench/measurements/02-509/`).

- Seven stop on the growth stop: 288, 1411 and 1537 on a primal iterate
  past 1e10 of the data, and 110, 1163, 1514 and 1746 on a dual one while
  their rows are off by 1.6e-2 to 2.4.
- Seeds 127 and 1535 reach the iteration cap.
- On 1504, 1624 and 40-node 1076 both walks converge and no push or
  polish gives a point the checker passes (`02-417/`).

HiGHS cannot judge this family (`02-398/`). Refused: the refinement step
on every QP walk (`02-509/`) and a push proximal term that follows each
column's curvature (`push-reg-by-curvature`). The checker's ray test stays
as it is: on 2026-11-18 the maintainer chose to keep its contract and push
the solver instead. Next: a push solve that keeps the rows exact when its
weights span 1e-6 to 1e10, for the three that converge; then the seven on
the growth stop. Verify with `netqp_read.py` on the same seeds and
02-509's `read.sh`.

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

J10. **The primal's six overruns and the crossover's fourteen**
(`bench/results/primal.txt`, `bench/results/barrier.txt`). Seven primal
remedies are refused; read `bench/refusals.txt` first.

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
