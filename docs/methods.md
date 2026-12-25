# Methods

How JAOS does what `SPECS.md` lists, for the rows whose account takes more
than a line there. The sections follow `SPECS.md`, and each heading is a
row's name. The constants are in `tolerances.md` and the charges in
`work-units.md`. A folder written `02-487/` is `bench/measurements/02-487/`.

## 1. Problem classes

### Convex quadratic (QP)

`c'x + ½ x'Qx` with a full `Q` (`jaos_set_col_quadratic`,
`jaos_set_quadratic`), read and written in MPS, LP, QPLIB, OSiL and `.nl`;
convexity is checked by a quasi-definite LDL and an indefinite `Q` is
refused by name. Solved by the barrier; the push (`qp_push`) sets the active
variables on their bounds and solves the equality-constrained QP on the
rest, a push that does not settle is tried once more from the variables the
barrier reads at a bound; a point the checker refuses is polished on its
active set, then pushed once more with the duals' free shift taken out and a
pin freed in each row that its pinned columns break, then polished again
with the same freeing, then pushed once more from the barrier's last point,
pinning only the variables whose dual is 1000 times their slack, before it
is given up. A separable QP of up to `QP_DOUBLED_ROWS` rows that two walks
leave without an answer goes to principal pivoting in doubled precision
(`src/qppivot.c`): every column starts free, each round solves the rows with
the pinned ones at their bounds, and the wrong ones change side, one at a time
once changing them together stops helping. Its point counts only if the
checker passes it (`bench/measurements/02-554/`). A stalled walk whose rows only the regularisation can move
lifts a column off the bound that closes them; a growing dual over rows
within 1e-2 is not read as divergence; a second leg that stops short within
1e-8 keeps its last point. A QP the barrier cannot finish goes to the conic
interior point. An unbounded QP ends `UNBOUNDED` with a ray the checker
confirms. Every answer is put to the checker before it is called optimal; a
settled push is held to its primal test, whose rows are judged no tighter
than their sums' rounding (`bench/measurements/02-248/`, `02-318/`,
`02-365/`, `02-366/`, `02-367/`, `02-384/`, `02-391/`, `02-392/`, `02-400/`,
`02-413/`, `02-416/`, `02-484/`).

### Quadratically constrained, second-order cone

Cones over columns (`jaos_add_cone`, quadratic and rotated) and convex
quadratic rows with one finite side (`jaos_set_row_quadratic`); MPS
`QCMATRIX`/`QSECTION`/`CSECTION`, LP, QPLIB, OSiL, CBF and `.nl` read and
write them where the format can, and `.nl` also reads the bodies a cone
holds (`02-487/`). Solved by the conic interior point (`src/conic.c`): the
homogeneous self-dual embedding with Nesterov-Todd scaling, then a Newton
finish on the active constraints, run again with its active rows regularised
less when the checker refuses its point (`02-458/`), and a settle of a
refused optimum on its active rows. A QCQP that the checker still refuses,
or whose walk ends with no answer once the feasibility walk has a point, is
finished by quadratic programs on its rows' linearisation. A refused optimum
with a quadratic row whose smallest value over the rest of the model is its
side, or with a cone whose points over the rest of the model all lie on one
ray or at its tip, is solved again with that row or cone held there, and
published with NaN duals, since none exist; `jaos_has_duals` says so
(`02-446/`, `02-452/`). Infeasibility and unboundedness are published only
with a certificate or ray the checker confirms; a refused certificate is
searched again, and then sought by a conic program over its multipliers.
Integer columns, SOS sets, semi-continuous columns and indicator rows beside
cones go through the conic branch and bound (`src/conictree.c`), which reads
the model in one sign: it mirrors every column but a cone's head, a
semi-continuous column and an indicator's column by the MIP presolve's rule,
and negates a row that reads as a lower side (`02-451/`, `02-455/`). An open
node keeps one pair of bounds for each column its branches fixed
(`02-456/`). `make cblib` reads CBLIB's 29 continuous instances
(`bench/measurements/02-253/`, `02-254/`, `02-273/`, `02-319/`, `02-372/`,
`02-373/`, `02-376/`).

### Exponential cone

`u >= v exp(w / v)` with `v > 0`, and its limit points, over continuous
columns (`src/expcone.c`, `bench/measurements/02-558/`). The cone is not
symmetric, so the Nesterov-Todd scaling does not exist for it. The walk
scales it with a matrix that takes both the point to its dual and the
barrier's gradient at one to the gradient at the other, a BFGS update as in
Tunçel and in Dahl and Andersen, and near the central path with the dual
barrier's own Hessian. The corrector adds the barrier's third-order term. The
step shortens until the point stays inside the cone and near the path.

The Newton finish puts a cone that binds on its surface, written as
`w - v ln(u / v) = 0` when `w` is above 0 and as `v exp(w / v) - u = 0` when
it is not: the first form alone loses the terms of a geometric program that
go to zero. A cone may also rest on its flat face, `v = 0`, or at its tip.
The checker measures the distance to the cone and to its dual. An infeasible
or unbounded answer needs a certificate or a ray the checker takes, which is
closed onto the dual cone first and, when it is refused, sought by a program
of its own. A model that improves only along a curve has no ray and ends as a
numerical error.

`exp` and `ln` are the solver's own, since libm's differ between machines.

The order of the factor puts the nodes with very many neighbours last
(`CHOL_DENSE`), and the degree of the others still counts them.

From `LDLT_MIN` entries the quasi-definite factor goes by blocks of columns
(`02-560/`). Columns whose entries below them are the same, or nearly
(`LDLT_RELAX`), make one block of up to `LDLT_BLOCK`. A block takes the
updates of the earlier ones four columns at a time, and both triangular
solves read it eight columns at a time over a gathered vector. A block of few
entries (`LDLT_SMALL`) is solved column by column. The blocks keep the place
the minimum degree gave them, so columns of equal length stay together. The
order of every sum is fixed in the code, so the bits do not depend on the
width of the processor's vectors.

