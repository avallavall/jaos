# Tolerances

Every constant in `src/` that a solve compares against, caps or sizes: its
value, what it controls, why it has that value, and the folder under
`bench/measurements/` that holds the measurement. A change to any of them
goes here with its measurement. The weights of the work units are in
`docs/work-units.md`.

The constants live in three spaces. The solver runs on a scaled copy of the
model (`docs/scaling.md`), so its tolerances are magnitudes in scaled space.
Presolve runs on the model as loaded, before the scaling exists, so its
constants are in the caller's units. The checker also runs on the model as
loaded, with a tolerance the caller passes. None of the three is converted
into another.

The sets named below are the Netlib standard 94, the infeasible 29, the
Kennington 16, MIPLIB 3 (24 instances), the 2017 set (30 MIPLIB 2017
instances), Maros-Meszaros, QPLIB and CBLIB. Work is in work units. A ratio
is the geometric mean of per-instance work against the setting in use,
unless the row says otherwise. The gate fails an instance past 2x its
baseline work, so a setting that does that is not taken as a default.

## The solver's tolerances

Defined in `src/simplex.c`, `src/lu.c`, `src/chol.c`, `src/check.c`,
`src/scale.c`, `src/barrier.c`, `src/pdlp.c` and `src/concurrent.c`.
`LU_PIVOT_TOL` is in `src/jaos_internal.h`, because ranging, the barrier's
crash basis and the crossover's push factor their bases with the same
threshold.