## 2. LP algorithms

### Dual simplex

Steepest-edge pricing (dual Devex once a weight drifts outside the MIP tree,
and from the first iteration in a node solve below the tree's root), Harris
two-pass ratio test with bound flipping, phase 1 by artificial bounds, a
cost perturbation on the first stall, and in the MIP root's LP and its cut
rounds' re-solves once 200 dual steps in a row are degenerate (`02-510/`),
and Bland's rule after. Under the MIP root, a tree that has an incumbent and
whose relaxations average 30 iterations or more perturbs after 50 such steps
(`02-564/`, `02-567/`). A solve whose
perturbation stalls restarts once without it, and a numerical error on the aggregated model is solved again
without the aggregator (`bench/measurements/02-278/`, `02-280/`, `02-479/`).

The loops that go through every column or every row (the ratio test, the
update of the duals and of the weights, the search for violated rows) are in
`src/vec.c`, each in a plain form and one of four doubles at a time. The
second runs where the processor has AVX2 and the system is not Windows. Both
do the same operations on each element and give the same bits. A BTRAN whose
recent solves reached more than `BTRAN_FULL` of the basis goes through every
slot and skips the search for the ones it needs (`02-559/`).

### Barrier (interior point)

Mehrotra's predictor-corrector with bounds (`src/barrier.c`), the normal
equations or the augmented system factored by the deterministic sparse
Cholesky and quasi-definite LDL of `src/chol.c` (minimum degree, or nested
dissection when it costs fewer operations); dense columns handled by a
Sherman-Morrison-Woodbury correction, and in the augmented system the rows and
columns with the most entries ordered last (`CHOL_DENSE`). `--algorithm barrier`. Infeasible and
unbounded models get their verdict from the dual simplex
(`bench/results/barrier.txt`, `barrier-infeas.txt`,
`bench/measurements/02-344/`).

The conic branch and bound hands over to a linear one. After
`CT_OUTER_AFTER` nodes every cone and quadratic row becomes a set of tangent
rows, first at the relaxation's answer, where they give the same bound, and
the linear tree of `src/mip.c` goes on with its cuts and its warm starts
(`bench/measurements/02-533/`). Where one of its points leaves a cone, the
tangent there is added. A whole-valued point is not trusted: its integer
columns are fixed, the conic interior point solves what is left, and that
answer is the incumbent, with its own tangents added. A cone of many columns
is split into cones of three with one new column each, `x_i^2 <= y_i t` and
`sum y_i <= t`, and a row of squares likewise; the tangents of the pieces
close a wide cone far sooner than its own. The linear tree first gets a trial
of `CT_OUTER_TRY` times the work so far, and keeps going only if it closes
`CT_OUTER_GAIN` of the gap; otherwise the conic tree takes up where it was.
The published answer always comes from a conic solve.

A quadratic row over more than `CONIC_QC_SPLIT` columns is split before the
walk where its matrix falls apart, each group of columns under a row and a
bound of its own, or through the matrix's sparse factor when it does not
(`bench/measurements/02-534/`).

PDLP can keep its point (`jaos_set_crossover`, `bench/measurements/02-532/`).
Once it reaches `PDLP_TOL` it polishes: with no objective it walks from the
point to one that keeps every row, and with no bounds from the prices to ones
that keep every reduced cost, which takes far fewer steps than the model
itself (Applegate et al.). It first guesses which bounds hold and walks on
those alone; when both walks end there, the answer meets every condition of an
optimum. When they do not, it polishes without the guess and takes the pair if
its gap is under `PDLP_POLISH_GAP`. Failing that, the method goes on to a
tenth of its tolerance and tries again.

## 3. Preparing and handling the model

### Presolve

Empty rows and columns, singleton rows, cost-0 singleton columns, fixed
columns, forcing and redundant rows, implied free column singletons, and the
aggregator, which substitutes an implied free column out of an equality of
two or three entries (`src/aggregate.c`, `bench/measurements/02-285/`). A
second stage does the same with equalities of any length, where any of the
column's rows may prove it implied free, and stays only if it removes
`AGG_WIDE_SHARE` of the rows. Each entry carries the size of the terms that
made it, so what is left of a cancellation is dropped as zero
(`bench/measurements/02-550/`).
Once those settle, the column passes run (`bench/measurements/02-529/`):

- A row is dropped when the bounds its other rows imply on its columns keep it
  inside its sides. The implied bounds serve for this and never reach the
  simplex.
- A column goes to one of its bounds when no price of the rows can make it
  leave it. The signs of the prices come from the rows' sides, which alone is
  dual fixing, and tighter bounds come from the other columns whose reduced
  cost has one sign. A bound a row implies can be lifted from one of those
  columns to give it that sign.
- Of two columns that are multiples of each other, one goes to a bound when
  the other can take its place. With equal costs and no such bound the two
  merge into one, which postsolve splits back with at most one of them basic.

They stay only if they remove `PRESOLVE_COLUMN_SHARE` of the rows and columns
left; otherwise the model comes back as it was before them. It comes back too
when they leave a row nothing can meet, so that the simplex finds the model
infeasible with a basis and a certificate. At a node of the tree they do not
run. Nor do they, or the aggregator's second stage, when a simplex starts from
a basis on the model, where a re-solve of a few pivots would pay more for them
than for itself (`bench/measurements/02-569/`).

Presolve answers infeasible on its own and never unbounded; a verdict whose
certificate the checker refuses is solved again without presolve
(`bench/measurements/02-409/`). The aggregator runs on continuous LPs only.

## 4. Mixed-integer machinery

### Branch and bound

Best estimate first with the best bound every fifth pick, each node warm
from its parent's basis on one private copy of the model. Stops at the gap
`mip_gap`, absolute or relative (`jaos_set_mip_gap_rule`). Rounds a bound up
to the objective's step when every cost sits on one, a continuous column
counting when its rows hold it as a difference with whole data; below the
root a node's dual simplex stops once its bound closes the node
(`bench/measurements/02-475/`). Orbital branching widens the zero side of a
branch to the branching column's orbit under the permutations that keep the
node's fixings. It reads the generators the root's search found and, when
nine tenths of the integer columns are in orbits, their conjugates too, since
a fixing can break every generator and leave a symmetry standing (`02-564/`).
On such a model many columns share one branching score, and the one in more rows
wins; elsewhere the first in the file does (`02-572/`). The root's search is
capped; when it runs out it runs again before the first branch, and a third
time, for up to five times the work spent, when what it found already moves half
of the integer columns.
When such a model's first relaxation also takes 1e7 work units or more, each
node passes its bounds four times through the rows before its relaxation, which
closes it or fixes more columns, and the sub-MIPs do the same: a branch there
fixes a whole orbit, and the rows carry that to the rest (`02-573/`). Other
linear trees do so only from node 1000 with no incumbent.
A failed node relaxation is set aside with its bound. An unbounded relaxation ends `UNBOUNDED` only when an integer
point exists, with SOS sets and indicator rows split first
(`bench/measurements/02-326/`, `02-328/`, `02-352/`).

### Gomory, knapsack cover and MIR cuts

Gomory cuts at the root and to depth 3, reading as integer the continuous
columns the objective step finds whole at an optimum, and the slack of a row
those columns leave all integer (`bench/measurements/02-480/`), and on such
a model the root's rounds going past the first while they lift the bound and
their cuts stay under ten times the model's nonzeros
(`bench/measurements/02-483/`); knapsack covers and MIR at the root, the MIR
rounds going on while they lift the bound; MIR over each node's bounds at
every depth on the all-integer rows, with complementation and divisor
halving, while it lifts a quarter of the branching gain
(`bench/measurements/02-474/`); the same steps over every row and cut of the
root on a copy of its relaxation, kept only when they lift the bound by a
tenth of what the cuts before them did (`bench/measurements/02-551/`);
aggregated MIR with Marchand and Wolsey's
bound flips on rows with a continuous column; a network mode with c-MIR,
variable-bound substitution and a cut pool for fixed-charge networks, with
cuts over sets of its nodes (below); cuts over the cycles of a periodic
timetable (below); hull
cuts on short all-integer rows (`--hull-rounds`). Slack cuts are dropped
(`bench/measurements/02-328/`, `02-341/`, `02-342/`, `02-347/`, `02-356/`,
`02-357/`).

### The late root

Outside network mode the root stops its cuts early, because on most models a
branch is cheaper than another round. Where the tree then grows, the root is
opened again (`late_root_cuts` in `src/mip.c`, `bench/measurements/02-570/`).
The tree keeps a copy of the root's relaxation. Once it has spent as much work
as the extra rounds may cost, the copy takes them: each round separates
Gomory, cover, MIR and aggregated MIR cuts and MIR cuts of the tableau's rows,
keeps the deepest that are not near parallel, drops the slack ones to a pool
and brings back those the point violates. A tableau row of a fractional integer
column gives one multiplier per row of the relaxation. Those rows, added up
again from their own coefficients, go to the c-MIR rounding with the variable
bounds and several divisors, once with each sign, and the slacks that stay in
the cut are written back in the columns (`tableau_mir_round`; Marchand and
Wolsey, 2001). The rounds end when they stop lifting the bound, or when at their
pace they would not reach the tree's.

If the new root's bound is at least the tree's, every open node is dropped and
the tree starts again from the new root, with its incumbent, pseudocosts and
conflicts. If not, the copy goes and the tree is the one it would have been.
Waiting until the tree has paid the same price bounds the loss to that price.
Its solves perturb their costs once 50 steps leave the objective still, as the
nodes' do. At the new root a dive that propagates its roundings looks for the
point (see
"RINS, local branching, other improvement heuristics" below).
`--cut-rounds 0` or `--mir-rounds 0` turns it off.

### The pool of cuts at the nodes

From its hundredth node on, once it has spent what a late root waits for, the
tree of a model whose rows join integer and continuous columns keeps a pool of cuts that hold everywhere in it (`node_pool`
in `src/mip.c`, `bench/measurements/02-572/`). At each node the pool's cuts that
the point violates come back into the relaxation, the deepest 50, and the node
is solved again. When none is violated and the depth is a multiple of five, the
node looks for new ones: c-MIR over each row, over rows added up through their
continuous columns, and over the tableau's rows, as the late root does. They are
separated at the node's point but over the root's bounds, and only from rows
that hold in the whole tree, so what one node finds serves every other. A
Gomory cut or a MIR cut over a node's own bounds never enters such a sum.

A cut that no node violates for 80 nodes is no longer read. The search may take
a quarter of the rest of the tree's work. After 50 searches the pool stops for
good if it lifts the bound, per unit of work, by less than a fifth of what
branching does, or by less than branching when a search finds under two cuts. The cuts of a late root that did not pay join the pool. Sub-MIPs
have none, and `--no-node-mir` turns it off with the other MIR cuts of the
nodes.

### Cuts over the nodes of a network

In network mode the root also reads the rows as a network (`src/netcut.c`,
`bench/measurements/02-563/`). A node is a row of continuous columns alone
whose coefficients all have one size. The rows' signs are set so that a flow
enters one node and leaves another, and the needs are those of each row once
the columns stand at their lower bounds. Every round, for each node with a
need, a maximum flow runs to it over arcs as wide as their binaries' present
values allow, by augmenting paths found in index order. When less than the
need arrives, two sets of nodes hold the shortage: the nodes that still reach
the short one, and those no source reaches. Each arc has a little extra width,
`CUTSET_CREEP`, so that among equal cuts the one with fewer arcs is found.

The rows of a set, added up, go to the same c-MIR rounding as any other
aggregation, which writes the cut and answers for its validity. On a Steiner
tree problem written with flows it writes "some arc into the set is open".
Both orientations of the network are read, so sources that must send out give
cuts too. After Koch and Martin (1998), who separate these cuts on the
problem's directed form.

### Cuts along a chain of periods

A lot-sizing model ties its periods by stock: a node of the network whose stock
arc goes to the next period's node, and so on. Along such a chain the cutset of
one node says little, because stock can come from any period before. For each
chain the root and the node pool separate the path inequalities of Van Roy and
Wolsey (1987), which on one item are the (l,S) inequalities of Barany, Van Roy
and Wolsey (1984). The needs of periods k to l are met by the stock that enters
k and by the arcs that enter at each period t from outside the chain. An arc
that enters at t can serve at most the needs of t to l, so its flow counts as
itself or as that much times its binary, whichever is less at the point. From
each node the walk goes back along the arc that brings the most stock, and the
length that is violated most, relative to the cut's norm, is kept (`path_walk`
in `src/netcut.c`, `bench/measurements/02-574/`). They are separated only where
the network has stock, that is, an arc between two of its nodes that no binary
opens, or where a longer row bounds an arc (the next section). Where every arc
hangs on a binary of its own they only slow the nodes down.