| Name | Value | What it decides |
|---|---|---|
| `PRIMAL_TOL` | 1e-7 | How far a basic variable may sit outside its bound before it counts as violated, so it decides which rows the dual simplex repairs and when it stops. The bound-flipping ratio test reads it as `primal_tol * (1 + the reach the flips absorbed)`, because its remainder is a difference of sums as large as the flips (`tests/test_simplex.c`). On a model whose data spans far more decades than a double holds, a breach can sit under this in one column's units and be large in a row's (`bench/measurements/02-244/`) |
| `DUAL_TOL` | 1e-9 | The width of the dual's Harris window, and the size below which a reduced cost counts as zero, so it decides when the solve stops. At 1e-7 four Netlib instances publish a point that is not the optimum and 1e-8 still leaves `pilot` wrong; 1e-10 fails `dfl001`. 1e-9 costs 1.03x the work of 1e-7 on Netlib and 1.10x on Kennington (`bench/measurements/02-84/`, `bench/measurements/02-96/`). A settled point from a cold start stands when each reduced cost that breaches it in the model's units is within it of its terms: a column's own, and a row's through the columns the row meets, `\|a_ij\| / max(1, terms_j)` at the worst column. With costs of 1e6 to 3e7 a row's dual that is zero at the optimum carries a few ulps of them, up to 8.6e-8 on `leo2`, and the absolute reading refused 1112 of 10000 generated LPs. The settling rounds keep the best point by that reading. A point past it goes on in the primal simplex from its basis, which ends when the primal stalls (`bench/measurements/02-497/`) |
| `PIVOT_MIN` | 1e-9 | Smallest \|alpha\| the ratio test accepts as a pivot. A stability floor: `pivot` and `theta_dual` divide by it. Whether a pivot is rounding noise is `PIVOT_MARGIN`'s question |
| `PIVOT_MARGIN` | 1.0 | The noise floor, in ulps of a quantity's own terms: on an entry of `B^-1 M_q` against its column's largest entry in the two primal ratio tests, and on the pricing row's `alpha[q]` against `sum_i \|rho_i * a_iq\|`. Below it a candidate leaves the list. Relative, because an absolute floor is too strict or too lax by the column's scale. In the primal ratio tests it decides nothing below 3.3e-6 and reaches `wood1p` above 5.49; on `alpha[q]` it sits in a window from 0.35 to 20740 (`bench/measurements/02-122/`, `bench/measurements/02-124/`) |
| `PRIMAL_HARRIS_DELTA` | 0.5 | The Harris window of the two primal ratio tests, as a multiple of `s->primal_tol`, so it scales with `jaos_set_primal_tolerance`. It must stay at or below `primal_tol` for phase 1 to stay correct; an `assert` in `primal_pick` checks it. 0.01 to 0.5 agree with the dual on the same 61 instances, one more than 1.0, and 0.5 is a power of two, so the product is exact (`bench/measurements/02-127/`) |
| `PHASE1_RISE_MAX` | 1.0 | How far the primal phase 1's total infeasibility may rise above its running minimum, as a fraction of it, before the solve ends `NUMERICAL_ERROR`. The sum cannot rise under an exact pivot; a rise means a near-singular basis. The largest rise on a good forced-primal solve is 4.3e-8 and `pilot87`'s is 8.1e11, and every value from 1e-5 to 1e2 stops `pilot87` at the same iteration and nothing else. Read with Curtis-Reid scaling; `JM_SCALE_NONE` is reached only by unit tests (`bench/measurements/02-133/`) |
| `LU_PIVOT_TOL` | 0.1 | Markowitz threshold: a pivot must be at least this fraction of the largest magnitude in its column |
| `LU_UPDATE_TOL` | 1e-9 | Floor on the new diagonal in a Forrest-Tomlin update, relative to the spike's largest magnitude. After elimination a legitimate pivot can be orders below the spike, so it is far looser than the Markowitz threshold |
| `FTRAN_HYPER_DEN` | 10 | FTRAN solves only the slots its right-hand side reaches when the predicted density is below 1/this, with bit-identical answers. Work units bill the reach walk, so it was set on instructions: of 5, 10, 20 and 40, 10 reads the fewest, 0.951x the full pass (`bench/measurements/02-31/`). In the full pass, the solve with L also goes only where the column reaches, at the same work, when the column and the last such solve hold fewer than 1/this of the rows (`bench/measurements/02-521/`) |
| `BTRAN_FULL` | 0.5 | The dual's BTRAN of a pivot row goes through every slot, with no search for the ones it reaches, once the recent solves reach more than this share of them. Same answers and same work units either way. At 0.2, 0.35 and 0.5 it reads 0.90x, 0.90x and 0.89x the time on six Netlib models (`bench/measurements/02-559/`) |
| `FTRAN_DENSITY_KEEP` | 0.9 | The weight the previous density prediction keeps against the last solve of its kind. Not swept |
| `LU_AGREE_TOL` | 1e-5 | How far the BTRAN and FTRAN values of the pivot element may disagree before the factorization is rebuilt; they are one number in exact arithmetic. On the gates the worst is 7.8e-8, and one pivot is the first past every value from 1e-7 to 1e-3, so any value in that range acts the same |
| `IMPLIED_ROUNDS` | 64 | Cap on the checker's bound-propagation rounds, a safety stop. On the standard set the certified answers stop rising at 64 and the cost is flat |
| `DROP_REL` | 1e-14 | A value below this fraction of the basis matrix's largest magnitude is structurally absent. Relative, so a uniformly small basis is not called singular |
| `LU_DENSE_PASS` | 8 | The factorization updates a column of the pivot row without a branch on each entry's row when the pivot column holds at least 1/this of the column's entries, and tests each row otherwise, with bit-identical answers. Without the branch every entry reads its row's multiplier, which costs more than a well-predicted branch where few rows are met: taking it on every column reads 1.02x and 1.17x the cycles a factorization took with the branch alone on `chromaticindex1024-7` and `ns1116954`. 4, 8 and 16 read alike on four root LPs, and at 8 a factorization takes 0.70x to 1.00x the cycles it took with the branch alone on the seven measured (`bench/measurements/02-506/`) |
| `LU_MAP_MIN` | 64 | The entries from which a column under a short pivot column (`LU_DENSE_PASS`) may carry a map from its rows to their places, so an update reaches the entries it changes and not every entry. The factors are the same with the map and without. Over the bases of six MIPLIB 2017 roots 64 is 1.17x slower than 4 to 24 on `snp-02-004-104` and 1.07x slower than 16 to 32 on `radiationm40-10-02`, and on the other four 16 to 512 read within 10%; inside the solver 16, 24 and 64 read within 3% on five root LPs, those two among them (`bench/measurements/02-520/`, `mapsweep.txt` and `mapmin.txt`) |
| `LU_MAP_ROWS` | 8 | A column carries that map when it holds at least 1/this of the rows live when the first map is built. The map is 4 bytes a row, so at 8 it takes at most twice the column's own 16 bytes an entry. On the bases of `k1mushroom` 2 is 1.32x slower than 8 and 4 is 1.05x, and 8 to 32 read within 3%; on those of five other MIPLIB 2017 roots 2 to 32 read within 5% (`bench/measurements/02-520/`, `mapsweep.txt`) |
| `EXP_LIMIT` | 20 | The largest scale-factor exponent, `2^±20`, for Curtis-Reid and geometric scaling. Without it `dtoc3`'s factors passed `2^84` and the barrier published a wrong `OPTIMAL`; no Netlib factor reaches `2^20` (`bench/measurements/02-250/`) |
| `TINY` | 1e-300 | The same floor where no scale is available |
| `CHOL_PIVOT_REL` | 1e-14 | A Cholesky pivot at or below this fraction of its row's input diagonal is called zero and replaced by `CHOL_PIVOT_HUGE` (`TINY` when the diagonal is zero). Relative to the row's own diagonal, since `A D A^T` spans many decades late in a barrier run. A draft, set by `tests/test_chol.c` |
| `CHOL_PIVOT_HUGE` | 1e128 | What a replaced pivot becomes, so the solve gives that row a component near zero, the usual barrier treatment of a dependent row. Its square stays finite |
| `CHOL_DENSE`, `CHOL_DENSE_MIN` | 10, 16 | When asked (`jm_chol_symbolic_dense`, used by the conic solver and by the barrier's augmented system), a node with more than `max(16, 10 sqrt(n))` neighbours is ordered last, AMD's rule and values. It keeps a large cone's ordering, or that of a QP with a row or column of thousands of entries, from going quadratic (`bench/measurements/02-254/`, `02-569/`). The degree of the nodes that stay counts those neighbours, or a chain hanging from many of them is eliminated from the wrong end (`bench/measurements/02-558/`). Not swept |
| `CHOL_ND_TRY` | 100 | When the minimum-degree factor costs more than this many operations per input nonzero, the symbolic Cholesky also tries nested dissection and keeps the cheaper. Dissection wins only on the Maros-Meszaros grids, from 137 operations per nonzero up, so 100 sits under the smallest winner (`bench/measurements/02-344/`). Not swept |
| `CHOL_ND_MIN` | 1000 | The fewest rows for nested dissection to be tried; `aug3d`'s 1000 is the smallest that gains. Not swept |
| `CHOL_ND_LEAF` | 200 | The part size at which dissection hands over to minimum degree. Not swept |
| `CHOL_BLOCK` | 32 | Rows per block of the threaded numeric Cholesky; the factor is bit-identical at any thread count and block size. Of 16, 32, 64 and 128 on dfl001, 32 and 64 tie within noise (`bench/measurements/02-288/`) |
| `CHOL_BLOCK_WORK` | 1e6 | The eliminations a block needs before its rows go to threads. 1e5 and 1e6 tie within noise; 0 starts threads for blocks too light to pay (`bench/measurements/02-288/`) |
| `CHOL_THREADS_MAX` | 64 | The most threads one factor runs on; it sizes the thread handle arrays. Not swept |
| `LDLT_BLOCK` | 64 | The most columns in one block of the quasi-definite factor. Not swept |
| `LDLT_MIN` | 100000 | The fewest entries of L for the factor to go by blocks. A smaller one keeps its bits and its symbolic cost, which the conic tree pays at every node. `nql30`, with 139,887, takes 0.67x the time in blocks; `sched_50_50_orig`, with 81,070, gained 3% from them, and `qgfrdxpn`, with 5,859, lost its answer (`bench/measurements/02-560/`) |
| `LDLT_RELAX` | 0.1 | The zeros a block may store, as a share of the entries it holds. Over 13 CBLIB models 0, 0.1 and 0.25 read 0.838x, 0.805x and 0.785x the time, and over 29 1.014x, 1.036x and 1.066x the work (`bench/measurements/02-560/`) |
| `LDLT_STEP` | 8 | Columns a triangular solve reads at once within a block. Not swept |
| `LDLT_SMALL` | 128 | A block with fewer columns times rows than this is solved and applied one column at a time. 64 and 128 read 0.805x and 0.786x the time on the same 13 (`bench/measurements/02-560/`) |
| `BARRIER_TOL` | 1e-8 | Where the barrier stops: relative primal and dual residuals and relative gap, in scaled space, all at or below this. 1e-6 to 1e-10 all agree with the dual on 19 hard Netlib instances, and the crossover gives the checked point, so it stays at the customary 1e-8 |
| `BARRIER_STEP` | 0.99995 | The fraction of the step to the boundary taken after Mehrotra's corrector. From 0.9 up to Mehrotra's 0.99995, agreement and checker acceptance rise and work falls |
| `BARRIER_REG` | 1e-9 | Primal regularisation on each bounded variable's `Θ^{-1}`, scaled by the worst relative measure capped at 1, so it fades as the run converges. Of the values from off to 1e-6, only 1e-9 agrees with the dual on all 19 hard instances |
| `BARRIER_FREE_REG` | 1e-8 | The same term for a free variable, not scaled down. The instances with free columns do not separate 1e-6 to 1e-10, so it is held at the middle |
| `BARRIER_DELTA` | 1e-10 | Dual regularisation on the diagonal of `A Θ A^T`, so a dependent row gives a pivot of `delta`. On the pilot family and its neighbours only 1e-10 solves all eleven: `greenbea` stalls below it, `pilot-we` and `pilotnov` fail at 1e-8 |
| `BARRIER_QP_REFINE` | 1 | Refinement steps on the normal equations in each Newton solve of a QP's second walk, the one taken after a walk that converged on a point the checker refused. It takes 02-365's circulations 195, 1104, 1282 and 1458 to optimal, loses none, and leaves every other circulation, Maros-Meszaros, QPLIB's convex QPs and 02-248's generated QPs as they were; of QPLIB's convex MIQPs, number 5527's root gains a bound. On every QP walk the step costs 1.10x to 1.20x the work, loses seeds 1572 and 40-node 9 and regresses four Maros-Meszaros instances (`bench/measurements/02-509/`). Not swept |
| `BARRIER_START_MIN` | 1e-6 | The floor under Mehrotra's starting shifts; below it they become 1. When the costs lie in the range of `A^T` the shifts collapse and the walk never recovers; the smallest nonzero shift on the LP sets is 1.8e-4 |
| `BARRIER_MAX_ITER` | 200 | Iterations after which the barrier hands the model to the dual simplex. The longest converging run on the standard 94 takes 47. Not swept |
| `CROSS_PUSH` | on | The crossover pushes its basis guess to a vertex before the simplex (the primal half of Bixby and Saltzman's push). On the standard 94 it takes the agreed count from 77 to 80 for less work (`bench/measurements/02-287/`) |
| `CROSS_PUSH_PRIMAL` | on | The primal simplex finishes from a pushed basis, which is primal feasible. Finishing with the dual reads worse than no push at all (`bench/measurements/02-287/`) |
| `CROSS_PUSH_SNAP` | 1e-9 | How near a bound, relative to (1 + \|bound\|), a nonbasic column must sit to be put on it before the push; the barrier's own accuracy. Not swept |
| `CROSS_PUSH_PIVOT` | 1e-7 | The smallest direction entry, relative to the largest, the push's ratio test reads. Not swept |
| `CROSS_PUSH_FEAS` | 1e-9 | The slack, relative to (1 + \|bound\|), the first pass of the push's Harris ratio test allows. Not swept |
| `CROSS_PUSH_UPDATE_TOL` | 1e-9 | The smallest pivot ratio the push accepts in an LU update before it refactors. Not swept |
| `BARRIER_DIVERGE` | 1e6 | The multiple of the data past which an iterate that made no progress is divergent, and the model goes to the dual simplex for a verdict. A converging run reaches at most 3.8e4 on the standard 94 and infeasible 29, and 18 of 19 infeasible runs pass 1e6; 1e8 and 1e10 delay or lose those verdicts (`bench/measurements/02-220/`). A stalled QP walk looks for rows to lift only while its duals are past this multiple: on 02-365's circulations every lift came at 2.4e6 to 3e9, and on QPLIB's convex MIQPs the node walks that stall below it then cost nothing (`bench/measurements/02-484/`) |
| `BARRIER_DENSE_FACTOR` | 10 | A column with more nonzeros than this times the average leaves the normal matrix and returns through a Sherman-Morrison-Woodbury correction. 20 reads the same; 5 makes the barrier worse where it newly fires (`bench/measurements/02-223/`) |
| `BARRIER_AUG_FLOOR` | 1e-30 | The smallest pivot magnitude the augmented system's quasi-definite LDL keeps; a smaller or wrong-signed pivot is replaced with the block's sign and counted. A floor against division by zero, far under `BARRIER_DELTA`. Not swept |
| `BARRIER_DENSE_MIN` | 30 | The count a column must exceed to be dense at all. Not swept |
| `BARRIER_DENSE_MAX` | 100 | Above this many dense columns none is left out, since each costs a solve per factorization. Not swept |
| `BARRIER_AUG_TRY` | 1e8 | For a diagonal quadratic objective, the normal factor's operation count above which the barrier also builds the augmented system and keeps the cheaper. With no floor the second analysis costs boyd1 85x its solve; 1e7 and 1e9 read the same (`bench/measurements/02-272/`) |
| `BARRIER_AUG_EDGE` | 1.0 | How much cheaper the augmented factor must be to be taken. 0.5 and 2.0 read the same |
| `BARRIER_DIVERGE_QP` | 1e10 | `BARRIER_DIVERGE` for a QP, which has no simplex to fall back on. Five of seven Maros-Meszaros models the LP limit stopped solve from 1e8, and huestis at 1e10; on LPs that limit made two infeasible runs overrun before the handoff (`bench/measurements/02-250/`) |
| `BARRIER_DIVERGE_FEAS` | 1e-2 | For a QP, a dual iterate past `BARRIER_DIVERGE_QP` is divergence only while the relative primal residual is above this; a primal iterate past it always is. On a circulation whose optimum lies far out, mu is set by the far columns, and the central path gives the columns with small boxes duals of mu over their slack, past 1e10 of the data while the rows are within 1e-4. On 02-365's 30 circulations that ended `numerical_error`, with the lift and the second leg's last point, no such rule solves 8, 1e-5 8, 1e-4 10, 1e-3 13, 1e-2 and 1e-1 14, so the tightest of those stays (`bench/measurements/02-484/`) |
| `BARRIER_TOL_QP` | 1e-10 | Where a QP walk's second leg stops when the push does not settle from the `BARRIER_TOL` point. It lets liswet10 and liswet11 pass; stopping every QP there would lose qsierra and qgrow22 and cost 13% more work (`bench/measurements/02-250/`). When the second leg stops short of it with its last point still within `BARRIER_TOL`, that point stands, and the pushes and polishes after it start there: on a circulation whose rows carry 1e13 the rounding of their sums keeps the primal residual near 1e-8, and the last point's smaller mu reads the active set right (`bench/measurements/02-484/`) |
| `BARRIER_LEG2_ITERS` | 50 | The most iterations of the second leg; the models it wins need 7. Not swept |
| `BARRIER_STALL_ITERS` | 5 | Iterations without progress after which a QP walk is stalled and takes equal step lengths with sigma floored. Of 3, 5 and 10 on 3000 generated QPs, 3 fires on healthy walks and 10 reads like 5 (`bench/measurements/02-249/`). Every this many stalled iterations, while the primal residual is above the walk's tolerance and the duals are past `BARRIER_DIVERGE` times the data, the walk looks for rows that only `BARRIER_DELTA` moves: a column whose weight in the normal matrix, times its largest entry squared, is under delta is held at its bound. When a row off by more than the tolerance has only held columns, the part of the rows' residual at those bounds that three solves scaled by delta keep is the closed rows'. A ratio test along it on the held columns' duals picks the column to lift off its bound, by the residual it closes and at most half its other slack, unless its slack is already larger, it would stay held, or the shift would raise the largest row dual (`bench/measurements/02-484/`) |
| `BARRIER_STALL_DROP` | 0.9 | The factor the worst residual must fall by to count as progress. Not swept |
| `BARRIER_STALL_SIGMA` | 0.5 | The floor under sigma once stalled. 0.3 and 0.5 solve all five stalled models; 0.5 keeps a margin over 0.2, which fails one (`bench/measurements/02-249/`) |
| `BARRIER_STALL_DELTA` | 1e-3 | What `BARRIER_DELTA` is multiplied by once a QP walk stalls on its primal residual, undone at the first replaced pivot. From 1e-3 down five of ten Maros-Meszaros models reach `OPTIMAL`; the LP path never reads it (`bench/measurements/02-250/`) |
| `BARRIER_NEAR_TOL` | 1e-6 | How close a QP walk at `BARRIER_MAX_ITER` must be for the push to be tried before the handoff. 1e-6 to 1e-4 win the same model, so the tightest stays (`bench/measurements/02-250/`) |
| `BARRIER_MU_DEAD` | 1e-30 | The complementarity under which a QP walk within `BARRIER_NEAR_TOL` is pushed early, since the walk then gains only a fixed fraction per step. On Maros-Meszaros it fires on six instances, five for less work (`bench/measurements/02-295/`). Not swept |
| `BARRIER_REG_RETRY` | 1e-8 | The primal regularisation the augmented system is refactored with after a pivot was replaced at `BARRIER_AUG_FLOOR`, which grows by `BARRIER_REG_GROWTH` up to `BARRIER_REG_MAX` (`bench/measurements/02-249/`). Not swept on its own |
| `BARRIER_REG_GROWTH` | 100 | The growth factor of that floor. Not swept |
| `BARRIER_REG_MAX` | 1e-2 | Where the floor stops growing. qgrow22 needs 1e-2; the generated QPs read the same from 1e-6 (`bench/measurements/02-250/`) |
| `QP_PUSH_REG` | 1e-6 | The proximal term on a free variable in the push that finishes a QP (`qp_push`), so a flat direction of `Q` moves the point by at most `rt / QP_PUSH_REG`. 1e-4 sends 44% of 3000 generated QPs to a second round; at 1e-8, 8 pushes never settle (`bench/measurements/02-248/`) |
| `QP_PUSH_TOL` | 1e-9 | Where the push is settled, in scaled space, on boxes and reduced costs. 1e-7 buys nothing; 1e-11 costs 44% of the models a second round (`bench/measurements/02-248/`) |
| `QP_PUSH_ROUNDS` | 40 | Rounds of the push before the barrier's point stands. The longest push on 6000 generated QPs took 3. Not swept |
| `QP_PUSH_FREE_ROUNDS` | 8 | Rounds of the third push, the one that drops the duals' free shift and frees a pin in each row its pinned columns break. On the four circulations it rescued it settled in 1 to 6; on QPLIB_5527, where it fails, 40 rounds added 17% to the work and 8 add 5.2% (`bench/measurements/02-391/`). Not swept |
| `QP_PUSH_DELTA` | 1e-8 | The dual regularisation on the push's rows; 1e-10 lost pivots on the LP-like Maros-Meszaros QPs (`bench/measurements/02-250/`). The search for the duals' free shift before the third push uses it as the step of its inverse iteration, and takes the shift only when the rows' transpose maps it under `QP_PUSH_TOL` times its size (`bench/measurements/02-392/`). Not swept |
| `QP_PUSH_REFINE` | 8 | Passes of iterative refinement on the push's solve. When the passes cannot move a row, the push releases that row's pinned variable with the smallest dual slack. `bx_polish` uses `QP_PUSH_REG`, `QP_PUSH_DELTA` and this count to polish a point the checker refuses (`bench/measurements/02-365/`). Not swept |
| `QP_PUSH_CG` | 100 | Conjugate-gradient steps of the one polish run after the push settles with its rows still off, for systems refinement cannot close (liswet2) (`bench/measurements/02-293/`). Running it every round was refused (`qp-push-cg-rounds`). Not swept |
| `QP_PUSH_USER_TOL` | 1e-7 | The push's tests in the model's units, beside the scaled ones, because the checker judges in those units: reduced costs, rows by the checker's own relative test, and boxes (`bench/measurements/02-250/`). Not swept |
| `QP_PUSH_ROUND` | 1e-13 | The least a push or polish row's tolerance may be, as a share of the row's traffic in the model's units: about 450 times the rounding unit of a double. A row's tolerance is otherwise capped at `QP_PUSH_TOL` times `1 + max(\|b\|, \|bounds\|)`; on a circulation whose flows reach 1e10 that cap, 4.1e-7, sat below the rounding of the row's sum, and the push cycled on a residual of 1.4e-6. 1e-14 and 1e-12 read the same on the seven circulations of `bench/measurements/02-398/` (`bench/measurements/02-400/`) |
| `QP_PUSH_NEAR` | 1e-7 | At the start, a variable within this times `1 + max(\|b\|, \|bounds\|)` of a bound is pinned unless its dual slack is under this times its distance; after a partial step, within this times `1 + \|bound\|`. With the model-wide scale alone, `qgrow22`'s bounds of 3.2e7 pinned columns far from their bounds (`bench/measurements/02-318/`). Not swept |
| `QP_PUSH_MARGIN` | 1000 | The last push, after the polish and the push that frees broken rows leave the checker refusing, pins a variable only when its dual is over this times its slack, and with no rule for a variable near its bound. Every other push pins when the dual is over the slack. On 02-366's circulation seed 1420, the barrier stops with three columns whose duals are 3 to 66 times their slacks of 0.002 to 0.011; every other push pins them, and ten rows stay unsatisfied. 10 solves none of seven such circulations, 100 three, 1000 four, 1e4 three and 1e5 four. As the rule of every push, 100 broke `qgfrdxpn` (`bench/measurements/02-413/`). The push reads the barrier's last point, kept before any push settled, since a settled push writes its own slacks and duals (`bench/measurements/02-416/`) |
| `QP_PUSH_GAP` | 1e-8 | The push takes another round while the free variables' reduced costs times distances exceed this times `1 + \|objective\|` and keep halving, since the checker sums the same products (`bench/measurements/02-318/`). Not swept |
| `QP_PUSH_PIN_GAP` | 1e-7 | A pinned variable with a small wrong-signed reduced cost is still freed when that cost times its box width exceeds this times `1 + \|objective\|` (`tests/data/qp_pin_gap.mps`). At 1e-8 QPLIB_10069 took 2.75x the work (`bench/measurements/02-366/`). Not swept |
| `PROBE_CERT_TOL` | 1e-6 | When the dual simplex judges a QP's rows and bounds, an `INFEASIBLE` verdict stands only if its ray certifies at this tolerance, and an unbounded direction only if `jaos_check_ray` certifies it with small curvature; otherwise `NUMERICAL_ERROR`. The CLI checker's default. Not swept |
| `PRIMAL_LEFT` | 1e-5 | The most a settled point may leave a scaled bound by and still be published as optimal; past it the primal simplex goes on from it. No model of Netlib, Kennington or MIPLIB 3 comes near it: every result is the same bit for bit (`bench/measurements/02-531/`) |
| `ROW_LEFT` | 1e-6 | The most a row may miss its own sum by, as a share of its terms in the model's units, after `POLISH_ROUNDS`; past it the primal simplex goes on from the point. Not swept |
| `LU_PIVOT_TOL_STRICT` | 0.5 | `LU_PIVOT_TOL` once a settled point has left the model. Not swept |
| `INFEAS_CHECK_UNDER` | 1e-3 | A row that proves the model infeasible by less than this, or beside a bound phase 1 lent, is summed again over the model's own bounds before the answer stands (`bench/measurements/02-531/`). Not swept |
| `INFEAS_ROUND_ULPS` | 2 | What that sum must pass, in `DBL_EPSILON` of its terms; under it the primal simplex decides the model with no bound lent. Not swept |
| `LOAN_ROUND_ULPS` | 8 | A reduced cost under this many `DBL_EPSILON` of its terms is rounding, so a column at a bound phase 1 lent it may leave that bound. Not swept (`bench/measurements/02-531/`) |
| `PRIMAL_TRIES` | 2 | How many times it goes on before the answer is a numerical failure. Not swept |
| `PRESOLVE_CERT_TOL` | 1e-9 | An LP that presolve alone calls infeasible or unbounded keeps that answer only if its certificate or ray certifies at this tolerance; otherwise it is solved again without presolve. A generated model infeasible by 3e-15 got a certificate whose gap was 7e-16 of its terms, and the simplex finds it feasible within its tolerance. At `PROBE_CERT_TOL` (1e-6) Netlib's `gran`, whose presolve certificate's gap is 4e-8 of its terms, was solved again at 72220x the work (`bench/measurements/02-409/`). The tolerance the generated-model readings hold every certificate to. Not swept |
| `QP_PUSH_FREEINGS` | 3 | How many times a full step may free wrongly pinned variables; past 3 it goes on while each freeing leaves fewer wrong signs (`bench/measurements/02-248/`). Not swept |
| `QP_DOUBLED_ROWS` | 200 | The most rows the pivoting in doubled precision takes; its factor is dense. Not swept |
| `QP_DOUBLED_WORK` | 1e9 | Its work limit, in work units. The dearest of `bench/measurements/02-554/`'s twelve takes 9.7e6 |
| `QP_DOUBLED_BLOCKS` | 10 | How many rounds may change every wrong variable at once without a new least count of them; after that one changes at a time. Not swept |
| `QP_DOUBLED_REG` | 1e-25 | The share of the largest pivot added to each row, which gives a component with no free column a price that grows until a column leaves its bound. Not swept |
| `QP_DOUBLED_TOL` | 1e-9 | How far past a bound, or on the wrong side of a reduced cost, a variable may stand, relative to its size. Not swept |
| `QP_PUSH_EXTRAPOLATE` | 1e6 | The most the push stretches a step along the rows' null space on a flat face, only when the stretch adds at least one more step and keeps the rows within a tenth of tolerance. `qsierra` settles in 8 rounds; the generated QPs do not change. Not swept |
| `QP_PUSH_DENSE_THETA` | 1e-30 | The `theta` a pinned dense column gets, which makes it absent from the Schur complement. Not swept |
| `PDLP_TOL` | 1e-4 | Where the first-order method stops: relative primal, dual and gap 2-norms in scaled space. The reference's default. The crossover publishes a vertex either way, and 1e-4 gives every verdict 1e-6 gives for fewer iterations (`bench/measurements/02-221/`) |
| `PDLP_MAX_ITER` | 200000 | Iterations before the handoff to the dual simplex, above the slowest small instance that converges (israel, 123773) (`bench/measurements/02-221/`). Not swept |
| `PDLP_CHECK_EVERY` | 64 | Iterations between KKT evaluations, the reference's interval. Not swept |
| `PDLP_INFEAS_TOL` | 1e-8 | How close the difference of iterates must be to a ray for the method to call the model infeasible or unbounded (Applegate et al., 2021); scale free. Feasible models reach no lower than 1.1e-7, infeasible ones 5.7e-11 to 7.2e-9 |
| `PDLP_INFEAS_FROM` | 4096 | The iteration before which the ray test does not run. It cuts the test's cost from 0.83% to 0.10% of the work and sits far under the earliest firing measured |
| `PDLP_RESTART_SUFFICIENT` | 0.2 | The reference's β_sufficient for a restart. Not swept |
| `PDLP_RESTART_NECESSARY` | 0.8 | The reference's β_necessary. Not swept |
| `PDLP_RESTART_ARTIFICIAL` | 0.36 | The reference's β_artificial. Not swept |
| `PDLP_RUIZ_ROUNDS` | 10 | Rounds of Ruiz equilibration before the method, then one Pock-Chambolle pass; the reference's count. Of 0, 5, 10 and 20, 10 finishes the most of the standard 94 inside 10x the dual's work (`bench/measurements/02-222/`) |
| `CONCURRENT_SLICE` | 134217728 | The first-round work budget of each concurrent run (dual, primal, barrier), so a model the dual settles inside it costs exactly the dual. 1.34e8 is the smallest budget at which every instance agreed inside 10x the dual's work. The sweep predates the resume of parked runs; `bench/results/concurrent.txt` holds the current reading |
| `CONCURRENT_GROWTH` | 8 | What each budget multiplies by after a round with no answer. Of 4, 8 and 16, 4 runs too many rounds and 16 overshoots. Not retaken since the resume |
| `PDLP_POLISH_TOL` | 1e-9 | How far a row or a reduced cost of a polished point may be off, in the model's units and against 1 plus its size. Held at the dual tolerance (`bench/measurements/02-532/`) |
| `PDLP_POLISH_GAP` | 1e-6 | The widest relative gap a polished point may keep. 1e-4 takes half the iterations on most of the nine models tried (`bench/measurements/02-532/`) |
| `PDLP_POLISH_SHARE`, `PDLP_POLISH_FROM` | 0.125, 1024 | Iterations each side of the polish gets: this share of the ones before it, and no fewer than the second. Applegate et al.'s share; the floor not swept |
| `PDLP_POLISH_CUT` | 0.1 | What the method's tolerance is multiplied by when no polish of its point is accepted. Not swept |
| `PDLP_STEP_TRIES` | 64 | Times the adaptive step may shrink in one iteration; never reached on the standard 94. Not swept |
| `DSE_MIN` | 1e-12 | Floor on a steepest-edge weight, which cancellation can drive to zero |
| `DEVEX_RESET` | 3.0 | Primal Devex (`cfg.primal_devex`) resets its framework when a true weight and its estimate differ by more than this factor. Of 2, 3 and 10, 3 reaches the dual's answer most often |
| `DSE_DRIFT` | 10.0 | How far a carried steepest-edge weight may drift from the exact one before the set restarts. In the dual, a drift with exact weights hands pricing to dual Devex (`DUAL_DEVEX_RESET`); with guessed weights, the set restarts (`bench/measurements/02-31/`). A MIP node's solve that starts from the slack basis, as the tree's root does, hands over the same way; one from a basis restarts its set (`bench/measurements/02-503/`). A MIP node's solve below the root prices by dual Devex from its first iteration, since its weights would start at 1 and restart at nearly every second pivot (`bench/measurements/02-479/`), and so does each re-solve of the root's cut rounds, whose weights restarted at nearly every pivot (`bench/measurements/02-508/`) |
| `DUAL_DEVEX_RESET` | 10.0 | Dual Devex's reset factor. From 2 to 1000, 10 has the lowest work and `pilot` bounds it on both sides (`bench/measurements/02-278/`) |
| `PSE_CHEAP_RESTARTS` | 64 | How many drift restarts of the primal's steepest-edge weights use the cheap slack-basis reset before phase 2 rebuilds them exactly. Exact rebuilds in phase 1 made `pilot87` and `maros-r7` fail |
| `DSE_RESOLVE_EXACT` | 1 | A root re-solve after cuts takes exact weights once it has run this many times `nrow + ncol + 1` iterations. `csched008`'s cut rounds fall from 1.29e10 to 3.71e9 work units, MIPLIB 3 unchanged (`bench/measurements/02-334/`). Not swept |
| `DSE_GUESS_RESTARTS` | 64 | How many times a warm start's guessed weights may drift past `DSE_DRIFT` before exact ones replace them; never in a MIP node (`warm-weights-eager`). Of 1 to 128 on the warm bench, 64 has the lowest work (`bench/measurements/02-31/`) |
| `DUAL_PERTURB` | 1e-6 | The cost perturbation the dual applies at its first stall, scaled by `1 + \|cost\|` and a fixed hash of the column index, repaid at the end through `shift`. It breaks the ties a degenerate walk cycles on. Not swept: one decade above `DUAL_TOL` times the largest reduced costs (`bench/measurements/02-31/`) |
| `ARTIFICIAL_BOUND` | 1e10 | The bound dual phase 1 lends a column whose cost points at a missing bound. No verdict depends on it; it decides how often the method gives up |

These numbers in `src/simplex.c` are counts:

| Name | Value | What it decides |
|---|---|---|
| `REFACTOR_EVERY` | 64 | Basis updates before a refactorization. On the LP gates 32 and 48 cost 5% and 4% less work but raise `wood1p`'s suboptimality bound from 9.9e-15 to 2.2e-9 and 5.0e-10, and 96 costs 9% more with `pilot` at 7.9x; `pilot87`'s objective is the reference's at every one. On the root LPs that end, the walk moves more than the interval (`bench/measurements/02-92/`, `bench/measurements/02-299/`, `bench/measurements/02-507/`) |
| `VERIFY_UPDATES` | 8 | The most updates the factors may carry when a solve verifies its answer without refactorizing. Of 0 to 32 on MIPLIB 3, 8 has the lowest work, 0.844x (`bench/measurements/02-353/`) |
| `ITER_SANITY_FACTOR` | 200 | Times `rows + columns + 1`, a ceiling against a loop that does not end; hitting it is a library error |
| `SETTLE_ROUNDS` | 32 | Times a settled point may go back to the dual simplex. At 128 `wood1p` costs 1.49x for the same answer |
| `SETTLE_ROUNDS_FREE` | 8 | Rounds a dual run settles before its rounds stop once their work passes the walk's before them. From the first round, MIPLIB 3's trees move from `misc07` 0.007x to `stein27` 85x; from round 4 it moves 13 instances, from 8 three by at most 1.06x (`misc03`), from 16 one. `ns1830653`'s warm re-solve, whose rounds never settle, takes 4.1e10 work units at 8 against 1.2e11 (`bench/measurements/02-504/`) |
| `SETTLE_ROUNDS_PRIMAL` | 256 | The same for a primal run: `cfg.force_primal`, or the primal that goes on from a settled point `DUAL_TOL` refuses. Agreement with the dual rises up to 256, and 512 is byte-identical (`bench/measurements/02-157/`, `bench/measurements/02-161/`) |
| `POLISH_ROUNDS` | 4 | Refinements of an optimum in the model's units before publication, for a row whose scaling hides a residue past `PRIMAL_TOL`. No cold Netlib or Kennington optimum needs one (`bench/measurements/02-31/`). Not swept |
| `WARM_REPAIR_MAX_SHORT` | 8 | How many basic members a mapped starting basis may miss and still be repaired; past it the solve starts cold. 8 has the lowest warm/cold work on Netlib; 4 leaves `pilot` at 31x (`bench/results/warm.txt`) |

## The checker's tolerance

`jaos_check_solution` takes one tolerance, `tol`, from the caller and
applies it in the model's own units. It has no default. The report's fields
are in `docs/api.md`. Activities are Neumaier sums over Dekker's exact
products in `double`; `long double` is not used, because its width differs
between x86-64 and aarch64. The model is put in minimize form first.

**Primal.** A violation is `max(lo − v, v − hi, 0)` over the finite bounds.
`primal_feasible` reads the column violation, the row violation divided by
the row's traffic (`Σ |a_ij x_j|` floored at 1), and the integrality and
cone violations. A row with coefficients
near 1e12 cannot be met closer than its own rounding, so the row test is
relative.

**Dual.** A multiplier `w` on a value `v` with bounds `[lo, hi]`, in
minimize form:

```
|w| <= tol · d        no condition                    (negligible multiplier)
w > 0                 requires v <= lo + tol · s      (at its lower bound)
w < 0                 requires v >= hi - tol · s      (at its upper bound)
```

```
row i      s = max(1, sum over j of |A_ij · x_j|)     the row's own traffic
           d = 1
column j   s = max(1, |x_j|)
           d = max(1, |c_j| + sum over i of |A_ij · y_i| + the magnitudes
                   of its quadratic terms and cone duals)
```

A multiplier that points at an infinite bound is a violation of its own
size. Column multipliers are the reduced costs `c_j − A_j · y`, recomputed
from the model. A reduced cost is a sum whose terms can cancel, so its size
is judged against the size of its terms: `dual_feasible` reads each
column's violation divided by `d`. With terms near 1e12 an absolute 1e-7
is below a double's rounding, and that test refused 1070 of 4734 optima of
LPs scaled by up to 1e6 (`bench/measurements/02-411/`, `02-443/`). A
reduced cost excused this way still adds `w · (v − bound)` to the gap when
its bound is finite, and counts in `dropped_terms` when it is not. A row activity is a sum whose terms can cancel, so its
distance from a bound is judged against the size of its terms. This scale
cannot hide a wrong answer: a row excused at distance `d` still adds `w · d`
to the gap (`bench/measurements/02-170/`).

**Gap.** Every multiplier, including those under `tol`, adds `w · bound` to
the dual objective, where `bound` is the one its sign points at. The gap is

```
gap = |primal_objective − dual_objective| / (1 + |primal_objective| + |dual_objective|)
```

with both objectives in the scale, as in PDLP and HiGHS. `dual_feasible` is
the dual violation and the gap both within `tol`. `P − D` equals
`sum_v w_v (v − bound_v)`, and on a point feasible only within `tol` some
terms are negative. `gap_positive` and `gap_negative` report the two
halves. `gap_positive` bounds `P − P*` whatever the negative half is, and
neither half decides anything. A multiplier pointing at an infinite bound
leaves the sum incomplete (`gap_certified`), and `certified_suboptimality`
then charges `|w|` times how far that column can move alone, a lower bound
on `P − P*`. Where that distance is infinite the column is counted in
`unquantified_rays`. In a model with no quadratic rows and no cones, a
column with a diagonal `q > 0` in `Q` and nothing off the diagonal is
charged `w²/(2q)` when that minimiser lies in its box
(`bench/measurements/02-293/`).

**Certificates through quadratic rows.** `jaos_check_certificate` bounds
`y'Ax + ½ x'Hx` over the column bounds, with `H` the sum of the rows'
matrices times their multipliers. A fixed column's terms are read at its
value. A column that is alone in `H` takes the larger of its two bounds'
values and its peak when the peak lies between them. Columns joined by
cross terms form a block, factored densely with diagonal pivots. A pivot
at or under `tol` times the block's largest diagonal entry ends the
factor, and the columns left are judged by their bounds. The certificate
is refused when what is left of the block has a diagonal entry under
`-tol` times that largest entry or an off-diagonal one over `tol` times
it, since `H` then curves upward somewhere, and when a block has more
than `CHECK_CURVE_BLOCK` (3000) columns. The pivoted columns of a block
are bounded as if they were free, so a block's bound can be loose
(`bench/measurements/02-444/`). `CHECK_CURVE_BLOCK` is not swept: it is
`CONIC_QC_DENSE`, the most columns one dense factor takes.

## Presolve's tolerances

Defined in `src/presolve.c` and `src/aggregate.c`. Presolve runs on the
model as loaded, before `sx_init` scales it, so these are magnitudes in the
caller's units.

| Name | Value | What it decides |
|---|---|---|
| `PRESOLVE_ROUND_ULPS` | 8 | Whether a residue left by a running difference is a number, as this many `DBL_EPSILON` times the scale that produced it. Four sites read it: the solve's entry (`jm_box_inverted`), the singleton row's fold, the emptied row and the frozen row, plus a postsolve debug assertion. No feasible gate model leaves a residue between 0 and 3.69e8 ulps, so 1 to 256 give the same results; 8 matches `ps_side_tol` (`bench/measurements/02-09/`) |
| `PRESOLVE_IMPLIED_FREE_ULPS` | 8 | The window, in `DBL_EPSILON` times `max(1, \|b\|, traffic) / \|a_ij\|`, by which a singleton column's implied box must sit inside its own box to be substituted out. It declines at exact equality, since a wrong yes drops a real bound. Only 0 reads differently, and it costs `d2q06c` 2.2x (`bench/measurements/02-12/`) |
| `AGG_ROW_MAX` | 3 | The longest equality the aggregator substitutes a column out of; longer rows spread fill. 3 is the longest that passes all four gates; 4, 5 and 8 each put an instance past 2x. Models with integer columns are not aggregated (`bench/measurements/02-285/`, `bench/measurements/02-301/`) |
| `AGG_PIVOT_REL` | 0.5 | How large the substituted coefficient must be against its row's largest, so the multipliers stay at most 2. With rows of 3 only 0.5 passes all four gates; the pilot family moves erratically with it (`bench/measurements/02-285/`) |
| `AGG_FILL_MAX` | 8 | The largest Markowitz count a substitution may have; the smallest wins. 16 and 32 cost more and put instances past 2x (`bench/measurements/02-285/`, `bench/measurements/02-301/`) |
| `AGG_PASSES` | 8 | Cap on the aggregator's passes, a safety stop. Not swept |
| `AGG_IMPLIED_FREE_ULPS` | 0 | The aggregator's implied-free window. At 8 it substitutes nothing on stocfor3 or cycle, whose flow rows imply the bound exactly; an exactly implied bound is redundant (`bench/measurements/02-285/`) |
| `AGG_CANCEL_ULPS` | 8 | An entry within this many `DBL_EPSILON` of the sum of every term that has gone into it is dropped as zero. Measured against its last two terms alone, `scorpion` kept entries of 3.65e-17 that forced columns to 0 (`bench/measurements/02-550/`). Not swept |
| `AGG_WIDE_FILL` | 16 | The largest Markowitz count in the aggregator's second stage, which takes equality rows of any length. 8, 12 and 24 read 0.968x, 0.954x and 0.922x on Netlib with a share of 0.05, but 12 puts `greenbea` at 2.6x and 24 `cycle` at 4.8x (`bench/measurements/02-550/`) |
| `AGG_WIDE_SHARE` | 0.1 | The second stage stays only if it removes this share of the rows the first left, and does not start when fewer are equalities (`bench/measurements/02-550/`) |
| `AGG_WIDE_PIVOT` | 0.01 | In the second stage a row may prove a column implied free only when the column's coefficient there is at least this share of the largest the row's sum has met. Not swept |
| `AGG_TRUST` | 1e-6 | A coefficient below this share of the terms that made it is not substituted on. Not swept |
| `PRESOLVE_COLUMN_SHARE` | 0.1 | The column passes stay only if they remove this share of the rows and columns left. Of the Netlib and Kennington models they shrink, the seven that lose a tenth or more read 0.72x in geometric mean, and the rest only move the simplex's path (`bench/measurements/02-529/`) |
| `JM_PRESOLVE_COLUMN_PASSES` | 4 | The most times the column passes run, each after the older reductions settle. Not swept |
| `PRESOLVE_IMPLIED_PIVOT` | 0.01 | The share of its row's largest coefficient an entry needs to imply a bound on its column. Not swept |
| `PRESOLVE_DUAL_SLIP` | 1e-9 | How far rounding may move the reduced cost a column is sent to its bound by. Not swept: held at the dual tolerance |
| `JM_PRESOLVE_ROUNDS` | 16 | Cap on presolve's rounds, a safety stop. On the standard set the removals stop changing at 16 and the cost is flat |

Every presolve window scales by the row's traffic, never by one bound's size
(`bench/measurements/02-72/`). `cur_rl` and `cur_ru`, a row's bounds as
columns leave it, use a Neumaier accumulator, so they carry no drift and
eight ulps needs no term for the count of columns removed
(`bench/measurements/02-76/`). Widening a window to cover a value already
wrong was refused: it published a point 7.5 times `CHECK_TOL` outside two
rows (`bench/measurements/02-73/`). The simplex's `compute_primal` and the
published objective are compensated sums for the same reason
(`bench/measurements/02-78/`, `bench/measurements/02-79/`).

`ps_side_tol` judges whether a row's activity range makes it infeasible,
forced or redundant, one side at a time: the minimum activity against the
traffic of the terms that make it, the maximum against theirs, so a huge
bound on one side does not widen the other's test
(`bench/measurements/02-496/`). It keeps its own literal 8: routed through
`PRESOLVE_ROUND_ULPS` at 64 it made `pilot` INFEASIBLE
(`bench/measurements/02-04/`, `bench/measurements/02-09/`). Presolve has no
bound tightening; all six variants built returned INFEASIBLE on feasible
models (`bench/measurements/02-04/`).

## The writers' numbers

None of these decides an answer.

| Name | Value | What it decides |
|---|---|---|
| the digit count | 15, then 16, then 17 | Significant digits `wr_num` prints: 15 or 16 when `strtod` reads them back exactly, else 17, which always does. `src/write.c` asserts it |
| `NAME_LEN` | 256 | `JAOS_NAME_MAX + 1`, the writer's name buffer; `lp_substitute` refuses a name that does not fit. Not swept |
| `NUM_LEN` | 32 | Buffer for a written number of seventeen digits, sign, point and exponent |
| `LP_WRAP` | 72 | Column at which `jaos_write_lp` breaks an expression, for a person reading the file |

## Acceptance, for the Netlib gate

An instance is accepted when `|obj − ref| <= 1e-6 · max(1, |ref|)` against
Koch's reference values [22], with the checker green in the model's units.
A test that pins a large objective absolutely is stricter than the gate.

## The exact arithmetic and the verifier

These are capacities. They decide whether an operation or a block fits,
and no setting of them changes an answer.

| Name | Value | What it decides |
|---|---|---|
| `JM_EXACT_LIMBS` | 4096 | The most 32-bit limbs one number of `src/exact.c` may grow to (131072 bits) unless `jaos_set_exact_limbs` or the option `exact_limbs` says otherwise. A number holds only the limbs its size needs, so the budget costs nothing until a number reaches it. It is twice the largest Hadamard bound of the 94 Netlib bases, 65136 bits on `pilot87`, so a product of two numbers that size still fits, and no proof of the 94 reaches it (`bench/measurements/02-485/`) |
| `JM_EXACT_LIMBS_MOST` | 2^26 | The largest budget `jaos_set_exact_limbs` takes: one number of 256 MiB. Not swept |
| `NAT_INLINE` | 2 | Limbs a number holds in place, with no heap: a 64-bit integer fits, so a number made from a double's mantissa, a count or a small constant never allocates and never fails. Not swept |
| `NAT_BASE` | 2^32 | The radix of a limb. Arithmetic |
| `NAT_WORDS` | 8 | Limbs from which products and divisions work on 64-bit words. Of 8, 16 and 32, 8 is fastest at every size from 8 limbs up to 24 (`bench/measurements/02-537/`) |
| `NAT_STACK` | 64 | Words of room a product or a division takes on the stack before it asks the heap. Not swept |
| `NAT_HEAD` | 124 | Leading bits the steps of a greatest common divisor are read from, so its cofactors fit 62 bits. Arithmetic |
| `NAT_TENS` | 304 | Decimal digits written or read one word at a time; longer numbers are split in halves. A multiple of the 19 that fit a word. Not swept |
| `WORDS_KARATSUBA` | 32 | Words from which a product is split by Karatsuba's rule. 16, 24, 32 and 48 read within 10% of each other from 16 words to 8192 (`bench/measurements/02-537/`) |
| `JM_WORDS_SPLIT` | 48 | Words from which a division is split in two. 24, 48 and 96 read within 10% of each other past 256 words, and 24 loses at 32 (`bench/measurements/02-537/`) |
| `JM_EXACT_MEMORY` | 512 | The MiB one block may hold unless `jaos_set_exact_memory` or the option `exact_memory` says otherwise: the digits of its solution while it is lifted, or the table and the limbs of a small block's elimination. On the 94 Netlib models no block reaches it (`bench/measurements/02-526/`), and on Maros-Meszaros `cont-201` and `dtoc3` do (`bench/measurements/02-536/`) |
| `JM_EXACT_MEMORY_MOST` | 2^20 | The most MiB `jaos_set_exact_memory` takes, 1 TiB. Not swept |
| `VERIFY_BLOCK_WORK` | 2^40 | The most products one solve of a block may take at the default memory, and past it times the square of the memory over the default, rounded up: of words modulo the prime while it is lifted or of limbs in a small block's elimination. On the 94 Netlib models no block reaches it: before 02-526 the elimination took 8.0e11 on `pilot-ja` and stopped here on `d2q06c`, `pilot` and `pilot87`, which now prove in 2 to 15 seconds (`bench/measurements/02-485/`, `02-526/`) |
| `VERIFY_LIFT_ROWS` | 24 | Rows from which a block is solved by lifting and not by elimination. Of 2, 8, 16, 24, 48 and 96 over 39 Netlib models and 7 exact MIPs, 2 to 48 read within 2% of each other and 96 takes 11% to 24% more (`bench/measurements/02-526/`, `sweep.txt`) |
| `DIXON_PRIME` | 2^61 - 1 | The prime the lifting solver factors a block modulo: a Mersenne prime, so a product reduces by shifts, and the largest of them that leaves room to add 32 products in 128 bits. Arithmetic |
| `DIXON_DIGIT` | 61 | Bits of one digit of the lifted solution. Arithmetic |
| `DIXON_LEAF`, `DIXON_SIDE` | 64, 8 | Digits turned into an integer one at a time, longer runs being split in halves, and the columns whose digits are gathered at once, a cache line of them. Not swept |
| `DIXON_FOLD` | 32 | Products of two residues added before they are reduced. 64 would still fit in 128 bits. 8, 32 and 60 read within the noise of the sweep (`bench/measurements/02-526/`, `sweep.txt`) |
| `DIXON_DENSE` | 0.3 | Share of nonzeros past which the rest of a block is factored as a dense matrix. 0.1, 0.3, 0.6 and 2.0 read within the noise of the sweep on the 39 models (`bench/measurements/02-526/`, `sweep.txt`) |
| `DIXON_COLUMNS` | 4 | Shortest columns a pivot of the factorization is picked from, by Markowitz's count. 1, 4 and 16 read within the noise of the sweep (`bench/measurements/02-526/`, `sweep.txt`) |
| `DIXON_FIRST` | 12 | Digits lifted before the first try at reading the solution back; each failed try lifts half as many again. 4, 12 and 32 read within the noise of the sweep on 35 models; on the four longest 32 takes 22% more than 12 (`bench/measurements/02-526/`, `sweep.txt`) |
| `DIXON_MARGIN` | 64 | Bits by which a fraction read back from its residue must fall short of the modulus. A wrong fraction passes with chance about 2^-64, and the solution is then checked over the integers, so it decides no answer. Not swept |
| `EXACT_PIVOT_CAP` | 1000 | Exact pivots, flips and shifts `jaos_set_exact` may take to repair one basis. The largest repair on the standard 94 took 82 pivots (`bench/measurements/02-358/`). Not swept |
| `EXACT_MIP_FRACTION` | 1e-6 | How far from a whole number a node's floating-point value must be for the exact tree of a MIP to branch on it. It decides no answer: a node with every value nearer is solved exactly, and branches on the exact values. Also the least a side of a branching score counts. Not swept |
| `EXACT_MIP_NEAR` | 1e-6 | How near the incumbent, relative to it, a node's floating-point objective must come for the exact tree to try to close it by an exact bound, and to fix columns at. It decides no answer, only where the exact arithmetic runs. Not swept |
| `EXACT_MIP_CLOSE` | 1e-9 | How near the incumbent, relative to it, a node whose exact bound falls short must come to be solved exactly instead of branched on. At `EXACT_MIP_NEAR` every node of `drayage-25-23` was solved exactly, 0.2 s each, for a gap of 4e-8; 1e-8, 1e-9 and 1e-10 take the same nodes (`bench/measurements/02-561/`) |
| `EXACT_MIP_PRE_PASSES` | 10 | Passes of the exact tree's presolve. Not swept |
| `EXACT_MIP_PRE_LOWER` | 1e-3 | The least share a coefficient must lose for the exact presolve to lower it. Not swept |
| `EXACT_MIP_PRE_COST` | 20 | Entries a pass of the exact presolve may read, for each nonzero of the model. Not swept |
| `EXACT_MIP_GRID_HALVES`, `EXACT_MIP_GRID_TENTHS` | 2^53, 10^15 | The most parts a lowered coefficient may have, in binary and in decimal data. The parts of a unit start at `EXACT_MIP_CUT_HALVES` or `EXACT_MIP_CUT_TENTHS` and grow until this bound: a double holds the first exactly and prints the second back. With parts of 2^-20 alone the root of `drayage-25-23` stayed 4e-8 short of its optimum (`bench/measurements/02-561/`) |
| `EXACT_MIP_IMPLIED` | 4 | Passes over the rows that derive a side for the columns with none, before the exact tree of a MIP starts. It decides no answer: a column left without a side sends its nodes to the exact simplex. Not swept (`bench/measurements/02-523/`) |
| `EXACT_MIP_DUAL_BITS` | 30 | Bits a node's duals or ray keep in the first try at its exact bound, so its sums stay in 64-bit numbers. Any duals give a valid bound; when the first does not close the node, the duals as they are get a second try. They are also the ones that fix columns by their reduced costs. Not swept (`bench/measurements/02-524/`) |
| `EXACT_MIP_CUTOFF` | 1e-7 | How far past the incumbent, relative to it, a node's dual simplex must go before it stops early. Its duals then close the node exactly; when they do not, it is solved to the end. Not swept |
| `EXACT_MIP_HEAVY` | 1e9 | Work units the exact root's linear program gets from the incumbent's basis. Past them it starts from no basis, and the tree prices its nodes by dual Devex. The cut rounds stop at one dearer than the root where the root's program costs more than this from the basis it was solved from (`bench/measurements/02-561/`). `qap10` is proved in 78 s; Devex on every tree takes `bell5` from 9,237 nodes to 267,107 (`bench/measurements/02-552/`) |
| `EXACT_MIP_OPEN_DEPTH` | 20 | Branches that went down a side with no bound, on one path of the exact tree of a MIP, before the tree looks for the integer combinations its rows hold and starts again with them. 10 leaves the same 4 of 9,911 random models unfinished in 2 s and takes 3% fewer nodes (`bench/measurements/02-556/`) |
| `EXACT_MIP_OPEN_FORMS` | 10 | How often the exact tree may start again with more combinations. Not swept |
| `EXACT_MIP_SCOUT` | 1000 | Nodes the exact tree may take to split sets, semi-continuous columns and indicator rows alone, in search of a direction and a point that prove a model unbounded. Past them the ordinary tree runs. Not swept |
| `EXACT_MIP_POINT_BITS` | 26 | Bits a node's point keeps where the exact tree of a quadratic MIP takes the objective's slope. The slope at any point gives a valid bound, short of the best one by the square of the rounding. Not swept (`bench/measurements/02-527/`) |
| `QP_PIVOT_CAP` | 100000 | Exact pivots a quadratic program may take. The most on Maros-Meszaros is 2638, on `stadat1`, and 452 on the rest (`bench/measurements/02-527/`, `02-537/`). Not swept |
| `QP_WORK` | 2^40 | Products one solve of a quadratic program's optimality system may take, as `VERIFY_BLOCK_WORK`. Not swept |
| `QP_NEAR` | 1e-6 | How near a side, relative to it, a column or a row of the floating-point answer must be for the exact solve to start with it there. It decides no answer, only how many pivots follow. Not swept |
| `QP_REST_BITS` | 20 | Bits of the value a column takes when the optimality system does not determine it. Any value works; a short one keeps the numbers small. Not swept |
| `QP_DRIFT_BITS`, `QP_LIFT` | 12, 2^-10 | The size of the changes to costs and sides that make the first guess optimal: twice what it misses plus `QP_LIFT`, rounded up to `QP_DRIFT_BITS` bits and spread by up to 2 so that few of them tie. The walk takes them back to nothing, so they decide no answer. Not swept |
| `QP_TIE` | 1e-9 | How near two steps of that walk must be for the exact numbers to order them. Not swept |
| `PSD_SHIFTS` | 1e-5 to 1e-11 | Shifts the floating-point proof of convexity tries on the scaled matrix: it holds when the factor of the shifted matrix, with every rounding bounded, misses it by less than the shift. Not swept (`bench/measurements/02-527/`) |
| `PSD_PAIR_SHIFTS` | 1e-14 to 1e-23 | Shifts the proof of convexity tries in pairs of doubles when double precision fails. `cvxqp1_l`, whose scaled matrix has eigenvalues down to 3.5e-14 beside its null ones, proves at the first, missed by 1.7e-26 (`bench/measurements/02-538/`). Not swept |
| `PSD_PAIR_UNIT` | 2^-98 | Relative error one step of a pair's sum of products is charged. The sum and the product used err by under 2^-102 each (Joldes, Muller and Popescu, 2017), so it leaves a margin of 16 |
| `PSD_PAIR_WORK` | 2^34 | Products past which the factor in pairs is not tried, a few minutes of it. Not swept |
| `PSD_WORK` | 2^36 | Products one solve of the proof that the rest of a singular piece follows from its independent part may take, as `VERIFY_BLOCK_WORK`. Not swept |
| `PSD_EXACT_SMALL`, `PSD_EXACT_MOST` | 8, 160 | Rows up to which convexity is proved by eliminating a piece of the matrix over the rationals at once, and up to which it is when the other proofs fail. Not swept |
| `CONE_STEPS` | 1e-8 to 1e-4 | How far inside its bounds, rows and cones a conic model is moved so that its floating-point answer, rounded and corrected, holds exactly; the next one is tried when one fails. The distance between the two exact bounds follows it. Not swept (`bench/measurements/02-528/`) |
| `CONE_GAP` | 1e-3 | The widest relative distance between the two exact bounds of a conic model that still counts as an optimum. Not swept |
| `CONE_POINT_BITS` | 40 | Bits a value of the floating-point answer keeps in the exact point and multipliers. Not swept |
| `CONE_FIRM` | 1e-5 | Share of the largest multiplier past which an inequality row's may be moved to correct the rest. Not swept |
| `CONE_LONG_ROUNDS`, `CONE_LONG_END` | 80, 1e-280 | Rounds of floating-point correction the second try may take, and the residual at which it stops. `qssp60` needs its residual under 1e-76 and `qssp180` under 1e-230, and each round gains 5 or 6 digits (`bench/measurements/02-538/`). Not swept |
| `CONE_NUDGE` | 1e-3 | What the sides of the least-norm linear program move by when its first basis leaves an equality row to its slack, so that none can. Without it CBLIB's six larger `sched` models get no exact point (`bench/measurements/02-537/`). Not swept |
| `CONE_ROUNDS`, `CONE_RIDGE` | 5, 1e-12 | Rounds of floating-point correction, and the ridge on the scaled normal matrix they solve. They decide no answer: what they leave is solved exactly. Not swept |
| `CONE_WORK` | 2^38 | Products the exact correction may take, as `VERIFY_BLOCK_WORK` |
| `EXACT_MIP_CUT_ROUNDS` | 6 | Root rounds of the exact tree that take Gomory cuts beside the others, while an optimum is known. With Gomory cuts alone, of 0, 3, 6, 10 and 20 on 18 MIPLIB 3 instances, 0 takes 149,882 nodes and 20.8 s in all, 3 takes 82,952 and 14.8, 6 takes 47,382 and 16.5, and 10 and 20 save no more nodes worth their time (`bench/measurements/02-524/`, `rounds.txt`). With the cuts of `02-539/` 12 rounds read within the noise of 6 on 14 models |
| `EXACT_MIP_CUTS` | 20 | The most Gomory cuts a round derives exactly, the deepest by a floating-point guess first. Not swept |
| `EXACT_MIP_CUT_AWAY` | 0.01 | How far from a whole number a column's value, and the right side of the row a cut comes from, must be. As `MIP_CUT_AWAY`. Not swept |
| `EXACT_MIP_CUT_WEIGHT` | 24 | Bits the row multipliers of an exact cut keep. The cut is valid at any value. Not swept |
| `EXACT_MIP_CUT_BITS` | 17 | Bits the coefficients of an exact cut keep; its right side pays for the rounding, so it is valid at any value. Of 14, 17 and 20 on 18 MIPLIB 3 instances, 17 takes the fewest nodes and the least time, and `bell5` closes in 60 s at 17 and 24 and not at 14 or 20 (`bench/measurements/02-524/`, `bits.txt` and `hard.txt`) |
| `EXACT_MIP_CUT_DEPTH`, `EXACT_MIP_CUT_DEEP` | 1e-4, 1e-6 | The least distance from the relaxation's point a guessed Gomory cut or a hull cut must have, and the least any cut must keep once it is derived and rounded. A cut over 20,000 columns has a norm past 100, and at 1e-4 `supportcase6`'s were dropped (`bench/measurements/02-539/`). Not swept |
| `EXACT_MIP_CUT_WHOLE` | 2^24 | The largest coefficient of a cut written in whole multiples of one number, with no rounding. Not swept |
| `EXACT_MIP_CUT_HALVES`, `EXACT_MIP_CUT_TENTHS` | 2^20, 10^6 | Parts of a unit the right side of such a cut is rounded down to when it has a continuous column, in binary and in decimal data. Not swept |
| `EXACT_MIP_CUT_PARALLEL` | 0.5 | The largest cosine between two cuts of one round. `MIP_NET_PARALLEL`'s value. Of 0.1, 0.5 and 0.9 on 15 models, 0.1 takes `p200x1188c` from 475 nodes to 3,379, and 0.9 gains on the networks and loses on `sp150x300d`, `irp` and `blend2` (`bench/measurements/02-539/`, `sweep.txt`) |
| `EXACT_MIP_MIR_ROUNDS` | 100 | The most cut rounds at the root. `MIP_NET_ROUNDS`'s value. `p200x1188c` takes 59 to 96 and `exp-1-500-5-5` 63 to 76 (`bench/measurements/02-539/`). Not swept |
| `EXACT_MIP_MIR_CUTS` | 200 | The most cuts of aggregated rows a round derives. `MIP_NET_CUT_CAP`'s value. 50 reads within the noise of the tree on 15 models, but on `app1-1`, 609 nodes against 87 (`bench/measurements/02-539/`, `sweep.txt`) |
| `EXACT_MIP_MIR_STALL`, `EXACT_MIP_MIR_IDLE` | 1e-4, 3 | The root's rounds end after this many in a row that lift the bound by less than this share of it. 10 idle rounds take fewer nodes on 7 of 15 models, more on one, and no less time (`bench/measurements/02-539/`, `sweep.txt`) |
| `EXACT_MIP_HULL_ROUNDS`, `EXACT_MIP_HULL_KEEP` | 20, 10 | A round in which one row in 10 gives a hull cut does not count as idle, for the first 20. `MIP_HULL_ROUNDS` and `MIP_HULL_KEEP`'s values: the bound of `neos-3381206-awhea` does not move for six rounds and closes the model after 20 (`bench/measurements/02-539/`). Not swept |
| `EXACT_MIP_PARITY` | 100 | Words the reduction modulo 2 may touch, as a multiple of the model's size. `MIP_PARITY_WORK`'s value. Not swept |
| `EXACT_MIP_LOCAL_CUTS`, `EXACT_MIP_LOCAL_ROUNDS` | 4, 1 | The most cuts a node of the exact tree takes, and the times it tries. With none `binkar10_1` does not close in 150 s and `bell5` takes 23,079 nodes against 10,813; 20 cuts read as 4 (`bench/measurements/02-539/`, `sweep.txt`) |
| `EXACT_MIP_LOCAL_TRIAL`, `EXACT_MIP_LOCAL_PAYS` | 50, 0.25 | The nodes cuts are tried at before they can be stopped, and the share of what branching lifts the bound by that they must lift it by, or of the nodes they must close. `MIP_NODE_MIR_TRIAL` and `MIP_NODE_MIR_PAYS`'s values. Not swept |
| `EXACT_MIP_RELIABLE` | 4 | Readings of a column, on each side, under which it is tried by the dual simplex before it is branched on. `MIP_RELIABILITY`'s value. With no trials `p200x1188c` takes 8,603 nodes against 475; `irp` and `exp-1-500-5-5` take fewer (`bench/measurements/02-539/`, `sweep.txt`) |
| `EXACT_MIP_PROBED` | 8 | The most columns tried at a node. `MIP_STRONG_CANDIDATES`'s value. Not swept |
| `EXACT_MIP_PROBE_CAP` | 1.5 | The work a trial may take, as a multiple of the mean of the tree's solves. `MIP_PROBE_CAP`'s value. Not swept |
| `EXACT_MIP_PRIOR` | 2 | Readings the floating-point tree's pseudocosts count for. At 4, the most that still tries nothing again, `app1-1` goes from 87 nodes to over 85,000; at 1 and 2 the 10 models read close. Without them `neos-3083819-nubu` takes 9,975 nodes against 5,453 (`bench/measurements/02-539/`, `prior.txt`) |
| `MIR_PATH` | 6 | Rows the exact tree's root adds to the one a cut starts from. `MIP_MIR_AGGREGATE`'s value. At 0 `sp150x300d` does not close in 150 s, and the root bound of `app1-1` stops at -19.7 against -7.3 (`bench/measurements/02-539/`, `sweep.txt`) |
| `MIR_DIVISORS` | 8 | Coefficients tried as the divisor of a combination of rows. `MIP_MIR_DELTAS`'s value. Not swept |
| `MIR_NEAR`, `MIR_AWAY` | 1e-9, 1e-5 | How far from its side a term must be to count as away from it, and how far from a whole number the right side of a combination must be. Exact arithmetic makes a right side near a whole number safe, and `MIP_CUT_AWAY`'s 0.01 would lose the cuts of a flow under a large capacity. Not swept |
| `MIR_DEPTH`, `MIR_SHARE` | 1e-6, 1e-3 | What a guessed cut must be violated by, over its norm and over its largest coefficient. Not swept |
| `MIR_LAMBDA` | 1e6 | As `MIP_MIR_LAMBDA` |
| `MIR_GAIN` | 1e-9 | As `MIP_MIR_FLIP_GAIN` |
| `MIR_WORK`, `MIR_WORK_MOST` | 4000, 2 * 10^8 | Entries a round of the search may touch, as a multiple of the model's size, and the most on any model. At 40 the search reached a third of `exp-1-500-5-5`'s rows and its root bound stopped at 48,158 against 65,659 (`bench/measurements/02-539/`) |
| `JM_HULL_COLS`, `HULL_POINTS` | 8, 1024 | As `MIP_HULL_COLS` and `MIP_HULL_POINTS` |
| `HULL_PARTS`, `HULL_NEAR` | 64, 1e-6 | Denominators tried to write a hull cut's coefficients as fractions, and how near they must be. A cut that fits none is rounded to parts of 1024 and stays valid. Not swept |
| `TREE_HULL_COLS`, `TREE_HULL_POINTS` | 64, 2^20 | The widest row and the most points a checker lists for a `hull` record. Part of the proof format |
| `EXACT_MIP_LARGEST` | 2^53 | The largest whole number the exact tree may branch at or hold a column to, past which a double skips integers. A node that needs more ends the solve `numerical_error`. Arithmetic |

There is no `VERIFY_BOUND_MARGIN`: the width test it padded is gone, and the
verifier checks each operation instead (`bench/measurements/02-358/`).
`VERIFY_PROD_BITS` is under "The other constants".

## Branch and bound

The numbers and switches of `src/mip.c`, and two numbers of
`src/symmetry.c` (`SYM_MAX_DEPTH`, `SYM_LEAF_CAP`). `MIP_LOG_EVERY` and
`MIP_STEER_ROUNDS` are under "The other constants". The setters and options
that override them are in `docs/api.md`. Settings are read on MIPLIB 3, by
the geometric mean of work with every instance under 2x, and on the 2017
set at 1e10 work units by the sum of the primal and dual gaps; a cut family
pays there when it brings that sum to 0.95x. A heuristic that moves no node
count is judged by how early the first incumbent arrives. Network mode is
the root's cut mode for a model with many continuous columns under binaries
(`MIP_NET_MIN_COLS`).

| Name | Value | What it decides |
|---|---|---|
| `MIP_ROOT_CUT_DROP` | on | Lets a root cut leave the relaxation below a node where it does not bind. 0.799x the work on MIPLIB 3, none past 2x (`bench/measurements/02-202/`) |
| `MIP_COVER_LIFT` | off | Gives each cover cut Balas's lifted coefficients instead of extending it by every heavier item. The 2017 set reads 1.001x, short of 0.95x (`bench/measurements/02-298/`) |
| `MIP_NODE_MIR` | on | MIR cuts at every depth of a linear model's tree, over the node's own bounds and the rows whose columns are all integer and whose coefficients or sides are not all ±1 and whole (such a row gives no MIR cut). On those rows the MIR takes the two c-MIR steps the root keeps to rows with a continuous column: the best divisor halved up to three times, and each integer column inside its bounds measured from its other bound in turn. A node whose bound already reaches the incumbent gets none. `binkar10_1` closes at 5.2e9 work units where it stayed open at 1e10, and MIPLIB 3 reads 0.802x, none past 2x (`bench/measurements/02-474/`) |
| `MIP_NODE_MIR_TRIAL` | 50 | The nodes MIR cuts are tried at before `MIP_NODE_MIR_PAYS` can stop them. Not swept |
| `MIP_NODE_MIR_PAYS` | 0.25 | MIR cuts at the nodes stop for the rest of the tree once the bound they have lifted is no more than this share of what branching gained at the same nodes, each node's bound over its parent's. 02-474's census at 2e9 work units reads 1.0 to 1.4 on `binkar10_1`, 0.75 to 1.0 on `lseu`, 0.4 to 0.8 on `gen-ip054` and 0.27 to 0.63 on `p0282`, which all gain, and under 0.25 on `pk1`, `misc03`, `l152lav`, `bell5` and `blend2`, which lose (`bench/measurements/02-474/`). Not swept |
| `MIP_LATTICE` | on | On a small dense model of general integers whose tree outlives `MIP_LATTICE_NODES` nodes, starts the tree again on integer combinations of the columns: an LLL-reduced basis of the improving region at the incumbent, under the Dikin ellipsoid of the region's analytic center. Once that tree has spent the first tree's work, its bound must have passed the first tree's, or the tree starts again on the columns from the incumbent. `gen-ip054` closes at 1.4e9 work units where it stayed open at 1e11, its reduced tree at 6806.40 against the columns' 6778.42 after 5.5e7; on `gen-ip002` the reduced tree matches the columns' bound a node at twice the work a node, reads -4830.12 against -4829.17 after 5.3e7, and the columns' tree started again holds the optimum at 1e10 with the bound at -4804.32. No other model of MIPLIB 3 or MIPLIB 2017 has the shape (`bench/measurements/02-476/`, `02-478/`) |
| `MIP_LATTICE_NODES` | 1000 | The nodes the tree runs over the columns, and on until it holds an incumbent, before `MIP_LATTICE` shapes the region at its incumbent. With the check on the reduced tree's bound, `gen-ip054` closes at 1.36e9 with 1000, 1.34e9 with 5000, 1.58e9 with 10000 and 2.05e9 with 20000; `gen-ip002` holds its optimum at 1e10 with 1000, 10000 and 20000, its bound at -4804.32, -4804.83 and -4805.21, but with 5000 the check passes by 0.24 and it ends at -4771.08. Of 40 sub-models of the two at 2e9 work units, 24 close sooner or end with a better bound under 1000 than under 20000, 6 do worse and 2 trade bound for incumbent; the largest slowdown is `b_00`'s 1.38x on 1.8e7 work units, and at 1e10 `a_16` closes at 1.53x (`bench/measurements/02-478/`). Before the check a first phase of 1000 nodes lost `gen-ip002`'s optimum (02-476) |
| `MIP_LATTICE_COLS` | 100 | The most columns `MIP_LATTICE` takes on; the reduction costs about the cube of the count. The two models with the shape have 30 and 41. Not swept |
| `MIP_LATTICE_DENSITY` | 0.5 | The share of the matrix's entries that must be nonzero for `MIP_LATTICE`, which writes every row over every combination. `gen-ip054` fills 0.66 and `gen-ip002` 0.94. Not swept |
| `MIP_LATTICE_DELTA` | 0.99 | Lovász's condition in the LLL reduction. Not swept |
| `MIP_LATTICE_NEWTON` | 100 | The most damped Newton steps towards the region's analytic center. Not swept |
| `MIP_LATTICE_CENTERED` | 1e-6 | The Newton decrement at which the center is taken. Not swept |
| `MIP_LATTICE_RADIUS` | 1e-6 | The smallest ball, in column units, the region must hold around its Chebyshev center; a flatter region keeps the columns. Not swept |
| `MIP_LATTICE_ENTRY` | 1048576 | The largest coefficient the basis or its inverse may hold; a larger one keeps the columns. Taken after 1000 nodes, `gen-ip054`'s basis reaches 22 and `gen-ip002`'s 17 (`bench/measurements/02-478/`). Not swept |
| `MIP_LATTICE_SWAPS` | 1000000 | The most exchanges the LLL reduction may make before it gives up and the columns are kept. Not swept |
| `MIP_PUMP_GENERAL` | off | Gives the pump an extra column and two rows per general integer column, so the column's distance to its rounding counts wherever the rounding lies |
| `MIP_PUMP_ALWAYS` | off | Runs the pump at the root even when an incumbent exists |
| `MIP_RCFIX` | on | Once an incumbent exists, the root pulls an integer column's far bound in as far as its reduced cost allows. MIPLIB 3 reads 0.944x (`bench/measurements/02-335/`). Below the root of a linear model each node does the same with its own reduced costs, against the bound at which a node is pruned, and its subtree inherits the bounds, a column's new bound written over its last entry so that a general integer tightened again adds none; the orbital fixing does not read them as branchings. `mas76` closes at 8.1e9 work units where it took 1.95e10, and MIPLIB 3 reads 0.879x, none past 1.03x (`bench/measurements/02-475/`) |
| `MIP_RESTART` | off | Restarts the tree from the root once the root's reduced costs fix `MIP_RESTART_FRAC` of the integer columns (`mip-restart` in `bench/refusals.txt`). Network mode restarts whatever this says, keeping the first root's cuts (`bench/measurements/02-345/`) |
| `MIP_INT_TOL` | 1e-6 | How far a relaxation value may sit from an integer and count as integral, in the model's units; such a value is published rounded. A smaller value asks for more than the relaxation's own accuracy, and a larger one publishes fractional points. Not swept: no MIPLIB 3 instance comes near it |
| `MIP_CLIQUE_ROUNDS` | 4 | Rounds of clique cuts at the root. 0.97x the work on MIPLIB 3, none past 2x. Not swept beyond on and off |
| `MIP_ZERO_HALF_ROUNDS` | 0 | Rounds of zero-half cuts at the root (Caprara and Fischetti, pairs-and-bounds): integer rows alone, in pairs and in triples, halved with the bound rows that make every coefficient even. Off: at 1 to 4 rounds the cuts lengthen the trees and MIPLIB 3 reads 1.18x to 1.22x; the 2017 set reads 1.000x (`bench/measurements/02-31/`, `bench/measurements/02-298/`) |
| `MIP_ZERO_HALF_ROW_CAP` | 100 | The tightest candidate rows a zero-half round pairs. Not swept |
| `MIP_ZERO_HALF_TRIPLE_CAP` | 40 | The tightest candidate rows a round takes in triples. Not swept |
| `MIP_ZERO_HALF_CUT_CAP` | 50 | The cuts one zero-half round keeps, in enumeration order. Not swept |
| `MIP_FLOW_COVER_ROUNDS` | 5 | Rounds of flow cover cuts at the root (Padberg, Van Roy and Wolsey) on single-node flow sets, with variable upper bounds read from rows `x - u y <= 0`. 5 rounds read 1.000x on MIPLIB 3 and 0.989x on the 2017 set, and raise the root bounds of sp150x300d and p200x1188c (`bench/measurements/02-317/`). Other counts not swept |
| `MIP_FLOW_COVER_CUT_CAP` | 50 | The cuts one flow cover round keeps, in row order. Not swept |
| `MIP_HULL_ROUNDS` | 20 | Rounds of hull cuts at the root: for a short row with few integer points in its box, an LP over the listed points finds the most violated valid inequality, and its right-hand side is recomputed exactly. A row that is its own hull is skipped. It solves `neos-3381206-awhea` at the root, and MIPLIB 3 reads 0.984x (`bench/measurements/02-356/`). Not swept |
| `MIP_HULL_COLS` | 8 | The most columns a row may have for hull cuts. Not swept |
| `MIP_HULL_POINTS` | 1024 | The most integer points a row's box may hold for hull cuts; `neos-3381206-awhea`'s rows hold 576. Not swept |
| `MIP_HULL_KEEP` | 10 | A root round in which hull cuts reach at least one row in `MIP_HULL_KEEP` does not count as stalled (`MIP_MIR_MORE_STALL`). At 0 `neos-3381206-awhea` stops before its bound rises; with every such round `p0033` costs 1.9x (`bench/measurements/02-356/`) |
| `MIP_CONFLICTS` | on | Turns an infeasible node's Farkas proof into a permanent conflict row over the binaries the path fixed, after relaxing every fixing the proof does not need. Skipped with indicator rows or SOS sets. 0.924x the work on MIPLIB 3, none past 2x (`bench/measurements/02-31/`). A proof that needs a bound the nodes' reduced costs fixed gives no row: with those rows `markshare_4_0` keeps 3,424 conflicts against 1,788, its iterations cost 1.7 times as much and its tree reaches 428,665 nodes at 1e10 work units against 650,369 (`bench/measurements/02-475/`) |
| `MIP_CONFLICT_MAX` | 32 | The most binaries a conflict row may hold; a longer one prunes almost nothing. Not swept |
| `MIP_CONFLICT_GAP` | 1e-9 | The gap the proof must keep, relative to (1 + \|the rows' side\|), for a fixing to be dropped or the row written; below it the proof is rounding. Not swept |
| `MIP_DUAL_PROOFS` | 600 | The dual proofs a tree keeps from node relaxations its dual simplex stops at the incumbent; 0 is off (`jaos_set_mip_dual_proofs`). On `neos5` to its close 300, 600 and 1000 read 8.86e9, 8.45e9 and 8.88e9 work units, 209,875, 186,781 and 187,265 nodes; on `pk1` 6.37e9, 6.57e9 and 6.82e9 (`bench/measurements/02-500/`) |
| `MIP_PROOF_RANGE` | 1e8 | A proof whose coefficients on the integer columns span more than this ratio is not kept, Witzig, Berthold and Heinz's bound for dual proofs. Not swept |
| `MIP_PROOF_ROUNDOFF` | 1e-9 | A reduced cost under this share of the magnitude of its terms is read as roundoff: its term leaves the proof at its least value over the global bounds, which keeps the proof valid. Not swept |
| `MIP_PROOF_PASSES` | 4 | The passes a node reads its proofs in while their tightenings move other proofs; a later pass reads only the proofs a tightening moved. 02-482's prototype's count. Not swept |
| `MIP_PROOF_TRIAL` | 100 | The proofs the pool makes before `MIP_PROOF_PAYS` decides whether it stays. On MIPLIB 3 `stein45`'s first 100 cut and tighten under one each and its pool stops, where `neos5`'s and `pk1`'s stay (`bench/measurements/02-500/`). Not swept |
| `MIP_PROOF_PAYS` | 1.0 | The nodes cut and bounds tightened a proof must reach on average over the first `MIP_PROOF_TRIAL` for the pool to stay. Not swept |
| `MIP_PROOF_IDLE` | 200 | Stopped relaxations with no proof kept after which the pool stops; `bell5` makes none. Not swept |
| `MIP_PROOF_REREAD` | 1000 | The nodes after which every proof's activity, kept by updates as the box moves, is read again from its terms, so roundoff in the updates does not build up. Not swept |
| `MIP_PROOF_WINDOW` | 1000 | The nodes over which the pool's own work is set against the node relaxations' (`MIP_PROOF_SHARE`). Not swept |
| `MIP_PROOF_SHARE` | 0.5 | A pool that spends more than this share of a node relaxation's average work a node over a window halves, dropping the proofs unused longest. On `mas76`, whose proofs hold most of its 151 columns, the pool halves three or four times, to 75 or 37 (`bench/measurements/02-500/`). A test of the pool's work against the relaxations its cuts saved stopped `pk1`'s pool (8.50e9 against 7.86e9) |
| `MIP_PROOF_FLOOR` | 25 | A pool that would halve under this many proofs stops instead. Not swept |
| `MIP_SYMMETRY` | off | Runs the root's symmetry search (colour refinement, then partition backtracking) on its own. `MIP_ORBITAL` runs the same search, so this matters only with orbital branching off |
| `MIP_SYMMETRY_WORK` | 250 | The work the root's search may spend, as a multiple of (nonzeros + columns + rows); a search that runs out keeps the generators found, and runs again under `MIP_SYMMETRY_MORE` before the tree's first branch. At 250 every symmetric MIPLIB 3 instance finishes but misc06 and air03; 100 gives p0201 a poorer orbit, 0.943x against 0.835x (`bench/measurements/02-31/`) |
| `MIP_SYMMETRY_MORE` | 1000 | The cap of that second search, the same multiple. Under 250 the search on `assign1-5-8` finds the exchanges of its twin points and misses the exchange of its four groups of five, which takes 719 times the size; `neos-911970` takes 938, `misc06` 490 and `air03` 423, and every search on MIPLIB 3 and the 2017 set that finishes under 4000 finishes under 1000. Run before the first branch, it costs nothing on a model the root closes, as `air03` (`bench/measurements/02-477/`) |
| `MIP_SYMMETRY_FULL` | 5 | The cap of a third search, as a multiple of the work spent so far, when the second also ran out and its generators already put `MIP_SYMMETRY_CUTS` of the integer columns in orbits. `neos-950242` needs 4,792 times its size, about once its root's work: 9 generators over 0.61 of the columns become 23 over all. Run on every model whose second search ran out, `neos-1171448` spends 21,825 times its size and takes 3.1x, and `air05` 1.4x (`bench/measurements/02-572/`) |
| `MIP_SYMMETRY_CUTS` | 0.5 | Left unset, the cut depth reads 0 when the root's symmetries put at least this share of the integer columns in orbits of more than one column. The shares read 0.792 on `neos5`, 0.915 on `assign1-5-8`, 1.0 on `neos-911970` and 0.925 to 1.0 on MIPLIB 3's `misc03`, `misc07`, `p0201`, `rgn` and `stein27`, and 0.333 or less on every other model with symmetries in both sets (`mas76` 0.027). On `neos5` with the proofs, cuts to depth 1 already take 442,039 nodes against 230,307 at depth 0, and widen 113 branchings to an orbit against 264. MIPLIB 3 reads 0.982x geometric and 0.959x in total under the rule alone; the same cut depth 0 on every model reads 1.008x and `gt2` 2.25x, and on every model with generators `mas76` 1.47x (`bench/measurements/02-500/`) |
| `MIP_SYMMETRY_CLOSE` | 0.9 | The share of the integer columns in orbits of more than one from which orbital branching also reads the generators' conjugates (`SYM_CONJUGATES`). It takes `stein27`, `rgn`, `neos-911970`, `p0201`, `misc07`, `misc03` and `assign1-5-8`; `neos5` (0.79) and `mas76` (0.03) grow 3.6% and 9% more nodes with them (`bench/measurements/02-564/`) |
| `MIP_BRANCH_TIE` | 1e-9 | How close, relative to each other, two columns' branching scores must be for the one in more rows to win, on a model past `MIP_SYMMETRY_CLOSE`. Its columns come in groups with one score, and vertices of permuted files differ in the last digits. Not swept (`bench/measurements/02-572/`) |
| `MIP_ORBITAL` | on | Orbital branching and fixing (Ostrowski, Linderoth, Rossi and Smriglio): the zero side of a branch zeroes the binary's whole orbit under the node's stabiliser, and node entry zeroes every orbit the path zeroed. 0.835x the work on MIPLIB 3, none past 2x (`bench/measurements/02-31/`) |
| `SYM_MAX_DEPTH` | 64 | The levels of the first leaf's path the search revisits. Not swept |
| `SYM_CONJUGATES` | 16 | The most permutations orbital branching keeps, as a multiple of the generators found. `stein27` takes 1,875 nodes without conjugates, and 1,353, 981, 759, 739 and 693 at 4, 8, 16, 32 and 64, with the least work at 16 (0.56x); every other symmetric model closes its set under 4 (`bench/measurements/02-564/`) |
| `SYM_LEAF_CAP` | 64 | The leaves the backtracking under one alternative vertex may visit before giving it up. Not swept |
| `SYM_CLOCK_STRIDE` | 65536 | Adjacency entries a refinement pass keys between two reads of the clock, and vertices its sorts of the colour classes order between two reads; a class of this many vertices or more reads it once a merge pass. Without a time limit the clock is never read. Read once a pass, `square41`'s search ended 3.2 s past a 30 s limit on a loaded machine and `square47`'s 1.4 s; read every 65536 entries, both runs end at 30.5 s, the read and the exit included, at one read every fraction of a millisecond. Not swept (`bench/measurements/02-494/`) |
| `SYM_SORT_RUN` | 16 | The symmetry search sorts a vertex's keys by merging runs of this length, each sorted by insertion. The cells, the generators and the work are the same at any value; only the seconds move. On the searches of `k1mushroom`, `neos-3402294-bobin` and `air03`, the fastest of 4, 8, 16 and 32 changes from one to the next, 16 is within 3% of it on each and no value is more than 7% slower (`bench/measurements/02-519/`, `symsweep.txt`) |
| `MIP_CLIQUE_FIX` | on | At each node, a binary fixed to one value fixes the literals in conflict with it in the root's clique table (the all-binary rows' conflicts and probing's implications), cascading; a node holding both sides of a conflict is cut without a solve. With RINS on, MIPLIB 3 reads 0.735x in summed work and 1.002x in the geometric mean, and the 2017 set 0.994x (`bench/measurements/02-325/`) |
| `MIP_CLIQUE_ROW_CAP` | 64 | The largest literals of a row and side that feed the conflict graph; it bounds the work per row. Not swept |
| `MIP_GAP` | 1e-6 | The relative gap that closes the search: no open node beats the incumbent by more than `MIP_GAP * (1 + \|incumbent\|)`. Under `jaos_set_mip_gap_rule`'s relative rule the 1 drops out. Below the root of a linear model, a node's dual simplex stops once the Lagrangian bound of its duals closes the node by this test, and the cut-off child's pseudocost learns that bound; MIPLIB 3 reads 0.935x and `mas76` takes 0.68x the work (`bench/measurements/02-475/`). Not swept: every MIPLIB 3 instance closes with bound equal to incumbent |
| `MIP_CUT_ROUNDS` | 1 | Rounds of Gomory mixed-integer cuts at the root. Swept at 0 to 5: 1 has the best mean with every instance under 2x, and 2 and 3 put several past 2x. A later reading of 2 gave 1.111x (`bench/measurements/02-351/`); on every model 2 read 1.288x and 5 read 1.966x, `bell5` 7.5x and 68x (`bench/measurements/02-483/`) |
| `MIP_GOMORY_MORE` | 20 | On a model whose objective step finds implied integers, or in network mode where a longer row bounds a flow, and unless the rounds are set, the root's Gomory rounds go past `MIP_CUT_ROUNDS`, up to this many: a round runs while the one before lifted the bound by `MIP_GOMORY_MORE_STALL` and its cuts held at most `MIP_GOMORY_MORE_NZ` times the model's nonzeros. `MIP_MIR_MORE`'s value. `assign1-5-8` stops at the stall after 8 rounds, its root from 189.80 to 192.30 and its bound at 1e10 from 197.32–197.52 to 199.04–199.36 over five null readings; MIPLIB 3, where only `misc03` and `misc07` have implied integers and their first round lifts nothing, reads 0.996x (`bench/measurements/02-483/`) |
| `MIP_GOMORY_MORE_STALL` | 1e-4 | The share of (1 + \|bound\|) a round must lift the bound by for the next Gomory round to run; `MIP_MIR_MORE_STALL`'s value. `assign1-5-8`'s second to seventh rounds lift 5.7e-3 to 3.1e-4 of it and its eighth 8.6e-5. Not swept |
| `MIP_GOMORY_MORE_NZ` | 10 | The most nonzeros a round's cuts may hold, as a multiple of the model's, for the next Gomory round to run. `assign1-5-8`'s rounds hold 3.5 to 4.9 times its nonzeros; `csched007`'s first holds 18 and each after it 23 to 41: with five rounds a node costs 2.8 times as much and its bound at 1e10 falls from 306 to 302, and under the stall alone its root takes the whole 1e10 and reads 296 (`bench/measurements/02-483/`). Not swept |
| `MIP_GOMORY_ROUND_NZ` | 1.0 | The most nonzeros a root round's Gomory cuts may add, as a multiple of the relaxation's; past it the densest are dropped. On 02-508's nine models a first round added 9 to 129 times the relaxation's nonzeros, nearly all of them Gomory's. At 6e10 work units, 1 takes `bnatt500`, `comp21-2idx` and `peg-solitaire-a3` out of the root and 3 leaves `comp21-2idx` there; on MIPLIB 3, 0.5, 1 and 2 read 0.902x, 0.917x and 0.912x the work of the tree before 02-508, and no cap 0.952x. A cap of a tenth of the columns on each cut put `enigma` and `mod010` past 15x (`bench/measurements/02-508/`) |
| `MIP_CUT_AWAY` | 0.01 | A basic integer column is cut only when its fraction lies in `[AWAY, 1 - AWAY]`, since the cut divides by the fraction and its complement. Balas, Ceria, Cornuejols and Natraj's bound. Not swept |
| `MIP_CUT_DROP` | 1e-9 | A coefficient below `DROP` times the cut's largest is folded into the right-hand side through its column's bound, which keeps the cut valid; kept when that bound is infinite. Not swept |
| `MIP_CUT_SLACK` | 1e-15 | How far a cut's right-hand side is pulled back, in units of its span `1 + \|rhs\| + Σ_j \|a_j\| max(1, \|l_j\|, \|u_j\|)`. A rounded-up side can cut off the integer points on it and make a feasible model read infeasible; pulling back only keeps points. Over 20000 generated models checked by enumeration it removes every false infeasible. 1e-15 covers one rounding step; 1e-11 loosened the bound enough to lose `misc03` |
| `MIP_CUT_DYNAMISM` | 1e6 | The largest ratio of a kept cut's largest to smallest coefficient. Not swept: held |
| `MIP_CUT_DEPTH` | 3 | Nodes down to this depth get one round of Gomory cuts on their own relaxation, valid in their subtree. Swept from 0 to every node: 3 has the best mean (0.835x) with every instance under 2x |
| `MIP_NODE_CUT_CAP` | 4 | How many cuts a node below the root keeps, the most efficacious first; 0 is no cap. Swept at 0 to 16: 4 has the best mean with every instance under 2x at the default depth |
| `MIP_COVER_ROUNDS` | 4 | Rounds of knapsack cover cuts at the root. Swept from 0 to 8: 4 has the best mean (0.745x against Gomory alone) with every instance under 2x |
| `MIP_CUT_STALL` | 0.0 | A root round that moves the bound by less than this times (1 + \|bound\|) is the last; 0 stops only when a round adds nothing. At 1e-4 to 1e-2 every round it removed was worth its solve (`bench/measurements/02-202/`) |
| `MIP_NODE_CUT_STALL` | 0.0 | A node whose round moves its bound by less than this share gets no round under it; 0 never stops. Alone 2e-2 reads 0.816x, but beside the root-cut drop every value puts `enigma` past 2x and the drop alone reads better (`bench/measurements/02-202/`) |
| `MIP_MIR_ROUNDS` | 6 | Rounds of MIR cuts on the model's rows at the root. Swept from 1 to 12: 6 has the best mean (0.719x against none) and the curve is flat past it |
| `MIP_MIR_MORE` | 20 | The most MIR rounds outside network mode: past `MIP_MIR_ROUNDS` a round runs only while the one before lifted the bound by `MIP_MIR_MORE_STALL`, because some roots sit flat and then climb. MIPLIB 3 reads 1.005x and the 2017 gap sum falls from 16.80 to 16.54; 20 rounds without the rule put `gt2` at 2.5x (`bench/measurements/02-332/`) |
| `MIP_MIR_MORE_STALL` | 1e-4 | The share of (1 + \|bound\|) such a round must lift the bound by; `MIP_NET_STALL`'s value. Not swept |
| `MIP_MIR_STEPS` | 20 | The most rounds of the root's MIR over every row and cut, with complementation and divisor halving, on a copy of the relaxation. Not swept |
| `MIP_MIR_STEPS_LIFT` | 0.1 | Those rounds stay only if they lift the bound by this share of what the root's cuts had lifted, and the first of them has to on its own. Of MIPLIB 3 and the 30 of 2017 it keeps them on `mod008` and `binkar10_1` (`bench/measurements/02-551/`) |
| `MIP_LATE_ROUNDS` | 60 | The most rounds of the late root (`docs/methods.md`). At 30 `neos17`, `n5-3` and `nu25-pr12` read the same (`bench/measurements/02-570/`) |
| `MIP_LATE_WINDOW`, `MIP_LATE_STALL` | 5, 0.02 | The late root stops when this many rounds lift its bound by less than this share of all that the root's cuts have lifted. At windows of 3, 5 and 10 `neos17`, `n5-3` and `nu25-pr12` take 24, 32 and 20 times 1e9 work units to close, and the middle one decides nothing: `nu25-pr12`'s tree moves by a factor of two under any change. A stall of 0.005 changes nothing and 0.05 leaves `nu25-pr12` open (`bench/measurements/02-570/`) |
| `MIP_LATE_PACE` | 4.0 | The late root also stops when this many windows more, at the lift of the last one, would not reach the tree's bound. 8 reads the same and 2 leaves `nu25-pr12` open (`bench/measurements/02-570/`) |
| `MIP_LATE_SHARE`, `MIP_LATE_FLOOR` | 1.0, 20000 | The late root may cost this share of the root's work plus this many units per nonzero, column and row, and runs when the tree has spent as much. At the root of every model instead, 7 of MIPLIB 3's 24 go past 2x, `enigma` 7.0x. Shares of 0.5, 1 and 2 close the three models in 25, 32 and 36 times 1e9; floors of 5000 and 80000 leave `nu25-pr12` open (`bench/measurements/02-570/`) |
| `MIP_LATE_PARALLEL` | 0.8 | The largest cosine between two cuts of one kind that a round of the late root adds together. At 0.5 `mik-250-20-75-4` gives 400 cuts a round and 2 or 3 go in. With the tableau's rows, at 0.8 against 0.5 the forced root of `neos-911970` ends at 52.41 against 52.17, `mik-250-20-75-4` at -54039 against -53998, `roll3000` at 12421.9 against 12432.6 and `timtab1` at 578500 against 583761; at 0.95 they read 52.26, -54074, 12403 and 582800 (`bench/measurements/02-570/`) |
| `MIP_NODE_POOL_AFTER` | 100 | The nodes a tree takes before the pool of cuts that hold in the whole tree starts (`docs/methods.md`), and it also waits for the work a late root would wait for (`MIP_LATE_SHARE`, `MIP_LATE_FLOOR`). From the first node MIPLIB 3 reads 1.19x; from the hundredth with that wait 0.976x, the worst `blend2` at 1.26x, where without the wait it reads 2.44x (`bench/measurements/02-572/`) |
| `MIP_NODE_POOL_DEPTH` | 5 | The pool looks for new cuts at the depths that are a multiple of this. At every depth `neos-2978193-inde` spends 1.7 times the work and closes in the same one order of three (`bench/measurements/02-572/`) |
| `MIP_NODE_POOL_ROUNDS` | 5 | The most rounds of pool cuts at one node. With 2 `neos-911970` takes 1.7e10 to 3.0e10 work units in its three orders, with 5 5.8e9 to 1.6e10 (`bench/measurements/02-572/`) |
| `MIP_NODE_POOL_CAP`, `MIP_NODE_POOL_AGE` | 50, 80 | The cuts of one kind a round adds, and the nodes a pool cut may go without being violated before it is no longer read. Not swept |
| `MIP_NODE_POOL_SHARE` | 0.25 | The search for new pool cuts may cost this share of the rest of the tree's work. With no cap it takes two thirds of `app1-1`'s work, 23 times what the model took to close (`bench/measurements/02-572/`) |
| `MIP_NODE_POOL_TRIAL`, `MIP_NODE_POOL_PAYS`, `MIP_NODE_POOL_FEW` | 50, 0.2, 2 | The rounds of search after which the pool may stop, and the bound it must lift per unit of work, as a share of what branching lifts per unit of its own. At 25 and 0.3 `neos-911970` in order 2 stops at 0.24 and stays open. Where a search finds fewer than two cuts the share is 1: `neos5` finds one and reads 0.46, and with the pool on takes nine times the work and stays open; `bell5` finds 1.2 and reads 5, and takes 0.37x with it (`bench/measurements/02-572/`) |
| `MIP_NODE_POOL_STALL` | 1e-4 | The rounds at a node end once one lifts the bound by less than this share of (1 + \|bound\|); `MIP_NET_STALL`'s value. Not swept |
| `MIP_TABLEAU_NOISE` | 1e-10 | A coefficient of the tableau's row added up again from the model's rows is taken as cancelled at or under this times the sum of the sizes that went into it, and the column's bound pays for it. Not swept |
| `MIP_MIR_FLIP_GAIN` | 1e-9 | How much flipping an integer column to its other bound must raise a MIR cut's efficacy to be kept (Marchand and Wolsey's complementation), outside network mode on rows with a continuous column at the root and on every row the nodes cut (`MIP_NODE_MIR`). The 2017 gap sum falls from 14.19 to 13.48 and MIPLIB 3 reads 1.000x (`bench/measurements/02-357/`). Not swept |
| `MIP_MIR_DELTAS` | 8 | How many scalings a row's MIR cut tries beyond 1, taken from the fractional integer columns' coefficients. Not swept: a longer list only adds candidates the efficacy rule can reject |
| `MIP_MIR_ROUND` | 1e-9 | The rounding a MIR side's shifted right-hand side may carry and still be cut, `DBL_EPSILON` times its terms' magnitudes times their count. An understated fraction gives an invalid cut; 1e-9 keeps the coefficient error under 1e-7 after the 1 / (1 - f0) that `MIP_CUT_AWAY` caps at 100. Not swept |
| `MIP_MIR_AGGREGATE` | 6 | How many continuous columns a MIR aggregate may substitute out with other rows before it is rounded; 0 is the single-row form. Each step picks the column farthest from its bounds (in network mode the largest coefficient) and the row that leaves the least bound distance. Unguarded, every count put `gen` past 2x; behind `MIP_MIR_AGG_GAIN`, 6 reads 1.012x on MIPLIB 3 and 0.986x on the 2017 set (`bench/measurements/02-321/`, `bench/measurements/02-347/`) |
| `MIP_MIR_AGG_GAIN` | 1e-2 | How much a root round's aggregated MIR cuts must lift the bound, as a share of `1 + \|bound\|`, measured on a copy of the root LP; below it aggregation stops for the solve. A quadratic objective never aggregates, since its relaxations are cold barrier solves. 1e-4 keeps weak cuts that grow bell3a's and dcmulti's trees 1.6x to 1.9x, and 1e-3 puts khb05250 at 2.1x (`bench/measurements/02-321/`, `bench/measurements/02-349/`) |
| `MIP_MIR_LAMBDA` | 1e6 | The largest multiplier an aggregation step may use, and 1 / this the smallest, since a multiplier far from 1 makes the aggregate a difference of very different sizes. Not swept: held at `MIP_CUT_DYNAMISM` |
| `MIP_DIVE_HEURISTIC_DEPTH` | 0 | The deepest node the dive heuristic runs at; 0 is the root alone. At 1, 2 and 4 no node count moves and the work rises to 1.05x to 1.36x |
| `MIP_RINS` | 50 | How many relaxations a RINS dive may solve at a node, with the integer columns fixed where incumbent and relaxation agree; 0 is off. A quadratic objective takes 0, since its dives are barrier solves. 10, 50 and 200 read the same on MIPLIB 3; with clique fixing see `MIP_CLIQUE_FIX` (`bench/measurements/02-325/`) |
| `MIP_LOCAL_BRANCHING` | 0 | How many binaries the local branching tree may flip from the incumbent; 0 is off. 10 and 20 flips read 0.975x and 0.992x on the 2017 set and finish nothing (`bench/measurements/02-286/`) |
| `MIP_LOCAL_BRANCHING_SLOW` | 10 | The flips of the local branching that runs, when `--local-branching` is not set, once the node relaxations average more iterations than the root's first relaxation and than the relaxation's rows. On `n2seq36q` it starts at node 2 and reaches the optimum at node 5; 20 flips end at 52400 in 300 s. Always on at 10, it puts 15 of MIPLIB 3's 24 past 2x and reads the 2017 gap sum 1.000x (`bench/measurements/02-547/`). Not swept further |
| `MIP_LOCAL_BRANCHING_SLOWER` | 4 | How many times the root's first relaxation, and the relaxation's rows, the node relaxations must average in iterations for `MIP_LOCAL_BRANCHING_SLOW`'s local branching to start. `n2seq36q`'s first node takes 7.5 times its root's 3,371; at 1 the rule fires on `mod008`, `l152lav`, `dcmulti` and `misc06`, whose nodes take 1.02 to 1.3 times, and puts them at 2.3x to 3.8x their MIPLIB 3 baseline (`bench/measurements/02-547/`). Not swept further |
| `MIP_LOCAL_BRANCHING_SHARE` | 4 | The work one local branching tree may take, as a multiple of what the solve has spent until then, when `--local-branching` is not set. `n2seq36q`'s three calls take up to 3.1 times it and `irp`'s four up to 0.4; on `neos-2978193-inde` in order 2 one took 24 times it (`bench/measurements/02-572/`) |
| `MIP_LOCAL_BRANCHING_NODES` | 1000 | The node limit of one local branching tree, a small share of an instance's 1e10 units. Not swept |
| `MIP_START_NODES` | 1000 | The node limit of the tree that completes a partial MIP start. On p0201 with half its columns given it finds the optimum inside it. Not swept |
| `MIP_NODE_SELECT` | 1 | The open node the tree takes when it does not dive: 0 the lowest bound, 1 the lowest pseudocost estimate. With the bound every fifth pick the 2017 set reads 0.896x and MIPLIB 3 0.922x, none past 2x (`bench/measurements/02-286/`) |
| `MIP_ESTIMATE_BOUND_EVERY` | 5 | Under the estimate order, every this-many-th pick takes the lowest bound so the tree's bound keeps rising. 10 reads better on the 2017 set but leaves bell5 without an incumbent at twice its work; 5 finishes it |
| `MIP_RESTART_FRAC` | 0.2 | The share of integer columns the root's reduced costs must fix before `--restart` restarts the tree. 0.2 and 0.05 fired on none of the 2017 set. Held |
| `MIP_BATCH_MAX` | 64 | The largest round `mip_tree_batch` can ask the linear tree for: the size of the round's arrays and the most copies of the tree's relaxation a tree keeps, one per place in a round, from its first round to its end. A copy with its kept simplex state and factor takes about 110 to 150 bytes per nonzero and 1 kB per row and column, so the cap bounds that memory; the linear tree's `CT_BATCH_MAX`. Rounds of 8 cost 1.026x MIPLIB 3's work on one thread, and 8 threads run them 1.95x as fast as one (`bench/measurements/02-495/`, `bench/measurements/02-566/`). |
| `MIP_ROUND_NODES` | 4 | The nodes in a round when the tree chooses, and the most threads such a tree runs on. Rounds of 8 on 8 threads peak at 2.20x of one thread's memory over ten models and rounds of 4 on 4 at 1.43x, against a bar of 1.5x (`bench/measurements/02-570/`) |
| `MIP_ROUND_MIN_NODES`, `MIP_ROUND_TRIAL_WORK` | 20, 5e7 | The nodes past the root, and the work of their relaxations, that a tree solves one at a time before it may turn to rounds. They keep the small trees out, `p0201` and `khb05250` among them, whose relaxations spend under 2e7 (`bench/measurements/02-495/`). Not swept |
| `MIP_ROUND_NODE_WORK` | 1e5 | The mean work of a node's relaxation from which the tree turns to rounds. Over ten models 4 threads run 1.59x as fast as one at 0, 1.55x at 3e4 and 1.33x at 1e5, with no model it turns on under 1.27x; memory peaks at 1.51x to 1.53x, 1.50x and 1.43x. At 3e4 the memory has no margin under the bar of 1.5x. With the condition that the tree's bound is above the root's, 1e5 reads 1.23x and 1.33x (`bench/measurements/02-570/`) |
| `MIP_ROUND_SIZE` | 5000000 | The nonzeros, columns and rows past which a tree does not turn to rounds, since each place holds a copy of the relaxation. Not swept |
| `MIP_AHEAD_ROUNDS` | 2 | How many rounds after it started a sub-MIP of a round gives its answer to the tree. At 1 the calling thread waits for it more often. Against running it in place, MIPLIB 3 at rounds of 8 takes 1.00x, 0.88x, 0.87x and 0.87x the work at 1, 2, 3 and 4 rounds, all of it `bell5`, which closes sooner by luck; at 4 rounds half as many sub-MIPs run (`bench/measurements/02-566/`) |
| `POOL_SPINS` | 30000 | How many times a thread of the pool looks for work before it sleeps, about 0.7 ms on a Ryzen 5 9600X, and how many times the calling thread looks for theirs to end. A round of nodes is often shorter than waking a thread. Ten models at rounds of 8 on 8 threads run 1.015x, 1.089x, 1.117x and 1.105x as fast at 3000, 10000, 30000 and 100000 as at 0. It only moves wall time, and a pool with as many threads as cores or more does not spin (`bench/measurements/02-566/`) |
| `MIP_FEASPUMP` | 20 | Rounds of the feasibility pump at the root, while nothing has an answer yet; 0 is off. From 1 to 100 no node count moves, and 20 reaches every early incumbent a larger value does at 1.026x the work |
| `MIP_PUMP_FLIPS` | 10 | How many integer columns a stalled pump moves to the other side, furthest from the rounding first. Fischetti, Glover and Lodi draw it at random, which would break bit-identical results. Not swept |
| `MIP_PUMP_OBJ` | 0.5 | The objective pump's decay: each round weighs the model's objective by `a` against the distance, and `a` multiplies by this from 1. At 0.3 to 0.9 all read about 0.985x the plain pump; 0.5 is the largest decay that delays no first incumbent |
| `MIP_RCFIX_SLACK` | 1e-6 | The slack a reduced-cost fixing adds before it rounds down; slack only loosens the bound, so the deduction stays valid. Not swept: held at the primal tolerance's scale |
| `MIP_PROPAGATE` | 0 | Passes of bound propagation over the rows before a node's relaxation is solved; 0 is off. At 1, 2 and 4 passes MIPLIB 3 reads 1.05x to 1.10x, because the moved bounds change the branching (`bench/measurements/02-31/`) |
| `MIP_QUAD_PROPAGATE` | 4 | What `MIP_PROPAGATE` reads instead of 0 when the objective is quadratic, where a node solve is a cold barrier run. On 400 generated cardinality QPs checked by enumeration, four passes take 13% less work than none |
| `MIP_PROPAGATE_DEPTH` | -1 | The deepest node propagation runs at; negative is every node. The root alone reads 1.051x and one level 1.080x, against 1.074x at every node. It has no effect while `MIP_PROPAGATE` is 0 |
| `MIP_PROP_SLACK` | 1e-9 | The slack a propagated bound keeps before it is rounded, as with `MIP_RCFIX_SLACK`. An integer column's bound keeps at least `MIP_PROP_INFEAS` times (1 + \|side\| + \|the rest of the row\|) over \|a_ij\|, so rounding keeps every value the prune test keeps (`bench/measurements/02-393/`). Not swept |
| `MIP_PROP_INFEAS` | 1e-7 | How far a row's implied activity must sit outside its bound, relative to (1 + \|bound\| + \|activity\|), to prune a node unsolved. Two orders above `MIP_PROP_SLACK`, because a wrong prune throws an optimum away. Not swept |
| `MIP_PROP_MOVE` | 0.5 | How far a propagated bound must move an integer column before it is taken, so rounding alone never churns the relaxation. Not swept |
| `MIP_TIGHTEN` | on | Tightens coefficients of binaries in one-sided rows on the tree's copy (Savelsbergh's coefficient improvement); no integer point moves. MIPLIB 3 reads 0.928x (`bench/measurements/02-307/`) |
| `MIP_TIGHTEN_MIN` | 1e-9 | The slack a row must show, relative to (1 + \|its bound\|), before a coefficient is tightened. Not swept |
| `MIP_PROBING` | off | Probes the root's fractional binaries at 0 and at 1 with propagation, fixing a column whose one side is impossible and keeping the bounds both sides imply. On MIPLIB 3 it fixes nothing and reads 1.109x, because the bounds it finds change the branching (`bench/measurements/02-31/`) |
| `MIP_PROBING_ROUNDS` | 2 | Propagation rounds per probe. Not swept |
| `MIP_PROBING_CAP` | 1.0 | Probing's work as a multiple of the root solve's; 0 is no cap. 0.5 to no cap all read 1.108x to 1.109x (`bench/measurements/02-31/`) |
| `MIP_DIVE_BACKTRACK` | 0 | How many times a dive resumes from the deepest sibling on its stack; 0 sends every sibling to the open set. No value from 1 to unbounded meets the bar, so the dive stays off |
| `MIP_DIVE_GAP` | 0.0 | How far above the best open bound a sibling may be for the dive to resume from it; 0 is no limit. `tests/test_mip.c` fails if it stops deciding. Every value from 1e-4 to 1 costs more than none |
| `MIP_DIVE_HEURISTIC` | 50 | Relaxations the root's dive heuristic may solve, fixing the column nearest an integer each time; 0 is off. At 50 the first incumbent comes earlier on six of the seven instances 200 reaches, at 1.032x the work |
| `MIP_DIVE_SOLVE_CAP` | 1.0 | A solve of the root's dive or of RINS's stops at this times the work of the root's relaxation, and the dive ends. One solve of `var-smallemery-m6j6`'s dive ran 61,361 iterations against the root LP's 2,165, and the dive took 290 of its 300 s for nothing. MIPLIB 3 reads 0.951x geometric and 0.977x in total, worst `p0033` 1.13x (`bench/measurements/02-512/`). Not swept |
| `MIP_DIVE_DEGRADE` | 0.0 | How far a node's bound may fall from its parent's for the dive to go on into its children; 0 is no limit. Every value from 1e-3 to 1e-1 costs more than none |
| `MIP_PC_EPS` | 1e-6 | The floor under each direction's gain in the pseudocost product score, so a zero gain does not erase a column (Achterberg, Koch and Martin). Not swept |
| `MIP_RELIABILITY` | 4 | Branches per direction before a pseudocost is trusted; below it the children are solved on the spot. 0 on a model with a quadratic objective, which was not read. With full solves, 1 puts two instances past 2x (`bench/measurements/02-192/`). With the children on the node's kept factors and `MIP_PROBE_CAP` 1.5, MIPLIB 3 reads 0.844x with no instance past 2x, and MIPLIB 2017's gap sum falls from 13.67 to 13.52 (`bench/measurements/02-464/`). Not swept past 4 with the kept factors |
| `MIP_STRONG_CANDIDATES` | 8 | How many unreliable columns a node probes. Not swept |
| `MIP_PROBE_SHARE` | 0.1 | A node probes only while strong branching has taken at most this share of the tree's work. With full solves under reliability 4 and cap 1, 0.1 brings MIPLIB 2017's gap sum from 14.58 to 13.51 and MIPLIB 3 from 1.228x to 0.998x (`bench/measurements/02-459/`). Not swept with the kept factors (`bench/measurements/02-461/`) |
| `MIP_NODE_PRESOLVE_TRIAL` | 50 | How many node relaxations the tree counts iterations for before `MIP_NODE_PRESOLVE_ITERS` decides against its mean over them (`bench/measurements/02-352/`). When the sum over these many is reached sooner, it decides there: `mzzv42z` reads 174 nodes in 100 s against 34, and MIPLIB 3 0.979x (`bench/measurements/02-570/`). Not swept |
| `MIP_NODE_PRESOLVE_ITERS` | 20.0 | When the trial nodes average more simplex iterations than this, later warm node relaxations skip the LP presolve, which can leave the parent's basis far from the reduced model's optimum. At 10 to 40, 20 has the best mean (0.903x) and 10 puts `enigma` at 3.6x (`bench/measurements/02-352/`) |
| `MIP_NODE_PERTURB_ITERS` | 30 | The mean iterations of the tree's node relaxations so far from which `PERTURB_NODE_STEPS` applies, once the tree has an incumbent: without that condition `app1-1` loses its first point (`bench/measurements/02-567/`). At 0 `neos5` takes 5% more work for the same nodes; 30 leaves it as it was, and 30, 50 and 100 keep the gain on `neos-911970`, `csched008` and `neos-2657525-crna` (`bench/measurements/02-564/`). The solve that follows a node's cuts takes the same rule: four cuts on `mzzv42z` cost 19,468 iterations without it and 1,930 with it (`bench/measurements/02-570/`) |
| `MIP_OPEN_PERTURB_ITERS` | 1000 | The same mean while the tree has no incumbent. `physiciansched6-2` takes 12,000 iterations a node and does 113 nodes with it where it did 19, in the same 100 s. Not swept (`bench/measurements/02-571/`) |
| `MIP_OPEN_NODES`, `MIP_OPEN_AGAIN` | 500, 4 | The node at which a tree with no incumbent and an integer column with no bound looks for a point by branching on the integer combinations its rows hold, and the factor between one try and the next. A try takes no more work than the tree so far. MIPLIB 3 does not reach it (`bench/measurements/02-556/`). Not swept |
| `OPEN_COLS` | 200 | Columns with a side missing past which no integer combinations are looked for: the work grows with the cube of their number. Not swept |
| `OPEN_ENTRY` | 2^20 | The largest coefficient a combination may have. Larger ones leave the branch to the columns. Not swept |
| `OPEN_DELTA` | 0.99 | Lovász's condition in the reduction of the combinations, as `MIP_LATTICE_DELTA`. Not swept |
| `OPEN_STEPS` | 100000 | Steps that reduction may take. Not swept |
| `MIP_NOINC_DIVE_AFTER` | 1000 | The node count from which a tree with no incumbent dives until it finds a point; not applied under `--dive`. From node 0 `enigma` costs 8x; 1000 is the earliest that leaves MIPLIB 3 unchanged, and the 2017 gap sum falls from 14.45 to 13.94 (`bench/measurements/02-355/`) |
| `MIP_NOINC_DIVE_BACKTRACKS` | 100 | How many times that dive resumes from its stack before a new dive starts. Of 16, 100 and 1000, 100 gives the lowest 2017 gap sum (`bench/measurements/02-355/`) |
| `MIP_NOINC_PROPAGATE` | 4 | Passes of bound propagation at each node of a linear tree from node `MIP_NOINC_DIVE_AFTER` while it has no incumbent, unless `--propagate` is set. On the 34 general-integer models of `bench/measurements/02-394/` at 5e8 work units, 27 get a point against 23. From the root, `bell5` costs 409x, and from node 2 `enigma` costs 8.7x; from node 1000 MIPLIB 3 reads the same (`bench/measurements/02-407/`). Not swept |
| `MIP_ORBIT_PROPAGATE`, `MIP_DEAR_ROOT` | 4, 1e7 | The passes of bound propagation at each node, and in the sub-MIPs, when the root's symmetries put at least `MIP_SYMMETRY_CLOSE` of the integer columns in orbits, the root's first relaxation takes this many work units and `--propagate` is unset. `neos-950242`, all in orbits and at 8e7, closes in six orders of six where it closed in one. Any root lets in `neos-911970`, at 2.2e6, which takes 1.17 to 1.78 times the work in three orders; any symmetry loses `neos-1445765` at 2e11 (`bench/measurements/02-573/`). Not swept |
| `MIP_PROBE_CAP` | 1.5 | The work cap on each strong-branching probe as a multiple of the node's; 0 is no cap. Read on MIPLIB 3 under reliability 4, with `enigma` closed at the root: no cap 1.242x, 0.5 puts `bell5` at 5.2x, 1 puts `misc03` at 2.9x, 1.5 reads 0.844x with none past 2x, and 4 reads 1.029x (`bench/measurements/02-464/`) |
| `MIP_PROBE_ITERS` | 1000 | The cap on each strong-branching probe in iterations, charged at the work per iteration of the node's own relaxation and applied under `MIP_PROBE_CAP`; with no cap there, none here. At the root the node's work is a cold solve's, and 16 probes at 1.5 times it took 180 to 910 s on nine MIPLIB 2017 instances that stay at the root at 300 s. 1000 and 500 move no MIPLIB 3 tree; 500 takes `neos-3083819-nubu` from 4.98e10 to 7.07e10 work units and past 300 s, and 1000 leaves it as it is; 250 and 100 move 2 and 6 MIPLIB 3 trees, 0.985x and 0.977x geometric (`bench/measurements/02-516/`) |
| `MIP_PROBE_LANE_WORK` | 150000 | The probe work, in work units, each thread must get before a node's strong-branching probes spread over one more thread. A node estimates its probes' work from the work per probe of the node that probed before it, and a tree's first probing node runs on one thread. The answer and the work are the same at any value; only the wall time moves. On a loaded 12-core machine at 4 threads, 50000 to 400000 leave the probe time of `misc07`, `binkar10_1`, `tr12-30`, `mad` and `l152lav` 1.6x to 2.5x below one thread's, and below 150000 `bell5` and `blend2` probe slower than on one thread (`bench/measurements/02-492/`) |
| `PROBE_LANES_MAX` | 64 | The most threads the probes of one node run on; it sizes the lane arrays. Not swept |
| `MIP_PROBE_DEPTH` | -1 | The deepest node at which strong branching probes; negative is every depth. Probing at the root only puts two instances past 2x |
| `MIP_IMPLIED_PASSES` | 20 | Passes over the rows deriving implied bounds before the root's coefficient tightening; an integer column fixed this way is fixed for the tree (`bench/measurements/02-328/`). Not swept |
| `MIP_IMPLIED_MOVE` | 1e-3 | How far an implied bound must move, relative to (1 + \|old bound\|), to be taken, so a cycle of shrinking steps stops. The fixings lift `sp150x300d`'s root from 4.89 to 34.14; taking every tightened integer bound sent `bell5` past 4 GB (`bench/measurements/02-328/`). Not swept |
| `MIP_PARITY_WORK` | 100 | The largest elimination mod 2 the root's parity step runs, in units of (nonzeros + columns + rows). It fixes every binary of `enlight_hard`, which then solves at the root (`bench/measurements/02-331/`). Not swept |
| `MIP_PRESOLVE` | on | Merges two continuous columns joined by an equality row with opposite coefficients and side 0. MIPLIB 3 reads 0.996x and the 2017 gap sum falls from 15.45 to 15.28; other sides are left out because they break the variable-bound rows network c-MIR reads (`bench/measurements/02-337/`) |
| `MIP_PRESOLVE_RATIO` | 1e3 | The largest ratio of the two coefficients of an equality the MIP presolve takes a continuous column out of, and 1 / this the smallest. Not swept (`bench/measurements/02-530/`) |
| `MIP_PRESOLVE_CANCEL` | 1e-13 | An entry the MIP presolve leaves by cancellation counts as 0 under this share of the two it came from. Not swept |
| `MIP_PRESOLVE_PASSES` | 100 | The most passes of the MIP presolve; most models end in 2 to 7. At 20 `piperout-27` stopped with probing still to finish (`bench/measurements/02-570/`) |
| `MIP_PRESOLVE_PROBE_WORK` | 10000 | The most work, in units of the model's size (nonzeros, columns and rows), that the MIP presolve spends trying binaries at 1 and at 0. `ex10` takes 3,000 of it to fix 8,124 binaries and close at its root. Not swept (`bench/measurements/02-543/`) |
| `MIP_PRESOLVE_PROBE_DRY` | 50 | The MIP presolve stops trying binaries after this much work, in units of the model's size, with none fixed. The longest such stretch is 16 on `ex9` and 23 on `ex10`; `air03`, where 2,000 tries cost 3.2x its tree, stops after 281. Not swept (`bench/measurements/02-543/`) |
| `MIP_PRESOLVE_PROBE_DRY_MIXED` | 600 | The same stretch where a row mixes a free binary with another kind of column. `piperout-08` goes 555 without a fix and `piperout-27` 479 before the ones that bring their root to the optimum; `mzzv42z` goes 61. With 600 on every model `air03`, all binaries, takes 4.8x the work and `mod010` 1.84x (`bench/measurements/02-570/`) |
| `MIP_PRESOLVE_PROBE_STEP` | 10 | The most work, in units of the model's size, that one try of a binary follows before it gives up with no answer. A small model's chain of bounds passes one size. Not swept (`bench/measurements/02-543/`) |
| `MIP_PRESOLVE_PROBE_ROUNDS` | 10 | The most times the MIP presolve tries the binaries again, each after its other steps stop changing the model; `ex9` and `ex10` take 3. Not swept (`bench/measurements/02-543/`) |
| `MIP_PRESOLVE_HOLD_ROUNDS` | 20 | The same limit while the tries also keep the bounds that hold on both sides of a binary. `istanbul-no-cutoff` needs 14 until nothing moves, and each of the first eight lowers more than 1,000 coefficients (`bench/measurements/02-572/`) |
| `MIP_PRESOLVE_PROBE_HOLD` | 0.01 | The least share of a continuous column's range that a bound holding on both sides must take off to be kept. On `istanbul-no-cutoff` 0.1 lowers 40,301 coefficients and its root reads 74.2; 0.01 lowers 45,832 and it reads 76.7; 0.001 lowers the same (`bench/measurements/02-572/`) |
| `MIP_PRESOLVE_HOLD_PAYS` | 3 | The coefficients each such bound must lower after the first round, or all of them go back. `istanbul-no-cutoff` reads 4.7, `roll3000` 3.6 and `piperout-08` 5.8; `neos-1171448`, which no longer closes with them, 2.0, and `hypothyroid-k1` and `triptim1`, at 2.6x and 7.3x, 0 (`bench/measurements/02-572/`) |
| `MIP_PRESOLVE_PROBE_MOVE`, `MIP_PRESOLVE_PROBE_WIDTH` | 0.05, 1e-3 | Inside a try, a bound of a continuous column follows a row only when it takes off this share of the column's range, and only while the range is wider than the second, relative to its value. Without them two rows can narrow one column by less and less. Not swept (`bench/measurements/02-572/`) |
| `MIP_PRESOLVE_PROBE_TOL`, `MIP_PRESOLVE_PROBE_SLACK` | 1e-6, 1e-7 | How far past a side a row must be, relative to its terms, for a try to say it has no value; and how much a kept bound of a continuous column is let out, relative to itself. The first is the feasibility tolerance. Not swept (`bench/measurements/02-572/`) |
| `MIP_PRESOLVE_MERGE` | 10000 | The most work, in units of the nonzeros, that the MIP presolve spends widening the rows that let one of their binaries be 1. Of MIPLIB 2017's 240, 33 gain an entry; `nursesched-sprint02` takes 7,900 and `nursesched-medium-hint03` 7,700, `sorrell3` 6,100, `ns1760995` 3,300 and the rest under 300. At 10,000 with a dearer search only 1,322 of the first one's 2,042 rows were read. Not swept (`bench/measurements/02-571/`) |
| `MIP_PRESOLVE_REPLACE` | 20 | The most columns of an equality that the MIP presolve uses to write one of its integer columns as the rest of the row. Not swept (`bench/measurements/02-571/`) |
| `MIP_PRESOLVE_FILL` | 20 | The most entries that writing it so may add. With 5, `physiciansched6-2` closes in none of three orders of its file in 150 s, and with 20 in all three; `piperout-08` closes in all three with either (`bench/measurements/02-571/`) |
| `MIP_PRESOLVE_ENDS` | 10 | The most work, in units of the nonzeros, that a pass of the MIP presolve spends finding where an integer column's rows stop asking for more. `neos-3627168-kasai`, whose 73 counts of units have no bound in its file, takes 1. Not swept (`bench/measurements/02-574/`) |
| `MIP_PRESOLVE_ONE_OF` | 4 | The most columns of such an equality when it says that exactly one of its binaries is 1. Written away from a longer one, a clique is lost: with no limit `enigma` takes 52.7x the work (1 node to 7,714), `csched008` loses its only point in 1e10 work units and `glass4` ends at 2.08e9 instead of 1.63e9; with 4 the three are back. `physiciansched6-2` closes in one of three orders with 3 and in all three with 4 (`bench/measurements/02-571/`) |
| `MIP_PRESOLVE_PACKS` | 10 | The most work, in units of the nonzeros, that a pass of the MIP presolve spends finding which binaries of a row another row lets only one of be 1, and that its last step spends on the sets that leave a continuous column no value. It is also the most bounds that step reads from a row, per entry of the row. MIPLIB 3 reads 1.001x with the same 24 trees. Not swept (`bench/measurements/02-542/`) |
| `MIP_CUTSET_COST` | 2000 | The most work a round spends on the maximum flows of the node-set cuts, for each nonzero of the relaxation. `beasleyC3` spends 4.1e7 in all, 10% of its solve, and `tr12-30` 0.7% of 1e9. At 200 `beasleyC3` takes 1.2x the work (`bench/measurements/02-563/`) |
| `MIP_CUTSET_PARALLEL` | 0.9 | The largest cosine between two kept node-set cuts of one round. On `exp-1-500-5-5` 0.5, 0.8, 0.9 and 0.99 take 41, 15, 7 and 25 nodes; `beasleyC3` closes at each (`bench/measurements/02-563/`) |
| `CUTSET_CREEP` | 1e-5 | The width every arc of the network gets beyond its binary's value, as a share of the need, so that a cut of fewer arcs is found first. 1e-7, 1e-4 and 1e-3 close the same models, within 1.3x of the work (`bench/measurements/02-563/`) |
| `CUTSET_SHORT` | 1e-4 | The share of a need that must be missing for its sets to be cut. Not swept |
| `CUTSET_NEED` | 1e-6 | The least need that makes a node a sink. Not swept |
| `MIP_NET_MIN_COLS` | 50 | The fewest continuous columns under a binary, through two-entry rows, for network mode; `-DJAOS_MIP_NET_MIN_COLS_VALUE` overrides it at build time. With `MIP_NET_SHARE` it keeps `bell5`, `bell3a` and `flugpl` out, which the network rounds cost up to 64x (`bench/measurements/02-328/`). Not swept |
| `MIP_VUB_BREACH` | 1e-6 | How far past an implied variable bound the point must be for the bound to enter as a cut: the feasibility tolerance. Not swept (`bench/measurements/02-574/`) |
| `MIP_NET_SHARE` | 1/3 | The share of the continuous columns that must sit under a binary for network mode. Not swept |
| `MIP_NET_ROUNDS` | 100 | The root's MIR and flow cover rounds in network mode, where MIR cuts substitute variable bounds first (c-MIR) and may build on earlier cuts. `MIP_NET_STALL` ends them before round 50 on every network model (`bench/measurements/02-341/`, `bench/measurements/02-342/`). Not swept |
| `MIP_NET_STALL` | 1e-4 | The rounds end after one that lifts the bound by less than this share of (1 + \|bound\|). Not swept |
| `MIP_NET_CUT_CAP` | 200 | The cuts one network round keeps. Without it `exp-1-500-5-5`'s root takes 7.6x the work for a weaker bound |
| `MIP_NET_PARALLEL` | 0.5 | The largest cosine between two kept cuts of one round. At 0.9 the round's cuts repeat each other. Not swept further |
| `MIP_NET_HEUR_CAP` | 0.25 | The root's dive and pump work in network mode, once an incumbent exists, as a share of the root's work (`bench/measurements/02-329/`). Not swept |
| `MIP_NET_F0_HI` | 1e-6 | A network c-MIR cut is formed when its fraction `f0` lies in `[MIP_CUT_AWAY, 1 - MIP_NET_F0_HI]`. With `MIP_CUT_AWAY` at both ends `sp150x300d`'s root reached 56.4 against 63.9 (`bench/measurements/02-329/`) |
| `MIP_NET_POOL_CAP` | 200 | In network mode, slack basic cuts leave the relaxation for a pool and at most this many violated ones come back each round. It cuts `beasleyC3`'s root work to a fifth (`bench/measurements/02-342/`). Not swept |
| `MIP_NET_POOL_EFF` | 1e-4 | The efficacy a pool cut needs to come back. Not swept |
| `MIP_NET_POOL_SLACK` | 1e-6 | How far past its bound a cut's activity must be to leave the relaxation or come back. The pool is off outside network mode because it holds `neos-911970`'s root bound at 23.26 against 45.42 without it (`bench/measurements/02-339/`). Not swept |
| `MIP_PERIOD_ROUNDS` | 60 | The most root rounds of cuts over the cycles of a periodic timetable. `timtab1` stops lifting at about 40 (`bench/measurements/02-565/`). Not swept further |
| `MIP_PERIOD_WINDOW` | 10 | The root's rounds are judged this many at a time, since single rounds of these cuts stall and go on. Not swept |
| `MIP_PERIOD_STALL` | 1e-3 | The share of (1 + \|bound\|) a window of rounds must lift the bound by for the next to run, and all the root's rounds for the nodes to look for these cuts. It keeps them off `neos-2978193-inde`'s nodes, where the root gains nothing. Not swept |
| `MIP_PERIOD_COST` | 2000 | The most work a root round's search spends, times the relaxation's nonzeros. Not swept |
| `MIP_PERIOD_CAP` | 400 | The cuts a root round keeps, by efficacy. Not swept |
| `MIP_PERIOD_PARALLEL` | 0.999 | The largest cosine between two kept cuts of a root round: cuts over cycles that share arcs are nearly parallel and still add up. Not swept |
| `MIP_PERIOD_DEPTH` | 15 | The deepest node that looks for these cuts. `timtab1`'s bound at 5e9 reads 620,384 with cuts at the root only, 649,213 at depth 7, 649,292 at 10, 659,093 at 15 and 662,501 at 20, with 97,104, 86,285, 88,077, 49,373 and 23,063 nodes (`bench/measurements/02-565/`) |
| `MIP_PERIOD_NODE_COST` | 300 | `MIP_PERIOD_COST` for a node. Not swept |
| `MIP_PERIOD_NODE_CAP` | 20 | The cuts a node keeps. `timtab1` at depth 10 reads 644,780 at 5, 649,292 at 20 and 658,652 at 50 (`bench/measurements/02-565/`); 20 is the middle, with no other model to decide on |
| `MIP_PERIOD_NODE_PARALLEL` | 0.9 | `MIP_PERIOD_PARALLEL` for a node, where few cuts are kept. Not swept |
| `PERIOD_STEPS` | 8 | The most rows or cycles a cut adds to the one it starts from. Not swept past the prototype |
| `PERIOD_LONG` | 60 | The most tensions in a cut. Not swept |
| `PERIOD_REST` | 1e-4 | How near 0 or T the remainder `r` may be, as a share of T: nearer, one side of the cut divides by almost nothing. Not swept |
| `PERIOD_NEAR` | 1e-6 | A tension this close to its bound is at it, and the least a change of bound must gain. Not swept |
| `PERIOD_SHORT` | 1e-3 | The least violation, out of 1, for a cut to be written. Not swept |
| `PERIOD_SHARE` | 0.5 | The share of the rows that must fit the period. Of the 294 models of the three MIPLIB sets six fit, `bench/measurements/02-565/` names them |
| `MIP_SUBMIP_NODES` | 500 | The node limit of the sub-MIP heuristic, RENS at a root with no incumbent and RINS elsewhere. It gives `neos-911970` and `binkar10_1` their first point (`bench/measurements/02-328/`). Not swept |
| `MIP_SUBMIP_FIXED` | 0.3 | The share of integer columns a sub-MIP must fix to run. Not swept |
| `MIP_SUBMIP_WORK` | 20000 | The work cap of one sub-MIP, in units of (nonzeros + columns + rows). Not swept |
| `MIP_SUBMIP_EVERY` | 10 | The fewest nodes between two sub-MIPs below the root, which `MIP_SUBMIP_SHARE` still holds to a share of the tree's work. At 100, `neos-827175`, whose nodes take about 2 s, ran RINS at nodes 1 and 101 and stopped at 116.00153; at 10 RINS reaches the optimum 112.00152 at node 71 and the tree closes (`bench/measurements/02-546/`). Not swept further |
| `MIP_SUBMIP_SHARE` | 0.1 | The share of the tree's work the sub-MIPs below the root may take. Not swept |
| `MIP_SUBMIP_ROOT` | 0.5 | A root sub-MIP's work as a share of the root's work. 0.5, 2 and no share read 1.040x, 1.090x and 1.101x on MIPLIB 3 with the same 2017 points (`bench/measurements/02-328/`) |
| `MIP_SUBMIP_WIDEN` | 1.5 | How many times more columns the next RINS sub-MIP frees after one that searched all it had without a better point; one that stops at a limit divides by it, down to the columns the incumbent and the relaxation disagree on. `mzzv42z`'s sub-MIPs fix 93% and end in 1 to 45 nodes at a tenth of their cap: its point after 1.2e11 goes from -17920, -19120 and -20370 in three orders to -19640, -19950 and -20370. MIPLIB 3 reads 0.983x, worst `misc07` 1.33x. Not swept (`bench/measurements/02-572/`) |
| `MIP_SUBMIP_WIDEST` | 20 | The most times those columns a sub-MIP may free. The widest read is 7.59, on `mzzv42z`; `MIP_SUBMIP_FIXED` stops most models first. Not swept |
| `MIP_ZI_PASSES` | 5 | The passes ZI rounding makes over a node's fractional integer columns; a pass that moves none ends it. Not swept |
| `MIP_ZI_TRIAL` | 500 | The runs in a row without an incumbent after which ZI rounding stops for good, counted from the tree's first node or from its last incumbent. Against ZI off on MIPLIB 3, 1000 with no stop once ZI has an incumbent (the rule before) reads 1.043x geometric and 1.061x in total; 1000, 500, 300, 200, 100, 50 and 20 read 1.040x, 1.013x, 1.025x, 1.010x, 1.036x, 1.031x and 1.018x geometric, and 500 reads 0.970x in total. ZI's own work is 0.25% of the set's; the rest is the path its units send the shares that read the tree's work down. On MIPLIB 2017 at 500 ZI keeps every incumbent it found on `beasleyC3`, `gen-ip002` and `gen-ip054` and spends 4.5e7 work units over the set, from 3.4e8 (`bench/measurements/02-499/`) |
| `MIP_ZI_ROUND` | on | ZI rounding at the nodes of a linear model's tree (`jaos_set_mip_zi_round`). It stays on because, with `MIP_ZI_TRIAL`, its MIPLIB 3 cost against off is 1.013x geometric, under the 1.03x it had to reach (`bench/measurements/02-499/`) |
| `MIP_CROSS_POOL` | 10 | The distinct points the tree keeps for crossover, best first; the caller's pool is still the first `mip_pool_size` of them. Not swept |
| `MIP_CROSS_SOLS` | 3 | How many of the pool's best points crossover fixes the integer columns over, or all of them when the pool holds fewer. Not swept |
| `MIP_CROSS_FIXED` | 0.5 | The share of the integer columns those points must agree on for crossover to run. Not swept |
| `MIP_CROSS_EVERY` | 100 | The fewest nodes between two crossovers below the root; one also needs a pool that changed since the last. Not swept |
| `MIP_CROSS_SHARE` | 0.05 | The share of the tree's work past which crossover stops running below the root. At the root it has `MIP_SUBMIP_ROOT`'s share. With mutation and DINS, MIPLIB 2017's primal gap sum goes from 5.53 to 5.20 and MIPLIB 3 reads 1.004x (`bench/measurements/02-488/`). Not swept |
| `MIP_MUT_FIXED` | 0.8 | The share of the integer columns mutation fixes at the incumbent's values, each drawn with a seeded generator. Not swept |
| `MIP_MUT_EVERY` | 200 | The fewest nodes between two runs of mutation or DINS. Not swept |
| `MIP_MUT_SHARE` | 0.05 | The share of the tree's work past which mutation and DINS, together, stop running. Where both run, a run of DINS costs more than one of mutation on 20 of MIPLIB 2017's 23 models, so DINS takes most of it (`bench/measurements/02-488/`). Not swept |
| `GH_PHASES` | 6 | The slots a node of the tree offers these heuristics, in order: ZI rounding, the dive that propagates its roundings, crossover, mutation or DINS, the sub-MIP that holds the columns most rows hang on, then the search for a point at the bound. Structure |
| `MIP_HOLD_ROWS` | 0.05 | The share of the rows a continuous column with no cost must sit in for that sub-MIP to hold it. The five of `app1-1` sit in 24% of its rows and the rest in under 3% (`bench/measurements/02-573/`). Not swept |
| `MIP_HOLD_COLS` | 0.01 | The most columns it holds, as a share of all of them: past that it does not run. `app1-1` has 5 of 2,480, and `neos17`, with 50 of 535, stays out (`bench/measurements/02-573/`). Not swept |
| `MIP_HOLD_SHARE` | 0.1 | The share of the tree's work it may spend. `app1-1` in three orders takes 0.82e9 to 1.01e9 work units at 0.05, 0.80e9 to 0.96e9 at 0.1 and 0.92e9 to 1.08e9 at 0.2; at 0.02 it takes 2.9e9 and 4.1e9 and one order stays open at 5e9 (`bench/measurements/02-573/`) |
| `MIP_HOLD_TRIAL` | 500 | The runs in a row without an incumbent after which it stops for good, as `MIP_ZI_TRIAL`. `app1-1` finds its optimum in 70 to 161. Not swept |
| `MIP_PDIVE_BATCH` | 0.1 | The share of the fractional integer columns the dive that propagates its roundings moves before it solves the relaxation again. At 0.03 `piperout-08`, `piperout-27` and `nursesched-sprint02` end at the same three points (`bench/measurements/02-570/`) |
| `MIP_PDIVE_BACKS` | 50 | The most times that dive undoes a round. Not swept |
| `MIP_PDIVE_EVERY` | 100 | The fewest nodes between two of those dives. Not swept |
| `MIP_AIM_SHARE` | 0.05 | The share of the tree's work that the searches for a point at the bound may spend. `piperout-08` closes in 4.84e9 at 0.02, 0.05 and 0.1, where the search takes 6.4e7. On MIPLIB 3 `stein45` reads 1.03x, 1.06x and 1.13x, `misc07` 0.99x, 1.08x and 1.12x (`bench/measurements/02-571/`) |
| `MIP_PDIVE_SHARE` | 0.05 | The share of the tree's work past which those dives stop running, away from the late root, where one has `MIP_SUBMIP_ROOT`'s. Not swept |
| `MIP_GH_REWARD` | 4 | What one incumbent counts for in the pick between mutation and DINS: each scores (4 incumbents + 1 + the square root of their runs + 1) over its own runs + 1, and the higher runs. Not swept |
| `MIP_FJ_WORK` | 20000 | The most work one feasibility jump may spend, in units of (nonzeros + columns + rows). The jump runs at the root of a linear model with no incumbent. Not swept |
| `MIP_FJ_SAMPLE` | 25 | How many violated rows one jump step draws, with a seeded generator. Not swept |
| `MIP_FJ_SORT_RUN` | 16 | The feasibility jump sorts the breakpoints between a column's bounds by merging runs of this length, each sorted by insertion. The order, the jump and its work are the same at any value; only the seconds move. Over the jumps of six MIPLIB 2017 instances, 16 is within 6% of the fastest of 4, 8, 16 and 32 on each, 4 is up to 1.27x slower than it and 32 is 1.21x slower on `neos-2987310-joes` (`bench/measurements/02-517/`, `runsweep.txt`) |
| `MIP_FJ_SUM_ERROR` | 2^-50 | The jump adds the slopes of the breakpoints at or under the column's lower bound in the order of its rows, not sorted. Its sign is taken only when the sum is further from 0 than (breakpoints) * (sum of the slopes' sizes) * this, twice the most that two orders of n additions can differ by (each addition errs by at most 2^-53 of a partial sum, and no partial sum passes twice the slopes' sizes); nearer, the walk starts again with every breakpoint sorted. Where the coefficients are whole and the slopes add up to under 2^53 the sum is exact and no test is needed. Derived, not swept; 20 million random columns give the sorted walk's value (`bench/measurements/02-520/`, `walkfuzz.c`) |
| `MIP_FJ_AHEAD` | 16 | The feasibility jump asks the processor for a column's state this many columns of the row ahead, and for its entries half as many ahead. It decides nothing; only the seconds move. Not swept (`bench/measurements/02-521/`) |
| `MIP_SWAP_WORK` | 5000 | The most work one search of exchanges between assignment rows may spend, in units of (nonzeros + columns + rows), within `MIP_FJ_ROOT`'s share of the root's work. It runs at the root of a linear model with no incumbent once the feasibility jump finds none, when at least half the free columns are binaries in exactly two partitioning rows. On `enigma`, the one such model in MIPLIB 3 and 2017, it reaches the optimum in 192,697 units, 0.094 of this budget (`bench/measurements/02-463/`). Not swept |
| `MIP_ANNEAL_WORK` | 5000 | The work one run of threshold accepting over the items of the partitioning rows spends, in units of (nonzeros + columns + rows), or what the work limit leaves if less. It runs once at the root of a linear model whose free integer columns are all binaries in exactly one partitioning row and whose continuous columns each sit in at most one row, and so also at the root of each sub-MIP of such a model, within the sub-MIP's work. At `mad`'s root it finds its last point after 0.43 of this budget and at `neos-911970`'s after 0.58; with the run inside the root's sub-MIP, it takes 22% and 4% of their roots' work (`bench/measurements/02-469/`). Not swept |
| `MIP_ANNEAL_SAMPLE` | 1000 | The moves drawn before the search to set its first threshold: the median rise in the objective among those that leave the violation as it is (`bench/measurements/02-469/`). Not swept |
| `MIP_ANNEAL_COOL` | 1e-3 | The last threshold as a share of the first. The threshold falls geometrically between them. In the prototype a linear fall to 0 ends at 55.72 to 57.43 on `neos-911970` against 54.76 to 55.26, its optimum 54.76 (`bench/measurements/02-469/`). Not swept |
| `MIP_ANNEAL_LEVELS` | 64 | The steps of that geometric fall. It is a power of two, so the ratio between steps is `MIP_ANNEAL_COOL`'s root by repeated square roots, which round the same on every machine where `pow` and `exp` may not. Not swept |
| `MIP_LINK_WORK` | 50000 | The work one run of threshold accepting over the items of the partitioning rows with an LP over the columns that link the rows spends, LPs included, in units of (nonzeros + columns + rows), or what the work limit leaves if less. It runs once at the root of the main tree, never in a sub-MIP, when every free integer column is an item or a general integer column in no partitioning row and some continuous column sits in two or more rows or some such general integer column exists. An LP costs about 56,000 units on `glass4`. Its last point comes after 0.94 of this budget on `glass4` (2,259 LPs) and 0.63 on `graphdraw-domain` (4,584 LPs); `assign1-5-8`'s comes after 0.09 (`bench/measurements/02-471/`). Not swept |
| `MIP_LINK_SAMPLE` | 30 | The moves drawn before that search, one LP each, to set its first threshold: the median rise in the objective among those that leave the violation as it is, as `MIP_ANNEAL_SAMPLE` does for the closed form (`bench/measurements/02-471/`). Not swept |
| `MIP_LINK_STALL` | 4 | The LPs per partitioning row that the search's first phase, run with no incumbent, may take without a fall of the violation before it gives up. On `glass4` the violation reaches zero after 83 LPs, 36 partitioning rows. On `csched007` it stalls at 10 and the phase gives up at LP 221 after 4.0e6 units; the prototype, with no such rule, still stands at 6 after 4,000 LPs (`bench/measurements/02-471/`). Not swept |
| `MIP_BIGM_RATIO` | 1e3 | A binary switches a big-M row when it is the row's one binary, the row has two or more other columns of both signs, and its coefficient is at least this many times the median of theirs, or one of its values leaves the row slack over their bounds. The moves over the disjunctions of big-M rows run where every free binary switches one. It is 02-463's census ratio; with the bounds test beside it the shape holds in `glass4`, `graphdraw-domain` (M of 48 to 56 against 1, caught by the bounds), `supportcase26` and `neos-3754480-nidda`, and in no other instance of MIPLIB 3 and 2017 (`bench/measurements/02-470/`). Not swept |
| `MIP_BIGM_WORK` | 20000 | The work one run of the moves over the disjunctions of big-M rows may spend, in units of (nonzeros + columns + rows), or what the work limit leaves if less, the most of it in its linear programs. Without kicks the descent stops at a local optimum after 1% to 31% of it on the four models of the shape (`bench/measurements/02-470/`). Not swept |
| `MIP_BIGM_SHARE` | 0.3 | The share of the tree's work past which the moves stop running below the root. At 1e9 work units with kicks of 3, 0.3 against 0.1 takes `glass4` from 1.78e9 to 1.70e9 and `graphdraw-domain` from 22165 to 21574; with kicks of 4, from 1.90e9 to 1.60e9 and from 22449 to 22079 (`bench/measurements/02-470/variants.txt`) |
| `MIP_BIGM_KICK` | 4 | The most moves one kick takes. A kick takes one move, one more after each kick that finds no better point, and one again after one that does. Fixed kicks of 1 to 5 and the rule up to 4 or 6 put the four models' primal gap sum at 1e9 between 0.58 and 0.61 with a 0.3 share, against 1.50 at 1e10 before (`bench/measurements/02-470/variants.txt`) |
| `MIP_BIGM_KICK_TRIES` | 10 | The kicks drawn after one whose linear program is infeasible before the run ends. On `supportcase26` every random flip closes a cycle between its two chains of jobs, so kicks are drawn from the moves the best point offers (`bench/measurements/02-470/`). Not swept |
| `MIP_BIGM_EVERY` | 100 | The fewest nodes between two runs of the moves from their own point, doubled after each such run that finds nothing better and reset by one that does. A new incumbent from elsewhere starts a run at once. Not swept |
| `MIP_SCHED_WORK` | 5000 | The most work the search over the starts of a time-indexed schedule spends, in units of (nonzeros + columns + rows), or what the work limit leaves if less; the solves of the points it fixes count on top. It runs once at the root of a linear model whose free integer columns are all binaries in exactly one partitioning row that enter a chain of profile rows as blocks of usage, and so also at the root of each sub-MIP of such a model. At `csched008`'s root it finds its last point after 0.033 of this budget and at `csched007`'s after 0.022; on `csched008` the round that finds nothing below 175 spends the rest (`bench/measurements/02-472/`). Not swept |
| `MIP_SCHED_STEP` | 1e-4 | How far below the last point's objective, as a share of 1 + its magnitude, the bound lies that the search propagates through the rows before it searches again. On `csched008` the rounds go from 184 to 176 to 175, its optimum 173 (`bench/measurements/02-472/`). Not swept |
| `MIP_HEUR_ROOT` | 0.5 | The work the root's dive heuristic and its feasibility pump may each spend while there is no incumbent, as a share of the root's work before them, and never less than `MIP_HEUR_FLOOR`. With no share, the pump took 5.5e9 of `csched008`'s 1e10 and found nothing. Without the floor, 0.5 reads 0.933x on MIPLIB 3 against 0.955x at 0.25 and 0.975x at 1, and MIPLIB 2017's gap sum is 13.40 against 13.52 with no share and 13.76 at 0.25 (`bench/measurements/02-466/`) |
| `MIP_HEUR_FLOOR` | 20000 | The work, in units of (nonzeros + columns + rows), that the root's dive and pump may spend whatever the root took, as `MIP_FJ_WORK` gives the jump. Without it, half the root is less than the few rounds the pump needs on a small model. With it, MIPLIB 3 reads exactly its baseline, and MIPLIB 2017's gap sum is 13.36 (`bench/measurements/02-466/`). Not swept |
| `MIP_FJ_CUTOFF_TRIES` | 8 | The most jumps the root runs under a row that holds the objective, at the bound and halfway to the incumbent, within twice `MIP_FJ_ROOT`'s share, each at most that share. A try at the bound that finds nothing gives way to one halfway; two misses in a row end it. `neos-1122047` and `neos-960392` close at their first try; on `n2seq36q` the second of three finds 57,600 against RINS's 63,000 (`bench/measurements/02-544/`). Not swept |
| `MIP_FJ_ROOT` | 0.5 | One jump's work as a share of the root's. A successful jump needs at most 0.29x; uncapped, failures put `p0033` at 4x, and at 0.5 MIPLIB 3 reads 1.014x (`bench/measurements/02-329/fj-root.txt`) |
| `MIP_FJ_SHARE` | 0.1 | The share of the tree's work under which the feasibility jump runs again at each node below the root, from that node's relaxation, while there is no incumbent. Not swept (`bench/measurements/02-571/`) |
| `MIP_FJ_NODE_WORK` | 2000 | The most work one of those jumps may spend, in the units of `MIP_FJ_WORK`. On the three orders of `physiciansched6-2` it found a point in 1,700 to 2,900 units, the LP after it included. With no cap and a jump every five nodes one of the three closed (`bench/measurements/02-571/`) |
| `MIP_OBJ_DENOM` | 100 | The largest cost denominator the objective step looks for: when every costed column is integer, the objective lies on a grid and a bound is rounded up to it. It closes `sp150x300d` and reads 0.941x on MIPLIB 3 (`bench/measurements/02-328/`). A continuous column with a cost counts as integer when every continuous column its rows link it to has whole bounds and sits in rows that hold at most one of them at +β and one at −β, with whole sides and integer coefficients over β: those rows over the continuous columns are a network's transpose, so their relaxation has a whole optimum at any integer point. A column alone among integer columns in its rows is the case of one. A continuous column that an equality gives from whole columns, with a whole side and whole coefficients over its own, is whole at every point and counts too, and so does the next one that needs it: it closes `fiball`, whose cost is one such column (`bench/measurements/02-571/`). That reaches `pk1`, `markshare_4_0`, `markshare2`, `assign1-5-8`, `ic97_potential`, `csched007`, `csched008`, `misc03` and `misc07` (`bench/measurements/02-475/`, `02-477/`). The Gomory rounds read those columns as integer, and as integer the slack of a model row that holds one of them and only integer columns besides, with whole coefficients (`bench/measurements/02-480/`). Not swept |
| `MIP_OBJ_LCM` | 1e6 | The largest common denominator of the costs the step accepts. Not swept |
| `MIP_OBJ_FIT` | 1e-9 | How close a cost times a denominator must sit to an integer, relative to max(1, \|product\|); and how close, absolutely, a costed continuous column's bound, or a coefficient or side of its row over its own coefficient there, must sit to one for the column to count as whole. Not swept |
| `MIP_OBJ_ROUND` | 1e-6 | How far below a grid value, in steps, a bound may sit and still round to it. A node's dual simplex stops once its bound passes the grid value below the incumbent by twice this and twice `MIP_OBJ_ROUND_REL`, where it rounds to the incumbent (`bench/measurements/02-475/`). Not swept |
| `MIP_OBJ_ROUND_REL` | 1e-9 | The same slack per step of the bound's own size. Not swept |

## The feasibility relaxation

All in `src/relax.c`, and none is a tolerance. A freed integer column is held
in its own bounds widened by `M` on each freed side, and `M` grows until the
total comes out at or below it; that total is then the answer for the free
box too. The first three constants cost rounds, never an answer.
`RELAX_BOX_ROUNDS` and `RELAX_ROUND_WORK` stop the search with
`JAOS_ERR_NUMERICAL`, naming the widest box tried, and
`RELAX_LATTICE_CELLS` sizes the proofs that run then. `RELAX_SHADOW_CELLS`
and `RELAX_SHADOW_WORK` stop the proof over the rows together; a stopped
proof claims nothing.

| Name | Value | What it decides |
|---|---|---|
| `RELAX_BOX_FLOOR` | 1 | The least `M` starts from, so a zero LP bound does not make the first box a point |
| `RELAX_BOX_START` | 2 | `M` starts at this multiple of the LP bound, rounded up to an integer. At 2 one generated model in 2000 needs a second round (`bench/measurements/02-230/`) |
| `RELAX_BOX_GROWTH` | 2 | The factor `M` grows by. On 12000 generated models no total moves past 1e-9 against the free box (`bench/measurements/02-230/`). Not swept: it only sets how many extra solves run |
| `RELAX_BOX_ROUNDS` | 16 | How many boxes the search over the columns may try, so a model with no integer point in any box stops (`tests/data/relax_runaway.mps`). Not swept |
| `RELAX_ROUND_WORK` | 64 | A later round's work as a multiple of the first's; a box twice as wide costs about four times the work on an infeasible model. The caps change nothing where an answer exists (`bench/measurements/02-297/`). Not swept |
| `RELAX_LATTICE_CELLS` | 4096 | The most numbers, rows times (columns + 1), a block of equality rows may hold for the Hermite-form proof that no box holds an integer point, and a block of rows for the proof over the rows together, where a ranged row counts twice; a larger block is skipped. The proof never claims infeasible on 4000 models with a planted point, and settles 2198 of 4000 with the point moved by a half (`bench/measurements/02-362/`). Not swept |
| `RELAX_LATTICE_BITS` | 4096 | The most bits a number of those proofs may hold; a block whose numbers pass it is skipped, and the proof over the rows together stops. It is the limb budget every exact number had before numbers grew with their size (`bench/measurements/02-485/`), kept so the proof skips the same blocks. Not swept |
| `RELAX_SHADOW_WORK` | 4000000 | The work units the proof over the rows together may spend, or what the work limit leaves if less; past it the proof claims nothing. On 2000 generated models with a point moved by a half it settles 870, 876 and 881 at 4e5, 4e6 and 4e7, for 14e6, 73e6 and 546e6 units in all; at about 1.4e8 units a second a stopped proof costs 0.03 s (`bench/measurements/02-486/`) |
| `RELAX_SHADOW_CELLS` | 16384 | The most numbers that proof holds at once over its open shadows and splinters; a branch that needs more claims nothing. On the same models it settles 876 at 4096, 16384 and 65536 cells on one seed, and 830, 831 and 832 on another (`bench/measurements/02-486/`) |

## The conic interior point

All in `src/conic.c`. The walk runs on a Ruiz-scaled copy, so its
tolerances are magnitudes there; the Newton finish and the checks run on the
model as loaded. The readings are `bench/measurements/02-253/` (3000
generated models, one variant at a time) and `bench/measurements/02-254/`
(the 29 continuous CBLIB 2014 instances under 70 MB). "Fail" counts
generated models that fail a check, always as a numerical error; the
variants were read with `CONIC_REG` at 1e-8, where 12 fail. At the values
below, 8 fail, and CBLIB gives 26 optima, all taken by the checker.

| Name | Value | What it decides |
|---|---|---|
| `CONIC_TOL` | 1e-10 | The walk stops `OPTIMAL` when relative primal, dual and gap measures are at or below it; the gap takes the larger of the objectives' difference and `s'z`, since without `s'z` the checker refused 9 of 28 CBLIB optima. 1e-9 fails 13; 1e-11 fails 12 for 13% more work (`bench/measurements/02-254/`) |
| `CONIC_STALL_ITERS` | 3 | Iterations without a new best after which a walk within `CONIC_TOL_ROUGH` stops. 3 is the smallest that cuts no walk short; 1 and 2 change answers (`bench/measurements/02-254/`) |
| `CONIC_TOL_STALL` | 1e-8 | A stopped walk's point within this answers `OPTIMAL` after the Newton finish. Not swept on its own |
| `CONIC_TOL_ROUGH` | 1e-6 | A stopped walk's point within this stands only if the checker takes both sides. 1e-8, which turns the rule off, fails 14; 1e-5 reads like 1e-6 |
| `CONIC_TOL_INFEAS` | 1e-8 | The infeasibility and ray certificate tests, with `tau < kappa`. 1e-7 fails 23 on rays too rough for the checker; 1e-9 fails 16 and loses three planted infeasibilities |
| `CONIC_TOL_INFEAS_STALL` | 1e-5 | The same tests on a stalled walk, still checked. 1e-6 fails 13; 1e-4 reads like 1e-5 |
| `CONIC_MAX_ITER` | 200 | Iterations before the walk stops; the longest of the 3000 takes 26. Not swept |
| `CONIC_STEP` | 0.99 | The fraction of the step to the cones' boundary taken. 0.95 fails 14 for 19% more iterations; 0.999 fails 10 for 45% more work |
| `CONIC_REG` | 1e-7 | Static regularisation of the quasi-definite Newton systems. 1e-9 to 1e-6 fail 61, 12, 10 and 11; 1e-6 leaves a dual violation of 1.7e-6, while 1e-7 keeps every optimum clean for 2.8% more work than 1e-8 |
| `CONIC_PIVOT` | 1e-13 | The floor under an LDL pivot, replaced with its sign kept. Not swept |
| `CONIC_REFINE` | 10 | Passes of iterative refinement against the unregularised system. Not swept |
| `CONIC_REFINE_CUT`, `CONIC_REFINE_NEAR` | 0.5, 1e-12 | The refinement stops at a pass that does not bring the residual under this share of the last one, once the residual is within the second of the right-hand side. With no second test, or at 1e-11, `qssp180`'s bound loses 4x to 10x; at 1e-12 none of CBLIB's 29 regresses, for 0.88x the work (`bench/measurements/02-553/`) |
| `CONIC_REFINE_LARGE` | 1000 | The columns and rows, together, from which the two above apply. On smaller models all the passes run: with the stop on every size `tests/data/mip_prop_window.mps` and `cone_mirror_fallback.mps` end `numerical_error`. 200 passes the same tests; nothing between was read (`bench/measurements/02-553/`) |
| `CONIC_RUIZ` | 10 | Rounds of Ruiz equilibration; a cone's rows share one factor. Not swept |
| `CONIC_SCALE_MIN`, `CONIC_SCALE_MAX` | 1e-4, 1e4 | The clamp on every Ruiz factor and the objective's scale. Not swept |
| `CONIC_STALL_STEP` | 1e-10 | A step below this is a stall. Not swept |
| `CONIC_NEWTON_STEPS` | 2 | Newton steps of the finish; a step that does not lower the KKT residual is undone. One step fails 15; four read like two for 1.5% more work |
| `CONIC_FINISH_REG` | 1e-11 | The regularisation of the active constraints' rows when the checker refuses the finish's point and the finish runs again from the walk's point; the first finish keeps `CONIC_REG`, which damps a step on an active set that does not hold together. Where two active constraints' gradients nearly meet, `CONIC_REG` stops each step short of the rows. 1e-9 leaves 02-255 seed 4's model 533 refused; 1e-11 and 1e-13 solve it and change no answer of 02-253, 02-255 and 02-326 (`bench/measurements/02-458/`) |
| `CONIC_NEWTON_WIDE` | 64 | A boundary cone wider than this enters the finish as a diagonal plus a rank-one term, since CBLIB's widest cones made the dense form too large. 16 and 256 read the same (`bench/measurements/02-254/`) |
| `CONIC_PSD_TOL` | 1e-10 | A quadratic row's pivoted Cholesky stops at a pivot below this times the largest; a nonzero remainder refuses the row as not convex. Not swept |
| `CONIC_QC_DENSE` | 3000 | The most columns a quadratic row's `Q` may tie together and still be factored dense. A column fixed at 0 that has no linear entry and is in no cone is left out of the factor first (`bench/measurements/02-376/`). Not swept |
| `CONIC_QC_SPLIT` | 300 | A row over more columns than this is split where its `Q` falls apart, or through its sparse factor. At 2900 columns the dense factor takes 5.6 s and the split 0.05 s (`bench/measurements/02-534/`). Not swept |
| `CONIC_QC_SPARSE` | 8 | Entries a column for a `Q` to count as sparse there. Not swept |
| `CONIC_QC_GROUP` | 64 | Columns that share one piece of a split row. Not swept |
| `CONIC_QC_RIDGE` | 1e-10 | What the sparse factor adds to the diagonal, as a share of `Q`'s largest entry; the model's own convexity check adds the same. Not swept |
| `CONIC_FLAT_ROWS` | 8 | When the checker refuses an optimum of a continuous model, the most quadratic rows, each active at the refused point, whose smallest value over the rest of the model is computed by a solve of its own. A row whose smallest value is its side within the dual tolerance is held there: its curved columns fixed, or tied by a row where its matrix has cross terms, and its linear part kept on its side. Not swept: 02-427's 18 models have one such row each (`bench/measurements/02-446/`) |
| `CONIC_FLAT_CONES` | 8 | When the checker refuses an optimum of a continuous model at a point it takes as primal feasible, the most cones, each on its boundary at that point, whose room over the rest of the model is computed by a solve of its own: the most `t`, at most 1, that can be taken off the cone's head (both heads of a rotated cone). A cone whose `t` is within the primal tolerance of 0 has no point strictly inside and is held on the ray through the solve's point, every member tied to the head (the larger head of a rotated cone), or with its columns fixed at 0 when that point is its tip. The model solved again with those cones held stands only if its objective is within `sqrt(CONIC_TOL_ROUGH)` of the refused point's, relative, since on a piece with no interior a point within tolerance moves the objective by about the square root of it (`bench/measurements/02-431/`): a hold off by more came from a point the solve could not place. Not swept: 02-431's continuous disagreements hold at most two cones (`bench/measurements/02-452/`) |
| `CONIC_RAY_ZERO` | 1e-7 | Ray parts and certificate multipliers below this times the largest are zeroed before the checker sees them; it also bounds a narrower cleanup tried first (`bench/measurements/02-263/`). 1e-9 fails 91; 1e-5 reads like 1e-7 |
| `CONIC_RAY_ACTIVE` | 1e-6 | A refused ray is projected, by conjugate gradients, onto the rows it moves by less than this times the row's traffic; this took seed 2 from 24 failures to 3. 1e-8 and 1e-4 read the same |
| `CONIC_RAY_ITERS`, `CONIC_RAY_TOL` | 100, 1e-24 | Steps of that projection and its stop. Not swept |
| `CONIC_NEWTON_ROUNDS` | 4 | Runs of the Newton finish, each dropping the columns whose reduced cost pushes them off their bound. 3 or more solve CBLIB's three `sched_*_orig` at the same work; 1 solves none (`bench/measurements/02-273/`) |
| `CONIC_SQP_ROUNDS` | 8 | Quadratic programs on the quadratic rows' linearisation, for a QCQP whose optimum the checker refuses or whose walk ends with no answer. On 02-371's 450 models, 58 take them: from a refused optimum 1 to 4, from the feasibility walk's point 5 to 7 (`bench/measurements/02-372/`). Not swept |
| `CONIC_SQP_PROX` | 1e-4 | The proximal term `ρ/2·‖x − x_k‖²` in each of those programs. From 1e-5 to 1e-4 all 58 and QPLIB_2456 pass; at 1e-6 QPLIB_2456's program does not converge; at 1e-3 one of the 58 fails, at 1e-2 21, at 1 46 (`bench/measurements/02-372/`) |
| `CONIC_LOOSE_MARGIN` | 1e-9 | Outside a tree node, a linear row whose box activity stays inside its sides by this times `1 + Σ\|a_ij bound_j\|` leaves the walk (`tests/data/g_cone_badbox.mps`, `bench/measurements/02-322/`). Not swept |
| `CONIC_CERT_TILT` | 32 | The ladder width, `2^-32` to `2^32` of the step, when a refused certificate is re-weighted. 32 or wider fixes 11 of 12 ball models; 12 and 24 fix 10 (`bench/measurements/02-270/`) |
| `CONIC_CERT_SWEEPS` | 1 | Passes over the rows of that search. 2, 3 and 6 fix the same 11 |
| `CONIC_CERT_CALLS` | 1024 | Checker calls the coordinate climb may make, each charged the model's size in work units. 256 fixes 7, 512 fixes 8, 1024 and above 11 |
| `CONIC_EXP_START` | 1.2909277098569579, 0.80510200158479539, -0.82783839906567858 | Where the walk starts an exponential cone: the point whose barrier gradient is its own negative, so it is its own dual, as `(1, 0, ...)` is for a second-order cone. Derived, not swept |
| `CONIC_EXP_BACK` | 0.8 | The factor a step shortens by until every exponential cone stays inside and near the path. Over 6000 generated programs and 34 CBLIB files 0.5 costs 30% more iterations and 0.7 10%; 0.9 costs 7% fewer and leaves 7 programs with no answer against 6 (`bench/measurements/02-558/`, `sweep.txt`) |
| `CONIC_EXP_SPREAD` | 1e-6 | How near the path: a step is taken when this times `mu` times the scaling's spread is at most 1. 1e-8 leaves 5 of the same programs with no answer, 1e-6 6, 1e-4 8 and 1e-2 11 |
| `CONIC_EXP_ROUGH` | 1e-4 | `CONIC_TOL_ROUGH` for a model with an exponential cone: the finish starts from a stopped walk's point within this, and the checker judges the result. At 1e-6 8 programs with an optimum end as numerical errors; 1e-5, 1e-4 and 1e-3 read the same |
| `EXP_CENTRAL` | 1e-10 | In `src/expcone.c`: when the point and its dual are closer to the central path than this times `mu`, the scaling is the dual barrier's Hessian and not the update. 1e-14, 1e-12 and 1e-6 read the same on the programs, and 1e-12 loses one CBLIB model; the Hessian always, at 1e30, leaves 674 with no answer |
| `EXP_NEWTON` | 40 | In `src/expcone.c`: the most Newton steps of the scalar equation for a dual point's mate. Not swept |
| `LN2_HIGH`, `LN2_LOW` | 0x1.62e42fefa38p-1, 0x1.ef35793c7673p-45 | In `src/expcone.c`: `ln 2` in two parts, the first short enough that its product with any exponent is exact. Derived, not swept |

## The conic tree

`src/conictree.c` is the branch and bound for a model with cones or
quadratic rows and integer columns. Its gap is `MIP_GAP`. The reading is
`bench/measurements/02-255/`, 3000 generated models checked against brute
force.

| Name | Value | What it decides |
|---|---|---|
| `CT_INT_TOL` | 1e-6 | A value within this of an integer is integral; also the zero of an SOS member and the margin a semi-continuous column must reach. `MIP_INT_TOL`'s value. Not swept: every answer agrees with brute force to 2.5e-16 |
| `CT_PC_EPS` | 1e-6 | The floor under each gain in the pseudocost product, as in the MIP tree. Not swept |
| `CT_OUTER_AFTER` | 5 | Nodes the conic tree takes before the linear tree over tangent rows is tried. `uflquad-psc-20-150` closes in 5. From the root, without them, 13 of CBLIB's 80 end with a wider gap and 29 close; with them 33 close (`bench/measurements/02-533/`) |
| `CT_OUTER_TRY`, `CT_OUTER_LEAST` | 20, 1e7 | The linear tree's trial: this many times the work so far, and no less than the second. Not swept |
| `CT_OUTER_GAIN` | 0.1 | The share of the gap the trial has to close for the linear tree to take the rest of the work. Not swept |
| `CT_TANGENT_TOL` | 1e-7 | How far a point may leave a cone or a quadratic row, as a share of its size, before a whole-valued point gets a tangent. Held at the primal tolerance |
| `CT_TANGENT_NODE` | 1e-3 | The same at a fractional node. Ten times `CT_TANGENT_TOL` once the node's bound is within `CT_TANGENT_NEAR` of the best point: at 1e-3 alone a model of 6 integer columns took 3000 nodes instead of 14 |
| `CT_TANGENT_NEAR` | 1e-2 | That distance, as a share of the best objective. Not swept |
| `CT_TANGENT_ROOT`, `CT_TANGENT_CLOSE` | 30, 10 | Rounds of tangents at the root and at a node near the best point; one round at any other. Not swept |
| `CT_SPLIT_FROM` | 3 | The fewest columns beside its head for a cone, or squares for a row, to be split into pieces of one column. Not swept |
| `CT_BATCH_MAX` | 64 | The largest round `mip_tree_batch` can ask the conic tree for. A cap; the default round is 1 (`bench/measurements/02-264/`) |

The conic tree's root rounding and halving dive take the MIP tree's switches
and `MIP_DIVE_HEURISTIC`. The MIP tree runs the same two at the root of a
quadratic model with no incumbent (`bench/measurements/02-259/`). Rounding
at deeper nodes was refused (`conic-rounding-schedule`).

## The other constants

The first group decides a solve. The rest are sizes a format or a buffer
sets, and cadences of checks and output.

| Name | Value | What it decides |
|---|---|---|
| `STALL_FACTOR` | 10 | The dual turns to Bland's rule after `STALL_FACTOR * (nrow + ncol + 1)` iterations without a better total infeasibility. The longest plateau on a terminating instance is 1.67 times its size (measured in commit 0661af8) |
| `PERTURB_STALL_FACTOR` | 1 | The dual perturbs its costs (`DUAL_PERTURB`) after this times `nrow + ncol + 1` iterations without progress, in every solve including MIP nodes. At 1 every Netlib instance that moves gets better; 0.5 makes `pilot` and `truss` worse (`bench/measurements/02-280/`, `bench/measurements/02-333/`). Perturbing at the start was refused (`dual-perturb-at-start`) |
| `PERTURB_DEGENERATE_STEPS` | 200 | In the MIP root's LP and in its cut rounds' re-solves, the dual also perturbs its costs once this many steps in a row are degenerate, the entering column's reduced cost within `DUAL_TOL`. Every step of `neos-4532248-waihi`'s and `academictimetablesmall`'s first cut re-solve was degenerate and neither ended in 300 s. At 200 MIPLIB 3 does not move; perturbing at the first step put `enigma` at 42x, after 50 steps `misc07` at 1.76x, after 100 `enigma` at 1.16x (`bench/measurements/02-510/`) |
| `PERTURB_NODE_STEPS` | 50 | Under the MIP root, once a tree's relaxations are dear (`MIP_NODE_PERTURB_ITERS`), the dual perturbs its costs after this many degenerate steps in a row. When the perturbed solve then goes `PERTURB_STALL_FACTOR` times `nrow + ncol + 1` iterations without progress, it starts again without this rule. On `neos-911970`, iterations a node relaxation: 204 without it, and 53, 41, 83, 83 and 114 at 25, 50, 100, 200 and 400. On MIPLIB 3, 25 costs `misc07` 1.14x and 50 costs nothing (`bench/measurements/02-564/`) |
| `NOISE_MARGIN` | 1e5 | A wrong-signed reduced cost below `NOISE_MARGIN * DBL_EPSILON` times its column's traffic is rounding when the simplex re-enters a column. Noise and real costs sit seven orders apart and 1e5 is the middle (measured in commit af171bc) |
| `SPARSE_ALPHA_DEN` | 4 | The pricing row goes through its pattern while it holds at most `nvar / SPARSE_ALPHA_DEN` entries (measured in commit 0af0412) |
| `SPARSE_RHO_DEN` | 4 | The row `rho` goes through its pattern while it holds at most `nrow / SPARSE_RHO_DEN` entries (measured in commit 9e400be) |
| `SPARSE_COL_DEN` | 8 | The forward solve keeps its answer's pattern while it holds at most `nrow / SPARSE_COL_DEN` entries. Not measured |
| `BFRT_BLOCK` | 64 | The long step's ratio test keeps the least ratio of each block of this many candidates, and a step looks again at the two blocks it changes. The candidate picked and the work are the same at any value; only the seconds move. Not swept (`bench/measurements/02-521/`) |
| `PIVOT_SEARCH_LIMIT` | 4 | Candidates the Markowitz search examines once it holds an acceptable pivot. Not swept |
| `REPAIR_ATTEMPTS` | 4 | Repairs of a singular basis in one refactorization, a backstop. Not swept |
| `MIP_STEER_ROUNDS` | 1000 | Rounds of a node callback at one node, a backstop. Not swept |
| `CONIC_RAY_PROBE_TOL` | 1e-6 | The ray checker's tolerance for a direction the conic solve finds. Not swept |
| `VERIFY_PROD_BITS` | 256 | The exact verifier's bound keeps a longer product as its top 256 bits and an exponent, rounded up. Not swept |
| `GEO_MAX_PASS` | 20 | Passes of geometric-mean scaling, reached only by tests (`docs/scaling.md`). Not swept |
| `GEO_TOL` | 1e-3 | Geometric scaling stops when the row spread improves by less than this in log2. Not swept |
| `CR_MAX_ITER` | 30 | Conjugate-gradient iterations of Curtis-Reid scaling. Not swept |
| `CR_TOL` | 1e-8 | Curtis-Reid stops when `r'z` falls to `CR_TOL^2` of its start. Not swept |
| `BIG` | 2^996 | Above it `jm_two_product_residue` returns 0, since `SPLIT` times the factor could overflow. Arithmetic |
| `SPLIT` | 134217729 | `2^27 + 1`, Dekker's constant for the exact product. Arithmetic |
| `CONCURRENT_ARMS` | 3 | The concurrent solve's arms: dual, primal, barrier |
| `PROGRESS_EVERY` | 64 | Simplex iterations between progress callbacks |
| `LOG_EVERY` | 1000 | Simplex iterations between log lines |
| `MIP_LOG_EVERY` | 100 | Branch-and-bound nodes between log lines |
| `OSIL_INF` | 1e30 | OSiL's infinity, set by the format |
| `QPLIB_INF` | 1e20 | QPLIB's infinity until the file's own line sets it |
| `NAME_MAX_LEN` | 255 | The longest name the LP reader takes |
| `MAXTOK` | 16 | The most fields on one MPS line |
| `OSIL_MAX_ATTR` | 16 | The most attributes the OSiL reader keeps on one tag |
| `JM_NAME_BUF` | 24 | The buffer for a positional name such as `C<j+1>` |
| `JM_NL_OPTIONS` | 9 | The option slots of a `.nl` header |
| `SLURP_CHUNK` | 65536 | Bytes per read of a file into its growing heap buffer |
| `JM_READ_DECLARED_FLOOR` | 2^20 | The largest declared count the `.nl`, QPLIB, CBF and OSiL readers take from a file shorter than that count in bytes (`jm_declared_fits`), so a tiny file cannot make the reader allocate terabytes. Real files reach 0.069 counts per byte (`bench/measurements/02-277/`) |
| `WINDOW` | 32768 | DEFLATE's window (RFC 1951) |
| `MIN_MATCH`, `MAX_MATCH` | 3, 258 | DEFLATE's shortest and longest match (RFC 1951) |
| `HUFF_MAXSYM` | 288 | The literal and length alphabet of RFC 1951 |
| `GZ_FHCRC`, `GZ_FEXTRA`, `GZ_FNAME`, `GZ_FCOMMENT`, `GZ_RESERVED` | 0x02, 0x04, 0x08, 0x10, 0xe0 | The gzip header's flag bits (RFC 1952) |
| `HASH_BITS`, `HASH_SIZE` | 15, 32768 | The deflate encoder's hash table over three-byte prefixes. Not swept |
| `CHAIN_MAX` | 128 | Earlier positions the encoder tries per match; the output is 1.3387x `gzip -9`'s size (`bench/measurements/02-217/`). Not swept |

`JM_WORK_NONZERO`, `JM_WORK_ELIMINATED`, `JM_WORK_UPDATE` and
`JM_WORK_FACTOR` are the work units' weights, and `docs/work-units.md`
carries them.