### Variable bounds of a longer row

A row of continuous columns under one binary, `x1 + x2 + ... <= u y`, bounds
each of its columns by `u y` when the others cannot go below zero. Such an
implied variable bound counts like a two-entry row to decide network mode. In
that mode, and only where some bound is implied, the c-MIR rounding takes the
tightest one at the point it cuts (`cmir_pick`), the ones the point violates are
cuts themselves (`vub_round`), and the root takes up to `MIP_GOMORY_MORE` rounds
of Gomory cuts (`bench/measurements/02-574/`).

### Cuts over the cycles of a periodic timetable

A timetable that repeats every T minutes has rows of the kind
`l <= x[b] - x[a] + T p <= u`, with `p` an integer. `src/percut.c` looks for
that shape: the period is the smallest integer coefficient most rows agree on,
once the continuous columns' common coefficient is divided out, and the cuts
run when half the rows or more fit it and most of their activities range over
less than one period (`bench/measurements/02-565/`).

Take a sum of such rows, with whole multipliers, in which every term is a
tension: a bounded column or a row's activity. The integer columns add a
multiple of T, so the sum is known modulo T. Measure each tension from one of
its bounds, as `d >= 0`. Then the sum of `g d` is `r` modulo T for a known `r`
between 0 and T, and

    sum over g > 0 of g d / r  +  sum over g < 0 of |g| d / (T - r)  >=  1

holds at every timetable: the sum of `g d` is either `r` or more, or `r - T`
or less. This is the change-cycle inequality of Odijk (1996) and Nachtigall
(1998), and a mixed-integer rounding of the sum.

When every row joins at most two continuous columns of opposite signs, the
sums start from the cycles that each arc closes over a spanning tree, taken
with the arcs nearest their bounds first. Otherwise they start from the rows.
Each start then adds the sum, up to eight, that leaves the point most
violated, and last tries each tension from its other bound. The root runs up
to 60 rounds and ends when ten of them lift the bound by less than 1e-3.
Nodes to depth 15 look for them as well when the root's rounds paid. Slack
cuts leave the relaxation and come back as in network mode.

### RINS, local branching, other improvement heuristics

RINS and RENS as sub-MIPs at the root and every 10 nodes under 10% of the
tree's work, where a RINS that searched all it had and found nothing better
frees half as many columns again the next time, taken along the rows from the
free ones, and one that stops at a limit goes back a step
(`bench/measurements/02-572/`), lock rounding, a
search over the starts of a time-indexed schedule where every free binary is
a job's start on a chain of profile rows, whose last row may hold two sides
in place of its last column (`bench/measurements/02-472/`, `02-545/`), a
feasibility jump at a root with no incumbent, and at each node until there is
one, from that node's relaxation and under 10% of the tree's work
(`bench/measurements/02-571/`), and when the jump at the root found the
root's first point and the root's other heuristics have run with an
incumbent above the bound, the jump again on the model with a row that holds
the objective at the bound, rounded to the objective's grid, and when that
finds nothing, halfway to the incumbent
(`bench/measurements/02-544/`), a search for a point at the bound once the late
root is settled (`bench/measurements/02-571/`), then exchanges between
assignment rows where most binaries sit in two partitioning rows
(`bench/measurements/02-463/`), threshold accepting over the items of
partitioning rows where every free binary is one and every continuous column
sits in one row (`bench/measurements/02-469/`), the same search priced by an
LP over the columns where they link rows (`bench/measurements/02-471/`),
moves over the disjunctions of big-M rows where every free binary switches
one, at the root and in the tree under 30% of its work
(`bench/measurements/02-470/`), and a dive once 1000 nodes pass with no
incumbent; a dive that propagates its roundings, at the late root and every
100 nodes under 5% of the tree's work: it fixes the binaries the relaxation
has at 1, moves a tenth of the fractional integer columns up, nearest first,
follows each move through the rows' bounds before the next one, takes the
other side when a move leaves a row out of reach, and then solves the
relaxation again (`bench/measurements/02-570/`); crossover over the pool's
three best points, and mutation of the
incumbent or DINS picked by their incumbents per run, as sub-MIPs in the
tree under 5% of its work each (`bench/measurements/02-488/`); local
branching behind `--local-branching`, off by measurement
(`bench/measurements/02-325/`, `02-328/`, `02-329/`, `02-355/`), and at 10
flips around each new incumbent once the node relaxations take four times
the iterations of the root's first relaxation and of the relaxation's rows,
where a node costs more than a solve from nothing
(`bench/measurements/02-547/`).

Some models hang on a few continuous columns: once those have a value the rest
of the model falls into place. The sub-MIP that holds them (`hold_for_point` in
`src/mip.c`, `bench/measurements/02-573/`) looks for continuous columns with no
cost that sit in at least 5% of the rows each, and runs when they are at most 1%
of all the columns. At each node, under 10% of the tree's work, it fixes them at
the node's relaxation and solves what is left, which the MIP presolve mostly
does alone. After 500 runs with no incumbent it stops.

The search for a point at the bound (`aim_for_point` in `src/mip.c`) runs when
every point's objective lies on a grid and the tree's bound, rounded up to it,
is below the incumbent. Any point there is an optimum. It solves the model with
one more row, the objective at most that value, as a tree of its own that stops
at its first point. The reduced costs of the late root, or of the root without
one, say how far each integer column may move before the objective passes the
value, and that narrows most columns to one value: the MIP presolve of the
smaller model then does the rest. It keeps to 5% of the tree's work. It runs
again when the bound reaches a new value, or at the same value once it may spend
twice what it spent, and not after it proves that there is no point.

### MIP presolve: probing, clique table, coefficient tightening

Coefficient tightening with implied bounds and a parity step mod 2
(`--tighten`); a clique table with fixing by conflict at each node; the MIP
presolve (`src/mip.c`, `--mip-presolve`, `02-447/`, `02-454/`, `02-455/`,
`02-530/`); probing behind `--probing`, off
(`bench/measurements/02-325/`, `02-328/`, `02-331/`, `02-337/`).

The MIP presolve mirrors each column into one sign and then, until nothing
changes:

- a row of one column becomes its bound, rounded inward for an integer column;
- a row its bounds already keep is dropped, and one they can only just meet
  fixes its columns;
- a column of no cost that sits in one row leaves, and its bounds move to the
  row's sides, one such column per row and pass: a continuous one, or an
  integer one with coefficient ±1 in a row of integer columns with whole
  coefficients and sides, whose value is then whole; its value comes back
  from the rest of the row (`02-545/`). One with a cost leaves too when it is
  free on both sides and its row is an equality: its cost moves onto the row's
  other columns (`02-574/`). It stays where every other column is a binary, as
  its row is then a knapsack of the objective that the cuts read;
- an integer column whose cost pushes it one way, and that no row stops, ends
  where its most demanding row needs no more, with the row's other columns at
  their worst bounds. A continuous column with no bound takes the one its own
  rows give it. A file with no bounds on its counts of units gets them back
  this way, and the counts that end at 1 become binaries (`mp_ends`,
  `02-574/`);
- an integer column with room for less than one unit in a row is fixed, and
  fixed and empty columns leave;
- a row is read again knowing which of its binaries another row lets only one
  of be 1. Its least and most values are then closer, so it fixes more and is
  dropped sooner, and a coefficient beside a binary that excludes its own is
  lowered to what a one-sided row still needs of it (`02-542/`). The
  coefficient of any other binary in a one-sided row is lowered too, with the
  side, until the row can just be met with it at 0 (`02-571/`);
- two rows with the same entries, or with the same entries and the other sign,
  whose sides meet in one value become one equality (`02-571/`);
- an equality of two columns takes one out: a continuous one whatever the
  other is, or an integer one when the other gives whole values;
- a column whose cost and rows all push one way goes to that bound;
- when a row at one side of a binary holds its other columns at one end, and at
  the other side lets them all reach the other end, each of them that its cost
  and its other rows push that way leaves as a multiple of the binary
  (`02-551/`). An equality that holds them at one end for each side of the
  binary needs no push (`02-571/`);
- of two columns with the same entries, the dearer goes to its lower bound
  when the other can always take its place: it has no upper bound, or both are
  binary and a row lets only one be 1;
- rows with sides of 0 that hold two or more continuous columns against one
  integer column each, and differ only in which one, become one row that holds
  the sum of the continuous columns against the sum of the integer ones. It is what several
  centres of one size and one cost list are: how much they send counts, and not
  from which. The columns' upper bounds must follow from other rows or from
  their own. A point of the merged model gives each centre the share of the sum
  that its integer column has of theirs, which meets every row again, so
  neither the relaxation nor the optimum moves (`02-573/`). A row with one
  continuous column is a variable bound that the cuts read, and stays. Off when
  more than one point is asked for.

Once the steps above and the tries below change nothing, an integer column
with coefficient ±1 in an equality of 3 to 20 integer columns with whole
coefficients is written as the rest of that row in its other rows and in the
cost, when that adds at most 20 entries. It is then a column of no cost in one
row, and leaves as such. A row that says exactly one of its binaries is 1 gives
none away when it has more than 4, since the tree and its searches read it as a
clique. Before the tries this would leave them less to fix: `piperout-08` lost
its bound that way (`02-571/`).

A row that lets only one of its binaries be 1 says that every two of them
exclude each other. Once that changes nothing either, each such row, the
longest first, takes in every other binary that other rows exclude from all of
its own, the one with the most exclusions first, and the rows it then holds
whole are dropped. In a row where exactly one must be 1, the binaries that
would join are 0. The relaxation is then tighter and has fewer rows. When no
row was dropped and no column fixed, the rows go back to what they were
(`02-571/`; after Achterberg and others, 2020).

When a pass changes nothing, it tries each binary at 1 and at 0. It follows
the bounds a side forces on the integer columns row by row, and when a row is
left no value the binary goes to the other side and its own consequences are
kept. The binaries in the fewest rows go first. It stops after 50 times the
model's size in work with no binary fixed, or 10,000 times in all, and runs
at most 10 times (`02-543/`).

When neither side is ruled out, a bound that both sides leave a column holds
whatever the binary is, and the column keeps it. Where a row mixes binaries
with other columns, the tries follow the bounds of the continuous ones too.
Such a bound matters by the coefficients it lets the rows lower. If after the
first round each has not lowered three, the presolve starts again without them
(`02-572/`; after Savelsbergh, 1994).

Then it adds rows. A binary at 1 can force a bound on a continuous column, as
a visit forces a start time. When the lower bounds that some binaries force
lie above the upper bounds that others force, and each group already excludes
itself, at most one of them all is 1. Each largest set of that kind becomes a
row, at most as many as the model has (`02-542/`).

The reductions by cost and by twins keep one optimum and drop others, so they
rest with a solution pool, and they leave a starting point where it is. With a
quadratic objective, SOS sets, indicator rows or semi-continuous columns only
the mirroring runs, and under callbacks only the mirroring and the equalities
that make two continuous columns equal.

After a restart of the root the same reductions run again on the model with
its new bounds, and the cuts of the first root are rewritten for the columns
that stay.

### Open nodes

A node that waits keeps its own bounds and points to a block it shares with
its sibling. The block holds the bounds the parent added to its own parent's
list, a pointer to the parent's block for the rest, the cuts, and the basis
at two bits a status. Taking the node walks the blocks to the root and writes
the list out in full, so only the node at work carries it. The basis and the
cuts of a block go once both siblings are taken; the bounds stay while a
descendant waits (`bench/measurements/02-542/`).

### Deterministic parallel tree search

Both trees can take their open nodes in rounds (`--tree-batch N`), the
answers taken in the round's order, so the tree and its work are the same at
any thread count. The conic tree solves each node on its own copy; the
linear tree keeps one copy of its relaxation per place in a round and solves
each node once there, with its fixings, the dual proofs as the round found
them, propagation and the round's cutoff, finds the node's Gomory and MIR
cuts and solves again with them, then takes the rest of the node in order on
that copy; the cuts join the pool in the round's order; conflicts and callback
rows reach the later places through a log, and new dual proofs join the pool
in order. The sub-MIPs a
round's nodes start (RINS, crossover, mutation, DINS) run beside the next
rounds, on whichever thread is free, and the tree reads each one's answer two
rounds later, whether or not it is ready sooner. That fixed distance is what
keeps the tree the same at any thread count
(`bench/measurements/02-264/`, `02-495/`, `02-566/`, `02-568/`).

With no `--tree-batch` a linear tree starts one node at a time and turns to
rounds of 4 for good once its node relaxations have shown what they cost: 20
nodes past the root, 5e7 work units in all and 1e5 a node. Its bound must also
have risen past the root's: where the root's bound is already the optimum what
closes the tree is a point, and solving nodes side by side proves nothing. The
rule reads work and never the clock or the thread count, so every machine turns
at the same node. Where a node takes a few pivots it never turns. A tree under the rule
runs on at most 4 threads from its first probe, because each thread more costs
memory and, past one per place in a round, little speed
(`bench/measurements/02-570/`). A conic tree, a quadratic objective, a sub-MIP
and a model of more than 5 million nonzeros, columns and rows stay at one.

## 6. Correctness and verification

### Feasibility relaxation

`jaos_feasrelax` and the CLI's `relax`, over the rows, the columns or both,
carrying SOS sets, semi-continuous marks and indicator rows. Over the
columns a freed integer column is held in a box that grows, under caps; when
the caps stop the search, a Hermite normal form over the equality rows, the
gcd of one ranged row over integer columns, or an integer Fourier-Motzkin
elimination over the rows together with the Omega test's dark shadows and
splinters, may prove that no box holds a point
(`bench/measurements/02-230/`, `02-297/`, `02-362/`, `02-369/`, `02-486/`).

### Exact solving with no tolerances

LPs: `jaos_set_exact`, the option `exact`, `jaos solve --exact`. The
floating-point answer is proved over the rationals and repaired by exact
pivots where the proof breaks; data infeasible over the rationals end
`infeasible` with an exact certificate (`bench/measurements/02-358/`). An
infeasible or unbounded answer takes its exact certificate or direction from
a basis of the model as loaded and is judged by the proof file's exact test
(`02-420/`).

A basis is solved over the rationals block by block, the strongly connected
pieces of its matrix. A large block is solved by lifting (`src/dixon.c`,
`02-526/`), after Dixon (1982): it is factored once modulo the prime 2^61 - 1,
by sparse elimination with Markowitz pivots and a dense end, and each digit of
the solution in that base comes from a triangular solve and an exact residual.
The fractions are read back from the digits by the extended Euclidean
algorithm stopped at its large quotient (Wang; Monagan), the first one's
denominator serves most of the rest, and the whole is checked over the
integers. The work follows the size of the answer and not of its bound. The
same factors serve every solve of one basis. Sums of fractions are kept over a
common denominator and reduced once, so a reduced cost takes no greatest
common divisor. Long numbers multiply by Karatsuba's rule, divide recursively
(Burnikel and Ziegler, 1998), share a divisor by Lehmer's steps on their
leading 124 bits, and turn into decimals by halves (`src/words.c`, `02-537/`).

Convex quadratic programs (`src/exactqp.c`, `02-527/`): the floating-point
answer says which columns and rows rest on a side. The rest satisfy a linear
system, the optimality conditions, solved by the same lifting. A dependent
system loses the equations that its rank modulo the prime shows spare: a
column left undetermined rests at a short value, and a row left out keeps its
floating-point multiplier, rounded, so that the others stay as they were
(`02-538/`). When the solution breaks a
bound or a multiplier has the wrong sign, the costs and sides are changed by
just enough to make the guess optimal, and the changes are then taken back to
0 along a line. Each time a column or a row reaches a side, or a multiplier
reaches 0, one pivot follows it, or two when the system would turn singular: a
parametric active-set walk over the true data, whose numbers do not grow with
the pivots. Convexity is proved apart (`src/psd.c`), piece by piece of the
matrix's graph: by rational elimination when the piece is small, by a
floating-point factor of the matrix less a small shift with every rounding
bounded, in double precision and then in pairs of doubles (`02-538/`), or, when
the piece is singular, by that proof on a largest independent part and an exact
check that the rest follows from it. The exact values stay as one vector over a
common denominator and are written in decimal when they are asked for. An
infeasible or unbounded answer takes the certificate or the direction of an
exact linear program.

Cones and quadratic rows (`src/exactconic.c`, `02-528/`): the optimum may be
irrational, so the solve proves a bound on each side. For the point, the model
is solved again with every bound, inequality and cone moved in by a small step,
1e-8 at first; its answer is rounded, and the equality rows are then met
exactly by a correction small enough for the step to absorb. The correction is
spread over the columns by their room, in a few rounds of floating-point normal
equations with exact residuals, and what is left is solved exactly over a set
of independent columns. When that refuses the point, the rounds go on until what
is left is below 1e-280, because the elimination of a long chain can multiply it
by 1e100 and more (`02-538/`); then the columns a small least-norm linear
program picks are tried. For the multipliers, the costs of the cone heads and of the columns with
one bound are lowered by a step before the solve, so that their duals come out
inside the cones, and the columns with no side to rest on are corrected the
same way. Two columns that are a free one split in two, opposite in cost and
rows, count as having no side. A quadratic row or objective enters the bound by its tangent at the
answer. Both sides are then checked exactly, with the square of a cone's head
against the sum of squares, and the step grows up to 1e-4 until they hold.

MIPs: the floating-point tree runs first, and a second
one, depth first with pseudocost branching, proves its answer
(`src/exactmip.c`, `02-522/`), after Cook, Koch, Steffy and Wolter (2013).
Each node's LP is solved in floating point from the last basis. Any duals y
give a bound: the rows' sides by y plus each column's least reduced cost
over its box, summed over the rationals; a row side or a sign y has no right
to counts zero. A column with no finite side takes the one its rows imply at
the root, derived over the rationals and rounded outward (`02-523/`). The same sum with no costs and the Farkas ray proves a node
infeasible when it is positive. When every cost is on integer columns, the
objective moves by multiples of the costs' greatest common divisor, and a
node closes once its bound passes the incumbent less that step. Where the
sum does not decide, the node's basis goes to the exact simplex above, and
its vertex is either a new incumbent or gives the branch: an integer
column, a semi-continuous column at zero or in its range, a set split at one
of its members, or the column of an indicator row it breaks. An undecided
indicator row is left out of the node's LP. A node the floating-point
simplex cannot solve, warm or from scratch, is halved on an integer column.
A node whose LP is unbounded takes its exact ray and branches on
each semi-continuous column, set or indicator row the ray does not respect.
Once it respects them all, the node's costs go to 0 and its subtree looks for
a point: one point proves the model unbounded, and none closes the node
(`02-525/`).

The root starts from the incumbent's basis. When that takes more than
`EXACT_MIP_HEAVY` work units it starts again from none, and the tree then
prices its nodes by dual Devex and leaves the cut rounds at the first one
dearer than the root (`02-552/`).

The tree takes cuts at the root and at its nodes, each proved over the
rationals before it enters the relaxation (`02-524/`, `02-539/`). All but one
kind are mixed-integer roundings of a combination of rows, after Cook, Dash,
Fukasawa and Goycoolea (2009): a rounding is valid for any multipliers, so a
floating-point search picks them and the rationals only derive the result.
What changes is where the multipliers come from:

- **Aggregated rows** (`src/exactcut.c`), after Marchand and Wolsey (2001).
  The search starts at each row and adds up to `MIR_PATH` more, each chosen to
  eliminate the continuous column with the largest coefficient that is away
  from its bounds. A continuous column under a variable bound, `x <= u y`, is
  measured from it by adding that row too, which is what makes flow cover
  cuts. The combination is divided by the coefficient of an integer column
  strictly inside its bounds, then by 2, 4 and 8 times it, and columns change
  the side they are measured from while that deepens the cut. An equality row
  may enter from above or from below; the two cuts are the same on the rows
  and differ in how many columns they hold, and the deeper one is taken. The
  search hands over the rows and the columns they eliminate, and the
  multipliers are worked out again over the rationals.
- **Parity**. Rows over whole columns with whole coefficients, some even, are
  reduced modulo 2. Half of a sum of them in which one column is left odd
  rounds to that column's parity. This closes `enlight_hard` at the root.
- **Tableau rows** give Gomory cuts, only while an optimum is known: with no
  bound to reach they lift the relaxation's objective and fill it with dense
  rows, and `neos859080`, which is infeasible, went from 183 nodes to over a
  million with them.

The other kind is the **hull cut** of a row of up to `JM_HULL_COLS` whole
columns with few points in its box: a small LP over the points finds the
deepest inequality they all meet, its coefficients are rounded to whole
numbers, and its right side is the least over the points, listed again
exactly.

When the coefficients of a cut are whole multiples of one number below 2^24,
the cut is written in those multiples and loses nothing. Otherwise each keeps
`EXACT_MIP_CUT_BITS` bits, the right side pays the most the rounding can take
from the left, and each coefficient is rounded toward the side its column
rests on, where that payment is zero. A cut of whole columns rounds its right
side up. Short numbers keep the exact arithmetic fast.

The root repeats until `EXACT_MIP_MIR_IDLE` rounds in a row lift the bound by
less than `EXACT_MIP_MIR_STALL`, drops the cuts that are slack once the bound
has moved, and fixes columns by their exact reduced costs after each round.
Before the root's cuts the model is presolved over the rationals
(`bench/measurements/02-561/`), with each step in the proof. The
floating-point MIP presolve reduces another copy of the model, and its
reductions prove nothing. Up to `EXACT_MIP_PRE_PASSES` passes do three things:

- **Sides.** A row moves an integer column's bound, and a row of one column
  moves a continuous one's.
- **Coefficients.** In a row such as `t_j >= t_i + a - M (1 - x_ij)` the `M` is
  larger than the bounds need. One rounding of the row, plus the row that lets
  one of its binaries at most be 1, gives the least coefficient that holds.
  With it, a side that the bounds cannot meet fixes `x_ij` at 0.
- **Exclusions.** A binary that forces a lower bound on a continuous column
  and one that forces an upper bound below it cannot both be 1. Each group
  whose own members exclude each other is first joined in one row over the
  column, a `join` record, and the sum of the two joined rows rounds to
  `Σ x <= 1`.

A row the bounds imply is then left out of the relaxation. Only the column's
own bounds count for that, never a side that the row itself gave. When no
coefficient went down and no exclusion was found, the presolve is undone whole.

At a node, up to `EXACT_MIP_LOCAL_CUTS` roundings of single rows are tried
against the node's own box. They hold in its subtree alone and leave with it.
They stop for good when, past `EXACT_MIP_LOCAL_TRIAL` nodes, they lift the
bound by less than `EXACT_MIP_LOCAL_PAYS` of what branching does. Every node
with an incumbent also narrows its integer columns by exact reduced costs.

The branching column is picked by pseudocosts. They start from those of the
floating-point tree, counted as `EXACT_MIP_PRIOR` readings, and a column with
fewer than `EXACT_MIP_RELIABLE` is tried on both sides by a capped dual
simplex first. Where the floating-point tree closed on integer combinations
of the columns, a reduced basis of the lattice (`02-478/`), the exact one adds
each combination as a row with no sides and branches on its value instead.

An integer column with no bound on a side can be branched on for ever: the
rows may hold two such columns together while each runs off alone. When
`EXACT_MIP_OPEN_DEPTH` branches of one path went down an open side, the tree
looks for the integer combinations of the columns that the rows do keep in a
bounded range (`src/openform.c`, `02-556/`). One linear program over the
directions the rows leave free tells which rows are tight on all of them.
Integer elimination of those rows gives a basis of the whole-number vectors
that splits in two: combinations of bounded width, and the rest, reduced after
Aardal, Hurkens and Lenstra (2000). The tree starts again with each as a row
with no sides, and branches on the bounded ones first, then on the bounded
columns, then on sets, semi-continuous columns and indicator rows, and on the
rest last. A combination of whole columns is whole, so the proof needs nothing
new. The floating-point tree uses the same combinations to look for a first
point when an unbounded relaxation has none, or after `MIP_OPEN_NODES` nodes
without an incumbent.

The bound of a node is first tried with its duals rounded to
`EXACT_MIP_DUAL_BITS` bits. The sum then fits whole numbers of 128 bits over
one denominator, and takes no rational arithmetic until its end.

With a convex quadratic objective each node is bounded by the objective's
slope at the node's own point, rounded: no point of a convex function lies
below its tangent, so the linear bound above holds with the slope for costs.
The tree takes the same cuts, fixings and integer combinations as a linear
one, Gomory's cuts apart, because its node ends at no vertex. A cut is dropped
when the node's point leaves it slack (`02-557/`).
There are no cuts, and a node the bound does not close is solved by the
exact quadratic solver (`02-527/`).

With `jaos_set_exact_proof` (`--proof` beside `--exact`) the tree is kept as it
closes: the point, the sides the rows imply, the cuts with their multipliers,
the fixings, each branch and what closes each leaf. A root cut nothing uses
is left out. `jaos_write_proof`
writes it, and `jaos_check_proof` (`src/treeproof.c`) or
`tools/proofcheck.py`, which is Python and shares no code with JAOS, follows
it from the model alone (`02-525/`, `docs/format-support.md`).

`jaos_set_exact_decimal` (`--exact-decimal`) reads each number
as the shortest decimal that rounds to it, in the solve, `jaos_verify` and
the proof file (`bench/measurements/02-418/`).

## 8. Using it from another language

### Modelling-system links (JuMP, Pyomo, AMPL, GAMS)

AMPL's solver protocol (`jaos STUB -AMPL`, `jaos_write_sol_ampl`), read back
by Pyomo and JuMP's AmplNLWriter; JuMP also through `JAOS.Optimizer`
(`bench/measurements/02-257/`). Pyomo's `.nl` bodies above degree two that a
cone holds, `sqrt` of a sum of squares, `abs`, a sum of squares over a
linear form, `sqrt` of a linear form or of a product of two, and its
kernel's conic rows, solve and come back with their duals (`02-487/`); other
functions are refused by name. GAMS through a solver link of its own
(`gams/gmsjaos.c`, `docs/gams.md`, `02-535/`).

## 9. Controlling a solve

### Work limit and time limit

`jaos_set_work_limit`, `jaos_set_time_limit`, `--work-limit`,
`--time-limit`; every sub-solve of a tree runs under what is left
(`bench/measurements/02-242/`); the time limit is read by every step before
and around the tree, presolve and the symmetry search among them, and the
tool's counts the read (`jaos_clock`, `02-494/`); the work limit by the same
steps of a branch and bound, the MIP presolve and the symmetry search among
them (`02-498/`); a time limit the solve does not reach leaves its answer,
work and nodes as they are without one (`02-502/`).
