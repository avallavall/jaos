/* SPDX-License-Identifier: Apache-2.0 */

#include "jaos_internal.h"
#include "jaos_sys.h"

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

constexpr double MIP_INT_TOL = 1e-6;

constexpr double MIP_GAP = 1e-6;

constexpr int64_t MIP_CUT_ROUNDS = 1;
constexpr int64_t MIP_GOMORY_MORE = 20;
constexpr double MIP_GOMORY_MORE_STALL = 1e-4;
constexpr double MIP_GOMORY_MORE_NZ = 10.0;
constexpr double MIP_GOMORY_ROUND_NZ = 1.0;

constexpr int64_t MIP_CUT_DEPTH = 3;

constexpr int64_t MIP_NODE_CUT_CAP = 4;

constexpr int64_t MIP_COVER_ROUNDS = 4;

constexpr int64_t MIP_CLIQUE_ROUNDS = 4;
constexpr int64_t MIP_ZERO_HALF_ROUNDS = 0;
constexpr int64_t MIP_ZERO_HALF_ROW_CAP = 100;
constexpr int64_t MIP_ZERO_HALF_TRIPLE_CAP = 40;
constexpr int64_t MIP_ZERO_HALF_CUT_CAP = 50;
constexpr int64_t MIP_FLOW_COVER_ROUNDS = 5;
constexpr int64_t MIP_FLOW_COVER_CUT_CAP = 50;

constexpr int64_t MIP_HULL_ROUNDS = 20;
constexpr int64_t MIP_HULL_COLS = 8;
constexpr int64_t MIP_HULL_POINTS = 1024;
constexpr int64_t MIP_HULL_KEEP = 10;
constexpr bool MIP_CONFLICTS = true;
constexpr bool MIP_SYMMETRY = false;
constexpr bool MIP_ORBITAL = true;
constexpr int64_t MIP_SYMMETRY_WORK = 250;
constexpr int64_t MIP_SYMMETRY_MORE = 1000;
constexpr double MIP_SYMMETRY_FULL = 5.0;
constexpr double MIP_SYMMETRY_CUTS = 0.5;
constexpr double MIP_SYMMETRY_CLOSE = 0.9;
constexpr double MIP_BRANCH_TIE = 1e-9;
constexpr int64_t MIP_CONFLICT_MAX = 32;
constexpr double MIP_CONFLICT_GAP = 1e-9;
constexpr int64_t MIP_DUAL_PROOFS = 600;
constexpr double MIP_PROOF_RANGE = 1e8;
constexpr double MIP_PROOF_ROUNDOFF = 1e-9;
constexpr int64_t MIP_PROOF_PASSES = 4;
constexpr int64_t MIP_PROOF_TRIAL = 100;
constexpr double MIP_PROOF_PAYS = 1.0;
constexpr int64_t MIP_PROOF_IDLE = 200;
constexpr int64_t MIP_PROOF_REREAD = 1000;
constexpr int64_t MIP_PROOF_WINDOW = 1000;
constexpr int64_t MIP_PROOF_FLOOR = 25;
constexpr double MIP_PROOF_SHARE = 0.5;
constexpr int64_t MIP_CLIQUE_ROW_CAP = 64;

constexpr double MIP_CUT_STALL = 0.0;

constexpr double MIP_NODE_CUT_STALL = 0.0;

constexpr bool MIP_ROOT_CUT_DROP = true;

constexpr bool MIP_COVER_LIFT = false;

constexpr int64_t MIP_MIR_ROUNDS = 6;
constexpr int64_t MIP_MIR_MORE = 20;
constexpr double MIP_MIR_MORE_STALL = 1e-4;
constexpr int64_t MIP_MIR_STEPS = 20;
constexpr double MIP_MIR_STEPS_LIFT = 0.1;
constexpr double MIP_MIR_FLIP_GAIN = 1e-9;

constexpr int64_t MIP_MIR_DELTAS = 8;

constexpr double MIP_MIR_ROUND = 1e-9;

constexpr int64_t MIP_MIR_AGGREGATE = 6;
constexpr double  MIP_MIR_AGG_GAIN = 1e-2;

constexpr int64_t MIP_DIVE_HEURISTIC = 50;

constexpr double MIP_DIVE_SOLVE_CAP = 1.0;

constexpr int64_t MIP_DIVE_HEURISTIC_DEPTH = 0;

constexpr int64_t MIP_RINS = 50;

constexpr int64_t MIP_LOCAL_BRANCHING = 0;

constexpr int64_t MIP_BATCH_MAX = 64;

constexpr int64_t MIP_NODE_SELECT = 1;

constexpr bool MIP_RESTART = false;

#ifndef JAOS_MIP_RESTART_FRAC_VALUE
#define JAOS_MIP_RESTART_FRAC_VALUE 0.2
#endif
constexpr double MIP_RESTART_FRAC = JAOS_MIP_RESTART_FRAC_VALUE;

#ifndef JAOS_MIP_ESTIMATE_BOUND_EVERY_VALUE
#define JAOS_MIP_ESTIMATE_BOUND_EVERY_VALUE 5
#endif
constexpr int64_t MIP_ESTIMATE_BOUND_EVERY =
    JAOS_MIP_ESTIMATE_BOUND_EVERY_VALUE;

#ifndef JAOS_MIP_LOCAL_BRANCHING_NODES_VALUE
#define JAOS_MIP_LOCAL_BRANCHING_NODES_VALUE 1000
#endif
constexpr int64_t MIP_LOCAL_BRANCHING_NODES =
    JAOS_MIP_LOCAL_BRANCHING_NODES_VALUE;

constexpr int64_t MIP_START_NODES = 1000;

constexpr double MIP_MIR_LAMBDA = 1e6;

constexpr int64_t MIP_DIVE_BACKTRACK = 0;

constexpr double MIP_DIVE_GAP = 0.0;

constexpr double MIP_DIVE_DEGRADE = 0.0;

constexpr int64_t MIP_FEASPUMP = 20;

constexpr int64_t MIP_PUMP_FLIPS = 10;

constexpr bool MIP_PUMP_GENERAL = false;

constexpr double MIP_PUMP_OBJ = 0.5;

constexpr bool MIP_PUMP_ALWAYS = false;

constexpr bool MIP_RCFIX = true;
constexpr bool MIP_TIGHTEN = true;
constexpr bool MIP_PRESOLVE = true;
constexpr int64_t MIP_PRESOLVE_PASSES = 100;
constexpr int64_t MIP_PRESOLVE_PACKS = 10;
constexpr int64_t MIP_PRESOLVE_MERGE = 10000;
constexpr int64_t MIP_PRESOLVE_REPLACE = 20;
constexpr int64_t MIP_PRESOLVE_FILL = 20;
constexpr int64_t MIP_PRESOLVE_ONE_OF = 4;
constexpr int64_t MIP_PRESOLVE_ENDS = 10;
constexpr double MIP_PRESOLVE_RATIO = 1e3;
constexpr double MIP_PRESOLVE_CANCEL = 1e-13;
constexpr int64_t MIP_PRESOLVE_PROBE_WORK = 10000;
constexpr int64_t MIP_PRESOLVE_PROBE_DRY = 50;
constexpr int64_t MIP_PRESOLVE_PROBE_DRY_MIXED = 600;
constexpr int64_t MIP_PRESOLVE_PROBE_STEP = 10;
constexpr int64_t MIP_PRESOLVE_PROBE_ROUNDS = 10;
constexpr int64_t MIP_PRESOLVE_HOLD_ROUNDS = 20;
constexpr double MIP_PRESOLVE_HOLD_PAYS = 3.0;
constexpr double MIP_PRESOLVE_PROBE_MOVE = 0.05;
constexpr double MIP_PRESOLVE_PROBE_HOLD = 0.01;
constexpr double MIP_PRESOLVE_PROBE_WIDTH = 1e-3;
constexpr double MIP_PRESOLVE_PROBE_TOL = 1e-6;
constexpr double MIP_PRESOLVE_PROBE_SLACK = 1e-7;
constexpr bool MIP_PROBING = false;
constexpr int64_t MIP_PROBING_ROUNDS = 2;
constexpr double MIP_PROBING_CAP = 1.0;
constexpr bool MIP_CLIQUE_FIX = true;

constexpr double MIP_RCFIX_SLACK = 1e-6;

constexpr int64_t MIP_PROPAGATE = 0;

constexpr int64_t MIP_PROPAGATE_DEPTH = -1;

constexpr int64_t MIP_QUAD_PROPAGATE = 4;

constexpr double MIP_PROP_SLACK = 1e-9;
constexpr double MIP_TIGHTEN_MIN = 1e-9;

constexpr int64_t MIP_IMPLIED_PASSES = 20;
constexpr double MIP_PARITY_WORK = 100.0;
constexpr double MIP_IMPLIED_MOVE = 1e-3;

#ifndef JAOS_MIP_NET_MIN_COLS_VALUE
#define JAOS_MIP_NET_MIN_COLS_VALUE 50
#endif
constexpr int64_t MIP_NET_MIN_COLS = JAOS_MIP_NET_MIN_COLS_VALUE;
constexpr double MIP_NET_SHARE = 1.0 / 3.0;
constexpr int64_t MIP_NET_ROUNDS = 100;
constexpr double MIP_NET_STALL = 1e-4;
constexpr int64_t MIP_NET_CUT_CAP = 200;
constexpr double MIP_NET_PARALLEL = 0.5;
constexpr double MIP_NET_HEUR_CAP = 0.25;
constexpr double MIP_NET_F0_HI = 1e-6;
constexpr int64_t MIP_NET_POOL_CAP = 200;
constexpr double MIP_NET_POOL_EFF = 1e-4;
constexpr double MIP_NET_POOL_SLACK = 1e-6;
constexpr int64_t MIP_CUTSET_COST = 2000;
constexpr double MIP_VUB_BREACH = 1e-6;
constexpr double MIP_CUTSET_PARALLEL = 0.9;

constexpr int64_t MIP_ROUND_NODES = 4;
constexpr int64_t MIP_ROUND_MIN_NODES = 20;
constexpr double MIP_ROUND_TRIAL_WORK = 5e7;
constexpr double MIP_ROUND_NODE_WORK = 1e5;
constexpr int64_t MIP_ROUND_SIZE = 5000000;
constexpr int64_t MIP_LATE_ROUNDS = 60;
constexpr int64_t MIP_LATE_WINDOW = 5;
constexpr double MIP_LATE_STALL = 0.02;
constexpr double MIP_LATE_PACE = 4.0;
constexpr double MIP_LATE_SHARE = 1.0;
constexpr int64_t MIP_LATE_FLOOR = 20000;
constexpr double MIP_LATE_PARALLEL = 0.8;
constexpr int64_t MIP_NODE_POOL_AFTER = 100;
constexpr int64_t MIP_NODE_POOL_DEPTH = 5;
constexpr int64_t MIP_NODE_POOL_ROUNDS = 5;
constexpr int64_t MIP_NODE_POOL_CAP = 50;
constexpr int64_t MIP_NODE_POOL_AGE = 80;
constexpr int64_t MIP_NODE_POOL_TRIAL = 50;
constexpr double MIP_NODE_POOL_PAYS = 0.2;
constexpr int64_t MIP_NODE_POOL_FEW = 2;
constexpr double MIP_NODE_POOL_SHARE = 0.25;
constexpr double MIP_NODE_POOL_STALL = 1e-4;
constexpr double MIP_TABLEAU_NOISE = 1e-10;
constexpr int64_t MIP_PERIOD_ROUNDS = 60;
constexpr int64_t MIP_PERIOD_WINDOW = 10;
constexpr double MIP_PERIOD_STALL = 1e-3;
constexpr int64_t MIP_PERIOD_COST = 2000;
constexpr int64_t MIP_PERIOD_CAP = 400;
constexpr double MIP_PERIOD_PARALLEL = 0.999;
constexpr int64_t MIP_PERIOD_DEPTH = 15;
constexpr int64_t MIP_PERIOD_NODE_COST = 300;
constexpr int64_t MIP_PERIOD_NODE_CAP = 20;
constexpr double MIP_PERIOD_NODE_PARALLEL = 0.9;

constexpr int64_t MIP_FJ_WORK = 20000;
constexpr int64_t MIP_FJ_SAMPLE = 25;
constexpr int64_t MIP_FJ_SORT_RUN = 16;
constexpr int64_t MIP_FJ_AHEAD = 16;
constexpr double MIP_FJ_SUM_ERROR = 0x1p-50;
constexpr double MIP_FJ_ROOT = 0.5;
constexpr int64_t MIP_FJ_NODE_WORK = 2000;
constexpr double MIP_FJ_SHARE = 0.1;
constexpr int64_t MIP_FJ_CUTOFF_TRIES = 8;
constexpr int64_t MIP_LOCAL_BRANCHING_SLOW = 10;
constexpr int64_t MIP_LOCAL_BRANCHING_SLOWER = 4;
constexpr double MIP_LOCAL_BRANCHING_SHARE = 4.0;
constexpr double MIP_HEUR_ROOT = 0.5;
constexpr int64_t MIP_HEUR_FLOOR = 20000;
constexpr int64_t MIP_SWAP_WORK = 5000;
constexpr int64_t MIP_ANNEAL_WORK = 5000;
constexpr int64_t MIP_ANNEAL_SAMPLE = 1000;
constexpr double MIP_ANNEAL_COOL = 1e-3;
constexpr int MIP_ANNEAL_LEVELS = 64;
constexpr int64_t MIP_LINK_WORK = 50000;
constexpr int64_t MIP_LINK_SAMPLE = 30;
constexpr int64_t MIP_LINK_STALL = 4;
constexpr int64_t MIP_SCHED_WORK = 5000;
constexpr double MIP_SCHED_STEP = 1e-4;
constexpr double MIP_BIGM_RATIO = 1e3;
constexpr int64_t MIP_BIGM_WORK = 20000;
constexpr double MIP_BIGM_SHARE = 0.3;
constexpr int MIP_BIGM_KICK = 4;
constexpr int MIP_BIGM_KICK_TRIES = 10;
constexpr int64_t MIP_BIGM_EVERY = 100;

constexpr int64_t MIP_SUBMIP_NODES = 500;
constexpr double MIP_SUBMIP_FIXED = 0.3;
constexpr int64_t MIP_SUBMIP_WORK = 20000;
constexpr int64_t MIP_SUBMIP_EVERY = 10;
constexpr double MIP_SUBMIP_SHARE = 0.1;
constexpr double MIP_SUBMIP_ROOT = 0.5;
constexpr double MIP_SUBMIP_WIDEN = 1.5;
constexpr double MIP_SUBMIP_WIDEST = 20.0;
constexpr int64_t MIP_AHEAD_ROUNDS = 2;

constexpr int64_t MIP_ZI_PASSES = 5;
constexpr int64_t MIP_ZI_TRIAL = 500;
constexpr bool MIP_ZI_ROUND = true;
constexpr int64_t MIP_CROSS_POOL = 10;
constexpr int64_t MIP_CROSS_SOLS = 3;
constexpr double MIP_CROSS_FIXED = 0.5;
constexpr int64_t MIP_CROSS_EVERY = 100;
constexpr double MIP_CROSS_SHARE = 0.05;
constexpr double MIP_MUT_FIXED = 0.8;
constexpr int64_t MIP_MUT_EVERY = 200;
constexpr double MIP_MUT_SHARE = 0.05;
constexpr double MIP_GH_REWARD = 4.0;
constexpr double MIP_PDIVE_BATCH = 0.1;
constexpr int64_t MIP_PDIVE_BACKS = 50;
constexpr int64_t MIP_PDIVE_EVERY = 100;
constexpr double MIP_AIM_SHARE = 0.05;
constexpr double MIP_PDIVE_SHARE = 0.05;
constexpr double MIP_HOLD_ROWS = 0.05;
constexpr double MIP_HOLD_COLS = 0.01;
constexpr double MIP_HOLD_SHARE = 0.1;
constexpr int64_t MIP_HOLD_TRIAL = 500;

constexpr int64_t MIP_OBJ_DENOM = 100;
constexpr int64_t MIP_OBJ_LCM = 1000000;
constexpr double MIP_OBJ_FIT = 1e-9;
constexpr double MIP_OBJ_ROUND = 1e-6;
constexpr double MIP_OBJ_ROUND_REL = 1e-9;

constexpr double MIP_PROP_INFEAS = 1e-7;

constexpr double MIP_PROP_MOVE = 0.5;

constexpr bool MIP_NODE_MIR = true;

constexpr int64_t MIP_NODE_MIR_TRIAL = 50;

constexpr double MIP_NODE_MIR_PAYS = 0.25;

constexpr bool MIP_LATTICE = true;
constexpr int64_t MIP_LATTICE_NODES = 1000;
constexpr int64_t MIP_LATTICE_COLS = 100;
constexpr double MIP_LATTICE_DENSITY = 0.5;
constexpr double MIP_LATTICE_DELTA = 0.99;
constexpr int64_t MIP_LATTICE_NEWTON = 100;
constexpr double MIP_LATTICE_CENTERED = 1e-6;
constexpr double MIP_LATTICE_RADIUS = 1e-6;
constexpr int64_t MIP_LATTICE_ENTRY = 1048576;
constexpr int64_t MIP_LATTICE_SWAPS = 1000000;

constexpr double MIP_CUT_AWAY = 0.01;

constexpr double MIP_CUT_DROP = 1e-9;

constexpr double MIP_CUT_DYNAMISM = 1e6;

constexpr double MIP_CUT_SLACK = 1e-15;

constexpr double MIP_PC_EPS = 1e-6;

constexpr int64_t MIP_RELIABILITY = 4;
constexpr int64_t MIP_STRONG_CANDIDATES = 8;
constexpr double MIP_PROBE_SHARE = 0.1;
constexpr int64_t MIP_PROBE_ITERS = 1000;

constexpr int64_t MIP_NODE_PRESOLVE_TRIAL = 50;
constexpr double MIP_NODE_PRESOLVE_ITERS = 20.0;
constexpr int64_t MIP_NODE_PERTURB_ITERS = 30;
constexpr int64_t MIP_OPEN_PERTURB_ITERS = 1000;

constexpr int64_t MIP_NOINC_DIVE_AFTER = 1000;
constexpr int64_t MIP_OPEN_NODES = 500;
constexpr int64_t MIP_OPEN_AGAIN = 4;
constexpr int64_t MIP_NOINC_DIVE_BACKTRACKS = 100;
constexpr int64_t MIP_NOINC_PROPAGATE = 4;
constexpr int64_t MIP_ORBIT_PROPAGATE = 4;
constexpr int64_t MIP_DEAR_ROOT = 10000000;

constexpr double MIP_PROBE_CAP = 1.5;

constexpr int64_t MIP_PROBE_DEPTH = -1;

#ifndef JAOS_MIP_PROBE_LANE_WORK
#define JAOS_MIP_PROBE_LANE_WORK 150000
#endif
constexpr int64_t MIP_PROBE_LANE_WORK = JAOS_MIP_PROBE_LANE_WORK;

typedef struct {
    int64_t *start, *idx;
    double *val, *lo;
    double *eff;
    int64_t n, nnz;
    int64_t cap_start, cap_lo, cap_idx, cap_val, cap_eff;
} cutbuf;

static inline bool semi_live(const jaos_model *m, int64_t j)
{
    return m->col_semi != nullptr && m->col_semi[j] && m->col_lower[j] > 0.0;
}

static inline bool semi_broken(const jaos_model *m, int64_t j, double x)
{
    return semi_live(m, j) && x > MIP_INT_TOL &&
           x < m->col_lower[j] - MIP_INT_TOL;
}

static inline bool ind_inactive(const jaos_model *m, const double *x,
                                int64_t i)
{
    if (m->row_ind_col == nullptr || m->row_ind_col[i] < 0)
        return false;
    return fabs(x[m->row_ind_col[i]] - (double)m->row_ind_val[i]) > 0.5;
}

static int64_t indicator_violated(const jaos_model *m, const double *x)
{
    if (m->row_ind_col == nullptr)
        return -1;
    const double tol = jm_primal_tolerance(m);
    for (int64_t i = 0; i < m->num_row; i++) {
        if (m->row_ind_col[i] < 0 || ind_inactive(m, x, i))
            continue;
        double act = 0.0;
        for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++)
            act += m->ar_value[k] * x[m->ar_index[k]];
        if (act < m->row_lower[i] - tol || act > m->row_upper[i] + tol)
            return i;
    }
    return -1;
}

static void cutbuf_free(cutbuf *cb)
{
    free(cb->start); free(cb->idx); free(cb->val); free(cb->lo); free(cb->eff);
}

static int64_t cutbuf_compact(cutbuf *cb, bool *keep)
{
    int64_t n = 0, nnz = 0;
    for (int64_t r = 0; r < cb->n; r++) {
        if (!keep[r])
            continue;
        const int64_t s = cb->start[r], e = cb->start[r + 1];
        if (nnz != s) {
            memmove(cb->idx + nnz, cb->idx + s, (size_t)(e - s) * sizeof *cb->idx);
            memmove(cb->val + nnz, cb->val + s, (size_t)(e - s) * sizeof *cb->val);
        }
        cb->start[n] = nnz;
        cb->lo[n] = cb->lo[r];
        cb->eff[n] = cb->eff[r];
        nnz += e - s;
        n++;
    }
    cb->start[n] = nnz;
    cb->n = n;
    cb->nnz = nnz;
    free(keep);
    return n;
}

static int64_t cutbuf_keep_best(cutbuf *cb, int64_t cap)
{
    if (cap <= 0 || cb->n <= cap)
        return cb->n;
    bool *keep = calloc((size_t)cb->n, sizeof *keep);
    if (keep == nullptr)
        return -1;
    for (int64_t k = 0; k < cap; k++) {
        int64_t best = -1;
        for (int64_t r = 0; r < cb->n; r++)
            if (!keep[r] && (best < 0 || cb->eff[r] > cb->eff[best]))
                best = r;
        keep[best] = true;
    }
    return cutbuf_compact(cb, keep);
}

typedef struct {
    int64_t nz, r;
} cutsize;

static int cutsize_cmp(const void *pa, const void *pb)
{
    const cutsize *a = pa, *b = pb;
    if (a->nz != b->nz)
        return a->nz < b->nz ? -1 : 1;
    return (a->r > b->r) - (a->r < b->r);
}

static int64_t cutbuf_keep_sparse(cutbuf *cb, double budget)
{
    if ((double)cb->nnz <= budget)
        return cb->n;
    cutsize *ord = jm_alloc_array(cb->n, sizeof *ord);
    bool *keep = calloc((size_t)cb->n, sizeof *keep);
    if (ord == nullptr || keep == nullptr) {
        free(ord);
        free(keep);
        return -1;
    }
    for (int64_t r = 0; r < cb->n; r++)
        ord[r] = (cutsize){cb->start[r + 1] - cb->start[r], r};
    qsort(ord, (size_t)cb->n, sizeof *ord, cutsize_cmp);
    double used = 0.0;
    for (int64_t k = 0; k < cb->n; k++) {
        if (used + (double)ord[k].nz > budget)
            break;
        used += (double)ord[k].nz;
        keep[ord[k].r] = true;
    }
    free(ord);
    return cutbuf_compact(cb, keep);
}

typedef struct {
    double eff;
    int64_t r;
} cutrank;

static int cutrank_cmp(const void *pa, const void *pb)
{
    const cutrank *p = pa, *q = pb;
    if (p->eff != q->eff)
        return p->eff > q->eff ? -1 : 1;
    return p->r < q->r ? -1 : p->r > q->r;
}

static int64_t cutbuf_select(cutbuf *cb, int64_t nc, int64_t cap,
                             double maxpar, int64_t *work)
{
    if (cb->n <= 1)
        return cb->n;
    cutrank *rk = jm_alloc_array(cb->n, sizeof *rk);
    int64_t *sel = jm_alloc_array(cb->n, sizeof *sel);
    double *nrm = jm_alloc_array(cb->n, sizeof *nrm);
    double *dense = jm_calloc_array(nc > 0 ? nc : 1, sizeof *dense);
    bool *keep = jm_calloc_array(cb->n, sizeof *keep);
    int64_t n = -1;
    if (rk == nullptr || sel == nullptr || nrm == nullptr || dense == nullptr ||
        keep == nullptr)
        goto out;
    for (int64_t r = 0; r < cb->n; r++) {
        double s = 0.0;
        for (int64_t p = cb->start[r]; p < cb->start[r + 1]; p++)
            s += cb->val[p] * cb->val[p];
        nrm[r] = sqrt(s);
        rk[r] = (cutrank){cb->eff[r], r};
    }
    qsort(rk, (size_t)cb->n, sizeof *rk, cutrank_cmp);
    int64_t ns = 0;
    for (int64_t t = 0; t < cb->n && ns < cap; t++) {
        const int64_t r = rk[t].r;
        if (!(nrm[r] > 0.0))
            continue;
        for (int64_t p = cb->start[r]; p < cb->start[r + 1]; p++)
            dense[cb->idx[p]] = cb->val[p];
        bool ok = true;
        for (int64_t q = 0; q < ns && ok; q++) {
            const int64_t s = sel[q];
            double d = 0.0;
            for (int64_t p = cb->start[s]; p < cb->start[s + 1]; p++)
                d += dense[cb->idx[p]] * cb->val[p];
            *work += cb->start[s + 1] - cb->start[s];
            ok = fabs(d) <= maxpar * nrm[r] * nrm[s];
        }
        for (int64_t p = cb->start[r]; p < cb->start[r + 1]; p++)
            dense[cb->idx[p]] = 0.0;
        if (ok) {
            sel[ns++] = r;
            keep[r] = true;
        }
    }
    {
        int64_t m2 = 0, nnz = 0;
        for (int64_t r = 0; r < cb->n; r++) {
            if (!keep[r])
                continue;
            const int64_t s = cb->start[r], e = cb->start[r + 1];
            if (nnz != s) {
                memmove(cb->idx + nnz, cb->idx + s,
                        (size_t)(e - s) * sizeof *cb->idx);
                memmove(cb->val + nnz, cb->val + s,
                        (size_t)(e - s) * sizeof *cb->val);
            }
            cb->start[m2] = nnz;
            cb->lo[m2] = cb->lo[r];
            cb->eff[m2] = cb->eff[r];
            nnz += e - s;
            m2++;
        }
        cb->start[m2] = nnz;
        cb->n = m2;
        cb->nnz = nnz;
        n = m2;
    }
out:
    free(rk); free(sel); free(nrm); free(dense); free(keep);
    return n;
}

static bool cutbuf_append(cutbuf *dst, const cutbuf *src, int64_t r)
{
    const int64_t s = src->start[r], nz = src->start[r + 1] - s;
    if (!JM_GROW(dst->start, dst->cap_start, dst->n + 2) ||
        !JM_GROW(dst->lo, dst->cap_lo, dst->n + 2) ||
        !JM_GROW(dst->idx, dst->cap_idx, dst->nnz + nz) ||
        !JM_GROW(dst->val, dst->cap_val, dst->nnz + nz))
        return false;
    dst->start[dst->n] = dst->nnz;
    if (nz > 0) {
        memcpy(dst->idx + dst->nnz, src->idx + s, (size_t)nz * sizeof *dst->idx);
        memcpy(dst->val + dst->nnz, src->val + s, (size_t)nz * sizeof *dst->val);
    }
    dst->nnz += nz;
    dst->lo[dst->n] = src->lo[r];
    dst->n++;
    dst->start[dst->n] = dst->nnz;
    return true;
}

static jaos_status pool_add(jaos_model *lp, const cutbuf *pool,
                            const int64_t *which, int64_t n)
{
    int64_t nnz = 0;
    for (int64_t k = 0; k < n; k++)
        nnz += pool->start[which[k] + 1] - pool->start[which[k]];
    int64_t *start = jm_alloc_array(n + 1, sizeof *start);
    int64_t *idx = jm_alloc_array(nnz > 0 ? nnz : 1, sizeof *idx);
    double *val = jm_alloc_array(nnz > 0 ? nnz : 1, sizeof *val);
    double *lo = jm_alloc_array(n, sizeof *lo);
    double *up = jm_alloc_array(n, sizeof *up);
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (start == nullptr || idx == nullptr || val == nullptr ||
        lo == nullptr || up == nullptr)
        goto out;
    int64_t p = 0;
    for (int64_t k = 0; k < n; k++) {
        const int64_t c = which[k], s = pool->start[c], e = pool->start[c + 1];
        start[k] = p;
        for (int64_t q = s; q < e; q++) {
            idx[p] = pool->idx[q];
            val[p] = pool->val[q];
            p++;
        }
        lo[k] = pool->lo[c];
        up[k] = INFINITY;
    }
    start[n] = p;
    st = jaos_add_rows(lp, n, lo, up, p, start, idx, val);
out:
    free(start); free(idx); free(val); free(lo); free(up);
    return st;
}

typedef struct nshare nshare;

struct nshare {
    nshare *up;
    int64_t refs, kids, upn, len, nc, nrow, nfix, nwide, ncuts;
    int64_t *col, *cuts;
    double *wide;
    uint8_t *kind, *stat;
};

typedef struct {
    nshare *from, *chain;
    int64_t keep;
    double key;
    int64_t id;
    int64_t depth;
    int64_t nfix;
    int64_t *col;
    double *lo, *hi;
    bool *rcf;
    jaos_basis_status *cs, *rs;
    double frac;
    bool up;
    int64_t *cuts;
    int64_t ncuts;
    bool no_cuts;
    int64_t nrow, nperm;
    int64_t fcap;
    double est;
    int64_t hpos;
} bnode;

static void share_drop(nshare *s)
{
    while (s != nullptr && --s->refs == 0) {
        nshare *const up = s->up;
        free(s->cuts);
        free(s);
        s = up;
    }
}

static void share_kid_gone(nshare *s)
{
    if (s == nullptr || --s->kids > 0)
        return;
    free(s->cuts);
    s->stat = nullptr;
    s->cuts = nullptr;
}

static void node_free(bnode *n)
{
    if (n == nullptr)
        return;
    if (n->from != nullptr) {
        share_kid_gone(n->from);
        share_drop(n->from);
        free(n->col);
        free(n);
        return;
    }
    share_drop(n->chain);
    free(n->col); free(n->lo); free(n->hi); free(n->rcf); free(n->cs);
    free(n->rs);
    free(n->cuts);
    free(n);
}

typedef struct {
    bnode **v;
    int64_t n, cap;
    bool by_est;
} bheap;

static bool node_before(const bheap *h, const bnode *a, const bnode *b)
{
    const double ka = h->by_est ? a->est : a->key;
    const double kb = h->by_est ? b->est : b->key;
    return ka < kb || (ka == kb && a->id < b->id);
}

static void heap_swap(bheap *h, int64_t i, int64_t j)
{
    bnode *t = h->v[i];
    h->v[i] = h->v[j];
    h->v[j] = t;
    h->v[i]->hpos = i;
    h->v[j]->hpos = j;
}

static void heap_up(bheap *h, int64_t i)
{
    while (i > 0) {
        const int64_t p = (i - 1) / 2;
        if (!node_before(h, h->v[i], h->v[p]))
            break;
        heap_swap(h, i, p);
        i = p;
    }
}

static void heap_down(bheap *h, int64_t i)
{
    for (;;) {
        const int64_t l = 2 * i + 1, r = l + 1;
        int64_t best = i;
        if (l < h->n && node_before(h, h->v[l], h->v[best])) best = l;
        if (r < h->n && node_before(h, h->v[r], h->v[best])) best = r;
        if (best == i)
            break;
        heap_swap(h, i, best);
        i = best;
    }
}

static bool heap_push(bheap *h, bnode *x)
{
    if (!JM_GROW(h->v, h->cap, h->n + 1))
        return false;
    const int64_t i = h->n++;
    h->v[i] = x;
    x->hpos = i;
    heap_up(h, i);
    return true;
}

static bnode *heap_take(bheap *h, int64_t i)
{
    bnode *x = h->v[i];
    h->v[i] = h->v[--h->n];
    if (i < h->n) {
        h->v[i]->hpos = i;
        heap_up(h, i);
        heap_down(h, h->v[i]->hpos);
    }
    return x;
}

static bnode *heap_pop(bheap *h)
{
    return h->n == 0 ? nullptr : heap_take(h, 0);
}

static double open_key(const bheap *h, bnode *const *stack, int64_t n)
{
    double k = h->n > 0 ? h->v[0]->key : INFINITY;
    for (int64_t i = 0; i < n; i++)
        if (stack[i]->key < k)
            k = stack[i]->key;
    return k;
}

typedef struct {
    double key;
    int64_t id;
} kentry;

typedef struct {
    kentry *v;
    int64_t n, cap;
    bnode **byid;
    int64_t byid_cap;
} kheap;

static bool kentry_before(kentry a, kentry b)
{
    return a.key < b.key || (a.key == b.key && a.id < b.id);
}

static bool kheap_push(kheap *h, bnode *x)
{
    if (!JM_GROW(h->v, h->cap, h->n + 1) ||
        !JM_GROW(h->byid, h->byid_cap, x->id + 1))
        return false;
    h->byid[x->id] = x;
    int64_t i = h->n++;
    h->v[i] = (kentry){ x->key, x->id };
    while (i > 0) {
        const int64_t p = (i - 1) / 2;
        if (!kentry_before(h->v[i], h->v[p]))
            break;
        const kentry t = h->v[i]; h->v[i] = h->v[p]; h->v[p] = t;
        i = p;
    }
    return true;
}

static void kheap_prune(kheap *h)
{
    while (h->n > 0 && h->byid[h->v[0].id] == nullptr) {
        h->v[0] = h->v[--h->n];
        int64_t i = 0;
        for (;;) {
            const int64_t l = 2 * i + 1, r = l + 1;
            int64_t best = i;
            if (l < h->n && kentry_before(h->v[l], h->v[best])) best = l;
            if (r < h->n && kentry_before(h->v[r], h->v[best])) best = r;
            if (best == i)
                break;
            const kentry t = h->v[i]; h->v[i] = h->v[best]; h->v[best] = t;
            i = best;
        }
    }
}

static bool open_push(bheap *h, kheap *kh, bnode *x)
{
    if (!heap_push(h, x))
        return false;
    return !h->by_est || kheap_push(kh, x);
}

static bnode *open_pick(bheap *h, kheap *kh, bool by_bound)
{
    bnode *x = nullptr;
    if (h->by_est && by_bound) {
        kheap_prune(kh);
        if (kh->n > 0)
            x = heap_take(h, kh->byid[kh->v[0].id]->hpos);
    } else {
        x = heap_pop(h);
    }
    if (x != nullptr && h->by_est)
        kh->byid[x->id] = nullptr;
    return x;
}

static double open_bound(const bheap *h, kheap *kh, bnode *const *stack,
                         int64_t n)
{
    if (!h->by_est)
        return open_key(h, stack, n);
    kheap_prune(kh);
    double k = kh->n > 0 ? kh->v[0].key : INFINITY;
    for (int64_t i = 0; i < n; i++)
        if (stack[i]->key < k)
            k = stack[i]->key;
    return k;
}

static bool resume_within(const bnode *n, const bheap *h, kheap *kh,
                          bnode *const *stack, int64_t stack_n, double frac)
{
    if (frac <= 0.0)
        return true;
    const double best = open_bound(h, kh, stack, stack_n);
    if (!isfinite(best))
        return true;
    return n->key - best <= frac * (1.0 + fabs(best));
}

enum { FIX_ZERO, FIX_ONE, FIX_WIDE, FIX_BY_COST = 4 };

static void stat_put(uint8_t *to, int64_t at, const jaos_basis_status *s,
                     int64_t n)
{
    for (int64_t k = 0; k < n; k++)
        to[(at + k) / 4] |= (uint8_t)((unsigned)s[k] << (2 * ((at + k) % 4)));
}

static void stat_take(const uint8_t *from, int64_t at, jaos_basis_status *s,
                      int64_t n)
{
    for (int64_t k = 0; k < n; k++)
        s[k] = (jaos_basis_status)(from[(at + k) / 4] >> (2 * ((at + k) % 4)) & 3);
}

static nshare *node_share(const bnode *parent, int64_t nc, int64_t nr,
                          const jaos_basis_status *cs,
                          const jaos_basis_status *rs, const int64_t *act,
                          int64_t act_n)
{
    const int64_t at = parent != nullptr ? parent->keep : 0;
    const int64_t nf = parent != nullptr ? parent->nfix - at : 0;
    int64_t wide = 0;
    for (int64_t k = at; k < at + nf; k++)
        wide += parent->lo[k] != parent->hi[k] ||
                (parent->lo[k] != 0.0 && parent->lo[k] != 1.0);
    nshare *s = calloc(1, sizeof *s + (size_t)nf * (sizeof *s->col + 1) +
                              (size_t)wide * 2 * sizeof *s->wide);
    if (s == nullptr)
        return nullptr;
    *s = (nshare){ .refs = 1, .upn = at, .len = at + nf, .nc = nc, .nrow = nr,
                   .nfix = nf, .ncuts = act_n };
    s->col = (int64_t *)(s + 1);
    s->wide = (double *)(s->col + nf);
    s->kind = (uint8_t *)(s->wide + 2 * wide);
    s->cuts = calloc(1, (size_t)act_n * sizeof *s->cuts +
                            (size_t)(nc + nr) / 4 + 1);
    if (s->cuts == nullptr) {
        free(s);
        return nullptr;
    }
    s->stat = (uint8_t *)(s->cuts + act_n);
    if (parent != nullptr && parent->chain != nullptr) {
        s->up = parent->chain;
        s->up->refs++;
    }
    for (int64_t k = 0; k < nf; k++) {
        const double lo = parent->lo[at + k], hi = parent->hi[at + k];
        int kind = lo == 0.0 ? FIX_ZERO : FIX_ONE;
        if (lo != hi || (lo != 0.0 && lo != 1.0)) {
            kind = FIX_WIDE;
            s->wide[2 * s->nwide] = lo;
            s->wide[2 * s->nwide + 1] = hi;
            s->nwide++;
        }
        s->col[k] = parent->col[at + k];
        s->kind[k] = (uint8_t)(kind | (parent->rcf[at + k] ? FIX_BY_COST : 0));
    }
    if (act_n > 0)
        memcpy(s->cuts, act, (size_t)act_n * sizeof *s->cuts);
    stat_put(s->stat, 0, cs, nc);
    stat_put(s->stat, nc, rs, nr);
    return s;
}

static bnode *node_child(const bnode *parent, nshare *share, int64_t nperm,
                         int64_t nfix, const int64_t *fcol, const double *flo,
                         const double *fhi, double key, int64_t id,
                         double frac, bool up, bool no_cuts)
{
    bnode *n = share != nullptr ? calloc(1, sizeof *n) : nullptr;
    if (n == nullptr)
        return nullptr;
    n->col = malloc((size_t)(nfix > 0 ? nfix : 1) *
                    (sizeof *n->col + sizeof *n->lo + sizeof *n->hi));
    if (n->col == nullptr) {
        free(n);
        return nullptr;
    }
    n->lo = (double *)(n->col + nfix);
    n->hi = n->lo + nfix;
    for (int64_t k = 0; k < nfix; k++) {
        n->col[k] = fcol[k];
        n->lo[k] = flo[k];
        n->hi[k] = fhi[k];
    }
    n->from = share;
    share->refs++;
    share->kids++;
    n->nfix = nfix;
    n->ncuts = share->ncuts;
    n->nrow = share->nrow;
    n->nperm = nperm;
    n->depth = (parent != nullptr ? parent->depth : 0) + 1;
    n->key = key;
    n->id = id;
    n->frac = frac;
    n->up = up;
    n->no_cuts = no_cuts;
    return n;
}

static bool node_open(bnode *n)
{
    nshare *const s = n->from;
    if (s == nullptr)
        return true;
    const int64_t nf = s->len + n->nfix, cap = nf > 0 ? nf : 1;
    int64_t *col = jm_alloc_array(cap, sizeof *col);
    double *lo = jm_alloc_array(cap, sizeof *lo);
    double *hi = jm_alloc_array(cap, sizeof *hi);
    bool *rcf = jm_alloc_array(cap, sizeof *rcf);
    n->cs = jm_alloc_array(s->nc > 0 ? s->nc : 1, sizeof *n->cs);
    n->rs = jm_alloc_array(s->nrow > 0 ? s->nrow : 1, sizeof *n->rs);
    n->cuts = jm_alloc_array(s->ncuts > 0 ? s->ncuts : 1, sizeof *n->cuts);
    if (!col || !lo || !hi || !rcf || !n->cs || !n->rs || !n->cuts) {
        free(col); free(lo); free(hi); free(rcf);
        free(n->cs); free(n->rs); free(n->cuts);
        n->cs = n->rs = nullptr;
        n->cuts = nullptr;
        return false;
    }
    int64_t need = s->len;
    for (const nshare *t = s; t != nullptr && need > 0; t = t->up) {
        int64_t w = 0;
        for (int64_t k = 0; k < t->nfix && t->upn + k < need; k++) {
            const int64_t at = t->upn + k;
            const int kind = t->kind[k] & 3;
            const bool wide = kind == FIX_WIDE;
            col[at] = t->col[k];
            lo[at] = wide ? t->wide[2 * w] : kind == FIX_ONE ? 1.0 : 0.0;
            hi[at] = wide ? t->wide[2 * w + 1] : lo[at];
            rcf[at] = (t->kind[k] & FIX_BY_COST) != 0;
            w += wide;
        }
        if (t->upn < need)
            need = t->upn;
    }
    for (int64_t k = s->len; k < nf; k++) {
        col[k] = n->col[k - s->len];
        lo[k] = n->lo[k - s->len];
        hi[k] = n->hi[k - s->len];
        rcf[k] = false;
    }
    stat_take(s->stat, 0, n->cs, s->nc);
    stat_take(s->stat, s->nc, n->rs, s->nrow);
    if (s->ncuts > 0)
        memcpy(n->cuts, s->cuts, (size_t)s->ncuts * sizeof *n->cuts);
    free(n->col);
    n->col = col;
    n->lo = lo;
    n->hi = hi;
    n->rcf = rcf;
    n->nfix = nf;
    n->fcap = cap;
    n->from = nullptr;
    n->chain = s;
    n->keep = s->len;
    share_kid_gone(s);
    return true;
}

typedef struct {
    int64_t *v;
    int64_t n, cap;
} cutlist;

static bool cutlist_set(cutlist *l, const int64_t *v, int64_t n)
{
    if (!JM_GROW(l->v, l->cap, n > 0 ? n : 1))
        return false;
    if (n > 0)
        memcpy(l->v, v, (size_t)n * sizeof *v);
    l->n = n;
    return true;
}

static bool cutlist_same(const cutlist *l, const int64_t *v, int64_t n)
{
    return l->n == n && (n == 0 || memcmp(l->v, v, (size_t)n * sizeof *v) == 0);
}

static jaos_status apply_indicators(jaos_model *lp, const jaos_model *m)
{
    if (m->row_ind_col == nullptr)
        return JAOS_OK;
    jaos_status st = JAOS_OK;
    for (int64_t i = 0; st == JAOS_OK && i < m->num_row; i++) {
        const int64_t j = m->row_ind_col[i];
        if (j < 0)
            continue;
        const bool on = lp->col_lower[j] == lp->col_upper[j] &&
                        lp->col_lower[j] == (double)m->row_ind_val[i];
        st = jaos_set_row_bounds(lp, i, on ? m->row_lower[i] : -INFINITY,
                                 on ? m->row_upper[i] : INFINITY);
    }
    return st;
}

static jaos_status node_apply(jaos_model *lp, const jaos_model *m,
                              const double *ilo, const double *ihi,
                              const bnode *n, const cutbuf *pool,
                              int64_t nfixed, cutlist *in_copy)
{
    jaos_status st = JAOS_OK;
    const int64_t want_n = n != nullptr ? n->ncuts : 0;
    const int64_t *want = n != nullptr ? n->cuts : nullptr;

    if (!cutlist_same(in_copy, want, want_n)) {
        if (in_copy->n > 0) {
            int64_t *del = jm_alloc_array(in_copy->n, sizeof *del);
            if (del == nullptr)
                return JAOS_ERR_OUT_OF_MEMORY;
            for (int64_t k = 0; k < in_copy->n; k++)
                del[k] = nfixed + k;
            st = jaos_delete_rows(lp, in_copy->n, del);
            free(del);
            in_copy->n = 0;
        }
        if (st == JAOS_OK && want_n > 0)
            st = pool_add(lp, pool, want, want_n);
        if (st == JAOS_OK && !cutlist_set(in_copy, want, want_n))
            return JAOS_ERR_OUT_OF_MEMORY;
    }
    for (int64_t k = 0; st == JAOS_OK && k < m->num_sos; k++)
        for (int64_t t = m->sos_start[k];
             st == JAOS_OK && t < m->sos_start[k + 1]; t++) {
            const int64_t j = m->sos_col[t];
            if (!m->col_integer[j] && !semi_live(m, j))
                st = jaos_set_col_bounds(lp, j, m->col_lower[j],
                                         m->col_upper[j]);
        }
    for (int64_t j = 0; st == JAOS_OK && j < m->num_col; j++)
        if (m->col_integer[j] || semi_live(m, j))
            st = jaos_set_col_bounds(lp, j, ilo[j], ihi[j]);
    for (int64_t k = 0; st == JAOS_OK && n != nullptr && k < n->nfix; k++)
        st = jaos_set_col_bounds(lp, n->col[k], n->lo[k], n->hi[k]);
    if (st == JAOS_OK)
        st = apply_indicators(lp, m);
    if (st == JAOS_OK && n != nullptr && !jm_model_has_quadratic(lp)) {
        if (n->nrow == lp->num_row) {
            st = jaos_set_basis(lp, n->cs, n->rs);
        } else {
            const int64_t copies = n->nrow - n->nperm;
            if (nfixed + copies != lp->num_row || nfixed < n->nperm)
                return JAOS_ERR_INVALID_INPUT;
            jaos_basis_status *rs =
                jm_alloc_array(lp->num_row > 0 ? lp->num_row : 1, sizeof *rs);
            if (rs == nullptr)
                return JAOS_ERR_OUT_OF_MEMORY;
            if (n->nperm > 0)
                memcpy(rs, n->rs, (size_t)n->nperm * sizeof *rs);
            for (int64_t i = n->nperm; i < nfixed; i++)
                rs[i] = JAOS_BASIS_BASIC;
            if (copies > 0)
                memcpy(rs + nfixed, n->rs + n->nperm,
                       (size_t)copies * sizeof *rs);
            st = jaos_set_basis(lp, n->cs, rs);
            free(rs);
        }
    }
    return st;
}


static bool node_add_fix(bnode *n, int64_t col, double lo, double hi,
                         bool rc)
{
    if (n->nfix >= n->fcap) {
        const int64_t cap = n->fcap > 0 ? 2 * n->fcap : 4;
        int64_t *c = jm_realloc_array(n->col, cap, sizeof *c);
        double *l = jm_realloc_array(n->lo, cap, sizeof *l);
        double *h = jm_realloc_array(n->hi, cap, sizeof *h);
        bool *f = jm_realloc_array(n->rcf, cap, sizeof *f);
        if (c != nullptr)
            n->col = c;
        if (l != nullptr)
            n->lo = l;
        if (h != nullptr)
            n->hi = h;
        if (f != nullptr)
            n->rcf = f;
        if (c == nullptr || l == nullptr || h == nullptr || f == nullptr)
            return false;
        n->fcap = cap;
    }
    n->col[n->nfix] = col;
    n->lo[n->nfix] = lo;
    n->hi[n->nfix] = hi;
    n->rcf[n->nfix] = rc;
    n->nfix++;
    return true;
}

static int64_t orbit_find(int64_t *uf, int64_t v)
{
    while (uf[v] != v) {
        uf[v] = uf[uf[v]];
        v = uf[v];
    }
    return v;
}

static bool symmetry_close(jaos_model *m, jm_symmetry *sym, double moved,
                           int64_t room, int64_t *work)
{
    if (sym->ngen == 0 || moved < MIP_SYMMETRY_CLOSE)
        return true;
    if (!jm_symmetry_close(sym, room, work))
        return false;
    jm_log(m, JAOS_LOG_SUMMARY,
           "symmetry: orbital branching reads %lld conjugates beside the "
           "generators", (long long)(sym->ngen - sym->found));
    return true;
}

static int64_t orbit_stabilizer(const jaos_model *m, const jm_symmetry *sym,
                                const bnode *cur, const double *ilo,
                                const double *ihi, int64_t *uf, int64_t *work)
{
    const int64_t nc = m->num_col;
    for (int64_t j = 0; j < nc; j++)
        uf[j] = j;
    int64_t kept = 0;
    for (int64_t g = 0; g < sym->ngen; g++) {
        const int64_t *p = sym->gen + g * nc;
        bool ok = true;
        for (int64_t k = 0; ok && cur != nullptr && k < cur->nfix; k++) {
            const int64_t j = cur->col[k];
            const bool binary = m->col_integer[j] && ilo[j] == 0.0 &&
                                ihi[j] == 1.0;
            const bool one = cur->lo[k] == cur->hi[k] && cur->lo[k] == 1.0;
            if ((!binary || one) && p[j] != j)
                ok = false;
        }
        if (!ok)
            continue;
        kept++;
        for (int64_t j = 0; j < nc; j++) {
            int64_t a = orbit_find(uf, j), b = orbit_find(uf, p[j]);
            if (a == b)
                continue;
            if (a < b)
                uf[b] = a;
            else
                uf[a] = b;
        }
    }
    *work += sym->ngen * (cur != nullptr ? cur->nfix : 0) + kept * nc;
    return kept;
}

static double now_seconds(void)
{
    return jm_monotonic_seconds();
}

static bool network_shape(jaos_model *m, bool *longer)
{
    const int64_t nc = m->num_col;
    if (jm_model_ensure_rowwise(m) != JAOS_OK)
        return false;
    bool *seen = jm_calloc_array(nc > 0 ? nc : 1, sizeof *seen);
    jm_vubs v = {0};
    int64_t work = 0, cont = 0, linked = 0;
    const bool read = seen != nullptr && jm_vubs_read(m, m, m->col_lower,
                                                      m->col_upper, &v, &work);
    for (int64_t j = 0; j < nc && read; j++)
        cont += !m->col_integer[j];
    for (int64_t k = 0; k < v.n && read; k++) {
        linked += !seen[v.col[k]];
        seen[v.col[k]] = true;
    }
    if (longer != nullptr)
        *longer = v.n > v.plain;
    free(seen);
    jm_vubs_free(&v);
    return linked >= MIP_NET_MIN_COLS &&
           (double)linked >= MIP_NET_SHARE * (double)cont;
}

typedef struct {
    double off, step;
    int64_t implied;
} objgrid;

static int64_t gcd64(int64_t a, int64_t b)
{
    while (b != 0) {
        const int64_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static bool grid_whole(double v)
{
    return fabs(v) < 0x1p52 &&
           fabs(v - jm_round(v)) <= MIP_OBJ_FIT * fmax(1.0, fabs(v));
}

static bool grid_side(double v, double beta)
{
    return !isfinite(v) || grid_whole(v / beta);
}

static int64_t ui_find(int64_t *p, int64_t a)
{
    while (p[a] != a) {
        p[a] = p[p[a]];
        a = p[a];
    }
    return a;
}

static bool node_perturbs(bool point, int64_t iters, int64_t solves)
{
    return iters >=
           (point ? MIP_NODE_PERTURB_ITERS : MIP_OPEN_PERTURB_ITERS) * solves;
}

static int64_t whole_by_equality(const jaos_model *m, int64_t *spent,
                                 bool *whole)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    int64_t *open = jm_calloc_array(nr > 0 ? nr : 1, sizeof *open);
    int64_t *list = jm_alloc_array(nr > 0 ? nr : 1, sizeof *list);
    int64_t found = -1, n = 0;
    if (open == nullptr || list == nullptr ||
        jm_model_ensure_rowwise((jaos_model *)m) != JAOS_OK)
        goto done;
    found = 0;
    *spent += 2 * m->num_nz + nc + nr;
    for (int64_t j = 0; j < nc; j++)
        whole[j] = m->col_integer[j];
    for (int64_t j = 0; j < nc; j++)
        for (int64_t k = m->a_start[j]; !whole[j] && k < m->a_start[j + 1]; k++)
            open[m->a_index[k]] += m->a_value[k] != 0.0;
    for (int64_t i = 0; i < nr; i++)
        if (open[i] == 1)
            list[n++] = i;
    while (n > 0) {
        const int64_t i = list[--n];
        const double side = m->row_lower[i];
        if (open[i] != 1 || side != m->row_upper[i])
            continue;
        const int64_t from = m->ar_start[i], to = m->ar_start[i + 1];
        int64_t at = from;
        while (whole[m->ar_index[at]] || m->ar_value[at] == 0.0)
            at++;
        const int64_t j = m->ar_index[at];
        const double a = m->ar_value[at];
        bool fits = grid_whole(side / a);
        for (int64_t k = from; k < to && fits; k++)
            fits = grid_whole(m->ar_value[k] / a);
        if (!fits)
            continue;
        whole[j] = true;
        found++;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            if (m->a_value[k] != 0.0 && --open[m->a_index[k]] == 1)
                list[n++] = m->a_index[k];
    }
done:
    free(open); free(list);
    return found;
}

static int64_t integral_continuous(const jaos_model *m, int64_t *spent,
                                   bool *mark)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    bool costed = false;
    for (int64_t j = 0; j < nc; j++)
        if (!m->col_integer[j] && m->col_cost[j] != 0.0)
            costed = true;
    *spent += nc;
    if (!costed)
        return 0;
    if (m->num_sos > 0 || m->rq_nz > 0 || m->num_cone > 0)
        return -1;
    for (int64_t j = 0; j < nc; j++)
        if (m->col_semi != nullptr && m->col_semi[j])
            return -1;
    for (int64_t i = 0; m->row_ind_col != nullptr && i < nr; i++)
        if (m->row_ind_col[i] >= 0)
            return -1;
    *spent += 2 * m->num_nz + nc + nr;
    bool *whole = jm_calloc_array(nc > 0 ? nc : 1, sizeof *whole);
    int64_t *par = jm_alloc_array(nc > 0 ? nc : 1, sizeof *par);
    int64_t *first = jm_alloc_array(nr > 0 ? nr : 1, sizeof *first);
    double *beta = calloc((size_t)(nr > 0 ? nr : 1), sizeof *beta);
    bool *pos = calloc((size_t)(nr > 0 ? nr : 1), sizeof *pos);
    bool *neg = calloc((size_t)(nr > 0 ? nr : 1), sizeof *neg);
    bool *hot = calloc((size_t)(nc > 0 ? nc : 1), sizeof *hot);
    int64_t out = -1;
    if (par == nullptr || first == nullptr || beta == nullptr ||
        pos == nullptr || neg == nullptr || hot == nullptr ||
        whole == nullptr)
        goto done;
    const int64_t direct = whole_by_equality(m, spent, whole);
    if (direct < 0)
        goto done;
    for (int64_t j = 0; j < nc; j++)
        par[j] = j;
    for (int64_t i = 0; i < nr; i++)
        first[i] = -1;
    for (int64_t j = 0; j < nc; j++) {
        if (whole[j])
            continue;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            if (m->a_value[k] == 0.0)
                continue;
            if (first[i] < 0) {
                first[i] = j;
            } else {
                const int64_t a = ui_find(par, first[i]), b = ui_find(par, j);
                if (a != b)
                    par[a < b ? b : a] = a < b ? a : b;
            }
        }
    }
    for (int64_t j = 0; j < nc; j++)
        if (!whole[j] && m->col_cost[j] != 0.0)
            hot[ui_find(par, j)] = true;
    out = direct;
    for (int64_t j = 0; j < nc && out >= 0; j++) {
        if (whole[j] || !hot[ui_find(par, j)])
            continue;
        if (!grid_side(m->col_lower[j], 1.0) ||
            !grid_side(m->col_upper[j], 1.0)) {
            out = -1;
            break;
        }
        out++;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double a = m->a_value[k];
            if (a == 0.0)
                continue;
            if (beta[i] == 0.0)
                beta[i] = fabs(a);
            if (fabs(a) != beta[i] || (a > 0.0 ? pos[i] : neg[i])) {
                out = -1;
                break;
            }
            if (a > 0.0)
                pos[i] = true;
            else
                neg[i] = true;
        }
    }
    for (int64_t i = 0; i < nr && out >= 0; i++)
        if (beta[i] > 0.0 && (!grid_side(m->row_lower[i], beta[i]) ||
                              !grid_side(m->row_upper[i], beta[i])))
            out = -1;
    for (int64_t j = 0; j < nc && out >= 0; j++) {
        if (!whole[j])
            continue;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            if (beta[i] > 0.0 && !grid_whole(m->a_value[k] / beta[i])) {
                out = -1;
                break;
            }
        }
    }
    for (int64_t j = 0; mark != nullptr && j < nc && out > 0; j++)
        mark[j] = !m->col_integer[j] && (whole[j] || hot[ui_find(par, j)]);
done:
    free(par); free(first); free(beta); free(pos); free(neg); free(hot);
    free(whole);
    return out;
}

static objgrid objective_grid(const jaos_model *m, double sigma,
                              int64_t *spent, bool *mark)
{
    objgrid g = {0.0, 0.0, 0};
    if (jm_model_has_quadratic(m) || m->col_cost == nullptr)
        return g;
    const int64_t implied = integral_continuous(m, spent, mark);
    if (implied < 0)
        return g;
    int64_t lcm = 1;
    for (int64_t j = 0; j < m->num_col; j++) {
        const double c = m->col_cost[j];
        if (c == 0.0)
            continue;
        if (!isfinite(c))
            return g;
        int64_t q = 1;
        while (q <= MIP_OBJ_DENOM) {
            const double v = c * (double)q;
            if (fabs(v - jm_round(v)) <= MIP_OBJ_FIT * fmax(1.0, fabs(v)))
                break;
            q++;
        }
        if (q > MIP_OBJ_DENOM)
            return g;
        lcm = lcm / gcd64(lcm, q) * q;
        if (lcm > MIP_OBJ_LCM)
            return g;
    }
    int64_t gd = 0;
    for (int64_t j = 0; j < m->num_col; j++) {
        const double c = m->col_cost[j];
        if (c == 0.0)
            continue;
        const double v = c * (double)lcm;
        if (!(fabs(v) < 0x1p52) ||
            fabs(v - jm_round(v)) > MIP_OBJ_FIT * fmax(1.0, fabs(v)))
            return g;
        const int64_t n = (int64_t)jm_round(fabs(v));
        gd = gd == 0 ? n : gcd64(gd, n);
    }
    if (gd == 0)
        return g;
    g.off = sigma * m->obj_offset;
    g.step = (double)gd / (double)lcm;
    g.implied = implied;
    return g;
}

static double grid_up(const objgrid *g, double key)
{
    if (!(g->step > 0.0) || !isfinite(key))
        return key;
    const double s = (key - g->off) / g->step;
    const double r = ceil(s - MIP_OBJ_ROUND - MIP_OBJ_ROUND_REL * fabs(s));
    const double up = g->off + r * g->step;
    return up > key ? up : key;
}

static double prune_at(const objgrid *g, double bk, double gap,
                       double gap_shift)
{
    if (!(bk < INFINITY))
        return INFINITY;
    const double t = bk - gap * (gap_shift + fabs(bk));
    if (!(g->step > 0.0) || !(fabs(t - g->off) / g->step < 0x1p40))
        return t;
    double n = ceil((t - g->off) / g->step);
    while (g->off + n * g->step < t)
        n += 1.0;
    while (g->off + (n - 1.0) * g->step >= t)
        n -= 1.0;
    const double s = n - 1.0 +
        2.0 * (MIP_OBJ_ROUND + MIP_OBJ_ROUND_REL * (fabs(n) + 1.0));
    const double k = g->off + s * g->step;
    return k < t && grid_up(g, k) >= t ? k : t;
}

static double tree_deadline(const jaos_model *m)
{
    return jm_deadline(m->mip_started, m->cfg.time_limit);
}

static bool time_gone(const jaos_model *m)
{
    return jm_past(tree_deadline(m));
}

static bool work_gone(const jaos_model *m, int64_t work)
{
    return m->cfg.work_limit > 0 && work >= m->cfg.work_limit;
}

static bool budget_gone(const jaos_model *m, int64_t work)
{
    return work_gone(m, work) || time_gone(m);
}

static jaos_solve_status gone_status(const jaos_model *m, int64_t work)
{
    return work_gone(m, work) ? JAOS_SOLVE_WORK_LIMIT : JAOS_SOLVE_TIME_LIMIT;
}

static int64_t work_cap(const jaos_model *m, int64_t work, int64_t cap)
{
    if (m->cfg.work_limit <= 0)
        return cap;
    const int64_t left = m->cfg.work_limit - work;
    return left < cap ? (left > 0 ? left : 0) : cap;
}

static double time_left(const jaos_model *m, double since)
{
    if (!(m->cfg.time_limit > 0.0))
        return 0.0;
    const double left = m->cfg.time_limit - (now_seconds() - since);
    return left > 0.0 ? left : DBL_MIN;
}

static void budget(jaos_model *lp, const jaos_model *m, int64_t work)
{
    if (m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - work;
        lp->cfg.work_limit = left > 0 ? left : 1;
    }
    if (m->cfg.time_limit > 0.0)
        lp->cfg.time_limit = time_left(m, m->mip_started);
}

static double bb_round_bound(const bnode *cur, bnode *const *round,
                             int64_t at, int64_t n)
{
    double b = cur->key;
    for (int64_t r = at; r < n; r++)
        if (round[r]->key < b)
            b = round[r]->key;
    return b;
}

typedef struct {
    bool have;
    double obj, key;
    double *x, *ra, *rd, *cd;
    jaos_basis_status *cs, *rs;
} incumbent;

static bool incumbent_take(incumbent *inc, const jaos_model *lp, int64_t nr,
                           double key)
{
    const int64_t nc = lp->num_col;
    if (inc->x == nullptr) {
        inc->x = jm_alloc_array(nc > 0 ? nc : 1, sizeof *inc->x);
        inc->cd = jm_alloc_array(nc > 0 ? nc : 1, sizeof *inc->cd);
        inc->cs = jm_alloc_array(nc > 0 ? nc : 1, sizeof *inc->cs);
        inc->ra = jm_alloc_array(nr > 0 ? nr : 1, sizeof *inc->ra);
        inc->rd = jm_alloc_array(nr > 0 ? nr : 1, sizeof *inc->rd);
        inc->rs = jm_alloc_array(nr > 0 ? nr : 1, sizeof *inc->rs);
        if (!inc->x || !inc->cd || !inc->cs || !inc->ra || !inc->rd || !inc->rs)
            return false;
    }
    if (nc > 0) {
        memcpy(inc->x, lp->sol_col, (size_t)nc * sizeof *inc->x);
        memcpy(inc->cd, lp->sol_redcost, (size_t)nc * sizeof *inc->cd);
        memcpy(inc->cs, lp->sol_col_status, (size_t)nc * sizeof *inc->cs);
    }
    if (nr > 0) {
        memcpy(inc->ra, lp->sol_row, (size_t)nr * sizeof *inc->ra);
        memcpy(inc->rd, lp->sol_dual, (size_t)nr * sizeof *inc->rd);
        memcpy(inc->rs, lp->sol_row_status, (size_t)nr * sizeof *inc->rs);
    }
    inc->obj = lp->objective;
    inc->key = key;
    inc->have = true;
    return true;
}

static void incumbent_free(incumbent *inc)
{
    free(inc->x); free(inc->ra); free(inc->rd); free(inc->cd);
    free(inc->cs); free(inc->rs);
}

static bool republish_at_the_incumbent(jaos_model *m, const double *point,
                                       int64_t nc, int64_t nr,
                                       const jaos_model *like,
                                       int64_t *extra_work)
{
    jaos_model *fin = nullptr;
    bool ok = false;
    if (jaos_model_copy(m, &fin) != JAOS_OK)
        return false;
    fin->cfg.progress_cb = like->cfg.progress_cb;
    fin->cfg.progress_user = like->cfg.progress_user;
    fin->cfg.node_solve = true;

    free(fin->col_integer);
    fin->col_integer = nullptr;
    free(fin->col_semi);
    fin->col_semi = nullptr;
    for (int64_t k = 0; k < m->num_sos; k++)
        for (int64_t t = m->sos_start[k]; t < m->sos_start[k + 1]; t++) {
            const int64_t j = m->sos_col[t];
            if (fabs(point[j]) <= MIP_INT_TOL &&
                jaos_set_col_bounds(fin, j, 0.0, 0.0) != JAOS_OK)
                goto out;
        }
    fin->num_sos = 0;
    if (m->row_ind_col != nullptr) {
        for (int64_t i = 0; i < nr; i++)
            if (m->row_ind_col[i] >= 0 && ind_inactive(m, point, i) &&
                jaos_set_row_bounds(fin, i, -INFINITY, INFINITY) != JAOS_OK)
                goto out;
        free(fin->row_ind_col);
        fin->row_ind_col = nullptr;
        free(fin->row_ind_val);
        fin->row_ind_val = nullptr;
    }

    fin->cfg.log_cb = nullptr;

    for (int64_t j = 0; j < nc; j++) {
        if (semi_live(m, j) && point[j] < 0.5 * m->col_lower[j]) {
            if (jaos_set_col_bounds(fin, j, 0.0, 0.0) != JAOS_OK)
                goto out;
            continue;
        }
        if (m->col_integer == nullptr || !m->col_integer[j])
            continue;

        const double v = floor(point[j] + 0.5);
        if (jaos_set_col_bounds(fin, j, v, v) != JAOS_OK)
            goto out;
    }
    budget(fin, m, m->solve_work);
    if (jaos_solve(fin) != JAOS_OK)
        goto out;
    *extra_work += jaos_work_units(fin);
    if (jaos_status_of(fin) != JAOS_SOLVE_OPTIMAL || !fin->sol_basis_ok)
        goto out;

    if (nc > 0) {
        memcpy(m->sol_col, fin->sol_col, (size_t)nc * sizeof *m->sol_col);
        memcpy(m->sol_redcost, fin->sol_redcost,
               (size_t)nc * sizeof *m->sol_redcost);
        memcpy(m->sol_col_status, fin->sol_col_status,
               (size_t)nc * sizeof *m->sol_col_status);
    }
    if (nr > 0) {
        memcpy(m->sol_row, fin->sol_row, (size_t)nr * sizeof *m->sol_row);
        memcpy(m->sol_dual, fin->sol_dual, (size_t)nr * sizeof *m->sol_dual);
        memcpy(m->sol_row_status, fin->sol_row_status,
               (size_t)nr * sizeof *m->sol_row_status);
    }

    for (int64_t j = 0; j < nc; j++)
        if (m->col_integer != nullptr && m->col_integer[j])
            m->sol_col[j] = floor(point[j] + 0.5);
    ok = true;
out:
    jaos_model_free(fin);
    return ok;
}

static int64_t sos_violated(const jaos_model *m, const double *x,
                            int64_t from, int64_t *first, int64_t *last)
{
    for (int64_t k = from; k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k], e = m->sos_start[k + 1];
        int64_t cnt = 0, lo = -1, hi = -1;
        for (int64_t t = b; t < e; t++) {
            if (fabs(x[m->sos_col[t]]) <= MIP_INT_TOL)
                continue;
            if (cnt == 0)
                lo = t - b;
            hi = t - b;
            cnt++;
        }
        const bool bad = m->sos_type[k] == 1 ? cnt > 1
                                             : cnt > 2 || (cnt == 2 && hi - lo > 1);
        if (!bad)
            continue;
        if (first != nullptr)
            *first = lo;
        if (last != nullptr)
            *last = hi;
        return k;
    }
    return -1;
}

double jm_mip_default(enum jm_mip_key key)
{
    switch (key) {
    case JM_DEF_GAP: return MIP_GAP;
    case JM_DEF_CUT_ROUNDS: return (double)MIP_CUT_ROUNDS;
    case JM_DEF_CUT_DEPTH: return (double)MIP_CUT_DEPTH;
    case JM_DEF_NODE_CUT_CAP: return (double)MIP_NODE_CUT_CAP;
    case JM_DEF_COVER_ROUNDS: return (double)MIP_COVER_ROUNDS;
    case JM_DEF_CLIQUE_ROUNDS: return (double)MIP_CLIQUE_ROUNDS;
    case JM_DEF_ZERO_HALF_ROUNDS: return (double)MIP_ZERO_HALF_ROUNDS;
    case JM_DEF_FLOW_COVER_ROUNDS: return (double)MIP_FLOW_COVER_ROUNDS;
    case JM_DEF_HULL_ROUNDS: return (double)MIP_HULL_ROUNDS;
    case JM_DEF_PERIOD_ROUNDS: return (double)MIP_PERIOD_ROUNDS;
    case JM_DEF_CUT_STALL: return MIP_CUT_STALL;
    case JM_DEF_NODE_CUT_STALL: return MIP_NODE_CUT_STALL;
    case JM_DEF_ROOT_CUT_DROP: return MIP_ROOT_CUT_DROP ? 1.0 : 0.0;
    case JM_DEF_COVER_LIFT: return MIP_COVER_LIFT ? 1.0 : 0.0;
    case JM_DEF_MIR_ROUNDS: return (double)MIP_MIR_ROUNDS;
    case JM_DEF_MIR_AGGREGATE: return (double)MIP_MIR_AGGREGATE;
    case JM_DEF_DIVE_HEURISTIC: return (double)MIP_DIVE_HEURISTIC;
    case JM_DEF_DIVE_HEURISTIC_DEPTH: return (double)MIP_DIVE_HEURISTIC_DEPTH;
    case JM_DEF_RINS: return (double)MIP_RINS;
    case JM_DEF_LOCAL_BRANCHING: return (double)MIP_LOCAL_BRANCHING;
    case JM_DEF_NODE_SELECT: return (double)MIP_NODE_SELECT;
    case JM_DEF_RESTART: return MIP_RESTART ? 1.0 : 0.0;
    case JM_DEF_DIVE_BACKTRACK: return (double)MIP_DIVE_BACKTRACK;
    case JM_DEF_DIVE_GAP: return MIP_DIVE_GAP;
    case JM_DEF_DIVE_DEGRADE: return MIP_DIVE_DEGRADE;
    case JM_DEF_FEASPUMP: return (double)MIP_FEASPUMP;
    case JM_DEF_PUMP_GENERAL: return MIP_PUMP_GENERAL ? 1.0 : 0.0;
    case JM_DEF_PUMP_OBJ: return MIP_PUMP_OBJ;
    case JM_DEF_PUMP_ALWAYS: return MIP_PUMP_ALWAYS ? 1.0 : 0.0;
    case JM_DEF_RCFIX: return MIP_RCFIX ? 1.0 : 0.0;
    case JM_DEF_TIGHTEN: return MIP_TIGHTEN ? 1.0 : 0.0;
    case JM_DEF_MIP_PRESOLVE: return MIP_PRESOLVE ? 1.0 : 0.0;
    case JM_DEF_PROBING: return MIP_PROBING ? 1.0 : 0.0;
    case JM_DEF_PROBING_CAP: return MIP_PROBING_CAP;
    case JM_DEF_CLIQUE_FIX: return MIP_CLIQUE_FIX ? 1.0 : 0.0;
    case JM_DEF_CONFLICTS: return MIP_CONFLICTS ? 1.0 : 0.0;
    case JM_DEF_DUAL_PROOFS: return (double)MIP_DUAL_PROOFS;
    case JM_DEF_SYMMETRY: return MIP_SYMMETRY ? 1.0 : 0.0;
    case JM_DEF_ORBITAL: return MIP_ORBITAL ? 1.0 : 0.0;
    case JM_DEF_PROPAGATE: return (double)MIP_PROPAGATE;
    case JM_DEF_PROPAGATE_DEPTH: return (double)MIP_PROPAGATE_DEPTH;
    case JM_DEF_NODE_MIR: return MIP_NODE_MIR ? 1.0 : 0.0;
    case JM_DEF_LATTICE: return MIP_LATTICE ? 1.0 : 0.0;
    case JM_DEF_ZI_ROUND: return MIP_ZI_ROUND ? 1.0 : 0.0;
    case JM_DEF_RELIABILITY: return (double)MIP_RELIABILITY;
    case JM_DEF_PROBE_CAP: return MIP_PROBE_CAP;
    }
    return 0.0;
}

bool jm_model_has_integer(const jaos_model *m)
{
    if (m->num_sos > 0)
        return true;
    for (int64_t j = 0; j < m->num_col; j++) {
        if (m->col_integer != nullptr && m->col_integer[j])
            return true;
        if (semi_live(m, j))
            return true;
    }
    return false;
}

static int64_t most_fractional_in(const jaos_model *m, const double *x,
                                  int64_t from, int64_t to, bool closed)
{
    int64_t branch = -1;
    double worst = MIP_INT_TOL;
    for (int64_t j = from; j < to; j++) {
        double f;
        if (closed && (!isfinite(m->col_lower[j]) || !isfinite(m->col_upper[j])))
            continue;
        if (m->col_integer[j] && fabs(x[j] - jm_round(x[j])) > MIP_INT_TOL)
            f = fabs(x[j] - jm_round(x[j]));
        else if (semi_broken(m, j, x[j]))
            f = fmin(x[j], m->col_lower[j] - x[j]) / m->col_lower[j];
        else
            continue;
        if (f > worst) {
            worst = f;
            branch = j;
        }
    }
    return branch;
}

static int64_t most_fractional(const jaos_model *m, const double *x)
{
    const int64_t nc = m->num_col;
    const int64_t own = m->cfg.mip_forms > 0 ? nc - m->cfg.mip_forms : nc;
    int64_t j = -1;
    const int64_t held = own + m->cfg.mip_forms_held;
    if (own < nc)
        j = most_fractional_in(m, x, own, held, false);
    if (j < 0 && own < nc)
        j = most_fractional_in(m, x, 0, own, true);
    if (j < 0 && own < nc)
        j = most_fractional_in(m, x, held, nc, false);
    return j >= 0 ? j : most_fractional_in(m, x, 0, own, false);
}

typedef struct {
    double mean[2];
    bool known[2];
} pcmean;

static double pseudocost(int64_t j, int d, int64_t nc, const double *pc_sum,
                         const int64_t *pc_n, pcmean *rest)
{
    if (pc_n[d * nc + j] > 0)
        return pc_sum[d * nc + j] / (double)pc_n[d * nc + j];
    if (!rest->known[d]) {
        double sum = 0.0;
        int64_t cnt = 0;
        for (int64_t k = 0; k < nc; k++)
            if (pc_n[d * nc + k] > 0) {
                sum += pc_sum[d * nc + k] / (double)pc_n[d * nc + k];
                cnt++;
            }
        rest->mean[d] = cnt > 0 ? sum / (double)cnt : 1.0;
        rest->known[d] = true;
    }
    return rest->mean[d];
}

static int branch_order(const jaos_model *m, int64_t a, double score_a,
                        double away_a, int64_t b, double score_b, double away_b)
{
    if (m->mip_ties_by_rows &&
        fabs(score_a - score_b) <= MIP_BRANCH_TIE * score_b &&
        fabs(away_a - away_b) <= MIP_BRANCH_TIE) {
        const int64_t na = m->a_start[a + 1] - m->a_start[a];
        const int64_t nb = m->a_start[b + 1] - m->a_start[b];
        return (na > nb) - (na < nb);
    }
    if (score_a != score_b)
        return score_a > score_b ? 1 : -1;
    return (away_a > away_b) - (away_a < away_b);
}

static int64_t select_branch(const jaos_model *m, const double *x,
                             jaos_branching rule, const double *pc_sum,
                             const int64_t *pc_n)
{
    if (rule == JAOS_BRANCH_MOST_FRACTIONAL)
        return most_fractional(m, x);
    const int64_t nc = m->num_col;
    int64_t branch = -1;
    double best = -1.0, best_away = -1.0;
    pcmean rest = {0};
    for (int64_t j = 0; j < nc; j++) {
        double f = m->col_integer[j] ? x[j] - floor(x[j]) : 0.0;
        if (f <= MIP_INT_TOL || f >= 1.0 - MIP_INT_TOL) {
            if (!semi_broken(m, j, x[j]))
                continue;
            f = x[j] / m->col_lower[j];
        }
        const double qd = f * pseudocost(j, 0, nc, pc_sum, pc_n, &rest);
        const double qu = (1.0 - f) * pseudocost(j, 1, nc, pc_sum, pc_n, &rest);
        const double score = (qd > MIP_PC_EPS ? qd : MIP_PC_EPS) *
                             (qu > MIP_PC_EPS ? qu : MIP_PC_EPS);

        const double away = f < 1.0 - f ? f : 1.0 - f;
        if (branch < 0 ||
            branch_order(m, j, score, away, branch, best, best_away) > 0) {
            best = score;
            best_away = away;
            branch = j;
        }
    }
    return branch;
}

static void pseudocost_learn(const bnode *n, double key, int64_t nc,
                             double *pc_sum, int64_t *pc_n)
{
    if (n == nullptr || n->nfix == 0 || n->frac <= 0.0)
        return;
    const int64_t j = n->col[n->nfix - 1];
    const int d = n->up ? 1 : 0;
    double gain = key - n->key;
    if (gain < 0.0)
        gain = 0.0;
    pc_sum[d * nc + j] += gain / n->frac;
    pc_n[d * nc + j] += 1;
}

static double pc_score(int64_t j, double f, int64_t nc, const double *pc_sum,
                       const int64_t *pc_n, pcmean *rest)
{
    const double qd = f * pseudocost(j, 0, nc, pc_sum, pc_n, rest);
    const double qu = (1.0 - f) * pseudocost(j, 1, nc, pc_sum, pc_n, rest);
    return (qd > MIP_PC_EPS ? qd : MIP_PC_EPS) * (qu > MIP_PC_EPS ? qu : MIP_PC_EPS);
}

static void probe_learn(double *pc_sum, int64_t *pc_n, int64_t nc, int64_t j,
                        int d, double f, double gain)
{
    if (gain < 0.0)
        gain = 0.0;
    pc_sum[d * nc + j] += gain / (d == 0 ? f : 1.0 - f);
    pc_n[d * nc + j] += 1;
}

typedef struct {
    jm_pool *pool;
    int64_t task_work, threads, workers;
} probe_crew;

static int64_t probe_lanes(const jaos_model *m, const probe_crew *crew,
                           int64_t nt)
{
    const int64_t per = m->cfg.probe_lane_work > 0 ? m->cfg.probe_lane_work
                                                   : MIP_PROBE_LANE_WORK;
    int64_t lanes = crew->threads;
    if (lanes > nt)
        lanes = nt;
    if (crew->task_work * nt / per < lanes)
        lanes = crew->task_work * nt / per;
    return lanes < 1 ? 1 : lanes;
}

static jaos_status kept_probes(jaos_model *lp, const jaos_model *m,
                               const double *x, double key, double sigma,
                               int64_t reliability, int64_t cap,
                               double *pc_sum, int64_t *pc_n, int64_t *work,
                               int64_t *solves, int64_t *probes,
                               int64_t *capped, int64_t *cand, int64_t ncand,
                               int64_t *left_out, probe_crew *crew)
{
    const int64_t nc = m->num_col;
    jm_probe_task *task = jm_alloc_array(2 * ncand, sizeof *task);
    if (task == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    int64_t nt = 0;
    for (int64_t c = 0; c < ncand; c++) {
        const int64_t j = cand[c];
        for (int d = 0; d < 2; d++)
            if (pc_n[d * nc + j] < reliability)
                task[nt++] = (jm_probe_task){
                    .col = j,
                    .lo = d == 0 ? lp->col_lower[j] : ceil(x[j]),
                    .hi = d == 0 ? floor(x[j]) : lp->col_upper[j],
                    .cap = cap };
    }
    const bool limited = m->cfg.work_limit > 0;
    const int64_t lanes = probe_lanes(m, crew, nt);
    if (lanes > 1 && crew->pool == nullptr)
        crew->pool = jm_pool_new(crew->workers);
    const bool ahead = lanes > 1 && jm_pool_workers(crew->pool) > 0 &&
                       (!limited || cap > 0);
    const int64_t w0 = *work;
    jaos_status st = ahead ? jm_probe_many(lp, task, nt, lanes, crew->pool)
                           : JAOS_OK;
    int64_t out = 0, at = 0, ran = 0;
    for (int64_t c = 0; c < ncand && st == JAOS_OK && !budget_gone(m, *work);
         c++) {
        const int64_t j = cand[c];
        const double f = x[j] - floor(x[j]);
        for (int d = 0; d < 2; d++) {
            if (pc_n[d * nc + j] >= reliability)
                continue;
            jm_probe_task *tk = &task[at++];
            int64_t room = cap;
            if (limited) {
                const int64_t left = m->cfg.work_limit - *work;
                if (room <= 0 || left < room)
                    room = left > 0 ? left : 1;
            }
            if (!ahead || room != tk->cap) {
                tk->cap = room;
                st = jm_probe_many(lp, tk, 1, 1, nullptr);
                if (st != JAOS_OK)
                    break;
            }
            if (tk->out == JAOS_SOLVE_NOT_RUN) {
                cand[out++] = j;
                if (d == 0 && pc_n[nc + j] < reliability)
                    at++;
                break;
            }
            *work += tk->work;
            ran++;
            (*solves)++;
            (*probes)++;
            if (tk->out == JAOS_SOLVE_WORK_LIMIT)
                (*capped)++;
            if (tk->out == JAOS_SOLVE_OPTIMAL ||
                tk->out == JAOS_SOLVE_WORK_LIMIT)
                probe_learn(pc_sum, pc_n, nc, j, d, f,
                            sigma * tk->bound - key);
        }
    }
    if (ran > 0)
        crew->task_work = (*work - w0) / ran;
    free(task);
    *left_out = out;
    return st;
}

static jaos_status strong_probe(jaos_model *lp, const jaos_model *m,
                                const double *x, double key, double sigma,
                                int64_t reliability, int64_t cap,
                                double *pc_sum, int64_t *pc_n, int64_t *work,
                                int64_t *solves, int64_t *probes,
                                int64_t *capped, jaos_basis_status *cs,
                                jaos_basis_status *rs, int64_t *cand,
                                probe_crew *crew)
{
    const int64_t nc = m->num_col, nr = lp->num_row;
    int64_t ncand = 0;
    pcmean rest = {0};
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j])
            continue;
        const double f = x[j] - floor(x[j]);
        if (f <= MIP_INT_TOL || f >= 1.0 - MIP_INT_TOL)
            continue;
        if (pc_n[j] >= reliability && pc_n[nc + j] >= reliability)
            continue;

        const double sc = pc_score(j, f, nc, pc_sum, pc_n, &rest);
        int64_t p = ncand < MIP_STRONG_CANDIDATES ? ncand : MIP_STRONG_CANDIDATES - 1;
        if (p == MIP_STRONG_CANDIDATES - 1 && ncand == MIP_STRONG_CANDIDATES) {
            const int64_t last = cand[p];
            const double fl = x[last] - floor(x[last]);
            if (branch_order(m, j, sc, 0.0, last,
                             pc_score(last, fl, nc, pc_sum, pc_n, &rest),
                             0.0) <= 0)
                continue;
        }
        while (p > 0) {
            const int64_t k = cand[p - 1];
            const double fk = x[k] - floor(x[k]);
            if (branch_order(m, j, sc, 0.0, k,
                             pc_score(k, fk, nc, pc_sum, pc_n, &rest),
                             0.0) <= 0)
                break;
            cand[p] = cand[p - 1];
            p--;
        }
        cand[p] = j;
        if (ncand < MIP_STRONG_CANDIDATES)
            ncand++;
    }
    if (ncand == 0 || budget_gone(m, *work))
        return JAOS_OK;
    if (lp->kept != nullptr) {
        const jaos_status ks = kept_probes(lp, m, x, key, sigma, reliability,
                                           cap, pc_sum, pc_n, work, solves,
                                           probes, capped, cand, ncand,
                                           &ncand, crew);
        if (ks != JAOS_OK || ncand == 0)
            return ks;
    }
    if (nc > 0)
        memcpy(cs, lp->sol_col_status, (size_t)nc * sizeof *cs);
    if (nr > 0)
        memcpy(rs, lp->sol_row_status, (size_t)nr * sizeof *rs);
    const bool keep = lp->cfg.node_keep;
    lp->cfg.node_keep = false;
    jaos_status st = JAOS_OK;
    for (int64_t c = 0; c < ncand && st == JAOS_OK && !budget_gone(m, *work);
         c++) {
        const int64_t j = cand[c];
        const double f = x[j] - floor(x[j]);
        const double lo0 = lp->col_lower[j], hi0 = lp->col_upper[j];
        for (int d = 0; d < 2 && st == JAOS_OK; d++) {
            if (pc_n[d * nc + j] >= reliability)
                continue;
            st = d == 0 ? jaos_set_col_bounds(lp, j, lo0, floor(x[j]))
                        : jaos_set_col_bounds(lp, j, ceil(x[j]), hi0);
            if (st == JAOS_OK && !jm_model_has_quadratic(lp))
                st = jaos_set_basis(lp, cs, rs);
            budget(lp, m, *work);
            const int64_t caller_limit = lp->cfg.work_limit;
            const bool capping = cap > 0 &&
                                 (caller_limit <= 0 || cap < caller_limit);
            if (capping)
                lp->cfg.work_limit = cap;
            lp->cfg.node_probe = true;
            if (st == JAOS_OK)
                st = jaos_solve(lp);
            lp->cfg.node_probe = false;
            lp->cfg.work_limit = caller_limit;
            (*solves)++;
            (*probes)++;
            *work += jaos_work_units(lp);
            const bool stopped = st == JAOS_OK && capping &&
                                 jaos_status_of(lp) == JAOS_SOLVE_WORK_LIMIT;
            if (stopped)
                (*capped)++;
            double obj = 0.0;
            if (stopped && lp->stop_bound_ok)
                probe_learn(pc_sum, pc_n, nc, j, d, f,
                            sigma * lp->stop_bound - key);
            else if (st == JAOS_OK &&
                     jaos_status_of(lp) == JAOS_SOLVE_OPTIMAL &&
                     jaos_objective(lp, &obj) == JAOS_OK)
                probe_learn(pc_sum, pc_n, nc, j, d, f, sigma * obj - key);
            const jaos_status back = jaos_set_col_bounds(lp, j, lo0, hi0);
            if (st == JAOS_OK)
                st = back;
        }
    }
    lp->cfg.node_keep = keep;
    if (st != JAOS_OK)
        return st;

    st = jm_model_has_quadratic(lp) ? JAOS_OK : jaos_set_basis(lp, cs, rs);
    budget(lp, m, *work);
    if (st == JAOS_OK)
        st = jaos_solve(lp);
    (*solves)++;
    *work += jaos_work_units(lp);
    if (st == JAOS_OK && jaos_status_of(lp) != JAOS_SOLVE_OPTIMAL &&
        jaos_status_of(lp) != JAOS_SOLVE_WORK_LIMIT &&
        jaos_status_of(lp) != JAOS_SOLVE_TIME_LIMIT)
        st = JAOS_ERR_NUMERICAL;
    return st;
}

static bool cutbuf_push(cutbuf *cb, const double *cut, int64_t nc, double lo,
                        double eff)
{
    if (!JM_GROW(cb->start, cb->cap_start, cb->n + 2) ||
        !JM_GROW(cb->lo, cb->cap_lo, cb->n + 2) ||
        !JM_GROW(cb->eff, cb->cap_eff, cb->n + 2))
        return false;
    cb->eff[cb->n] = eff;
    int64_t nz = 0;
    for (int64_t k = 0; k < nc; k++)
        nz += cut[k] != 0.0;
    if (!JM_GROW(cb->idx, cb->cap_idx, cb->nnz + nz) ||
        !JM_GROW(cb->val, cb->cap_val, cb->nnz + nz))
        return false;
    cb->start[cb->n] = cb->nnz;
    for (int64_t k = 0; k < nc; k++) {
        if (cut[k] == 0.0)
            continue;
        cb->idx[cb->nnz] = k;
        cb->val[cb->nnz] = cut[k];
        cb->nnz++;
    }
    cb->lo[cb->n] = lo;
    cb->n++;
    cb->start[cb->n] = cb->nnz;
    return true;
}

static bool cutbuf_push_sorted(cutbuf *cb, const double *cut,
                               const int64_t *col, int64_t n, double lo,
                               double eff)
{
    if (!JM_GROW(cb->start, cb->cap_start, cb->n + 2) ||
        !JM_GROW(cb->lo, cb->cap_lo, cb->n + 2) ||
        !JM_GROW(cb->eff, cb->cap_eff, cb->n + 2))
        return false;
    cb->eff[cb->n] = eff;
    int64_t nz = 0;
    for (int64_t k = 0; k < n; k++)
        nz += cut[col[k]] != 0.0;
    if (!JM_GROW(cb->idx, cb->cap_idx, cb->nnz + nz) ||
        !JM_GROW(cb->val, cb->cap_val, cb->nnz + nz))
        return false;
    cb->start[cb->n] = cb->nnz;
    for (int64_t k = 0; k < n; k++) {
        if (cut[col[k]] == 0.0)
            continue;
        cb->idx[cb->nnz] = col[k];
        cb->val[cb->nnz] = cut[col[k]];
        cb->nnz++;
    }
    cb->lo[cb->n] = lo;
    cb->n++;
    cb->start[cb->n] = cb->nnz;
    return true;
}

static int cut_finish(const jaos_model *lp, cutbuf *cb, double *cut,
                      double rhs, const double *x, const int64_t *nz,
                      int64_t n, bool ascending)
{
    double amax = 0.0;
    for (int64_t t = 0; t < n; t++) {
        const int64_t k = nz[t];
        if (fabs(cut[k]) > amax)
            amax = fabs(cut[k]);
    }
    if (amax == 0.0)
        return 0;
    double amin = INFINITY;
    int64_t nnz = 0;
    for (int64_t t = 0; t < n; t++) {
        const int64_t k = nz[t];
        const double c = cut[k];
        if (c == 0.0)
            continue;
        if (fabs(c) < MIP_CUT_DROP * amax) {

            const double b = c > 0.0 ? lp->col_upper[k] : lp->col_lower[k];
            if (isfinite(b)) {
                rhs -= c * b;
                cut[k] = 0.0;
                continue;
            }
        }
        if (fabs(c) < amin)
            amin = fabs(c);
        nnz++;
    }
    if (nnz == 0 || amax / amin > MIP_CUT_DYNAMISM)
        return 0;
    double act = 0.0, nrm = 0.0, reach = 0.0, span = fabs(rhs);
    bool capped = true;
    for (int64_t t = 0; t < n; t++) {
        const int64_t k = nz[t];
        act += cut[k] * x[k];
        nrm += cut[k] * cut[k];
        if (cut[k] == 0.0)
            continue;
        const double l = lp->col_lower[k], u = lp->col_upper[k];
        const double b = cut[k] > 0.0 ? u : l;
        if (isfinite(b))
            reach += cut[k] * b;
        else
            capped = false;
        double w = 1.0;
        if (isfinite(l) && fabs(l) > w)
            w = fabs(l);
        if (isfinite(u) && fabs(u) > w)
            w = fabs(u);
        span += fabs(cut[k]) * w;
    }
    rhs -= MIP_CUT_SLACK * (1.0 + span);
    if (capped && !(rhs <= reach))
        return 0;
    if (!(rhs - act > 0.0))
        return 0;
    const double eff = (rhs - act) / sqrt(nrm);
    if (amax > MIP_CUT_DYNAMISM) {
        const int by = -ilogb(amax);
        for (int64_t t = 0; t < n; t++)
            cut[nz[t]] = ldexp(cut[nz[t]], by);
        rhs = ldexp(rhs, by);
    }
    const bool pushed = ascending
                            ? cutbuf_push_sorted(cb, cut, nz, n, rhs, eff)
                            : cutbuf_push(cb, cut, lp->num_col, rhs, eff);
    return pushed ? 1 : -1;
}

static int64_t gomory_round(const jaos_model *m, jaos_model *lp,
                            const bool *integer,
                            const bool *row_whole, int64_t whole_rows,
                            const double *x, cutbuf *cb, double *row,
                            double *cut, int64_t *work)
{
    const int64_t nc = lp->num_col, nr = lp->num_row, nv = nc + nr;
    jm_tableau *tb = nullptr;
    if (jm_model_has_quadratic(lp) || !lp->sol_basis_ok)
        return 0;
    {
        const jaos_status tst = jm_tableau_build(lp, &tb);
        if (tst == JAOS_ERR_OUT_OF_MEMORY)
            return -1;
        if (tst != JAOS_OK) {
            lp->err[0] = '\0';
            return 0;
        }
    }
    const int64_t nvw = (nv + 63) / 64, ncw = (nc + 63) / 64;
    uint64_t *rmark = jm_calloc_array(nvw + ncw + 1, sizeof *rmark);
    int64_t *at = jm_alloc_array(nc + 1, sizeof *at);
    int64_t added = 0;
    if (rmark == nullptr || at == nullptr) {
        added = -1;
        goto out;
    }
    uint64_t *cmark = rmark + nvw;
    memset(row, 0, (size_t)nv * sizeof *row);
    memset(cut, 0, (size_t)nc * sizeof *cut);
    for (int64_t j = 0;
         j < nc && !budget_gone(m, *work + jm_tableau_work(tb)); j++) {
        if (!integer[j])
            continue;
        const int64_t p = jm_tableau_position(tb, j);
        if (p < 0)
            continue;
        const double xb = jm_tableau_value(tb, p);
        const double f0 = xb - floor(xb);
        if (f0 < MIP_CUT_AWAY || f0 > 1.0 - MIP_CUT_AWAY)
            continue;
        if (jm_tableau_row(tb, p, row, rmark) != JAOS_OK) {
            added = -1;
            break;
        }
        double rhs = 1.0;
        bool ok = true;
        for (int64_t w = 0; w < nvw; w++) {
            uint64_t bits = rmark[w];
            rmark[w] = 0;
            for (; bits != 0; bits &= bits - 1) {
                const int64_t v = (w << 6) + __builtin_ctzll(bits);
                const double a = row[v];
                row[v] = 0.0;
                if (!ok || a == 0.0)
                    continue;
                const bool structural = v < nc;
                const int64_t i = v - nc;
                const jaos_basis_status s = structural
                                                ? lp->sol_col_status[v]
                                                : lp->sol_row_status[i];
                const bool at_upper = s == JAOS_BASIS_AT_UPPER;
                if (!at_upper && s != JAOS_BASIS_AT_LOWER) {
                    ok = false;
                    continue;
                }
                const double ap = at_upper ? -a : a;
                const double shift =
                    structural ? (at_upper ? lp->col_upper[v] : lp->col_lower[v])
                               : (at_upper ? lp->row_upper[i] : lp->row_lower[i]);
                if (!isfinite(shift)) {
                    ok = false;
                    continue;
                }
                const bool integral =
                    (structural ? integer[v]
                                : row_whole != nullptr && i < whole_rows &&
                                      row_whole[i]) &&
                    floor(shift) == shift;
                double g;
                if (integral) {
                    const double f = ap - floor(ap);
                    g = f <= f0 ? f / f0 : (1.0 - f) / (1.0 - f0);
                } else {
                    g = ap >= 0.0 ? ap / f0 : -ap / (1.0 - f0);
                }
                if (g == 0.0)
                    continue;

                const double sgn = at_upper ? -g : g;
                rhs += sgn * shift;
                if (structural) {
                    cut[v] += sgn;
                    cmark[v >> 6] |= UINT64_C(1) << (v & 63);
                    continue;
                }
                for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
                    const int64_t q = lp->ar_index[k];
                    cut[q] += sgn * lp->ar_value[k];
                    cmark[q >> 6] |= UINT64_C(1) << (q & 63);
                }
            }
        }
        int64_t n = 0;
        for (int64_t w = 0; w < ncw; w++) {
            for (uint64_t bits = cmark[w]; bits != 0; bits &= bits - 1)
                at[n++] = (w << 6) + __builtin_ctzll(bits);
            cmark[w] = 0;
        }
        const int pushed = ok ? cut_finish(lp, cb, cut, rhs, x, at, n, true) : 0;
        for (int64_t t = 0; t < n; t++)
            cut[at[t]] = 0.0;
        if (pushed < 0) {
            added = -1;
            break;
        }
        added += pushed;
    }
out:
    *work += jm_tableau_work(tb);
    jm_tableau_free(tb);
    free(rmark);
    free(at);
    return added;
}

static jaos_status cuts_add(jaos_model *lp, const cutbuf *cb)
{
    double *up = jm_alloc_array(cb->n, sizeof *up);
    if (up == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t r = 0; r < cb->n; r++)
        up[r] = INFINITY;
    const jaos_status st = jaos_add_rows(lp, cb->n, cb->lo, up, cb->nnz,
                                         cb->start, cb->idx, cb->val);
    free(up);
    return st;
}

typedef struct {
    int64_t col;
    double a, xv;
    bool compl;
} kitem;

static int kitem_cmp(const void *pa, const void *pb)
{
    const kitem *p = pa, *q = pb;
    const double kp = (1.0 - p->xv) / p->a, kq = (1.0 - q->xv) / q->a;
    if (kp < kq) return -1;
    if (kp > kq) return 1;
    return p->col < q->col ? -1 : p->col > q->col;
}

static int kitem_weight_cmp(const void *pa, const void *pb)
{
    const kitem *p = pa, *q = pb;
    if (p->a > q->a) return -1;
    if (p->a < q->a) return 1;
    return p->col < q->col ? -1 : p->col > q->col;
}

static bool lower_side_first(const jaos_model *lp, int64_t i)
{
    const double s = jm_row_sign(lp, i);
    if (s != 0.0)
        return s < 0.0;
    for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++)
        if (lp->ar_value[k] != 0.0)
            return lp->ar_value[k] < 0.0;
    return false;
}

static int64_t cover_round(const jaos_model *m, jaos_model *lp,
                           const double *x, const double *ilo,
                           const double *ihi, cutbuf *cb, kitem *items,
                           double *cut, double *mu, bool lift,
                           int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double tol = jm_primal_tolerance(m);
    int64_t added = 0;

    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return -1;
    *work += m->num_nz + nc + nr;
    for (int64_t i = 0; i < nr && !budget_gone(m, *work); i++) {
        bool binary = true;
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1] && binary; k++) {
            const int64_t j = lp->ar_index[k];
            binary = m->col_integer[j] && ilo[j] == 0.0 && ihi[j] == 1.0;
        }
        if (!binary)
            continue;
        const bool lower_first = lower_side_first(lp, i);
        for (int pass = 0; pass < 2; pass++) {
            const int side = lower_first ? 1 - pass : pass;
            const double bound = side == 0 ? lp->row_upper[i] : lp->row_lower[i];
            if (!isfinite(bound))
                continue;
            const double sg = side == 0 ? 1.0 : -1.0;
            double b = sg * bound, total = 0.0;
            int64_t n = 0;
            for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
                const int64_t j = lp->ar_index[k];
                const double a = sg * lp->ar_value[k];
                if (a == 0.0)
                    continue;
                if (a > 0.0) {
                    items[n] = (kitem){ .col = j, .a = a, .xv = x[j], .compl = false };
                } else {
                    items[n] = (kitem){ .col = j, .a = -a, .xv = 1.0 - x[j],
                                        .compl = true };
                    b += -a;
                }
                total += items[n].a;
                n++;
            }

            const double over = b + tol * (1.0 + fabs(b));
            if (n == 0 || !(total > over) || !(b >= 0.0))
                continue;
            qsort(items, (size_t)n, sizeof *items, kitem_cmp);
            double weight = 0.0;
            int64_t c = 0;
            while (c < n && !(weight > over))
                weight += items[c++].a;
            if (!(weight > over))
                continue;
            double amax = 0.0;
            for (int64_t k = 0; k < c; k++)
                if (items[k].a > amax)
                    amax = items[k].a;
            if (lift) {

                qsort(items, (size_t)c, sizeof *items, kitem_weight_cmp);
                mu[0] = 0.0;
                for (int64_t k = 0; k < c; k++)
                    mu[k + 1] = mu[k] + items[k].a;
            }

            double act = 0.0, nrm = 0.0, shift = 0.0;
            memset(cut, 0, (size_t)nc * sizeof *cut);
            for (int64_t k = 0; k < n; k++) {
                double alpha = 1.0;
                if (k >= c) {
                    if (lift) {
                        int64_t h = 0;
                        while (h < c && mu[h + 1] <= items[k].a)
                            h++;
                        alpha = (double)h;
                    } else {
                        alpha = items[k].a >= amax ? 1.0 : 0.0;
                    }
                    if (alpha == 0.0)
                        continue;
                }
                act += alpha * items[k].xv;
                cut[items[k].col] = items[k].compl ? alpha : -alpha;
                if (items[k].compl)
                    shift += alpha;
                nrm += alpha * alpha;
            }
            if (!(act > (double)(c - 1)))
                continue;

            if (!cutbuf_push(cb, cut, nc, shift - (double)(c - 1),
                             (act - (double)(c - 1)) / sqrt(nrm)))
                return -1;
            added++;
        }
    }
    return added;
}

typedef struct {
    int64_t a, b;
} lpair;

static int lpair_cmp(const void *pa, const void *pb)
{
    const lpair *p = pa, *q = pb;
    if (p->a != q->a)
        return p->a < q->a ? -1 : 1;
    return p->b < q->b ? -1 : p->b > q->b;
}

static bool lpair_adjacent(const lpair *e, int64_t ne, int64_t u, int64_t v)
{
    if (u == v)
        return false;
    const lpair key = {u < v ? u : v, u < v ? v : u};
    int64_t lo = 0, hi = ne;
    while (lo < hi) {
        const int64_t mid = lo + (hi - lo) / 2;
        const int c = lpair_cmp(&e[mid], &key);
        if (c == 0)
            return true;
        if (c < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return false;
}

typedef struct {
    int64_t lit;
    double v;
} litval;

static int litval_cmp(const void *pa, const void *pb)
{
    const litval *p = pa, *q = pb;
    if (p->v > q->v) return -1;
    if (p->v < q->v) return 1;
    return p->lit < q->lit ? -1 : p->lit > q->lit;
}

static void set_coefficient(jaos_model *lp, int64_t i, int64_t j,
                            int64_t p, double value, int64_t *cost)
{
    lp->ar_value[p] = value;
    for (int64_t k = lp->a_start[j]; k < lp->a_start[j + 1]; k++) {
        if (lp->a_index[k] == i) {
            lp->a_value[k] = value;
            break;
        }
    }
    *cost += lp->a_start[j + 1] - lp->a_start[j];
}

static int64_t propagate_bounds(jaos_model *m, double *plo, double *phi,
                                int64_t rounds, int64_t *work);

typedef struct {
    int64_t fractional, probed, fixed, implied, conflicts;
    bool infeasible, capped;
} probe_report;

static bool probe_conflicts(const jaos_model *m, const jaos_model *lp,
                            int64_t j, int v, const double *lo,
                            const double *hi, lpair **extra, int64_t *ne,
                            int64_t *ecap, int64_t *found)
{
    const int64_t lu = 2 * j + (v == 0 ? 1 : 0);
    for (int64_t k = 0; k < m->num_col; k++) {
        if (k == j || !m->col_integer[k] || lo[k] != hi[k])
            continue;
        if (lp->col_lower[k] != 0.0 || lp->col_upper[k] != 1.0)
            continue;
        const int64_t lv = 2 * k + (lo[k] == 0.0 ? 0 : 1);
        if (!JM_GROW(*extra, *ecap, *ne + 1))
            return false;
        (*extra)[*ne].a = lu < lv ? lu : lv;
        (*extra)[*ne].b = lu < lv ? lv : lu;
        (*ne)++;
        (*found)++;
    }
    return true;
}

static int64_t probe_bound_moves(jaos_model *m, jaos_model *lp,
                                 const double *plo, const double *phi,
                                 const double *qlo, const double *qhi,
                                 double *ilo, double *ihi)
{
    int64_t moved = 0;
    for (int64_t k = 0; k < m->num_col; k++) {
        if (!m->col_integer[k])
            continue;
        const double lo = qlo == nullptr || plo[k] < qlo[k] ? plo[k] : qlo[k];
        const double hi = qhi == nullptr || phi[k] > qhi[k] ? phi[k] : qhi[k];
        const bool up = lo > lp->col_lower[k] + MIP_PROP_MOVE;
        const bool down = hi < lp->col_upper[k] - MIP_PROP_MOVE;
        if (!up && !down)
            continue;
        const double nlo = up ? lo : lp->col_lower[k];
        const double nhi = down ? hi : lp->col_upper[k];
        if (jaos_set_col_bounds(lp, k, nlo, nhi) != JAOS_OK)
            return -2;
        ilo[k] = nlo;
        ihi[k] = nhi;
        moved++;
    }
    return moved;
}

static jaos_status probe_root(jaos_model *m, jaos_model *lp, const double *x,
                              double *ilo, double *ihi, double *buf,
                              litval *order, int64_t cap, lpair **extra,
                              int64_t *nextra, int64_t *ecap,
                              probe_report *rep, int64_t *work)
{
    const int64_t nc = m->num_col;
    double *plo = buf, *phi = buf + nc, *qlo = buf + 2 * nc, *qhi = buf + 3 * nc;
    memset(rep, 0, sizeof *rep);
    int64_t n = 0;
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j] || ilo[j] != 0.0 || ihi[j] != 1.0)
            continue;
        if (x[j] <= MIP_INT_TOL || x[j] >= 1.0 - MIP_INT_TOL)
            continue;
        order[n].lit = j;
        order[n].v = 0.5 - fabs(x[j] - 0.5);
        n++;
    }
    rep->fractional = n;
    if (n > 1)
        qsort(order, (size_t)n, sizeof *order, litval_cmp);
    const int64_t start = *work;
    for (int64_t t = 0; t < n && !budget_gone(m, *work); t++) {
        if (cap > 0 && *work - start >= cap) {
            rep->capped = true;
            break;
        }
        const int64_t j = order[t].lit;
        if (lp->col_lower[j] == lp->col_upper[j])
            continue;
        rep->probed++;
        int64_t r[2] = {0, 0};
        for (int v = 0; v < 2; v++) {
            double *lo = v == 0 ? qlo : plo, *hi = v == 0 ? qhi : phi;
            memcpy(lo, lp->col_lower, (size_t)nc * sizeof *lo);
            memcpy(hi, lp->col_upper, (size_t)nc * sizeof *hi);
            lo[j] = (double)v;
            hi[j] = (double)v;
            *work += 2 * nc;
            r[v] = propagate_bounds(m, lo, hi, MIP_PROBING_ROUNDS, work);
            if (r[v] == -2)
                return JAOS_ERR_OUT_OF_MEMORY;
        }
        if (r[0] == -1 && r[1] == -1) {
            rep->infeasible = true;
            return JAOS_OK;
        }
        int64_t moved = 0;
        if (r[0] == -1)
            moved = probe_bound_moves(m, lp, plo, phi, nullptr, nullptr,
                                      ilo, ihi);
        else if (r[1] == -1)
            moved = probe_bound_moves(m, lp, qlo, qhi, nullptr, nullptr,
                                      ilo, ihi);
        else {
            if (!probe_conflicts(m, lp, j, 0, qlo, qhi, extra, nextra, ecap,
                                 &rep->conflicts) ||
                !probe_conflicts(m, lp, j, 1, plo, phi, extra, nextra, ecap,
                                 &rep->conflicts))
                return JAOS_ERR_OUT_OF_MEMORY;
            *work += 2 * nc;
            moved = probe_bound_moves(m, lp, plo, phi, qlo, qhi, ilo, ihi);
        }
        *work += nc;
        if (moved == -2)
            return JAOS_ERR_OUT_OF_MEMORY;
        if (r[0] == -1 || r[1] == -1) {
            rep->fixed++;
            moved--;
        }
        rep->implied += moved;
    }
    return JAOS_OK;
}

static double prop_window(double side, double rest, double a)
{
    return MIP_PROP_INFEAS * (1.0 + fabs(side) + fabs(rest)) / fabs(a);
}

static bool implied_move(double cand, double old, bool up)
{
    if (!isfinite(cand))
        return false;
    if (!isfinite(old))
        return true;
    const double step = MIP_IMPLIED_MOVE * (1.0 + fabs(old));
    return up ? cand < old - step : cand > old + step;
}

static void implied_box(const jaos_model *m, const jaos_model *lp,
                        const double *ilo, const double *ihi, double *blo,
                        double *bhi, int64_t *work)
{
    const int64_t nc = lp->num_col, nr = lp->num_row;
    const double tol = jm_primal_tolerance(m);
    for (int64_t j = 0; j < nc; j++) {
        blo[j] = ilo[j];
        bhi[j] = ihi[j];
    }
    bool stop = false;
    for (int64_t pass = 0; pass < MIP_IMPLIED_PASSES && !stop; pass++) {
        int64_t moved = 0;
        for (int64_t i = 0; i < nr; i++) {
            if (work_gone(m, *work)) {
                stop = true;
                break;
            }
            *work += lp->ar_start[i + 1] - lp->ar_start[i] + 1;
            const double rlo = lp->row_lower[i], rhi = lp->row_upper[i];
            if (rlo == -INFINITY && rhi == INFINITY)
                continue;
            if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
                continue;
            double smin = 0.0, smax = 0.0;
            int64_t nmin = 0, nmax = 0;
            for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
                const int64_t j = lp->ar_index[k];
                const double a = lp->ar_value[k];
                const double e = a > 0.0 ? blo[j] : bhi[j];
                const double f = a > 0.0 ? bhi[j] : blo[j];
                if (isinf(e))
                    nmin++;
                else
                    smin += a * e;
                if (isinf(f))
                    nmax++;
                else
                    smax += a * f;
            }
            if (nmin > 1 && nmax > 1)
                continue;
            for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
                const int64_t j = lp->ar_index[k];
                const double a = lp->ar_value[k];
                if (a == 0.0)
                    continue;
                const double e = a > 0.0 ? blo[j] : bhi[j];
                const double f = a > 0.0 ? bhi[j] : blo[j];
                const bool rmin_ok = isinf(e) ? nmin == 1 : nmin == 0;
                const bool rmax_ok = isinf(f) ? nmax == 1 : nmax == 0;
                const double rmin = isinf(e) ? smin : smin - a * e;
                const double rmax = isinf(f) ? smax : smax - a * f;
                double ub = INFINITY, lb = -INFINITY, ubs = 0.0, lbs = 0.0;
                if (rmin_ok && rhi < INFINITY) {
                    const double t = (rhi - rmin) / a;
                    const double s = prop_window(rhi, rmin, a);
                    if (a > 0.0) {
                        ub = t;
                        ubs = s;
                    } else {
                        lb = t;
                        lbs = s;
                    }
                }
                if (rmax_ok && rlo > -INFINITY) {
                    const double t = (rlo - rmax) / a;
                    const double s = prop_window(rlo, rmax, a);
                    if (a > 0.0) {
                        if (t > lb) {
                            lb = t;
                            lbs = s;
                        }
                    } else if (t < ub) {
                        ub = t;
                        ubs = s;
                    }
                }
                if (m->col_integer[j]) {
                    if (isfinite(ub))
                        ub = floor(ub + fmax(MIP_PROP_SLACK * (1.0 + fabs(ub)),
                                             ubs));
                    if (isfinite(lb))
                        lb = ceil(lb - fmax(MIP_PROP_SLACK * (1.0 + fabs(lb)),
                                            lbs));
                } else {
                    ub += tol * (1.0 + fabs(ub));
                    lb -= tol * (1.0 + fabs(lb));
                }
                if (implied_move(ub, bhi[j], true) && !(ub < blo[j])) {
                    bhi[j] = ub;
                    moved++;
                }
                if (implied_move(lb, blo[j], false) && !(lb > bhi[j])) {
                    blo[j] = lb;
                    moved++;
                }
            }
        }
        if (moved == 0)
            break;
    }
}

static int64_t tighten_coefficients(const jaos_model *m, jaos_model *lp,
                                    double *ilo, double *ihi,
                                    int64_t *rows_touched, int64_t *fixed,
                                    int64_t *work)
{
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return 0;
    const double tol = jm_primal_tolerance(m);
    int64_t tightened = 0, cost = 0;
    double *blo = jm_alloc_array(lp->num_col > 0 ? lp->num_col : 1, sizeof *blo);
    double *bhi = jm_alloc_array(lp->num_col > 0 ? lp->num_col : 1, sizeof *bhi);
    if (blo == nullptr || bhi == nullptr) {
        free(blo);
        free(bhi);
        return 0;
    }
    *fixed = 0;
    implied_box(m, lp, ilo, ihi, blo, bhi, work);
    for (int64_t j = 0; j < lp->num_col; j++) {
        if (!m->col_integer[j])
            continue;
        if (blo[j] == bhi[j] && !semi_live(m, j) &&
            (blo[j] > ilo[j] || bhi[j] < ihi[j])) {
            ilo[j] = blo[j];
            ihi[j] = bhi[j];
            (*fixed)++;
        }
        blo[j] = ilo[j];
        bhi[j] = ihi[j];
    }
    ilo = blo;
    ihi = bhi;
    *rows_touched = 0;
    for (int64_t i = 0; i < lp->num_row && !work_gone(m, *work + cost); i++) {
        double rl = lp->row_lower[i], ru = lp->row_upper[i];
        const bool le = isfinite(ru) && !isfinite(rl);
        const bool ge = isfinite(rl) && !isfinite(ru);
        if (!le && !ge)
            continue;
        if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
            continue;
        const int64_t p0 = lp->ar_start[i], p1 = lp->ar_start[i + 1];
        double umax = 0.0, umin = 0.0, wmax = 0.0, wmin = 0.0;
        int64_t inf_max = 0, inf_min = 0;
        for (int64_t p = p0; p < p1; p++) {
            const int64_t j = lp->ar_index[p];
            const double a = lp->ar_value[p];
            const double hi = a > 0.0 ? ihi[j] : ilo[j];
            const double lo = a > 0.0 ? ilo[j] : ihi[j];
            const double w = m->col_integer[j] ? 0.0 : fabs(a) * tol;
            if (isfinite(hi)) {
                umax += a * hi;
                wmax += w * (1.0 + fabs(hi));
            } else {
                inf_max++;
            }
            if (isfinite(lo)) {
                umin += a * lo;
                wmin += w * (1.0 + fabs(lo));
            } else {
                inf_min++;
            }
        }
        cost += p1 - p0;
        bool touched = false;
        for (int64_t p = p0; p < p1; p++) {
            const int64_t j = lp->ar_index[p];
            const double a = lp->ar_value[p];
            if (!m->col_integer[j] || ilo[j] != 0.0 || ihi[j] != 1.0 ||
                a == 0.0)
                continue;
            if (le) {
                if (inf_max > 0)
                    continue;
                const double without = a > 0.0 ? umax - a : umax + a;
                const double d = ru - without;
                if (!(d > MIP_TIGHTEN_MIN * (1.0 + fabs(ru))) ||
                    !(fabs(a) - d > wmax))
                    continue;
                if (a > 0.0 && a > d) {
                    set_coefficient(lp, i, j, p, a - d, &cost);
                    ru -= d;
                    umax -= d;
                    touched = true;
                    tightened++;
                } else if (a < 0.0 && -a > d) {
                    set_coefficient(lp, i, j, p, a + d, &cost);
                    umin += d;
                    touched = true;
                    tightened++;
                }
            } else {
                if (inf_min > 0)
                    continue;
                const double without = a < 0.0 ? umin - a : umin + a;
                const double d = without - rl;
                if (!(d > MIP_TIGHTEN_MIN * (1.0 + fabs(rl))) ||
                    !(fabs(a) - d > wmin))
                    continue;
                if (a < 0.0 && -a > d) {
                    set_coefficient(lp, i, j, p, a + d, &cost);
                    rl += d;
                    umin += d;
                    touched = true;
                    tightened++;
                } else if (a > 0.0 && a > d) {
                    set_coefficient(lp, i, j, p, a - d, &cost);
                    umax -= d;
                    touched = true;
                    tightened++;
                }
            }
        }
        if (touched) {
            lp->row_lower[i] = rl;
            lp->row_upper[i] = ru;
            (*rows_touched)++;
        }
    }
    *work += cost;
    free(blo);
    free(bhi);
    return tightened;
}

static bool parity_exact(double v)
{
    return isfinite(v) && v == floor(v) && fabs(v) <= 0x1p53;
}

static bool parity_odd(double v)
{
    return fmod(fabs(v), 2.0) == 1.0;
}

static int parity_fix(const jaos_model *m, jaos_model *lp, double *ilo,
                      double *ihi, int64_t *fixed, int64_t *rank_out,
                      int64_t *rows_out, int64_t *work)
{
    const int64_t nc = lp->num_col, nr = lp->num_row;
    *fixed = *rank_out = *rows_out = 0;
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return -1;
    int64_t *bix = jm_alloc_array(nc > 0 ? nc : 1, sizeof *bix);
    int64_t *prow = jm_alloc_array(nr > 0 ? nr : 1, sizeof *prow);
    int64_t *bcol = nullptr;
    uint64_t *bits = nullptr;
    unsigned char *rb = nullptr;
    int rc = -1;
    if (bix == nullptr || prow == nullptr)
        goto out;
    for (int64_t j = 0; j < nc; j++)
        bix[j] = -1;
    int64_t np = 0, nb = 0;
    rc = 0;
    for (int64_t i = 0; i < nr; i++) {
        if (work_gone(m, *work))
            goto out;
        *work += lp->ar_start[i + 1] - lp->ar_start[i] + 1;
        const double b = lp->row_lower[i];
        if (b != lp->row_upper[i] || !parity_exact(b))
            continue;
        if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
            continue;
        bool ok = true, even = false;
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1] && ok; k++) {
            const int64_t j = lp->ar_index[k];
            const double a = lp->ar_value[k];
            if (a == 0.0)
                continue;
            if (!m->col_integer[j] || semi_live(m, j) || !parity_exact(a))
                ok = false;
            else if (!parity_odd(a))
                even = true;
            else if (ilo[j] == ihi[j])
                ok = parity_exact(ilo[j]);
            else if (ilo[j] != 0.0 || ihi[j] != 1.0)
                ok = false;
        }
        if (ok && even)
            prow[np++] = i;
    }
    for (int64_t t = 0; t < np; t++) {
        const int64_t i = prow[t];
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
            const int64_t j = lp->ar_index[k];
            if (lp->ar_value[k] != 0.0 && ilo[j] != ihi[j] &&
                parity_odd(lp->ar_value[k]) && bix[j] < 0)
                bix[j] = nb++;
        }
    }
    if (nb == 0)
        goto out;
    const int64_t words = (nb + 63) / 64;
    const int64_t pivots = np < nb ? np : nb;
    if ((double)np * (double)words * (double)pivots >
        MIP_PARITY_WORK * (double)(lp->num_nz + nc + nr))
        goto out;
    bits = jm_calloc_array(np * words, sizeof *bits);
    rb = jm_calloc_array(np, sizeof *rb);
    bcol = jm_alloc_array(nb, sizeof *bcol);
    if (bits == nullptr || rb == nullptr || bcol == nullptr) {
        rc = -1;
        goto out;
    }
    for (int64_t j = 0; j < nc; j++)
        if (bix[j] >= 0)
            bcol[bix[j]] = j;
    for (int64_t t = 0; t < np; t++) {
        const int64_t i = prow[t];
        unsigned char odd = parity_odd(lp->row_lower[i]) ? 1 : 0;
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
            const int64_t j = lp->ar_index[k];
            const double a = lp->ar_value[k];
            if (a == 0.0 || !parity_odd(a))
                continue;
            if (ilo[j] == ihi[j]) {
                if (parity_odd(ilo[j]))
                    odd ^= 1;
                continue;
            }
            bits[t * words + bix[j] / 64] ^= (uint64_t)1 << (bix[j] % 64);
        }
        rb[t] = odd;
    }
    int64_t rank = 0;
    for (int64_t c = 0; c < nb && rank < np; c++) {
        if (work_gone(m, *work))
            goto out;
        const int64_t w = c / 64;
        const uint64_t mask = (uint64_t)1 << (c % 64);
        int64_t p = -1;
        for (int64_t r = rank; r < np && p < 0; r++)
            if (bits[r * words + w] & mask)
                p = r;
        *work += np;
        if (p < 0)
            continue;
        if (p != rank) {
            for (int64_t q = 0; q < words; q++) {
                const uint64_t s = bits[p * words + q];
                bits[p * words + q] = bits[rank * words + q];
                bits[rank * words + q] = s;
            }
            const unsigned char s = rb[p];
            rb[p] = rb[rank];
            rb[rank] = s;
        }
        for (int64_t r = 0; r < np; r++) {
            if (r == rank || !(bits[r * words + w] & mask))
                continue;
            for (int64_t q = 0; q < words; q++)
                bits[r * words + q] ^= bits[rank * words + q];
            rb[r] ^= rb[rank];
            *work += words;
        }
        rank++;
    }
    for (int64_t r = rank; r < np; r++)
        if (rb[r]) {
            rc = 1;
            goto out;
        }
    for (int64_t r = 0; r < rank; r++) {
        int64_t one = -1, set = 0;
        for (int64_t q = 0; q < words && set < 2; q++) {
            const uint64_t v = bits[r * words + q];
            if (v == 0)
                continue;
            set += (v & (v - 1)) == 0 ? 1 : 2;
            for (int64_t s = 0; s < 64 && one < 0; s++)
                if (v >> s & 1)
                    one = q * 64 + s;
        }
        *work += words;
        if (set != 1)
            continue;
        const int64_t j = bcol[one];
        ilo[j] = ihi[j] = rb[r] ? 1.0 : 0.0;
        (*fixed)++;
    }
    *rank_out = rank;
    *rows_out = np;
out:
    free(bix);
    free(prow);
    free(bcol);
    free(bits);
    free(rb);
    return rc;
}

typedef struct {
    lpair *edge;
    int64_t ne;
    int64_t *adj_start, *adj;
} clique_table;

static void clique_table_free(clique_table *t)
{
    free(t->edge);
    free(t->adj_start);
    free(t->adj);
    memset(t, 0, sizeof *t);
}

static int64_t clique_table_build(const jaos_model *m, jaos_model *lp,
                                  const double *ilo, const double *ihi,
                                  kitem *items, const lpair *extra,
                                  int64_t nextra, clique_table *t,
                                  int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double tol = jm_primal_tolerance(m);
    clique_table_free(t);
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return -1;
    lpair *edges = nullptr;
    int64_t ne = 0, ecap = 0;
    *work += m->num_nz + nc + nr;
    for (int64_t i = 0; i < nr; i++) {
        bool binary = true;
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1] && binary; k++) {
            const int64_t j = lp->ar_index[k];
            binary = m->col_integer[j] && ilo[j] == 0.0 && ihi[j] == 1.0;
        }
        if (!binary)
            continue;
        const bool lower_first = lower_side_first(lp, i);
        for (int pass = 0; pass < 2; pass++) {
            const int side = lower_first ? 1 - pass : pass;
            const double bound = side == 0 ? lp->row_upper[i] : lp->row_lower[i];
            if (!isfinite(bound))
                continue;
            const double sg = side == 0 ? 1.0 : -1.0;
            double b = sg * bound;
            int64_t n = 0;
            for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
                const int64_t j = lp->ar_index[k];
                const double a = sg * lp->ar_value[k];
                if (a == 0.0)
                    continue;
                if (a > 0.0) {
                    items[n] = (kitem){ .col = j, .a = a, .xv = 0.0, .compl = false };
                } else {
                    items[n] = (kitem){ .col = j, .a = -a, .xv = 0.0,
                                        .compl = true };
                    b += -a;
                }
                n++;
            }
            if (n < 2 || !(b >= 0.0))
                continue;
            qsort(items, (size_t)n, sizeof *items, kitem_weight_cmp);
            if (n > MIP_CLIQUE_ROW_CAP)
                n = MIP_CLIQUE_ROW_CAP;
            const double over = b + tol * (1.0 + fabs(b));
            for (int64_t p = 0; p < n; p++)
                for (int64_t q = p + 1; q < n; q++) {
                    if (!(items[p].a + items[q].a > over))
                        break;
                    if (items[p].col == items[q].col)
                        continue;
                    const int64_t lu = 2 * items[p].col + (items[p].compl ? 1 : 0);
                    const int64_t lv = 2 * items[q].col + (items[q].compl ? 1 : 0);
                    if (!JM_GROW(edges, ecap, ne + 1)) {
                        free(edges);
                        return -1;
                    }
                    edges[ne].a = lu < lv ? lu : lv;
                    edges[ne].b = lu < lv ? lv : lu;
                    ne++;
                }
        }
    }
    for (int64_t k = 0; k < nextra; k++) {
        if (!JM_GROW(edges, ecap, ne + 1)) {
            free(edges);
            return -1;
        }
        edges[ne++] = extra[k];
    }
    if (ne == 0) {
        free(edges);
        return 0;
    }
    qsort(edges, (size_t)ne, sizeof *edges, lpair_cmp);
    {
        int64_t w = 0;
        for (int64_t k = 0; k < ne; k++)
            if (w == 0 || lpair_cmp(&edges[w - 1], &edges[k]) != 0)
                edges[w++] = edges[k];
        ne = w;
    }
    int64_t *adj_start = calloc((size_t)(2 * nc + 1), sizeof *adj_start);
    int64_t *adj = jm_alloc_array(2 * ne, sizeof *adj);
    if (adj_start == nullptr || adj == nullptr) {
        free(edges); free(adj_start); free(adj);
        return -1;
    }
    for (int64_t k = 0; k < ne; k++) {
        adj_start[edges[k].a + 1]++;
        adj_start[edges[k].b + 1]++;
    }
    for (int64_t u = 0; u < 2 * nc; u++)
        adj_start[u + 1] += adj_start[u];
    for (int64_t k = 0; k < ne; k++) {
        adj[adj_start[edges[k].a]++] = edges[k].b;
        adj[adj_start[edges[k].b]++] = edges[k].a;
    }
    for (int64_t u = 2 * nc; u > 0; u--)
        adj_start[u] = adj_start[u - 1];
    adj_start[0] = 0;
    *work += 6 * ne;
    t->edge = edges;
    t->ne = ne;
    t->adj_start = adj_start;
    t->adj = adj;
    return ne;
}

static int64_t clique_fix(const jaos_model *m, jaos_model *lp,
                          const clique_table *t, int64_t *stack,
                          int64_t *work)
{
    const int64_t nc = m->num_col;
    if (t->ne == 0)
        return 0;
    int64_t n = 0, fixed = 0;
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j] || lp->col_lower[j] != lp->col_upper[j])
            continue;
        if (t->adj_start[2 * j + 2] == t->adj_start[2 * j])
            continue;
        if (lp->col_lower[j] == 1.0)
            stack[n++] = 2 * j;
        else if (lp->col_lower[j] == 0.0)
            stack[n++] = 2 * j + 1;
    }
    *work += nc;
    while (n > 0) {
        const int64_t u = stack[--n];
        *work += t->adj_start[u + 1] - t->adj_start[u];
        for (int64_t p = t->adj_start[u]; p < t->adj_start[u + 1]; p++) {
            const int64_t v = t->adj[p], k = v / 2;
            if (v % 2 == 0) {
                if (lp->col_lower[k] > 0.0)
                    return -1;
                if (lp->col_upper[k] > 0.0) {
                    if (jaos_set_col_bounds(lp, k, lp->col_lower[k], 0.0)
                        != JAOS_OK)
                        return -2;
                    fixed++;
                    stack[n++] = 2 * k + 1;
                }
            } else {
                if (lp->col_upper[k] < 1.0)
                    return -1;
                if (lp->col_lower[k] < 1.0) {
                    if (jaos_set_col_bounds(lp, k, 1.0, lp->col_upper[k])
                        != JAOS_OK)
                        return -2;
                    fixed++;
                    stack[n++] = 2 * k;
                }
            }
        }
    }
    return fixed;
}

static int pos_cmp(const void *pa, const void *pb)
{
    const int64_t a = *(const int64_t *)pa, b = *(const int64_t *)pb;
    return a < b ? -1 : a > b;
}

static int64_t clique_round(const jaos_model *m, const clique_table *t,
                            const double *x, cutbuf *cb, double *cut,
                            int64_t *work)
{
    const int64_t nc = m->num_col;
    const double tol = jm_primal_tolerance(m);
    const lpair *edges = t->edge;
    const int64_t ne = t->ne;
    int64_t added = 0;
    if (ne == 0)
        return 0;
    *work += 2 * ne;

    litval *lits = jm_alloc_array(2 * ne, sizeof *lits);
    bool *used = calloc((size_t)(2 * nc), sizeof *used);
    int64_t *members = jm_alloc_array(2 * nc, sizeof *members);
    int64_t *pos = jm_alloc_array(2 * nc, sizeof *pos);
    int64_t *nbr = jm_alloc_array(2 * nc, sizeof *nbr);
    if (lits == nullptr || used == nullptr || members == nullptr ||
        pos == nullptr || nbr == nullptr) {
        free(lits); free(used); free(members); free(pos); free(nbr);
        return -1;
    }
    int64_t nl = 0;
    for (int64_t k = 0; k < ne; k++) {
        lits[nl++].lit = edges[k].a;
        lits[nl++].lit = edges[k].b;
    }
    for (int64_t k = 0; k < nl; k++) {
        const int64_t j = lits[k].lit / 2;
        lits[k].v = lits[k].lit % 2 ? 1.0 - x[j] : x[j];
    }
    qsort(lits, (size_t)nl, sizeof *lits, litval_cmp);
    {
        int64_t w = 0;
        for (int64_t k = 0; k < nl; k++)
            if (w == 0 || lits[w - 1].lit != lits[k].lit)
                lits[w++] = lits[k];
        nl = w;
    }
    for (int64_t k = 0; k < 2 * nc; k++)
        pos[k] = -1;
    for (int64_t k = 0; k < nl; k++)
        pos[lits[k].lit] = k;
    for (int64_t s = 0; s < nl && !budget_gone(m, *work); s++) {
        if (used[lits[s].lit] || !(lits[s].v > tol))
            continue;
        int64_t nm = 0;
        members[nm++] = lits[s].lit;
        double sum = lits[s].v;
        const int64_t u0 = lits[s].lit;
        int64_t nn = 0;
        for (int64_t p = t->adj_start[u0]; p < t->adj_start[u0 + 1]; p++)
            if (pos[t->adj[p]] >= 0)
                nbr[nn++] = pos[t->adj[p]];
        qsort(nbr, (size_t)nn, sizeof *nbr, pos_cmp);
        for (int64_t a = 0; a < nn; a++) {
            const int64_t tt = nbr[a];
            if ((a > 0 && nbr[a - 1] == tt) || tt == s ||
                used[lits[tt].lit])
                continue;
            const int64_t v = lits[tt].lit;
            bool ok = true;
            for (int64_t q = 0; q < nm && ok; q++)
                ok = members[q] / 2 != v / 2 &&
                     lpair_adjacent(edges, ne, members[q], v);
            if (!ok)
                continue;
            members[nm++] = v;
            sum += lits[tt].v;
        }
        *work += nm * nm;
        if (nm < 2 || !(sum > 1.0 + tol))
            continue;
        int64_t ncompl = 0;
        for (int64_t q = 0; q < nm; q++) {
            const int64_t j = members[q] / 2;
            const bool compl = members[q] % 2 == 1;
            cut[j] = compl ? 1.0 : -1.0;
            ncompl += compl;
            used[members[q]] = true;
            nbr[q] = j;
        }
        qsort(nbr, (size_t)nm, sizeof *nbr, pos_cmp);
        const bool pushed = cutbuf_push_sorted(cb, cut, nbr, nm,
                                               (double)ncompl - 1.0,
                                               (sum - 1.0) / sqrt((double)nm));
        for (int64_t q = 0; q < nm; q++)
            cut[nbr[q]] = 0.0;
        if (!pushed) {
            added = -1;
            break;
        }
        added++;
    }
    free(lits); free(used); free(members); free(pos); free(nbr);
    return added;
}



typedef struct {
    int64_t row;
    double sign, slack, rhs;
    int pass;
} zhrow;

static int zhrow_cmp(const void *pa, const void *pb)
{
    const zhrow *p = pa, *q = pb;
    if (p->slack != q->slack)
        return p->slack < q->slack ? -1 : 1;
    if (p->row != q->row)
        return p->row < q->row ? -1 : 1;
    return p->pass < q->pass ? -1 : p->pass > q->pass;
}

static bool zh_integral(double v)
{
    return v == floor(v) && fabs(v) < 4503599627370496.0;
}

static int zh_odd(double v)
{
    return (int)fmod(fabs(v), 2.0);
}

typedef struct {
    const jaos_model *m, *lp;
    const double *x;
    cutbuf *cb;
    double *cut;
    int8_t *par;
    int64_t *touched;
    double *bslack, *brhs, *bsign;
    double tol;
    int64_t *work;
} zhctx;

static int zh_try(zhctx *z, const zhrow *rows, int nrows)
{
    const jaos_model *lp = z->lp;
    int64_t nt = 0;
    double cost = 0.0, rhs = 0.0;
    int parity = 0;
    for (int s = 0; s < nrows; s++) {
        const int64_t i = rows[s].row;
        cost += rows[s].slack;
        rhs += rows[s].sign * (rows[s].sign > 0.0 ? lp->row_upper[i]
                                                  : lp->row_lower[i]);
        parity ^= zh_odd(rows[s].rhs);
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
            const int64_t j = lp->ar_index[k];
            const double a = rows[s].sign * lp->ar_value[k];
            if (a == 0.0)
                continue;
            if (z->par[j] < 0) {
                z->par[j] = 0;
                z->touched[nt++] = j;
            }
            z->par[j] ^= (int8_t)zh_odd(a);
        }
        *z->work += lp->ar_start[i + 1] - lp->ar_start[i];
    }
    bool ok = cost < 1.0 - z->tol;
    for (int64_t t = 0; t < nt && ok; t++) {
        const int64_t j = z->touched[t];
        if (z->par[j] != 1)
            continue;
        if (!(z->bslack[j] < INFINITY)) {
            ok = false;
            break;
        }
        cost += z->bslack[j];
        rhs += z->brhs[j];
        parity ^= zh_odd(z->brhs[j]);
        ok = cost < 1.0 - z->tol;
    }
    int added = 0;
    if (ok && parity == 1) {
        double nrm = 0.0;
        for (int s = 0; s < nrows; s++) {
            const int64_t i = rows[s].row;
            for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++)
                z->cut[lp->ar_index[k]] += rows[s].sign * lp->ar_value[k];
        }
        for (int64_t t = 0; t < nt; t++) {
            const int64_t j = z->touched[t];
            if (z->par[j] == 1)
                z->cut[j] += z->bsign[j];
            z->cut[j] = -0.5 * z->cut[j];
            nrm += z->cut[j] * z->cut[j];
        }
        const double d = floor(0.5 * rhs);
        if (nrm > 0.0 &&
            cutbuf_push(z->cb, z->cut, z->m->num_col, -d,
                        0.5 * (1.0 - cost) / sqrt(nrm)))
            added = 1;
        else if (nrm > 0.0)
            added = -1;
        for (int64_t t = 0; t < nt; t++)
            z->cut[z->touched[t]] = 0.0;
    }
    for (int64_t t = 0; t < nt; t++)
        z->par[z->touched[t]] = -1;
    return added;
}

static int64_t zero_half_round(const jaos_model *m, jaos_model *lp,
                               const double *x, cutbuf *cb, double *cut,
                               int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double tol = jm_primal_tolerance(m);
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return -1;
    zhrow *cand = jm_alloc_array(nr > 0 ? 2 * nr : 1, sizeof *cand);
    int8_t *par = jm_alloc_array(nc > 0 ? nc : 1, sizeof *par);
    int64_t *touched = jm_alloc_array(nc > 0 ? nc : 1, sizeof *touched);
    double *bnd = jm_alloc_array(nc > 0 ? 3 * nc : 1, sizeof *bnd);
    int64_t added = -1;
    if (cand == nullptr || par == nullptr || touched == nullptr ||
        bnd == nullptr)
        goto out;
    double *bslack = bnd, *brhs = bnd + nc, *bsign = bnd + 2 * nc;
    for (int64_t j = 0; j < nc; j++) {
        par[j] = -1;
        cut[j] = 0.0;
        bslack[j] = INFINITY;
        brhs[j] = 0.0;
        bsign[j] = 0.0;
        if (!m->col_integer[j])
            continue;
        const double lo = lp->col_lower[j], hi = lp->col_upper[j];
        if (isfinite(hi) && zh_integral(hi)) {
            bslack[j] = hi - x[j];
            brhs[j] = hi;
            bsign[j] = 1.0;
        }
        if (isfinite(lo) && zh_integral(lo) && x[j] - lo < bslack[j]) {
            bslack[j] = x[j] - lo;
            brhs[j] = -lo;
            bsign[j] = -1.0;
        }
        if (bslack[j] < 0.0)
            bslack[j] = 0.0;
    }
    *work += m->num_nz + nc + nr;
    int64_t n = 0;
    for (int64_t i = 0; i < nr; i++) {
        bool fit = true;
        double act = 0.0;
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1] && fit; k++) {
            const int64_t j = lp->ar_index[k];
            const double a = lp->ar_value[k];
            fit = a == 0.0 || (m->col_integer[j] && zh_integral(a));
            act += a * x[j];
        }
        if (!fit)
            continue;
        const bool lower_first = lower_side_first(lp, i);
        for (int pass = 0; pass < 2; pass++) {
            const int side = lower_first ? 1 - pass : pass;
            const double bound = side == 0 ? lp->row_upper[i] : lp->row_lower[i];
            if (!isfinite(bound) || !zh_integral(bound))
                continue;
            const double sign = side == 0 ? 1.0 : -1.0;
            double slack = sign * bound - sign * act;
            if (slack < 0.0)
                slack = 0.0;
            if (!(slack < 1.0 - tol))
                continue;
            cand[n++] = (zhrow){ .row = i, .sign = sign, .slack = slack,
                                 .pass = pass,
                                 .rhs = sign * bound };
        }
    }
    added = 0;
    if (n == 0)
        goto out;
    qsort(cand, (size_t)n, sizeof *cand, zhrow_cmp);
    if (n > MIP_ZERO_HALF_ROW_CAP)
        n = MIP_ZERO_HALF_ROW_CAP;
    zhctx z = { .m = m, .lp = lp, .x = x, .cb = cb, .cut = cut, .par = par,
                .touched = touched, .bslack = bslack, .brhs = brhs,
                .bsign = bsign, .tol = tol, .work = work };
    for (int64_t a = 0; a < n && added < MIP_ZERO_HALF_CUT_CAP; a++) {
        const int r = zh_try(&z, &cand[a], 1);
        if (r < 0) { added = -1; goto out; }
        added += r;
    }
    for (int64_t a = 0; a < n && added < MIP_ZERO_HALF_CUT_CAP; a++)
        for (int64_t b = a + 1; b < n && added < MIP_ZERO_HALF_CUT_CAP; b++) {
            if (cand[a].row == cand[b].row)
                continue;
            if (!(cand[a].slack + cand[b].slack < 1.0 - tol))
                break;
            const zhrow pair[2] = { cand[a], cand[b] };
            const int r = zh_try(&z, pair, 2);
            if (r < 0) { added = -1; goto out; }
            added += r;
        }
    const int64_t nt = n < MIP_ZERO_HALF_TRIPLE_CAP ? n : MIP_ZERO_HALF_TRIPLE_CAP;
    for (int64_t a = 0; a < nt && added < MIP_ZERO_HALF_CUT_CAP; a++)
        for (int64_t b = a + 1; b < nt && added < MIP_ZERO_HALF_CUT_CAP; b++) {
            if (cand[a].row == cand[b].row)
                continue;
            if (!(cand[a].slack + cand[b].slack < 1.0 - tol))
                break;
            for (int64_t c = b + 1; c < nt && added < MIP_ZERO_HALF_CUT_CAP; c++) {
                if (cand[c].row == cand[a].row || cand[c].row == cand[b].row)
                    continue;
                if (!(cand[a].slack + cand[b].slack + cand[c].slack < 1.0 - tol))
                    break;
                const zhrow triple[3] = { cand[a], cand[b], cand[c] };
                const int r = zh_try(&z, triple, 3);
                if (r < 0) { added = -1; goto out; }
                added += r;
            }
        }
out:
    free(cand); free(par); free(touched); free(bnd);
    return added;
}


typedef struct {
    int64_t col, y;
    double a, u, xv, yv, key;
} fitem;

static int fitem_cmp(const void *pa, const void *pb)
{
    const fitem *p = pa, *q = pb;
    if (p->key != q->key)
        return p->key < q->key ? -1 : 1;
    return p->col < q->col ? -1 : p->col > q->col;
}

static int64_t flow_cover_round(const jaos_model *m, jaos_model *lp,
                                const double *x, const double *ilo,
                                const double *ihi, cutbuf *cb, double *cut,
                                int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double tol = jm_primal_tolerance(m);
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return -1;
    int64_t *vub_y = jm_alloc_array(nc > 0 ? nc : 1, sizeof *vub_y);
    double *vub_u = jm_alloc_array(nc > 0 ? nc : 1, sizeof *vub_u);
    fitem *plus = jm_alloc_array(nc > 0 ? nc : 1, sizeof *plus);
    fitem *minus = jm_alloc_array(nc > 0 ? nc : 1, sizeof *minus);
    int64_t added = -1;
    if (vub_y == nullptr || vub_u == nullptr || plus == nullptr ||
        minus == nullptr)
        goto out;
    for (int64_t j = 0; j < nc; j++) {
        vub_y[j] = -1;
        vub_u[j] = INFINITY;
        cut[j] = 0.0;
    }
    *work += m->num_nz + nc + nr;
    for (int64_t i = 0; i < nr; i++) {
        const int64_t p0 = lp->ar_start[i], p1 = lp->ar_start[i + 1];
        if (p1 - p0 != 2)
            continue;
        double sign;
        if (lp->row_upper[i] == 0.0 && lp->row_lower[i] == -INFINITY)
            sign = 1.0;
        else if (lp->row_lower[i] == 0.0 && lp->row_upper[i] == INFINITY)
            sign = -1.0;
        else
            continue;
        for (int t = 0; t < 2; t++) {
            const int64_t j = lp->ar_index[p0 + t], y = lp->ar_index[p1 - 1 - t];
            const double a = sign * lp->ar_value[p0 + t];
            const double c = sign * lp->ar_value[p1 - 1 - t];
            if (!(a > 0.0) || !(c < 0.0) || j == y)
                continue;
            if (!m->col_integer[y] || ilo[y] != 0.0 || ihi[y] != 1.0)
                continue;
            if (lp->col_lower[j] != 0.0)
                continue;
            const double u = -c / a;
            if (u < vub_u[j]) {
                vub_u[j] = u;
                vub_y[j] = y;
            }
        }
    }
    added = 0;
    for (int64_t i = 0; i < nr && added < MIP_FLOW_COVER_CUT_CAP &&
                        !budget_gone(m, *work); i++) {
        const int64_t p0 = lp->ar_start[i], p1 = lp->ar_start[i + 1];
        if (p1 - p0 < 2)
            continue;
        const bool lower_first = lower_side_first(lp, i);
        for (int pass = 0; pass < 2 && added < MIP_FLOW_COVER_CUT_CAP; pass++) {
            const int side = lower_first ? 1 - pass : pass;
            const double bound = side == 0 ? lp->row_upper[i] : lp->row_lower[i];
            if (!isfinite(bound))
                continue;
            const double sg = side == 0 ? 1.0 : -1.0;
            const double b = sg * bound;
            int64_t np = 0, nm = 0;
            bool fit = true;
            for (int64_t k = p0; k < p1 && fit; k++) {
                const int64_t j = lp->ar_index[k];
                const double a = sg * lp->ar_value[k];
                if (a == 0.0)
                    continue;
                if (lp->col_lower[j] != 0.0) {
                    fit = false;
                    break;
                }
                const double hi = lp->col_upper[j] < vub_u[j] ? lp->col_upper[j]
                                                              : vub_u[j];
                const int64_t y = vub_y[j];
                const double yv = y >= 0 ? x[y] : 1.0;
                if (a > 0.0) {
                    if (!isfinite(hi)) {
                        fit = false;
                        break;
                    }
                    plus[np] = (fitem){ .col = j, .y = y, .a = a, .u = a * hi,
                                        .xv = a * x[j], .yv = yv };
                    plus[np].key = plus[np].u * (1.0 - yv) - plus[np].xv;
                    np++;
                } else {
                    minus[nm] = (fitem){ .col = j, .y = y, .a = -a,
                                         .u = isfinite(hi) ? -a * hi : INFINITY,
                                         .xv = -a * x[j], .yv = yv };
                    minus[nm].key = 0.0;
                    nm++;
                }
            }
            *work += p1 - p0;
            if (!fit || np == 0)
                continue;
            qsort(plus, (size_t)np, sizeof *plus, fitem_cmp);
            double usum = 0.0;
            int64_t c = 0;
            while (c < np && !(usum > b + tol * (1.0 + fabs(b))))
                usum += plus[c++].u;
            if (!(usum > b + tol * (1.0 + fabs(b))))
                continue;
            const double lambda = usum - b;
            double lhs = 0.0, rhs = b, d = b, nrm = 0.0;
            for (int64_t t = 0; t < c; t++) {
                lhs += plus[t].xv;
                cut[plus[t].col] += plus[t].a;
                if (plus[t].y >= 0 && plus[t].u > lambda) {
                    const double e = plus[t].u - lambda;
                    lhs += e * (1.0 - plus[t].yv);
                    cut[plus[t].y] -= e;
                    d -= e;
                }
            }
            for (int64_t t = 0; t < nm; t++) {
                if (minus[t].y >= 0 && minus[t].u > lambda) {
                    rhs += lambda * minus[t].yv;
                    cut[minus[t].y] -= lambda;
                } else {
                    rhs += minus[t].xv;
                    cut[minus[t].col] -= minus[t].a;
                }
            }
            const double viol = lhs - rhs;
            bool pushed = false;
            if (viol > tol * (1.0 + fabs(b))) {
                for (int64_t k = 0; k < nc; k++)
                    nrm += cut[k] * cut[k];
                for (int64_t k = 0; k < nc; k++)
                    cut[k] = -cut[k];
                if (nrm > 0.0) {
                    if (!cutbuf_push(cb, cut, nc, -d, viol / sqrt(nrm))) {
                        added = -1;
                        goto out;
                    }
                    added++;
                    pushed = true;
                }
                *work += 2 * nc;
            }
            (void)pushed;
            for (int64_t t = 0; t < np; t++) {
                cut[plus[t].col] = 0.0;
                if (plus[t].y >= 0)
                    cut[plus[t].y] = 0.0;
            }
            for (int64_t t = 0; t < nm; t++) {
                cut[minus[t].col] = 0.0;
                if (minus[t].y >= 0)
                    cut[minus[t].y] = 0.0;
            }
        }
    }
out:
    free(vub_y); free(vub_u); free(plus); free(minus);
    return added;
}

static int64_t hull_round(const jaos_model *m, jaos_model *lp, const double *x,
                          const double *ilo, const double *ihi, cutbuf *cb,
                          double *cut, int64_t *work)
{
    const int64_t nr = m->num_row, kk = MIP_HULL_COLS + 1;
    const double tol = jm_primal_tolerance(m);
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return -1;
    double *pts = jm_alloc_array(MIP_HULL_POINTS * MIP_HULL_COLS, sizeof *pts);
    int64_t *astart = jm_alloc_array(kk + 1, sizeof *astart);
    int64_t *aidx = jm_alloc_array(kk * MIP_HULL_POINTS, sizeof *aidx);
    double *aval = jm_alloc_array(kk * MIP_HULL_POINTS, sizeof *aval);
    double *rlo = jm_alloc_array(MIP_HULL_POINTS, sizeof *rlo);
    double *rhi = jm_alloc_array(MIP_HULL_POINTS, sizeof *rhi);
    int64_t added = -1;
    if (pts == nullptr || astart == nullptr || aidx == nullptr ||
        aval == nullptr || rlo == nullptr || rhi == nullptr)
        goto out;
    added = 0;
    memset(cut, 0, (size_t)lp->num_col * sizeof *cut);
    for (int64_t i = 0; i < nr && !budget_gone(m, *work); i++) {
        const int64_t p0 = lp->ar_start[i], k = lp->ar_start[i + 1] - p0;
        if (k < 2 || k > MIP_HULL_COLS)
            continue;
        int64_t col[MIP_HULL_COLS];
        double a[MIP_HULL_COLS], lo[MIP_HULL_COLS], hi[MIP_HULL_COLS];
        double v[MIP_HULL_COLS];
        bool fit = true, frac = false;
        double box = 1.0;
        for (int64_t t = 0; t < k && fit; t++) {
            const int64_t j = lp->ar_index[p0 + t];
            fit = m->col_integer[j] && isfinite(ilo[j]) && isfinite(ihi[j]) &&
                  ilo[j] <= ihi[j];
            if (!fit)
                break;
            col[t] = j;
            a[t] = lp->ar_value[p0 + t];
            lo[t] = ceil(ilo[j] - MIP_INT_TOL);
            hi[t] = floor(ihi[j] + MIP_INT_TOL);
            box *= hi[t] - lo[t] + 1.0;
            fit = hi[t] >= lo[t] && box <= (double)MIP_HULL_POINTS;
            const double f = x[j] - floor(x[j]);
            if (f > MIP_INT_TOL && f < 1.0 - MIP_INT_TOL)
                frac = true;
        }
        *work += k;
        if (!fit || !frac)
            continue;
        const double rl = lp->row_lower[i], ru = lp->row_upper[i];
        bool unit = true;
        for (int64_t t = 1; t < k && unit; t++)
            unit = fabs(a[t]) == fabs(a[0]);
        if (unit) {
            const double sl = rl / fabs(a[0]), su = ru / fabs(a[0]);
            if ((!isfinite(sl) || sl == floor(sl)) &&
                (!isfinite(su) || su == floor(su)))
                continue;
        }
        const double tl = isfinite(rl) ? tol * (1.0 + fabs(rl)) : 0.0;
        const double tu = isfinite(ru) ? tol * (1.0 + fabs(ru)) : 0.0;
        int64_t np = 0;
        for (int64_t t = 0; t < k; t++)
            v[t] = lo[t];
        for (;;) {
            double act = 0.0;
            for (int64_t t = 0; t < k; t++)
                act += a[t] * v[t];
            if (act >= rl - tl && act <= ru + tu) {
                for (int64_t t = 0; t < k; t++)
                    pts[np * k + t] = v[t];
                np++;
            }
            int64_t t = 0;
            while (t < k && v[t] >= hi[t]) {
                v[t] = lo[t];
                t++;
            }
            if (t == k)
                break;
            v[t] += 1.0;
        }
        *work += (int64_t)box * k;
        if (np == 0)
            continue;
        double cost[MIP_HULL_COLS + 1], clo[MIP_HULL_COLS + 1],
            chi[MIP_HULL_COLS + 1], pi[MIP_HULL_COLS + 1];
        int64_t nz = 0;
        for (int64_t t = 0; t <= k; t++) {
            astart[t] = nz;
            cost[t] = t < k ? x[col[t]] : -1.0;
            clo[t] = t < k ? -1.0 : -INFINITY;
            chi[t] = t < k ? 1.0 : INFINITY;
            for (int64_t q = 0; q < np; q++) {
                const double e = t < k ? pts[q * k + t] : -1.0;
                if (e == 0.0)
                    continue;
                aidx[nz] = q;
                aval[nz] = e;
                nz++;
            }
        }
        astart[k + 1] = nz;
        for (int64_t q = 0; q < np; q++) {
            rlo[q] = -INFINITY;
            rhi[q] = 0.0;
        }
        jaos_model *s = nullptr;
        if (jaos_model_new(&s) != JAOS_OK) {
            added = -1;
            goto out;
        }
        bool ok = jaos_load_lp(s, k + 1, np, JAOS_MAXIMIZE, 0.0, cost, clo,
                               chi, rlo, rhi, nz, astart, aidx, aval) ==
                      JAOS_OK &&
                  jaos_solve(s) == JAOS_OK &&
                  jaos_status_of(s) == JAOS_SOLVE_OPTIMAL &&
                  jaos_solution(s, pi, nullptr, nullptr, nullptr) == JAOS_OK;
        *work += jaos_work_units(s);
        jaos_model_free(s);
        if (!ok)
            continue;
        double rhs = -INFINITY, act = 0.0;
        for (int64_t t = 0; t < k; t++)
            if (fabs(pi[t]) < 1e-9)
                pi[t] = 0.0;
        for (int64_t q = 0; q < np; q++) {
            double e = 0.0;
            for (int64_t t = 0; t < k; t++)
                e += pi[t] * pts[q * k + t];
            if (e > rhs)
                rhs = e;
        }
        for (int64_t t = 0; t < k; t++)
            act += pi[t] * x[col[t]];
        if (!(act - rhs > tol * (1.0 + fabs(rhs))))
            continue;
        for (int64_t t = 0; t < k; t++)
            cut[col[t]] = -pi[t];
        const int r = cut_finish(lp, cb, cut, -rhs, x, col, k, false);
        for (int64_t t = 0; t < k; t++)
            cut[col[t]] = 0.0;
        if (r < 0) {
            added = -1;
            goto out;
        }
        added += r;
    }
out:
    free(pts); free(astart); free(aidx); free(aval); free(rlo); free(rhi);
    return added;
}

static bool shift_to_upper(double lo, double hi, double xj)
{
    if (!isfinite(lo))
        return true;
    if (!isfinite(hi))
        return false;
    return hi - xj < xj - lo;
}

static double mir_cut_at(const jaos_model *m, const double *x,
                         const double *ilo, const double *ihi,
                         const double *a_in, double b_in, const int64_t *nz,
                         int64_t nnz, const bool *flip, double d, double *cut,
                         double *rhs_out)
{
    double b = b_in;
    for (int64_t t = 0; t < nnz; t++) {
        const int64_t j = nz[t];
        const double a = a_in[j];
        if (a == 0.0)
            continue;
        const bool at_up = shift_to_upper(ilo[j], ihi[j], x[j]) !=
                           (flip != nullptr && flip[t]);
        b -= at_up ? a * ihi[j] : a * ilo[j];
    }
    const double b0 = b / d, f0 = b0 - floor(b0);
    if (f0 < MIP_CUT_AWAY || f0 > 1.0 - MIP_CUT_AWAY)
        return -1.0;
    for (int64_t t = 0; t < nnz; t++)
        cut[nz[t]] = 0.0;
    double rhs = floor(b0);
    for (int64_t t = 0; t < nnz; t++) {
        const int64_t j = nz[t];
        const double a0 = a_in[j];
        if (a0 == 0.0)
            continue;
        const bool at_up = shift_to_upper(ilo[j], ihi[j], x[j]) !=
                           (flip != nullptr && flip[t]);
        const double a = (at_up ? -a0 : a0) / d;
        double c;
        if (m->col_integer[j]) {
            const double fa = floor(a), fj = a - fa;
            c = fa + (fj > f0 ? (fj - f0) / (1.0 - f0) : 0.0);
        } else {
            c = a < 0.0 ? a / (1.0 - f0) : 0.0;
        }
        if (c == 0.0)
            continue;
        if (at_up) {
            cut[j] -= c;
            rhs -= c * ihi[j];
        } else {
            cut[j] += c;
            rhs += c * ilo[j];
        }
    }
    double act = 0.0, nrm = 0.0;
    for (int64_t t = 0; t < nnz; t++) {
        const int64_t k = nz[t];
        act += cut[k] * x[k];
        nrm += cut[k] * cut[k];
    }
    *rhs_out = rhs;
    if (nrm == 0.0)
        return -1.0;
    return (act - rhs) / sqrt(nrm);
}

static int mir_side(const jaos_model *m, jaos_model *lp, const double *x,
                    const double *ilo, const double *ihi, const double *a_in,
                    double b_in, double mag_in, int64_t terms_in,
                    const double *cmag, cutbuf *cb, double *cut, double *best,
                    double *delta, const int64_t *nz, int64_t nnz,
                    bool every_row)
{
    if (cmag != nullptr)
        for (int64_t t = 0; t < nnz; t++)
            if (DBL_EPSILON * cmag[nz[t]] * (double)terms_in > MIP_MIR_ROUND)
                return 0;
    {
        {
            double b = b_in, mag = fabs(b_in) + mag_in;
            int64_t terms = 1 + terms_in;
            bool ok = true;
            int64_t nd = 1;
            delta[0] = 1.0;
            for (int64_t t = 0; t < nnz; t++) {
                const int64_t j = nz[t];
                const double a = a_in[j];
                if (a == 0.0)
                    continue;
                if (!isfinite(ilo[j]) && !isfinite(ihi[j])) {
                    ok = false;
                    break;
                }
                const bool at_up = shift_to_upper(ilo[j], ihi[j], x[j]);
                const double shift = at_up ? a * ihi[j] : a * ilo[j];
                b -= shift;
                mag += fabs(shift);
                terms++;
                if (!m->col_integer[j] || nd > MIP_MIR_DELTAS)
                    continue;
                const double xs = at_up ? ihi[j] - x[j] : x[j] - ilo[j];
                const double fr = xs - floor(xs);
                if (fr <= MIP_INT_TOL || fr >= 1.0 - MIP_INT_TOL)
                    continue;
                const double d = fabs(a);
                bool seen = false;
                for (int64_t q = 0; q < nd && !seen; q++)
                    seen = delta[q] == d;
                if (!seen)
                    delta[nd++] = d;
            }

            if (!ok || DBL_EPSILON * mag * (double)terms > MIP_MIR_ROUND)
                return 0;
            double best_eff = 0.0, best_rhs = 0.0, best_d = 0.0;
            bool have = false, mixed = false;
            for (int64_t q = 0; q < nd; q++) {
                double rhs = 0.0;
                const double eff = mir_cut_at(m, x, ilo, ihi, a_in, b_in, nz,
                                              nnz, nullptr, delta[q], cut,
                                              &rhs);
                if (eff > best_eff) {
                    best_eff = eff;
                    best_rhs = rhs;
                    best_d = delta[q];
                    have = true;
                    for (int64_t t = 0; t < nnz; t++)
                        best[nz[t]] = cut[nz[t]];
                }
            }
            if (have && every_row) {
                const double d0 = best_d;
                for (int q = 2; q <= 8; q *= 2) {
                    double rhs = 0.0;
                    const double eff = mir_cut_at(m, x, ilo, ihi, a_in, b_in,
                                                  nz, nnz, nullptr, d0 / q,
                                                  cut, &rhs);
                    if (eff > best_eff) {
                        best_eff = eff;
                        best_rhs = rhs;
                        best_d = d0 / q;
                        for (int64_t t = 0; t < nnz; t++)
                            best[nz[t]] = cut[nz[t]];
                    }
                }
            }
            for (int64_t t = 0; t < nnz && !mixed; t++)
                mixed = a_in[nz[t]] != 0.0 && !m->col_integer[nz[t]];
            if (have && (mixed || every_row)) {
                bool *flip = jm_calloc_array(nnz > 0 ? nnz : 1, sizeof *flip);
                if (flip == nullptr)
                    return -1;
                for (int64_t t = 0; t < nnz; t++) {
                    const int64_t j = nz[t];
                    if (a_in[j] == 0.0 || !m->col_integer[j] ||
                        !isfinite(ilo[j]) || !isfinite(ihi[j]) ||
                        !(x[j] > ilo[j] + MIP_INT_TOL) ||
                        !(x[j] < ihi[j] - MIP_INT_TOL))
                        continue;
                    flip[t] = true;
                    double rhs = 0.0;
                    const double eff = mir_cut_at(m, x, ilo, ihi, a_in, b_in,
                                                  nz, nnz, flip, best_d, cut,
                                                  &rhs);
                    if (eff > best_eff + MIP_MIR_FLIP_GAIN) {
                        best_eff = eff;
                        best_rhs = rhs;
                        for (int64_t s = 0; s < nnz; s++)
                            best[nz[s]] = cut[nz[s]];
                    } else {
                        flip[t] = false;
                    }
                }
                free(flip);
            }
            (void)b;
            for (int64_t t = 0; t < nnz; t++)
                cut[nz[t]] = 0.0;
            if (!have)
                return 0;
            for (int64_t t = 0; t < nnz; t++)
                cut[nz[t]] = -best[nz[t]];
            const int got = cut_finish(lp, cb, cut, -best_rhs, x, nz, nnz, false);
            for (int64_t t = 0; t < nnz; t++)
                cut[nz[t]] = 0.0;
            return got;
        }
    }
}

typedef struct {
    int64_t *vub_y, *vlb_y, *list;
    double *vub_u, *vlb_l, *vub_c, *g, *cs, *val, *out;
    signed char *bk;
    bool *mark;
    const bool *rows;
    bool built, wide;
    jm_vubs v;
} cmir_ctx;

static void cmir_free(cmir_ctx *c)
{
    free(c->vub_y); free(c->vlb_y); free(c->list);
    free(c->vub_u); free(c->vlb_l); free(c->vub_c); free(c->g); free(c->cs); free(c->val);
    free(c->out); free(c->bk); free(c->mark);
    jm_vubs_free(&c->v);
    memset(c, 0, sizeof *c);
}

static bool cmir_init(cmir_ctx *c, int64_t nc)
{
    const size_t n = (size_t)(nc > 0 ? nc : 1);
    c->vub_y = jm_alloc_array(n, sizeof *c->vub_y);
    c->vlb_y = jm_alloc_array(n, sizeof *c->vlb_y);
    c->list = jm_alloc_array(n, sizeof *c->list);
    c->vub_u = jm_alloc_array(n, sizeof *c->vub_u);
    c->vlb_l = jm_alloc_array(n, sizeof *c->vlb_l);
    c->vub_c = jm_calloc_array(n, sizeof *c->vub_c);
    c->g = jm_calloc_array(n, sizeof *c->g);
    c->cs = jm_calloc_array(n, sizeof *c->cs);
    c->val = jm_calloc_array(n, sizeof *c->val);
    c->out = jm_calloc_array(n, sizeof *c->out);
    c->bk = jm_calloc_array(n, sizeof *c->bk);
    c->mark = jm_calloc_array(n, sizeof *c->mark);
    c->built = false;
    if (c->vub_y == nullptr || c->vlb_y == nullptr || c->list == nullptr ||
        c->vub_u == nullptr || c->vlb_l == nullptr || c->vub_c == nullptr ||
        c->g == nullptr ||
        c->cs == nullptr || c->val == nullptr || c->out == nullptr ||
        c->bk == nullptr || c->mark == nullptr) {
        cmir_free(c);
        return false;
    }
    return true;
}

static bool cmir_row(const cmir_ctx *c, int64_t i)
{
    return c == nullptr || c->rows == nullptr || c->rows[i];
}

static void cmir_pick(cmir_ctx *c, int64_t nc, const double *x, int64_t *work)
{
    if (!c->wide)
        return;
    *work += nc + c->v.n;
    for (int64_t j = 0; j < nc; j++) {
        c->vub_y[j] = -1;
        c->vub_u[j] = INFINITY;
        c->vub_c[j] = 0.0;
    }
    for (int64_t k = 0; k < c->v.n; k++) {
        const int64_t j = c->v.col[k], y = c->v.y[k];
        const double at = c->v.c[k] + c->v.u[k] * x[y];
        if (c->vub_y[j] >= 0 &&
            !(at < c->vub_c[j] + c->vub_u[j] * x[c->vub_y[j]]))
            continue;
        c->vub_y[j] = y;
        c->vub_u[j] = c->v.u[k];
        c->vub_c[j] = c->v.c[k];
    }
}

static int64_t vub_round(const jaos_model *lp, const double *x,
                         const cmir_ctx *c, cutbuf *cb, double *cut,
                         int64_t *work)
{
    int64_t added = 0;
    *work += c->v.n - c->v.plain + lp->num_col;
    memset(cut, 0, (size_t)lp->num_col * sizeof *cut);
    for (int64_t k = c->v.plain; k < c->v.n; k++) {
        const int64_t j = c->v.col[k], y = c->v.y[k];
        if (!(x[j] - c->v.c[k] - c->v.u[k] * x[y] > MIP_VUB_BREACH))
            continue;
        const int64_t nz[] = {j < y ? j : y, j < y ? y : j};
        cut[j] = -1.0;
        cut[y] = c->v.u[k];
        const int got = cut_finish(lp, cb, cut, -c->v.c[k], x, nz, 2, true);
        cut[j] = cut[y] = 0.0;
        if (got < 0)
            return -1;
        added += got;
    }
    return added;
}

static bool cmir_bounds(const jaos_model *m, const jaos_model *lp,
                        const double *ilo, const double *ihi, cmir_ctx *c,
                        int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    for (int64_t j = 0; j < nc; j++) {
        c->vub_y[j] = c->vlb_y[j] = -1;
        c->vub_u[j] = INFINITY;
        c->vlb_l[j] = -INFINITY;
        c->vub_c[j] = 0.0;
    }
    *work += nc + nr;
    for (int64_t i = 0; i < nr; i++) {
        const int64_t p0 = lp->ar_start[i];
        if (lp->ar_start[i + 1] - p0 != 2)
            continue;
        if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
            continue;
        const bool up = lp->row_upper[i] == 0.0, dn = lp->row_lower[i] == 0.0;
        if (!up && !dn)
            continue;
        for (int t = 0; t < 2; t++) {
            const int64_t j = lp->ar_index[p0 + t], y = lp->ar_index[p0 + 1 - t];
            const double a = lp->ar_value[p0 + t], cy = lp->ar_value[p0 + 1 - t];
            if (m->col_integer[j] || !m->col_integer[y] || a == 0.0 ||
                cy == 0.0 || ilo[y] != 0.0 || ihi[y] != 1.0)
                continue;
            const double v = -cy / a;
            const bool gives_ub = (up && a > 0.0) || (dn && a < 0.0);
            const bool gives_lb = (up && a < 0.0) || (dn && a > 0.0);
            if (gives_ub && v < c->vub_u[j]) {
                c->vub_u[j] = v;
                c->vub_y[j] = y;
            }
            if (gives_lb && v > c->vlb_l[j]) {
                c->vlb_l[j] = v;
                c->vlb_y[j] = y;
            }
        }
    }
    c->built = true;
    c->v.n = 0;
    return !c->wide || jm_vubs_read(m, lp, ilo, ihi, &c->v, work);
}

typedef struct {
    int64_t n;
    int64_t *row;
    double *c;
    bool *up, *whole;
} mir_slacks;

static double cmir_mir(double a, double f0)
{
    const double fa = floor(a), fj = a - fa;
    return fa + (fj > f0 ? (fj - f0) / (1.0 - f0) : 0.0);
}

static double cmir_eval(const jaos_model *m, const cmir_ctx *c, int64_t nl,
                        double b, double d)
{
    const double beta = b / d, f0 = beta - floor(beta);
    if (f0 < MIP_CUT_AWAY || f0 > 1.0 - MIP_NET_F0_HI)
        return -1.0;
    double viol = -floor(beta), nrm = 0.0;
    for (int64_t t = 0; t < nl; t++) {
        const int64_t j = c->list[t];
        if (c->bk[j] == 0)
            continue;
        double k;
        if (m->col_integer[j]) {
            const double gc = c->bk[j] == 1 ? c->g[j] : -c->g[j];
            k = cmir_mir(gc / d, f0);
        } else {
            if (!(c->cs[j] < 0.0))
                continue;
            k = c->cs[j] / (d * (1.0 - f0));
        }
        viol += k * c->val[j];
        nrm += k * k;
    }
    return nrm > 0.0 ? viol / sqrt(nrm) : -1.0;
}

static int cmir_one(const jaos_model *m, const jaos_model *lp,
                    const double *x, const double *ilo, const double *ihi,
                    cmir_ctx *c, const double *a_in, double b_in,
                    double mag_in, int64_t terms_in, const double *cmag,
                    const int64_t *nz, int64_t nnz, cutbuf *cb,
                    bool cmir_sign, const mir_slacks *sl, int64_t *work)
{
    if (cmag != nullptr)
        for (int64_t t = 0; t < nnz; t++)
            if (DBL_EPSILON * cmag[nz[t]] * (double)terms_in > MIP_MIR_ROUND)
                return 0;
    int64_t nl = 0, nd = 0;
    double b = b_in, mag = fabs(b_in) + mag_in, bd = 0.0, be = 0.0;
    double cand[MIP_MIR_DELTAS];
    int64_t terms = 1 + terms_in;
    int ret = 0;
    bool ok = true;
    for (int64_t t = 0; t < nnz && ok; t++) {
        const int64_t j = nz[t];
        const double a = a_in[j];
        if (a == 0.0)
            continue;
        if (!c->mark[j]) {
            c->mark[j] = true;
            c->list[nl++] = j;
        }
        if (m->col_integer[j]) {
            c->g[j] += a;
            continue;
        }
        const double lo = ilo[j], hi = ihi[j];
        double le = lo, ue = hi;
        int lk = isfinite(lo) ? 1 : 0, uk = isfinite(hi) ? 2 : 0;
        const int64_t yl = c->vlb_y[j], yu = c->vub_y[j];
        if (yl >= 0) {
            const double v = c->vlb_l[j] * x[yl];
            if (lk == 0 || v >= le) {
                le = v;
                lk = 3;
            }
        }
        if (yu >= 0) {
            const double v = c->vub_c[j] + c->vub_u[j] * x[yu];
            if (uk == 0 || v <= ue) {
                ue = v;
                uk = 4;
            }
        }
        int k;
        if (lk == 0 && uk == 0) {
            ok = false;
            break;
        } else if (lk == 0) {
            k = uk;
        } else if (uk == 0) {
            k = lk;
        } else if (cmir_sign) {
            k = a > 0.0 ? lk : uk;
        } else {
            k = ue - x[j] < x[j] - le ? uk : lk;
        }
        c->bk[j] = (signed char)k;
        c->cs[j] = k == 1 || k == 3 ? a : -a;
        terms++;
        if (k == 1) {
            b -= a * lo;
            mag += fabs(a * lo);
            c->val[j] = x[j] - lo;
        } else if (k == 2) {
            b -= a * hi;
            mag += fabs(a * hi);
            c->val[j] = hi - x[j];
        } else {
            const int64_t y = k == 3 ? yl : yu;
            const double v = k == 3 ? c->vlb_l[j] : c->vub_u[j];
            const double fix = k == 3 ? 0.0 : c->vub_c[j];
            if (!c->mark[y]) {
                c->mark[y] = true;
                c->list[nl++] = y;
            }
            c->g[y] += a * v;
            mag += fabs(a * v) + fabs(a * fix);
            b -= a * fix;
            c->val[j] = k == 3 ? x[j] - v * x[y] : fix + v * x[y] - x[j];
        }
    }
    for (int64_t t = 0; t < nl && ok; t++) {
        const int64_t j = c->list[t];
        if (!m->col_integer[j])
            continue;
        const double gj = c->g[j];
        if (gj == 0.0)
            continue;
        const double lo = ilo[j], hi = ihi[j];
        if (!isfinite(lo) && !isfinite(hi)) {
            ok = false;
            break;
        }
        const bool up = isfinite(hi) && (!isfinite(lo) || hi - x[j] < x[j] - lo);
        c->bk[j] = up ? 2 : 1;
        b -= gj * (up ? hi : lo);
        mag += fabs(gj * (up ? hi : lo));
        terms++;
        c->val[j] = up ? hi - x[j] : x[j] - lo;
        const bool inside = c->val[j] > MIP_INT_TOL &&
                            (!isfinite(lo) || !isfinite(hi) ||
                             hi - lo - c->val[j] > MIP_INT_TOL);
        const double d = fabs(gj);
        if (!inside || nd >= MIP_MIR_DELTAS)
            continue;
        bool seen = false;
        for (int64_t q = 0; q < nd && !seen; q++)
            seen = cand[q] == d;
        if (!seen)
            cand[nd++] = d;
    }
    if (!ok || nd == 0 || DBL_EPSILON * mag * (double)terms > MIP_MIR_ROUND)
        goto clear;
    *work += nl * (nd + 4);
    for (int64_t q = 0; q < nd; q++) {
        const double e = cmir_eval(m, c, nl, b, cand[q]);
        if (e > be) {
            be = e;
            bd = cand[q];
        }
    }
    if (!(be > 0.0))
        goto clear;
    {
        const double d0 = bd;
        for (int q = 2; q <= 8; q *= 2) {
            const double e = cmir_eval(m, c, nl, b, d0 / q);
            if (e > be) {
                be = e;
                bd = d0 / q;
            }
        }
    }
    {
        const double beta = b / bd, f0 = beta - floor(beta);
        double rhs = floor(beta);
        for (int64_t t = 0; t < nl; t++) {
            const int64_t j = c->list[t];
            if (c->bk[j] == 0)
                continue;
            if (m->col_integer[j]) {
                const double gc = c->bk[j] == 1 ? c->g[j] : -c->g[j];
                const double f = cmir_mir(gc / bd, f0);
                if (f == 0.0)
                    continue;
                if (c->bk[j] == 1) {
                    c->out[j] += f;
                    rhs += f * ilo[j];
                } else {
                    c->out[j] -= f;
                    rhs -= f * ihi[j];
                }
                continue;
            }
            if (!(c->cs[j] < 0.0))
                continue;
            const double k = c->cs[j] / (bd * (1.0 - f0));
            switch (c->bk[j]) {
            case 1:
                c->out[j] += k;
                rhs += k * ilo[j];
                break;
            case 2:
                c->out[j] -= k;
                rhs -= k * ihi[j];
                break;
            case 3:
                c->out[j] += k;
                c->out[c->vlb_y[j]] -= k * c->vlb_l[j];
                break;
            default:
                c->out[j] -= k;
                c->out[c->vub_y[j]] += k * c->vub_u[j];
                rhs -= k * c->vub_c[j];
                break;
            }
        }
        for (int64_t t = 0; sl != nullptr && t < sl->n; t++) {
            double k = 0.0;
            if (sl->whole[t])
                k = cmir_mir(sl->c[t] / bd, f0);
            else if (sl->c[t] < 0.0)
                k = sl->c[t] / (bd * (1.0 - f0));
            if (k == 0.0)
                continue;
            const int64_t i = sl->row[t];
            const double q = sl->up[t] ? -k : k;
            rhs += q * (sl->up[t] ? lp->row_upper[i] : lp->row_lower[i]);
            for (int64_t p = lp->ar_start[i]; p < lp->ar_start[i + 1]; p++) {
                const int64_t j = lp->ar_index[p];
                if (!c->mark[j]) {
                    c->mark[j] = true;
                    c->list[nl++] = j;
                }
                c->out[j] += q * lp->ar_value[p];
            }
            *work += lp->ar_start[i + 1] - lp->ar_start[i];
        }
        for (int64_t t = 0; t < nl; t++)
            c->out[c->list[t]] = -c->out[c->list[t]];
        ret = cut_finish(lp, cb, c->out, -rhs, x, c->list, nl, false);
        for (int64_t t = 0; t < nl; t++)
            c->out[c->list[t]] = 0.0;
    }
clear:
    for (int64_t t = 0; t < nl; t++) {
        const int64_t j = c->list[t];
        c->mark[j] = false;
        c->g[j] = c->cs[j] = c->val[j] = 0.0;
        c->bk[j] = 0;
    }
    return ret;
}

static int cmir_side(const jaos_model *m, const jaos_model *lp,
                     const double *x, const double *ilo, const double *ihi,
                     cmir_ctx *c, const double *a_in, double b_in,
                     double mag_in, int64_t terms_in, const double *cmag,
                     const int64_t *nz, int64_t nnz, cutbuf *cb,
                     const mir_slacks *sl, int64_t *work)
{
    int got = 0;
    for (int k = 0; k < 2; k++) {
        const int g = cmir_one(m, lp, x, ilo, ihi, c, a_in, b_in, mag_in,
                               terms_in, cmag, nz, nnz, cb, k == 1, sl, work);
        if (g < 0)
            return -1;
        got += g;
    }
    return got;
}

static int64_t mir_round(const jaos_model *m, jaos_model *lp, const double *x,
                         const double *ilo, const double *ihi, cutbuf *cb,
                         double *cut, double *best, double *delta,
                         double *agg, cmir_ctx *cx, const bool *node_rows,
                         int64_t node_nz, int64_t nr, int64_t *work)
{
    const int64_t nc = m->num_col;
    int64_t added = 0;
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return -1;
    if (cx != nullptr)
        cmir_pick(cx, nc, x, work);

    for (int64_t j = 0; j < nc; j++)
        assert(!m->col_integer[j] ||
               ((!isfinite(ilo[j]) || floor(ilo[j]) == ilo[j]) &&
                (!isfinite(ihi[j]) || floor(ihi[j]) == ihi[j])));
    *work += ((node_rows != nullptr ? node_nz : m->num_nz) + nc + nr) *
             (MIP_MIR_DELTAS + 1);
    memset(agg, 0, (size_t)nc * sizeof *agg);
    memset(cut, 0, (size_t)nc * sizeof *cut);
    for (int64_t i = 0; i < nr && !budget_gone(m, *work); i++) {
        if ((node_rows != nullptr && !node_rows[i]) || !cmir_row(cx, i))
            continue;
        const int64_t p0 = lp->ar_start[i], p1 = lp->ar_start[i + 1];
        const bool lower_first = lower_side_first(lp, i);
        for (int pass = 0; pass < 2; pass++) {
            const int side = lower_first ? 1 - pass : pass;
            const double bound = side == 0 ? lp->row_upper[i] : lp->row_lower[i];
            if (!isfinite(bound))
                continue;
            const double sg = side == 0 ? 1.0 : -1.0;
            for (int64_t k = p0; k < p1; k++)
                agg[lp->ar_index[k]] += sg * lp->ar_value[k];
            const int pushed =
                cx != nullptr
                    ? cmir_side(m, lp, x, ilo, ihi, cx, agg, sg * bound, 0.0,
                                0, nullptr, &lp->ar_index[p0], p1 - p0, cb,
                                nullptr, work)
                    : mir_side(m, lp, x, ilo, ihi, agg, sg * bound, 0.0, 0,
                               nullptr, cb, cut, best, delta,
                               &lp->ar_index[p0], p1 - p0,
                               node_rows != nullptr);
            for (int64_t k = p0; k < p1; k++)
                agg[lp->ar_index[k]] = 0.0;
            if (pushed < 0)
                return -1;
            added += pushed;
        }
    }
    return added;
}

static int mir_col_cmp(const void *pa, const void *pb)
{
    const int64_t a = *(const int64_t *)pa, b = *(const int64_t *)pb;
    return (a > b) - (a < b);
}

static int64_t mir_aggregate_round(const jaos_model *m, jaos_model *lp,
                                   const double *x, const double *ilo,
                                   const double *ihi, cutbuf *cb, double *cut,
                                   double *best, double *delta, double *agg,
                                   double *cmag, bool *used, bool *picked,
                                   int64_t steps, cmir_ctx *cx,
                                   bool simple, int64_t *work)
{
    const int64_t nc = m->num_col;
    const int64_t nr = cx != nullptr ? lp->num_row : m->num_row;
    const bool by_dist = cx == nullptr;
    int64_t added = 0;
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return -1;
    if (cx != nullptr)
        cmir_pick(cx, nc, x, work);
    if (steps > nr)
        steps = nr;
    int64_t *tl = jm_alloc_array(nc > 0 ? nc : 1, sizeof *tl);
    int64_t *ul = jm_alloc_array(steps + 1, sizeof *ul);
    bool *intl = jm_calloc_array(nc > 0 ? nc : 1, sizeof *intl);
    double *dist = jm_alloc_array(nc > 0 ? nc : 1, sizeof *dist);
    if (tl == nullptr || ul == nullptr || intl == nullptr || dist == nullptr) {
        added = -1;
        goto out;
    }
    *work += nc;
    for (int64_t j = 0; j < nc; j++) {
        dist[j] = 0.0;
        if (m->col_integer[j])
            continue;
        double lo = ilo[j], hi = ihi[j];
        if (cx != nullptr && !simple && cx->vlb_y[j] >= 0) {
            const double v = cx->vlb_l[j] * x[cx->vlb_y[j]];
            if (!isfinite(lo) || v > lo)
                lo = v;
        }
        if (cx != nullptr && !simple && cx->vub_y[j] >= 0) {
            const double v = cx->vub_c[j] + cx->vub_u[j] * x[cx->vub_y[j]];
            if (!isfinite(hi) || v < hi)
                hi = v;
        }
        if ((isfinite(lo) && x[j] - lo <= MIP_INT_TOL) ||
            (isfinite(hi) && hi - x[j] <= MIP_INT_TOL))
            continue;
        if (!isfinite(lo) && !isfinite(hi))
            dist[j] = INFINITY;
        else if (!isfinite(lo))
            dist[j] = hi - x[j];
        else if (!isfinite(hi))
            dist[j] = x[j] - lo;
        else
            dist[j] = fmin(x[j] - lo, hi - x[j]);
    }
    memset(agg, 0, (size_t)nc * sizeof *agg);
    memset(cmag, 0, (size_t)(nc > 0 ? nc : 1) * sizeof *cmag);
    memset(picked, 0, (size_t)(nc > 0 ? nc : 1) * sizeof *picked);
    memset(used, 0, (size_t)(nr > 0 ? nr : 1) * sizeof *used);
    memset(cut, 0, (size_t)nc * sizeof *cut);
    *work += nc + nr;
    for (int64_t i = 0; i < nr && !budget_gone(m, *work); i++) {
        if (!cmir_row(cx, i))
            continue;
        const bool lower_first = lower_side_first(lp, i);
        for (int pass = 0; pass < 2; pass++) {
            const int side = lower_first ? 1 - pass : pass;
            const double bound = side == 0 ? lp->row_upper[i] : lp->row_lower[i];
            if (!isfinite(bound))
                continue;
            const double sg = side == 0 ? 1.0 : -1.0;
            int64_t nt = 0, nu = 0;
            for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
                const int64_t j = lp->ar_index[k];
                agg[j] += sg * lp->ar_value[k];
                if (!intl[j]) {
                    intl[j] = true;
                    tl[nt++] = j;
                }
            }
            used[i] = true;
            ul[nu++] = i;
            double b = sg * bound, mag = 0.0;
            int64_t terms = 0;
            for (int64_t s = 0; s < steps; s++) {

                *work += nt * (MIP_MIR_DELTAS + 2);

                int64_t pick = -1;
                double pick_a = 0.0, pick_d = 0.0;
                for (int64_t t = 0; t < nt; t++) {
                    const int64_t j = tl[t];
                    if (agg[j] == 0.0 || m->col_integer[j] || picked[j] ||
                        dist[j] == 0.0)
                        continue;
                    const double aj = fabs(agg[j]), dj = dist[j];
                    const bool by_a = aj > pick_a || (aj == pick_a && j < pick);
                    if (by_dist ? pick < 0 || dj > pick_d ||
                                      (dj == pick_d && by_a)
                                : by_a) {
                        pick_a = aj;
                        pick_d = dj;
                        pick = j;
                    }
                }
                if (pick < 0)
                    break;

                int64_t rrow = -1, best_free = 0;
                double lambda = 0.0, rbound = 0.0, best_mass = 0.0;
                for (int64_t k = lp->a_start[pick]; k < lp->a_start[pick + 1];
                     k++) {
                    const int64_t r = lp->a_index[k];
                    if (r >= nr || used[r] || !cmir_row(cx, r))
                        continue;
                    const double crj = lp->a_value[k];
                    if (crj == 0.0)
                        continue;
                    double rmax = 0.0;
                    *work += lp->ar_start[r + 1] - lp->ar_start[r];
                    for (int64_t q = lp->ar_start[r]; q < lp->ar_start[r + 1]; q++)
                        if (fabs(lp->ar_value[q]) > rmax)
                            rmax = fabs(lp->ar_value[q]);
                    if (fabs(crj) < MIP_CUT_DROP * rmax)
                        continue;
                    const double lam = agg[pick] / crj;
                    if (!isfinite(lam) || lam == 0.0 ||
                        fabs(lam) > MIP_MIR_LAMBDA ||
                        fabs(lam) < 1.0 / MIP_MIR_LAMBDA)
                        continue;
                    const double bnd = lam > 0.0 ? lp->row_lower[r]
                                                 : lp->row_upper[r];
                    if (!isfinite(bnd))
                        continue;
                    int64_t nfree = 0;
                    double mass = 0.0;
                    *work += lp->ar_start[r + 1] - lp->ar_start[r];
                    for (int64_t q = lp->ar_start[r]; q < lp->ar_start[r + 1];
                         q++) {
                        const int64_t j = lp->ar_index[q];
                        if (dist[j] == 0.0)
                            continue;
                        const double was = agg[j];
                        const double now = was - lam * lp->ar_value[q];
                        if (isinf(dist[j]))
                            nfree += (now != 0.0) - (was != 0.0);
                        else
                            mass += (fabs(now) - fabs(was)) * dist[j];
                    }
                    if (rrow >= 0 &&
                        (nfree > best_free ||
                         (nfree == best_free && !(mass < best_mass))))
                        continue;
                    rrow = r;
                    lambda = lam;
                    rbound = bnd;
                    best_free = nfree;
                    best_mass = mass;
                }
                if (rrow < 0)
                    break;
                for (int64_t q = lp->ar_start[rrow]; q < lp->ar_start[rrow + 1]; q++) {
                    const int64_t j = lp->ar_index[q];
                    agg[j] -= lambda * lp->ar_value[q];
                    cmag[j] += fabs(lambda * lp->ar_value[q]);
                    if (!intl[j]) {
                        intl[j] = true;
                        tl[nt++] = j;
                    }
                }
                picked[pick] = true;
                b -= lambda * rbound;
                mag += fabs(lambda * rbound);
                terms++;
                used[rrow] = true;
                ul[nu++] = rrow;
                qsort(tl, (size_t)nt, sizeof *tl, mir_col_cmp);
                const int pushed =
                    cx != nullptr
                        ? cmir_side(m, lp, x, ilo, ihi, cx, agg, b, mag, terms,
                                    cmag, tl, nt, cb, nullptr, work)
                        : mir_side(m, lp, x, ilo, ihi, agg, b, mag, terms,
                                   cmag, cb, cut, best, delta, tl, nt, false);
                if (pushed < 0) {
                    added = -1;
                    goto out;
                }
                added += pushed;
            }
            for (int64_t t = 0; t < nt; t++) {
                const int64_t j = tl[t];
                agg[j] = 0.0;
                cmag[j] = 0.0;
                picked[j] = false;
                intl[j] = false;
            }
            for (int64_t t = 0; t < nu; t++)
                used[ul[t]] = false;
        }
    }
out:
    free(tl);
    free(ul);
    free(intl);
    free(dist);
    return added;
}

static bool *rows_whole(const jaos_model *m, const jaos_model *lp,
                        int64_t *work)
{
    const int64_t nr = m->num_row;
    bool *whole = jm_alloc_array(nr + 1, sizeof *whole);
    for (int64_t i = 0; whole != nullptr && i < nr; i++) {
        whole[i] = m->row_ind_col == nullptr || m->row_ind_col[i] < 0;
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1] && whole[i];
             k++)
            whole[i] = m->col_integer[lp->ar_index[k]] &&
                       floor(lp->ar_value[k]) == lp->ar_value[k];
    }
    *work += m->num_nz + nr;
    return whole;
}

typedef struct {
    int64_t *nz;
    bool *in;
    double *a, *mag, *row;
    int64_t n, terms;
    double b, sum;
    mir_slacks sl;
} tableau_sum;

static bool tableau_sum_open(tableau_sum *t, int64_t nc, int64_t nr)
{
    t->nz = jm_alloc_array(nc + 1, sizeof *t->nz);
    t->in = jm_calloc_array(nc + 1, sizeof *t->in);
    t->a = jm_calloc_array(nc + 1, sizeof *t->a);
    t->mag = jm_calloc_array(nc + 1, sizeof *t->mag);
    t->row = jm_calloc_array(nc + nr + 1, sizeof *t->row);
    t->sl.row = jm_alloc_array(nr + 1, sizeof *t->sl.row);
    t->sl.c = jm_alloc_array(nr + 1, sizeof *t->sl.c);
    t->sl.up = jm_alloc_array(nr + 1, sizeof *t->sl.up);
    t->sl.whole = jm_alloc_array(nr + 1, sizeof *t->sl.whole);
    return t->nz != nullptr && t->in != nullptr && t->a != nullptr &&
           t->mag != nullptr && t->row != nullptr && t->sl.row != nullptr &&
           t->sl.c != nullptr && t->sl.up != nullptr && t->sl.whole != nullptr;
}

static void tableau_sum_free(tableau_sum *t)
{
    free(t->nz); free(t->in); free(t->a); free(t->mag); free(t->row);
    free(t->sl.row); free(t->sl.c); free(t->sl.up); free(t->sl.whole);
}

static bool tableau_sum_rows(tableau_sum *t, const jaos_model *m,
                             const jaos_model *lp, const bool *whole,
                             const cmir_ctx *cx, uint64_t *mark,
                             int64_t *work)
{
    const int64_t nc = lp->num_col, nw = (nc + lp->num_row + 63) / 64;
    bool ok = true;
    double most = 0.0;
    t->n = t->terms = t->sl.n = 0;
    t->b = t->sum = 0.0;
    for (int64_t w = nc >> 6; w < nw; w++)
        for (uint64_t bits = mark[w]; bits != 0; bits &= bits - 1) {
            const int64_t v = (w << 6) + __builtin_ctzll(bits);
            if (v >= nc)
                most = fmax(most, fabs(t->row[v]));
        }
    for (int64_t w = 0; w < nw; w++) {
        uint64_t bits = mark[w];
        mark[w] = 0;
        for (; bits != 0; bits &= bits - 1) {
            const int64_t v = (w << 6) + __builtin_ctzll(bits), i = v - nc;
            const double y = -t->row[v];
            t->row[v] = 0.0;
            if (!ok || i < 0 || fabs(y) <= MIP_CUT_DROP * most)
                continue;
            const bool up = lp->sol_row_status[i] == JAOS_BASIS_AT_UPPER;
            const double side = up ? lp->row_upper[i] : lp->row_lower[i];
            ok = (up || lp->sol_row_status[i] == JAOS_BASIS_AT_LOWER) &&
                 isfinite(side) && cmir_row(cx, i);
            if (!ok)
                continue;
            for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
                const int64_t j = lp->ar_index[k];
                const double a = y * lp->ar_value[k];
                t->a[j] += a;
                t->mag[j] += fabs(a);
                if (!t->in[j]) {
                    t->in[j] = true;
                    t->nz[t->n++] = j;
                }
            }
            *work += lp->ar_start[i + 1] - lp->ar_start[i];
            t->b += y * side;
            t->sum += fabs(y * side);
            t->terms++;
            if (lp->row_lower[i] == lp->row_upper[i])
                continue;
            const int64_t q = t->sl.n++;
            t->sl.row[q] = i;
            t->sl.up[q] = up;
            t->sl.whole[q] = i < m->num_row && whole[i] && floor(side) == side;
            t->sl.c[q] = up ? y : -y;
        }
    }
    qsort(t->nz, (size_t)t->n, sizeof *t->nz, mir_col_cmp);
    return ok && t->terms > 0;
}

static int64_t tableau_mir_round(const jaos_model *m, jaos_model *lp,
                                 const double *x, const double *ilo,
                                 const double *ihi, const bool *integer,
                                 const bool *whole, cmir_ctx *cx, cutbuf *cb,
                                 int64_t *work)
{
    const int64_t nc = lp->num_col, nr = lp->num_row;
    jm_tableau *tb = nullptr;
    if (!lp->sol_basis_ok)
        return 0;
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return -1;
    cmir_pick(cx, nc, x, work);
    const jaos_status st = jm_tableau_build(lp, &tb);
    if (st == JAOS_ERR_OUT_OF_MEMORY)
        return -1;
    if (st != JAOS_OK) {
        lp->err[0] = '\0';
        return 0;
    }
    tableau_sum t = {0};
    uint64_t *mark = jm_calloc_array((nc + nr + 63) / 64 + 1, sizeof *mark);
    int64_t added = tableau_sum_open(&t, nc, nr) && mark != nullptr ? 0 : -1;
    for (int64_t j = 0; j < nc && added >= 0 &&
                        !budget_gone(m, *work + jm_tableau_work(tb)); j++) {
        const int64_t p = integer[j] ? jm_tableau_position(tb, j) : -1;
        if (p < 0)
            continue;
        const double v = jm_tableau_value(tb, p), f0 = v - floor(v);
        if (f0 < MIP_CUT_AWAY || f0 > 1.0 - MIP_CUT_AWAY)
            continue;
        if (jm_tableau_row(tb, p, t.row, mark) != JAOS_OK) {
            added = -1;
            break;
        }
        bool ok = tableau_sum_rows(&t, m, lp, whole, cx, mark, work);
        for (int side = 0; side < 2 && ok && added >= 0; side++) {
            const double sg = side == 0 ? 1.0 : -1.0;
            double b = sg * t.b;
            for (int64_t q = 0; q < t.n && ok; q++) {
                const int64_t k = t.nz[q];
                const double a = sg * t.a[k];
                const bool noise = fabs(a) <= MIP_TABLEAU_NOISE * t.mag[k];
                t.row[k] = noise ? 0.0 : a;
                if (!noise || a == 0.0)
                    continue;
                const double lim = a > 0.0 ? ilo[k] : ihi[k];
                ok = isfinite(lim);
                if (ok)
                    b -= a * lim;
            }
            const int got =
                ok ? cmir_side(m, lp, x, ilo, ihi, cx, t.row, b, t.sum,
                               t.terms, t.mag, t.nz, t.n, cb, &t.sl, work)
                   : 0;
            added = got < 0 ? -1 : added + got;
            for (int64_t q = 0; q < t.sl.n; q++)
                t.sl.c[q] = -t.sl.c[q];
        }
        for (int64_t q = 0; q < t.n; q++) {
            const int64_t k = t.nz[q];
            t.a[k] = t.mag[k] = t.row[k] = 0.0;
            t.in[k] = false;
        }
    }
    *work += jm_tableau_work(tb);
    jm_tableau_free(tb);
    tableau_sum_free(&t);
    free(mark);
    return added;
}

static int cutset_one(const jaos_model *m, const jaos_model *lp,
                      const double *x, const double *ilo, const double *ihi,
                      const jm_netcut *g, int64_t set, cmir_ctx *cx,
                      double *agg, double *cmag, int64_t *tl, bool *intl,
                      cutbuf *cb, int64_t *work)
{
    const int64_t *row = nullptr;
    const double *times = nullptr;
    const int64_t n = jm_netcut_set(g, set, &row, &times);
    int64_t nt = 0;
    double need = 0.0, mag = 0.0;
    for (int64_t q = 0; q < n; q++) {
        const int64_t i = row[q];
        const double s = times[q];
        const double side = s * (s > 0.0 ? m->row_lower[i] : m->row_upper[i]);
        need += side;
        mag += fabs(side);
        *work += m->ar_start[i + 1] - m->ar_start[i];
        for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
            const int64_t j = m->ar_index[k];
            agg[j] -= s * m->ar_value[k];
            cmag[j] += fabs(s * m->ar_value[k]);
            if (!intl[j]) {
                intl[j] = true;
                tl[nt++] = j;
            }
        }
    }
    int64_t left = 0;
    for (int64_t t = 0; t < nt; t++) {
        const int64_t j = tl[t];
        intl[j] = false;
        if (agg[j] == 0.0)
            cmag[j] = 0.0;
        else
            tl[left++] = j;
    }
    qsort(tl, (size_t)left, sizeof *tl, mir_col_cmp);
    double d = need;
    for (int64_t t = 0; t < left; t++)
        if (isfinite(ilo[tl[t]]))
            d += agg[tl[t]] * ilo[tl[t]];
    for (int64_t t = 0; t < left; t++) {
        const int64_t j = tl[t];
        (void)jm_netcut_vub(g, j, x, isfinite(ilo[j]) ? ilo[j] : 0.0, d,
                            &cx->vub_y[j], &cx->vub_u[j], &cx->vub_c[j]);
    }
    const int got = cmir_side(m, lp, x, ilo, ihi, cx, agg, -need, mag, n, cmag,
                              tl, left, cb, nullptr, work);
    for (int64_t t = 0; t < left; t++)
        agg[tl[t]] = cmag[tl[t]] = 0.0;
    return got;
}

static int64_t path_round(const jaos_model *lp, const double *x, jm_netcut *g,
                          double *agg, int64_t *tl, bool *intl, int64_t cap,
                          cutbuf *cb, int64_t *work)
{
    int64_t got = 0;
    if (!jm_netcut_paths(g, x, cap, work))
        return -1;
    for (int64_t k = 0; k < jm_netcut_path_count(g); k++) {
        const int64_t *col = nullptr;
        const double *val = nullptr;
        double rhs = 0.0;
        const int64_t n = jm_netcut_path(g, k, &col, &val, &rhs);
        int64_t nt = 0;
        for (int64_t q = 0; q < n; q++) {
            agg[col[q]] += val[q];
            if (!intl[col[q]]) {
                intl[col[q]] = true;
                tl[nt++] = col[q];
            }
        }
        qsort(tl, (size_t)nt, sizeof *tl, mir_col_cmp);
        const int one = cut_finish(lp, cb, agg, rhs, x, tl, nt, true);
        for (int64_t q = 0; q < nt; q++) {
            agg[tl[q]] = 0.0;
            intl[tl[q]] = false;
        }
        *work += n;
        if (one < 0)
            return -1;
        got += one;
    }
    return got;
}

static int64_t cutset_round(const jaos_model *m, const jaos_model *lp,
                            const double *x, const double *ilo,
                            const double *ihi, jm_netcut *g, cmir_ctx *cx,
                            double *agg, double *cmag, int64_t cap, cutbuf *cb,
                            int64_t *work)
{
    const int64_t nc = m->num_col;
    int64_t *const tl = jm_alloc_array(nc > 0 ? nc : 1, sizeof *tl);
    bool *const intl = jm_calloc_array(nc > 0 ? nc : 1, sizeof *intl);
    int64_t got = -1;
    if (tl == nullptr || intl == nullptr || !jm_netcut_round(g, x, cap, work))
        goto out;
    memset(agg, 0, (size_t)nc * sizeof *agg);
    memset(cmag, 0, (size_t)nc * sizeof *cmag);
    got = 0;
    for (int64_t k = 0; k < jm_netcut_sets(g) && !budget_gone(m, *work); k++) {
        const int one = cutset_one(m, lp, x, ilo, ihi, g, k, cx, agg, cmag, tl,
                                   intl, cb, work);
        if (one < 0) {
            got = -1;
            goto out;
        }
        got += one;
    }
    if (cx->wide || jm_netcut_stock(g)) {
        const int64_t paths = path_round(lp, x, g, agg, tl, intl, cap, cb, work);
        got = paths < 0 ? -1 : got + paths;
    }
out:
    free(tl);
    free(intl);
    return got;
}

static int64_t period_round(const jaos_model *m, const jaos_model *lp,
                            const double *x, jm_percut *g, int64_t cost,
                            int64_t cap, double maxpar, cutbuf *cb,
                            int64_t *work)
{
    const int64_t nc = m->num_col;
    double *const cut = jm_calloc_array(nc, sizeof *cut);
    int64_t *const nz = jm_alloc_array(nc, sizeof *nz);
    cutbuf got = {0};
    int64_t kept = -1;
    if (cut == nullptr || nz == nullptr)
        goto out;
    const int64_t n = jm_percut_round(g, m, x, cost * lp->num_nz, work);
    if (n < 0)
        goto out;
    for (int64_t k = 0; k < n; k++) {
        const double lo = jm_percut_get(g, m, k, cut);
        int64_t left = 0;
        for (int64_t j = 0; j < nc; j++)
            if (cut[j] != 0.0)
                nz[left++] = j;
        const int one = cut_finish(lp, &got, cut, lo, x, nz, left, true);
        for (int64_t t = 0; t < left; t++)
            cut[nz[t]] = 0.0;
        if (one < 0)
            goto out;
    }
    *work += n * nc;
    if (cutbuf_select(&got, nc, cap, maxpar, work) < 0 ||
        !JM_GROW(cb->eff, cb->cap_eff, cb->n + got.n + 1))
        goto out;
    for (int64_t k = 0; k < got.n; k++) {
        cb->eff[cb->n] = got.eff[k];
        if (!cutbuf_append(cb, &got, k))
            goto out;
    }
    kept = got.n;
out:
    free(cut);
    free(nz);
    cutbuf_free(&got);
    return kept;
}

static bool lb_binary(const jaos_model *m, int64_t j)
{
    return m->col_integer != nullptr && m->col_integer[j] &&
           m->col_lower[j] == 0.0 && m->col_upper[j] == 1.0;
}

static int local_branching(const jaos_model *m, const double *xinc,
                           double incobj, int64_t size, int64_t *work,
                           double *xout)
{
    const int64_t nc = m->num_col;
    int64_t nb = 0, ones = 0;
    for (int64_t j = 0; j < nc; j++)
        if (lb_binary(m, j)) {
            nb++;
            ones += xinc[j] > 0.5;
        }
    *work += nc;
    if (nb == 0)
        return 0;
    int64_t *idx = jm_alloc_array(nb, sizeof *idx);
    double *val = jm_alloc_array(nb, sizeof *val);
    jaos_model *sub = nullptr;
    int got = -1;
    if (idx == nullptr || val == nullptr ||
        jaos_model_copy(m, &sub) != JAOS_OK)
        goto out;
    int64_t k = 0;
    for (int64_t j = 0; j < nc; j++)
        if (lb_binary(m, j)) {
            idx[k] = j;
            val[k] = xinc[j] > 0.5 ? -1.0 : 1.0;
            k++;
        }
    const int64_t start[2] = {0, nb};
    const double lo = -INFINITY, hi = (double)(size - ones);
    if (jaos_add_rows(sub, 1, &lo, &hi, nb, start, idx, val) != JAOS_OK)
        goto out;
    sub->cfg.log_cb = nullptr;
    sub->cfg.log_level = JAOS_LOG_OFF;
    sub->cfg.progress_cb = nullptr;
    sub->cfg.incumbent_cb = nullptr;
    sub->cfg.node_cb = nullptr;
    sub->cfg.time_limit = time_left(m, m->mip_started);
    sub->cfg.mip_local_branching_set = true;
    sub->cfg.mip_local_branching = 0;
    sub->cfg.mip_restart_set = true;
    sub->cfg.mip_restart = false;
    sub->cfg.mip_node_limit = MIP_LOCAL_BRANCHING_NODES;
    sub->cfg.mip_cutoff_set = true;
    sub->cfg.mip_cutoff = incobj;
    if (m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - *work;
        sub->cfg.work_limit = left > 0 ? left : 1;
    }
    sub->cfg.mip_mir_steps_off = true;
    const int64_t share = (int64_t)(MIP_LOCAL_BRANCHING_SHARE * (double)*work);
    if (!m->cfg.mip_local_branching_set &&
        (sub->cfg.work_limit <= 0 || share < sub->cfg.work_limit))
        sub->cfg.work_limit = share;
    const jaos_status st = jaos_solve(sub);
    *work += sub->solve_work;
    got = 0;
    if (st == JAOS_OK && sub->mip_has_incumbent && sub->mip_inc_x != nullptr) {
        memcpy(xout, sub->mip_inc_x, (size_t)nc * sizeof *xout);
        got = 1;
    } else if (st == JAOS_ERR_OUT_OF_MEMORY) {
        got = -1;
    }
out:
    jaos_model_free(sub);
    free(idx);
    free(val);
    return got;
}

void jm_mip_progress_end(jaos_model *m, int64_t nodes, int64_t work,
                         int64_t iters)
{
    if (m->cfg.progress_cb == nullptr ||
        m->solve_status == JAOS_SOLVE_INTERRUPTED)
        return;
    const jaos_progress ev = {
        .iterations = m->mip_base_iters + iters,
        .work_units = m->mip_base_work + work,
        .nodes = m->mip_base_nodes + nodes,
        .bound = m->mip_bound,
        .has_incumbent = m->mip_has_incumbent,
        .incumbent = m->mip_has_incumbent ? m->mip_inc_obj : 0.0,
    };
    (void)m->cfg.progress_cb(&ev, m->cfg.progress_user);
}

void jm_mip_take_published(jaos_model *m)
{
    if (m->solve_status != JAOS_SOLVE_OPTIMAL || !m->mip_has_incumbent ||
        m->mip_inc_x == nullptr)
        return;
    const int64_t nc = m->num_col;
    bool same = m->mip_pool_n > 0 && m->mip_pool_x != nullptr;
    for (int64_t j = 0; same && j < nc; j++)
        if (m->col_integer != nullptr && m->col_integer[j] &&
            m->mip_pool_x[j] != m->mip_inc_x[j])
            same = false;
    if (nc > 0)
        memcpy(m->mip_inc_x, m->sol_col, (size_t)nc * sizeof *m->mip_inc_x);
    m->mip_inc_obj = m->objective;
    m->mip_bound = m->objective;
    if (same) {
        if (nc > 0)
            memcpy(m->mip_pool_x, m->mip_inc_x,
                   (size_t)nc * sizeof *m->mip_pool_x);
        m->mip_pool_obj[0] = m->mip_inc_obj;
    }
}

bool jm_mip_start_partial(const jaos_model *m)
{
    for (int64_t j = 0; m->mip_start != nullptr && j < m->num_col; j++)
        if (isnan(m->mip_start[j]))
            return true;
    return false;
}

typedef struct {
    jaos_model *sub;
    jm_job job;
    atomic_bool stop;
    jaos_status st;
    int64_t due;
    int which;
} sub_ahead;

enum { AHEAD_RINS, AHEAD_CROSS, AHEAD_MUT, AHEAD_N };

static uint64_t sw_next(uint64_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 7;
    *s ^= *s << 17;
    return *s;
}

typedef struct {
    double wide;
    int64_t widened, narrowed;
    uint64_t rng;
} sub_size;

typedef struct {
    jm_pool *pool;
    int64_t round, taken, dropped;
    bool on;
    sub_ahead of[AHEAD_N];
    sub_size size;
    jaos_solve_status how;
} sub_crew;

static jaos_callback_action sub_ahead_poll(const jaos_progress *p, void *user)
{
    (void)p;
    const sub_ahead *a = user;
    return atomic_load_explicit(&a->stop, memory_order_relaxed)
               ? JAOS_CALLBACK_STOP : JAOS_CALLBACK_CONTINUE;
}

static void sub_ahead_solve(void *arg)
{
    sub_ahead *a = arg;
    a->st = jaos_solve(a->sub);
}

static int submip_point(const jaos_model *sub, jaos_status st, int64_t nc,
                        int64_t *work, double *xout, sub_crew *crew)
{
    *work += sub->solve_work;
    if (crew != nullptr)
        crew->how = sub->solve_status;
    if (st == JAOS_OK && sub->mip_has_incumbent && sub->mip_inc_x != nullptr) {
        if (nc > 0)
            memcpy(xout, sub->mip_inc_x, (size_t)nc * sizeof *xout);
        return 1;
    }
    return st == JAOS_ERR_OUT_OF_MEMORY ? -1 : 0;
}

static bool sub_ahead_due(const sub_crew *c, int k)
{
    return c->of[k].sub != nullptr && c->round >= c->of[k].due;
}

static int sub_ahead_take(sub_crew *c, int k, int64_t nc, int64_t *work,
                          double *xout)
{
    sub_ahead *a = &c->of[k];
    jm_pool_finish(c->pool, &a->job);
    const int got = submip_point(a->sub, a->st, nc, work, xout, c);
    jaos_model_free(a->sub);
    a->sub = nullptr;
    c->taken++;
    return got;
}

static void sub_crew_end(sub_crew *c)
{
    for (int k = 0; k < AHEAD_N; k++) {
        sub_ahead *a = &c->of[k];
        if (a->sub == nullptr)
            continue;
        if (!jm_pool_drop(c->pool, &a->job)) {
            atomic_store_explicit(&a->stop, true, memory_order_relaxed);
            jm_pool_finish(c->pool, &a->job);
        }
        jaos_model_free(a->sub);
        a->sub = nullptr;
        c->dropped++;
    }
}

static int submip_run(const jaos_model *m, jaos_model **sp, double incobj,
                      int64_t limit, int64_t *work, double *xout,
                      sub_crew *crew, int k);

static bool submip_open(const jaos_model *m, const jaos_model *sub, int64_t j)
{
    return m->col_integer[j] && !semi_live(m, j) &&
           sub->col_lower[j] < sub->col_upper[j];
}

static bool submip_widen(const jaos_model *m, jaos_model *sub, const double *ilo,
                         const double *ihi, int64_t extra, uint64_t *rng,
                         int64_t *work)
{
    const int64_t nc = m->num_col;
    bool *seen = jm_calloc_array(nc + m->num_row, sizeof *seen);
    litval *ord = jm_alloc_array(nc, sizeof *ord);
    int64_t *queue = jm_alloc_array(nc, sizeof *queue);
    bool ok = seen != nullptr && ord != nullptr && queue != nullptr;
    int64_t n = 0, tail = 0;
    for (int64_t j = 0; j < nc && ok; j++)
        if (submip_open(m, sub, j)) {
            ord[n].lit = j;
            ord[n++].v = (double)(sw_next(rng) >> 11);
        }
    if (ok)
        qsort(ord, (size_t)n, sizeof *ord, litval_cmp);
    for (int64_t k = 0; k < n && ok; k++) {
        queue[tail++] = ord[k].lit;
        seen[ord[k].lit] = true;
    }
    for (int64_t head = 0; head < tail && extra > 0 && ok; head++) {
        const int64_t c = queue[head];
        for (int64_t t = m->a_start[c]; t < m->a_start[c + 1] && ok; t++) {
            const int64_t i = m->a_index[t];
            if (seen[nc + i] || extra <= 0)
                continue;
            seen[nc + i] = true;
            *work += m->ar_start[i + 1] - m->ar_start[i];
            for (int64_t u = m->ar_start[i];
                 u < m->ar_start[i + 1] && extra > 0 && ok; u++) {
                const int64_t j = m->ar_index[u];
                if (seen[j] || !m->col_integer[j] || semi_live(m, j) ||
                    ilo[j] == ihi[j])
                    continue;
                seen[j] = true;
                queue[tail++] = j;
                extra--;
                ok = jaos_set_col_bounds(sub, j, ilo[j], ihi[j]) == JAOS_OK;
            }
        }
    }
    *work += 2 * nc;
    free(seen);
    free(ord);
    free(queue);
    return ok;
}

static void submip_learn(sub_crew *c)
{
    sub_size *const z = &c->size;
    if ((c->how == JAOS_SOLVE_WORK_LIMIT || c->how == JAOS_SOLVE_NODE_LIMIT) &&
        z->wide > 1.0) {
        z->wide = fmax(z->wide / MIP_SUBMIP_WIDEN, 1.0);
        z->narrowed++;
    } else if (c->how == JAOS_SOLVE_INFEASIBLE || c->how == JAOS_SOLVE_OPTIMAL) {
        z->wide = fmin(z->wide * MIP_SUBMIP_WIDEN, MIP_SUBMIP_WIDEST);
        z->widened++;
    }
}

static int submip_for_point(const jaos_model *m, const double *ilo,
                            const double *ihi, const double *xinc,
                            double incobj, const double *xlp, int64_t limit,
                            int64_t *work, double *xout, sub_crew *crew)
{
    const int64_t nc = m->num_col;
    jaos_model *sub = nullptr;
    if (jaos_model_copy(m, &sub) != JAOS_OK)
        return -1;
    int got = 0;
    int64_t nint = 0, nfix = 0;
    *work += nc;
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j] || semi_live(m, j))
            continue;
        nint++;
        double lo = ilo[j], hi = ihi[j];
        const double r = jm_round(xlp[j]);
        if (xinc != nullptr) {
            if (fabs(xinc[j] - xlp[j]) <= MIP_INT_TOL)
                lo = hi = jm_round(xinc[j]);
        } else if (fabs(xlp[j] - r) <= MIP_INT_TOL) {
            lo = hi = r;
        } else {
            lo = fmax(lo, floor(xlp[j]));
            hi = fmin(hi, ceil(xlp[j]));
        }
        if (lo < ilo[j] || hi > ihi[j] || lo > hi)
            continue;
        nfix += lo == hi;
        if (jaos_set_col_bounds(sub, j, lo, hi) != JAOS_OK) {
            got = -1;
            goto out;
        }
    }
    if (xinc != nullptr && crew != nullptr && crew->size.wide > 1.0) {
        const double most = (1.0 - MIP_SUBMIP_FIXED) * (double)nint;
        const int64_t open = nint - nfix;
        const int64_t want =
            (int64_t)fmin(crew->size.wide * (double)open, most);
        if (want > open) {
            nfix = nint - want;
            if (!submip_widen(m, sub, ilo, ihi, want - open, &crew->size.rng,
                              work)) {
                got = -1;
                goto out;
            }
        }
    }
    if (nint == 0 || (double)nfix < MIP_SUBMIP_FIXED * (double)nint)
        goto out;
    got = submip_run(m, &sub, incobj, limit, work, xout, crew, AHEAD_RINS);
out:
    jaos_model_free(sub);
    return got;
}

static int submip_run(const jaos_model *m, jaos_model **sp, double incobj,
                      int64_t limit, int64_t *work, double *xout,
                      sub_crew *crew, int k)
{
    const int64_t nc = m->num_col;
    jaos_model *sub = *sp;
    free(sub->mip_start);
    sub->mip_start = nullptr;
    sub->cfg.log_cb = nullptr;
    sub->cfg.log_level = JAOS_LOG_OFF;
    sub->cfg.progress_cb = nullptr;
    sub->cfg.incumbent_cb = nullptr;
    sub->cfg.node_cb = nullptr;
    sub->cfg.time_limit = time_left(m, m->mip_started);
    sub->cfg.mip_local_branching_set = true;
    sub->cfg.mip_local_branching = 0;
    sub->cfg.mip_rins_set = true;
    sub->cfg.mip_rins = 0;
    sub->cfg.mip_restart_set = true;
    sub->cfg.mip_restart = false;
    sub->cfg.mip_node_limit = MIP_SUBMIP_NODES;
    sub->cfg.mip_sub = true;
    if (isfinite(incobj)) {
        sub->cfg.mip_cutoff_set = true;
        sub->cfg.mip_cutoff = incobj;
    }
    {
        int64_t cap = MIP_SUBMIP_WORK * (m->num_nz + nc + m->num_row);
        if (limit > 0 && limit < cap)
            cap = limit;
        if (m->cfg.work_limit > 0) {
            const int64_t left = m->cfg.work_limit - *work;
            if (left < cap)
                cap = left > 0 ? left : 1;
        }
        sub->cfg.work_limit = cap;
    }
    sub->cfg.mip_mir_steps_off = true;
    if (crew != nullptr && crew->on && crew->of[k].sub == nullptr) {
        sub_ahead *a = &crew->of[k];
        *sp = nullptr;
        a->sub = sub;
        a->due = crew->round + MIP_AHEAD_ROUNDS;
        atomic_store_explicit(&a->stop, false, memory_order_relaxed);
        sub->cfg.threads = 1;
        sub->cfg.progress_cb = sub_ahead_poll;
        sub->cfg.progress_user = a;
        a->job.fn = sub_ahead_solve;
        a->job.arg = a;
        jm_pool_push(crew->pool, &a->job);
        return 0;
    }
    return submip_point(sub, jaos_solve(sub), nc, work, xout, crew);
}

int jm_mip_start_complete(const jaos_model *m, int64_t work, double *xout,
                          int64_t *spent)
{
    const int64_t nc = m->num_col;
    const double tol = jm_primal_tolerance(m);
    *spent = 0;
    jaos_model *sub = nullptr;
    if (jaos_model_copy(m, &sub) != JAOS_OK)
        return -1;
    int got = 0;
    for (int64_t j = 0; j < nc; j++) {
        const double s = m->mip_start[j];
        if (isnan(s) || m->col_integer == nullptr || !m->col_integer[j])
            continue;
        double v = jm_round(s);
        const bool semi = m->col_semi != nullptr && m->col_semi[j];
        if (!(semi && v == 0.0)) {
            if (v < m->col_lower[j] - tol || v > m->col_upper[j] + tol)
                goto out;
            v = fmin(fmax(v, m->col_lower[j]), m->col_upper[j]);
        }
        if (semi)
            sub->col_semi[j] = false;
        if (jaos_set_col_bounds(sub, j, v, v) != JAOS_OK)
            goto out;
    }
    free(sub->mip_start);
    sub->mip_start = nullptr;
    sub->cfg.log_cb = nullptr;
    sub->cfg.log_level = JAOS_LOG_OFF;
    sub->cfg.progress_cb = nullptr;
    sub->cfg.incumbent_cb = nullptr;
    sub->cfg.node_cb = nullptr;
    sub->cfg.mip_restart_set = true;
    sub->cfg.mip_restart = false;
    sub->cfg.mip_node_limit = MIP_START_NODES;
    budget(sub, m, work);
    sub->cfg.mip_mir_steps_off = true;
    const jaos_status st = jaos_solve(sub);
    *spent = sub->solve_work;
    if (st == JAOS_OK && sub->mip_has_incumbent && sub->mip_inc_x != nullptr) {
        if (nc > 0)
            memcpy(xout, sub->mip_inc_x, (size_t)nc * sizeof *xout);
        got = 1;
    } else if (st == JAOS_ERR_OUT_OF_MEMORY) {
        got = -1;
    }
out:
    jaos_model_free(sub);
    return got;
}

static bool heur_budget(jaos_model *hv, const jaos_model *m, int64_t work,
                        int64_t stop)
{
    if ((stop > 0 && work >= stop) || budget_gone(m, work))
        return false;
    budget(hv, m, work);
    if (stop > 0 &&
        (hv->cfg.work_limit <= 0 || hv->cfg.work_limit > stop - work))
        hv->cfg.work_limit = stop - work;
    return true;
}

static int dive_for_point(const jaos_model *m, const jaos_model *lp,
                          int64_t solves, const double *agree_a,
                          const double *agree_b, double *out, int64_t *work,
                          int64_t *solves_done, int64_t stop,
                          int64_t solve_cap)
{
    const int64_t nc = m->num_col;
    jaos_model *hv = nullptr;
    if (jaos_model_copy(lp, &hv) != JAOS_OK)
        return -1;
    int rc = 0;
    if (agree_a != nullptr && agree_b != nullptr) {
        *work += nc;
        for (int64_t j = 0; j < nc; j++) {
            if (!m->col_integer[j])
                continue;
            if (!isfinite(agree_a[j]) || !isfinite(agree_b[j]))
                continue;
            const double a = jm_round(agree_a[j]);
            if (fabs(agree_a[j] - a) > MIP_INT_TOL ||
                fabs(agree_b[j] - a) > MIP_INT_TOL)
                continue;
            if (a < hv->col_lower[j] || a > hv->col_upper[j])
                continue;

            if (jaos_set_col_bounds(hv, j, a, a) != JAOS_OK)
                break;
        }
    }
    for (int64_t s = 0; s < solves; s++) {
        if (!heur_budget(hv, m, *work, stop))
            break;
        if (solve_cap > 0 &&
            (hv->cfg.work_limit <= 0 || hv->cfg.work_limit > solve_cap))
            hv->cfg.work_limit = solve_cap;
        if (jaos_solve(hv) != JAOS_OK)
            break;
        *work += jaos_work_units(hv);
        (*solves_done)++;
        if (jaos_status_of(hv) != JAOS_SOLVE_OPTIMAL)
            break;
        if (jaos_solution(hv, out, nullptr, nullptr, nullptr) != JAOS_OK)
            break;
        int64_t pick = -1;
        double near = 2.0;
        for (int64_t j = 0; j < nc; j++) {
            if (!m->col_integer[j])
                continue;
            const double f = out[j] - floor(out[j]);
            const double d = f < 0.5 ? f : 1.0 - f;
            if (d <= MIP_INT_TOL)
                continue;
            if (d < near) {
                near = d;
                pick = j;
            }
        }
        if (pick < 0) {
            rc = 1;
            break;
        }
        double v = jm_round(out[pick]);
        if (v < hv->col_lower[pick])
            v = hv->col_lower[pick];
        if (v > hv->col_upper[pick])
            v = hv->col_upper[pick];
        if (jaos_set_col_bounds(hv, pick, v, v) != JAOS_OK)
            break;
    }
    jaos_model_free(hv);
    return rc;
}

static int fix_and_solve(const jaos_model *m, jaos_model *hv, const double *x,
                         double *out, int64_t *work, int64_t *solves_done)
{
    for (int64_t j = 0; j < m->num_col; j++) {
        if (!m->col_integer[j])
            continue;
        double v = jm_round(x[j]);
        if (v < hv->col_lower[j])
            v = ceil(hv->col_lower[j]);
        if (v > hv->col_upper[j])
            v = floor(hv->col_upper[j]);
        if (jaos_set_col_bounds(hv, j, v, v) != JAOS_OK)
            return 0;
    }
    budget(hv, m, *work);
    if (jaos_solve(hv) != JAOS_OK)
        return 0;
    *work += jaos_work_units(hv);
    (*solves_done)++;
    if (jaos_status_of(hv) != JAOS_SOLVE_OPTIMAL)
        return 0;
    return jaos_solution(hv, out, nullptr, nullptr, nullptr) == JAOS_OK;
}

static jaos_model *cutoff_model(const jaos_model *m, double sigma,
                                double target)
{
    const int64_t nc = m->num_col;
    int64_t *idx = jm_alloc_array(nc > 0 ? nc : 1, sizeof *idx);
    double *val = jm_alloc_array(nc > 0 ? nc : 1, sizeof *val);
    jaos_model *cm = nullptr;
    int64_t n = 0;
    if (idx != nullptr && val != nullptr)
        for (int64_t j = 0; j < nc; j++)
            if (m->col_cost[j] != 0.0) {
                idx[n] = j;
                val[n++] = sigma * m->col_cost[j];
            }
    const double lo = -INFINITY, hi = target - sigma * m->obj_offset;
    const int64_t start[2] = {0, n};
    if (idx == nullptr || val == nullptr || n == 0 ||
        jaos_model_copy(m, &cm) != JAOS_OK ||
        jaos_add_rows(cm, 1, &lo, &hi, n, start, idx, val) != JAOS_OK) {
        jaos_model_free(cm);
        cm = nullptr;
    }
    if (cm != nullptr)
        cm->mip_started = m->mip_started;
    free(idx);
    free(val);
    return cm;
}

typedef struct {
    double *d;
    double key;
    bool have;
} rcost;

static jaos_status rcost_keep(const jaos_model *m, const jaos_model *lp,
                              double sigma, rcost *r)
{
    r->have = false;
    double obj = 0.0;
    if (r->d == nullptr)
        r->d = jm_alloc_array(m->num_col > 0 ? m->num_col : 1, sizeof *r->d);
    if (r->d == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    if (jaos_status_of(lp) != JAOS_SOLVE_OPTIMAL || !lp->sol_basis_ok ||
        jaos_objective(lp, &obj) != JAOS_OK ||
        jaos_solution(lp, nullptr, nullptr, nullptr, r->d) != JAOS_OK)
        return JAOS_OK;
    for (int64_t j = 0; j < m->num_col; j++) {
        const double d = sigma * r->d[j];
        const jaos_basis_status b = lp->sol_col_status[j];
        const bool low = b == JAOS_BASIS_AT_LOWER && d > 0.0;
        const bool up = b == JAOS_BASIS_AT_UPPER && d < 0.0;
        r->d[j] = m->col_integer[j] && !semi_live(m, j) && (low || up) ? d
                                                                       : 0.0;
    }
    r->key = sigma * obj;
    r->have = true;
    return JAOS_OK;
}

static int aim_for_point(const jaos_model *m, const double *ilo,
                         const double *ihi, const rcost *r, double sigma,
                         double target,
                         double step, int64_t limit, int64_t *work,
                         double *out, jaos_solve_status *how)
{
    *how = JAOS_SOLVE_NOT_RUN;
    jaos_model *sub = cutoff_model(m, sigma, target);
    if (sub == nullptr)
        return 0;
    *work += m->num_nz + m->num_col + m->num_row;
    int got = -1;
    const double room = target - r->key;
    for (int64_t j = 0; j < m->num_col; j++) {
        if (!m->col_integer[j] || semi_live(m, j))
            continue;
        double lo = ilo[j], hi = ihi[j];
        const double d = r->have ? r->d[j] : 0.0;
        if (d > 0.0 && lo > -INFINITY)
            hi = fmin(hi, lo + floor(room / d + MIP_RCFIX_SLACK));
        else if (d < 0.0 && hi < INFINITY)
            lo = fmax(lo, hi - floor(room / -d + MIP_RCFIX_SLACK));
        if (jaos_set_col_bounds(sub, j, lo, hi) != JAOS_OK)
            goto out;
    }
    free(sub->mip_start);
    sub->mip_start = nullptr;
    sub->cfg.log_cb = nullptr;
    sub->cfg.log_level = JAOS_LOG_OFF;
    sub->cfg.progress_cb = nullptr;
    sub->cfg.incumbent_cb = nullptr;
    sub->cfg.node_cb = nullptr;
    sub->cfg.time_limit = time_left(m, m->mip_started);
    sub->cfg.no_aim = true;
    sub->cfg.mip_presolved = false;
    sub->cfg.mip_node_limit = 0;
    sub->cfg.mip_node_soft = 1;
    sub->cfg.mip_pool_size = 0;
    sub->cfg.mip_cutoff_set = true;
    sub->cfg.mip_cutoff = sigma * (target + 0.5 * step);
    if (m->cfg.work_limit > 0 && m->cfg.work_limit - *work < limit)
        limit = m->cfg.work_limit - *work > 0 ? m->cfg.work_limit - *work : 1;
    sub->cfg.work_limit = limit;
    const jaos_status st = jaos_solve(sub);
    *how = jaos_status_of(sub);
    got = submip_point(sub, st, m->num_col, work, out, nullptr);
out:
    jaos_model_free(sub);
    return got;
}

static int fixed_for_point(const jaos_model *m, const jaos_model *lp,
                           const double *x, double *out, int64_t *work,
                           int64_t *solves_done)
{
    jaos_model *hv = nullptr;
    if (jaos_model_copy(lp, &hv) != JAOS_OK)
        return -1;
    const int rc = fix_and_solve(m, hv, x, out, work, solves_done);
    jaos_model_free(hv);
    return rc;
}

typedef struct {
    double v, slope;
} fjbreak;

static bool fjbreak_less(fjbreak p, fjbreak q)
{
    return p.v < q.v || (p.v == q.v && p.slope < q.slope);
}

static void fjbreak_sort(fjbreak *a, fjbreak *tmp, int64_t n)
{
    for (int64_t b = 0; b < n; b += MIP_FJ_SORT_RUN) {
        const int64_t e = b + MIP_FJ_SORT_RUN < n ? b + MIP_FJ_SORT_RUN : n;
        for (int64_t i = b + 1; i < e; i++) {
            const fjbreak t = a[i];
            int64_t k = i;
            while (k > b && fjbreak_less(t, a[k - 1])) {
                a[k] = a[k - 1];
                k--;
            }
            a[k] = t;
        }
    }
    fjbreak *src = a, *dst = tmp;
    for (int64_t w = MIP_FJ_SORT_RUN; w < n; w *= 2) {
        for (int64_t b = 0; b < n; b += 2 * w) {
            const int64_t mid = b + w < n ? b + w : n;
            const int64_t e = b + 2 * w < n ? b + 2 * w : n;
            int64_t i = b, j = mid, k = b;
            while (i < mid && j < e)
                dst[k++] = fjbreak_less(src[j], src[i]) ? src[j++] : src[i++];
            while (i < mid)
                dst[k++] = src[i++];
            while (j < e)
                dst[k++] = src[j++];
        }
        fjbreak *const t = src;
        src = dst;
        dst = t;
    }
    if (src != a)
        memcpy(a, src, (size_t)n * sizeof *a);
}

static double fj_viol(double r, double lo, double hi)
{
    return r > hi ? r - hi : r < lo ? lo - r : 0.0;
}

typedef struct {
    double lo, hi, r, w, slack;
    int64_t changed;
} fjrow;

typedef struct {
    int64_t seen, at, ops;
    double v, score, x, lo, hi;
} fjcol;

typedef struct {
    double at, a, b;
} fjcost;

static fjcost fj_cost(const jaos_model *m, const fjrow *row, int64_t j,
                      double from, double a, double b)
{
    fjcost f = {0.0, 0.0, 0.0};
    const double da = a - from, db = b - from;
    for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
        const fjrow *const q = &row[m->a_index[k]];
        const double c = m->a_value[k];
        f.at += q->w * fj_viol(q->r, q->lo, q->hi);
        f.a += q->w * fj_viol(q->r + c * da, q->lo, q->hi);
        f.b += q->w * fj_viol(q->r + c * db, q->lo, q->hi);
    }
    return f;
}

static double fj_walk_sorted(const jaos_model *m, const fjcol *col,
                             const fjrow *row, int64_t j, fjbreak *bp)
{
    const double xj = col->x;
    int64_t nb = 0;
    double slope = 0.0;
    for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
        const fjrow *const q = &row[m->a_index[k]];
        const double a = m->a_value[k], c = q->w * fabs(a);
        if (a == 0.0)
            continue;
        if (isfinite(q->hi)) {
            if (a < 0.0)
                slope -= c;
            bp[nb++] = (fjbreak){xj + (q->hi - q->r) / a, c};
        }
        if (isfinite(q->lo)) {
            if (a > 0.0)
                slope -= c;
            bp[nb++] = (fjbreak){xj + (q->lo - q->r) / a, c};
        }
    }
    fjbreak_sort(bp, bp + nb, nb);
    double v = col->lo;
    if (!isfinite(v))
        v = nb > 0 ? bp[0].v : xj;
    for (int64_t t = 0; t < nb && slope < 0.0; t++) {
        if (bp[t].v > v)
            v = bp[t].v;
        slope += bp[t].slope;
    }
    return v;
}

static double fj_walk(const jaos_model *m, const fjcol *col, const fjrow *row,
                      int64_t j, bool whole, fjbreak *bp, int64_t *ops)
{
    const double xj = col->x, l = col->lo, h = col->hi;
    int64_t n = 0, below = 0, above = 0;
    double slope = 0.0, low = 0.0, total = 0.0;
    bool odd = false;
    for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
        const fjrow *const q = &row[m->a_index[k]];
        const double a = m->a_value[k], c = q->w * fabs(a);
        if (a == 0.0)
            continue;
        const double end[2] = {q->hi, q->lo};
        for (int s = 0; s < 2; s++) {
            if (!isfinite(end[s]))
                continue;
            if ((a < 0.0) == (s == 0))
                slope -= c;
            const double t = xj + (end[s] - q->r) / a;
            total += c;
            if (t <= l) {
                low += c;
                below++;
            } else if (t >= h) {
                above++;
            } else {
                bp[n++] = (fjbreak){t, c};
                odd = odd || isnan(t);
            }
        }
    }
    const int64_t nb = n + below + above;
    *ops += 2 * nb + 1;
    if (odd)
        return fj_walk_sorted(m, col, row, j, bp);
    double v = l;
    if (!isfinite(l) && below == 0) {
        v = above > 0 ? h : xj;
        for (int64_t t = 0; t < n; t++)
            if (t == 0 || bp[t].v < v)
                v = bp[t].v;
    }
    if (!(slope < 0.0))
        return v;
    const double err = below < 2 || (whole && total < 0x1p53)
                           ? -1.0
                           : (double)nb * total * MIP_FJ_SUM_ERROR;
    slope += low;
    if (!(fabs(slope) > err))
        return fj_walk_sorted(m, col, row, j, bp);
    if (slope < 0.0)
        fjbreak_sort(bp, bp + n, n);
    for (int64_t t = 0; t < n && slope < 0.0; t++) {
        if (bp[t].v > v)
            v = bp[t].v;
        slope += bp[t].slope;
        if (!(fabs(slope) > err))
            return fj_walk_sorted(m, col, row, j, bp);
    }
    return slope < 0.0 && above > 0 ? h : v;
}

static double fj_jump(const jaos_model *m, const fjcol *col, const fjrow *row,
                      int64_t j, bool whole, fjbreak *bp, double *score,
                      int64_t *ops)
{
    const double xj = col->x, lo = col->lo, hi = col->hi;
    double v = fj_walk(m, col, row, j, whole, bp, ops);
    if (v < lo)
        v = lo;
    if (v > hi)
        v = hi;
    fjcost c = {0.0, 0.0, 0.0};
    if (m->col_integer[j]) {
        const double a = floor(v), b = ceil(v);
        c = fj_cost(m, row, j, xj, a, b);
        const double ca = a >= lo ? c.a : INFINITY;
        const double cb = b <= hi ? c.b : INFINITY;
        if (ca <= cb) {
            v = a;
        } else {
            v = b;
            c.a = c.b;
        }
        *ops += 2 * (m->a_start[j + 1] - m->a_start[j]);
    }
    if (!isfinite(v) || v == xj) {
        *score = 0.0;
        return xj;
    }
    if (!m->col_integer[j])
        c = fj_cost(m, row, j, xj, v, v);
    *score = c.at - c.a;
    *ops += 2 * (m->a_start[j + 1] - m->a_start[j]);
    return v;
}

static bool fj_stands(const jaos_model *m, const fjrow *row, int64_t j,
                      int64_t at)
{
    for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
        if (row[m->a_index[k]].changed >= at)
            return false;
    return true;
}

static int fj_for_point(const jaos_model *m, const jaos_model *lp,
                        const double *ilo, const double *ihi, const double *xs,
                        int64_t limit, double *out, int64_t *work,
                        int64_t *solves_done)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double tol = jm_primal_tolerance(m);
    int64_t maxdeg = 1;
    for (int64_t j = 0; j < nc; j++)
        if (m->a_start[j + 1] - m->a_start[j] > maxdeg)
            maxdeg = m->a_start[j + 1] - m->a_start[j];
    double *x = jm_alloc_array(nc > 0 ? nc : 1, sizeof *x);
    fjrow *row = jm_calloc_array(nr > 0 ? nr : 1, sizeof *row);
    fjcol *col = jm_calloc_array(nc > 0 ? nc : 1, sizeof *col);
    int64_t *vio = jm_alloc_array(nr > 0 ? nr : 1, sizeof *vio);
    int64_t *pos = jm_alloc_array(nr > 0 ? nr : 1, sizeof *pos);
    fjbreak *bp = jm_alloc_array(4 * maxdeg + 4, sizeof *bp);
    bool *whole = jm_alloc_array(nc > 0 ? nc : 1, sizeof *whole);
    int rc = -1;
    if (x == nullptr || row == nullptr || col == nullptr || vio == nullptr ||
        pos == nullptr || bp == nullptr || whole == nullptr)
        goto out;
    rc = 0;
    if (jm_model_ensure_rowwise((jaos_model *)m) != JAOS_OK)
        goto out;
    for (int64_t j = 0; j < nc; j++) {
        double v = xs != nullptr ? (m->col_integer[j] ? jm_round(xs[j]) : xs[j])
                                 : 0.0;
        if (v < ilo[j])
            v = ilo[j];
        if (v > ihi[j])
            v = ihi[j];
        if (!isfinite(v))
            v = 0.0;
        col[j].x = v;
        col[j].lo = ilo[j];
        col[j].hi = ihi[j];
        if (ilo[j] == ihi[j])
            col[j].seen = INT64_MAX;
        whole[j] = true;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            row[m->a_index[k]].r += m->a_value[k] * v;
            whole[j] = whole[j] && floor(m->a_value[k]) == m->a_value[k];
        }
    }
    int64_t nv = 0;
    for (int64_t i = 0; i < nr; i++) {
        fjrow *const q = &row[i];
        q->lo = m->row_lower[i];
        q->hi = m->row_upper[i];
        q->w = 1.0;
        q->slack = INFINITY;
        pos[i] = -1;
        if (m->row_ind_col == nullptr || m->row_ind_col[i] < 0)
            q->slack = tol * (1.0 + fmax(isfinite(q->lo) ? fabs(q->lo) : 0.0,
                                         isfinite(q->hi) ? fabs(q->hi) : 0.0));
        if (fj_viol(q->r, q->lo, q->hi) > q->slack) {
            pos[i] = nv;
            vio[nv++] = i;
        }
    }
    int64_t ops = m->num_nz + nc + nr;
    int64_t budget_ops = MIP_FJ_WORK * (m->num_nz + nc + nr);
    if (limit < budget_ops)
        budget_ops = limit;
    uint64_t rng = 0x9E3779B97F4A7C15u;
    int64_t bumped = 0;
    int64_t stamp = 0;
    while (nv > 0 && ops < budget_ops && !budget_gone(m, *work + ops)) {
        stamp++;
        int64_t bj = -1;
        double bv = 0.0, bs = 0.0;
        for (int64_t s = 0; s < MIP_FJ_SAMPLE && s < nv; s++) {
            rng ^= rng << 13;
            rng ^= rng >> 7;
            rng ^= rng << 17;
            const int64_t i = vio[(int64_t)(rng % (uint64_t)nv)];
            const int64_t end = m->ar_start[i + 1];
            for (int64_t p = m->ar_start[i]; p < end; p++) {
                if (p + MIP_FJ_AHEAD < end) {
                    const int64_t far = m->ar_index[p + MIP_FJ_AHEAD];
                    const int64_t near = m->ar_index[p + MIP_FJ_AHEAD / 2];
                    __builtin_prefetch(&col[far]);
                    __builtin_prefetch(&m->a_start[far]);
                    __builtin_prefetch(&m->a_index[m->a_start[near]]);
                    __builtin_prefetch(&m->a_value[m->a_start[near]]);
                }
                const int64_t j = m->ar_index[p];
                fjcol *const q = &col[j];
                if (q->seen >= stamp)
                    continue;
                q->seen = stamp;
                if (q->at <= bumped || !fj_stands(m, row, j, q->at)) {
                    q->ops = 0;
                    q->v = fj_jump(m, q, row, j, whole[j], bp, &q->score,
                                   &q->ops);
                    q->at = stamp;
                }
                ops += q->ops;
                const double v = q->v, sc = q->score;
                if (sc > bs + 1e-12 * (1.0 + bs) ||
                    (sc > 0.0 && sc == bs && j < bj)) {
                    bs = sc;
                    bj = j;
                    bv = v;
                }
            }
        }
        if (bj < 0) {
            for (int64_t t = 0; t < nv; t++)
                row[vio[t]].w += 1.0;
            bumped = stamp;
            ops += nv;
            continue;
        }
        const double d = bv - col[bj].x;
        col[bj].x = bv;
        for (int64_t k = m->a_start[bj]; k < m->a_start[bj + 1]; k++) {
            const int64_t i = m->a_index[k];
            fjrow *const q = &row[i];
            q->r += m->a_value[k] * d;
            q->changed = stamp;
            const bool bad = fj_viol(q->r, q->lo, q->hi) > q->slack;
            if (bad && pos[i] < 0) {
                pos[i] = nv;
                vio[nv++] = i;
            } else if (!bad && pos[i] >= 0) {
                const int64_t last = vio[--nv];
                vio[pos[i]] = last;
                pos[last] = pos[i];
                pos[i] = -1;
            }
        }
        ops += m->a_start[bj + 1] - m->a_start[bj];
    }
    *work += ops;
    if (nv > 0)
        goto out;
    for (int64_t j = 0; j < nc; j++)
        x[j] = col[j].x;
    {
        jaos_model *hv = nullptr;
        if (jaos_model_copy(lp, &hv) != JAOS_OK) {
            rc = -1;
            goto out;
        }
        rc = fix_and_solve(m, hv, x, out, work, solves_done);
        jaos_model_free(hv);
    }
out:
    free(x); free(row); free(col); free(vio); free(pos); free(bp);
    free(whole);
    return rc;
}

typedef struct {
    int64_t a, b, j;
} swcell;

static int swcell_cmp(const void *p, const void *q)
{
    const swcell *s = p, *t = q;
    if (s->a != t->a)
        return s->a < t->a ? -1 : 1;
    if (s->b != t->b)
        return s->b < t->b ? -1 : 1;
    return (s->j > t->j) - (s->j < t->j);
}

static int64_t swcell_find(const swcell *c, int64_t n, int64_t a, int64_t b)
{
    if (a > b) {
        const int64_t t = a;
        a = b;
        b = t;
    }
    int64_t lo = 0, hi = n;
    while (lo < hi) {
        const int64_t mid = lo + (hi - lo) / 2;
        if (c[mid].a < a || (c[mid].a == a && c[mid].b < b))
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < n && c[lo].a == a && c[lo].b == b ? c[lo].j : -1;
}

typedef struct {
    int64_t nc, nr, ncell;
    bool *part;
    int64_t *ra, *rb;
    bool *free_cell;
    swcell *cells;
    int64_t *pstart, *pcell;
    double *x, *r, *dr, *cand, *best;
    int64_t *mark, *touched, *act, *order;
    bool *covered;
} swstate;

static void sw_free(swstate *w)
{
    free(w->part); free(w->ra); free(w->rb); free(w->free_cell);
    free(w->cells); free(w->pstart); free(w->pcell); free(w->x); free(w->r);
    free(w->dr); free(w->cand); free(w->best); free(w->mark);
    free(w->touched); free(w->act); free(w->order); free(w->covered);
}

static bool sw_shape(const jaos_model *m, const double *ilo, const double *ihi,
                     swstate *w, int64_t *ops)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    if (m->row_ind_col != nullptr)
        for (int64_t i = 0; i < nr; i++)
            if (m->row_ind_col[i] >= 0)
                return false;
    for (int64_t i = 0; i < nr; i++) {
        *ops += m->ar_start[i + 1] - m->ar_start[i] + 1;
        if (m->row_lower[i] != 1.0 || m->row_upper[i] != 1.0)
            continue;
        bool ok = m->ar_start[i + 1] > m->ar_start[i];
        for (int64_t p = m->ar_start[i]; ok && p < m->ar_start[i + 1]; p++) {
            const int64_t j = m->ar_index[p];
            ok = m->ar_value[p] == 1.0 && m->col_integer[j] && ilo[j] >= 0.0 &&
                 ihi[j] <= 1.0;
        }
        w->part[i] = ok;
    }
    int64_t ncell = 0, nother = 0;
    for (int64_t j = 0; j < nc; j++) {
        w->ra[j] = w->rb[j] = -1;
        *ops += m->a_start[j + 1] - m->a_start[j] + 1;
        if (ilo[j] == ihi[j])
            continue;
        if (!m->col_integer[j] || !isfinite(ilo[j]))
            return false;
        if (ilo[j] != 0.0 || ihi[j] != 1.0) {
            nother++;
            continue;
        }
        int64_t k = 0;
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++) {
            const int64_t i = m->a_index[q];
            if (!w->part[i])
                continue;
            if (k == 0)
                w->ra[j] = i;
            else
                w->rb[j] = i;
            k++;
        }
        if (k != 2) {
            w->ra[j] = w->rb[j] = -1;
            nother++;
            continue;
        }
        if (w->ra[j] > w->rb[j]) {
            const int64_t t = w->ra[j];
            w->ra[j] = w->rb[j];
            w->rb[j] = t;
        }
        w->cells[ncell++] = (swcell){ w->ra[j], w->rb[j], j };
    }
    if (ncell < 4 || nother > ncell)
        return false;
    for (int64_t j = 0; j < nc; j++) {
        if (ilo[j] != ihi[j] || ilo[j] == 0.0)
            continue;
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
            if (w->part[m->a_index[q]])
                w->covered[m->a_index[q]] = true;
    }
    int64_t nfree = 0;
    for (int64_t c = 0; c < ncell; c++) {
        const int64_t j = w->cells[c].j;
        w->free_cell[j] = !w->covered[w->ra[j]] && !w->covered[w->rb[j]];
        if (w->free_cell[j])
            w->cells[nfree++] = w->cells[c];
    }
    ncell = nfree;
    if (ncell < 4)
        return false;
    qsort(w->cells, (size_t)ncell, sizeof *w->cells, swcell_cmp);
    *ops += ncell;
    for (int64_t c = 0; c < ncell; c++) {
        w->pstart[w->cells[c].a + 1]++;
        w->pstart[w->cells[c].b + 1]++;
    }
    for (int64_t i = 0; i < nr; i++)
        w->pstart[i + 1] += w->pstart[i];
    int64_t *fill = w->touched;
    for (int64_t i = 0; i < nr; i++)
        fill[i] = w->pstart[i];
    for (int64_t c = 0; c < ncell; c++) {
        w->pcell[fill[w->cells[c].a]++] = w->cells[c].j;
        w->pcell[fill[w->cells[c].b]++] = w->cells[c].j;
    }
    w->ncell = ncell;
    return true;
}

static bool sw_start(const jaos_model *m, const double *ilo, swstate *w,
                     const bool *pre, uint64_t *rng, int64_t *ops)
{
    const int64_t nc = w->nc, nr = w->nr;
    for (int64_t i = 0; i < nr; i++) {
        w->r[i] = 0.0;
        w->covered[i] = pre[i];
    }
    for (int64_t j = 0; j < nc; j++) {
        w->x[j] = w->free_cell[j] ? 0.0 : ilo[j];
        if (w->x[j] != 0.0)
            for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
                w->r[m->a_index[q]] += m->a_value[q] * w->x[j];
    }
    *ops += m->num_nz + nc + nr;
    int64_t np = 0;
    for (int64_t i = 0; i < nr; i++)
        if (w->part[i] && !w->covered[i])
            w->order[np++] = i;
    for (int64_t t = np - 1; t > 0; t--) {
        const int64_t s = (int64_t)(sw_next(rng) % (uint64_t)(t + 1));
        const int64_t v = w->order[t];
        w->order[t] = w->order[s];
        w->order[s] = v;
    }
    for (int64_t t = 0; t < np; t++) {
        const int64_t i = w->order[t];
        if (w->covered[i])
            continue;
        int64_t n = 0;
        for (int64_t p = w->pstart[i]; p < w->pstart[i + 1]; p++) {
            const int64_t j = w->pcell[p];
            const int64_t o = w->ra[j] == i ? w->rb[j] : w->ra[j];
            if (!w->covered[o])
                w->act[n++] = j;
        }
        *ops += w->pstart[i + 1] - w->pstart[i] + 1;
        if (n == 0)
            return false;
        const int64_t j = w->act[sw_next(rng) % (uint64_t)n];
        w->x[j] = 1.0;
        w->covered[w->ra[j]] = w->covered[w->rb[j]] = true;
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
            w->r[m->a_index[q]] += m->a_value[q];
    }
    return true;
}

static double sw_violation(const jaos_model *m, const swstate *w, double z,
                           bool cut, double zcut)
{
    double v = 0.0;
    for (int64_t i = 0; i < w->nr; i++)
        if (!w->part[i])
            v += fj_viol(w->r[i], m->row_lower[i], m->row_upper[i]);
    if (cut && z > zcut)
        v += z - zcut;
    return v;
}

static bool sw_feasible(const jaos_model *m, const swstate *w, double tol)
{
    for (int64_t i = 0; i < w->nr; i++) {
        if (w->part[i])
            continue;
        const double lo = m->row_lower[i], hi = m->row_upper[i];
        const double sc = tol * (1.0 + fmax(fabs(lo) < INFINITY ? fabs(lo) : 0.0,
                                            fabs(hi) < INFINITY ? fabs(hi) : 0.0));
        if (fj_viol(w->r[i], lo, hi) > sc)
            return false;
    }
    return true;
}

static double sw_delta(const jaos_model *m, swstate *w, const int64_t mv[4],
                       int64_t *stamp, int64_t *ops)
{
    (*stamp)++;
    int64_t nt = 0;
    for (int t = 0; t < 4; t++) {
        const int64_t j = mv[t];
        const double s = t < 2 ? 1.0 : -1.0;
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++) {
            const int64_t i = m->a_index[q];
            if (w->part[i])
                continue;
            if (w->mark[i] != *stamp) {
                w->mark[i] = *stamp;
                w->dr[i] = 0.0;
                w->touched[nt++] = i;
            }
            w->dr[i] += s * m->a_value[q];
        }
        *ops += m->a_start[j + 1] - m->a_start[j];
    }
    double dv = 0.0;
    for (int64_t t = 0; t < nt; t++) {
        const int64_t i = w->touched[t];
        const double lo = m->row_lower[i], hi = m->row_upper[i];
        dv += fj_viol(w->r[i] + w->dr[i], lo, hi) - fj_viol(w->r[i], lo, hi);
    }
    return dv;
}

static int swap_for_point(const jaos_model *m, const jaos_model *lp,
                          const double *ilo, const double *ihi, double floor_z,
                          int64_t limit, double *out, int64_t *work,
                          int64_t *solves_done)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    if (nc == 0 || nr == 0 || jm_model_ensure_rowwise((jaos_model *)m) != JAOS_OK)
        return 0;
    const double tol = jm_primal_tolerance(m);
    const double sg = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    swstate w = { .nc = nc, .nr = nr };
    w.part = jm_calloc_array(nr, sizeof *w.part);
    w.ra = jm_alloc_array(nc, sizeof *w.ra);
    w.rb = jm_alloc_array(nc, sizeof *w.rb);
    w.free_cell = jm_calloc_array(nc, sizeof *w.free_cell);
    w.cells = jm_alloc_array(nc, sizeof *w.cells);
    w.pstart = jm_calloc_array(nr + 1, sizeof *w.pstart);
    w.pcell = jm_alloc_array(2 * nc, sizeof *w.pcell);
    w.x = jm_alloc_array(nc, sizeof *w.x);
    w.r = jm_alloc_array(nr, sizeof *w.r);
    w.dr = jm_alloc_array(nr, sizeof *w.dr);
    w.cand = jm_alloc_array(nc, sizeof *w.cand);
    w.best = jm_alloc_array(nc, sizeof *w.best);
    w.mark = jm_calloc_array(nr, sizeof *w.mark);
    w.touched = jm_alloc_array(nr > nc ? nr : nc, sizeof *w.touched);
    w.act = jm_alloc_array(nc, sizeof *w.act);
    w.order = jm_alloc_array(nr, sizeof *w.order);
    w.covered = jm_calloc_array(nr, sizeof *w.covered);
    bool *pre = jm_calloc_array(nr, sizeof *pre);
    int rc = -1;
    int64_t ops = 0;
    if (!w.part || !w.ra || !w.rb || !w.free_cell || !w.cells || !w.pstart ||
        !w.pcell || !w.x || !w.r || !w.dr || !w.cand || !w.best || !w.mark ||
        !w.touched || !w.act || !w.order || !w.covered || !pre)
        goto out;
    rc = 0;
    if (!sw_shape(m, ilo, ihi, &w, &ops))
        goto out;
    for (int64_t i = 0; i < nr; i++)
        pre[i] = w.covered[i];
    bool integral = true;
    for (int64_t c = 0; c < w.ncell; c++) {
        const double cj = sg * m->col_cost[w.cells[c].j];
        if (!isfinite(cj) || cj != floor(cj))
            integral = false;
    }
    int64_t budget_ops = MIP_SWAP_WORK * (m->num_nz + nc + nr);
    if (limit > 0 && limit < budget_ops)
        budget_ops = limit;
    uint64_t rng = 0x9E3779B97F4A7C15u;
    int64_t stamp = 0;
    bool have = false, cut = false;
    double zbest = INFINITY, zcut = INFINITY;
    while (ops < budget_ops && !budget_gone(m, *work + ops)) {
        if (!sw_start(m, ilo, &w, pre, &rng, &ops))
            continue;
        double z = sg * m->obj_offset;
        for (int64_t j = 0; j < nc; j++)
            z += sg * m->col_cost[j] * w.x[j];
        double v = sw_violation(m, &w, z, cut, zcut);
        ops += nr;
        while (ops < budget_ops && v > 0.0) {
            int64_t na = 0;
            for (int64_t c = 0; c < w.ncell; c++)
                if (w.x[w.cells[c].j] == 1.0)
                    w.act[na++] = w.cells[c].j;
            double bd = -1e-9 * (1.0 + v);
            int64_t bm[4] = { -1, -1, -1, -1 };
            double bz = 0.0;
            for (int64_t p = 0; p < na && ops < budget_ops; p++) {
                for (int64_t q = p + 1; q < na; q++) {
                    const int64_t j = w.act[p], k = w.act[q];
                    const int64_t a = w.ra[j], b = w.rb[j];
                    const int64_t c = w.ra[k], d = w.rb[k];
                    if (a == c || a == d || b == c || b == d)
                        continue;
                    for (int pair = 0; pair < 2; pair++) {
                        const int64_t u = swcell_find(w.cells, w.ncell, a,
                                                      pair == 0 ? c : d);
                        const int64_t s = swcell_find(w.cells, w.ncell, b,
                                                      pair == 0 ? d : c);
                        ops += 2;
                        if (u < 0 || s < 0)
                            continue;
                        const int64_t mv[4] = { u, s, j, k };
                        double dv = sw_delta(m, &w, mv, &stamp, &ops);
                        const double dz = sg * (m->col_cost[u] + m->col_cost[s] -
                                                m->col_cost[j] - m->col_cost[k]);
                        if (cut)
                            dv += fmax(0.0, z + dz - zcut) - fmax(0.0, z - zcut);
                        if (dv < bd) {
                            bd = dv;
                            bz = dz;
                            for (int t = 0; t < 4; t++)
                                bm[t] = mv[t];
                        }
                    }
                }
            }
            if (bm[0] < 0)
                break;
            for (int t = 0; t < 4; t++) {
                const int64_t j = bm[t];
                const double s = t < 2 ? 1.0 : -1.0;
                w.x[j] += s;
                for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
                    w.r[m->a_index[q]] += s * m->a_value[q];
                ops += m->a_start[j + 1] - m->a_start[j];
            }
            z += bz;
            v = sw_violation(m, &w, z, cut, zcut);
            ops += nr;
        }
        if (!sw_feasible(m, &w, tol) || (cut && z > zcut + 1e-9 * (1.0 + fabs(zcut))))
            continue;
        jaos_model *hv = nullptr;
        if (jaos_model_copy(lp, &hv) != JAOS_OK) {
            rc = -1;
            goto out;
        }
        const int got = fix_and_solve(m, hv, w.x, w.cand, work, solves_done);
        jaos_model_free(hv);
        if (got != 1)
            continue;
        if (!have || z < zbest) {
            memcpy(w.best, w.cand, (size_t)nc * sizeof *w.best);
            zbest = z;
            have = true;
        }
        if (!integral || zbest - 1.0 < floor_z - 1e-9 * (1.0 + fabs(floor_z)))
            break;
        cut = true;
        zcut = zbest - 1.0;
    }
    if (have) {
        memcpy(out, w.best, (size_t)nc * sizeof *out);
        rc = 1;
    }
out:
    *work += ops;
    sw_free(&w);
    free(pre);
    return rc;
}

typedef struct {
    double rate, cap;
    int64_t j;
} anseg;

static int anseg_cmp(const void *p, const void *q)
{
    const anseg *s = p, *t = q;
    if (s->rate != t->rate)
        return s->rate < t->rate ? -1 : 1;
    return (s->j > t->j) - (s->j < t->j);
}

typedef struct {
    int64_t j, n;
    const int64_t *rows;
} ansig;

static int ansig_cmp(const void *p, const void *q)
{
    const ansig *s = p, *t = q;
    const int64_t n = s->n < t->n ? s->n : t->n;
    for (int64_t k = 0; k < n; k++)
        if (s->rows[k] != t->rows[k])
            return s->rows[k] < t->rows[k] ? -1 : 1;
    if (s->n != t->n)
        return s->n < t->n ? -1 : 1;
    return (s->j > t->j) - (s->j < t->j);
}

static int an_i64_cmp(const void *p, const void *q)
{
    const int64_t a = *(const int64_t *)p, b = *(const int64_t *)q;
    return (a > b) - (a < b);
}

static int an_dbl_cmp(const void *p, const void *q)
{
    const double a = *(const double *)p, b = *(const double *)q;
    return (a > b) - (a < b);
}

typedef struct {
    int64_t nc, nr, nopt, nlive, stamp, nviol;
    bool *part, *free_row, *covered;
    int64_t *prow, *slot, *pstart, *pcol, *live, *choice, *best, *order;
    int64_t *ustart, *dstart, *cur, *mark, *touched, *sig;
    swcell *opt;
    ansig *sigs;
    anseg *up, *dn;
    double *act, *rc, *rv, *anchor, *base, *vtol, *dr, *nrc, *nrv, *smp, *x;
    double z;
} anstate;

static void an_free(anstate *w)
{
    free(w->part); free(w->free_row); free(w->covered); free(w->prow);
    free(w->slot); free(w->pstart); free(w->pcol); free(w->live);
    free(w->choice); free(w->best); free(w->order); free(w->ustart);
    free(w->dstart); free(w->cur); free(w->mark); free(w->touched);
    free(w->sig); free(w->opt); free(w->sigs); free(w->up); free(w->dn);
    free(w->act); free(w->rc); free(w->rv); free(w->anchor); free(w->base);
    free(w->vtol); free(w->dr); free(w->nrc); free(w->nrv); free(w->smp);
    free(w->x);
}

static int64_t an_find(const swcell *c, int64_t n, int64_t a, int64_t b)
{
    int64_t lo = 0, hi = n;
    while (lo < hi) {
        const int64_t mid = lo + (hi - lo) / 2;
        if (c[mid].a < a || (c[mid].a == a && c[mid].b < b))
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < n && c[lo].a == a && c[lo].b == b ? c[lo].j : -1;
}

static bool an_slack(const jaos_model *m, const double *ilo, const double *ihi,
                     int64_t j, double sg, double *r, double *lo, double *hi,
                     bool *free_row)
{
    const double a = m->a_value[m->a_start[j]];
    if (a == 0.0)
        return false;
    *r = sg * m->col_cost[j] / a;
    *lo = a > 0.0 ? a * ilo[j] : a * ihi[j];
    *hi = a > 0.0 ? a * ihi[j] : a * ilo[j];
    *free_row = !isfinite(*lo) && !isfinite(*hi);
    if (*free_row)
        return *r == 0.0;
    if (*r > 0.0 || (*r == 0.0 && isfinite(*lo)))
        return isfinite(*lo);
    return isfinite(*hi);
}

static bool an_shape(const jaos_model *m, const double *ilo, const double *ihi,
                     bool linked, anstate *w, int64_t *ops)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double sg = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    const double tol = jm_primal_tolerance(m);
    if (m->num_sos > 0)
        return false;
    if (m->row_ind_col != nullptr)
        for (int64_t i = 0; i < nr; i++)
            if (m->row_ind_col[i] >= 0)
                return false;
    for (int64_t i = 0; i < nr; i++) {
        *ops += m->ar_start[i + 1] - m->ar_start[i] + 1;
        const double lo = m->row_lower[i], hi = m->row_upper[i];
        w->vtol[i] = tol * (1.0 + fmax(isfinite(lo) ? fabs(lo) : 0.0,
                                       isfinite(hi) ? fabs(hi) : 0.0));
        if (lo != 1.0 || hi != 1.0)
            continue;
        bool ok = m->ar_start[i + 1] > m->ar_start[i];
        for (int64_t p = m->ar_start[i]; ok && p < m->ar_start[i + 1]; p++) {
            const int64_t j = m->ar_index[p];
            ok = m->ar_value[p] == 1.0 && m->col_integer[j] && ilo[j] >= 0.0 &&
                 ihi[j] <= 1.0;
        }
        w->part[i] = ok;
    }
    int64_t nitem = 0, nlink = 0;
    for (int64_t j = 0; j < nc; j++) {
        const int64_t len = m->a_start[j + 1] - m->a_start[j];
        *ops += len + 1;
        w->prow[j] = -1;
        if (semi_live(m, j))
            return false;
        if (ilo[j] == ihi[j]) {
            if (!isfinite(ilo[j]))
                return false;
            for (int64_t q = m->a_start[j]; q < m->a_start[j + 1] && ilo[j] != 0.0;
                 q++) {
                const int64_t i = m->a_index[q];
                w->act[i] += m->a_value[q] * ilo[j];
                if (w->part[i])
                    w->covered[i] = true;
            }
            continue;
        }
        if (m->col_integer[j]) {
            int64_t k = 0;
            for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
                if (w->part[m->a_index[q]]) {
                    w->prow[j] = m->a_index[q];
                    k++;
                }
            if (linked && k == 0 && ihi[j] - ilo[j] > 1.0) {
                nlink++;
                continue;
            }
            if (k != 1 || ilo[j] != 0.0 || ihi[j] != 1.0)
                return false;
            nitem++;
            continue;
        }
        if (linked) {
            nlink += len > 1;
            continue;
        }
        if (len > 1)
            return false;
        if (len == 0) {
            const double c = sg * m->col_cost[j];
            if ((c > 0.0 && !isfinite(ilo[j])) || (c < 0.0 && !isfinite(ihi[j])))
                return false;
            continue;
        }
        double r, lo, hi;
        bool fr;
        if (!an_slack(m, ilo, ihi, j, sg, &r, &lo, &hi, &fr))
            return false;
        const int64_t i = m->a_index[m->a_start[j]];
        if (fr)
            w->free_row[i] = true;
        else if (r > 0.0 || (r == 0.0 && isfinite(lo)))
            w->ustart[i + 1]++;
        else
            w->dstart[i + 1]++;
    }
    if (nitem < 4 || (linked && nlink == 0))
        return false;
    for (int64_t i = 0; i < nr; i++) {
        w->ustart[i + 1] += w->ustart[i];
        w->dstart[i + 1] += w->dstart[i];
    }
    for (int64_t i = 0; i < nr; i++)
        w->cur[i] = w->ustart[i];
    for (int64_t j = 0; !linked && j < nc; j++) {
        if (m->col_integer[j] || ilo[j] == ihi[j] ||
            m->a_start[j + 1] - m->a_start[j] != 1)
            continue;
        double r, lo, hi;
        bool fr;
        an_slack(m, ilo, ihi, j, sg, &r, &lo, &hi, &fr);
        const int64_t i = m->a_index[m->a_start[j]];
        if (fr)
            continue;
        if (r > 0.0 || (r == 0.0 && isfinite(lo))) {
            w->anchor[i] += lo;
            w->base[i] += r * lo;
            w->up[w->cur[i]++] = (anseg){ r, hi - lo, j };
        }
    }
    for (int64_t i = 0; i < nr; i++)
        w->cur[i] = w->dstart[i];
    for (int64_t j = 0; !linked && j < nc; j++) {
        if (m->col_integer[j] || ilo[j] == ihi[j] ||
            m->a_start[j + 1] - m->a_start[j] != 1)
            continue;
        double r, lo, hi;
        bool fr;
        an_slack(m, ilo, ihi, j, sg, &r, &lo, &hi, &fr);
        const int64_t i = m->a_index[m->a_start[j]];
        if (fr || r > 0.0 || (r == 0.0 && isfinite(lo)))
            continue;
        w->anchor[i] += hi;
        w->base[i] += r * hi;
        w->dn[w->cur[i]++] = (anseg){ -r, hi - lo, j };
    }
    for (int64_t i = 0; i < nr; i++) {
        const int64_t nu = w->ustart[i + 1] - w->ustart[i];
        const int64_t nd = w->dstart[i + 1] - w->dstart[i];
        if (nu > 1)
            qsort(w->up + w->ustart[i], (size_t)nu, sizeof *w->up, anseg_cmp);
        if (nd > 1)
            qsort(w->dn + w->dstart[i], (size_t)nd, sizeof *w->dn, anseg_cmp);
        *ops += nu + nd;
    }
    for (int64_t j = 0; j < nc; j++)
        if (w->prow[j] >= 0 && !w->covered[w->prow[j]])
            w->pstart[w->prow[j] + 1]++;
    for (int64_t i = 0; i < nr; i++) {
        if (w->part[i] && !w->covered[i]) {
            if (w->pstart[i + 1] == 0)
                return false;
            w->live[w->nlive++] = i;
        }
        w->pstart[i + 1] += w->pstart[i];
    }
    if (w->nlive < 2)
        return false;
    for (int64_t i = 0; i < nr; i++)
        w->cur[i] = w->pstart[i];
    int64_t ns = 0, nsig = 0;
    for (int64_t j = 0; j < nc; j++) {
        if (w->prow[j] < 0 || w->covered[w->prow[j]])
            continue;
        w->pcol[w->cur[w->prow[j]]++] = j;
        int64_t *rows = w->sig + nsig;
        int64_t n = 0;
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
            if (!w->part[m->a_index[q]])
                rows[n++] = m->a_index[q];
        if (n > 1)
            qsort(rows, (size_t)n, sizeof *rows, an_i64_cmp);
        w->sigs[ns++] = (ansig){ j, n, rows };
        nsig += n;
        *ops += n + 1;
    }
    qsort(w->sigs, (size_t)ns, sizeof *w->sigs, ansig_cmp);
    int64_t id = -1;
    for (int64_t s = 0; s < ns; s++) {
        if (s == 0 || w->sigs[s].n != w->sigs[s - 1].n ||
            memcmp(w->sigs[s].rows, w->sigs[s - 1].rows,
                   (size_t)w->sigs[s].n * sizeof *w->sigs[s].rows) != 0)
            id++;
        w->slot[w->sigs[s].j] = id;
        w->opt[s] = (swcell){ w->prow[w->sigs[s].j], id, w->sigs[s].j };
    }
    qsort(w->opt, (size_t)ns, sizeof *w->opt, swcell_cmp);
    w->nopt = ns;
    *ops += 2 * ns + nsig;
    return true;
}

static double an_row(const jaos_model *m, const anstate *w, int64_t i,
                     double a, double *v)
{
    *v = 0.0;
    if (w->free_row[i])
        return 0.0;
    const double s = w->anchor[i];
    const double lo = m->row_lower[i] - a, hi = m->row_upper[i] - a;
    double cost = w->base[i], need;
    const anseg *g;
    int64_t n;
    if (s < lo) {
        need = lo - s;
        g = w->up + w->ustart[i];
        n = w->ustart[i + 1] - w->ustart[i];
    } else if (s > hi) {
        need = s - hi;
        g = w->dn + w->dstart[i];
        n = w->dstart[i + 1] - w->dstart[i];
    } else {
        return cost;
    }
    for (int64_t k = 0; k < n && need > 0.0; k++) {
        const double t = fmin(need, g[k].cap);
        cost += g[k].rate * t;
        need -= t;
    }
    if (need > w->vtol[i])
        *v = need;
    return cost;
}

static void an_eval(const jaos_model *m, anstate *w, const int64_t *out,
                    const int64_t *in, int nm, double *dz, double *dv,
                    int64_t *nt_out, int64_t *ops)
{
    const double sg = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    w->stamp++;
    int64_t nt = 0;
    double z = 0.0, v = 0.0;
    for (int t = 0; t < 2 * nm; t++) {
        const int64_t j = t < nm ? in[t] : out[t - nm];
        if (j < 0)
            continue;
        const double s = t < nm ? 1.0 : -1.0;
        z += s * sg * m->col_cost[j];
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++) {
            const int64_t i = m->a_index[q];
            if (w->part[i])
                continue;
            if (w->mark[i] != w->stamp) {
                w->mark[i] = w->stamp;
                w->dr[i] = 0.0;
                w->touched[nt++] = i;
            }
            w->dr[i] += s * m->a_value[q];
        }
        *ops += m->a_start[j + 1] - m->a_start[j] + 1;
    }
    for (int64_t t = 0; t < nt; t++) {
        const int64_t i = w->touched[t];
        w->nrc[i] = an_row(m, w, i, w->act[i] + w->dr[i], &w->nrv[i]);
        z += w->nrc[i] - w->rc[i];
        v += w->nrv[i] - w->rv[i];
    }
    *ops += 2 * nt;
    *dz = z;
    *dv = v;
    *nt_out = nt;
}

static void an_apply(anstate *w, const int64_t *in, int nm, int64_t nt,
                     double dz)
{
    for (int64_t t = 0; t < nt; t++) {
        const int64_t i = w->touched[t];
        w->nviol += (w->nrv[i] > 0.0) - (w->rv[i] > 0.0);
        w->act[i] += w->dr[i];
        w->rc[i] = w->nrc[i];
        w->rv[i] = w->nrv[i];
    }
    for (int k = 0; k < nm; k++)
        w->choice[w->prow[in[k]]] = in[k];
    w->z += dz;
}

static int an_propose(const anstate *w, uint64_t *rng, int64_t *out,
                      int64_t *in, int64_t *ops)
{
    (*ops)++;
    const uint64_t r = sw_next(rng);
    const int64_t p = w->live[(int64_t)(r % (uint64_t)w->nlive)];
    const int64_t a = w->choice[p];
    if ((r >> 32) & 1u) {
        const int64_t q = w->live[(int64_t)(sw_next(rng) % (uint64_t)w->nlive)];
        const int64_t b = w->choice[q];
        if (q == p || w->slot[a] == w->slot[b])
            return 0;
        const int64_t a2 = an_find(w->opt, w->nopt, p, w->slot[b]);
        const int64_t b2 = an_find(w->opt, w->nopt, q, w->slot[a]);
        *ops += 2;
        if (a2 < 0 || b2 < 0)
            return 0;
        out[0] = a;
        in[0] = a2;
        out[1] = b;
        in[1] = b2;
        return 2;
    }
    const int64_t n = w->pstart[p + 1] - w->pstart[p];
    const int64_t c = w->pcol[w->pstart[p] + (int64_t)(sw_next(rng) % (uint64_t)n)];
    if (c == a)
        return 0;
    out[0] = a;
    in[0] = c;
    return 1;
}

static bool an_alloc(anstate *w, const jaos_model *m)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    *w = (anstate){ .nc = nc, .nr = nr };
    w->part = jm_calloc_array(nr, sizeof *w->part);
    w->free_row = jm_calloc_array(nr, sizeof *w->free_row);
    w->covered = jm_calloc_array(nr, sizeof *w->covered);
    w->prow = jm_alloc_array(nc, sizeof *w->prow);
    w->slot = jm_alloc_array(nc, sizeof *w->slot);
    w->pstart = jm_calloc_array(nr + 1, sizeof *w->pstart);
    w->pcol = jm_alloc_array(nc, sizeof *w->pcol);
    w->live = jm_alloc_array(nr, sizeof *w->live);
    w->choice = jm_alloc_array(nr, sizeof *w->choice);
    w->best = jm_alloc_array(nr, sizeof *w->best);
    w->order = jm_alloc_array(nr, sizeof *w->order);
    w->ustart = jm_calloc_array(nr + 1, sizeof *w->ustart);
    w->dstart = jm_calloc_array(nr + 1, sizeof *w->dstart);
    w->cur = jm_alloc_array(nr, sizeof *w->cur);
    w->mark = jm_calloc_array(nr, sizeof *w->mark);
    w->touched = jm_alloc_array(nr, sizeof *w->touched);
    w->sig = jm_alloc_array(m->num_nz > 0 ? m->num_nz : 1, sizeof *w->sig);
    w->opt = jm_alloc_array(nc, sizeof *w->opt);
    w->sigs = jm_alloc_array(nc, sizeof *w->sigs);
    w->up = jm_alloc_array(nc, sizeof *w->up);
    w->dn = jm_alloc_array(nc, sizeof *w->dn);
    w->act = jm_calloc_array(nr, sizeof *w->act);
    w->rc = jm_calloc_array(nr, sizeof *w->rc);
    w->rv = jm_calloc_array(nr, sizeof *w->rv);
    w->anchor = jm_calloc_array(nr, sizeof *w->anchor);
    w->base = jm_calloc_array(nr, sizeof *w->base);
    w->vtol = jm_alloc_array(nr, sizeof *w->vtol);
    w->dr = jm_alloc_array(nr, sizeof *w->dr);
    w->nrc = jm_alloc_array(nr, sizeof *w->nrc);
    w->nrv = jm_alloc_array(nr, sizeof *w->nrv);
    w->smp = jm_alloc_array(MIP_ANNEAL_SAMPLE, sizeof *w->smp);
    w->x = jm_alloc_array(nc, sizeof *w->x);
    return w->part && w->free_row && w->covered && w->prow && w->slot &&
           w->pstart && w->pcol && w->live && w->choice && w->best &&
           w->order && w->ustart && w->dstart && w->cur && w->mark &&
           w->touched && w->sig && w->opt && w->sigs && w->up && w->dn &&
           w->act && w->rc && w->rv && w->anchor && w->base && w->vtol &&
           w->dr && w->nrc && w->nrv && w->smp && w->x;
}

static int anneal_for_point(const jaos_model *m, const jaos_model *lp,
                            const double *ilo, const double *ihi,
                            const double *start, int64_t limit, double *out,
                            int64_t *work, int64_t *solves_done)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    if (nc == 0 || nr == 0 || jm_model_ensure_rowwise((jaos_model *)m) != JAOS_OK)
        return 0;
    anstate w;
    int rc = -1;
    int64_t ops = 0;
    if (!an_alloc(&w, m))
        goto out;
    rc = 0;
    if (!an_shape(m, ilo, ihi, false, &w, &ops))
        goto out;
    int64_t budget_ops = MIP_ANNEAL_WORK * (m->num_nz + nc + nr);
    if (limit > 0 && limit < budget_ops)
        budget_ops = limit;
    for (int64_t i = 0; i < nr; i++) {
        if (w.part[i])
            continue;
        w.rc[i] = an_row(m, &w, i, w.act[i], &w.rv[i]);
        w.z += w.rc[i];
        w.nviol += w.rv[i] > 0.0;
    }
    ops += nr;
    for (int64_t t = 0; t < w.nlive; t++)
        w.choice[w.live[t]] = -1;
    int64_t placed = 0, mo[2] = { -1, -1 }, mi[2], nt;
    double dz, dv;
    for (int64_t j = 0; start != nullptr && j < nc; j++) {
        const int64_t p = w.prow[j];
        if (p < 0 || w.covered[p] || w.choice[p] >= 0 || start[j] < 0.5)
            continue;
        mi[0] = j;
        an_eval(m, &w, mo, mi, 1, &dz, &dv, &nt, &ops);
        an_apply(&w, mi, 1, nt, dz);
        placed++;
    }
    const bool from_inc = start != nullptr && placed == w.nlive;
    uint64_t rng = 0x9E3779B97F4A7C15u;
    for (int64_t t = 0; t < w.nlive; t++)
        w.order[t] = w.live[t];
    for (int64_t t = w.nlive - 1; t > 0; t--) {
        const int64_t s = (int64_t)(sw_next(&rng) % (uint64_t)(t + 1));
        const int64_t v = w.order[t];
        w.order[t] = w.order[s];
        w.order[s] = v;
    }
    for (int64_t t = 0; t < w.nlive; t++) {
        const int64_t p = w.order[t];
        if (w.choice[p] >= 0)
            continue;
        int64_t bj = -1;
        double bz = 0.0, bv = 0.0;
        for (int64_t k = w.pstart[p]; k < w.pstart[p + 1]; k++) {
            mi[0] = w.pcol[k];
            an_eval(m, &w, mo, mi, 1, &dz, &dv, &nt, &ops);
            if (bj < 0 || dv < bv || (dv == bv && dz < bz)) {
                bj = mi[0];
                bz = dz;
                bv = dv;
            }
        }
        mi[0] = bj;
        an_eval(m, &w, mo, mi, 1, &dz, &dv, &nt, &ops);
        an_apply(&w, mi, 1, nt, dz);
    }
    bool have = w.nviol == 0;
    double zbest = w.z;
    const double zstart = w.z;
    for (int64_t t = 0; have && t < w.nlive; t++)
        w.best[t] = w.choice[w.live[t]];
    int64_t nsmp = 0;
    for (int64_t s = 0; s < MIP_ANNEAL_SAMPLE && ops < budget_ops &&
                        !budget_gone(m, *work + ops); s++) {
        const int nm = an_propose(&w, &rng, mo, mi, &ops);
        if (nm == 0)
            continue;
        an_eval(m, &w, mo, mi, nm, &dz, &dv, &nt, &ops);
        if (dv == 0.0 && dz > 0.0)
            w.smp[nsmp++] = dz;
    }
    qsort(w.smp, (size_t)nsmp, sizeof *w.smp, an_dbl_cmp);
    double lev[MIP_ANNEAL_LEVELS];
    double q = MIP_ANNEAL_COOL;
    for (int k = MIP_ANNEAL_LEVELS; k > 1; k /= 2)
        q = sqrt(q);
    lev[0] = nsmp > 0 ? w.smp[nsmp / 2] : 0.0;
    for (int k = 1; k < MIP_ANNEAL_LEVELS; k++)
        lev[k] = lev[k - 1] * q;
    const int64_t loop0 = ops;
    const int64_t span = budget_ops > ops ? budget_ops - ops : 1;
    while (ops < budget_ops && !budget_gone(m, *work + ops)) {
        int64_t lv = (ops - loop0) * MIP_ANNEAL_LEVELS / span;
        if (lv >= MIP_ANNEAL_LEVELS)
            lv = MIP_ANNEAL_LEVELS - 1;
        const int nm = an_propose(&w, &rng, mo, mi, &ops);
        if (nm == 0)
            continue;
        an_eval(m, &w, mo, mi, nm, &dz, &dv, &nt, &ops);
        if (!(dv < 0.0 || (dv == 0.0 && dz <= lev[lv])))
            continue;
        an_apply(&w, mi, nm, nt, dz);
        if (w.nviol == 0 && (!have || w.z < zbest - 1e-9 * (1.0 + fabs(zbest)))) {
            for (int64_t t = 0; t < w.nlive; t++)
                w.best[t] = w.choice[w.live[t]];
            ops += w.nlive;
            zbest = w.z;
            have = true;
        }
    }
    if (!have || (from_inc && !(zbest < zstart - 1e-9 * (1.0 + fabs(zstart)))))
        goto out;
    for (int64_t j = 0; j < nc; j++)
        w.x[j] = ilo[j] == ihi[j] ? ilo[j] : 0.0;
    for (int64_t t = 0; t < w.nlive; t++)
        w.x[w.best[t]] = 1.0;
    *work += ops;
    ops = 0;
    rc = fixed_for_point(m, lp, w.x, out, work, solves_done);
out:
    *work += ops;
    an_free(&w);
    return rc;
}

typedef struct {
    double est, cv;
    int64_t on, off;
    bool dual;
} bmmove;

static int bmmove_cmp(const void *p, const void *q)
{
    const bmmove *s = p, *t = q;
    if (s->dual != t->dual)
        return s->dual ? -1 : 1;
    if ((s->cv <= 0.0) != (t->cv <= 0.0))
        return s->cv <= 0.0 ? -1 : 1;
    if (s->dual && s->est != t->est)
        return s->est < t->est ? -1 : 1;
    if (s->cv != t->cv)
        return s->cv < t->cv ? -1 : 1;
    if (s->est != t->est)
        return s->est < t->est ? -1 : 1;
    if (s->on != t->on)
        return s->on < t->on ? -1 : 1;
    return (s->off > t->off) - (s->off < t->off);
}

typedef struct {
    int64_t nsw, ngrp, nmv;
    bool *bin, *sw;
    int64_t *grp, *gstart, *gcol, *grow, *swl, *touched;
    double *v, *vb, *x, *xb, *d, *db, *xt, *dt, *buf, *act, *dr, *vtol;
    bmmove *mv;
} bmstate;

static void bm_free(bmstate *w)
{
    free(w->bin); free(w->sw); free(w->grp); free(w->gstart); free(w->gcol);
    free(w->grow); free(w->swl); free(w->touched); free(w->v); free(w->vb);
    free(w->x); free(w->xb); free(w->d); free(w->db); free(w->xt); free(w->dt);
    free(w->buf); free(w->act); free(w->dr); free(w->vtol); free(w->mv);
}

static int64_t bm_scatter(const jaos_model *m, bmstate *w, int64_t j,
                          double s, int64_t skip, int64_t nt, bool *relax)
{
    for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
        const int64_t i = m->a_index[p];
        if (i == skip)
            continue;
        const double a = s * m->a_value[p], r = w->act[i];
        if ((a > 0.0 && r <= m->row_lower[i] + w->vtol[i]) ||
            (a < 0.0 && r >= m->row_upper[i] - w->vtol[i]))
            *relax = true;
        if (w->dr[i] == 0.0)
            w->touched[nt++] = i;
        w->dr[i] += a;
        if (w->dr[i] == 0.0)
            w->dr[i] = DBL_MIN;
    }
    return nt;
}

static double bm_gather(const jaos_model *m, bmstate *w, int64_t nt)
{
    double cv = 0.0;
    for (int64_t t = 0; t < nt; t++) {
        const int64_t i = w->touched[t];
        const double r = w->act[i];
        cv += fj_viol(r + w->dr[i], m->row_lower[i], m->row_upper[i]) -
              fj_viol(r, m->row_lower[i], m->row_upper[i]);
        w->dr[i] = 0.0;
    }
    return cv;
}

static void bm_moves(const jaos_model *m, bmstate *w, double sg, double key,
                     int64_t *ops)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double eps = 1e-9 * (1.0 + fabs(key));
    for (int64_t i = 0; i < nr; i++)
        w->act[i] = 0.0;
    for (int64_t j = 0; j < nc; j++)
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            w->act[m->a_index[p]] += m->a_value[p] * w->x[j];
    *ops += m->num_nz + nr;
    w->nmv = 0;
    for (int64_t t = 0; t < w->nsw; t++) {
        const int64_t j = w->swl[t];
        if (w->grp[j] >= 0)
            continue;
        const double s = 1.0 - 2.0 * w->v[j];
        const double est = sg * w->d[j] * s;
        bool relax = false;
        const int64_t nt = bm_scatter(m, w, j, s, -1, 0, &relax);
        const double cv = bm_gather(m, w, nt);
        *ops += 2 * (m->a_start[j + 1] - m->a_start[j]) + 1;
        if (est < -eps || relax)
            w->mv[w->nmv++] = (bmmove){ est, cv, s > 0.0 ? j : -1,
                                        s < 0.0 ? j : -1, est < -eps };
    }
    for (int64_t g = 0; g < w->ngrp; g++) {
        int64_t a = -1;
        for (int64_t k = w->gstart[g]; k < w->gstart[g + 1]; k++)
            if (w->v[w->gcol[k]] == 1.0)
                a = w->gcol[k];
        *ops += w->gstart[g + 1] - w->gstart[g];
        if (a < 0)
            continue;
        for (int64_t k = w->gstart[g]; k < w->gstart[g + 1]; k++) {
            const int64_t j = w->gcol[k];
            if (j == a)
                continue;
            const double est = sg * (w->d[j] - w->d[a]);
            bool relax = false;
            int64_t nt = bm_scatter(m, w, a, -1.0, w->grow[g], 0, &relax);
            nt = bm_scatter(m, w, j, 1.0, w->grow[g], nt, &relax);
            const double cv = bm_gather(m, w, nt);
            *ops += 2 * (m->a_start[j + 1] - m->a_start[j] +
                         m->a_start[a + 1] - m->a_start[a]) + 1;
            if (est < -eps || relax)
                w->mv[w->nmv++] = (bmmove){ est, cv, j, a, est < -eps };
        }
    }
    qsort(w->mv, (size_t)w->nmv, sizeof *w->mv, bmmove_cmp);
    *ops += 2 * w->nmv + 1;
}

static bool bm_shape(const jaos_model *m, const double *ilo, const double *ihi,
                     bmstate *w, int64_t *ops)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double tol = jm_primal_tolerance(m);
    if (m->num_sos > 0)
        return false;
    if (m->row_ind_col != nullptr)
        for (int64_t i = 0; i < nr; i++)
            if (m->row_ind_col[i] >= 0)
                return false;
    for (int64_t i = 0; i < nr; i++) {
        const double lo = m->row_lower[i], hi = m->row_upper[i];
        w->vtol[i] = tol * (1.0 + fmax(isfinite(lo) ? fabs(lo) : 0.0,
                                       isfinite(hi) ? fabs(hi) : 0.0));
    }
    int64_t nbin = 0;
    for (int64_t j = 0; j < nc; j++) {
        if (semi_live(m, j))
            return false;
        w->bin[j] = m->col_integer[j] && ilo[j] < ihi[j] && ilo[j] >= 0.0 &&
                    ihi[j] <= 1.0;
        nbin += w->bin[j];
        w->grp[j] = -1;
    }
    *ops += nc;
    if (nbin == 0)
        return false;
    for (int64_t i = 0; i < nr; i++) {
        const int64_t s = m->ar_start[i], e = m->ar_start[i + 1];
        *ops += e - s + 1;
        int64_t b = -1, nb = 0, no = 0;
        bool pos = false, neg = false;
        double ab = 0.0, mn = 0.0, mx = 0.0;
        for (int64_t p = s; p < e; p++) {
            const int64_t j = m->ar_index[p];
            const double a = m->ar_value[p];
            if (a == 0.0)
                continue;
            if (ilo[j] == ihi[j]) {
                mn += a * ilo[j];
                mx += a * ilo[j];
                continue;
            }
            if (w->bin[j]) {
                b = j;
                ab = a;
                nb++;
                continue;
            }
            w->buf[no++] = fabs(a);
            pos = pos || a > 0.0;
            neg = neg || a < 0.0;
            mn += a > 0.0 ? a * ilo[j] : a * ihi[j];
            mx += a > 0.0 ? a * ihi[j] : a * ilo[j];
        }
        if (nb != 1 || no < 2 || !pos || !neg)
            continue;
        qsort(w->buf, (size_t)no, sizeof *w->buf, an_dbl_cmp);
        *ops += 2 * no;
        bool big = fabs(ab) >= MIP_BIGM_RATIO * w->buf[no / 2];
        for (int v = 0; !big && v < 2; v++)
            big = mn + ab * v >= m->row_lower[i] - tol &&
                  mx + ab * v <= m->row_upper[i] + tol;
        if (big)
            w->sw[b] = true;
    }
    for (int64_t j = 0; j < nc; j++) {
        if (w->bin[j] && !w->sw[j])
            return false;
        if (w->sw[j])
            w->swl[w->nsw++] = j;
    }
    w->gstart[0] = 0;
    for (int64_t i = 0; i < nr; i++) {
        if (m->row_lower[i] != 1.0 || m->row_upper[i] != 1.0)
            continue;
        const int64_t s = m->ar_start[i], e = m->ar_start[i + 1];
        int64_t k = 0;
        bool ok = true;
        for (int64_t p = s; ok && p < e; p++) {
            const int64_t j = m->ar_index[p];
            ok = m->ar_value[p] == 1.0 && m->col_integer[j] &&
                 (w->sw[j] || (ilo[j] == 0.0 && ihi[j] == 0.0));
            k += ok && w->sw[j];
        }
        if (!ok || k < 2)
            continue;
        const int64_t g = w->ngrp++;
        w->grow[g] = i;
        int64_t at = w->gstart[g];
        for (int64_t p = s; p < e; p++) {
            const int64_t j = m->ar_index[p];
            if (!w->sw[j])
                continue;
            if (w->grp[j] >= 0)
                return false;
            w->grp[j] = g;
            w->gcol[at++] = j;
        }
        w->gstart[g + 1] = at;
    }
    return true;
}

static void bm_start(const jaos_model *m, bmstate *w, const double *xlp,
                     int64_t *ops)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    for (int64_t i = 0; i < nr; i++)
        w->act[i] = 0.0;
    for (int64_t j = 0; j < nc; j++)
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            w->act[m->a_index[p]] += m->a_value[p] * xlp[j];
    *ops += m->num_nz + nr;
    for (int64_t t = 0; t < w->nsw; t++) {
        const int64_t j = w->swl[t];
        double g = 0.0;
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            const int64_t i = m->a_index[p];
            const double a = m->a_value[p], r = w->act[i] - a * xlp[j];
            g += fj_viol(r + a, m->row_lower[i], m->row_upper[i]) -
                 fj_viol(r, m->row_lower[i], m->row_upper[i]);
        }
        *ops += m->a_start[j + 1] - m->a_start[j] + 1;
        w->xt[j] = g;
        w->v[j] = g < 0.0 || (g == 0.0 && xlp[j] >= 0.5) ? 1.0 : 0.0;
    }
    for (int64_t g = 0; g < w->ngrp; g++) {
        int64_t pick = -1;
        for (int64_t k = w->gstart[g]; k < w->gstart[g + 1]; k++) {
            const int64_t j = w->gcol[k];
            w->v[j] = 0.0;
            if (pick < 0 || w->xt[j] < w->xt[pick] ||
                (w->xt[j] == w->xt[pick] && xlp[j] > xlp[pick]))
                pick = j;
        }
        w->v[pick] = 1.0;
        *ops += w->gstart[g + 1] - w->gstart[g];
    }
}

static int bm_solve(const jaos_model *m, jaos_model *hv, double sg,
                    double *x, double *d, double *key, int64_t *work,
                    int64_t *solves_done, int64_t stop)
{
    if (!heur_budget(hv, m, *work, stop))
        return -1;
    if (jaos_solve(hv) != JAOS_OK)
        return -1;
    *work += jaos_work_units(hv);
    (*solves_done)++;
    if (jaos_status_of(hv) != JAOS_SOLVE_OPTIMAL)
        return 0;
    double obj = 0.0;
    if (jaos_objective(hv, &obj) != JAOS_OK ||
        jaos_solution(hv, x, nullptr, nullptr, d) != JAOS_OK)
        return -1;
    *key = sg * obj;
    return 1;
}

static int bigm_for_point(const jaos_model *m, const jaos_model *lp,
                          const double *ilo, const double *ihi,
                          const double *start, const double *xlp,
                          int64_t limit, double *out, int64_t *work,
                          int64_t *solves_done, bool kick_first,
                          uint64_t *rng, bool *shaped)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    *shaped = false;
    if (nc == 0 || nr == 0 || jm_model_ensure_rowwise((jaos_model *)m) != JAOS_OK)
        return 0;
    const double sg = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    bmstate w = {0};
    w.bin = jm_calloc_array(nc, sizeof *w.bin);
    w.sw = jm_calloc_array(nc, sizeof *w.sw);
    w.grp = jm_alloc_array(nc, sizeof *w.grp);
    w.gstart = jm_alloc_array(nr + 1, sizeof *w.gstart);
    w.gcol = jm_alloc_array(nc, sizeof *w.gcol);
    w.swl = jm_alloc_array(nc, sizeof *w.swl);
    w.grow = jm_alloc_array(nr, sizeof *w.grow);
    w.touched = jm_alloc_array(nr, sizeof *w.touched);
    w.v = jm_calloc_array(nc, sizeof *w.v);
    w.vb = jm_calloc_array(nc, sizeof *w.vb);
    w.x = jm_alloc_array(nc, sizeof *w.x);
    w.xb = jm_alloc_array(nc, sizeof *w.xb);
    w.d = jm_alloc_array(nc, sizeof *w.d);
    w.db = jm_alloc_array(nc, sizeof *w.db);
    w.xt = jm_alloc_array(nc, sizeof *w.xt);
    w.dt = jm_alloc_array(nc, sizeof *w.dt);
    w.buf = jm_alloc_array(nc, sizeof *w.buf);
    w.act = jm_alloc_array(nr, sizeof *w.act);
    w.dr = jm_calloc_array(nr, sizeof *w.dr);
    w.vtol = jm_alloc_array(nr, sizeof *w.vtol);
    w.mv = jm_alloc_array(nc, sizeof *w.mv);
    jaos_model *hv = nullptr;
    int rc = -1;
    int64_t ops = 0;
    if (!w.bin || !w.sw || !w.grp || !w.gstart || !w.gcol || !w.grow ||
        !w.swl || !w.touched || !w.v || !w.vb || !w.x || !w.xb || !w.d ||
        !w.db || !w.xt || !w.dt ||
        !w.buf || !w.act || !w.dr || !w.vtol || !w.mv)
        goto out;
    rc = 0;
    if (!bm_shape(m, ilo, ihi, &w, &ops) || w.nsw == 0)
        goto out;
    *shaped = true;
    int64_t room = MIP_BIGM_WORK * (m->num_nz + nc + nr);
    if (limit > 0 && limit < room)
        room = limit;
    const int64_t stop = *work + room;
    if (start != nullptr) {
        for (int64_t t = 0; t < w.nsw; t++)
            w.v[w.swl[t]] = jm_round(start[w.swl[t]]);
        ops += w.nsw;
    } else {
        bm_start(m, &w, xlp, &ops);
    }
    if (jaos_model_copy(lp, &hv) != JAOS_OK) {
        rc = -1;
        goto out;
    }
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j])
            continue;
        const double lo = w.sw[j] ? w.v[j] : ilo[j];
        const double hi = w.sw[j] ? w.v[j] : ihi[j];
        if (jaos_set_col_bounds(hv, j, lo, hi) != JAOS_OK) {
            rc = -1;
            goto out;
        }
    }
    ops += nc;
    double key = INFINITY;
    *work += ops;
    ops = 0;
    if (bm_solve(m, hv, sg, w.x, w.d, &key, work, solves_done, stop) != 1)
        goto out;
    const double key0 = key;
    double kbest = key;
    memcpy(w.vb, w.v, (size_t)nc * sizeof *w.vb);
    memcpy(w.xb, w.x, (size_t)nc * sizeof *w.xb);
    memcpy(w.db, w.d, (size_t)nc * sizeof *w.db);
    ops += 3 * nc;
    bool stuck = kick_first;
    int ks = 0;
    double kref = INFINITY;
    while (*work + ops < stop && !budget_gone(m, *work + ops)) {
        const double eps = 1e-9 * (1.0 + fabs(key));
        if (!stuck)
            bm_moves(m, &w, sg, key, &ops);
        else
            w.nmv = 0;
        stuck = false;
        bool moved = false;
        for (int64_t t = 0; t < w.nmv && *work + ops < stop; t++) {
            const bmmove mv = w.mv[t];
            if ((mv.on >= 0 && jaos_set_col_bounds(hv, mv.on, 1.0, 1.0) != JAOS_OK) ||
                (mv.off >= 0 && jaos_set_col_bounds(hv, mv.off, 0.0, 0.0) != JAOS_OK)) {
                rc = -1;
                goto out;
            }
            double kt = INFINITY;
            *work += ops;
            ops = 0;
            const int got = bm_solve(m, hv, sg, w.xt, w.dt, &kt, work,
                                     solves_done, stop);
            if (got < 0)
                break;
            if (got == 1 && kt < key - eps) {
                double *s = w.x; w.x = w.xt; w.xt = s;
                s = w.d; w.d = w.dt; w.dt = s;
                key = kt;
                if (mv.on >= 0)
                    w.v[mv.on] = 1.0;
                if (mv.off >= 0)
                    w.v[mv.off] = 0.0;
                moved = true;
                break;
            }
            if ((mv.on >= 0 && jaos_set_col_bounds(hv, mv.on, 0.0, 0.0) != JAOS_OK) ||
                (mv.off >= 0 && jaos_set_col_bounds(hv, mv.off, 1.0, 1.0) != JAOS_OK)) {
                rc = -1;
                goto out;
            }
        }
        if (moved) {
            if (key < kbest - eps) {
                kbest = key;
                memcpy(w.vb, w.v, (size_t)nc * sizeof *w.vb);
                memcpy(w.xb, w.x, (size_t)nc * sizeof *w.xb);
                memcpy(w.db, w.d, (size_t)nc * sizeof *w.db);
                ops += 3 * nc;
            }
            continue;
        }
        bool fed = false;
        ks = kbest < kref - eps || ks >= MIP_BIGM_KICK ? 1 : ks + 1;
        kref = kbest;
        memcpy(w.v, w.vb, (size_t)nc * sizeof *w.v);
        {
            double *sx = w.x, *sd = w.d;
            w.x = w.xb;
            w.d = w.db;
            bm_moves(m, &w, sg, kbest, &ops);
            w.x = sx;
            w.d = sd;
        }
        for (int tries = 0; !fed && tries < MIP_BIGM_KICK_TRIES &&
                            *work + ops < stop; tries++) {
            memcpy(w.v, w.vb, (size_t)nc * sizeof *w.v);
            ops += nc;
            for (int k = 0; k < ks; k++) {
                if (w.nmv > 0) {
                    const bmmove mv = w.mv[sw_next(rng) % (uint64_t)w.nmv];
                    if ((mv.on >= 0 && w.v[mv.on] != 0.0) ||
                        (mv.off >= 0 && w.v[mv.off] != 1.0))
                        continue;
                    if (mv.on >= 0)
                        w.v[mv.on] = 1.0;
                    if (mv.off >= 0)
                        w.v[mv.off] = 0.0;
                    continue;
                }
                const int64_t j = w.swl[sw_next(rng) % (uint64_t)w.nsw];
                const int64_t g = w.grp[j];
                if (g < 0) {
                    w.v[j] = 1.0 - w.v[j];
                    continue;
                }
                const int64_t len = w.gstart[g + 1] - w.gstart[g];
                const int64_t on = w.gcol[w.gstart[g] +
                                          (int64_t)(sw_next(rng) % (uint64_t)len)];
                for (int64_t q = w.gstart[g]; q < w.gstart[g + 1]; q++)
                    w.v[w.gcol[q]] = w.gcol[q] == on ? 1.0 : 0.0;
            }
            for (int64_t t = 0; t < w.nsw; t++) {
                const int64_t j = w.swl[t];
                if (jaos_set_col_bounds(hv, j, w.v[j], w.v[j]) != JAOS_OK) {
                    rc = -1;
                    goto out;
                }
            }
            ops += nc + w.nsw;
            *work += ops;
            ops = 0;
            double kt = INFINITY;
            const int got = bm_solve(m, hv, sg, w.xt, w.dt, &kt, work,
                                     solves_done, stop);
            if (got < 0)
                break;
            if (got == 1) {
                double *s = w.x; w.x = w.xt; w.xt = s;
                s = w.d; w.d = w.dt; w.dt = s;
                key = kt;
                fed = true;
                if (key < kbest - 1e-9 * (1.0 + fabs(kbest))) {
                    kbest = key;
                    memcpy(w.vb, w.v, (size_t)nc * sizeof *w.vb);
                    memcpy(w.xb, w.x, (size_t)nc * sizeof *w.xb);
                    memcpy(w.db, w.d, (size_t)nc * sizeof *w.db);
                    ops += 3 * nc;
                }
            }
        }
        if (!fed)
            break;
    }
    if (start != nullptr && !(kbest < key0 - 1e-9 * (1.0 + fabs(key0))))
        goto out;
    bool whole = true;
    for (int64_t j = 0; whole && j < nc; j++)
        whole = !m->col_integer[j] || w.sw[j] ||
                fabs(w.xb[j] - jm_round(w.xb[j])) <= MIP_INT_TOL;
    ops += nc;
    if (whole) {
        memcpy(out, w.xb, (size_t)nc * sizeof *out);
        rc = 1;
        goto out;
    }
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j])
            continue;
        double val = w.sw[j] ? w.vb[j] : jm_round(w.xb[j]);
        if (val < ilo[j])
            val = ceil(ilo[j]);
        if (val > ihi[j])
            val = floor(ihi[j]);
        if (jaos_set_col_bounds(hv, j, val, val) != JAOS_OK) {
            rc = -1;
            goto out;
        }
    }
    ops += nc;
    *work += ops;
    ops = 0;
    budget(hv, m, *work);
    if (jaos_solve(hv) == JAOS_OK) {
        *work += jaos_work_units(hv);
        (*solves_done)++;
        if (jaos_status_of(hv) == JAOS_SOLVE_OPTIMAL &&
            jaos_solution(hv, out, nullptr, nullptr, nullptr) == JAOS_OK)
            rc = 1;
    }
    if (rc == 0)
        rc = submip_for_point(m, ilo, ihi, nullptr, INFINITY, w.xb, 0, work,
                              out, nullptr);
out:
    *work += ops;
    jaos_model_free(hv);
    bm_free(&w);
    return rc;
}

typedef struct {
    int64_t p, q, col, job;
    double u;
} scitem;

typedef struct {
    int64_t mark, item, disc;
    bool right;
} scframe;

typedef struct {
    int64_t nj, ni, len, ntrail;
    bool limited;
    bool *part, *alive;
    int64_t *indeg, *outdeg, *outc, *nxt, *prv, *pos, *path, *job, *ijob;
    int64_t *jstart, *nalive, *trail, *cnt, *cplo, *cphi;
    double *outg, *cap, *prof, *cpu, *mean, *lo, *hi, *x, *sol;
    scitem *it;
    scframe *fr;
} scstate;

static void sc_free(scstate *w)
{
    free(w->part); free(w->alive); free(w->indeg); free(w->outdeg);
    free(w->outc); free(w->nxt); free(w->prv); free(w->pos); free(w->path);
    free(w->job); free(w->ijob); free(w->jstart); free(w->nalive);
    free(w->trail); free(w->cnt); free(w->cplo); free(w->cphi); free(w->outg);
    free(w->cap); free(w->prof); free(w->cpu); free(w->mean); free(w->lo);
    free(w->hi); free(w->x); free(w->sol); free(w->it); free(w->fr);
}

static int scitem_cmp(const void *pa, const void *pb)
{
    const scitem *a = pa, *b = pb;
    if (a->job != b->job)
        return a->job < b->job ? -1 : 1;
    if (a->p != b->p)
        return a->p < b->p ? -1 : 1;
    if (a->q != b->q)
        return a->q < b->q ? -1 : 1;
    return (a->col > b->col) - (a->col < b->col);
}

static bool sc_chain(const jaos_model *m, const double *ilo, const double *ihi,
                     scstate *w, int64_t *ops)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    for (int64_t j = 0; j < nc; j++) {
        const int64_t b = m->a_start[j];
        if (m->col_integer[j] || ilo[j] == ihi[j] || m->a_start[j + 1] - b != 2)
            continue;
        const int64_t r0 = m->a_index[b], r1 = m->a_index[b + 1];
        const double a0 = m->a_value[b], a1 = m->a_value[b + 1];
        if (a0 == 0.0 || a0 != -a1 || r0 == r1)
            continue;
        const int64_t from = a0 > 0.0 ? r0 : r1, to = a0 > 0.0 ? r1 : r0;
        if (m->row_lower[from] != m->row_upper[from] ||
            !isfinite(m->row_lower[to]) || !isfinite(m->row_upper[to]))
            continue;
        w->outdeg[from]++;
        w->indeg[to]++;
        w->outc[from] = j;
        w->outg[from] = fabs(a0);
    }
    *ops += nc;
    for (int64_t i = 0; i < nr; i++) {
        if (w->outdeg[i] != 1 || w->indeg[i] > 1)
            continue;
        const int64_t b = m->a_start[w->outc[i]];
        const int64_t to = m->a_index[b] == i ? m->a_index[b + 1] : m->a_index[b];
        if (w->indeg[to] != 1 || w->outdeg[to] > 1 ||
            (m->row_lower[to] != m->row_upper[to] && w->outdeg[to] > 0))
            continue;
        w->nxt[i] = to;
        w->prv[to] = i;
    }
    int64_t head = -1, best = 0;
    for (int64_t i = 0; i < nr; i++) {
        if (w->nxt[i] < 0 || w->prv[i] >= 0)
            continue;
        int64_t len = 1;
        for (int64_t r = i; w->nxt[r] >= 0; r = w->nxt[r])
            len++;
        *ops += len;
        if (len > best) {
            best = len;
            head = i;
        }
    }
    if (head < 0 || best < 3)
        return false;
    w->len = 0;
    for (int64_t r = head; r >= 0; r = w->nxt[r]) {
        w->path[w->len] = r;
        w->pos[r] = w->len++;
    }
    return true;
}

static bool sc_shape(const jaos_model *m, const double *ilo, const double *ihi,
                     const double *xlp, double tol, scstate *w, int64_t *ops)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    if (m->num_sos > 0)
        return false;
    if (m->row_ind_col != nullptr)
        for (int64_t i = 0; i < nr; i++)
            if (m->row_ind_col[i] >= 0)
                return false;
    for (int64_t i = 0; i < nr; i++) {
        *ops += m->ar_start[i + 1] - m->ar_start[i] + 1;
        w->outc[i] = w->nxt[i] = w->prv[i] = w->pos[i] = w->job[i] = -1;
        if (m->row_lower[i] != 1.0 || m->row_upper[i] != 1.0)
            continue;
        bool ok = m->ar_start[i + 1] > m->ar_start[i];
        for (int64_t p = m->ar_start[i]; ok && p < m->ar_start[i + 1]; p++) {
            const int64_t j = m->ar_index[p];
            ok = m->ar_value[p] == 1.0 && m->col_integer[j] && ilo[j] >= 0.0 &&
                 ihi[j] <= 1.0;
        }
        w->part[i] = ok;
    }
    int64_t ni = 0;
    for (int64_t j = 0; j < nc; j++) {
        *ops += m->a_start[j + 1] - m->a_start[j] + 1;
        w->ijob[j] = -1;
        if (semi_live(m, j))
            return false;
        if (ilo[j] == ihi[j]) {
            if (!isfinite(ilo[j]))
                return false;
            for (int64_t q = m->a_start[j]; q < m->a_start[j + 1] && ilo[j] != 0.0;
                 q++)
                if (w->part[m->a_index[q]])
                    w->job[m->a_index[q]] = -2;
            continue;
        }
        if (!m->col_integer[j])
            continue;
        if (ilo[j] != 0.0 || ihi[j] != 1.0)
            return false;
        int64_t k = 0;
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
            if (w->part[m->a_index[q]]) {
                w->ijob[j] = m->a_index[q];
                k++;
            }
        if (k != 1)
            return false;
        ni++;
    }
    if (ni < 4 || !sc_chain(m, ilo, ihi, w, ops))
        return false;
    const int64_t last = w->path[w->len - 1];
    int64_t tail = -1;
    for (int64_t k = 0; k < w->len; k++) {
        const int64_t r = w->path[k];
        if (w->part[r])
            return false;
        *ops += m->ar_start[r + 1] - m->ar_start[r];
        for (int64_t p = m->ar_start[r]; p < m->ar_start[r + 1]; p++) {
            const int64_t j = m->ar_index[p];
            if (ilo[j] == ihi[j] || w->ijob[j] >= 0 ||
                (k + 1 < w->len && j == w->outc[r]) ||
                (k > 0 && j == w->outc[w->path[k - 1]]))
                continue;
            if (r != last || tail >= 0 || m->col_integer[j] ||
                m->a_start[j + 1] - m->a_start[j] != 1)
                return false;
            tail = j;
        }
    }
    int64_t neg = 0, posv = 0;
    w->nj = 0;
    for (int64_t j = 0; j < nc; j++) {
        if (w->ijob[j] < 0)
            continue;
        const int64_t r = w->ijob[j];
        if (w->job[r] == -2)
            return false;
        if (w->job[r] == -1)
            w->job[r] = w->nj++;
        int64_t np = 0, p0 = -1, p1 = -1;
        double v0 = 0.0, v1 = 0.0;
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++) {
            const int64_t k = w->pos[m->a_index[q]];
            if (k < 0 || m->a_value[q] == 0.0)
                continue;
            if (np == 0) {
                p0 = k;
                v0 = m->a_value[q];
            } else {
                p1 = k;
                v1 = m->a_value[q];
            }
            np++;
        }
        if (np == 2 && p1 < p0) {
            const int64_t tp = p0;
            const double tv = v0;
            p0 = p1;
            v0 = v1;
            p1 = tp;
            v1 = tv;
        }
        if (np == 1)
            p1 = w->len;
        else if (np != 2 || v1 != -v0)
            return false;
        if (v0 < 0.0)
            neg++;
        else
            posv++;
        w->it[w->ni++] = (scitem){ .p = p0, .q = p1, .col = j,
                                   .job = w->job[r], .u = fabs(v0) };
    }
    if (w->nj < 2 || (neg > 0 && posv > 0))
        return false;
    qsort(w->it, (size_t)w->ni, sizeof *w->it, scitem_cmp);
    *ops += 2 * w->ni;
    for (int64_t t = 0; t < w->ni; t++)
        w->jstart[w->it[t].job + 1]++;
    for (int64_t j = 0; j < w->nj; j++)
        w->jstart[j + 1] += w->jstart[j];
    for (int64_t j = 0; j < w->nj; j++) {
        const int64_t b = w->jstart[j], n = w->jstart[j + 1] - b;
        double sx = 0.0, sp = 0.0;
        for (int64_t t = b; t < b + n; t++) {
            const double v = fmin(1.0, fmax(0.0, xlp[w->it[t].col]));
            sx += v;
            sp += v * (double)w->it[t].p;
            *ops += 2;
        }
        w->mean[j] = sx > MIP_INT_TOL
                         ? sp / sx
                         : 0.5 * (double)(w->it[b].p + w->it[b + n - 1].p);
        w->nalive[j] = n;
    }
    for (int64_t t = 0; t < w->ni; t++)
        w->alive[t] = true;
    double s = 0.0;
    for (int64_t k = 0; k < w->len; k++) {
        const int64_t r = w->path[k];
        s += m->row_lower[r];
        for (int64_t p = m->ar_start[r]; p < m->ar_start[r + 1]; p++) {
            const int64_t j = m->ar_index[p];
            if (ilo[j] == ihi[j])
                s -= m->ar_value[p] * ilo[j];
        }
        const int64_t z = k + 1 < w->len ? w->outc[r] : tail;
        double gmin = 0.0, gmax = 0.0;
        if (m->row_lower[r] != m->row_upper[r]) {
            if (k + 1 < w->len || tail >= 0)
                return false;
            gmin = m->row_lower[r] - m->row_upper[r];
        } else if (z >= 0) {
            const double g = k + 1 < w->len ? w->outg[r]
                                            : m->a_value[m->a_start[z]];
            gmin = g > 0.0 ? g * ilo[z] : g * ihi[z];
            gmax = g > 0.0 ? g * ihi[z] : g * ilo[z];
        }
        const double lo = neg > 0 ? gmin - s : s - gmax;
        const double hi = neg > 0 ? gmax - s : s - gmin;
        if (isnan(lo) || isnan(hi) || lo > tol * (1.0 + fabs(lo)) ||
            hi < -tol * (1.0 + fabs(hi)))
            return false;
        w->cap[k] = hi;
    }
    return true;
}

static void sc_kill(scstate *w, int64_t t)
{
    w->alive[t] = false;
    w->nalive[w->it[t].job]--;
    w->trail[w->ntrail++] = t;
}

static void sc_undo(scstate *w, int64_t mark)
{
    while (w->ntrail > mark) {
        const int64_t t = w->trail[--w->ntrail];
        w->alive[t] = true;
        w->nalive[w->it[t].job]++;
    }
}

static void sc_part(scstate *w, int64_t j, double sign, int64_t *ops)
{
    if (sign > 0.0) {
        int64_t lo = -1, hi = w->len;
        double u = INFINITY;
        for (int64_t t = w->jstart[j]; t < w->jstart[j + 1]; t++) {
            if (!w->alive[t])
                continue;
            if (w->it[t].p > lo)
                lo = w->it[t].p;
            if (w->it[t].q < hi)
                hi = w->it[t].q;
            if (w->it[t].u < u)
                u = w->it[t].u;
        }
        *ops += w->jstart[j + 1] - w->jstart[j];
        w->cplo[j] = lo >= 0 && lo < hi ? lo : 0;
        w->cphi[j] = lo >= 0 && lo < hi ? hi : 0;
        w->cpu[j] = u;
    }
    for (int64_t k = w->cplo[j]; k < w->cphi[j]; k++)
        w->prof[k] += sign * w->cpu[j];
    *ops += w->cphi[j] - w->cplo[j];
}

static bool sc_prop(scstate *w, double tol, int64_t *ops)
{
    for (int64_t k = 0; k < w->len; k++)
        w->prof[k] = 0.0;
    *ops += w->len;
    for (int64_t j = 0; j < w->nj; j++)
        sc_part(w, j, 1.0, ops);
    bool changed = true;
    while (changed) {
        changed = false;
        for (int64_t j = 0; j < w->nj; j++) {
            const int64_t b = w->jstart[j], e = w->jstart[j + 1];
            int64_t lo = w->len, hi = 0;
            for (int64_t t = b; t < e; t++)
                if (w->alive[t]) {
                    if (w->it[t].p < lo)
                        lo = w->it[t].p;
                    if (w->it[t].q > hi)
                        hi = w->it[t].q;
                }
            *ops += e - b;
            double u = -1.0;
            int64_t killed = 0;
            for (int64_t t = b; t < e; t++) {
                if (!w->alive[t])
                    continue;
                if (w->it[t].u != u) {
                    u = w->it[t].u;
                    w->cnt[0] = 0;
                    for (int64_t k = lo; k < hi; k++) {
                        double use = w->prof[k] + u;
                        if (k >= w->cplo[j] && k < w->cphi[j])
                            use -= w->cpu[j];
                        const bool bad =
                            use > w->cap[k] + tol * (1.0 + fabs(w->cap[k]));
                        w->cnt[k - lo + 1] = w->cnt[k - lo] + (bad ? 1 : 0);
                    }
                    *ops += hi - lo;
                }
                if (w->cnt[w->it[t].q - lo] > w->cnt[w->it[t].p - lo]) {
                    sc_kill(w, t);
                    killed++;
                }
            }
            if (w->nalive[j] == 0)
                return false;
            if (killed == 0)
                continue;
            const int64_t ol = w->cplo[j], oh = w->cphi[j];
            const double ou = w->cpu[j];
            sc_part(w, j, -1.0, ops);
            sc_part(w, j, 1.0, ops);
            if (w->cplo[j] != ol || w->cphi[j] != oh ||
                (oh > ol && w->cpu[j] != ou))
                changed = true;
        }
    }
    return true;
}

static int64_t sc_pick(const scstate *w, int64_t *ops)
{
    int64_t bt = -1, be = 0, bl = 0;
    double bm = 0.0;
    for (int64_t j = 0; j < w->nj; j++) {
        if (w->nalive[j] < 2)
            continue;
        int64_t f = -1, l = -1;
        for (int64_t t = w->jstart[j]; t < w->jstart[j + 1]; t++)
            if (w->alive[t]) {
                if (f < 0)
                    f = t;
                l = t;
            }
        *ops += w->jstart[j + 1] - w->jstart[j];
        const int64_t est = w->it[f].p, lst = w->it[l].p;
        if (bt < 0 || est < be ||
            (est == be && (w->mean[j] < bm ||
                           (w->mean[j] == bm && lst < bl)))) {
            bt = f;
            be = est;
            bm = w->mean[j];
            bl = lst;
        }
    }
    return bt;
}

static int sc_search(scstate *w, int64_t dmax, int64_t budget, double tol,
                     int64_t *ops)
{
    int64_t nf = 0, disc = dmax;
    for (;;) {
        if (*ops >= budget)
            return -1;
        if (sc_prop(w, tol, ops)) {
            const int64_t t = sc_pick(w, ops);
            if (t < 0)
                return 1;
            w->fr[nf++] = (scframe){ .mark = w->ntrail, .item = t, .disc = disc };
            const int64_t j = w->it[t].job;
            for (int64_t u = w->jstart[j]; u < w->jstart[j + 1]; u++)
                if (u != t && w->alive[u])
                    sc_kill(w, u);
            *ops += w->jstart[j + 1] - w->jstart[j];
            continue;
        }
        for (;;) {
            if (nf == 0)
                return 0;
            scframe *f = &w->fr[nf - 1];
            sc_undo(w, f->mark);
            if (f->right || f->disc == 0) {
                w->limited = w->limited || !f->right;
                nf--;
                continue;
            }
            f->right = true;
            disc = f->disc - 1;
            sc_kill(w, f->item);
            break;
        }
    }
}

static bool sc_cut(const jaos_model *m, const double *ilo, const double *ihi,
                   double zcut, double sg, double tol, double *lo, double *hi,
                   int64_t *ops)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    for (int64_t j = 0; j < nc; j++) {
        lo[j] = ilo[j];
        hi[j] = ihi[j];
    }
    *ops += nc;
    for (int64_t pass = 0; pass < MIP_IMPLIED_PASSES; pass++) {
        int64_t moved = 0;
        *ops += m->num_nz + 2 * nc + nr;
        for (int64_t i = 0; i <= nr; i++) {
            const bool obj = i == nr;
            if (obj && m->col_cost == nullptr)
                continue;
            const double rlo = obj ? -INFINITY : m->row_lower[i];
            const double rhi = obj ? zcut - sg * m->obj_offset : m->row_upper[i];
            if (rlo == -INFINITY && rhi == INFINITY)
                continue;
            const int64_t b = obj ? 0 : m->ar_start[i];
            const int64_t e = obj ? nc : m->ar_start[i + 1];
            double smin = 0.0, smax = 0.0;
            int64_t nmin = 0, nmax = 0;
            for (int64_t k = b; k < e; k++) {
                const int64_t j = obj ? k : m->ar_index[k];
                const double a = obj ? sg * m->col_cost[j] : m->ar_value[k];
                if (a == 0.0)
                    continue;
                const double f = a > 0.0 ? lo[j] : hi[j];
                const double g = a > 0.0 ? hi[j] : lo[j];
                if (isinf(f))
                    nmin++;
                else
                    smin += a * f;
                if (isinf(g))
                    nmax++;
                else
                    smax += a * g;
            }
            if (nmin == 0 && rhi < INFINITY &&
                smin - rhi > MIP_PROP_INFEAS * (1.0 + fabs(rhi) + fabs(smin)))
                return false;
            if (nmax == 0 && rlo > -INFINITY &&
                rlo - smax > MIP_PROP_INFEAS * (1.0 + fabs(rlo) + fabs(smax)))
                return false;
            if (nmin > 1 && nmax > 1)
                continue;
            for (int64_t k = b; k < e; k++) {
                const int64_t j = obj ? k : m->ar_index[k];
                const double a = obj ? sg * m->col_cost[j] : m->ar_value[k];
                if (a == 0.0)
                    continue;
                const double f = a > 0.0 ? lo[j] : hi[j];
                const double g = a > 0.0 ? hi[j] : lo[j];
                const bool rmin_ok = isinf(f) ? nmin == 1 : nmin == 0;
                const bool rmax_ok = isinf(g) ? nmax == 1 : nmax == 0;
                const double rmin = isinf(f) ? smin : smin - a * f;
                const double rmax = isinf(g) ? smax : smax - a * g;
                double ub = INFINITY, lb = -INFINITY, ubs = 0.0, lbs = 0.0;
                if (rmin_ok && rhi < INFINITY) {
                    const double t = (rhi - rmin) / a;
                    const double s = prop_window(rhi, rmin, a);
                    if (a > 0.0) {
                        ub = t;
                        ubs = s;
                    } else {
                        lb = t;
                        lbs = s;
                    }
                }
                if (rmax_ok && rlo > -INFINITY) {
                    const double t = (rlo - rmax) / a;
                    const double s = prop_window(rlo, rmax, a);
                    if (a > 0.0) {
                        if (t > lb) {
                            lb = t;
                            lbs = s;
                        }
                    } else if (t < ub) {
                        ub = t;
                        ubs = s;
                    }
                }
                if (m->col_integer[j]) {
                    if (isfinite(ub))
                        ub = floor(ub + fmax(MIP_PROP_SLACK * (1.0 + fabs(ub)),
                                             ubs));
                    if (isfinite(lb))
                        lb = ceil(lb - fmax(MIP_PROP_SLACK * (1.0 + fabs(lb)),
                                            lbs));
                } else {
                    ub += tol * (1.0 + fabs(ub));
                    lb -= tol * (1.0 + fabs(lb));
                }
                if (ub < lo[j] - tol * (1.0 + fabs(lo[j])) ||
                    lb > hi[j] + tol * (1.0 + fabs(hi[j])))
                    return false;
                if (implied_move(ub, hi[j], true) && !(ub < lo[j])) {
                    hi[j] = ub;
                    moved++;
                }
                if (implied_move(lb, lo[j], false) && !(lb > hi[j])) {
                    lo[j] = lb;
                    moved++;
                }
            }
        }
        if (moved == 0)
            break;
    }
    return true;
}

static int sched_for_point(const jaos_model *m, const jaos_model *lp,
                           const double *ilo, const double *ihi,
                           const double *xlp, double zinc, double zfloor,
                           int64_t limit, double *out, int64_t *work,
                           int64_t *solves_done)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    if (nc == 0 || nr == 0 || xlp == nullptr ||
        jm_model_ensure_rowwise((jaos_model *)m) != JAOS_OK)
        return 0;
    const double tol = jm_primal_tolerance(m);
    const double sg = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    scstate w = {0};
    w.part = jm_calloc_array(nr, sizeof *w.part);
    w.indeg = jm_calloc_array(nr, sizeof *w.indeg);
    w.outdeg = jm_calloc_array(nr, sizeof *w.outdeg);
    w.outc = jm_alloc_array(nr, sizeof *w.outc);
    w.nxt = jm_alloc_array(nr, sizeof *w.nxt);
    w.prv = jm_alloc_array(nr, sizeof *w.prv);
    w.pos = jm_alloc_array(nr, sizeof *w.pos);
    w.path = jm_alloc_array(nr, sizeof *w.path);
    w.job = jm_alloc_array(nr, sizeof *w.job);
    w.jstart = jm_calloc_array(nr + 1, sizeof *w.jstart);
    w.nalive = jm_alloc_array(nr, sizeof *w.nalive);
    w.cnt = jm_alloc_array(nr + 1, sizeof *w.cnt);
    w.cplo = jm_alloc_array(nr, sizeof *w.cplo);
    w.cphi = jm_alloc_array(nr, sizeof *w.cphi);
    w.outg = jm_alloc_array(nr, sizeof *w.outg);
    w.cap = jm_alloc_array(nr, sizeof *w.cap);
    w.prof = jm_alloc_array(nr, sizeof *w.prof);
    w.cpu = jm_alloc_array(nr, sizeof *w.cpu);
    w.mean = jm_alloc_array(nr, sizeof *w.mean);
    w.ijob = jm_alloc_array(nc, sizeof *w.ijob);
    w.alive = jm_alloc_array(nc, sizeof *w.alive);
    w.trail = jm_alloc_array(nc, sizeof *w.trail);
    w.lo = jm_alloc_array(nc, sizeof *w.lo);
    w.hi = jm_alloc_array(nc, sizeof *w.hi);
    w.x = jm_alloc_array(nc, sizeof *w.x);
    w.sol = jm_alloc_array(nc, sizeof *w.sol);
    w.it = jm_alloc_array(nc, sizeof *w.it);
    w.fr = jm_alloc_array(nc + nr + 1, sizeof *w.fr);
    int rc = -1;
    int64_t ops = 0, booked = 0;
    if (!w.part || !w.indeg || !w.outdeg || !w.outc || !w.nxt || !w.prv ||
        !w.pos || !w.path || !w.job || !w.jstart || !w.nalive || !w.cnt ||
        !w.cplo || !w.cphi || !w.outg || !w.cap || !w.prof || !w.cpu ||
        !w.mean || !w.ijob || !w.alive || !w.trail || !w.lo || !w.hi ||
        !w.x || !w.sol || !w.it || !w.fr)
        goto out;
    rc = 0;
    if (!sc_shape(m, ilo, ihi, xlp, tol, &w, &ops))
        goto out;
    int64_t budget_ops = MIP_SCHED_WORK * (m->num_nz + nc + nr);
    if (limit > 0 && limit < budget_ops)
        budget_ops = limit;
    double zbest = zinc;
    bool have = false;
    while (ops < budget_ops && !budget_gone(m, *work + ops - booked)) {
        sc_undo(&w, 0);
        if (isfinite(zbest)) {
            const double zcut = zbest - MIP_SCHED_STEP * (1.0 + fabs(zbest));
            if (zcut < zfloor ||
                !sc_cut(m, ilo, ihi, zcut, sg, tol, w.lo, w.hi, &ops))
                break;
            for (int64_t t = 0; t < w.ni; t++)
                if (w.alive[t] && w.hi[w.it[t].col] < 0.5)
                    sc_kill(&w, t);
            ops += w.ni;
        }
        const int64_t mark = w.ntrail;
        int found = 0;
        for (int64_t d = 0;; d++) {
            w.limited = false;
            found = sc_search(&w, d, budget_ops, tol, &ops);
            if (found != 0 || !w.limited)
                break;
            sc_undo(&w, mark);
        }
        if (found != 1)
            break;
        for (int64_t j = 0; j < nc; j++)
            w.x[j] = ilo[j] == ihi[j] ? ilo[j] : 0.0;
        for (int64_t t = 0; t < w.ni; t++)
            if (w.alive[t])
                w.x[w.it[t].col] = 1.0;
        ops += nc + w.ni;
        *work += ops - booked;
        booked = ops;
        const int got = fixed_for_point(m, lp, w.x, w.sol, work, solves_done);
        if (got < 0) {
            rc = -1;
            goto out;
        }
        if (got == 0)
            break;
        double z = sg * m->obj_offset;
        for (int64_t j = 0; m->col_cost != nullptr && j < nc; j++)
            z += sg * m->col_cost[j] * w.sol[j];
        ops += nc;
        if (isfinite(zbest) && !(z < zbest - tol * (1.0 + fabs(zbest))))
            break;
        memcpy(out, w.sol, (size_t)nc * sizeof *out);
        zbest = z;
        have = true;
    }
    rc = have ? 1 : 0;
out:
    *work += ops - booked;
    sc_free(&w);
    return rc;
}

typedef struct {
    jaos_model *lp;
    int64_t ncol, nrow, nslk, nint;
    int64_t *rpos, *rcol;
    double *cost;
    jaos_basis_status *cs, *rs;
    bool warm;
} lkstate;

static void lk_free(lkstate *k)
{
    jaos_model_free(k->lp);
    free(k->rpos); free(k->rcol); free(k->cost); free(k->cs); free(k->rs);
}

static void lk_map(const jaos_model *m, const double *ilo, const double *ihi,
                   const anstate *w, lkstate *k, int64_t *ops)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    for (int64_t i = 0; i < nr; i++)
        k->rpos[i] = -1;
    for (int64_t j = 0; j < nc; j++) {
        if (ilo[j] == ihi[j] || w->prow[j] >= 0)
            continue;
        k->rcol[k->ncol++] = j;
        k->nint += m->col_integer[j];
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
            k->rpos[m->a_index[q]] = -2;
        *ops += m->a_start[j + 1] - m->a_start[j];
    }
    for (int64_t i = 0; i < nr; i++)
        if (k->rpos[i] == -2) {
            k->rpos[i] = k->nrow++;
            k->nslk += isfinite(m->row_lower[i]) + isfinite(m->row_upper[i]);
        }
    *ops += nc + nr;
}

static int lk_load(const jaos_model *m, const jaos_model *lp,
                   const double *ilo, const double *ihi, const anstate *w,
                   lkstate *k, int64_t *ops)
{
    const int64_t nr = m->num_row, n = k->ncol + k->nslk, nrr = k->nrow;
    const double sg = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    int64_t nz = k->nslk;
    for (int64_t t = 0; t < k->ncol; t++)
        nz += m->a_start[k->rcol[t] + 1] - m->a_start[k->rcol[t]];
    int64_t *st = jm_alloc_array(n + 1, sizeof *st);
    int64_t *ix = jm_alloc_array(nz > 0 ? nz : 1, sizeof *ix);
    double *va = jm_alloc_array(nz > 0 ? nz : 1, sizeof *va);
    double *cl = jm_alloc_array(n > 0 ? n : 1, sizeof *cl);
    double *cu = jm_alloc_array(n > 0 ? n : 1, sizeof *cu);
    double *co = jm_alloc_array(n > 0 ? n : 1, sizeof *co);
    double *rl = jm_alloc_array(nrr > 0 ? nrr : 1, sizeof *rl);
    double *ru = jm_alloc_array(nrr > 0 ? nrr : 1, sizeof *ru);
    k->cost = jm_alloc_array(k->ncol > 0 ? k->ncol : 1, sizeof *k->cost);
    k->cs = jm_alloc_array(n > 0 ? n : 1, sizeof *k->cs);
    k->rs = jm_alloc_array(nrr > 0 ? nrr : 1, sizeof *k->rs);
    int rc = -1;
    if (!st || !ix || !va || !cl || !cu || !co || !rl || !ru || !k->cost ||
        !k->cs || !k->rs)
        goto out;
    int64_t p = 0;
    for (int64_t t = 0; t < k->ncol; t++) {
        const int64_t j = k->rcol[t];
        st[t] = p;
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++) {
            ix[p] = k->rpos[m->a_index[q]];
            va[p++] = m->a_value[q];
        }
        cl[t] = ilo[j];
        cu[t] = ihi[j];
        co[t] = k->cost[t] = sg * m->col_cost[j];
    }
    int64_t t = k->ncol;
    for (int64_t i = 0; i < nr; i++) {
        const int64_t r = k->rpos[i];
        if (r < 0)
            continue;
        rl[r] = m->row_lower[i] - w->act[i];
        ru[r] = m->row_upper[i] - w->act[i];
        for (int s = 0; s < 2; s++) {
            if (!isfinite(s == 0 ? m->row_lower[i] : m->row_upper[i]))
                continue;
            st[t] = p;
            ix[p] = r;
            va[p++] = s == 0 ? 1.0 : -1.0;
            cl[t] = cu[t] = co[t] = 0.0;
            t++;
        }
    }
    st[n] = p;
    *ops += p + n + nrr;
    jaos_status s = jaos_model_new(&k->lp);
    if (s == JAOS_OK)
        s = jaos_load_lp(k->lp, n, nrr, JAOS_MINIMIZE, 0.0, co, cl, cu, rl, ru,
                         p, st, ix, va);
    rc = s == JAOS_OK ? 1 : s == JAOS_ERR_OUT_OF_MEMORY ? -1 : 0;
    if (rc == 1) {
        k->lp->cfg = lp->cfg;
        k->lp->cfg.log_cb = nullptr;
        k->lp->cfg.log_level = JAOS_LOG_OFF;
        k->lp->cfg.progress_cb = nullptr;
        k->lp->cfg.progress_user = nullptr;
        k->lp->cfg.incumbent_cb = nullptr;
        k->lp->cfg.node_cb = nullptr;
        k->lp->cfg.time_limit = time_left(m, m->mip_started);
        k->lp->cfg.node_keep = false;
        k->lp->cfg.node_probe = false;
        k->lp->cfg.cut_resolve = false;
        k->lp->cfg.no_presolve = true;
    }
out:
    free(st); free(ix); free(va); free(cl); free(cu); free(co); free(rl);
    free(ru);
    return rc;
}

static bool lk_phase(lkstate *k, bool feasible, int64_t *ops)
{
    jaos_status s = JAOS_OK;
    for (int64_t t = 0; s == JAOS_OK && t < k->ncol; t++)
        s = jaos_set_col_cost(k->lp, t, feasible ? k->cost[t] : 0.0);
    for (int64_t t = k->ncol; s == JAOS_OK && t < k->ncol + k->nslk; t++) {
        s = jaos_set_col_cost(k->lp, t, feasible ? 0.0 : 1.0);
        if (s == JAOS_OK)
            s = jaos_set_col_bounds(k->lp, t, 0.0, feasible ? 0.0 : INFINITY);
    }
    *ops += k->ncol + k->nslk;
    return s == JAOS_OK;
}

static int lk_solve(lkstate *k, int64_t room, double *z, int64_t *ops)
{
    jaos_model *r = k->lp;
    if (k->warm && jaos_set_basis(r, k->cs, k->rs) != JAOS_OK) {
        jaos_clear_basis(r);
        k->warm = false;
    }
    r->cfg.work_limit = room > 1 ? room : 1;
    const jaos_status st = jaos_solve(r);
    *ops += jaos_work_units(r);
    if (st == JAOS_ERR_OUT_OF_MEMORY)
        return -1;
    if (st != JAOS_OK || jaos_status_of(r) != JAOS_SOLVE_OPTIMAL ||
        jaos_objective(r, z) != JAOS_OK)
        return 0;
    k->warm = jaos_basis(r, k->cs, k->rs) == JAOS_OK;
    return 1;
}

static double lk_viol(const jaos_model *m, const anstate *w, int64_t i,
                      double a)
{
    const double v = fmax(m->row_lower[i] - a, a - m->row_upper[i]);
    return v > w->vtol[i] ? v : 0.0;
}

static bool lk_touch(const jaos_model *m, anstate *w, lkstate *k,
                     const int64_t *out, const int64_t *in, int nm, double *dz,
                     double *dv, int64_t *nt_out, int64_t *ops)
{
    const double sg = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    w->stamp++;
    int64_t nt = 0;
    double z = 0.0, v = 0.0;
    for (int t = 0; t < 2 * nm; t++) {
        const int64_t j = t < nm ? in[t] : out[t - nm];
        const double s = t < nm ? 1.0 : -1.0;
        z += s * sg * m->col_cost[j];
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++) {
            const int64_t i = m->a_index[q];
            if (w->part[i])
                continue;
            if (w->mark[i] != w->stamp) {
                w->mark[i] = w->stamp;
                w->dr[i] = 0.0;
                w->touched[nt++] = i;
            }
            w->dr[i] += s * m->a_value[q];
        }
        *ops += m->a_start[j + 1] - m->a_start[j] + 1;
    }
    bool ok = true;
    for (int64_t t = 0; t < nt; t++) {
        const int64_t i = w->touched[t];
        const double a = w->act[i] + w->dr[i];
        w->nrc[i] = 0.0;
        w->nrv[i] = 0.0;
        if (k->rpos[i] >= 0) {
            ok = ok && jaos_set_row_bounds(k->lp, k->rpos[i], m->row_lower[i] - a,
                                           m->row_upper[i] - a) == JAOS_OK;
            continue;
        }
        w->nrv[i] = lk_viol(m, w, i, a);
        v += w->nrv[i] - w->rv[i];
    }
    *ops += 2 * nt;
    *dz = z;
    *dv = v;
    *nt_out = nt;
    return ok;
}

static void lk_undo(const jaos_model *m, const anstate *w, lkstate *k,
                    int64_t nt)
{
    for (int64_t t = 0; t < nt; t++) {
        const int64_t i = w->touched[t];
        if (k->rpos[i] >= 0)
            (void)jaos_set_row_bounds(k->lp, k->rpos[i],
                                      m->row_lower[i] - w->act[i],
                                      m->row_upper[i] - w->act[i]);
    }
}

static int lk_finish(const jaos_model *m, const double *ilo, const double *ihi,
                     const anstate *w, const double *x, double *out,
                     int64_t *work)
{
    jaos_model *sub = nullptr;
    if (jaos_model_copy(m, &sub) != JAOS_OK)
        return -1;
    jaos_status s = JAOS_OK;
    for (int64_t j = 0; s == JAOS_OK && j < m->num_col; j++)
        s = w->prow[j] >= 0 ? jaos_set_col_bounds(sub, j, x[j], x[j])
                            : jaos_set_col_bounds(sub, j, ilo[j], ihi[j]);
    *work += m->num_col;
    const int got = s == JAOS_OK ? submip_run(m, &sub, INFINITY, 0, work, out,
                                              nullptr, 0)
                                 : s == JAOS_ERR_OUT_OF_MEMORY ? -1 : 0;
    jaos_model_free(sub);
    return got;
}

static int link_for_point(const jaos_model *m, const jaos_model *lp,
                          const double *ilo, const double *ihi,
                          const double *start, const double *xlp,
                          int64_t limit, double *out, int64_t *work,
                          int64_t *solves_done)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    if (nc == 0 || nr == 0 || jm_model_ensure_rowwise((jaos_model *)m) != JAOS_OK)
        return 0;
    anstate w;
    lkstate k = {0};
    int rc = -1;
    int64_t ops = 0;
    if (!an_alloc(&w, m))
        goto out;
    k.rpos = jm_alloc_array(nr, sizeof *k.rpos);
    k.rcol = jm_alloc_array(nc, sizeof *k.rcol);
    if (k.rpos == nullptr || k.rcol == nullptr)
        goto out;
    rc = 0;
    if (!an_shape(m, ilo, ihi, true, &w, &ops))
        goto out;
    lk_map(m, ilo, ihi, &w, &k, &ops);
    int64_t budget_ops = MIP_LINK_WORK * (m->num_nz + nc + nr);
    if (limit > 0 && limit < budget_ops)
        budget_ops = limit;
    const double sg = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    for (int64_t t = 0; t < w.nlive; t++)
        w.choice[w.live[t]] = -1;
    int64_t placed = 0;
    for (int64_t j = 0; start != nullptr && j < nc; j++) {
        const int64_t p = w.prow[j];
        if (p < 0 || w.covered[p] || w.choice[p] >= 0 || start[j] < 0.5)
            continue;
        w.choice[p] = j;
        placed++;
    }
    const bool from_inc = start != nullptr && placed == w.nlive;
    for (int64_t t = 0; t < w.nlive; t++) {
        const int64_t p = w.live[t];
        for (int64_t q = w.pstart[p]; w.choice[p] < 0 && q < w.pstart[p + 1]; q++)
            if (q == w.pstart[p] ||
                (xlp != nullptr && xlp[w.pcol[q]] > xlp[w.order[t]]))
                w.order[t] = w.pcol[q];
        if (w.choice[p] < 0)
            w.choice[p] = w.order[t];
        ops += w.pstart[p + 1] - w.pstart[p];
    }
    double zi = 0.0;
    for (int64_t t = 0; t < w.nlive; t++) {
        const int64_t j = w.choice[w.live[t]];
        zi += sg * m->col_cost[j];
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
            if (!w.part[m->a_index[q]])
                w.act[m->a_index[q]] += m->a_value[q];
        ops += m->a_start[j + 1] - m->a_start[j] + 1;
    }
    double hv = 0.0;
    for (int64_t i = 0; i < nr; i++) {
        if (w.part[i] || k.rpos[i] >= 0)
            continue;
        w.rv[i] = lk_viol(m, &w, i, w.act[i]);
        hv += w.rv[i];
        w.nviol += w.rv[i] > 0.0;
    }
    ops += nr;
    const int ld = lk_load(m, lp, ilo, ihi, &w, &k, &ops);
    if (ld <= 0) {
        rc = ld;
        goto out;
    }
    const double tol = jm_primal_tolerance(m);
    bool feas = false;
    double zr = 0.0, z1 = 0.0, v = INFINITY, vfail = INFINITY;
    if (from_inc && w.nviol == 0) {
        if (!lk_phase(&k, true, &ops))
            goto out;
        const int s = lk_solve(&k, budget_ops - ops, &zr, &ops);
        if (s < 0) {
            rc = -1;
            goto out;
        }
        feas = s == 1;
    }
    if (!feas) {
        if (!lk_phase(&k, false, &ops))
            goto out;
        const int s = lk_solve(&k, budget_ops - ops, &z1, &ops);
        if (s < 0) {
            rc = -1;
            goto out;
        }
        if (s == 1)
            v = hv + z1;
    }
    uint64_t rng = 0x9E3779B97F4A7C15u;
    int64_t mo[2], mi[2], nt, calm = 0;
    double dz, dv;
    while (!feas && isfinite(v) && ops < budget_ops &&
           !budget_gone(m, *work + ops)) {
        if (w.nviol == 0 && z1 <= tol && v < vfail) {
            if (!lk_phase(&k, true, &ops))
                goto out;
            const int s = lk_solve(&k, budget_ops - ops, &zr, &ops);
            if (s < 0) {
                rc = -1;
                goto out;
            }
            feas = s == 1;
            if (feas)
                break;
            vfail = v;
            if (!lk_phase(&k, false, &ops))
                goto out;
        }
        if (calm >= MIP_LINK_STALL * w.nlive)
            break;
        const int nm = an_propose(&w, &rng, mo, mi, &ops);
        if (nm == 0)
            continue;
        if (!lk_touch(m, &w, &k, mo, mi, nm, &dz, &dv, &nt, &ops))
            goto out;
        double zn = 0.0;
        const int s = lk_solve(&k, budget_ops - ops, &zn, &ops);
        calm++;
        if (s < 0) {
            rc = -1;
            goto out;
        }
        if (s == 0 || hv + dv + zn > v) {
            lk_undo(m, &w, &k, nt);
            continue;
        }
        an_apply(&w, mi, nm, nt, 0.0);
        zi += dz;
        hv += dv;
        if (hv + zn < v)
            calm = 0;
        v = hv + zn;
        z1 = zn;
    }
    if (!feas)
        goto out;
    double z = zi + zr, zbest = z;
    const double zstart = z;
    for (int64_t t = 0; t < w.nlive; t++)
        w.best[t] = w.choice[w.live[t]];
    int64_t nsmp = 0;
    for (int64_t s = 0; s < MIP_LINK_SAMPLE && ops < budget_ops &&
                        !budget_gone(m, *work + ops); s++) {
        const int nm = an_propose(&w, &rng, mo, mi, &ops);
        if (nm == 0)
            continue;
        if (!lk_touch(m, &w, &k, mo, mi, nm, &dz, &dv, &nt, &ops))
            goto out;
        double z2 = 0.0;
        const int got = dv > 0.0 ? 0 : lk_solve(&k, budget_ops - ops, &z2, &ops);
        if (got < 0) {
            rc = -1;
            goto out;
        }
        if (got == 1 && dz + z2 - zr > 0.0)
            w.smp[nsmp++] = dz + z2 - zr;
        lk_undo(m, &w, &k, nt);
    }
    qsort(w.smp, (size_t)nsmp, sizeof *w.smp, an_dbl_cmp);
    double lev[MIP_ANNEAL_LEVELS];
    double q = MIP_ANNEAL_COOL;
    for (int l = MIP_ANNEAL_LEVELS; l > 1; l /= 2)
        q = sqrt(q);
    lev[0] = nsmp > 0 ? w.smp[nsmp / 2] : 0.0;
    for (int l = 1; l < MIP_ANNEAL_LEVELS; l++)
        lev[l] = lev[l - 1] * q;
    const int64_t loop0 = ops;
    const int64_t span = budget_ops > ops ? budget_ops - ops : 1;
    while (ops < budget_ops && !budget_gone(m, *work + ops)) {
        int64_t lv = (ops - loop0) * MIP_ANNEAL_LEVELS / span;
        if (lv >= MIP_ANNEAL_LEVELS)
            lv = MIP_ANNEAL_LEVELS - 1;
        const int nm = an_propose(&w, &rng, mo, mi, &ops);
        if (nm == 0)
            continue;
        if (!lk_touch(m, &w, &k, mo, mi, nm, &dz, &dv, &nt, &ops))
            goto out;
        double z2 = 0.0;
        const int got = dv > 0.0 ? 0 : lk_solve(&k, budget_ops - ops, &z2, &ops);
        if (got < 0) {
            rc = -1;
            goto out;
        }
        if (got == 0 || dz + z2 - zr > lev[lv]) {
            lk_undo(m, &w, &k, nt);
            continue;
        }
        an_apply(&w, mi, nm, nt, 0.0);
        z += dz + z2 - zr;
        zr = z2;
        if (z < zbest - 1e-9 * (1.0 + fabs(zbest))) {
            for (int64_t t = 0; t < w.nlive; t++)
                w.best[t] = w.choice[w.live[t]];
            ops += w.nlive;
            zbest = z;
        }
    }
    if (from_inc && !(zbest < zstart - 1e-9 * (1.0 + fabs(zstart))))
        goto out;
    for (int64_t j = 0; j < nc; j++)
        w.x[j] = ilo[j] == ihi[j] ? ilo[j] : 0.0;
    for (int64_t t = 0; t < w.nlive; t++)
        w.x[w.best[t]] = 1.0;
    *work += ops;
    ops = 0;
    rc = k.nint == 0 ? fixed_for_point(m, lp, w.x, out, work, solves_done)
                     : lk_finish(m, ilo, ihi, &w, w.x, out, work);
out:
    *work += ops;
    an_free(&w);
    lk_free(&k);
    return rc;
}

static int locks_for_point(const jaos_model *m, const jaos_model *lp,
                           const double *x, bool to_side, double *out,
                           int64_t *work, int64_t *solves_done)
{
    const int64_t nc = m->num_col;
    double *pt = jm_alloc_array(nc > 0 ? nc : 1, sizeof *pt);
    if (pt == nullptr)
        return -1;
    *work += m->num_nz + nc;
    for (int64_t j = 0; j < nc; j++) {
        pt[j] = x[j];
        if (!m->col_integer[j])
            continue;
        bool up = false, down = false;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double a = m->a_value[k];
            const bool hi = isfinite(m->row_upper[i]);
            const bool lo = isfinite(m->row_lower[i]);
            if ((a > 0.0 && hi) || (a < 0.0 && lo))
                up = true;
            if ((a > 0.0 && lo) || (a < 0.0 && hi))
                down = true;
        }
        const double l = lp->col_lower[j], u = lp->col_upper[j];
        const double r = jm_round(x[j]);
        if (to_side && !up && isfinite(u))
            pt[j] = u;
        else if (to_side && !down && isfinite(l))
            pt[j] = l;
        else if (fabs(x[j] - r) <= MIP_INT_TOL)
            pt[j] = r;
        else if (!up)
            pt[j] = ceil(x[j]);
        else if (!down)
            pt[j] = floor(x[j]);
        else
            pt[j] = r;
    }
    jaos_model *hv = nullptr;
    int rc = -1;
    if (jaos_model_copy(lp, &hv) == JAOS_OK)
        rc = fix_and_solve(m, hv, pt, out, work, solves_done);
    jaos_model_free(hv);
    free(pt);
    return rc;
}

typedef struct {
    double dist;
    int64_t col;
} mip_frac;

static int mip_frac_cmp(const void *a, const void *b)
{
    const mip_frac *p = a, *q = b;
    if (p->dist != q->dist)
        return p->dist < q->dist ? -1 : 1;
    return p->col < q->col ? -1 : p->col > q->col;
}

static int halve_for_point(const jaos_model *m, const jaos_model *lp,
                           int64_t steps, const double *x, double *out,
                           int64_t *work, int64_t *solves_done)
{
    const int64_t nc = m->num_col;
    jaos_model *hv = nullptr;
    if (jaos_model_copy(lp, &hv) != JAOS_OK)
        return -1;
    mip_frac *fr = jm_alloc_array(nc > 0 ? nc : 1, sizeof *fr);
    if (fr == nullptr) {
        jaos_model_free(hv);
        return -1;
    }
    if (nc > 0)
        memcpy(out, x, (size_t)nc * sizeof *out);
    int rc = 0;
    for (int64_t step = 0;; step++) {
        int64_t nf = 0;
        for (int64_t j = 0; j < nc; j++) {
            if (!m->col_integer[j] || hv->col_lower[j] == hv->col_upper[j])
                continue;
            const double f = out[j] - floor(out[j]);
            const double d = f < 0.5 ? f : 1.0 - f;
            if (d > MIP_INT_TOL)
                fr[nf++] = (mip_frac){d, j};
        }
        if (nf == 0 || step == steps) {
            rc = fix_and_solve(m, hv, out, out, work, solves_done);
            break;
        }
        qsort(fr, (size_t)nf, sizeof *fr, mip_frac_cmp);
        bool set = true;
        for (int64_t k = 0; k < (nf + 1) / 2 && set; k++) {
            const int64_t j = fr[k].col;
            double v = jm_round(out[j]);
            if (v < hv->col_lower[j])
                v = ceil(hv->col_lower[j]);
            if (v > hv->col_upper[j])
                v = floor(hv->col_upper[j]);
            set = jaos_set_col_bounds(hv, j, v, v) == JAOS_OK;
        }
        if (!set)
            break;
        budget(hv, m, *work);
        if (jaos_solve(hv) != JAOS_OK)
            break;
        *work += jaos_work_units(hv);
        (*solves_done)++;
        if (jaos_status_of(hv) != JAOS_SOLVE_OPTIMAL ||
            jaos_solution(hv, out, nullptr, nullptr, nullptr) != JAOS_OK)
            break;
    }
    free(fr);
    jaos_model_free(hv);
    return rc;
}

static bool pump_flip(const jaos_model *m, const double *x, double *rnd)
{
    const int64_t nc = m->num_col;
    int64_t chosen[MIP_PUMP_FLIPS];
    int64_t n_chosen = 0;
    bool moved = false;
    for (int64_t k = 0; k < MIP_PUMP_FLIPS; k++) {
        int64_t pick = -1;
        double far = -1.0;
        for (int64_t j = 0; j < nc; j++) {
            if (!m->col_integer[j] || !isfinite(x[j]))
                continue;
            if (m->col_upper[j] - m->col_lower[j] < 1.0 - MIP_INT_TOL)
                continue;
            bool taken = false;
            for (int64_t q = 0; q < n_chosen; q++)
                if (chosen[q] == j) {
                    taken = true;
                    break;
                }
            if (taken)
                continue;
            const double d = fabs(x[j] - rnd[j]);
            if (d > far) {
                far = d;
                pick = j;
            }
        }
        if (pick < 0)
            break;
        chosen[n_chosen++] = pick;
        const double lo = m->col_lower[pick], hi = m->col_upper[pick];
        double v = rnd[pick];
        if (isfinite(hi) && v >= hi - MIP_INT_TOL)
            v -= 1.0;
        else if (isfinite(lo) && v <= lo + MIP_INT_TOL)
            v += 1.0;
        else
            v = x[pick] >= v ? v + 1.0 : v - 1.0;
        if (v < lo || v > hi || v == rnd[pick])
            continue;
        rnd[pick] = v;
        moved = true;
    }
    return moved;
}

static inline bool pump_general_col(const jaos_model *m, int64_t j)
{
    return m->col_integer[j] &&
           m->col_upper[j] - m->col_lower[j] > 1.0 + MIP_INT_TOL;
}

static jaos_status pump_negate_quadratic(jaos_model *pv)
{
    const int64_t nq = jaos_quadratic_nz(pv);
    int64_t *r = jm_alloc_array(nq > 0 ? nq : 1, sizeof *r);
    int64_t *c = jm_alloc_array(nq > 0 ? nq : 1, sizeof *c);
    double *v = jm_alloc_array(nq > 0 ? nq : 1, sizeof *v);
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (r != nullptr && c != nullptr && v != nullptr)
        st = jaos_quadratic(pv, r, c, v);
    if (st == JAOS_OK) {
        for (int64_t p = 0; p < nq; p++)
            v[p] = -v[p];
        st = jaos_set_quadratic(pv, nq, r, c, v);
    }
    free(r);
    free(c);
    free(v);
    return st;
}

static int pump_for_point(const jaos_model *m, const jaos_model *lp,
                          const double *x, int64_t rounds, bool general,
                          double obj_decay, double *out, double *rnd,
                          double *prev, double *prev2, int64_t *work,
                          int64_t *solves_done, int64_t stop)
{
    const int64_t nc = m->num_col;
    const int64_t nr0 = lp->num_row;
    jaos_model *pv = nullptr;
    double *sol = nullptr;
    int64_t *gcol = nullptr;
    int64_t g = 0;
    if (jaos_model_copy(lp, &pv) != JAOS_OK)
        return -1;
    int rc = 0;
    if (jaos_set_objective_sense(pv, JAOS_MINIMIZE) != JAOS_OK ||
        jaos_set_objective_offset(pv, 0.0) != JAOS_OK)
        goto out_free;
    if (m->sense == JAOS_MAXIMIZE && jm_model_has_quadratic(pv) &&
        pump_negate_quadratic(pv) != JAOS_OK) {
        rc = -1;
        goto out_free;
    }
    if (general) {
        *work += nc;
        for (int64_t j = 0; j < nc; j++)
            if (pump_general_col(m, j))
                g++;
    }
    if (g > 0) {

        *work += nc;
        gcol = jm_alloc_array(g, sizeof *gcol);
        double *ac = jm_alloc_array(g, sizeof *ac);
        double *alo = jm_alloc_array(g, sizeof *alo);
        double *ahi = jm_alloc_array(g, sizeof *ahi);
        double *rlo = jm_alloc_array(2 * g, sizeof *rlo);
        double *rhi = jm_alloc_array(2 * g, sizeof *rhi);
        int64_t *rs = jm_alloc_array(2 * g + 1, sizeof *rs);
        int64_t *ri = jm_alloc_array(4 * g, sizeof *ri);
        double *rv = jm_alloc_array(4 * g, sizeof *rv);
        bool ok = gcol != nullptr && ac != nullptr && alo != nullptr &&
                  ahi != nullptr && rlo != nullptr && rhi != nullptr &&
                  rs != nullptr && ri != nullptr && rv != nullptr;
        if (ok) {
            int64_t t = 0;
            for (int64_t j = 0; j < nc; j++)
                if (pump_general_col(m, j))
                    gcol[t++] = j;
            for (int64_t q = 0; q < g; q++) {
                ac[q] = 1.0;
                alo[q] = 0.0;
                ahi[q] = INFINITY;
                rlo[2 * q] = -INFINITY;
                rhi[2 * q] = INFINITY;
                rlo[2 * q + 1] = -INFINITY;
                rhi[2 * q + 1] = INFINITY;
                rs[2 * q] = 4 * q;
                rs[2 * q + 1] = 4 * q + 2;
                ri[4 * q] = gcol[q];
                rv[4 * q] = 1.0;
                ri[4 * q + 1] = nc + q;
                rv[4 * q + 1] = -1.0;
                ri[4 * q + 2] = gcol[q];
                rv[4 * q + 2] = 1.0;
                ri[4 * q + 3] = nc + q;
                rv[4 * q + 3] = 1.0;
            }
            rs[2 * g] = 4 * g;
            ok = jaos_add_cols(pv, g, ac, alo, ahi, 0, nullptr, nullptr,
                               nullptr) == JAOS_OK &&
                 jaos_add_rows(pv, 2 * g, rlo, rhi, 4 * g, rs, ri, rv)
                     == JAOS_OK;
            if (ok)
                *work += 2 * (pv->num_nz + pv->num_col);
        }
        free(ac);
        free(alo);
        free(ahi);
        free(rlo);
        free(rhi);
        free(rs);
        free(ri);
        free(rv);
        if (!ok) {
            rc = -1;
            goto out_free;
        }
    }

    sol = out;
    if (g > 0) {
        sol = jm_alloc_array(nc + g, sizeof *sol);
        if (sol == nullptr) {
            rc = -1;
            goto out_free;
        }
    }
    double cnorm = 0.0;
    if (obj_decay > 0.0) {
        *work += nc;
        for (int64_t j = 0; j < nc; j++)
            cnorm += m->col_cost[j] * m->col_cost[j];
        cnorm = sqrt(cnorm);
    }
    const bool blend = obj_decay > 0.0 && cnorm > 0.0;
    const double sgn = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    double alpha = 1.0;
    memcpy(out, x, (size_t)(nc > 0 ? nc : 1) * sizeof *out);
    for (int64_t r = 0; r < rounds; r++) {

        *work += 2 * nc;
        bool integral = true, same1 = r > 0, same2 = r > 1;
        for (int64_t j = 0; j < nc; j++) {
            if (!m->col_integer[j] || !isfinite(out[j])) {
                rnd[j] = out[j];
                if (m->col_integer[j])
                    integral = false;
                continue;
            }
            double v = jm_round(out[j]);
            if (v < m->col_lower[j])
                v = ceil(m->col_lower[j]);
            if (v > m->col_upper[j])
                v = floor(m->col_upper[j]);
            if (fabs(out[j] - v) > MIP_INT_TOL)
                integral = false;
            if (r > 0 && v != prev[j])
                same1 = false;
            if (r > 1 && v != prev2[j])
                same2 = false;
            rnd[j] = v;
        }
        if (integral) {
            rc = 1;
            break;
        }

        memcpy(prev2, prev, (size_t)(nc > 0 ? nc : 1) * sizeof *prev2);
        memcpy(prev, rnd, (size_t)(nc > 0 ? nc : 1) * sizeof *prev);
        if (same1 || same2) {

            *work += MIP_PUMP_FLIPS * nc;
            if (!pump_flip(m, out, rnd))
                break;
        }
        if (g > 0) {

            *work += 2 * g;
            for (int64_t q = 0; q < g; q++) {
                const double r = rnd[gcol[q]];
                const double lo = isfinite(r) ? r : -INFINITY;
                const double hi = isfinite(r) ? r : INFINITY;
                if (jaos_set_row_bounds(pv, nr0 + 2 * q, -INFINITY, hi)
                        != JAOS_OK ||
                    jaos_set_row_bounds(pv, nr0 + 2 * q + 1, lo, INFINITY)
                        != JAOS_OK)
                    goto out_free;
            }
        }
        double factor = 0.0, a = 0.0;
        if (blend) {

            *work += nc;
            alpha *= obj_decay;
            a = alpha;
            int64_t terms = g;
            for (int64_t j = 0; j < nc; j++) {
                if (!m->col_integer[j])
                    continue;
                if (general && pump_general_col(m, j))
                    continue;
                if ((isfinite(m->col_lower[j]) &&
                     rnd[j] <= m->col_lower[j] + MIP_INT_TOL) ||
                    (isfinite(m->col_upper[j]) &&
                     rnd[j] >= m->col_upper[j] - MIP_INT_TOL))
                    terms++;
            }
            factor = a * sqrt((double)terms) / cnorm;
        }
        for (int64_t j = 0; j < nc; j++) {
            double d = 0.0;
            if (m->col_integer[j] && !(general && pump_general_col(m, j))) {
                if (isfinite(m->col_lower[j]) &&
                    rnd[j] <= m->col_lower[j] + MIP_INT_TOL)
                    d = 1.0;
                else if (isfinite(m->col_upper[j]) &&
                         rnd[j] >= m->col_upper[j] - MIP_INT_TOL)
                    d = -1.0;
            }
            const double c = (1.0 - a) * d + factor * sgn * m->col_cost[j];
            if (jaos_set_col_cost(pv, j, c) != JAOS_OK)
                goto out_free;
        }
        if (blend && g > 0) {
            *work += g;
            for (int64_t q = 0; q < g; q++)
                if (jaos_set_col_cost(pv, nc + q, 1.0 - a) != JAOS_OK)
                    goto out_free;
        }
        if (!heur_budget(pv, m, *work, stop))
            break;
        if (jaos_solve(pv) != JAOS_OK)
            break;
        *work += jaos_work_units(pv);
        (*solves_done)++;
        if (jaos_status_of(pv) != JAOS_SOLVE_OPTIMAL)
            break;
        if (jaos_solution(pv, sol, nullptr, nullptr, nullptr) != JAOS_OK)
            break;
        if (g > 0)
            memcpy(out, sol, (size_t)nc * sizeof *out);
    }
out_free:
    if (g > 0)
        free(sol);
    free(gcol);
    jaos_model_free(pv);
    return rc;
}

static bool rounded_point(const jaos_model *m, const double *x, double *xr,
                          double *ra, double *obj)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double tol = jm_primal_tolerance(m);
    for (int64_t j = 0; j < nc; j++) {
        double v = m->col_integer[j] ? jm_round(x[j]) : x[j];
        const bool semi = semi_live(m, j);
        if (semi && v < m->col_lower[j] - tol) {
            const double l = m->col_lower[j];
            if (v <= 0.5 * l)
                v = 0.0;
            else
                v = m->col_integer[j] ? ceil(l) : l;
        }
        if (!(semi && v == 0.0) &&
            (v < m->col_lower[j] - tol || v > m->col_upper[j] + tol))
            return false;
        xr[j] = v;
    }
    for (int64_t i = 0; i < nr; i++)
        ra[i] = 0.0;
    double z = m->obj_offset;
    for (int64_t j = 0; j < nc; j++) {
        const double v = xr[j];
        if (v == 0.0)
            continue;
        z += m->col_cost[j] * v;
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0)
            z += (0.5 * m->col_quad[j] * v) * v;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            ra[m->a_index[k]] += m->a_value[k] * v;
    }
    for (int64_t j = 0; m->q_start != nullptr && j < nc; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++)
            z += m->q_value[p] * xr[m->q_index[p]] * xr[j];
    for (int64_t i = 0; i < nr; i++)
        if (!ind_inactive(m, xr, i) &&
            (ra[i] < m->row_lower[i] - tol || ra[i] > m->row_upper[i] + tol))
            return false;
    if (sos_violated(m, xr, 0, nullptr, nullptr) >= 0)
        return false;
    *obj = z;
    return true;
}

static bool incumbent_take_point(incumbent *inc, const jaos_model *lp,
                                 const jaos_model *m, const double *xr,
                                 const double *ra, double obj, double key)
{
    if (!incumbent_take(inc, lp, m->num_row, key))
        return false;
    const int64_t nc = m->num_col, nr = m->num_row;
    if (nc > 0)
        memcpy(inc->x, xr, (size_t)nc * sizeof *inc->x);
    if (nr > 0)
        memcpy(inc->ra, ra, (size_t)nr * sizeof *inc->ra);
    inc->obj = obj;
    return true;
}

enum {
    GH_ZI,
    GH_CROSS,
    GH_MUT,
    GH_DINS,
    GH_DIVE,
    GH_AIM,
    GH_HOLD,
    GH_N
};

constexpr int GH_PHASES = 6;

typedef struct {
    bool ready, have_root;
    double *xroot, *act;
    int64_t calls[GH_N], points[GH_N], spent[GH_N], last[GH_N];
    int64_t cross_spent, cross_last;
    double cross_sig;
    bool cross_seen;
    int64_t sub_spent, sub_last, dive_spent, dive_last;
    bool fresh, aim_out;
    double aim_at;
    rcost rc;
    int64_t aim_spent, aim_room;
    int64_t *hold, hold_n;
    bool hold_seen;
    uint64_t rng;
} ghstate;

static const char *gh_name(int h)
{
    switch (h) {
    case GH_ZI: return "ZI rounding";
    case GH_CROSS: return "crossover over the pool";
    case GH_MUT: return "mutation of the incumbent";
    case GH_DINS: return "a sub-MIP boxed by the incumbent's distances";
    case GH_DIVE: return "a dive that propagates its roundings";
    case GH_AIM: return "a search for a point at the bound";
    case GH_HOLD: return "a sub-MIP that holds the columns most rows hang on";
    }
    return "";
}

static void gh_free(ghstate *g)
{
    free(g->xroot);
    free(g->act);
    free(g->hold);
    free(g->rc.d);
}

static bool gh_ready(const jaos_model *m, ghstate *g)
{
    if (g->ready)
        return true;
    const int64_t nc = m->num_col, nr = m->num_row;
    g->xroot = jm_alloc_array(nc > 0 ? nc : 1, sizeof *g->xroot);
    g->act = jm_alloc_array(nr > 0 ? nr : 1, sizeof *g->act);
    if (g->xroot == nullptr || g->act == nullptr)
        return false;
    g->rng = 0x9E3779B97F4A7C15u;
    g->ready = true;
    return true;
}

static int zi_for_point(const jaos_model *m, const double *x,
                        const double *rowact, double sigma, double *out,
                        double *act, int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const double tol = 0.5 * jm_primal_tolerance(m);
    int64_t ops = nc, nfrac = 0;
    for (int64_t j = 0; j < nc; j++) {
        out[j] = x[j];
        if (!m->col_integer[j] || fabs(x[j] - jm_round(x[j])) <= MIP_INT_TOL)
            continue;
        if (semi_live(m, j)) {
            *work += ops;
            return 0;
        }
        nfrac++;
    }
    if (nfrac == 0) {
        *work += ops;
        return 0;
    }
    if (rowact != nullptr) {
        if (nr > 0)
            memcpy(act, rowact, (size_t)nr * sizeof *act);
        ops += nr;
    } else {
        for (int64_t i = 0; i < nr; i++)
            act[i] = 0.0;
        for (int64_t j = 0; j < nc; j++) {
            if (out[j] == 0.0)
                continue;
            for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
                act[m->a_index[k]] += m->a_value[k] * out[j];
        }
        ops += nr + m->num_nz;
    }
    for (int64_t pass = 0; pass < MIP_ZI_PASSES && nfrac > 0; pass++) {
        bool moved = false;
        for (int64_t j = 0; j < nc; j++) {
            if (!m->col_integer[j])
                continue;
            const double v = out[j], fl = floor(v), f = v - fl;
            if (f <= MIP_INT_TOL || f >= 1.0 - MIP_INT_TOL)
                continue;
            double up = fmax(m->col_upper[j] - v, 0.0);
            double dn = fmax(v - m->col_lower[j], 0.0);
            for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
                const int64_t i = m->a_index[k];
                const double a = m->a_value[k];
                const double hi = fmax(m->row_upper[i] + tol - act[i], 0.0);
                const double lo = fmax(act[i] - m->row_lower[i] + tol, 0.0);
                if (a > 0.0) {
                    up = fmin(up, hi / a);
                    dn = fmin(dn, lo / a);
                } else if (a < 0.0) {
                    up = fmin(up, lo / -a);
                    dn = fmin(dn, hi / -a);
                }
            }
            ops += m->a_start[j + 1] - m->a_start[j];
            const double tu = up >= 1.0 - f ? fl + 1.0 : v + up;
            const double td = dn >= f ? fl : v - dn;
            const double z0 = f < 1.0 - f ? f : 1.0 - f;
            const double zu = fmin(tu - fl, fl + 1.0 - tu);
            const double zd = fmin(td - fl, fl + 1.0 - td);
            double t;
            if (zu < zd)
                t = tu;
            else if (zd < zu)
                t = td;
            else {
                const double c = sigma * m->col_cost[j];
                const double cu = c * (tu - v), cd = c * (td - v);
                t = cu < cd ? tu : cd < cu ? td : f >= 0.5 ? tu : td;
            }
            const double z = t == tu ? zu : zd;
            if (!(z < z0))
                continue;
            for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
                act[m->a_index[k]] += m->a_value[k] * (t - v);
            ops += m->a_start[j + 1] - m->a_start[j];
            out[j] = t;
            moved = true;
            if (z <= MIP_INT_TOL)
                nfrac--;
        }
        if (!moved)
            break;
    }
    *work += ops;
    return nfrac == 0;
}

static int cross_for_point(const jaos_model *m, const double *ilo,
                           const double *ihi, const double *pool, int64_t k,
                           double incobj, int64_t limit, int64_t *work,
                           double *out, sub_crew *crew)
{
    const int64_t nc = m->num_col;
    jaos_model *sub = nullptr;
    if (jaos_model_copy(m, &sub) != JAOS_OK)
        return -1;
    int got = 0;
    int64_t nint = 0, nfix = 0;
    *work += k * nc;
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j] || semi_live(m, j))
            continue;
        nint++;
        double lo = ilo[j], hi = ihi[j];
        const double v = jm_round(pool[j]);
        bool same = true;
        for (int64_t p = 1; p < k && same; p++)
            same = jm_round(pool[p * nc + j]) == v;
        if (same && v >= lo && v <= hi) {
            lo = hi = v;
            nfix++;
        }
        if (jaos_set_col_bounds(sub, j, lo, hi) != JAOS_OK) {
            got = -1;
            goto out;
        }
    }
    if (nint == 0 || nfix == nint ||
        (double)nfix < MIP_CROSS_FIXED * (double)nint)
        goto out;
    got = submip_run(m, &sub, incobj, limit, work, out, crew, AHEAD_CROSS);
out:
    jaos_model_free(sub);
    return got;
}

static int mut_for_point(const jaos_model *m, const double *ilo,
                         const double *ihi, const double *xinc, double incobj,
                         uint64_t *rng, int64_t limit, int64_t *work,
                         double *out, sub_crew *crew)
{
    const int64_t nc = m->num_col;
    jaos_model *sub = nullptr;
    if (jaos_model_copy(m, &sub) != JAOS_OK)
        return -1;
    int got = 0;
    int64_t nint = 0, nfix = 0;
    const uint64_t cut = (uint64_t)(MIP_MUT_FIXED * 1048576.0);
    *work += nc;
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j] || semi_live(m, j))
            continue;
        nint++;
        double lo = ilo[j], hi = ihi[j];
        const double v = jm_round(xinc[j]);
        if ((sw_next(rng) >> 20) % 1048576u < cut && v >= lo && v <= hi) {
            lo = hi = v;
            nfix++;
        }
        if (jaos_set_col_bounds(sub, j, lo, hi) != JAOS_OK) {
            got = -1;
            goto out;
        }
    }
    if (nint == 0 || nfix == nint)
        goto out;
    got = submip_run(m, &sub, incobj, limit, work, out, crew, AHEAD_MUT);
out:
    jaos_model_free(sub);
    return got;
}

static int dins_for_point(const jaos_model *m, const double *ilo,
                          const double *ihi, const double *xinc,
                          double incobj, const double *x, const double *xroot,
                          int64_t limit, int64_t *work, double *out,
                          sub_crew *crew)
{
    const int64_t nc = m->num_col;
    jaos_model *sub = nullptr;
    if (jaos_model_copy(m, &sub) != JAOS_OK)
        return -1;
    int got = 0;
    int64_t nint = 0, nfix = 0;
    *work += nc;
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j] || semi_live(m, j))
            continue;
        nint++;
        const double v = jm_round(xinc[j]);
        const double d = fabs(v - x[j]);
        double lo = ilo[j], hi = ihi[j];
        if (d < 0.5 && fabs(v - xroot[j]) < 0.5) {
            lo = hi = v;
        } else {
            const double r = ceil(d - MIP_INT_TOL);
            lo = fmax(lo, v - r);
            hi = fmin(hi, v + r);
        }
        if (!(v >= ilo[j] && v <= ihi[j]) || lo > hi) {
            lo = ilo[j];
            hi = ihi[j];
        }
        nfix += lo == hi;
        if (jaos_set_col_bounds(sub, j, lo, hi) != JAOS_OK) {
            got = -1;
            goto out;
        }
    }
    if (nint == 0 || nfix == nint ||
        (double)nfix < MIP_SUBMIP_FIXED * (double)nint)
        goto out;
    got = submip_run(m, &sub, incobj, limit, work, out, crew, AHEAD_MUT);
out:
    jaos_model_free(sub);
    return got;
}

static int prop_dive(const jaos_model *m, const jaos_model *lp,
                     const double *x0, double sigma, double bar, int64_t limit,
                     double *x, int64_t *work, int64_t *solves);

static bool hold_find(const jaos_model *m, ghstate *g)
{
    const int64_t nc = m->num_col;
    const double rows = MIP_HOLD_ROWS * (double)m->num_row;
    const double most = MIP_HOLD_COLS * (double)nc;
    g->hold_seen = true;
    g->hold = jm_alloc_array((int64_t)most + 1, sizeof *g->hold);
    if (g->hold == nullptr)
        return false;
    int64_t n = 0;
    for (int64_t j = 0; j < nc; j++) {
        const bool fits =
            !m->col_integer[j] && m->col_cost[j] == 0.0 &&
            m->col_lower[j] < m->col_upper[j] &&
            (m->col_semi == nullptr || !m->col_semi[j]) &&
            (double)(m->a_start[j + 1] - m->a_start[j]) >= rows;
        if (!fits)
            continue;
        if ((double)(n + 1) > most)
            return true;
        g->hold[n++] = j;
    }
    g->hold_n = n;
    return true;
}

static int hold_for_point(const jaos_model *m, const double *ilo,
                          const double *ihi, const ghstate *g, const double *x,
                          double incobj, int64_t limit, int64_t *work,
                          double *out)
{
    jaos_model *sub = nullptr;
    if (jaos_model_copy(m, &sub) != JAOS_OK)
        return -1;
    int got = -1;
    *work += m->num_nz + m->num_col;
    for (int64_t j = 0; j < m->num_col; j++)
        if (m->col_integer[j] && !semi_live(m, j) &&
            jaos_set_col_bounds(sub, j, ilo[j], ihi[j]) != JAOS_OK)
            goto out;
    for (int64_t k = 0; k < g->hold_n; k++) {
        const int64_t j = g->hold[k];
        const double v = fmin(fmax(x[j], m->col_lower[j]), m->col_upper[j]);
        if (jaos_set_col_bounds(sub, j, v, v) != JAOS_OK)
            goto out;
    }
    got = submip_run(m, &sub, incobj, limit, work, out, nullptr, AHEAD_RINS);
out:
    jaos_model_free(sub);
    return got;
}

static int gh_pick(const ghstate *g, const int *cand, int n)
{
    int64_t total = 0;
    for (int t = 0; t < n; t++)
        total += g->calls[cand[t]];
    const double reach = sqrt((double)total + 1.0);
    int best = -1;
    double bs = 0.0;
    for (int t = 0; t < n; t++) {
        const int h = cand[t];
        const double s = (MIP_GH_REWARD * (double)g->points[h] + 1.0 + reach) /
                         ((double)g->calls[h] + 1.0);
        if (best < 0 || s > bs) {
            best = h;
            bs = s;
        }
    }
    return best;
}

static int gh_for_point(const jaos_model *m, const jaos_model *lp,
                        ghstate *g, int phase, int64_t nodes, const double *x,
                        const double *xinc, double sigma, double incobj,
                        const double *pool,
                        const double *pool_key, int64_t pool_n,
                        const double *ilo, const double *ihi, double *out,
                        int64_t *work, int64_t *solves, int *which,
                        sub_crew *crew, double aim, double step)
{
    if (!gh_ready(m, g))
        return -1;
    if (phase == 0 && !m->cfg.no_aim && (nodes == 1 || g->fresh) &&
        rcost_keep(m, lp, sigma, &g->rc) != JAOS_OK)
        return -1;
    if (phase == 0) {
        if (!(m->cfg.mip_zi_round_set ? m->cfg.mip_zi_round : MIP_ZI_ROUND))
            return 0;
        if (g->calls[GH_ZI] - g->last[GH_ZI] >= MIP_ZI_TRIAL)
            return 0;
        *which = GH_ZI;
        g->calls[GH_ZI]++;
        const int64_t before = *work;
        const bool held = lp->solve_status == JAOS_SOLVE_OPTIMAL &&
                          lp->sol_row != nullptr &&
                          lp->num_row >= m->num_row;
        const int got = zi_for_point(m, x, held ? lp->sol_row : nullptr,
                                     sigma, out, g->act, work);
        g->spent[GH_ZI] += *work - before;
        return got;
    }
    if (m->cfg.mip_sub)
        return 0;
    if (nodes == 1 && !g->have_root) {
        if (m->num_col > 0)
            memcpy(g->xroot, x, (size_t)m->num_col * sizeof *g->xroot);
        g->have_root = true;
    }
    if (phase == 4) {
        if (!g->hold_seen && !hold_find(m, g))
            return -1;
        const int64_t room = (int64_t)(MIP_HOLD_SHARE * (double)*work) -
                             g->spent[GH_HOLD];
        if (g->hold_n == 0 || room <= 0 ||
            g->calls[GH_HOLD] - g->last[GH_HOLD] >= MIP_HOLD_TRIAL)
            return 0;
        *which = GH_HOLD;
        g->calls[GH_HOLD]++;
        const int64_t from = *work;
        const int found =
            hold_for_point(m, ilo, ihi, g, x, incobj, room, work, out);
        g->spent[GH_HOLD] += *work - from;
        return found;
    }
    if (phase == GH_PHASES - 1) {
        const int64_t room = (int64_t)(MIP_AIM_SHARE * (double)*work) -
                             g->aim_spent;
        const bool again = g->aim_room > 0 && aim == g->aim_at;
        if (m->cfg.no_aim || !(aim < INFINITY) || room <= 0 ||
            (again && (g->aim_out || room < 2 * g->aim_room)))
            return 0;
        g->aim_at = aim;
        g->aim_room = room;
        *which = GH_AIM;
        g->calls[GH_AIM]++;
        const int64_t from = *work;
        jaos_solve_status how;
        const int found = aim_for_point(m, ilo, ihi, &g->rc, sigma, aim, step,
                                        g->aim_room, work, out, &how);
        g->aim_out = how == JAOS_SOLVE_INFEASIBLE;
        g->aim_spent += *work - from;
        g->spent[GH_AIM] += *work - from;
        return found;
    }
    if (phase == 1) {
        const int64_t room = (int64_t)(MIP_PDIVE_SHARE * (double)*work) -
                             g->dive_spent + 1;
        if (!g->fresh && (nodes - g->dive_last < MIP_PDIVE_EVERY || room <= 1))
            return 0;
        const int64_t from = *work;
        *which = GH_DIVE;
        g->calls[GH_DIVE]++;
        const int found = prop_dive(
            m, lp, x, sigma, sigma * incobj,
            g->fresh ? (int64_t)(MIP_SUBMIP_ROOT * (double)*work) + 1 : room,
            out, work, solves);
        g->fresh = false;
        g->dive_last = nodes;
        g->dive_spent += *work - from;
        g->spent[GH_DIVE] += *work - from;
        return found;
    }
    if (xinc == nullptr)
        return 0;
    const int64_t before = *work;
    int got = 0;
    const int slot = phase == 2 ? AHEAD_CROSS : AHEAD_MUT;
    if (crew->of[slot].sub != nullptr) {
        if (!sub_ahead_due(crew, slot))
            return 0;
        *which = crew->of[slot].which;
        got = sub_ahead_take(crew, slot, m->num_col, work, out);
        *(phase == 2 ? &g->cross_spent : &g->sub_spent) += *work - before;
        g->spent[*which] += *work - before;
        return got;
    }
    if (phase == 2) {
        if (pool_n < 2)
            return 0;
        const int64_t k = pool_n < MIP_CROSS_SOLS ? pool_n : MIP_CROSS_SOLS;
        double sig = (double)pool_n;
        for (int64_t p = 0; p < k; p++)
            sig += pool_key[p] * (double)(p + 1);
        if (g->cross_seen && sig == g->cross_sig)
            return 0;
        if (nodes > 1 && (nodes - g->cross_last < MIP_CROSS_EVERY ||
                          !((double)g->cross_spent <
                            MIP_CROSS_SHARE * (double)*work)))
            return 0;
        g->cross_seen = true;
        g->cross_sig = sig;
        g->cross_last = nodes;
        *which = GH_CROSS;
        const int64_t room =
            nodes == 1 ? (int64_t)(MIP_SUBMIP_ROOT * (double)*work) + 1
                       : (int64_t)(MIP_CROSS_SHARE * (double)*work) -
                             g->cross_spent + 1;
        got = cross_for_point(m, ilo, ihi, pool, k, incobj, room, work, out,
                              crew);
        g->cross_spent += *work - before;
    } else {
        if (nodes < 2 || nodes - g->sub_last < MIP_MUT_EVERY ||
            !((double)g->sub_spent < MIP_MUT_SHARE * (double)*work))
            return 0;
        int cand[2], nk = 0;
        cand[nk++] = GH_MUT;
        if (g->have_root)
            cand[nk++] = GH_DINS;
        const int h = gh_pick(g, cand, nk);
        g->sub_last = nodes;
        *which = h;
        const int64_t room =
            (int64_t)(MIP_MUT_SHARE * (double)*work) - g->sub_spent + 1;
        got = h == GH_MUT
            ? mut_for_point(m, ilo, ihi, xinc, incobj, &g->rng, room, work,
                            out, crew)
            : dins_for_point(m, ilo, ihi, xinc, incobj, x, g->xroot, room,
                             work, out, crew);
        g->sub_spent += *work - before;
    }
    crew->of[slot].which = *which;
    g->calls[*which]++;
    g->spent[*which] += *work - before;
    return got;
}

constexpr int64_t MIP_LOG_EVERY = 100;

typedef struct {
    int64_t *start, *idx;
    double *val, *lo, *up;
    int64_t n, nnz;
    int64_t cap_start, cap_idx, cap_val, cap_lo, cap_up;
    int64_t nc;
    double *sol;
    int64_t cap_sol;
    bool has_sol;
    int64_t sol_seq;
    int64_t spent;
} rowbuf;

static int64_t mp_user_ncol(const jaos_model *m);
static const double *mp_user_point(const jaos_model *m, const double *x);
static int64_t mp_user_col(const jaos_model *m, int64_t k);
static int64_t mp_copy_col(const jaos_model *m, int64_t j);
static void mp_rows_to_copy(const jaos_model *m, rowbuf *rb, int64_t from);
static void mp_sol_to_copy(const jaos_model *m, rowbuf *rb);

typedef struct {
    rowbuf rb, log;
    int64_t logn, caught;
    int64_t fired, rows, rejected, steered, handed, refused;
} steer;

enum { STEER_ERR = -1, STEER_OK = 0, STEER_REJECT = 1, STEER_STOP = 2 };

constexpr int64_t MIP_STEER_ROUNDS = 1000;

jaos_status jaos_node_add_row(jaos_node *ev, int64_t nnz, const int64_t *index,
                              const double *value, double lower, double upper)
{
    if (ev == nullptr || ev->internal == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    rowbuf *rb = ev->internal;
    if (nnz < 0 || (nnz > 0 && (index == nullptr || value == nullptr)) ||
        isnan(lower) || isnan(upper) || lower > upper ||
        lower == INFINITY || upper == -INFINITY)
        return JAOS_ERR_INVALID_INPUT;
    for (int64_t k = 0; k < nnz; k++)
        if (index[k] < 0 || index[k] >= rb->nc || !isfinite(value[k]))
            return JAOS_ERR_INVALID_INPUT;
    if (!JM_GROW(rb->start, rb->cap_start, rb->n + 2) ||
        !JM_GROW(rb->lo, rb->cap_lo, rb->n + 1) ||
        !JM_GROW(rb->up, rb->cap_up, rb->n + 1) ||
        !JM_GROW(rb->idx, rb->cap_idx, rb->nnz + nnz) ||
        !JM_GROW(rb->val, rb->cap_val, rb->nnz + nnz))
        return JAOS_ERR_OUT_OF_MEMORY;
    rb->start[rb->n] = rb->nnz;
    for (int64_t k = 0; k < nnz; k++) {
        rb->idx[rb->nnz] = index[k];
        rb->val[rb->nnz] = value[k];
        rb->nnz++;
    }
    rb->lo[rb->n] = lower;
    rb->up[rb->n] = upper;
    rb->n++;
    rb->start[rb->n] = rb->nnz;
    return JAOS_OK;
}

void jm_node_spend(jaos_node *ev, int64_t work)
{
    rowbuf *const rb = ev->internal;
    rb->spent += work;
}

jaos_status jaos_node_add_solution(jaos_node *ev, int64_t num_col,
                                   const double *col_value)
{
    if (ev == nullptr || ev->internal == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    rowbuf *rb = ev->internal;
    if (num_col != rb->nc || (num_col > 0 && col_value == nullptr))
        return JAOS_ERR_INVALID_INPUT;
    for (int64_t j = 0; j < num_col; j++)
        if (!isfinite(col_value[j]))
            return JAOS_ERR_INVALID_INPUT;
    if (!JM_GROW(rb->sol, rb->cap_sol, num_col > 0 ? num_col : 1))
        return JAOS_ERR_OUT_OF_MEMORY;
    if (num_col > 0)
        memcpy(rb->sol, col_value, (size_t)num_col * sizeof *rb->sol);
    rb->has_sol = true;
    rb->sol_seq++;
    return JAOS_OK;
}

static void rowbuf_rows_free(rowbuf *rb)
{
    free(rb->start); free(rb->idx); free(rb->val);
    free(rb->lo); free(rb->up); free(rb->sol);
    memset(rb, 0, sizeof *rb);
}

static void steer_free(steer *sw)
{
    rowbuf_rows_free(&sw->rb);
    rowbuf_rows_free(&sw->log);
}

static bool rowbuf_take(rowbuf *dst, const rowbuf *src)
{
    if (!JM_GROW(dst->start, dst->cap_start, dst->n + src->n + 1) ||
        !JM_GROW(dst->lo, dst->cap_lo, dst->n + src->n) ||
        !JM_GROW(dst->up, dst->cap_up, dst->n + src->n) ||
        !JM_GROW(dst->idx, dst->cap_idx, dst->nnz + src->nnz) ||
        !JM_GROW(dst->val, dst->cap_val, dst->nnz + src->nnz))
        return false;
    for (int64_t r = 0; r < src->n; r++) {
        dst->start[dst->n + r] = dst->nnz + src->start[r];
        dst->lo[dst->n + r] = src->lo[r];
        dst->up[dst->n + r] = src->up[r];
    }
    if (src->nnz > 0) {
        memcpy(dst->idx + dst->nnz, src->idx,
               (size_t)src->nnz * sizeof *dst->idx);
        memcpy(dst->val + dst->nnz, src->val,
               (size_t)src->nnz * sizeof *dst->val);
    }
    dst->n += src->n;
    dst->nnz += src->nnz;
    dst->start[dst->n] = dst->nnz;
    return true;
}

static jaos_status log_add_rows(jaos_model *lp, const rowbuf *log,
                                int64_t from, int64_t *nnz)
{
    *nnz = 0;
    const int64_t n = log->n - from;
    if (n <= 0)
        return JAOS_OK;
    const int64_t p0 = log->start[from];
    *nnz = log->start[log->n] - p0;
    int64_t *start = jm_alloc_array(n + 1, sizeof *start);
    if (start == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t r = 0; r <= n; r++)
        start[r] = log->start[from + r] - p0;
    const jaos_status st = jaos_add_rows(lp, n, log->lo + from, log->up + from,
                                         *nnz, start,
                                         *nnz > 0 ? log->idx + p0 : nullptr,
                                         *nnz > 0 ? log->val + p0 : nullptr);
    free(start);
    return st;
}

static jaos_status pos_catch_up(const jaos_model *m, jaos_model *lp,
                                const rowbuf *log, const cutbuf *pool,
                                const cutlist *in_copy, int64_t *nfixed,
                                int64_t *nperm, int64_t *logn, int64_t *work)
{
    if (*logn >= log->n)
        return JAOS_OK;
    jaos_status st = JAOS_OK;
    if (in_copy->n > 0) {
        int64_t *del = jm_alloc_array(in_copy->n, sizeof *del);
        if (del == nullptr)
            return JAOS_ERR_OUT_OF_MEMORY;
        for (int64_t k = 0; k < in_copy->n; k++)
            del[k] = *nfixed + k;
        st = jaos_delete_rows(lp, in_copy->n, del);
        free(del);
        if (st != JAOS_OK)
            return st;
    }
    int64_t nnz = 0;
    st = log_add_rows(lp, log, *logn, &nnz);
    if (st != JAOS_OK)
        return st;
    *nfixed = lp->num_row;
    *nperm = lp->num_row;
    *logn = log->n;
    if (in_copy->n > 0) {
        st = pool_add(lp, pool, in_copy->v, in_copy->n);
        if (st != JAOS_OK)
            return st;
    }
    *work += nnz + m->num_col;
    return JAOS_OK;
}

static bool steer_breaks(const jaos_model *m, const rowbuf *rb,
                         const double *x)
{
    const double tol = jm_primal_tolerance(m);
    for (int64_t r = 0; r < rb->n; r++) {
        double act = 0.0;
        for (int64_t p = rb->start[r]; p < rb->start[r + 1]; p++)
            act += rb->val[p] * x[rb->idx[p]];
        if (act < rb->lo[r] - tol * (1.0 + fabs(rb->lo[r])) ||
            act > rb->up[r] + tol * (1.0 + fabs(rb->up[r])))
            return true;
    }
    return false;
}

static jaos_status steer_flush(const jaos_model *m, jaos_model *lp, steer *sw,
                               const cutbuf *pool, const cutlist *in_copy,
                               int64_t *nfixed, int64_t *nperm,
                               const double *x, bool *violated, int64_t *work)
{
    rowbuf *rb = &sw->rb;
    *violated = false;
    if (rb->n == 0)
        return JAOS_OK;
    *violated = x != nullptr && steer_breaks(m, rb, x);
    jaos_status st = JAOS_OK;
    if (in_copy->n > 0) {
        int64_t *del = jm_alloc_array(in_copy->n, sizeof *del);
        if (del == nullptr)
            return JAOS_ERR_OUT_OF_MEMORY;
        for (int64_t k = 0; k < in_copy->n; k++)
            del[k] = *nfixed + k;
        st = jaos_delete_rows(lp, in_copy->n, del);
        free(del);
        if (st != JAOS_OK)
            return st;
    }
    int64_t behind = 0;
    if (sw->logn < sw->log.n)
        sw->caught++;
    st = log_add_rows(lp, &sw->log, sw->logn, &behind);
    if (st != JAOS_OK)
        return st;
    st = jaos_add_rows(lp, rb->n, rb->lo, rb->up, rb->nnz, rb->start, rb->idx,
                       rb->val);
    if (st != JAOS_OK)
        return st;
    if (!rowbuf_take(&sw->log, rb))
        return JAOS_ERR_OUT_OF_MEMORY;
    sw->logn = sw->log.n;
    *nfixed = lp->num_row;
    *nperm = lp->num_row;
    if (in_copy->n > 0) {
        st = pool_add(lp, pool, in_copy->v, in_copy->n);
        if (st != JAOS_OK)
            return st;
    }
    *work += behind + rb->nnz + m->num_col;
    sw->rows += rb->n;
    rb->n = rb->nnz = 0;
    if (x != nullptr && !*violated) {
        budget(lp, m, *work);
        const jaos_status rs = jaos_solve(lp);
        if (rs != JAOS_OK)
            return rs;
        *work += jaos_work_units(lp);
        if (jaos_status_of(lp) != JAOS_SOLVE_OPTIMAL)
            *violated = true;
    }
    return JAOS_OK;
}


typedef struct {
    int64_t s;
    double d;
} pentry;

typedef struct {
    int64_t cap, n, nc;
    int64_t *len, *used;
    int64_t **col;
    double **val;
    double *base, *act, **pot;
    pentry **cidx;
    int64_t *ccnt, *ccap;
    double *slo, *shi;
    int64_t *tlist;
    bool *tin;
    int64_t tn;
    int64_t *stamp, *wla, *wlb, *ver;
    int64_t wn, epoch;
    int64_t reread;
    int64_t made, pruned, fixed, replaced, refused, work, shrunk;
    int64_t wnodes, wwork, wlpw, wlps;
    bool off, decided;
} proofs;

static void proofs_free(proofs *p)
{
    for (int64_t s = 0; s < p->n; s++) {
        free(p->col[s]);
        free(p->val[s]);
        free(p->pot[s]);
    }
    for (int64_t j = 0; p->cidx != nullptr && j < p->nc; j++)
        free(p->cidx[j]);
    free(p->len); free(p->used); free(p->col); free(p->val); free(p->base);
    free(p->act); free(p->pot); free(p->cidx); free(p->ccnt); free(p->ccap);
    free(p->slo); free(p->shi); free(p->tlist); free(p->tin);
    free(p->stamp); free(p->wla); free(p->wlb); free(p->ver);
    p->len = p->used = nullptr;
    p->col = nullptr;
    p->val = p->pot = nullptr;
    p->base = p->act = p->slo = p->shi = nullptr;
    p->cidx = nullptr;
    p->ccnt = p->ccap = p->tlist = nullptr;
    p->tin = nullptr;
    p->stamp = p->wla = p->wlb = p->ver = nullptr;
    p->n = p->tn = p->wn = 0;
}

static bool proofs_init(proofs *p, int64_t nc, const double *ilo,
                        const double *ihi)
{
    const int64_t c = p->cap > 0 ? p->cap : 1, w = nc > 0 ? nc : 1;
    p->nc = nc;
    p->len = jm_alloc_array(c, sizeof *p->len);
    p->used = jm_alloc_array(c, sizeof *p->used);
    p->col = calloc((size_t)c, sizeof *p->col);
    p->val = calloc((size_t)c, sizeof *p->val);
    p->pot = calloc((size_t)c, sizeof *p->pot);
    p->base = jm_alloc_array(c, sizeof *p->base);
    p->act = jm_alloc_array(c, sizeof *p->act);
    p->stamp = calloc((size_t)c, sizeof *p->stamp);
    p->ver = calloc((size_t)c, sizeof *p->ver);
    p->wla = jm_alloc_array(c, sizeof *p->wla);
    p->wlb = jm_alloc_array(c, sizeof *p->wlb);
    p->epoch = 1;
    p->cidx = calloc((size_t)w, sizeof *p->cidx);
    p->ccnt = calloc((size_t)w, sizeof *p->ccnt);
    p->ccap = calloc((size_t)w, sizeof *p->ccap);
    p->slo = jm_alloc_array(w, sizeof *p->slo);
    p->shi = jm_alloc_array(w, sizeof *p->shi);
    p->tlist = jm_alloc_array(w, sizeof *p->tlist);
    p->tin = calloc((size_t)w, sizeof *p->tin);
    if (!p->len || !p->used || !p->col || !p->val || !p->pot || !p->base ||
        !p->act || !p->stamp || !p->ver || !p->wla || !p->wlb || !p->cidx ||
        !p->ccnt || !p->ccap || !p->slo || !p->shi || !p->tlist || !p->tin)
        return false;
    for (int64_t j = 0; j < nc; j++) {
        p->slo[j] = ilo[j];
        p->shi[j] = ihi[j];
    }
    return true;
}

static int pot_cmp(const void *a, const void *b)
{
    const double *x = a, *y = b;
    if (x[0] != y[0])
        return x[0] > y[0] ? -1 : 1;
    return x[1] < y[1] ? -1 : x[1] > y[1] ? 1 : 0;
}

static double proof_term(double d, double lo, double hi)
{
    return d > 0.0 ? d * lo : d * hi;
}

static void proof_read(proofs *p, int64_t s)
{
    double a = p->base[s];
    for (int64_t t = 0; t < p->len[s]; t++) {
        const int64_t j = p->col[s][t];
        a += proof_term(p->val[s][t], p->slo[j], p->shi[j]);
    }
    p->act[s] = a;
}

static bool proof_store(proofs *p, const jaos_model *m, const double *ilo,
                        const double *ihi, const double *d, double base,
                        int64_t node, int64_t *work)
{
    const int64_t nc = m->num_col;
    int64_t n = 0;
    double amax = 0.0, amin = INFINITY;
    for (int64_t j = 0; j < nc; j++) {
        if (d[j] == 0.0)
            continue;
        if (!m->col_integer[j] || ilo[j] == ihi[j]) {
            const double b = d[j] > 0.0 ? ilo[j] : ihi[j];
            if (!isfinite(b)) {
                p->refused++;
                return true;
            }
            base += d[j] * b;
            continue;
        }
        if (!isfinite(d[j] > 0.0 ? ilo[j] : ihi[j])) {
            p->refused++;
            return true;
        }
        n++;
        const double a = fabs(d[j]);
        amax = a > amax ? a : amax;
        amin = a < amin ? a : amin;
    }
    *work += nc;
    if (n == 0 || amax > MIP_PROOF_RANGE * amin) {
        p->refused++;
        return true;
    }
    int64_t s = p->n;
    if (p->n == p->cap) {
        s = 0;
        for (int64_t t = 1; t < p->n; t++)
            if (p->used[t] < p->used[s])
                s = t;
        *work += p->n;
        for (int64_t t = 0; t < p->len[s]; t++) {
            const int64_t j = p->col[s][t];
            for (int64_t q = 0; q < p->ccnt[j]; q++)
                if (p->cidx[j][q].s == s) {
                    p->cidx[j][q] = p->cidx[j][--p->ccnt[j]];
                    break;
                }
            *work += p->ccnt[j] + 1;
        }
        free(p->col[s]);
        free(p->val[s]);
        free(p->pot[s]);
        p->col[s] = nullptr;
        p->val[s] = nullptr;
        p->pot[s] = nullptr;
        p->replaced++;
    } else {
        p->n++;
    }
    p->len[s] = 0;
    p->col[s] = jm_alloc_array(n, sizeof **p->col);
    p->val[s] = jm_alloc_array(n, sizeof **p->val);
    p->pot[s] = jm_alloc_array(2 * n, sizeof **p->pot);
    if (p->col[s] == nullptr || p->val[s] == nullptr || p->pot[s] == nullptr)
        return false;
    int64_t k = 0;
    for (int64_t j = 0; j < nc; j++) {
        if (d[j] == 0.0 || !m->col_integer[j] || ilo[j] == ihi[j])
            continue;
        if (p->ccnt[j] == p->ccap[j]) {
            const int64_t c = p->ccap[j] > 0 ? 2 * p->ccap[j] : 8;
            pentry *g = jm_realloc_array(p->cidx[j], c, sizeof *g);
            if (g == nullptr)
                return false;
            p->cidx[j] = g;
            p->ccap[j] = c;
        }
        p->cidx[j][p->ccnt[j]++] = (pentry){s, d[j]};
        p->col[s][k] = j;
        p->val[s][k] = d[j];
        p->pot[s][2 * k] = fabs(d[j]) * (ihi[j] - ilo[j]);
        p->pot[s][2 * k + 1] = (double)k;
        k++;
    }
    qsort(p->pot[s], (size_t)n, 2 * sizeof **p->pot, pot_cmp);
    p->len[s] = n;
    p->used[s] = node;
    p->base[s] = base;
    p->stamp[s] = 0;
    p->ver[s]++;
    proof_read(p, s);
    p->made++;
    *work += 2 * n;
    return true;
}

static void proof_unlist(proofs *p, int64_t s, int64_t to, int64_t *work)
{
    for (int64_t t = 0; t < p->len[s]; t++) {
        const int64_t j = p->col[s][t];
        for (int64_t q = 0; q < p->ccnt[j]; q++)
            if (p->cidx[j][q].s == s) {
                if (to < 0)
                    p->cidx[j][q] = p->cidx[j][--p->ccnt[j]];
                else
                    p->cidx[j][q].s = to;
                break;
            }
        *work += p->ccnt[j] + 1;
    }
}

static void proofs_shrink(proofs *p, int64_t cap, int64_t *work)
{
    while (p->n > cap) {
        int64_t s = 0;
        for (int64_t t = 1; t < p->n; t++)
            if (p->used[t] < p->used[s])
                s = t;
        *work += p->n;
        proof_unlist(p, s, -1, work);
        free(p->col[s]);
        free(p->val[s]);
        free(p->pot[s]);
        const int64_t last = p->n - 1;
        if (s != last) {
            proof_unlist(p, last, s, work);
            p->len[s] = p->len[last];
            p->used[s] = p->used[last];
            p->col[s] = p->col[last];
            p->val[s] = p->val[last];
            p->pot[s] = p->pot[last];
            p->base[s] = p->base[last];
            p->act[s] = p->act[last];
            p->stamp[s] = p->stamp[last];
            p->ver[s]++;
        }
        p->col[last] = nullptr;
        p->val[last] = nullptr;
        p->pot[last] = nullptr;
        p->n--;
    }
    p->cap = cap;
}

static void proof_move(proofs *p, int64_t j, double lo, double hi,
                       int64_t skip, int64_t below, int64_t *work)
{
    const double dl = lo - p->slo[j], dh = hi - p->shi[j];
    if (dl == 0.0 && dh == 0.0)
        return;
    for (int64_t q = 0; q < p->ccnt[j]; q++) {
        const pentry e = p->cidx[j][q];
        if (e.d > 0.0 && dl != 0.0)
            p->act[e.s] += e.d * dl;
        else if (e.d < 0.0 && dh != 0.0)
            p->act[e.s] += e.d * dh;
        else
            continue;
        if (e.s != skip && e.s < below && p->stamp[e.s] != p->epoch) {
            p->stamp[e.s] = p->epoch;
            p->wlb[p->wn++] = e.s;
        }
    }
    *work += p->ccnt[j] + 1;
    p->slo[j] = lo;
    p->shi[j] = hi;
    if (!p->tin[j]) {
        p->tin[j] = true;
        p->tlist[p->tn++] = j;
    }
}

static int proof_check(proofs *p, const jaos_model *m, jaos_model *lp,
                       bnode *cur, int64_t *pos, int64_t node, int64_t s,
                       double cutoff, double tol, int64_t below,
                       int64_t *work)
{
    (void)m;
    *work += 1;
    if (p->act[s] - cutoff > tol) {
        p->used[s] = node;
        p->pruned++;
        return -1;
    }
    const double slack = cutoff - p->act[s];
    const double *pv = p->pot[s];
    for (int64_t t = 0; t < p->len[s]; t++) {
        *work += 1;
        if (!(pv[2 * t] > slack))
            break;
        const int64_t tt = (int64_t)pv[2 * t + 1];
        const int64_t j = p->col[s][tt];
        const double a = p->val[s][tt];
        const double blo = p->slo[j], bhi = p->shi[j];
        double nlo = lp->col_lower[j], nhi = lp->col_upper[j];
        if (a > 0.0) {
            const double h = blo + floor(slack / a + MIP_RCFIX_SLACK);
            if (!(h < nhi))
                continue;
            nhi = h;
        } else {
            const double l = bhi - floor(slack / -a + MIP_RCFIX_SLACK);
            if (!(l > nlo))
                continue;
            nlo = l;
        }
        p->used[s] = node;
        if (nlo > nhi) {
            p->pruned++;
            return -1;
        }
        if (jaos_set_col_bounds(lp, j, nlo, nhi) != JAOS_OK)
            return -2;
        if (pos[j] >= 0) {
            cur->lo[pos[j]] = nlo;
            cur->hi[pos[j]] = nhi;
            cur->rcf[pos[j]] = true;
        } else {
            if (!node_add_fix(cur, j, nlo, nhi, true))
                return -2;
            pos[j] = cur->nfix - 1;
        }
        proof_move(p, j, nlo > blo ? nlo : blo, nhi < bhi ? nhi : bhi, s,
                   below, work);
        p->fixed++;
    }
    return 0;
}

static int proofs_propagate(proofs *p, const jaos_model *m, jaos_model *lp,
                            bnode *cur, int64_t *pos, int64_t node,
                            double cutoff, const double *ilo,
                            const double *ihi, int64_t *work)
{
    if (p->n == 0 || !isfinite(cutoff))
        return 0;
    const double tol = MIP_CONFLICT_GAP * (1.0 + fabs(cutoff));
    const int64_t nfix0 = cur->nfix;
    int rc = 0;
    for (int64_t k = 0; k < cur->nfix; k++)
        pos[cur->col[k]] = k;
    *work += cur->nfix;
    p->wn = 0;
    for (int64_t k = 0; k < cur->nfix; k++) {
        const int64_t j = cur->col[k];
        if (pos[j] == k && m->col_integer[j] && ilo[j] != ihi[j])
            proof_move(p, j, cur->lo[k], cur->hi[k], -1, -1, work);
    }
    int64_t keep = 0;
    for (int64_t t = 0; t < p->tn; t++) {
        const int64_t j = p->tlist[t];
        if (pos[j] < 0)
            proof_move(p, j, ilo[j], ihi[j], -1, -1, work);
        if (p->slo[j] != ilo[j] || p->shi[j] != ihi[j])
            p->tlist[keep++] = j;
        else
            p->tin[j] = false;
    }
    *work += p->tn;
    p->tn = keep;
    if (++p->reread >= MIP_PROOF_REREAD) {
        p->reread = 0;
        for (int64_t s = 0; s < p->n; s++) {
            proof_read(p, s);
            *work += p->len[s] + 1;
        }
    }
    p->epoch++;
    for (int64_t s = 0; s < p->n && rc == 0; s++)
        rc = proof_check(p, m, lp, cur, pos, node, s, cutoff, tol, s, work);
    for (int64_t pass = 1; pass < MIP_PROOF_PASSES && rc == 0 && p->wn > 0;
         pass++) {
        int64_t *list = p->wlb;
        const int64_t len = p->wn;
        p->wlb = p->wla;
        p->wla = list;
        p->wn = 0;
        p->epoch++;
        for (int64_t q = 0; q < len && rc == 0; q++)
            rc = proof_check(p, m, lp, cur, pos, node, list[q], cutoff, tol,
                             INT64_MAX, work);
    }
    for (int64_t k = 0; k < cur->nfix; k++)
        pos[cur->col[k]] = -1;
    *work += cur->nfix;
    if (nfix0 > 0 && cur->nfix > nfix0) {
        const int64_t k0 = nfix0 - 1, tail = cur->nfix - nfix0;
        const size_t t = (size_t)tail;
        if (cur->keep > k0)
            cur->keep = k0;
        const int64_t c0 = cur->col[k0];
        const double l0 = cur->lo[k0], h0 = cur->hi[k0];
        const bool r0 = cur->rcf[k0];
        memmove(cur->col + k0, cur->col + k0 + 1, t * sizeof *cur->col);
        memmove(cur->lo + k0, cur->lo + k0 + 1, t * sizeof *cur->lo);
        memmove(cur->hi + k0, cur->hi + k0 + 1, t * sizeof *cur->hi);
        memmove(cur->rcf + k0, cur->rcf + k0 + 1, t * sizeof *cur->rcf);
        cur->col[cur->nfix - 1] = c0;
        cur->lo[cur->nfix - 1] = l0;
        cur->hi[cur->nfix - 1] = h0;
        cur->rcf[cur->nfix - 1] = r0;
        *work += tail;
    }
    return rc;
}

static bool stop_proof(const jaos_model *m, const jaos_model *lp,
                       const bnode *cur, const double *ilo, const double *ihi,
                       int64_t nperm, double sigma, double cutoff,
                       int64_t *pos, double *dcol, double *base,
                       int64_t *work)
{
    const int64_t nc = m->num_col, nrl = lp->num_row;
    if (cur == nullptr || m->row_ind_col != nullptr || m->num_sos > 0 ||
        !lp->stop_duals_ok)
        return false;
    const double *y = lp->sol_dual;
    *work += lp->num_nz + nc + nrl;
    const int64_t np = nperm < nrl ? nperm : nrl;
    for (int64_t i = np; i < nrl; i++)
        if (y[i] != 0.0)
            return false;
    double rows = sigma * lp->obj_offset;
    for (int64_t i = 0; i < np; i++) {
        const double yk = sigma * y[i];
        if (yk > 0.0) {
            if (!isfinite(lp->row_lower[i]))
                return false;
            rows += yk * lp->row_lower[i];
        } else if (yk < 0.0) {
            if (!isfinite(lp->row_upper[i]))
                return false;
            rows += yk * lp->row_upper[i];
        }
    }
    for (int64_t j = 0; j < nc; j++) {
        double a = sigma * lp->col_cost[j], mag = fabs(a);
        for (int64_t q = lp->a_start[j]; q < lp->a_start[j + 1]; q++) {
            const int64_t i = lp->a_index[q];
            if (i < np) {
                a -= lp->a_value[q] * sigma * y[i];
                mag += fabs(lp->a_value[q] * y[i]);
            }
        }
        if (a != 0.0 && fabs(a) <= MIP_PROOF_ROUNDOFF * mag &&
            isfinite(ilo[j]) && isfinite(ihi[j])) {
            rows += proof_term(a, ilo[j], ihi[j]);
            a = 0.0;
        }
        dcol[j] = a;
    }
    for (int64_t k = 0; k < cur->nfix; k++)
        pos[cur->col[k]] = k;
    double low = rows;
    bool finite = true;
    for (int64_t j = 0; j < nc && finite; j++) {
        if (dcol[j] == 0.0)
            continue;
        const int64_t k = pos[j];
        const double lo = k >= 0 ? cur->lo[k] : ilo[j];
        const double hi = k >= 0 ? cur->hi[k] : ihi[j];
        const double b = dcol[j] > 0.0 ? lo : hi;
        finite = isfinite(b);
        low += dcol[j] * b;
    }
    for (int64_t k = 0; k < cur->nfix; k++)
        pos[cur->col[k]] = -1;
    *work += nc + 2 * cur->nfix;
    *base = rows;
    return finite && low - cutoff > MIP_CONFLICT_GAP * (1.0 + fabs(cutoff));
}

static double symmetry_moved(const jaos_model *m, const jm_symmetry *sym)
{
    const int64_t nc = m->num_col;
    if (sym->ngen == 0 || sym->orbit == nullptr || nc == 0)
        return 0.0;
    int64_t *cell = calloc((size_t)nc, sizeof *cell);
    if (cell == nullptr)
        return 0.0;
    int64_t nint = 0, moved = 0;
    for (int64_t j = 0; j < nc; j++)
        cell[sym->orbit[j]]++;
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j])
            continue;
        nint++;
        moved += cell[sym->orbit[j]] > 1;
    }
    free(cell);
    return nint > 0 ? (double)moved / (double)nint : 0.0;
}

static int64_t conflict_row(const jaos_model *m, const jaos_model *lp,
                            const bnode *cur, const double *ilo,
                            const double *ihi, int64_t nperm, double *ray,
                            double *acol, int64_t *last, double *blo,
                            double *bhi, rowbuf *rb, int64_t *work)
{
    const int64_t nc = m->num_col, nrl = lp->num_row;
    if (cur == nullptr || cur->nfix == 0 || m->row_ind_col != nullptr ||
        m->num_sos > 0)
        return 0;
    if (jaos_certificate(lp, ray) != JAOS_OK)
        return 0;
    *work += lp->num_nz + nc + nrl;
    for (int64_t i = nperm; i < nrl; i++)
        if (ray[i] != 0.0)
            return 0;
    double inf_rows = 0.0;
    for (int64_t i = 0; i < nrl; i++) {
        const double y = ray[i];
        if (y > 0.0) {
            if (!isfinite(lp->row_lower[i]))
                return 0;
            inf_rows += y * lp->row_lower[i];
        } else if (y < 0.0) {
            if (!isfinite(lp->row_upper[i]))
                return 0;
            inf_rows += y * lp->row_upper[i];
        }
    }
    for (int64_t j = 0; j < nc; j++) {
        double a = 0.0;
        for (int64_t p = lp->a_start[j]; p < lp->a_start[j + 1]; p++)
            a += lp->a_value[p] * ray[lp->a_index[p]];
        acol[j] = a;
        last[j] = -1;
        blo[j] = ilo[j];
        bhi[j] = ihi[j];
    }
    for (int64_t k = 0; k < cur->nfix; k++) {
        const int64_t j = cur->col[k];
        last[j] = k;
        blo[j] = cur->lo[k];
        bhi[j] = cur->hi[k];
    }
    double sup = 0.0;
    for (int64_t j = 0; j < nc; j++) {
        const double a = acol[j];
        if (a > 0.0) {
            if (!isfinite(bhi[j]))
                return 0;
            sup += a * bhi[j];
        } else if (a < 0.0) {
            if (!isfinite(blo[j]))
                return 0;
            sup += a * blo[j];
        }
    }
    const double tol = MIP_CONFLICT_GAP * (1.0 + fabs(inf_rows));
    double gap = inf_rows - sup;
    if (!(gap > tol))
        return 0;
    int64_t kept = 0, ones = 0;
    for (int64_t k = cur->nfix - 1; k >= 0; k--) {
        const int64_t j = cur->col[k];
        if (last[j] != k)
            continue;
        const double a = acol[j];
        double delta = 0.0;
        if (a > 0.0)
            delta = isfinite(ihi[j]) ? a * (ihi[j] - bhi[j]) : INFINITY;
        else if (a < 0.0)
            delta = isfinite(ilo[j]) ? a * (ilo[j] - blo[j]) : INFINITY;
        if (gap - delta > tol) {
            gap -= delta;
            last[j] = -1;
            continue;
        }
        if (!m->col_integer[j] || ilo[j] != 0.0 || ihi[j] != 1.0 ||
            blo[j] != bhi[j] || cur->rcf[k])
            return 0;
        kept++;
        ones += blo[j] == 1.0;
    }
    if (kept == 0 || kept > MIP_CONFLICT_MAX)
        return 0;
    if (!JM_GROW(rb->start, rb->cap_start, rb->n + 2) ||
        !JM_GROW(rb->lo, rb->cap_lo, rb->n + 1) ||
        !JM_GROW(rb->up, rb->cap_up, rb->n + 1) ||
        !JM_GROW(rb->idx, rb->cap_idx, rb->nnz + kept) ||
        !JM_GROW(rb->val, rb->cap_val, rb->nnz + kept))
        return -1;
    rb->start[rb->n] = rb->nnz;
    for (int64_t j = 0; j < nc; j++) {
        if (last[j] < 0)
            continue;
        rb->idx[rb->nnz] = j;
        rb->val[rb->nnz] = blo[j] == 1.0 ? -1.0 : 1.0;
        rb->nnz++;
    }
    rb->lo[rb->n] = 1.0 - (double)ones;
    rb->up[rb->n] = INFINITY;
    rb->n++;
    rb->start[rb->n] = rb->nnz;
    return kept;
}

static jaos_callback_action steer_fire(const jaos_model *m, steer *sw,
                                       int64_t node, int64_t depth, double obj,
                                       double bound, const double *x,
                                       bool integral, int64_t *branch)
{
    jaos_node ev = {
        .node = node,
        .depth = depth,
        .objective = obj,
        .bound = bound,
        .col_value = mp_user_point(m, x),
        .num_col = mp_user_ncol(m),
        .integral = integral,
        .branch_col = mp_user_col(m, *branch),
        .internal = &sw->rb,
    };
    const int64_t rows = sw->rb.n, seq = sw->rb.sol_seq;
    sw->rb.nc = mp_user_ncol(m);
    sw->fired++;
    const jaos_callback_action a = m->cfg.node_cb(&ev, m->cfg.node_user);
    *branch = mp_copy_col(m, ev.branch_col);
    mp_rows_to_copy(m, &sw->rb, rows);
    if (sw->rb.sol_seq != seq)
        mp_sol_to_copy(m, &sw->rb);
    sw->rb.nc = m->num_col;
    return a;
}

static bool steer_branch_ok(const jaos_model *m, const double *x, int64_t j)
{
    if (j < 0 || j >= m->num_col || !m->col_integer[j])
        return false;
    const double f = x[j] - floor(x[j]);
    return f > MIP_INT_TOL && f < 1.0 - MIP_INT_TOL;
}

static int steer_point(const jaos_model *m, steer *sw, jaos_model *lp,
                       const cutbuf *pool, const cutlist *in_copy,
                       int64_t *nfixed, int64_t *nperm, int64_t node,
                       int64_t depth, double bound, const double *x,
                       double obj, int64_t *work)
{
    if (m->cfg.node_cb == nullptr)
        return STEER_OK;
    int64_t branch = -1;
    const jaos_callback_action a =
        steer_fire(m, sw, node, depth, obj, bound, x, true, &branch);
    *work += m->num_col + sw->rb.nnz + sw->rb.spent;
    sw->rb.spent = 0;
    if (a == JAOS_CALLBACK_STOP) {
        bool violated = false;
        if (steer_flush(m, lp, sw, pool, in_copy, nfixed, nperm, nullptr,
                        &violated, work) != JAOS_OK)
            return STEER_ERR;
        return STEER_STOP;
    }
    if (steer_breaks(m, &sw->rb, x)) {
        sw->rejected++;
        jm_log(m, JAOS_LOG_PROGRESS,
               "node %lld: a point at %.17g is rejected by the callback",
               (long long)node, obj);
        return STEER_REJECT;
    }
    return STEER_OK;
}

typedef struct {
    jaos_progress_fn cb;
    void *user;
    const int64_t *work, *iters, *nodes;
    int64_t base_work, base_iters, base_nodes;
    const double *bound;
    const incumbent *inc;
} progress_relay;

static jaos_callback_action progress_relay_fire(const jaos_progress *p,
                                                void *user)
{
    const progress_relay *r = user;
    const jaos_progress total = {
        .iterations = r->base_iters + *r->iters + p->iterations,
        .work_units = r->base_work + *r->work + p->work_units,
        .primal_infeasibility = p->primal_infeasibility,
        .nodes = r->base_nodes + *r->nodes,
        .bound = *r->bound,
        .has_incumbent = r->inc->have,
        .incumbent = r->inc->have ? r->inc->obj : 0.0,
    };
    return r->cb(&total, r->user);
}

static bool incumbent_announce(const jaos_model *m, const incumbent *inc,
                               int64_t node, double bound, bool by_rounding)
{
    if (m->cfg.incumbent_cb == nullptr)
        return true;
    const jaos_incumbent ev = {
        .node = node,
        .objective = inc->obj,
        .bound = bound,
        .col_value = mp_user_point(m, inc->x),
        .num_col = mp_user_ncol(m),
        .by_rounding = by_rounding,
    };
    return m->cfg.incumbent_cb(&ev, m->cfg.incumbent_user) !=
           JAOS_CALLBACK_STOP;
}

typedef struct {
    double *x, *key, *obj;
    int64_t n, cap, nc;
    const bool *integer;
} spool;

static bool spool_init(spool *sp, int64_t cap, int64_t nc,
                       const bool *integer)
{
    sp->n = 0;
    sp->cap = cap;
    sp->nc = nc;
    sp->integer = nullptr;
    for (int64_t j = 0; integer != nullptr && j < nc; j++)
        if (integer[j]) {
            sp->integer = integer;
            break;
        }
    sp->x = jm_alloc_array(cap * (nc > 0 ? nc : 1), sizeof *sp->x);
    sp->key = jm_alloc_array(cap, sizeof *sp->key);
    sp->obj = jm_alloc_array(cap, sizeof *sp->obj);
    return sp->x != nullptr && sp->key != nullptr && sp->obj != nullptr;
}

static void spool_free(spool *sp)
{
    free(sp->x); free(sp->key); free(sp->obj);
}

static void spool_offer(spool *sp, const double *x, double key, double obj)
{
    const int64_t nc = sp->nc;
    if (sp->n == sp->cap && !(key < sp->key[sp->n - 1]))
        return;
    for (int64_t i = 0; i < sp->n; i++) {
        bool held = true;
        for (int64_t j = 0; j < nc && held; j++) {
            if (sp->integer == nullptr) {
                if (sp->x[i * nc + j] != x[j])
                    held = false;
            } else if (sp->integer[j] &&
                       jm_round(sp->x[i * nc + j]) != jm_round(x[j])) {
                held = false;
            }
        }
        if (!held)
            continue;
        if (!(key < sp->key[i]))
            return;
        if (i + 1 < sp->n) {
            memmove(sp->key + i, sp->key + i + 1, (size_t)(sp->n - i - 1) * sizeof *sp->key);
            memmove(sp->obj + i, sp->obj + i + 1, (size_t)(sp->n - i - 1) * sizeof *sp->obj);
            if (nc > 0)
                memmove(sp->x + i * nc, sp->x + (i + 1) * nc,
                        (size_t)((sp->n - i - 1) * nc) * sizeof *sp->x);
        }
        sp->n--;
        break;
    }
    int64_t pos = 0;
    while (pos < sp->n && !(key < sp->key[pos]))
        pos++;
    const int64_t last = sp->n < sp->cap ? sp->n : sp->cap - 1;
    if (last > pos) {
        memmove(sp->key + pos + 1, sp->key + pos, (size_t)(last - pos) * sizeof *sp->key);
        memmove(sp->obj + pos + 1, sp->obj + pos, (size_t)(last - pos) * sizeof *sp->obj);
        if (nc > 0)
            memmove(sp->x + (pos + 1) * nc, sp->x + pos * nc,
                    (size_t)((last - pos) * nc) * sizeof *sp->x);
    }
    sp->key[pos] = key;
    sp->obj[pos] = obj;
    if (nc > 0)
        memcpy(sp->x + pos * nc, x, (size_t)nc * sizeof *x);
    if (sp->n < sp->cap)
        sp->n++;
}

static int steer_take(const jaos_model *m, steer *sw, const jaos_model *lp,
                      incumbent *inc, spool *sp, double cut_key, double sigma,
                      int64_t node, double bound, double *x2, double *ra,
                      int64_t *work)
{
    if (!sw->rb.has_sol)
        return STEER_OK;
    sw->rb.has_sol = false;
    double hobj = 0.0;
    *work += m->num_nz + m->num_col + m->num_row;
    if (!rounded_point(m, sw->rb.sol, x2, ra, &hobj)) {
        sw->refused++;
        jm_log(m, JAOS_LOG_PROGRESS,
               "node %lld: the point the callback handed is not a feasible "
               "integer point of this model, and is not taken",
               (long long)node);
        return STEER_REJECT;
    }
    const double hkey = sigma * hobj;
    spool_offer(sp, x2, hkey, hobj);
    if (!(hkey < cut_key && (!inc->have || hkey < inc->key)))
        return STEER_OK;
    if (!incumbent_take_point(inc, lp, m, x2, ra, hobj, hkey))
        return STEER_ERR;
    sw->handed++;
    jm_log(m, JAOS_LOG_PROGRESS,
           "node %lld: incumbent %.17g from the point the callback handed",
           (long long)node, hobj);
    if (!incumbent_announce(m, inc, node, bound, true))
        return STEER_STOP;
    return STEER_OK;
}

static const char *dive_child_str(int rule)
{
    switch (rule) {
    case JAOS_DIVE_UP:         return "up first";
    case JAOS_DIVE_DOWN:       return "down first";
    case JAOS_DIVE_PSEUDOCOST: return "pseudocost side first";
    default:                   return "nearer side first";
    }
}

static int64_t propagate_node(jaos_model *m, jaos_model *lp, double *plo,
                              double *phi, int64_t rounds, int64_t *work)
{
    const int64_t nc = m->num_col;
    for (int64_t j = 0; j < nc; j++) {
        plo[j] = lp->col_lower[j];
        phi[j] = lp->col_upper[j];
    }
    const int64_t moved = propagate_bounds(m, plo, phi, rounds, work);
    for (int64_t j = 0; moved > 0 && j < nc; j++) {
        if (!m->col_integer[j])
            continue;
        if (plo[j] == lp->col_lower[j] && phi[j] == lp->col_upper[j])
            continue;
        if (jaos_set_col_bounds(lp, j, plo[j], phi[j]) != JAOS_OK)
            return -2;
    }
    return moved;
}

static int64_t propagate_bounds(jaos_model *m, double *plo, double *phi,
                                int64_t rounds, int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    if (jm_model_ensure_rowwise(m) != JAOS_OK)
        return -2;
    int64_t moved = 0;
    for (int64_t r = 0; r < rounds; r++) {
        int64_t moved_here = 0;

        *work += m->num_nz + nc + nr;
        for (int64_t i = 0; i < nr; i++) {
            const double rlo = m->row_lower[i], rhi = m->row_upper[i];
            if (rlo == -INFINITY && rhi == INFINITY)
                continue;
            if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
                continue;

            double smin = 0.0, smax = 0.0;
            int64_t nmin = 0, nmax = 0;
            for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
                const int64_t j = m->ar_index[k];
                const double a = m->ar_value[k];
                const double e = a > 0.0 ? plo[j] : phi[j];
                const double f = a > 0.0 ? phi[j] : plo[j];
                if (isinf(e))
                    nmin++;
                else
                    smin += a * e;
                if (isinf(f))
                    nmax++;
                else
                    smax += a * f;
            }

            if (nmin == 0 && rhi < INFINITY &&
                smin - rhi > MIP_PROP_INFEAS * (1.0 + fabs(rhi) + fabs(smin)))
                return -1;
            if (nmax == 0 && rlo > -INFINITY &&
                rlo - smax > MIP_PROP_INFEAS * (1.0 + fabs(rlo) + fabs(smax)))
                return -1;
            for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
                const int64_t j = m->ar_index[k];
                if (!m->col_integer[j])
                    continue;
                const double a = m->ar_value[k];
                const double e = a > 0.0 ? plo[j] : phi[j];
                const double f = a > 0.0 ? phi[j] : plo[j];

                const bool rmin_ok = isinf(e) ? nmin == 1 : nmin == 0;
                const bool rmax_ok = isinf(f) ? nmax == 1 : nmax == 0;
                const double rmin = isinf(e) ? smin : smin - a * e;
                const double rmax = isinf(f) ? smax : smax - a * f;
                double ub = INFINITY, lb = -INFINITY, ubs = 0.0, lbs = 0.0;
                if (rmin_ok && rhi < INFINITY) {
                    const double t = (rhi - rmin) / a;
                    const double s = prop_window(rhi, rmin, a);
                    if (a > 0.0) {
                        ub = t;
                        ubs = s;
                    } else {
                        lb = t;
                        lbs = s;
                    }
                }
                if (rmax_ok && rlo > -INFINITY) {
                    const double t = (rlo - rmax) / a;
                    const double s = prop_window(rlo, rmax, a);
                    if (a > 0.0) {
                        if (t > lb) {
                            lb = t;
                            lbs = s;
                        }
                    } else if (t < ub) {
                        ub = t;
                        ubs = s;
                    }
                }

                if (ub < INFINITY) {
                    const double nh =
                        floor(ub + fmax(MIP_PROP_SLACK * (1.0 + fabs(ub)), ubs));
                    if (nh < phi[j] - MIP_PROP_MOVE) {
                        phi[j] = nh;
                        moved_here++;
                    }
                }
                if (lb > -INFINITY) {
                    const double nl =
                        ceil(lb - fmax(MIP_PROP_SLACK * (1.0 + fabs(lb)), lbs));
                    if (nl > plo[j] + MIP_PROP_MOVE) {
                        plo[j] = nl;
                        moved_here++;
                    }
                }
                if (plo[j] > phi[j] + MIP_PROP_MOVE)
                    return -1;
            }
        }
        moved += moved_here;
        if (moved_here == 0)
            break;
    }
    return moved;
}

bool jm_open_piece(const jaos_model *m, const double *lo, const double *hi,
                   int64_t *dcol, double *dlo, double *dhi, int64_t *nd,
                   int64_t *ucol, double *ulo, double *uhi, int64_t *nu)
{
    for (int64_t k = 0; k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k], n = m->sos_start[k + 1] - b;
        int64_t cnt = 0, first = -1, last = -1;
        for (int64_t t = 0; t < n; t++) {
            const int64_t c = m->sos_col[b + t];
            if (lo[c] == 0.0 && hi[c] == 0.0)
                continue;
            if (cnt == 0)
                first = t;
            last = t;
            cnt++;
        }
        const bool one = m->sos_type[k] == 1;
        if (one ? cnt <= 1 : cnt <= 2 && last - first <= 1)
            continue;
        int64_t r = (first + last) / 2;
        if (!one && r < first + 1)
            r = first + 1;
        if (r > last - 1)
            r = last - 1;
        *nd = *nu = 0;
        for (int64_t t = 0; t < n; t++) {
            const int64_t c = m->sos_col[b + t];
            const double zlo = fmax(0.0, lo[c]), zhi = fmin(0.0, hi[c]);
            if (t > r) {
                dcol[*nd] = c;
                dlo[*nd] = zlo;
                dhi[*nd] = zhi;
                (*nd)++;
            }
            if (one ? t <= r : t < r) {
                ucol[*nu] = c;
                ulo[*nu] = zlo;
                uhi[*nu] = zhi;
                (*nu)++;
            }
        }
        return true;
    }
    for (int64_t i = 0; m->row_ind_col != nullptr && i < m->num_row; i++) {
        const int64_t z = m->row_ind_col[i];
        if (z < 0)
            continue;
        const double val = (double)m->row_ind_val[i];
        if (lo[z] == hi[z] || val < lo[z] || val > hi[z])
            continue;
        const double cut = lo[z] < val ? val - 1.0 : val;
        dcol[0] = ucol[0] = z;
        dlo[0] = lo[z];
        dhi[0] = cut;
        ulo[0] = cut + 1.0;
        uhi[0] = hi[z];
        *nd = *nu = 1;
        return true;
    }
    return false;
}

jaos_status jm_piece_bounds(jaos_model *f, const jaos_model *m,
                            const double *lo, const double *hi,
                            const double *ilo, const double *ihi)
{
    jaos_status st = JAOS_OK;
    for (int64_t j = 0; st == JAOS_OK && j < m->num_col; j++) {
        if (lo[j] == m->col_lower[j] && hi[j] == m->col_upper[j])
            continue;
        if (semi_live(m, j)) {
            if (lo[j] == ilo[j] && hi[j] == ihi[j])
                continue;
            st = jaos_set_col_semicontinuous(f, j, false);
        }
        if (st == JAOS_OK)
            st = jaos_set_col_bounds(f, j, lo[j], hi[j]);
    }
    return st;
}

static jaos_status open_forms_add(jaos_model *f, int64_t *work)
{
    int64_t *form = nullptr;
    const jm_open_view V = { .m = f, .nr = f->num_row, .integer = f->col_integer,
                             .lo = f->col_lower, .hi = f->col_upper,
                             .costed = false };
    int64_t held = 0;
    const int64_t n = jm_open_forms(&V, &form, &held, work), nc = f->num_col;
    const double lo = -INFINITY, up = INFINITY, none = 0.0;
    int64_t *const index = jm_alloc_array(nc + 1, sizeof *index);
    double *const value = jm_alloc_array(nc + 1, sizeof *value);
    jaos_status st = index != nullptr && value != nullptr
                         ? JAOS_OK : JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t k = 0; st == JAOS_OK && k < n; k++) {
        const int64_t empty[2] = {0, 0};
        int64_t start[2] = {0, 0};
        st = jaos_add_cols(f, 1, &none, &lo, &up, 0, empty, nullptr, nullptr);
        if (st == JAOS_OK)
            st = jaos_set_col_integer(f, nc + k, true);
        for (int64_t j = 0; j < nc; j++)
            if (form[k * nc + j] != 0) {
                index[start[1]] = j;
                value[start[1]++] = (double)form[k * nc + j];
            }
        index[start[1]] = nc + k;
        value[start[1]++] = -1.0;
        if (st == JAOS_OK)
            st = jaos_add_rows(f, 1, &none, &none, start[1], start, index, value);
    }
    f->cfg.mip_forms = n > 0 ? n : -1;
    f->cfg.mip_forms_held = held;
    if (n > 0) {
        f->cfg.mip_branching = JAOS_BRANCH_MOST_FRACTIONAL;
        f->cfg.mip_presolve_set = true;
        f->cfg.mip_presolve = false;
    }
    free(form);
    free(index);
    free(value);
    return st;
}

jaos_status jm_point_search(const jaos_model *m, const double *lo,
                            const double *hi, const double *ilo,
                            const double *ihi, double time_left, int64_t most,
                            int64_t *work, jaos_model **out)
{
    const int64_t from = *work;
    jaos_model *f = nullptr;
    *out = nullptr;
    if (jaos_model_copy(m, &f) != JAOS_OK)
        return JAOS_ERR_OUT_OF_MEMORY;
    f->cfg.exact = f->cfg.mip_keep_pseudo = false;
    f->cfg.log_cb = nullptr;
    f->cfg.progress_cb = nullptr;
    f->cfg.incumbent_cb = nullptr;
    jaos_status st = jaos_set_quadratic(f, 0, nullptr, nullptr, nullptr);
    for (int64_t j = 0; j < m->num_col && st == JAOS_OK; j++) {
        st = jaos_set_col_cost(f, j, 0.0);
        if (st == JAOS_OK)
            st = jaos_set_col_quadratic(f, j, 0.0);
    }
    if (st == JAOS_OK)
        st = jaos_set_objective_offset(f, 0.0);
    if (st == JAOS_OK && lo != nullptr)
        st = jm_piece_bounds(f, m, lo, hi, ilo, ihi);
    if (st == JAOS_OK)
        st = open_forms_add(f, work);
    if (m->cfg.work_limit > 0)
        f->cfg.work_limit = m->cfg.work_limit > *work
                                ? m->cfg.work_limit - *work : 1;
    if (most > 0) {
        const int64_t rest = from + most > *work ? from + most - *work : 1;
        if (f->cfg.work_limit <= 0 || rest < f->cfg.work_limit)
            f->cfg.work_limit = rest;
    }
    if (m->cfg.time_limit > 0.0)
        f->cfg.time_limit = time_left;
    if (st == JAOS_OK)
        st = jaos_solve(f);
    if (st == JAOS_OK) {
        *work += jaos_work_units(f);
        *out = f;
        return st;
    }
    jaos_model_free(f);
    return st;
}

static jaos_status unbounded_or_infeasible(jaos_model *m, const jaos_model *at,
                                           const double *ilo,
                                           const double *ihi, int64_t *work,
                                           jaos_solve_status *out)
{
    jaos_model *f = nullptr;
    const jaos_status st =
        jm_point_search(m, at != nullptr ? at->col_lower : nullptr,
                        at != nullptr ? at->col_upper : nullptr, ilo, ihi,
                        time_left(m, m->mip_started), 0, work, &f);
    if (st != JAOS_OK)
        return st;
    const jaos_solve_status fs = jaos_status_of(f);
    *out = fs == JAOS_SOLVE_OPTIMAL ? JAOS_SOLVE_UNBOUNDED : fs;
    if (fs == JAOS_SOLVE_NUMERICAL_ERROR)
        jm_set_err(m, "the relaxation is unbounded, and the search for an "
                      "integer point ends as a numerical error: %s",
                   jaos_model_error(f));
    jm_log(m, JAOS_LOG_SUMMARY, "branch and bound: the relaxation is "
           "unbounded, and the search for an integer point%s ends %s",
           at != nullptr ? " in the node's box, where every SOS set and "
                           "indicator row is settled," : "",
           jaos_solve_status_str(fs));
    jaos_model_free(f);
    return st;
}

static bool open_whole(const jaos_model *m)
{
    int64_t n = 0;
    for (int64_t j = 0; m->col_integer != nullptr && j < m->num_col; j++)
        n += m->col_integer[j] &&
             (!isfinite(m->col_lower[j]) || !isfinite(m->col_upper[j]));
    return n > 0;
}

static bool open_split(const jaos_model *lp, const bnode *cur, int64_t nperm,
                       const int64_t *act, int64_t act_n, const int64_t *dcol,
                       const double *dlo, const double *dhi, int64_t nd,
                       const int64_t *ucol, const double *ulo,
                       const double *uhi, int64_t nu, int64_t *next_id,
                       bheap *heap, kheap *kh)
{
    const int64_t nc = lp->num_col, nr = lp->num_row;
    jaos_basis_status *cs = jm_alloc_array(nc > 0 ? nc : 1, sizeof *cs);
    jaos_basis_status *rs = jm_alloc_array(nr > 0 ? nr : 1, sizeof *rs);
    bool ok = cs != nullptr && rs != nullptr;
    for (int64_t j = 0; ok && j < nc; j++)
        cs[j] = isfinite(lp->col_lower[j])   ? JAOS_BASIS_AT_LOWER
                : isfinite(lp->col_upper[j]) ? JAOS_BASIS_AT_UPPER
                                             : JAOS_BASIS_FREE;
    for (int64_t i = 0; ok && i < nr; i++)
        rs[i] = JAOS_BASIS_BASIC;
    const double key = cur != nullptr ? cur->key : -INFINITY;
    nshare *share = ok ? node_share(cur, nc, nr, cs, rs, act, act_n) : nullptr;
    for (int side = 0; ok && side < 2; side++) {
        const int64_t n = side == 0 ? nd : nu;
        const int64_t *col = side == 0 ? dcol : ucol;
        const double *lo = side == 0 ? dlo : ulo;
        const double *hi = side == 0 ? dhi : uhi;
        bool crossed = false;
        for (int64_t k = 0; k < n; k++)
            crossed = crossed || lo[k] > hi[k];
        if (crossed)
            continue;
        bnode *c = node_child(cur, share, nperm, n, col, lo, hi, key,
                              (*next_id)++, 0.0, side == 1,
                              cur != nullptr && cur->no_cuts);
        ok = c != nullptr;
        if (ok) {
            c->est = key;
            ok = open_push(heap, kh, c);
            if (!ok)
                node_free(c);
        }
    }
    share_drop(share);
    free(cs);
    free(rs);
    return ok;
}

enum { PH_OTHER, PH_LP, PH_CUTS, PH_HEUR, PH_PROP, PH_BRANCH, PH_COUNT };

typedef struct {
    int64_t at;
    int phase;
    int64_t sum[PH_COUNT];
} bb_phases;

static void phase_to(bb_phases *p, int64_t work, int next)
{
    p->sum[p->phase] += work - p->at;
    p->at = work;
    p->phase = next;
}

enum {
    LANE_SOLVED, LANE_CLIQUE, LANE_PROOF, LANE_PROP, LANE_CUTOFF, LANE_FAILED
};

typedef struct {
    proofs v;
    int64_t *seen, *pos;
    int64_t vcap;
} proof_view;

static void proof_view_free(proof_view *w)
{
    free(w->v.slo); free(w->v.shi); free(w->v.tlist); free(w->v.tin);
    free(w->v.act); free(w->v.stamp); free(w->v.wla); free(w->v.wlb);
    free(w->v.used); free(w->seen); free(w->pos);
    memset(w, 0, sizeof *w);
}

static bool proof_view_sync(proof_view *w, const proofs *p, const double *ilo,
                            const double *ihi, int64_t *work)
{
    proofs *v = &w->v;
    const int64_t nc = p->nc;
    if (w->pos == nullptr) {
        const int64_t c = p->cap > 0 ? p->cap : 1, n = nc > 0 ? nc : 1;
        v->slo = jm_alloc_array(n, sizeof *v->slo);
        v->shi = jm_alloc_array(n, sizeof *v->shi);
        v->tlist = jm_alloc_array(n, sizeof *v->tlist);
        v->tin = jm_calloc_array(n, sizeof *v->tin);
        v->act = jm_alloc_array(c, sizeof *v->act);
        v->stamp = jm_calloc_array(c, sizeof *v->stamp);
        v->wla = jm_alloc_array(c, sizeof *v->wla);
        v->wlb = jm_alloc_array(c, sizeof *v->wlb);
        v->used = jm_alloc_array(c, sizeof *v->used);
        w->seen = jm_alloc_array(c, sizeof *w->seen);
        w->pos = jm_alloc_array(n, sizeof *w->pos);
        if (!v->slo || !v->shi || !v->tlist || !v->tin || !v->act ||
            !v->stamp || !v->wla || !v->wlb || !v->used || !w->seen ||
            !w->pos) {
            proof_view_free(w);
            return false;
        }
        w->vcap = c;
        for (int64_t j = 0; j < nc; j++) {
            v->slo[j] = ilo[j];
            v->shi[j] = ihi[j];
            w->pos[j] = -1;
        }
        for (int64_t s = 0; s < c; s++) {
            v->used[s] = -1;
            w->seen[s] = -1;
        }
        v->tn = 0;
        v->epoch = 1;
        v->reread = 0;
        *work += nc + c;
    }
    v->cap = p->cap;
    v->n = p->n < w->vcap ? p->n : w->vcap;
    v->nc = nc;
    v->len = p->len;
    v->col = p->col;
    v->val = p->val;
    v->base = p->base;
    v->pot = p->pot;
    v->cidx = p->cidx;
    v->ccnt = p->ccnt;
    v->ccap = p->ccap;
    v->pruned = v->fixed = 0;
    for (int64_t s = 0; s < v->n; s++) {
        if (w->seen[s] == p->ver[s])
            continue;
        proof_read(v, s);
        v->stamp[s] = 0;
        w->seen[s] = p->ver[s];
        *work += p->len[s] + 1;
    }
    return true;
}

static void proof_marks(proofs *pf, const proof_view *w, int64_t mark,
                        int64_t node, int64_t *work)
{
    if (w->v.used == nullptr || pf->len == nullptr)
        return;
    const int64_t n = pf->n < w->vcap ? pf->n : w->vcap;
    for (int64_t s = 0; s < n; s++)
        if (w->v.used[s] == mark && w->seen[s] == pf->ver[s])
            pf->used[s] = node;
    *work += n;
}

static void proof_decide(proofs *pf, jaos_model *m, int64_t nodes,
                         int64_t cutoff_nodes)
{
    if (pf->off || pf->decided)
        return;
    if (pf->made >= MIP_PROOF_TRIAL) {
        pf->decided = true;
        pf->off = !((double)(pf->pruned + pf->fixed) >
                    MIP_PROOF_PAYS * (double)pf->made);
    } else {
        pf->off = pf->made == 0 && cutoff_nodes >= MIP_PROOF_IDLE;
    }
    if (pf->off || pf->decided)
        jm_log(m, JAOS_LOG_SUMMARY,
               "node %lld: the proof pool %s, %lld nodes cut and "
               "%lld bounds tightened by %lld proofs after %lld "
               "stopped relaxations", (long long)nodes,
               pf->off ? "stops" : "stays",
               (long long)pf->pruned, (long long)pf->fixed,
               (long long)pf->made, (long long)cutoff_nodes);
    if (pf->off)
        proofs_free(pf);
}

static void proof_window(proofs *pf, jaos_model *m, int64_t nodes,
                         int64_t *work)
{
    if (!(pf->decided && pf->wnodes >= MIP_PROOF_WINDOW))
        return;
    const double avg = pf->wlps > 0 ? (double)pf->wlpw / (double)pf->wlps
                                    : 0.0;
    if ((double)pf->wwork > MIP_PROOF_SHARE * avg * (double)pf->wnodes) {
        const int64_t w1 = *work;
        if (pf->cap / 2 < MIP_PROOF_FLOOR) {
            pf->off = true;
            proofs_free(pf);
        } else {
            proofs_shrink(pf, pf->cap / 2, work);
        }
        pf->work += *work - w1;
        pf->shrunk++;
        jm_log(m, JAOS_LOG_PROGRESS,
               "node %lld: the proof pool took %.4g work units "
               "a node over %lld nodes, a relaxation %.4g; it %s",
               (long long)nodes, (double)pf->wwork / (double)pf->wnodes,
               (long long)pf->wnodes, avg, pf->off ? "stops" : "halves");
    }
    pf->wnodes = pf->wwork = pf->wlpw = pf->wlps = 0;
}

typedef struct {
    jaos_model *lp;
    int64_t nfixed, nperm, logn;
    cutlist in_copy;
    double *plo, *phi;
    int64_t *ouf, *cstack;
    bool *ozero;
    proof_view pv;
    double *x, *row, *cut, *mbest, *mdelta, *magg;
    int64_t row_cap;
    cutbuf cb;
} bb_pos;

typedef struct {
    jaos_model *m;
    const double *ilo, *ihi;
    const cutbuf *pool;
    const rowbuf *log;
    const jm_symmetry *sym;
    const clique_table *ctab;
    const objgrid *og;
    const proofs *pf;
    double sigma, gap, gap_shift, bk, proof_cut;
    int64_t node, passes, propagate_depth, w0, n, mark;
    bool orbital, clique_fix, quadratic, stop_duals, perturb;
    bool gomory, mir;
    const bool *gint, *gom_row, *mir_rows;
    int64_t mir_nz, cut_depth, node_cut_cap;
} bb_snap;

typedef struct {
    int end;
    jaos_status st;
    double cut_bound, cut_at;
    int64_t prop_work, lp_work, node_work, first_work, iters, last_iters;
    int64_t solves, orbital_fixed, clique_fixed, tightened, caught;
    bool pf_ran;
    int64_t pf_work, pf_pruned, pf_fixed;
    bool cuts_ran, mir_ran, cut_solve;
    int64_t cut_n, cut_first;
    double key_before;
} bb_rec;

static void lane_budget(jaos_model *lp, const bb_snap *s, int64_t spent)
{
    const jaos_model *m = s->m;
    if (m->cfg.work_limit > 0) {
        const int64_t left = (m->cfg.work_limit - s->w0) / s->n - spent;
        lp->cfg.work_limit = left > 0 ? left : 1;
    }
    if (m->cfg.time_limit > 0.0)
        lp->cfg.time_limit = time_left(m, m->mip_started);
}

static void lane_solve(const bb_snap *s, jaos_model *lp, bb_rec *r)
{
    lane_budget(lp, s, r->prop_work);
    const double cut_at = s->node > 1 && !s->quadratic
        ? prune_at(s->og, s->bk, s->gap, s->gap_shift) : INFINITY;
    r->cut_at = cut_at;
    lp->cfg.node_cutoff_set = cut_at < INFINITY;
    lp->cfg.node_cutoff = cut_at;
    lp->cfg.node_devex = s->node > 1 && !s->quadratic;
    lp->cfg.node_stop_duals = s->node > 1 && s->stop_duals;
    lp->cfg.perturb_degenerate = s->node == 1;
    lp->cfg.perturb_node = lp->cfg.node_devex && s->perturb;
    lp->cutoff_hit = false;
    jaos_status st = jaos_solve(lp);
    lp->cfg.node_cutoff_set = false;
    lp->cfg.node_stop_duals = false;
    lp->cfg.perturb_degenerate = false;
    lp->cfg.perturb_node = false;
    r->solves++;
    r->node_work = jaos_work_units(lp);
    r->first_work = r->node_work;
    r->lp_work += r->node_work;
    r->iters += jaos_iterations(lp);
    r->end = LANE_SOLVED;
    if (st == JAOS_OK && lp->cutoff_hit) {
        const double ck = s->sigma * lp->stop_bound;
        if (s->bk - grid_up(s->og, ck) <=
            s->gap * (s->gap_shift + fabs(s->bk))) {
            r->end = LANE_CUTOFF;
            r->cut_bound = ck;
            r->st = st;
            r->last_iters = jaos_iterations(lp);
            return;
        }
        lane_budget(lp, s, r->prop_work + r->lp_work);
        st = jaos_solve(lp);
        r->solves++;
        r->node_work = jaos_work_units(lp);
        r->lp_work += r->node_work;
        r->iters += jaos_iterations(lp);
    }
    r->st = st;
    r->last_iters = jaos_iterations(lp);
}

static void node_lane_a(const bb_snap *s, bb_pos *p, bnode *cur, bb_rec *r)
{
    *r = (bb_rec){ .end = LANE_FAILED, .st = JAOS_ERR_OUT_OF_MEMORY };
    jaos_model *m = s->m;
    jaos_model *lp = p->lp;
    const int64_t nc = m->num_col;
    int64_t work = 0;
    r->caught = p->logn < s->log->n;
    jaos_status st = pos_catch_up(m, lp, s->log, s->pool, &p->in_copy,
                                  &p->nfixed, &p->nperm, &p->logn, &work);
    if (st == JAOS_OK)
        st = node_apply(lp, m, s->ilo, s->ihi, cur, s->pool, p->nfixed,
                        &p->in_copy);
    if (st != JAOS_OK) {
        r->st = st;
        return;
    }
    if (s->node > 1 && s->orbital && s->sym->ngen > 0) {
        if (p->ouf == nullptr) {
            p->ouf = jm_alloc_array(nc > 0 ? nc : 1, sizeof *p->ouf);
            p->ozero = calloc((size_t)(nc > 0 ? nc : 1), sizeof *p->ozero);
            if (p->ouf == nullptr || p->ozero == nullptr)
                return;
        }
        int64_t *ouf = p->ouf;
        bool *ozero = p->ozero;
        orbit_stabilizer(m, s->sym, cur, s->ilo, s->ihi, ouf, &work);
        bool any = false;
        for (int64_t k = 0; k < cur->nfix; k++) {
            const int64_t j = cur->col[k];
            if (m->col_integer[j] && s->ilo[j] == 0.0 && s->ihi[j] == 1.0 &&
                cur->lo[k] == 0.0 && cur->hi[k] == 0.0 && !cur->rcf[k]) {
                ozero[orbit_find(ouf, j)] = true;
                any = true;
            }
        }
        const int64_t before_fix = cur->nfix;
        for (int64_t l = 0; any && l < nc; l++) {
            if (!m->col_integer[l] || s->ilo[l] != 0.0 || s->ihi[l] != 1.0)
                continue;
            if (lp->col_lower[l] != 0.0 || lp->col_upper[l] != 1.0)
                continue;
            if (!ozero[orbit_find(ouf, l)])
                continue;
            if (jaos_set_col_bounds(lp, l, 0.0, 0.0) != JAOS_OK ||
                !node_add_fix(cur, l, 0.0, 0.0, false))
                return;
            r->orbital_fixed++;
        }
        for (int64_t k = 0; k < before_fix; k++)
            ozero[orbit_find(ouf, cur->col[k])] = false;
        work += nc;
    }
    r->prop_work = work;
    r->st = JAOS_OK;
    r->end = LANE_SOLVED;
    if (s->node > 1 && s->clique_fix && s->ctab->ne > 0) {
        if (p->cstack == nullptr) {
            p->cstack = jm_alloc_array(2 * nc, sizeof *p->cstack);
            if (p->cstack == nullptr) {
                r->end = LANE_FAILED;
                r->st = JAOS_ERR_OUT_OF_MEMORY;
                return;
            }
        }
        const int64_t got = clique_fix(m, lp, s->ctab, p->cstack, &work);
        r->prop_work = work;
        if (got == -2) {
            r->end = LANE_FAILED;
            r->st = JAOS_ERR_OUT_OF_MEMORY;
            return;
        }
        if (got == -1) {
            r->end = LANE_CLIQUE;
            return;
        }
        r->clique_fixed = got;
    }
}

static void node_lane_b(const bb_snap *s, bb_pos *p, const bnode *cur,
                        int64_t before, bb_rec *r)
{
    jaos_model *m = s->m;
    jaos_model *lp = p->lp;
    const int64_t nc = m->num_col;
    int64_t work = before;
    r->end = LANE_FAILED;
    r->st = JAOS_ERR_OUT_OF_MEMORY;
    r->prop_work = before;
    const int64_t depth = cur != nullptr ? cur->depth : 0;
    if (s->passes > 0 &&
        (s->propagate_depth < 0 || depth <= s->propagate_depth)) {
        if (p->plo == nullptr) {
            p->plo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *p->plo);
            p->phi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *p->phi);
            if (p->plo == nullptr || p->phi == nullptr)
                return;
        }
        const int64_t got = propagate_node(m, lp, p->plo, p->phi, s->passes,
                                           &work);
        if (got == -2)
            return;
        if (got == -1) {
            r->prop_work = work;
            r->end = LANE_PROP;
            r->st = JAOS_OK;
            return;
        }
        r->tightened = got;
    }
    const jaos_status st = apply_indicators(lp, m);
    if (st != JAOS_OK) {
        r->st = st;
        return;
    }
    r->prop_work = work;
    lane_solve(s, lp, r);
}

static void node_lane(const bb_snap *s, bb_pos *p, bnode *cur, bb_rec *r)
{
    node_lane_a(s, p, cur, r);
    if (r->end != LANE_SOLVED)
        return;
    int64_t work = r->prop_work;
    if (s->pf != nullptr && s->node > 1) {
        const int64_t w0 = work;
        if (!proof_view_sync(&p->pv, s->pf, s->ilo, s->ihi, &work)) {
            r->end = LANE_FAILED;
            r->st = JAOS_ERR_OUT_OF_MEMORY;
            return;
        }
        const int got = proofs_propagate(&p->pv.v, s->m, p->lp, cur,
                                         p->pv.pos, s->mark, s->proof_cut,
                                         s->ilo, s->ihi, &work);
        r->pf_ran = true;
        r->pf_work = work - w0;
        r->pf_pruned = p->pv.v.pruned;
        r->pf_fixed = p->pv.v.fixed;
        r->prop_work = work;
        if (got == -2) {
            r->end = LANE_FAILED;
            r->st = JAOS_ERR_OUT_OF_MEMORY;
            return;
        }
        if (got == -1) {
            r->end = LANE_PROOF;
            return;
        }
    }
    node_lane_b(s, p, cur, work, r);
}

static bool node_whole(const jaos_model *m, const double *x)
{
    for (int64_t j = 0; j < m->num_col; j++)
        if (m->col_integer[j] && fabs(x[j] - jm_round(x[j])) > MIP_INT_TOL)
            return false;
    return true;
}

static bool pos_cut_room(bb_pos *p, int64_t nc)
{
    const int64_t n1 = nc > 0 ? nc : 1;
    if (p->x == nullptr) {
        p->x = jm_alloc_array(n1, sizeof *p->x);
        p->cut = jm_alloc_array(n1, sizeof *p->cut);
        p->mbest = jm_alloc_array(n1, sizeof *p->mbest);
        p->magg = jm_alloc_array(n1, sizeof *p->magg);
        p->mdelta = jm_alloc_array(MIP_MIR_DELTAS + 1, sizeof *p->mdelta);
    }
    const int64_t need = nc + p->lp->num_row + 1 + n1;
    if (need > p->row_cap) {
        double *grown = jm_realloc_array(p->row, need, sizeof *p->row);
        if (grown == nullptr)
            return false;
        p->row = grown;
        p->row_cap = need;
    }
    return p->x != nullptr && p->cut != nullptr && p->mbest != nullptr &&
           p->magg != nullptr && p->mdelta != nullptr;
}

static bool node_lane_cuts(const bb_snap *s, bb_pos *p, const bnode *cur,
                           bb_rec *r)
{
    const jaos_model *m = s->m;
    jaos_model *lp = p->lp;
    const bool gomory = s->gomory && cur->depth <= s->cut_depth;
    if ((!gomory && !s->mir) || cur->no_cuts)
        return true;
    double obj = 0.0;
    if (!pos_cut_room(p, m->num_col) || jaos_objective(lp, &obj) != JAOS_OK ||
        jaos_solution(lp, p->x, nullptr, nullptr, nullptr) != JAOS_OK)
        return false;
    const double key = s->sigma * obj;
    if ((s->bk < INFINITY && s->bk - grid_up(s->og, key) <=
                                 s->gap * (s->gap_shift + fabs(s->bk))) ||
        node_whole(m, p->x))
        return true;
    const int64_t before = s->w0 + r->prop_work + r->lp_work;
    int64_t work = before;
    p->cb.n = p->cb.nnz = 0;
    int64_t got = gomory ? gomory_round(m, lp, s->gint, s->gom_row, m->num_row,
                                        p->x, &p->cb, p->row, p->cut, &work)
                         : 0;
    if (got < 0)
        return false;
    if (s->mir) {
        const int64_t mv = mir_round(m, lp, p->x, lp->col_lower,
                                     lp->col_upper, &p->cb, p->cut, p->mbest,
                                     p->mdelta, p->magg, nullptr, s->mir_rows,
                                     s->mir_nz, m->num_row, &work);
        if (mv < 0)
            return false;
        got += mv;
    }
    if (got > 0 && s->node_cut_cap > 0)
        got = cutbuf_keep_best(&p->cb, s->node_cut_cap);
    if (got < 0)
        return false;
    r->prop_work += work - before;
    r->cuts_ran = true;
    r->mir_ran = s->mir;
    if (got == 0)
        return true;
    if (cuts_add(lp, &p->cb) != JAOS_OK)
        return false;
    r->cut_n = got;
    r->cut_solve = true;
    r->key_before = key;
    lane_budget(lp, s, r->prop_work + r->lp_work);
    lp->cfg.perturb_node = lp->cfg.node_devex && s->perturb;
    r->st = jaos_solve(lp);
    lp->cfg.perturb_node = false;
    r->solves++;
    r->lp_work += jaos_work_units(lp);
    r->iters += jaos_iterations(lp);
    return true;
}

typedef struct {
    double lift, gain;
    int64_t tries;
    bool live;
} node_mir_state;

static void node_mir_learn(const jaos_model *m, node_mir_state *s,
                           int64_t nodes, double lift, double gain)
{
    s->tries++;
    s->lift += lift;
    s->gain += gain;
    if (s->tries < MIP_NODE_MIR_TRIAL || s->lift > MIP_NODE_MIR_PAYS * s->gain)
        return;
    if (s->live)
        jm_log(m, JAOS_LOG_PROGRESS,
               "node %lld: MIR cuts at the nodes stop, having lifted the "
               "bound by %.3g against %.3g from branching over %lld nodes",
               (long long)nodes, s->lift, s->gain, (long long)s->tries);
    s->live = false;
}

static double cut_activity(const cutbuf *cb, int64_t c, const double *x)
{
    double a = 0.0;
    for (int64_t p = cb->start[c]; p < cb->start[c + 1]; p++)
        a += cb->val[p] * x[cb->idx[p]];
    return a;
}

typedef struct {
    bool live, open;
    bool *picked, *used, *whole, *global, *rows;
    double *cut, *best, *delta, *agg, *cmag, *nrm;
    int64_t *age, *mark, *sel;
    cutrank *rk;
    int64_t used_cap, global_cap, rows_cap, nrm_cap, age_cap, mark_cap;
    int64_t sel_cap, rk_cap;
    cmir_ctx cx;
    cutbuf kind[3];
    int64_t root_n, seen, stamp, start, from;
    int64_t nodes, seps, back, found, work, search;
    double lift, gain;
    jm_netcut *net;
    int64_t *tl;
    bool *intl;
    int64_t walked, walk;
} node_pool;

static void node_pool_free(node_pool *g)
{
    free(g->picked); free(g->used); free(g->whole); free(g->global);
    free(g->rows); free(g->cut); free(g->best); free(g->delta); free(g->agg);
    free(g->cmag); free(g->nrm); free(g->age); free(g->mark); free(g->sel);
    free(g->rk); free(g->tl); free(g->intl);
    jm_netcut_free(g->net);
    cmir_free(&g->cx);
    for (int k = 0; k < 3; k++)
        cutbuf_free(&g->kind[k]);
}

static bool node_pool_mixed(const jaos_model *m)
{
    for (int64_t i = 0; i < m->num_row; i++) {
        bool whole = false, real = false;
        for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
            const int64_t j = m->ar_index[k];
            if (m->ar_value[k] == 0.0 || m->col_lower[j] == m->col_upper[j])
                continue;
            whole = whole || m->col_integer[j];
            real = real || !m->col_integer[j];
        }
        if (whole && real)
            return true;
    }
    return false;
}

static bool node_pool_open(node_pool *g, const jaos_model *m,
                           const jaos_model *lp, const double *ilo,
                           const double *ihi, bool longer, bool walks,
                           int64_t *work)
{
    if (g->open)
        return true;
    const size_t n = (size_t)m->num_col + 1;
    g->cut = jm_calloc_array(n, sizeof *g->cut);
    g->best = jm_calloc_array(n, sizeof *g->best);
    g->delta = jm_calloc_array(MIP_MIR_DELTAS + 1, sizeof *g->delta);
    g->agg = jm_calloc_array(n, sizeof *g->agg);
    g->cmag = jm_calloc_array(n, sizeof *g->cmag);
    g->picked = jm_calloc_array(n, sizeof *g->picked);
    g->whole = rows_whole(m, lp, work);
    if (g->cut == nullptr || g->best == nullptr || g->delta == nullptr ||
        g->agg == nullptr || g->cmag == nullptr || g->picked == nullptr ||
        g->whole == nullptr || !cmir_init(&g->cx, m->num_col))
        return false;
    g->cx.wide = longer;
    if (!cmir_bounds(m, lp, ilo, ihi, &g->cx, work))
        return false;
    g->open = true;
    if (walks) {
        g->tl = jm_alloc_array(n, sizeof *g->tl);
        g->intl = jm_calloc_array(n, sizeof *g->intl);
        if (g->tl == nullptr || g->intl == nullptr ||
            !jm_netcut_new(m, ilo, ihi, &g->net, work))
            return false;
    }
    return true;
}

static bool node_pool_track(node_pool *g, const cutbuf *pool, bool found)
{
    const int64_t n = pool->n + 1;
    if (!JM_GROW(g->nrm, g->nrm_cap, n) || !JM_GROW(g->age, g->age_cap, n) ||
        !JM_GROW(g->mark, g->mark_cap, n) || !JM_GROW(g->rk, g->rk_cap, n) ||
        !JM_GROW(g->sel, g->sel_cap, n) ||
        !JM_GROW(g->global, g->global_cap, n))
        return false;
    for (int64_t c = g->seen; c < pool->n; c++) {
        double q = 0.0;
        for (int64_t p = pool->start[c]; p < pool->start[c + 1]; p++)
            q += pool->val[p] * pool->val[p];
        g->nrm[c] = sqrt(q);
        g->age[c] = g->mark[c] = 0;
        g->global[c] = found || c < g->root_n;
    }
    g->seen = pool->n;
    return true;
}

static int64_t node_pool_violated(node_pool *g, const cutbuf *pool,
                                  const cutlist *in, const double *x,
                                  bool first, int64_t *work)
{
    int64_t n = 0;
    g->stamp++;
    for (int64_t k = 0; k < in->n; k++) {
        g->mark[in->v[k]] = g->stamp;
        g->age[in->v[k]] = 0;
    }
    for (int64_t c = 0; c < pool->n; c++) {
        if (!g->global[c] || g->mark[c] == g->stamp ||
            g->age[c] > MIP_NODE_POOL_AGE || !(g->nrm[c] > 0.0))
            continue;
        *work += pool->start[c + 1] - pool->start[c];
        const double v = pool->lo[c] - cut_activity(pool, c, x);
        if (v > MIP_NET_POOL_SLACK * (1.0 + fabs(pool->lo[c])) &&
            v > MIP_NET_POOL_EFF * g->nrm[c]) {
            g->rk[n++] = (cutrank){v / g->nrm[c], c};
            g->age[c] = 0;
        } else if (first) {
            g->age[c]++;
        }
    }
    *work += pool->n + in->n;
    if (n > MIP_NODE_POOL_CAP) {
        qsort(g->rk, (size_t)n, sizeof *g->rk, cutrank_cmp);
        n = MIP_NODE_POOL_CAP;
    }
    for (int64_t k = 0; k < n; k++)
        g->sel[k] = g->rk[k].r;
    return n;
}

static int64_t node_pool_separate(node_pool *g, const jaos_model *m,
                                  jaos_model *lp, const double *x,
                                  const double *ilo, const double *ihi,
                                  const bool *gint, const cutlist *in,
                                  int64_t nfixed, cutbuf *pool, int64_t *work)
{
    const int64_t nr = lp->num_row, first = pool->n;
    if (!JM_GROW(g->used, g->used_cap, nr + 1) ||
        !JM_GROW(g->rows, g->rows_cap, nr + 1))
        return -1;
    for (int64_t i = 0; i < nr; i++)
        g->rows[i] = i < m->num_row
            ? m->row_ind_col == nullptr || m->row_ind_col[i] < 0
            : i < nfixed ||
                  (i - nfixed < in->n && g->global[in->v[i - nfixed]]);
    *work += nr;
    g->cx.rows = g->rows;
    for (int k = 0; k < 3; k++)
        g->kind[k].n = g->kind[k].nnz = 0;
    if (mir_round(m, lp, x, ilo, ihi, &g->kind[0], g->cut, g->best, g->delta,
                  g->agg, &g->cx, nullptr, 0, nr, work) < 0)
        return -1;
    for (int simple = 0; simple < 2; simple++)
        if (mir_aggregate_round(m, lp, x, ilo, ihi, &g->kind[1], g->cut,
                                g->best, g->delta, g->agg, g->cmag, g->used,
                                g->picked, MIP_MIR_AGGREGATE, &g->cx,
                                simple == 1, work) < 0)
            return -1;
    if (tableau_mir_round(m, lp, x, ilo, ihi, gint, g->whole, &g->cx,
                          &g->kind[2], work) < 0)
        return -1;
    for (int k = 0; k < 3; k++) {
        if (cutbuf_select(&g->kind[k], m->num_col, MIP_NODE_POOL_CAP,
                          MIP_LATE_PARALLEL, work) < 0)
            return -1;
        for (int64_t c = 0; c < g->kind[k].n; c++)
            if (!cutbuf_append(pool, &g->kind[k], c))
                return -1;
    }
    return node_pool_track(g, pool, true) ? pool->n - first : -1;
}

static int64_t node_pool_paths(node_pool *g, const jaos_model *m,
                               const jaos_model *lp, const double *x,
                               cutbuf *pool, int64_t *work)
{
    const int64_t first = pool->n;
    g->kind[0].n = g->kind[0].nnz = 0;
    if (vub_round(lp, x, &g->cx, &g->kind[0], g->cut, work) < 0 ||
        (g->net != nullptr &&
         path_round(lp, x, g->net, g->agg, g->tl, g->intl,
                    MIP_CUTSET_COST * m->num_nz, &g->kind[0], work) < 0) ||
        cutbuf_select(&g->kind[0], m->num_col, MIP_NODE_POOL_CAP,
                      MIP_CUTSET_PARALLEL, work) < 0)
        return -1;
    for (int64_t c = 0; c < g->kind[0].n; c++)
        if (!cutbuf_append(pool, &g->kind[0], c))
            return -1;
    return node_pool_track(g, pool, true) ? pool->n - first : -1;
}

static void node_pool_learn(const jaos_model *m, node_pool *g, int64_t nodes,
                            double lift, double gain, int64_t work)
{
    g->nodes++;
    g->lift += lift;
    g->gain += gain;
    const double least =
        g->found < MIP_NODE_POOL_FEW * g->seps ? 1.0 : MIP_NODE_POOL_PAYS;
    if (g->seps < MIP_NODE_POOL_TRIAL ||
        g->lift * (double)(work - g->start - g->work) >=
            least * g->gain * (double)g->work)
        return;
    g->live = false;
    jm_log(m, JAOS_LOG_PROGRESS,
           "node %lld: the pool of cuts at the nodes stops, having found %lld "
           "cuts in %lld rounds and lifted the bound by %.3g in %lld work "
           "units against %.3g from branching in %lld", (long long)nodes,
           (long long)g->found, (long long)g->seps, g->lift,
           (long long)g->work, g->gain,
           (long long)(work - g->start - g->work));
}

typedef struct {
    const bb_snap *snap;
    bb_pos *pos;
    bnode *const *round;
    bb_rec *rec;
    int64_t n;
    _Atomic int64_t next;
} bb_lanes;

static void bb_lanes_run(void *arg, int64_t id)
{
    bb_lanes *l = arg;
    (void)id;
    for (;;) {
        const int64_t k = atomic_fetch_add_explicit(&l->next, 1,
                                                    memory_order_relaxed);
        if (k >= l->n)
            return;
        bb_rec *r = &l->rec[k];
        node_lane(l->snap, &l->pos[k], l->round[k], r);
        if (r->end == LANE_SOLVED && r->st == JAOS_OK &&
            jaos_status_of(l->pos[k].lp) == JAOS_SOLVE_OPTIMAL &&
            !node_lane_cuts(l->snap, &l->pos[k], l->round[k], r)) {
            r->end = LANE_FAILED;
            r->st = JAOS_ERR_OUT_OF_MEMORY;
        }
    }
}

static void pos_save(bb_pos *p, jaos_model *lp, int64_t nfixed, int64_t nperm,
                     const cutlist *in_copy, int64_t logn)
{
    p->lp = lp;
    p->nfixed = nfixed;
    p->nperm = nperm;
    p->in_copy = *in_copy;
    p->logn = logn;
}

static void pos_load(const bb_pos *p, jaos_model **lp, int64_t *nfixed,
                     int64_t *nperm, cutlist *in_copy, int64_t *logn)
{
    *lp = p->lp;
    *nfixed = p->nfixed;
    *nperm = p->nperm;
    *in_copy = p->in_copy;
    *logn = p->logn;
}

static void pos_go(bb_pos *pos, int64_t *at, int64_t to, jaos_model **lp,
                   int64_t *nfixed, int64_t *nperm, cutlist *in_copy,
                   int64_t *logn)
{
    if (*at == to)
        return;
    jaos_model *from = *lp;
    pos_save(&pos[*at], from, *nfixed, *nperm, in_copy, *logn);
    pos_load(&pos[to], lp, nfixed, nperm, in_copy, logn);
    jm_probe_spare_free((*lp)->probe_spare);
    (*lp)->probe_spare = from->probe_spare;
    from->probe_spare = nullptr;
    (*lp)->cfg.progress_cb = from->cfg.progress_cb;
    (*lp)->cfg.progress_user = from->cfg.progress_user;
    from->cfg.progress_cb = nullptr;
    from->cfg.progress_user = nullptr;
    *at = to;
}

static void pos_free(bb_pos *p)
{
    jaos_model_free(p->lp);
    free(p->in_copy.v);
    free(p->plo);
    free(p->phi);
    free(p->ouf);
    free(p->cstack);
    free(p->ozero);
    proof_view_free(&p->pv);
    free(p->x);
    free(p->row);
    free(p->cut);
    free(p->mbest);
    free(p->mdelta);
    free(p->magg);
    cutbuf_free(&p->cb);
    memset(p, 0, sizeof *p);
}

static bool root_certifies(jaos_model *m, const jaos_model *lp)
{
    if (!lp->farkas_ok || lp->sol_farkas == nullptr ||
        lp->num_row != m->num_row)
        return false;
    jaos_certificate_report cr;
    if (jaos_check_certificate(m, lp->sol_farkas, jm_primal_tolerance(m),
                               &cr) != JAOS_OK || !cr.certified)
        return false;
    if (jm_model_ensure_solution_arrays(m) != JAOS_OK)
        return false;
    memcpy(m->sol_farkas, lp->sol_farkas,
           (size_t)m->num_row * sizeof *m->sol_farkas);
    m->farkas_ok = true;
    return true;
}

static void root_certificate(jaos_model *m, const jaos_model *lp,
                             int64_t *work)
{
    bool plain = m->num_sos == 0 && m->row_ind_col == nullptr;
    for (int64_t j = 0; plain && m->col_semi != nullptr && j < m->num_col; j++)
        plain = !m->col_semi[j];
    jaos_model *r = nullptr;
    if (plain && jaos_model_copy(m, &r) == JAOS_OK) {
        r->cfg.log_cb = nullptr;
        r->cfg.progress_cb = nullptr;
        r->cfg.incumbent_cb = nullptr;
        jaos_status st = JAOS_OK;
        for (int64_t j = 0; j < m->num_col && st == JAOS_OK; j++)
            st = jaos_set_col_integer(r, j, false);
        budget(r, m, *work);
        if (st == JAOS_OK)
            st = jaos_solve(r);
        if (st == JAOS_OK) {
            *work += jaos_work_units(r);
            if (jaos_status_of(r) == JAOS_SOLVE_INFEASIBLE &&
                root_certifies(m, r)) {
                jm_log(m, JAOS_LOG_SUMMARY, "branch and bound: the "
                       "relaxation as loaded is infeasible, and its ray is "
                       "published");
                jaos_model_free(r);
                return;
            }
        }
        jaos_model_free(r);
    }
    if (lp != nullptr)
        (void)root_certifies(m, lp);
}

typedef struct {
    bool want, asked;
    double *lo, *hi, *start;
    int64_t work, iters, nodes, solves;
    double seconds;
    cutbuf cuts;
    int64_t cuts_lp;
} bb_restart;

static void pseudo_keep(jaos_model *m, const double *pc_sum, const int64_t *pc_n)
{
    const int64_t nc = m->num_col;
    free(m->mip_pseudo);
    m->mip_pseudo = jm_alloc_array(4 * nc + 1, sizeof *m->mip_pseudo);
    for (int64_t k = 0; m->mip_pseudo != nullptr && k < 2 * nc; k++) {
        m->mip_pseudo[k] = pc_sum[k];
        m->mip_pseudo[2 * nc + k] = (double)pc_n[k];
    }
}

typedef struct {
    double *cut, *best, *delta, *agg;
    int rule;
    const double *pc_sum;
    const int64_t *pc_n;
    double sigma, first;
} mir_tools;

typedef struct {
    int64_t work, iters, solves;
} bb_spent;

typedef struct {
    bb_pos pos;
    double first, key, goal;
    int64_t work, cap;
    bool live, armed;
} late_root;

typedef struct {
    const cutbuf *pool;
    const bool *gint, *gom_row;
    kitem *items;
    double *mu;
} late_tools;

static bool late_solve(const jaos_model *m, jaos_model *pv, double *x,
                       double *obj, int64_t *work, bb_spent *spent)
{
    budget(pv, m, *work);
    pv->cfg.perturb_node = true;
    const jaos_status st = jaos_solve(pv);
    spent->solves++;
    *work += jaos_work_units(pv);
    spent->iters += jaos_iterations(pv);
    return st == JAOS_OK && jaos_status_of(pv) == JAOS_SOLVE_OPTIMAL &&
           jaos_objective(pv, obj) == JAOS_OK &&
           jaos_solution(pv, x, nullptr, nullptr, nullptr) == JAOS_OK;
}

static int64_t late_root_cuts(const jaos_model *m, late_root *l, double *x,
                              const double *ilo, const double *ihi,
                              const late_tools *d, cutbuf *took,
                              const mir_tools *t, int64_t work0,
                              bb_spent *spent)
{
    const int64_t nc = m->num_col, nr = m->num_row, nf = l->pos.nfixed;
    double obj_now = 0.0, key_now = l->key;
    double *const obj = &obj_now, *const key = &key_now;
    int64_t work = work0, result = -1, rounds = 0;
    jaos_model *const pv = l->pos.lp;
    cmir_ctx cx = {0};
    cutbuf dp = {0}, cb = {0}, ag = {0}, tm = {0};
    double *cmag = jm_alloc_array(nc > 0 ? nc : 1, sizeof *cmag);
    bool *picked = jm_alloc_array(nc > 0 ? nc : 1, sizeof *picked);
    bool *used = nullptr, *here = nullptr, *whole = nullptr;
    int64_t *in = nullptr, *del = nullptr, *sel = nullptr;
    double *nrm = nullptr, *row = nullptr;
    cutrank *rk = nullptr;
    int64_t used_cap = 0, here_cap = 0, in_cap = 0, del_cap = 0, sel_cap = 0;
    int64_t nrm_cap = 0, row_cap = 0, rk_cap = 0, in_n = 0, nrm_n = 0;
    took->n = took->nnz = 0;
    if (cmag == nullptr || picked == nullptr || !cmir_init(&cx, nc) ||
        !JM_GROW(in, in_cap, l->pos.in_copy.n + 1))
        goto out;
    for (int64_t k = 0; k < l->pos.in_copy.n; k++) {
        if (!cutbuf_append(&dp, d->pool, l->pos.in_copy.v[k]))
            goto out;
        in[in_n++] = k;
    }
    for (int64_t j = 0; j < nc; j++)
        if ((pv->col_lower[j] != ilo[j] || pv->col_upper[j] != ihi[j]) &&
            jaos_set_col_bounds(pv, j, ilo[j], ihi[j]) != JAOS_OK)
            goto out;
    if (jm_model_ensure_rowwise(pv) != JAOS_OK)
        goto out;
    if (!cmir_bounds(m, pv, ilo, ihi, &cx, &work))
        goto out;
    whole = rows_whole(m, pv, &work);
    if (whole == nullptr)
        goto out;
    work += pv->num_nz + pv->num_row + nc + dp.nnz;
    bool ok = late_solve(m, pv, x, obj, &work, spent);
    double window = l->key;
    for (int64_t r = 0; ok && r < MIP_LATE_ROUNDS && !budget_gone(m, work) &&
                        work - work0 < l->cap; r++) {
        int64_t nd = 0, kept = 0;
        if (!JM_GROW(del, del_cap, in_n + 1))
            goto out;
        for (int64_t k = 0; k < in_n; k++) {
            const int64_t c = in[k];
            if (pv->sol_row_status[nf + k] == JAOS_BASIS_BASIC &&
                cut_activity(&dp, c, x) - dp.lo[c] >
                    MIP_NET_POOL_SLACK * (1.0 + fabs(dp.lo[c])))
                del[nd++] = nf + k;
            else
                in[kept++] = c;
        }
        if (nd > 0) {
            if (jaos_set_basis(pv, pv->sol_col_status, pv->sol_row_status) !=
                    JAOS_OK ||
                jaos_delete_rows(pv, nd, del) != JAOS_OK)
                goto out;
            in_n = kept;
            work += pv->num_nz + pv->num_row;
        }
        if (!JM_GROW(here, here_cap, dp.n + 1) ||
            !JM_GROW(nrm, nrm_cap, dp.n + 1) ||
            !JM_GROW(rk, rk_cap, dp.n + 1) || !JM_GROW(sel, sel_cap, dp.n + 1))
            goto out;
        for (int64_t c = nrm_n; c < dp.n; c++) {
            double q = 0.0;
            for (int64_t p = dp.start[c]; p < dp.start[c + 1]; p++)
                q += dp.val[p] * dp.val[p];
            nrm[c] = sqrt(q);
        }
        nrm_n = dp.n;
        for (int64_t c = 0; c < dp.n; c++)
            here[c] = false;
        for (int64_t k = 0; k < in_n; k++)
            here[in[k]] = true;
        int64_t nk = 0;
        for (int64_t c = 0; c < dp.n; c++) {
            if (here[c] || !(nrm[c] > 0.0))
                continue;
            const double v = dp.lo[c] - cut_activity(&dp, c, x);
            if (v > MIP_NET_POOL_SLACK * (1.0 + fabs(dp.lo[c])) &&
                v > MIP_NET_POOL_EFF * nrm[c])
                rk[nk++] = (cutrank){v / nrm[c], c};
        }
        work += dp.nnz + in_n;
        if (nk > MIP_NET_POOL_CAP) {
            qsort(rk, (size_t)nk, sizeof *rk, cutrank_cmp);
            nk = MIP_NET_POOL_CAP;
        }
        if (nd > 0 || nk > 0) {
            for (int64_t k = 0; k < nk; k++)
                sel[k] = rk[k].r;
            if ((nk > 0 && pool_add(pv, &dp, sel, nk) != JAOS_OK) ||
                !JM_GROW(in, in_cap, in_n + nk + 1))
                goto out;
            for (int64_t k = 0; k < nk; k++)
                in[in_n++] = sel[k];
            ok = late_solve(m, pv, x, obj, &work, spent);
            if (!ok)
                break;
            *key = t->sigma * *obj;
        }
        cb.n = cb.nnz = ag.n = ag.nnz = tm.n = tm.nnz = 0;
        if (!JM_GROW(row, row_cap, nc + pv->num_row + 1) ||
            !JM_GROW(used, used_cap, pv->num_row + 1))
            goto out;
        if (gomory_round(m, pv, d->gint, d->gom_row, nr, x, &cb, row, t->cut,
                         &work) < 0)
            goto out;
        if (d->items != nullptr && d->mu != nullptr &&
            cover_round(m, pv, x, ilo, ihi, &cb, d->items, t->cut, d->mu,
                        MIP_COVER_LIFT, &work) < 0)
            goto out;
        if (mir_round(m, pv, x, ilo, ihi, &cb, t->cut, t->best, t->delta,
                      t->agg, &cx, nullptr, 0, pv->num_row, &work) < 0)
            goto out;
        for (int simple = 0; simple < 2; simple++)
            if (mir_aggregate_round(m, pv, x, ilo, ihi, &ag, t->cut, t->best,
                                    t->delta, t->agg, cmag, used, picked,
                                    MIP_MIR_AGGREGATE, &cx, simple == 1,
                                    &work) < 0)
                goto out;
        if (tableau_mir_round(m, pv, x, ilo, ihi, d->gint, whole, &cx, &tm,
                              &work) < 0)
            goto out;
        cutbuf *const kind[] = { &cb, &ag, &tm };
        for (int k = 0; k < 3; k++)
            if (cutbuf_select(kind[k], nc, MIP_NET_CUT_CAP, MIP_LATE_PARALLEL,
                              &work) < 0)
                goto out;
        for (int64_t k = 0; k < ag.n; k++)
            if (!cutbuf_append(&cb, &ag, k))
                goto out;
        for (int64_t k = 0; k < tm.n; k++)
            if (!cutbuf_append(&cb, &tm, k))
                goto out;
        if (cb.n == 0)
            break;
        if (!JM_GROW(in, in_cap, in_n + cb.n + 1))
            goto out;
        for (int64_t k = 0; k < cb.n; k++) {
            if (!cutbuf_append(&dp, &cb, k))
                goto out;
            in[in_n++] = dp.n - 1;
        }
        if (cuts_add(pv, &cb) != JAOS_OK)
            goto out;
        ok = late_solve(m, pv, x, obj, &work, spent);
        if (!ok)
            break;
        *key = t->sigma * *obj;
        rounds++;
        jm_log(m, JAOS_LOG_DETAIL,
               "root, more cuts, round %lld: %lld cuts, relaxation %.17g, "
               "%lld rows", (long long)(r + 1), (long long)cb.n, *obj,
               (long long)pv->num_row);
        if (select_branch(m, x, t->rule, t->pc_sum, t->pc_n) < 0)
            break;
        if ((r + 1) % MIP_LATE_WINDOW == 0) {
            if (*key - window <= MIP_LATE_STALL * (*key - l->first) ||
                *key + MIP_LATE_PACE * (*key - window) < l->goal)
                break;
            window = *key;
        }
    }
    if (ok && rounds > 0) {
        for (int64_t k = 0; k < in_n; k++)
            if (!cutbuf_append(took, &dp, in[k]))
                goto out;
        l->key = *key;
        result = in_n;
    } else {
        result = 0;
    }
out:
    spent->work = work - work0;
    cmir_free(&cx);
    cutbuf_free(&dp); cutbuf_free(&cb); cutbuf_free(&ag); cutbuf_free(&tm);
    free(cmag); free(picked); free(used); free(here); free(whole); free(in);
    free(del); free(sel); free(nrm); free(row); free(rk);
    return result;
}

static int64_t root_mir_steps(const jaos_model *m, jaos_model **lp, double *x,
                              const double *ilo, const double *ihi, cutbuf *cb,
                              cutbuf *took, const mir_tools *t, double *key,
                              double *obj, int64_t work0, bb_spent *spent)
{
    const int64_t nc = m->num_col;
    const double key0 = *key, obj0 = *obj;
    int64_t work = work0, got = 0;
    int64_t result = -1;
    jaos_model *pv = nullptr;
    bool *all = nullptr;
    double *x0 = jm_alloc_array(nc > 0 ? nc : 1, sizeof *x0);
    took->n = took->nnz = 0;
    if (x0 == nullptr || jaos_model_copy(*lp, &pv) != JAOS_OK)
        goto out;
    pv->cfg.node_keep = (*lp)->cfg.node_keep;
    work += pv->num_nz + pv->num_row + nc;
    if (nc > 0)
        memcpy(x0, x, (size_t)nc * sizeof *x0);
    bool ok = true;
    for (int64_t r = 0; r < MIP_MIR_STEPS && !budget_gone(m, work); r++) {
        free(all);
        all = jm_alloc_array(pv->num_row > 0 ? pv->num_row : 1, sizeof *all);
        if (all == nullptr)
            goto out;
        for (int64_t i = 0; i < pv->num_row; i++)
            all[i] = true;
        cb->n = cb->nnz = 0;
        const int64_t n = mir_round(m, pv, x, ilo, ihi, cb, t->cut, t->best,
                                    t->delta, t->agg, nullptr, all, pv->num_nz,
                                    pv->num_row, &work);
        if (n < 0)
            goto out;
        if (n == 0)
            break;
        if (cuts_add(pv, cb) != JAOS_OK)
            goto out;
        for (int64_t k = 0; k < cb->n; k++)
            if (!cutbuf_append(took, cb, k))
                goto out;
        budget(pv, m, work);
        const jaos_status st = jaos_solve(pv);
        spent->solves++;
        work += jaos_work_units(pv);
        spent->iters += jaos_iterations(pv);
        ok = st == JAOS_OK && jaos_status_of(pv) == JAOS_SOLVE_OPTIMAL &&
             jaos_objective(pv, obj) == JAOS_OK &&
             jaos_solution(pv, x, nullptr, nullptr, nullptr) == JAOS_OK;
        if (!ok)
            break;
        got += n;
        const double before = *key;
        *key = t->sigma * *obj;
        if ((r == 0 &&
             *key - key0 < MIP_MIR_STEPS_LIFT * (key0 - t->first)) ||
            *key - before < MIP_MIR_MORE_STALL * (1.0 + fabs(before)) ||
            select_branch(m, x, t->rule, t->pc_sum, t->pc_n) < 0)
            break;
    }
    if (ok && got > 0 && *key - key0 >= MIP_MIR_STEPS_LIFT * (key0 - t->first)) {
        jaos_model_free(*lp);
        *lp = pv;
        pv = nullptr;
        result = got;
    } else {
        if (nc > 0)
            memcpy(x, x0, (size_t)nc * sizeof *x);
        *key = key0;
        *obj = obj0;
        result = 0;
    }
out:
    spent->work = work - work0;
    jaos_model_free(pv);
    free(all);
    free(x0);
    return result;
}

static jaos_status bb_tree(jaos_model *m, bb_restart *rs)
{
    const double t0 = now_seconds();
    m->mip_started = t0;
    const int64_t nc = m->num_col, nr = m->num_row;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    const bool quadratic = jm_model_has_quadratic(m);
    const double gap = m->cfg.mip_gap_set ? m->cfg.mip_gap : MIP_GAP;
    const double gap_shift = m->cfg.mip_gap_rule == JAOS_GAP_RELATIVE ? 0.0
                                                                      : 1.0;
    int64_t og_work = 0;
    bool *implied = jm_calloc_array(nc > 0 ? nc : 1, sizeof *implied);
    const objgrid og = objective_grid(m, sigma, &og_work, implied);
    bool *gom_int = nullptr, *gom_row = nullptr;
    const bool *gint = m->col_integer;
    bool longer = false;
    const bool net = !quadratic && network_shape(m, &longer);
    longer = longer && net;
    const int64_t rounds = m->cfg.mip_cut_rounds_set ? m->cfg.mip_cut_rounds
                                                     : MIP_CUT_ROUNDS;
    const int64_t cover_rounds = m->cfg.mip_cover_rounds_set
        ? m->cfg.mip_cover_rounds : MIP_COVER_ROUNDS;
    const int64_t clique_rounds = m->cfg.mip_clique_rounds_set
        ? m->cfg.mip_clique_rounds : MIP_CLIQUE_ROUNDS;
    const bool mir_more = !m->cfg.mip_mir_rounds_set && !net;
    const int64_t mir_rounds = m->cfg.mip_mir_rounds_set ? m->cfg.mip_mir_rounds
                               : net ? MIP_NET_ROUNDS
                                     : MIP_MIR_MORE;
    int64_t root_rounds = rounds > cover_rounds ? rounds : cover_rounds;
    if (mir_rounds > root_rounds)
        root_rounds = mir_rounds;
    const bool gomory_more = (og.implied > 0 || longer) && !quadratic &&
                             !m->cfg.mip_cut_rounds_set;
    const int64_t gomory_rounds = gomory_more && MIP_GOMORY_MORE > rounds
                                      ? MIP_GOMORY_MORE : rounds;
    if (gomory_rounds > root_rounds)
        root_rounds = gomory_rounds;
    bool gomory_live = true;
    int64_t gomory_done = 0;
    if (clique_rounds > root_rounds)
        root_rounds = clique_rounds;
    const int64_t zh_rounds = m->cfg.mip_zero_half_rounds_set
        ? m->cfg.mip_zero_half_rounds : MIP_ZERO_HALF_ROUNDS;
    if (zh_rounds > root_rounds)
        root_rounds = zh_rounds;
    const int64_t fc_rounds = m->cfg.mip_flow_cover_rounds_set
        ? m->cfg.mip_flow_cover_rounds
        : net ? MIP_NET_ROUNDS : MIP_FLOW_COVER_ROUNDS;
    if (fc_rounds > root_rounds)
        root_rounds = fc_rounds;
    const int64_t hull_rounds = m->cfg.mip_hull_rounds_set
        ? m->cfg.mip_hull_rounds : MIP_HULL_ROUNDS;
    if (hull_rounds > root_rounds)
        root_rounds = hull_rounds;
    const int64_t period_rounds = m->cfg.mip_period_rounds_set
        ? m->cfg.mip_period_rounds : MIP_PERIOD_ROUNDS;
    const int64_t backtrack = m->cfg.mip_dive_backtrack_set
        ? m->cfg.mip_dive_backtrack : MIP_DIVE_BACKTRACK;
    const double dive_gap = m->cfg.mip_dive_gap_set ? m->cfg.mip_dive_gap
                                                    : MIP_DIVE_GAP;
    const bool node_mir = m->cfg.mip_node_mir_set ? m->cfg.mip_node_mir
                                                  : MIP_NODE_MIR && !quadratic;
    const int64_t mir_aggregate = m->cfg.mip_mir_aggregate_set
        ? m->cfg.mip_mir_aggregate : MIP_MIR_AGGREGATE;
    const int64_t dive_heur = m->cfg.mip_dive_heuristic_set
        ? m->cfg.mip_dive_heuristic : MIP_DIVE_HEURISTIC;
    const int64_t dive_heur_depth = m->cfg.mip_dive_heuristic_depth_set
        ? m->cfg.mip_dive_heuristic_depth : MIP_DIVE_HEURISTIC_DEPTH;
    const int64_t rins = m->cfg.mip_rins_set    ? m->cfg.mip_rins
                         : jm_model_has_quadratic(m) ? 0
                                                     : MIP_RINS;
    const int64_t node_select = m->cfg.mip_node_select_set
        ? m->cfg.mip_node_select : MIP_NODE_SELECT;
    const int64_t lb_size = m->cfg.mip_local_branching_set
        ? m->cfg.mip_local_branching : MIP_LOCAL_BRANCHING;
    const int64_t feaspump = m->cfg.mip_feaspump_set ? m->cfg.mip_feaspump
                                                     : MIP_FEASPUMP;
    const bool pump_general = m->cfg.mip_pump_general_set
        ? m->cfg.mip_pump_general : MIP_PUMP_GENERAL;
    const double pump_obj = m->cfg.mip_pump_obj_set ? m->cfg.mip_pump_obj
                                                    : MIP_PUMP_OBJ;
    const bool pump_always = m->cfg.mip_pump_always_set
        ? m->cfg.mip_pump_always : MIP_PUMP_ALWAYS;
    const bool rcfix = m->cfg.mip_rcfix_set ? m->cfg.mip_rcfix : MIP_RCFIX;
    const bool tighten = m->cfg.mip_tighten_set ? m->cfg.mip_tighten
                                                : MIP_TIGHTEN;
    const bool probing = m->cfg.mip_probing_set ? m->cfg.mip_probing
                                                : MIP_PROBING;
    const double probing_cap = m->cfg.mip_probing_cap_set
        ? m->cfg.mip_probing_cap : MIP_PROBING_CAP;
    const bool clique_fix_on = m->cfg.mip_clique_fix_set
        ? m->cfg.mip_clique_fix : MIP_CLIQUE_FIX;
    const bool conflicts_on = m->cfg.mip_conflicts_set
        ? m->cfg.mip_conflicts : MIP_CONFLICTS;
    const int64_t proof_cap = m->cfg.mip_dual_proofs_set
        ? m->cfg.mip_dual_proofs : MIP_DUAL_PROOFS;
    const bool orbital_on = m->cfg.mip_orbital_set
        ? m->cfg.mip_orbital : MIP_ORBITAL;
    const bool symmetry_on = (m->cfg.mip_symmetry_set
        ? m->cfg.mip_symmetry : MIP_SYMMETRY) || orbital_on;
    const int64_t passed_on = m->cfg.node_propagate;
    int64_t propagate = m->cfg.mip_propagate_set ? m->cfg.mip_propagate
                        : quadratic              ? MIP_QUAD_PROPAGATE
                        : passed_on > 0          ? passed_on
                                                 : MIP_PROPAGATE;
    const int64_t propagate_depth = m->cfg.mip_propagate_depth_set
        ? m->cfg.mip_propagate_depth : MIP_PROPAGATE_DEPTH;
    const int64_t noinc_propagate = quadratic || m->cfg.mip_propagate_set
        ? 0 : MIP_NOINC_PROPAGATE;

    const double cut_key = m->cfg.mip_cutoff_set
        ? sigma * m->cfg.mip_cutoff : INFINITY;
    const double degrade = m->cfg.mip_dive_degrade_set
        ? m->cfg.mip_dive_degrade : MIP_DIVE_DEGRADE;
    const bool dive = m->cfg.mip_dive;

    const bool stack_dive = dive && (backtrack > 0 || dive_gap > 0.0);
    const bool heur = !m->cfg.mip_no_heuristics;
    const jaos_branching rule = (jaos_branching)m->cfg.mip_branching;
    const int64_t reliability = rule != JAOS_BRANCH_PSEUDOCOST ? 0
        : m->cfg.mip_reliability_set ? m->cfg.mip_reliability
        : quadratic ? 0 : MIP_RELIABILITY;
    const double probe_cap = m->cfg.mip_probe_cap_set ? m->cfg.mip_probe_cap
                                                      : MIP_PROBE_CAP;
    const int dive_child = m->cfg.mip_dive_child;
    const int64_t cut_depth = m->cfg.mip_cut_depth_set ? m->cfg.mip_cut_depth
                                                       : MIP_CUT_DEPTH;
    const bool cut_drop = !m->cfg.mip_no_cut_drop;
    const int64_t node_cut_cap = m->cfg.mip_node_cut_cap_set
        ? m->cfg.mip_node_cut_cap : MIP_NODE_CUT_CAP;
    const int64_t probe_depth = m->cfg.mip_probe_depth_set
        ? m->cfg.mip_probe_depth : MIP_PROBE_DEPTH;
    const int64_t pool_size = m->cfg.mip_pool_size > 0 ? m->cfg.mip_pool_size : 1;
    const double cut_stall = m->cfg.mip_cut_stall_set ? m->cfg.mip_cut_stall
                             : net ? MIP_NET_STALL
                                   : MIP_CUT_STALL;
    const double node_cut_stall = m->cfg.mip_node_cut_stall_set
        ? m->cfg.mip_node_cut_stall : MIP_NODE_CUT_STALL;
    const bool root_cut_drop = m->cfg.mip_root_cut_drop_set
        ? m->cfg.mip_root_cut_drop : MIP_ROOT_CUT_DROP;
    const bool cover_lift = m->cfg.mip_cover_lift_set ? m->cfg.mip_cover_lift
                                                      : MIP_COVER_LIFT;

    jaos_status rc = JAOS_ERR_OUT_OF_MEMORY;
    jaos_model *lp = nullptr;
    bheap heap = { .by_est = node_select == 1 };
    int64_t npre_n = 0, npre_it = 0, slow_n = 0, slow_it = 0, root_it = 0;
    int64_t root_work = 0;
    int64_t relax_n = 0, relax_it = 0;
    bool slow_nodes = false;
    kheap kh = {0};
    int64_t picks = 0;
    const bool by_rule = m->cfg.mip_tree_batch < 1 && !m->cfg.mip_sub &&
                         !jm_model_has_quadratic(m) &&
                         m->num_nz + nc + nr <= MIP_ROUND_SIZE;
    const int64_t batch = by_rule ? MIP_ROUND_NODES
                          : m->cfg.mip_sub || m->cfg.mip_tree_batch < 1 ? 1
                          : m->cfg.mip_tree_batch > MIP_BATCH_MAX
                              ? MIP_BATCH_MAX : m->cfg.mip_tree_batch;
    bool rounds_on = !by_rule;
    int64_t root_lp = 0;
    double root_open = INFINITY;
    bnode *round[MIP_BATCH_MAX];
    int64_t round_n = 0, round_at = 0;
    bool round_lanes = false;
    bb_pos *pos = nullptr;
    bb_rec rrec[MIP_BATCH_MAX];
    int64_t npos = 0, at = 0, lane_k = -1, lane_cuts_n = 0;
    double round_bk = INFINITY;
    int64_t round_mark = 0;
    int64_t rounds_run = 0, round_nodes = 0, closed_after = 0;
    sub_crew ahead = {
        .size = { .wide = 1.0, .rng = UINT64_C(0x9e3779b97f4a7c15) } };
    int64_t closed_work = 0, resolves = 0;
    incumbent inc = {0};
    cutbuf cb = {0}, pool = {0}, agb = {0}, csb = {0}, vbb = {0};
    jm_netcut *ncut = nullptr;
    jm_percut *pcut = nullptr;
    int64_t periods = 0;
    int64_t cutsets = 0;
    bool agg_live = mir_aggregate > 0 && !jm_model_has_quadratic(m);
    int64_t agg_probes = 0, agg_kept = 0;
    int64_t *act = nullptr;
    int64_t act_n = 0, act_cap = 0;
    int64_t nfixed = nr;
    cutlist in_copy = {0};
    jaos_basis_status *crs = nullptr;
    int64_t crs_cap = 0;
    spool sp = {0};
    int64_t local_cuts = 0;
    node_mir_state mir_node = {0};
    node_pool npool = {0};
    late_root late = {0};
    bool *mir_rows = nullptr;
    int64_t mir_nz = 0, mir_nrows = 0;
    const int64_t work_limit = m->cfg.work_limit;
    const int64_t base_work = m->mip_base_work;
    const int64_t base_iters = m->mip_base_iters;
    bb_spent aside = {0};
    bnode *cur = nullptr, *next = nullptr;
    double *x = nullptr, *row = nullptr, *cut = nullptr;
    int64_t row_cap = 0;
    double *xr = nullptr, *ra = nullptr, *x2 = nullptr;
    double *ilo = nullptr, *ihi = nullptr, *pc_sum = nullptr;
    double *plo = nullptr, *phi = nullptr;
    double *rcd = nullptr;
    int64_t *rcpos = nullptr;
    int64_t *pc_n = nullptr, *cand = nullptr;
    jaos_basis_status *pcs = nullptr, *prs = nullptr;
    int64_t next_id = 0, nodes = 0, solves = 0, cuts = 0, heur_points = 0;
    int64_t probes = 0, capped = 0, cutoff_nodes = 0;
    probe_crew sb_crew = { .threads = jaos_threads_of(m) };
    if (by_rule && sb_crew.threads > batch)
        sb_crew.threads = (int)batch;
    {
        const int64_t most = batch > 2 * MIP_STRONG_CANDIDATES
                                 ? batch : 2 * MIP_STRONG_CANDIDATES;
        sb_crew.workers = (sb_crew.threads < most ? sb_crew.threads : most) - 1;
    }
    int64_t node_rcfixed = 0;
    int64_t dive_points = 0;
    int64_t rins_points = 0;
    int64_t pump_points = 0;
    double rins_key = 0.0;
    bool rins_seen = false;
    int64_t lb_points = 0;
    double lb_key = 0.0;
    bool lb_seen = false;
    bool anneal_done = false;
    bool cutoff_done = false, jump_found = false;
    bool link_done = false;
    bool sched_done = false;
    bool bigm_shape = true, bigm_root = false, bigm_seen = false;
    double bigm_key = 0.0;
    int64_t bigm_spent = 0, bigm_last = 0, bigm_wait = MIP_BIGM_EVERY;
    uint64_t bigm_rng = 0x9E3779B97F4A7C15u;
    ghstate gh = {0};
    int64_t covers = 0;
    int64_t cliques = 0;
    int64_t zero_halves = 0;
    int64_t flow_covers = 0, hulls = 0;
    kitem *items = nullptr;
    double *pbuf = nullptr;
    litval *porder = nullptr;
    clique_table ctab = {0};
    int64_t *cstack = nullptr;
    lpair *pextra = nullptr;
    int64_t npextra = 0, pecap = 0;
    int64_t clique_fixed = 0, clique_cut_nodes = 0, open_splits = 0;
    bool pieces = m->num_sos > 0;
    for (int64_t i = 0; !pieces && m->row_ind_col != nullptr && i < nr; i++)
        pieces = m->row_ind_col[i] >= 0;
    steer sw = {0};
    int64_t nperm = nr;
    jm_symmetry sym = {0};
    bool sym_short = false;
    double sym_moved = 0.0;
    int64_t *ouf = nullptr;
    bool *ozero = nullptr;
    int64_t orbital_fixed = 0, orbital_branches = 0;
    double *cray = nullptr, *cacol = nullptr, *cblo = nullptr;
    int64_t *clast = nullptr;
    int64_t cray_cap = 0, conflicts = 0, conflict_lits = 0;
    proofs pf = {.cap = proof_cap, .off = proof_cap <= 0 || quadratic};
    int64_t *ppos = nullptr;
    double *pdcol = nullptr;
    double *mu = nullptr;
    double *mbest = nullptr, *mdelta = nullptr;
    double *prnd = nullptr;
    double *pprev = nullptr;
    double *pprev2 = nullptr;
    double *magg = nullptr;
    double *mcmag = nullptr;
    bool *mused = nullptr;
    int64_t mused_cap = 0;
    bool *mpicked = nullptr;
    cmir_ctx cmx = {0};
    int64_t sub_spent = 0, sub_last = 0;
    int64_t jump_spent = 0;
    const double heur_cap = net ? MIP_NET_HEUR_CAP : 0.0;
    int64_t heur_amount = 0, heur_stop = 0, root_heur_amount = 0;
    int64_t dive_solve_cap = 0;
    int64_t mirs = 0;
    bnode **dstack = nullptr;
    int64_t dstack_n = 0, dstack_cap = 0, backtracks = 0;
    bool noinc_told = false;
    int64_t first_inc = 0, open_node = MIP_OPEN_NODES;
    int64_t rcfixed = 0;
    int64_t tightened = 0;
    int64_t *rp_del = nullptr, *rp_mark = nullptr, *rp_sel = nullptr;
    jaos_basis_status *rp_basis = nullptr;
    int64_t rp_basis_cap = 0;
    double *rp_nrm = nullptr;
    cutrank *rp_rk = nullptr;
    int64_t rp_del_cap = 0, rp_mark_cap = 0, rp_sel_cap = 0, rp_nrm_cap = 0;
    int64_t rp_rk_cap = 0, rp_nrm_n = 0, rp_dropped = 0, rp_back = 0;

    int64_t work = og_work, iters = 0;
    bool root_cert_tried = false;
    bb_phases ph = {0};
    double best_bound = -INFINITY;
    int64_t parked = 0;
    double parked_key = INFINITY;
    char parked_why[sizeof m->err] = "";
    jaos_solve_status outcome = JAOS_SOLVE_NOT_RUN;
    int64_t *fcol = nullptr;
    double *flo = nullptr, *fhi = nullptr;

    free(m->mip_inc_x);
    m->mip_inc_x = nullptr;
    free(m->mip_pool_x);
    m->mip_pool_x = nullptr;
    free(m->mip_pool_obj);
    m->mip_pool_obj = nullptr;
    m->mip_pool_n = 0;
    m->mip_nodes = m->mip_solves = m->mip_cuts = m->mip_heur = 0;
    m->mip_first_inc = 0;
    m->mip_bound = 0.0;
    m->mip_has_incumbent = false;
    m->mip_start_taken = false;

    m->sol_basis_ok = false;
    m->farkas_ok = false;
    m->ray_ok = false;

    if (m->row_ind_col != nullptr && jm_model_ensure_rowwise(m) != JAOS_OK)
        goto done;
    if (jaos_model_copy(m, &lp) != JAOS_OK)
        goto done;
    lp->cfg.node_solve = true;
    lp->cfg.node_keep = reliability > 0;
    free(lp->col_integer);
    lp->col_integer = nullptr;
    free(lp->col_semi);
    lp->col_semi = nullptr;
    lp->num_sos = 0;
    free(lp->row_ind_col);
    lp->row_ind_col = nullptr;
    free(lp->row_ind_val);
    lp->row_ind_val = nullptr;
    lp->cfg.log_cb = nullptr;
    double prog_bound = sigma * -INFINITY;
    progress_relay relay = {.cb = m->cfg.progress_cb,
                            .user = m->cfg.progress_user,
                            .work = &work, .iters = &iters, .nodes = &nodes,
                            .base_work = m->mip_base_work,
                            .base_iters = m->mip_base_iters,
                            .base_nodes = m->mip_base_nodes,
                            .bound = &prog_bound, .inc = &inc};
    if (m->cfg.progress_cb != nullptr) {
        lp->cfg.progress_cb = progress_relay_fire;
        lp->cfg.progress_user = &relay;
    }
    jaos_clear_basis(lp);

    x = jm_alloc_array(nc > 0 ? nc : 1, sizeof *x);
    xr = jm_alloc_array(nc > 0 ? nc : 1, sizeof *xr);
    x2 = jm_alloc_array(nc > 0 ? nc : 1, sizeof *x2);
    ra = jm_alloc_array(nr > 0 ? nr : 1, sizeof *ra);
    ilo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *ilo);
    ihi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *ihi);
    pc_sum = calloc((size_t)(nc > 0 ? 2 * nc : 1), sizeof *pc_sum);
    pc_n = calloc((size_t)(nc > 0 ? 2 * nc : 1), sizeof *pc_n);
    cand = jm_alloc_array(MIP_STRONG_CANDIDATES, sizeof *cand);
    pcs = jm_alloc_array(nc > 0 ? nc : 1, sizeof *pcs);
    if (propagate > 0 || noinc_propagate > 0) {
        plo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *plo);
        phi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *phi);
        if (plo == nullptr || phi == nullptr)
            goto done;
    }
    fcol = jm_alloc_array(2 * nc + 2, sizeof *fcol);
    flo = jm_alloc_array(2 * nc + 2, sizeof *flo);
    fhi = jm_alloc_array(2 * nc + 2, sizeof *fhi);
    if (x == nullptr || xr == nullptr || x2 == nullptr || ra == nullptr ||
        ilo == nullptr ||
        ihi == nullptr || pc_sum == nullptr || pc_n == nullptr ||
        cand == nullptr || pcs == nullptr || fcol == nullptr ||
        flo == nullptr || fhi == nullptr || implied == nullptr ||
        !spool_init(&sp, pool_size > MIP_CROSS_POOL ? pool_size
                                                    : MIP_CROSS_POOL,
                    nc, m->col_integer))
        goto done;
    if (og.implied > 0) {
        gom_int = jm_alloc_array(nc > 0 ? nc : 1, sizeof *gom_int);
        gom_row = jm_calloc_array(nr > 0 ? nr : 1, sizeof *gom_row);
        if (gom_int == nullptr || gom_row == nullptr ||
            jm_model_ensure_rowwise(m) != JAOS_OK)
            goto done;
        for (int64_t j = 0; j < nc; j++)
            gom_int[j] = m->col_integer[j] || implied[j];
        for (int64_t i = 0; i < nr; i++) {
            bool whole = true, held = false;
            for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1] && whole;
                 k++) {
                const int64_t j = m->ar_index[k];
                whole = gom_int[j] && m->ar_value[k] == floor(m->ar_value[k]);
                held = held || implied[j];
            }
            gom_row[i] = whole && held;
        }
        work += m->num_nz + nc + nr;
        gint = gom_int;
    }

    for (int64_t j = 0; j < nc; j++) {
        ilo[j] = m->col_integer[j] ? ceil(m->col_lower[j]) : m->col_lower[j];
        ihi[j] = m->col_integer[j] ? floor(m->col_upper[j]) : m->col_upper[j];
        if (semi_live(m, j))
            ilo[j] = 0.0;
        else if (m->col_integer[j] && ilo[j] > ihi[j])
            outcome = JAOS_SOLVE_INFEASIBLE;
    }
    if (tighten && outcome == JAOS_SOLVE_NOT_RUN) {
        int64_t rows_tightened = 0, implied_fixed = 0;
        const int64_t tightened =
            tighten_coefficients(m, lp, ilo, ihi, &rows_tightened,
                                 &implied_fixed, &work);
        if (tightened > 0)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "coefficient tightening: %lld coefficients on %lld rows",
                   (long long)tightened, (long long)rows_tightened);
        if (implied_fixed > 0)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "implied bounds: %lld integer columns tightened",
                   (long long)implied_fixed);
        int64_t par_fixed = 0, par_rank = 0, par_rows = 0;
        const int par = parity_fix(m, lp, ilo, ihi, &par_fixed, &par_rank,
                                   &par_rows, &work);
        if (par < 0)
            goto done;
        if (par == 1) {
            outcome = JAOS_SOLVE_INFEASIBLE;
            jm_log(m, JAOS_LOG_SUMMARY,
                   "parity: the equality rows' sums mod 2 contradict each "
                   "other, so no integer point exists");
        } else if (par_rows > 0) {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "parity: %lld rows hold their binaries' sum mod 2, rank "
                   "%lld, %lld binaries fixed",
                   (long long)par_rows, (long long)par_rank,
                   (long long)par_fixed);
        }
        for (int64_t j = 0; j < nc; j++)
            if (m->col_integer[j] && ilo[j] > ihi[j])
                outcome = JAOS_SOLVE_INFEASIBLE;
    }
    if (jm_logging_at(m, JAOS_LOG_SUMMARY)) {
        int64_t nint = 0;
        for (int64_t j = 0; j < nc; j++)
            nint += m->col_integer[j];
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: %lld integer columns of %lld, %lld rounds "
               "of cuts, %lld of MIR over %lld aggregated rows, cuts to "
               "depth %lld%s, dive %s with %lld "
               "backtracks and a resume gap of %g, rounding %s, %s "
               "branching, reliability %lld, probe cap %gx, cut stall %g "
               "at the root and %g below it, root cuts %s, covers %s",
               (long long)nint, (long long)nc, (long long)rounds,
               (long long)mir_rounds, (long long)mir_aggregate,
               (long long)cut_depth,
               node_mir ? " with MIR" : "",
               dive ? dive_child_str(dive_child) : "off",
               (long long)backtrack, dive_gap, heur ? "on" : "off",
               rule == JAOS_BRANCH_MOST_FRACTIONAL ? "most-fractional"
                                                   : "pseudocost",
               (long long)reliability, probe_cap, cut_stall, node_cut_stall,
               root_cut_drop ? "dropped when slack" : "kept",
               cover_lift ? "lifted" : "extended");
        if (og.step > 0.0 && og.implied == 0)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "branch and bound: every integer point's objective is a "
                   "multiple of %.17g from %.17g, so a bound rounds up to the "
                   "next one", og.step, sigma * og.off);
        if (og.step > 0.0 && og.implied > 0)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "branch and bound: %lld continuous columns share rows "
                   "with the ones that carry a cost, and take whole values "
                   "at an optimum, since an equality gives each from whole "
                   "columns, or those rows hold them alone or as "
                   "differences with whole sides; the objective is a "
                   "multiple of %.17g from %.17g, so a bound rounds up to "
                   "the next one, and the Gomory cuts read those columns "
                   "as integer, and the slack of a row they leave all "
                   "integer with whole coefficients",
                   (long long)og.implied, og.step, sigma * og.off);
        if (gomory_more)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "branch and bound: the root's Gomory rounds go past the "
                   "first, up to %lld, while a round lifts the bound by "
                   "%g of it and its cuts hold at most %g times the "
                   "model's nonzeros",
                   (long long)gomory_rounds, MIP_GOMORY_MORE_STALL,
                   MIP_GOMORY_MORE_NZ);
        if (net)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "branch and bound: a third or more of the continuous "
                   "columns sit under a binary, so the root cuts run with "
                   "variable bound substitution for up to %lld rounds",
                   (long long)root_rounds);
    }

    m->mip_ties_by_rows = false;
    if (symmetry_on && outcome == JAOS_SOLVE_NOT_RUN &&
        !budget_gone(m, work)) {
        const int64_t cap = MIP_SYMMETRY_WORK * (m->num_nz + nc + nr + 1);
        const int64_t before = work;
        if (jm_symmetry_find(m, work_cap(m, work, cap), tree_deadline(m), &sym,
                             &work) != JAOS_OK)
            goto done;
        sym_short = work - before >= cap;
        m->mip_sym_gen = sym.found;
        m->mip_sym_orbits = sym.norbit;
        sym_moved = symmetry_moved(m, &sym);
        if (sym.ngen > 0)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "symmetry: %lld generators, %lld orbits of more than one "
                   "column, the largest of %lld",
                   (long long)sym.found, (long long)sym.norbit,
                   (long long)sym.largest);
        if (sym.ngen > 0)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "symmetry: %.3f of the integer columns in orbits of more "
                   "than one", sym_moved);
        if (!symmetry_close(m, &sym, sym_moved, cap, &work))
            goto done;
    }

    if (node_mir) {
        if (jm_model_ensure_rowwise(m) != JAOS_OK)
            goto done;
        mir_rows = jm_calloc_array(nr > 0 ? nr : 1, sizeof *mir_rows);
        if (mir_rows == nullptr)
            goto done;
        for (int64_t i = 0; i < nr; i++) {
            bool all_int = true, step = false;
            for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
                all_int = all_int && m->col_integer[m->ar_index[k]];
                step = step || fabs(m->ar_value[k]) != 1.0;
            }
            for (int side = 0; side < 2; side++) {
                const double b = side == 0 ? m->row_lower[i] : m->row_upper[i];
                step = step || (isfinite(b) && floor(b) != b);
            }
            mir_rows[i] = all_int && step &&
                          m->ar_start[i + 1] > m->ar_start[i];
            if (mir_rows[i]) {
                mir_nrows++;
                mir_nz += m->ar_start[i + 1] - m->ar_start[i];
            }
        }
        mir_node.live = mir_nrows > 0;
        npool.live = !quadratic && !m->cfg.mip_sub && cut_depth > 0 &&
                     node_pool_mixed(m);
    }

    for (; outcome == JAOS_SOLVE_NOT_RUN;) {
        phase_to(&ph, work, PH_OTHER);
        if (sw.rb.has_sol) {
            const double ok = open_bound(&heap, &kh, dstack, dstack_n);
            const int sc = steer_take(m, &sw, lp, &inc, &sp, cut_key, sigma,
                                      nodes,
                                      sigma * (ok < best_bound ? ok : best_bound),
                                      x2, ra, &work);
            if (sc == STEER_ERR)
                goto done;
            if (sc == STEER_STOP) {
                outcome = JAOS_SOLVE_INTERRUPTED;
                break;
            }
        }

        if (nodes > 0) {
            node_free(cur);
            cur = nullptr;
            for (;;) {
                bool resumed = false;
                const bool noinc_dive = !dive && !inc.have &&
                                        nodes >= MIP_NOINC_DIVE_AFTER;
                lane_k = -1;
                if (next != nullptr) {
                    cur = next;
                    next = nullptr;
                } else if (dstack_n > 0 && (stack_dive || noinc_dive) &&
                           (noinc_dive ? backtracks < MIP_NOINC_DIVE_BACKTRACKS
                                       : backtrack == 0 || backtracks < backtrack) &&
                           resume_within(dstack[dstack_n - 1], &heap, &kh, dstack,
                                         dstack_n, dive_gap)) {
                    cur = dstack[--dstack_n];
                    resumed = true;
                } else if (round_at < round_n) {
                    if (round_lanes)
                        lane_k = round_at;
                    cur = round[round_at++];
                    best_bound = bb_round_bound(cur, round, round_at, round_n);
                } else {
                    while (dstack_n > 0) {
                        if (!open_push(&heap, &kh, dstack[dstack_n - 1]))
                            goto done;
                        dstack_n--;
                    }
                    backtracks = 0;
                    if (late.live && !late.armed) {
                        late.armed = true;
                        late.work = work;
                        late.cap = (int64_t)(MIP_LATE_SHARE * (double)work) +
                                   MIP_LATE_FLOOR * (m->num_nz + nc + nr);
                    }
                    if (late.live && work - late.work >= late.cap &&
                        heap.n > 0 && !budget_gone(m, work)) {
                        late.live = false;
                        phase_to(&ph, work, PH_CUTS);
                        if (pos_catch_up(m, late.pos.lp, &sw.log, &pool,
                                         &late.pos.in_copy, &late.pos.nfixed,
                                         &late.pos.nperm, &late.pos.logn,
                                         &work) != JAOS_OK)
                            goto done;
                        const mir_tools tools = {
                            .cut = cut, .best = mbest, .delta = mdelta,
                            .agg = magg, .rule = rule, .pc_sum = pc_sum,
                            .pc_n = pc_n, .sigma = sigma, .first = late.first,
                        };
                        const late_tools from = {
                            .pool = &pool, .gint = gint, .gom_row = gom_row,
                            .items = items, .mu = mu,
                        };
                        bb_spent spent = {0};
                        const double before = late.key;
                        const double tree_at = open_bound(&heap, &kh, dstack, 0);
                        late.goal = tree_at;
                        const int64_t took =
                            late_root_cuts(m, &late, x, ilo, ihi, &from, &agb,
                                           &tools, work, &spent);
                        if (took < 0)
                            goto done;
                        solves += spent.solves;
                        const bool pays = took > 0 && late.key > before &&
                                          late.key >= tree_at;
                        jm_log(m, JAOS_LOG_SUMMARY,
                               "node %lld: more rounds of cuts at the root "
                               "lift its bound from %.17g to %.17g with %lld "
                               "cuts, in %lld solves and %lld work units, "
                               "against %.17g in the tree; %s",
                               (long long)nodes, sigma * before,
                               sigma * late.key, (long long)took,
                               (long long)spent.solves, (long long)spent.work,
                               sigma * tree_at,
                               pays ? "the tree starts again from it"
                                    : "dropped");
                        if (pays) {
                            work += spent.work;
                            iters += spent.iters;
                            while (heap.n > 0)
                                node_free(heap_pop(&heap));
                            kh.n = 0;
                            const int64_t first = pool.n;
                            if (!JM_GROW(act, act_cap, agb.n + 1) ||
                                !node_pool_track(&npool, &pool, false))
                                goto done;
                            act_n = 0;
                            for (int64_t k = 0; k < agb.n; k++) {
                                if (!cutbuf_append(&pool, &agb, k))
                                    goto done;
                                act[act_n++] = first + k;
                            }
                            if (!node_pool_track(&npool, &pool, true))
                                goto done;
                            cuts += agb.n;
                            nshare *sh = node_share(
                                nullptr, nc, late.pos.lp->num_row,
                                late.pos.lp->sol_col_status,
                                late.pos.lp->sol_row_status, act, act_n);
                            bnode *top = node_child(
                                nullptr, sh, late.pos.nfixed, 0, fcol, flo, fhi,
                                late.key, next_id++, 0.0, false, false);
                            if (top == nullptr)
                                goto done;
                            share_drop(sh);
                            top->est = late.key;
                            gh.fresh = true;
                            if (!open_push(&heap, &kh, top))
                                goto done;
                        } else {
                            if (!node_pool_track(&npool, &pool, false))
                                goto done;
                            for (int64_t k = 0; npool.live && k < took; k++)
                                if (!cutbuf_append(&pool, &agb, k))
                                    goto done;
                            if (!node_pool_track(&npool, &pool, true))
                                goto done;
                            aside.work += spent.work;
                            aside.iters += spent.iters;
                            m->mip_base_work += spent.work;
                            m->mip_base_iters += spent.iters;
                            if (work_limit > 0)
                                m->cfg.work_limit =
                                    work_limit > aside.work
                                        ? work_limit - aside.work : 1;
                        }
                        jaos_model_free(late.pos.lp);
                        late.pos.lp = nullptr;
                        phase_to(&ph, work, PH_OTHER);
                    }
                    if (nodes == 1) {
                        root_lp = ph.sum[PH_LP];
                        root_open = open_bound(&heap, &kh, dstack, 0);
                    }
                    if (!rounds_on && nodes > MIP_ROUND_MIN_NODES &&
                        open_bound(&heap, &kh, dstack, 0) - root_open >
                            gap * (gap_shift + fabs(root_open))) {
                        const double spent = (double)(ph.sum[PH_LP] - root_lp);
                        const int64_t trial = m->cfg.round_trial_work;
                        rounds_on = trial > 0
                            ? spent >= (double)trial
                            : spent >= MIP_ROUND_TRIAL_WORK &&
                              spent >= MIP_ROUND_NODE_WORK *
                                           (double)(nodes - 1);
                        if (rounds_on)
                            jm_log(m, JAOS_LOG_SUMMARY,
                                   "node %lld: the node relaxations take %.3g "
                                   "work units each, so the tree goes on in "
                                   "rounds of %lld nodes", (long long)nodes,
                                   spent / (double)(nodes - 1),
                                   (long long)batch);
                    }
                    int64_t want = rounds_on ? batch : 1;
                    if (jm_model_has_quadratic(lp) || budget_gone(m, work))
                        want = 1;
                    if (m->cfg.mip_node_limit > 0 &&
                        m->cfg.mip_node_limit - nodes < want)
                        want = m->cfg.mip_node_limit - nodes > 1
                                   ? m->cfg.mip_node_limit - nodes : 1;
                    if (m->cfg.mip_node_soft > 0 && inc.have &&
                        m->cfg.mip_node_soft - nodes < want)
                        want = m->cfg.mip_node_soft - nodes > 1
                                   ? m->cfg.mip_node_soft - nodes : 1;
                    const double wk = inc.have && inc.key < cut_key
                                          ? inc.key : cut_key;
                    round_n = round_at = 0;
                    while (round_n < want) {
                        bnode *p = open_pick(&heap, &kh,
                                             picks % MIP_ESTIMATE_BOUND_EVERY == 0);
                        if (p == nullptr)
                            break;
                        picks++;
                        if ((round_n > 0 || want > 1) && wk < INFINITY &&
                            wk - grid_up(&og, p->key) <=
                                gap * (gap_shift + fabs(wk))) {
                            node_free(p);
                            continue;
                        }
                        round[round_n++] = p;
                        if (!node_open(p))
                            goto done;
                    }
                    round_lanes = round_n > 1;
                    if (round_lanes && pos == nullptr) {
                        if (jm_model_ensure_rowwise(m) != JAOS_OK)
                            goto done;
                        pos = jm_calloc_array(batch, sizeof *pos);
                        if (pos == nullptr)
                            goto done;
                        npos = batch;
                        at = 0;
                        for (int64_t k = 1; k < npos; k++) {
                            bb_pos *q = &pos[k];
                            if (jaos_model_copy(lp, &q->lp) != JAOS_OK ||
                                !cutlist_set(&q->in_copy, in_copy.v,
                                             in_copy.n))
                                goto done;
                            q->lp->cfg.node_keep = lp->cfg.node_keep;
                            q->lp->cfg.progress_cb = nullptr;
                            q->lp->cfg.progress_user = nullptr;
                            q->nfixed = nfixed;
                            q->nperm = nperm;
                            q->logn = sw.logn;
                            work += lp->num_nz + lp->num_row + lp->num_col;
                        }
                        if (sb_crew.workers > 0 && sb_crew.pool == nullptr)
                            sb_crew.pool = jm_pool_new(sb_crew.workers);
                    }
                    phase_to(&ph, work, PH_LP);
                    if (round_lanes) {
                        const bool lane_cuts = !quadratic && pcut == nullptr &&
                                               m->cfg.node_cb == nullptr;
                        const double bk0 = inc.have && inc.key < cut_key
                                               ? inc.key : cut_key;
                        round_mark = rounds_run + 1;
                        const bb_snap sn = {
                            .m = m, .ilo = ilo, .ihi = ihi, .pool = &pool,
                            .log = &sw.log, .sym = &sym, .ctab = &ctab,
                            .og = &og,
                            .pf = !pf.off && pf.n > 0 ? &pf : nullptr,
                            .sigma = sigma, .gap = gap,
                            .gap_shift = gap_shift, .bk = bk0,
                            .proof_cut = prune_at(&og, bk0, gap, gap_shift),
                            .node = nodes + 1,
                            .passes = propagate > 0 ? propagate
                                      : !inc.have &&
                                              nodes + 1 >= MIP_NOINC_DIVE_AFTER
                                          ? noinc_propagate : 0,
                            .propagate_depth = propagate_depth, .w0 = work,
                            .n = round_n, .mark = round_mark,
                            .orbital = orbital_on,
                            .perturb = node_perturbs(inc.have, relax_it, relax_n),
                            .clique_fix = clique_fix_on,
                            .quadratic = quadratic, .stop_duals = !pf.off,
                            .gomory = lane_cuts &&
                                (m->cfg.mip_cut_depth_set ||
                                 !(sym_moved >= MIP_SYMMETRY_CUTS)),
                            .mir = lane_cuts && mir_node.live,
                            .gint = gint, .gom_row = gom_row,
                            .mir_rows = mir_rows, .mir_nz = mir_nz,
                            .cut_depth = cut_depth,
                            .node_cut_cap = node_cut_cap };
                        const jaos_progress_fn pcb = lp->cfg.progress_cb;
                        void *const puser = lp->cfg.progress_user;
                        lp->cfg.progress_cb = nullptr;
                        lp->cfg.progress_user = nullptr;
                        pos_save(&pos[at], lp, nfixed, nperm, &in_copy,
                                 sw.logn);
                        bb_lanes ln = { .snap = &sn, .pos = pos,
                                        .round = round, .rec = rrec,
                                        .n = round_n };
                        atomic_init(&ln.next, 0);
                        jm_pool_run(sb_crew.pool, round_n, bb_lanes_run, &ln);
                        pos_load(&pos[at], &lp, &nfixed, &nperm, &in_copy,
                                 &sw.logn);
                        lp->cfg.progress_cb = pcb;
                        lp->cfg.progress_user = puser;
                        pos_go(pos, &at, 0, &lp, &nfixed, &nperm, &in_copy,
                               &sw.logn);
                        bool failed = false;
                        for (int64_t k = 0; k < round_n; k++) {
                            const bb_rec *r = &rrec[k];
                            failed = failed || r->end == LANE_FAILED;
                            phase_to(&ph, work, PH_PROP);
                            work += r->prop_work;
                            phase_to(&ph, work, PH_LP);
                            work += r->lp_work;
                            iters += r->iters;
                            solves += r->solves;
                            sw.caught += r->caught;
                        }
                        if (failed)
                            goto done;
                        for (int64_t k = 0; k < round_n; k++) {
                            cutlist *in = k == at ? &in_copy : &pos[k].in_copy;
                            rrec[k].cut_first = pool.n;
                            for (int64_t c = 0; c < rrec[k].cut_n; c++) {
                                if (!cutbuf_append(&pool, &pos[k].cb, c) ||
                                    !JM_GROW(in->v, in->cap, in->n + 1))
                                    goto done;
                                in->v[in->n++] = pool.n - 1;
                            }
                            lane_cuts_n += rrec[k].cut_n;
                        }
                        rounds_run++;
                        ahead.round = rounds_run;
                        ahead.pool = sb_crew.pool;
                        round_nodes += round_n;
                        round_bk = bk0;
                        lane_k = 0;
                    }
                    phase_to(&ph, work, PH_OTHER);
                    cur = round_n > 0 ? round[round_at++] : nullptr;
                    if (cur == nullptr)
                        break;
                    best_bound = bb_round_bound(cur, round, round_at, round_n);
                }

                const double bk = inc.have && inc.key < cut_key ? inc.key
                                                                : cut_key;
                if (bk < INFINITY &&
                    bk - grid_up(&og, cur->key) <=
                        gap * (gap_shift + fabs(bk))) {
                    if (lane_k >= 0) {
                        closed_after++;
                        closed_work += rrec[lane_k].prop_work +
                                       rrec[lane_k].lp_work;
                    }
                    node_free(cur);
                    cur = nullptr;
                    continue;
                }

                if (resumed)
                    backtracks++;
                break;
            }
            if (cur == nullptr) {
                outcome = inc.have ? JAOS_SOLVE_OPTIMAL : JAOS_SOLVE_INFEASIBLE;
                break;
            }
            if (!node_open(cur))
                goto done;
        }

        if (m->cfg.work_limit > 0 && work >= m->cfg.work_limit) {
            outcome = JAOS_SOLVE_WORK_LIMIT;
            break;
        }
        if (m->cfg.time_limit > 0.0 && now_seconds() - t0 >= m->cfg.time_limit) {
            outcome = JAOS_SOLVE_TIME_LIMIT;
            break;
        }
        if (m->cfg.mip_node_limit > 0 && nodes >= m->cfg.mip_node_limit) {
            outcome = JAOS_SOLVE_NODE_LIMIT;
            break;
        }
        if (m->cfg.mip_node_soft > 0 && nodes >= m->cfg.mip_node_soft &&
            inc.have) {
            outcome = JAOS_SOLVE_NODE_LIMIT;
            break;
        }
        if (m->mip_soft_work > 0 && nodes > 0 && work >= m->mip_soft_work) {
            double ok = open_bound(&heap, &kh, dstack, dstack_n);
            if (parked_key < ok)
                ok = parked_key;
            if (best_bound < ok)
                ok = best_bound;
            if (cur != nullptr && cur->key < ok)
                ok = cur->key;
            const bool lost = !(grid_up(&og, ok) > sigma * m->mip_soft_bound);
            m->mip_soft_work = 0;
            m->mip_soft_bound = sigma * grid_up(&og, ok);
            if (lost) {
                m->mip_soft_lost = true;
                outcome = JAOS_SOLVE_NODE_LIMIT;
                break;
            }
        }

        if (pos != nullptr)
            pos_go(pos, &at, lane_k >= 0 ? lane_k : 0, &lp, &nfixed, &nperm,
                   &in_copy, &sw.logn);
        const int64_t depth_here = nodes > 0 ? cur->depth : 0;
        bool stalled = false;
        act_n = 0;
        if (nodes > 0 && cur->ncuts > 0) {
            if (!JM_GROW(act, act_cap, cur->ncuts))
                goto done;
            memcpy(act, cur->cuts, (size_t)cur->ncuts * sizeof *act);
            act_n = cur->ncuts;
        }
        if (lane_k >= 0 && rrec[lane_k].cut_n > 0) {
            const int64_t add = rrec[lane_k].cut_n;
            if (!JM_GROW(act, act_cap, act_n + add))
                goto done;
            for (int64_t c = 0; c < add; c++)
                act[act_n++] = rrec[lane_k].cut_first + c;
            cuts += add;
            local_cuts += add;
        }
        nodes++;

        phase_to(&ph, work, PH_PROP);
        bb_rec rec;
        bb_snap sn = {0};
        bb_pos here = {0};
        if (lane_k >= 0) {
            rec = rrec[lane_k];
        } else {
            const double sol_bk = inc.have && inc.key < cut_key ? inc.key
                                                                : cut_key;
            sn = (bb_snap){
                .m = m, .ilo = ilo, .ihi = ihi, .pool = &pool,
                .log = &sw.log, .sym = &sym, .ctab = &ctab, .og = &og,
                .sigma = sigma, .gap = gap, .gap_shift = gap_shift,
                .bk = sol_bk, .node = nodes,
                .passes = propagate > 0 ? propagate
                          : !inc.have && nodes >= MIP_NOINC_DIVE_AFTER
                              ? noinc_propagate : 0,
                .propagate_depth = propagate_depth, .n = 1,
                .orbital = orbital_on, .clique_fix = clique_fix_on,
                .perturb = node_perturbs(inc.have, relax_it, relax_n),
                .quadratic = quadratic };
            here = (bb_pos){ .lp = lp, .nfixed = nfixed, .nperm = nperm,
                             .logn = sw.logn, .in_copy = in_copy, .plo = plo,
                             .phi = phi, .ouf = ouf, .cstack = cstack,
                             .ozero = ozero };
            node_lane_a(&sn, &here, cur, &rec);
            nfixed = here.nfixed;
            nperm = here.nperm;
            sw.logn = here.logn;
            in_copy = here.in_copy;
            ouf = here.ouf;
            ozero = here.ozero;
            cstack = here.cstack;
            if (rec.end == LANE_FAILED)
                goto done;
            work += rec.prop_work;
            sw.caught += rec.caught;
        }
        orbital_fixed += rec.orbital_fixed;
        clique_fixed += rec.clique_fixed;
        if (rec.end == LANE_CLIQUE) {
            clique_cut_nodes++;
            jm_log(m, JAOS_LOG_PROGRESS, "node %lld: infeasible by a clique",
                   (long long)nodes);
            continue;
        }

        if (nodes > 1)
            proof_decide(&pf, m, nodes, cutoff_nodes);
        if (lane_k < 0 && nodes > 1 && !pf.off && pf.n > 0) {
            const double pk = inc.have && inc.key < cut_key ? inc.key : cut_key;
            const int64_t w0 = work;
            const int got = proofs_propagate(&pf, m, lp, cur, ppos, nodes,
                                             prune_at(&og, pk, gap, gap_shift),
                                             ilo, ihi, &work);
            pf.work += work - w0;
            pf.wwork += work - w0;
            pf.wnodes++;
            if (got == -2)
                goto done;
            proof_window(&pf, m, nodes, &work);
            if (got == -1) {
                jm_log(m, JAOS_LOG_PROGRESS,
                       "node %lld: cut by a proof", (long long)nodes);
                continue;
            }
        }
        if (lane_k >= 0 && rec.pf_ran) {
            pf.pruned += rec.pf_pruned;
            pf.fixed += rec.pf_fixed;
            if (!pf.off && pf.len != nullptr) {
                const int64_t w0 = work;
                proof_marks(&pf, &pos[lane_k].pv, round_mark, nodes, &work);
                pf.work += rec.pf_work + work - w0;
                pf.wwork += rec.pf_work + work - w0;
                pf.wnodes++;
                proof_window(&pf, m, nodes, &work);
            }
            if (rec.end == LANE_PROOF) {
                jm_log(m, JAOS_LOG_PROGRESS,
                       "node %lld: cut by a proof", (long long)nodes);
                continue;
            }
        }

        if (lane_k < 0) {
            sn.w0 = work;
            sn.stop_duals = !pf.off;
            node_lane_b(&sn, &here, cur, 0, &rec);
            plo = here.plo;
            phi = here.phi;
            if (rec.end == LANE_FAILED)
                goto done;
            work += rec.prop_work;
        }
        tightened += rec.tightened;
        if (rec.end == LANE_PROP) {
            jm_log(m, JAOS_LOG_PROGRESS,
                   "node %lld: infeasible by propagation", (long long)nodes);
            continue;
        }
        if (nodes == 1 && rec.tightened > 0) {
            for (int64_t j = 0; j < nc; j++) {
                if (!m->col_integer[j])
                    continue;
                ilo[j] = lp->col_lower[j];
                ihi[j] = lp->col_upper[j];
            }
        }
        phase_to(&ph, work, PH_LP);
        if (lane_k < 0) {
            solves += rec.solves;
            work += rec.lp_work;
            iters += rec.iters;
            if (nodes == 1 && rec.lp_work > 0)
                dive_solve_cap =
                    (int64_t)(MIP_DIVE_SOLVE_CAP * (double)rec.lp_work) + 1;
        } else {
            const bool ran = rec.end == LANE_SOLVED && rec.st == JAOS_OK;
            const jaos_solve_status ls = ran ? jaos_status_of(lp)
                                             : JAOS_SOLVE_NOT_RUN;
            bool again = false;
            if (ls == JAOS_SOLVE_OPTIMAL && sw.logn < sw.log.n) {
                if (jaos_solution(lp, x, nullptr, nullptr, nullptr) != JAOS_OK)
                    goto done;
                const rowbuf *lg = &sw.log;
                const double tol = jm_primal_tolerance(m);
                for (int64_t r = sw.logn; r < lg->n && !again; r++) {
                    double a = 0.0;
                    for (int64_t p = lg->start[r]; p < lg->start[r + 1]; p++)
                        a += lg->val[p] * x[lg->idx[p]];
                    again = a < lg->lo[r] - tol * (1.0 + fabs(lg->lo[r])) ||
                            a > lg->up[r] + tol * (1.0 + fabs(lg->up[r]));
                }
                work += lg->start[lg->n] - lg->start[sw.logn];
            }
            if (ls == JAOS_SOLVE_WORK_LIMIT && m->cfg.work_limit > 0 &&
                work < m->cfg.work_limit)
                again = true;
            if (again) {
                if (sw.logn < sw.log.n)
                    sw.caught++;
                if (pos_catch_up(m, lp, &sw.log, &pool, &in_copy, &nfixed,
                                 &nperm, &sw.logn, &work) != JAOS_OK)
                    goto done;
                const double bk = inc.have && inc.key < cut_key ? inc.key
                                                                : cut_key;
                const bb_snap sa = {
                    .m = m, .og = &og, .sigma = sigma, .gap = gap,
                    .gap_shift = gap_shift, .bk = bk, .node = nodes,
                    .w0 = work, .n = 1, .quadratic = quadratic,
                    .stop_duals = !pf.off };
                bb_rec again_rec = {0};
                lane_solve(&sa, lp, &again_rec);
                solves += again_rec.solves;
                work += again_rec.lp_work;
                iters += again_rec.iters;
                resolves++;
                rec.end = again_rec.end;
                rec.st = again_rec.st;
                rec.cut_bound = again_rec.cut_bound;
                rec.cut_at = again_rec.cut_at;
                rec.node_work = again_rec.node_work;
                rec.cut_solve = false;
                rec.last_iters = again_rec.last_iters;
            }
        }
        int64_t node_work = rec.node_work;
        const int64_t node_iters = rec.last_iters;
        jaos_status st = rec.st;
        if (!pf.off && nodes > 1) {
            pf.wlpw += rec.first_work;
            pf.wlps++;
        }
        if (rec.end == LANE_CUTOFF) {
            pseudocost_learn(cur, rec.cut_bound, nc, pc_sum, pc_n);
            cutoff_nodes++;
            if (!pf.off && lp->stop_duals_ok) {
                phase_to(&ph, work, PH_PROP);
                if (pf.len == nullptr) {
                    ppos = jm_alloc_array(nc > 0 ? nc : 1, sizeof *ppos);
                    pdcol = jm_alloc_array(nc > 0 ? nc : 1, sizeof *pdcol);
                    if (ppos == nullptr || pdcol == nullptr ||
                        !proofs_init(&pf, nc, ilo, ihi))
                        goto done;
                    for (int64_t j = 0; j < nc; j++)
                        ppos[j] = -1;
                }
                const int64_t w0 = work;
                double base = 0.0;
                if (!stop_proof(m, lp, cur, ilo, ihi, nfixed, sigma, rec.cut_at,
                                ppos, pdcol, &base, &work))
                    pf.refused++;
                else if (!proof_store(&pf, m, ilo, ihi, pdcol, base, nodes,
                                      &work))
                    goto done;
                pf.work += work - w0;
                pf.wwork += work - w0;
            }
            continue;
        }
        if (lane_k >= 0 && rec.end == LANE_SOLVED && st == JAOS_OK &&
            jaos_status_of(lp) == JAOS_SOLVE_OPTIMAL) {
            const double bk = inc.have && inc.key < cut_key ? inc.key
                                                            : cut_key;
            double lobj = 0.0;
            if (bk < round_bk && jaos_objective(lp, &lobj) == JAOS_OK &&
                bk - grid_up(&og, sigma * lobj) <=
                    gap * (gap_shift + fabs(bk))) {
                pseudocost_learn(cur,
                                 rec.cut_solve ? rec.key_before : sigma * lobj,
                                 nc, pc_sum, pc_n);
                cutoff_nodes++;
                closed_after++;
                closed_work += rrec[lane_k].prop_work + rrec[lane_k].lp_work;
                continue;
            }
        }

        if (nodes == 1 && root_it == 0) {
            root_it = rec.last_iters > 0 ? rec.last_iters : 1;
            root_work = jaos_work_units(lp);
        }
        if (nodes > 1) {
            relax_n++;
            relax_it += rec.last_iters;
        }
        if (nodes > 1 && !slow_nodes) {
            slow_n++;
            slow_it += rec.last_iters;
            const int64_t each = MIP_LOCAL_BRANCHING_SLOWER *
                                 (root_it > lp->num_row ? root_it : lp->num_row);
            if (slow_it > slow_n * each) {
                slow_nodes = true;
                jm_log(m, JAOS_LOG_SUMMARY,
                       "node %lld: %lld node relaxations took %lld iterations, "
                       "more than %lld times the root's first relaxation, "
                       "%lld, and the rows, %lld, each; local branching runs "
                       "around each new incumbent", (long long)nodes,
                       (long long)slow_n, (long long)slow_it,
                       (long long)MIP_LOCAL_BRANCHING_SLOWER,
                       (long long)root_it, (long long)lp->num_row);
            }
        }
        if (nodes > 1 && !lp->cfg.node_no_presolve &&
            npre_n < MIP_NODE_PRESOLVE_TRIAL) {
            npre_n++;
            npre_it += rec.last_iters;
            if ((double)npre_it >
                MIP_NODE_PRESOLVE_ITERS * (double)MIP_NODE_PRESOLVE_TRIAL) {
                lp->cfg.node_no_presolve = true;
                for (int64_t k = 0; k < npos; k++)
                    if (pos[k].lp != nullptr)
                        pos[k].lp->cfg.node_no_presolve = true;
                jm_log(m, JAOS_LOG_SUMMARY,
                       "node %lld: the first %lld node relaxations took %.1f "
                       "iterations each; the nodes after them skip presolve",
                       (long long)nodes, (long long)npre_n,
                       (double)npre_it / (double)npre_n);
            }
        }
        phase_to(&ph, work, PH_OTHER);
        if (nodes > 1 &&
            (st == JAOS_ERR_NUMERICAL ||
             (st == JAOS_OK &&
              jaos_status_of(lp) == JAOS_SOLVE_NUMERICAL_ERROR))) {
            if (parked++ == 0)
                snprintf(parked_why, sizeof parked_why, "node %lld: %s",
                         (long long)nodes, jaos_model_error(lp));
            if (cur->key < parked_key)
                parked_key = cur->key;
            jm_log(m, JAOS_LOG_PROGRESS,
                   "node %lld: the relaxation failed, set aside with its "
                   "bound", (long long)nodes);
            continue;
        }
        if (st != JAOS_OK) {
            if (st == JAOS_ERR_NUMERICAL) {
                outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                jm_set_err(m, "node %lld: %s", (long long)nodes,
                           jaos_model_error(lp));
                break;
            }
            goto done;
        }
        jaos_solve_status ns = jaos_status_of(lp);
        if (nodes == 1)
            root_cert_tried = true;
        if (ns == JAOS_SOLVE_INFEASIBLE && rec.cut_solve) {
            const double nbk = inc.have && inc.key < cut_key ? inc.key
                                                             : cut_key;
            const double gain =
                isfinite(cur->key) && rec.key_before > cur->key
                    ? rec.key_before - cur->key : 0.0;
            if (rec.mir_ran)
                node_mir_learn(m, &mir_node, nodes,
                               isfinite(nbk) && nbk > rec.key_before
                                   ? nbk - rec.key_before : gain, gain);
            pseudocost_learn(cur, rec.key_before, nc, pc_sum, pc_n);
            continue;
        }
        if (ns == JAOS_SOLVE_INFEASIBLE) {
            if (nodes == 1)
                root_certificate(m, lp, &work);
            if (conflicts_on && nodes > 1) {
                phase_to(&ph, work, PH_PROP);
                if (cacol == nullptr) {
                    cacol = jm_alloc_array(nc > 0 ? 3 * nc : 1, sizeof *cacol);
                    clast = jm_alloc_array(nc > 0 ? nc : 1, sizeof *clast);
                    if (cacol == nullptr || clast == nullptr)
                        goto done;
                    cblo = cacol + nc;
                }
                if (!JM_GROW(cray, cray_cap, lp->num_row + 1))
                    goto done;
                const int64_t got = conflict_row(m, lp, cur, ilo, ihi, nfixed,
                                                 cray, cacol, clast, cblo,
                                                 cblo + nc, &sw.rb, &work);
                if (got < 0)
                    goto done;
                if (got > 0) {
                    bool violated = false;
                    if (steer_flush(m, lp, &sw, &pool, &in_copy, &nfixed,
                                    &nperm, nullptr, &violated, &work)
                        != JAOS_OK)
                        goto done;
                    conflicts++;
                    conflict_lits += got;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "node %lld: a conflict over %lld binaries",
                           (long long)nodes, (long long)got);
                }
            }
            continue;
        }
        if (ns == JAOS_SOLVE_UNBOUNDED) {
            int64_t nd = 0, nu = 0;
            int64_t *const ocol = fcol + nc + 1;
            double *const olo = flo + nc + 1, *const ohi = fhi + nc + 1;
            if (pieces &&
                jm_open_piece(m, lp->col_lower, lp->col_upper, fcol, flo, fhi,
                              &nd, ocol, olo, ohi, &nu)) {
                if (!open_split(lp, cur, nfixed, act, act_n, fcol, flo, fhi,
                                nd, ocol, olo, ohi, nu, &next_id, &heap, &kh))
                    goto done;
                open_splits++;
                continue;
            }
            jaos_solve_status got = JAOS_SOLVE_NOT_RUN;
            if (unbounded_or_infeasible(m, pieces ? lp : nullptr, ilo, ihi,
                                        &work, &got) != JAOS_OK)
                goto done;
            if (pieces && got == JAOS_SOLVE_INFEASIBLE)
                continue;
            outcome = got;
            break;
        }
        if (ns != JAOS_SOLVE_OPTIMAL) {
            if (ns == JAOS_SOLVE_NUMERICAL_ERROR)
                jm_set_err(m, "node %lld: %s", (long long)nodes,
                           jaos_model_error(lp));
            outcome = ns;
            break;
        }

        double obj = 0.0;
        if (jaos_objective(lp, &obj) != JAOS_OK ||
            jaos_solution(lp, x, nullptr, nullptr, nullptr) != JAOS_OK)
            goto done;
        double key = sigma * obj;

        if (nodes == 1 && probing) {
            phase_to(&ph, work, PH_PROP);
            if (pbuf == nullptr) {
                pbuf = jm_alloc_array(nc > 0 ? 4 * nc : 1, sizeof *pbuf);
                porder = jm_alloc_array(nc > 0 ? nc : 1, sizeof *porder);
                if (pbuf == nullptr || porder == nullptr)
                    goto done;
            }
            const int64_t cap = probing_cap > 0.0
                ? (int64_t)ceil(probing_cap * (double)node_work) : 0;
            const int64_t before = work;
            probe_report pr;
            if (probe_root(m, lp, x, ilo, ihi, pbuf, porder, cap, &pextra,
                           &npextra, &pecap, &pr, &work) != JAOS_OK)
                goto done;
            if (pr.fractional > 0)
                jm_log(m, JAOS_LOG_SUMMARY,
                       "probing: %lld of %lld fractional binaries probed%s, "
                       "%lld fixed, %lld other bounds implied, %lld "
                       "conflicts found, %lld work against the root's "
                       "%lld%s",
                       (long long)pr.probed, (long long)pr.fractional,
                       pr.capped ? " before the cap" : "",
                       (long long)pr.fixed, (long long)pr.implied,
                       (long long)pr.conflicts,
                       (long long)(work - before), (long long)node_work,
                       pr.infeasible ? ", and one fits neither way" : "");
            if (pr.infeasible) {
                outcome = JAOS_SOLVE_INFEASIBLE;
                break;
            }
            if (pr.fixed + pr.implied > 0) {
                phase_to(&ph, work, PH_LP);
                budget(lp, m, work);
                st = jaos_solve(lp);
                solves++;
                work += jaos_work_units(lp);
                iters += jaos_iterations(lp);
                phase_to(&ph, work, PH_PROP);
                if (st != JAOS_OK) {
                    if (st == JAOS_ERR_NUMERICAL) {
                        outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                        jm_set_err(m, "root after probing: %s",
                                   jaos_model_error(lp));
                        break;
                    }
                    goto done;
                }
                ns = jaos_status_of(lp);
                if (ns == JAOS_SOLVE_INFEASIBLE) {
                    outcome = JAOS_SOLVE_INFEASIBLE;
                    break;
                }
                if (ns != JAOS_SOLVE_OPTIMAL) {
                    if (ns == JAOS_SOLVE_TIME_LIMIT ||
                        ns == JAOS_SOLVE_WORK_LIMIT)
                        best_bound = key;
                    outcome = ns;
                    break;
                }
                if (jaos_objective(lp, &obj) != JAOS_OK ||
                    jaos_solution(lp, x, nullptr, nullptr, nullptr) != JAOS_OK)
                    goto done;
                key = sigma * obj;
            }
        }

        if (nodes == 1 && (clique_rounds > 0 || clique_fix_on)) {
            phase_to(&ph, work, PH_PROP);
            if (items == nullptr)
                items = jm_alloc_array(nc > 0 ? nc : 1, sizeof *items);
            if (items == nullptr)
                goto done;
            if (clique_table_build(m, lp, ilo, ihi, items, pextra, npextra,
                                   &ctab, &work) < 0)
                goto done;
            if (ctab.ne > 0 && clique_fix_on) {
                cstack = jm_alloc_array(2 * nc, sizeof *cstack);
                if (cstack == nullptr)
                    goto done;
            }
            if (ctab.ne > 0) {
                int64_t lits = 0;
                for (int64_t u = 0; u < 2 * nc; u++)
                    lits += ctab.adj_start[u + 1] > ctab.adj_start[u];
                jm_log(m, JAOS_LOG_SUMMARY,
                       "clique table: %lld conflicts over %lld literals, "
                       "%lld of the conflicts from probing",
                       (long long)ctab.ne, (long long)lits,
                       (long long)npextra);
            }
        }

        phase_to(&ph, work, PH_OTHER);
        const double branch_key = rec.cut_solve ? rec.key_before : key;
        if (nodes > 1)
            pseudocost_learn(cur, branch_key, nc, pc_sum, pc_n);
        int64_t branch = select_branch(m, x, rule, pc_sum, pc_n);

        if (nodes == 1 && branch >= 0 && rs != nullptr && rs->cuts.n > 0 &&
            root_cut_drop) {
            int64_t *sel = jm_alloc_array(rs->cuts.n, sizeof *sel);
            if (sel == nullptr)
                goto done;
            int64_t nsel = 0;
            for (int64_t r = 0; r < rs->cuts.n; r++) {
                if (!cutbuf_append(&pool, &rs->cuts, r)) {
                    free(sel);
                    goto done;
                }
                double a = 0.0;
                for (int64_t p = rs->cuts.start[r]; p < rs->cuts.start[r + 1];
                     p++)
                    a += rs->cuts.val[p] * x[rs->cuts.idx[p]];
                const double lo = rs->cuts.lo[r];
                if (r < rs->cuts_lp && lo - a > 1e-6 * (1.0 + fabs(lo)))
                    sel[nsel++] = pool.n - 1;
            }
            work += rs->cuts.nnz + rs->cuts.n;
            if (nsel > 0) {
                if (pool_add(lp, &pool, sel, nsel) != JAOS_OK ||
                    !JM_GROW(act, act_cap, act_n + nsel) ||
                    !JM_GROW(in_copy.v, in_copy.cap, in_copy.n + nsel)) {
                    free(sel);
                    goto done;
                }
                for (int64_t k = 0; k < nsel; k++) {
                    act[act_n++] = sel[k];
                    in_copy.v[in_copy.n++] = sel[k];
                }
                cuts += nsel;
            }
            free(sel);
            jm_log(m, JAOS_LOG_SUMMARY,
                   "root: %lld cuts carried from the root before the restart, "
                   "%lld of them violated", (long long)rs->cuts.n,
                   (long long)nsel);
            if (nsel > 0) {
                phase_to(&ph, work, PH_LP);
                budget(lp, m, work);
                st = jaos_solve(lp);
                solves++;
                work += jaos_work_units(lp);
                iters += jaos_iterations(lp);
                phase_to(&ph, work, PH_OTHER);
                if (st != JAOS_OK) {
                    if (st == JAOS_ERR_NUMERICAL) {
                        outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                        jm_set_err(m, "root, the carried cuts: %s",
                                   jaos_model_error(lp));
                        break;
                    }
                    goto done;
                }
                ns = jaos_status_of(lp);
                if (ns != JAOS_SOLVE_OPTIMAL) {
                    outcome = ns;
                    break;
                }
                if (jaos_objective(lp, &obj) != JAOS_OK ||
                    jaos_solution(lp, x, nullptr, nullptr, nullptr) != JAOS_OK)
                    goto done;
                key = sigma * obj;
                branch = select_branch(m, x, rule, pc_sum, pc_n);
            }
        }
        if (nodes == 1 && branch >= 0 && period_rounds > 0 && !net &&
            !quadratic) {
            if (jm_model_ensure_rowwise(m) != JAOS_OK ||
                !jm_percut_new(m, ilo, ihi, &pcut, &work))
                goto done;
            if (pcut != nullptr && period_rounds > root_rounds)
                root_rounds = period_rounds;
        }
        if (nodes == 1 && branch >= 0 && root_rounds > 0) {

            const int64_t need = nc + lp->num_row + 1 +
                                 (nc + 4 * nr + 1) * root_rounds;
            double *grown = jm_realloc_array(row, need, sizeof *row);
            if (grown == nullptr)
                goto done;
            row = grown;
            row_cap = need;
            if (cut == nullptr)
                cut = jm_alloc_array(nc > 0 ? nc : 1, sizeof *cut);
            if (cut == nullptr)
                goto done;
            if ((cover_rounds > 0 || clique_rounds > 0) && items == nullptr)
                items = jm_alloc_array(nc > 0 ? nc : 1, sizeof *items);
            if (clique_rounds > 0 && items == nullptr)
                goto done;
            if (cover_rounds > 0 && mu == nullptr)
                mu = jm_alloc_array(nc + 1, sizeof *mu);
            if (cover_rounds > 0 && (items == nullptr || mu == nullptr))
                goto done;
            if (mir_rounds > 0 && mbest == nullptr)
                mbest = jm_alloc_array(nc > 0 ? nc : 1, sizeof *mbest);
            if (mir_rounds > 0 && mdelta == nullptr)
                mdelta = jm_alloc_array(MIP_MIR_DELTAS + 1, sizeof *mdelta);
            if (mir_rounds > 0 && magg == nullptr)
                magg = jm_alloc_array(nc > 0 ? nc : 1, sizeof *magg);
            if (mir_rounds > 0 && mir_aggregate > 0 && mused == nullptr) {
                if (!JM_GROW(mused, mused_cap, nr > 0 ? nr : 1))
                    goto done;
                mpicked = jm_alloc_array(nc > 0 ? nc : 1, sizeof *mpicked);
                mcmag = jm_alloc_array(nc > 0 ? nc : 1, sizeof *mcmag);
            }
            if (mir_rounds > 0 && (mbest == nullptr || mdelta == nullptr ||
                                   magg == nullptr ||
                                   (mir_aggregate > 0 &&
                                    (mused == nullptr || mpicked == nullptr ||
                                     mcmag == nullptr))))
                goto done;
            const double key_first = key;
            double key_window = key;
            bool stop = false;
            lp->cfg.cut_resolve = true;
            lp->cfg.perturb_degenerate = true;
            lp->cfg.node_devex = !quadratic;
            for (int64_t r = 0; r < root_rounds && !stop; r++) {
                if (budget_gone(m, work)) {
                    outcome = gone_status(m, work);
                    stop = true;
                    break;
                }
                phase_to(&ph, work, PH_CUTS);
                const int64_t round_nz = lp->num_nz;
                if ((net || pcut != nullptr) && root_cut_drop && r > 0) {
                    assert(lp->num_row == nfixed + in_copy.n);
                    int64_t nd = 0, kept = 0;
                    if (!JM_GROW(rp_del, rp_del_cap, in_copy.n + 1))
                        goto done;
                    for (int64_t k = 0; k < in_copy.n; k++) {
                        const int64_t c = in_copy.v[k];
                        double a = 0.0;
                        for (int64_t p = pool.start[c]; p < pool.start[c + 1]; p++)
                            a += pool.val[p] * x[pool.idx[p]];
                        if (lp->sol_row_status[nfixed + k] == JAOS_BASIS_BASIC &&
                            a - pool.lo[c] >
                                MIP_NET_POOL_SLACK * (1.0 + fabs(pool.lo[c]))) {
                            rp_del[nd++] = nfixed + k;
                            continue;
                        }
                        in_copy.v[kept] = in_copy.v[k];
                        act[kept] = act[k];
                        kept++;
                    }
                    if (nd > 0) {
                        if (jaos_set_basis(lp, lp->sol_col_status,
                                           lp->sol_row_status) != JAOS_OK ||
                            jaos_delete_rows(lp, nd, rp_del) != JAOS_OK)
                            goto done;
                        in_copy.n = kept;
                        act_n = kept;
                        rp_dropped += nd;
                        work += lp->num_nz + lp->num_row;
                    }
                    if (!JM_GROW(rp_mark, rp_mark_cap, pool.n + 1) ||
                        !JM_GROW(rp_nrm, rp_nrm_cap, pool.n + 1) ||
                        !JM_GROW(rp_rk, rp_rk_cap, pool.n + 1) ||
                        !JM_GROW(rp_sel, rp_sel_cap, pool.n + 1))
                        goto done;
                    for (int64_t c = rp_nrm_n; c < pool.n; c++) {
                        double s = 0.0;
                        for (int64_t p = pool.start[c]; p < pool.start[c + 1]; p++)
                            s += pool.val[p] * pool.val[p];
                        rp_nrm[c] = sqrt(s);
                        rp_mark[c] = 0;
                    }
                    rp_nrm_n = pool.n;
                    for (int64_t k = 0; k < in_copy.n; k++)
                        rp_mark[in_copy.v[k]] = r;
                    int64_t nk = 0;
                    for (int64_t c = 0; c < pool.n; c++) {
                        if (rp_mark[c] == r || !(rp_nrm[c] > 0.0))
                            continue;
                        double a = 0.0;
                        for (int64_t p = pool.start[c]; p < pool.start[c + 1]; p++)
                            a += pool.val[p] * x[pool.idx[p]];
                        const double v = pool.lo[c] - a;
                        if (v > MIP_NET_POOL_SLACK * (1.0 + fabs(pool.lo[c])) &&
                            v > MIP_NET_POOL_EFF * rp_nrm[c])
                            rp_rk[nk++] = (cutrank){v / rp_nrm[c], c};
                    }
                    work += pool.nnz + in_copy.n;
                    if (nk > MIP_NET_POOL_CAP) {
                        qsort(rp_rk, (size_t)nk, sizeof *rp_rk, cutrank_cmp);
                        nk = MIP_NET_POOL_CAP;
                    }
                    if (nk > 0 || nd > 0) {
                        for (int64_t k = 0; k < nk; k++)
                            rp_sel[k] = rp_rk[k].r;
                        if ((nk > 0 && pool_add(lp, &pool, rp_sel, nk) !=
                                           JAOS_OK) ||
                            !JM_GROW(act, act_cap, act_n + nk + 1) ||
                            !JM_GROW(in_copy.v, in_copy.cap, in_copy.n + nk + 1))
                            goto done;
                        for (int64_t k = 0; k < nk; k++) {
                            act[act_n++] = rp_sel[k];
                            in_copy.v[in_copy.n++] = rp_sel[k];
                        }
                        rp_back += nk;
                        phase_to(&ph, work, PH_LP);
                        budget(lp, m, work);
                        st = jaos_solve(lp);
                        solves++;
                        work += jaos_work_units(lp);
                        iters += jaos_iterations(lp);
                        phase_to(&ph, work, PH_CUTS);
                        if (st != JAOS_OK) {
                            if (st == JAOS_ERR_NUMERICAL) {
                                outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                                jm_set_err(m, "root cuts, round %lld, the "
                                           "pool: %s", (long long)(r + 1),
                                           jaos_model_error(lp));
                                stop = true;
                                break;
                            }
                            goto done;
                        }
                        ns = jaos_status_of(lp);
                        if (ns != JAOS_SOLVE_OPTIMAL) {
                            outcome = ns;
                            stop = true;
                            break;
                        }
                        if (jaos_objective(lp, &obj) != JAOS_OK ||
                            jaos_solution(lp, x, nullptr, nullptr, nullptr) !=
                                JAOS_OK)
                            goto done;
                        key = sigma * obj;
                    }
                }
                cb.n = cb.nnz = 0;
                int64_t got = 0;
                if (row_cap < nc + lp->num_row + 1) {
                    double *g2 = jm_realloc_array(row, nc + lp->num_row + 1,
                                                  sizeof *row);
                    if (g2 == nullptr)
                        goto done;
                    row = g2;
                    row_cap = nc + lp->num_row + 1;
                }
                if (r < rounds || (r < gomory_rounds && gomory_live)) {
                    got = gomory_round(m, lp, gint, gom_row, nr, x, &cb, row,
                                       cut, &work);
                    if (got > 0)
                        got = cutbuf_keep_sparse(
                            &cb, MIP_GOMORY_ROUND_NZ * (double)lp->num_nz);
                    if (got < 0)
                        goto done;
                    gomory_done++;
                }
                if (r < cover_rounds && !budget_gone(m, work)) {
                    const int64_t cv = cover_round(m, lp, x, ilo, ihi, &cb,
                                                   items, cut, mu, cover_lift,
                                                   &work);
                    if (cv < 0)
                        goto done;
                    covers += cv;
                    got += cv;
                }
                if (r < clique_rounds && !budget_gone(m, work)) {
                    const int64_t qv = clique_round(m, &ctab, x, &cb, cut,
                                                    &work);
                    if (qv < 0)
                        goto done;
                    cliques += qv;
                    got += qv;
                }
                if (r < zh_rounds && !budget_gone(m, work)) {
                    const int64_t zv = zero_half_round(m, lp, x, &cb, cut,
                                                       &work);
                    if (zv < 0)
                        goto done;
                    zero_halves += zv;
                    got += zv;
                }
                if (r < fc_rounds && !budget_gone(m, work)) {
                    const int64_t fv = flow_cover_round(m, lp, x, ilo, ihi,
                                                        &cb, cut, &work);
                    if (fv < 0)
                        goto done;
                    flow_covers += fv;
                    got += fv;
                }
                int64_t hull_got = 0;
                if (r < hull_rounds && !budget_gone(m, work)) {
                    const int64_t hv = hull_round(m, lp, x, ilo, ihi, &cb, cut,
                                                  &work);
                    if (hv < 0)
                        goto done;
                    hulls += hv;
                    got += hv;
                    hull_got = hv;
                }
                if (r < mir_rounds && net && !cmx.built &&
                    !budget_gone(m, work)) {
                    if (cmx.g == nullptr && !cmir_init(&cmx, nc))
                        goto done;
                    cmx.wide = longer;
                    if (!cmir_bounds(m, lp, ilo, ihi, &cmx, &work))
                        goto done;
                }
                int64_t vgot = 0;
                if (r < mir_rounds && longer && !budget_gone(m, work)) {
                    vgot = vub_round(lp, x, &cmx, &vbb, cut, &work);
                    if (vgot < 0)
                        goto done;
                    jm_log(m, JAOS_LOG_DETAIL, "root cuts, round %lld: %lld "
                           "bounds that a row gives a column under a binary",
                           (long long)(r + 1), (long long)vgot);
                }
                if (pcut != nullptr && r < period_rounds &&
                    !budget_gone(m, work)) {
                    const int64_t before_period = work;
                    const int64_t pv = period_round(
                        m, lp, x, pcut, MIP_PERIOD_COST, MIP_PERIOD_CAP,
                        MIP_PERIOD_PARALLEL, &cb, &work);
                    if (pv < 0)
                        goto done;
                    periods += pv;
                    got += pv;
                    jm_log(m, JAOS_LOG_DETAIL,
                           "root cuts, round %lld: %lld cuts from cycles of "
                           "the period, in %lld work units",
                           (long long)(r + 1), (long long)pv,
                           (long long)(work - before_period));
                }
                cmir_ctx *cxp = net ? &cmx : nullptr;
                csb.n = csb.nnz = 0;
                const int64_t before_sets = work;
                if (r < mir_rounds && net && mcmag != nullptr &&
                    !budget_gone(m, work)) {
                    if (r == 0 && !jm_netcut_new(m, ilo, ihi, &ncut, &work))
                        goto done;
                    if (ncut != nullptr &&
                        cutset_round(m, lp, x, ilo, ihi, ncut, &cmx, magg,
                                     mcmag, MIP_CUTSET_COST * lp->num_nz, &csb,
                                     &work) < 0)
                        goto done;
                    const int64_t raw = csb.n;
                    if (cutbuf_select(&csb, nc, MIP_NET_CUT_CAP,
                                      MIP_CUTSET_PARALLEL, &work) < 0)
                        goto done;
                    if (ncut != nullptr)
                        jm_log(m, JAOS_LOG_DETAIL, "root cuts, round %lld: %lld "
                               "node sets, %lld cuts, %lld kept, in %lld work units",
                               (long long)(r + 1), (long long)jm_netcut_sets(ncut),
                               (long long)raw, (long long)csb.n,
                               (long long)(work - before_sets));
                }
                if (r < mir_rounds && !budget_gone(m, work)) {
                    const int64_t mv = mir_round(m, lp, x, ilo, ihi, &cb, cut,
                                                 mbest, mdelta, magg, cxp,
                                                 nullptr, 0,
                                                 net ? lp->num_row : nr,
                                                 &work);
                    if (mv < 0)
                        goto done;
                    mirs += mv;
                    got += mv;
                }
                agb.n = agb.nnz = 0;
                if (r < mir_rounds && agg_live && !budget_gone(m, work)) {
                    if (!JM_GROW(mused, mused_cap, lp->num_row))
                        goto done;
                    const int64_t av = mir_aggregate_round(
                        m, lp, x, ilo, ihi, &agb, cut, mbest, mdelta, magg,
                        mcmag, mused, mpicked, mir_aggregate, cxp, false,
                        &work);
                    if (av < 0)
                        goto done;
                    if (net &&
                        mir_aggregate_round(m, lp, x, ilo, ihi, &agb, cut,
                                            mbest, mdelta, magg, mcmag, mused,
                                            mpicked, mir_aggregate, cxp, true,
                                            &work) < 0)
                        goto done;
                    if (agb.n == 0)
                        agg_live = false;
                }
                got += csb.n + vgot;
                if (got == 0 && agb.n == 0)
                    break;
                if (budget_gone(m, work)) {
                    outcome = gone_status(m, work);
                    stop = true;
                    break;
                }
                if (net) {
                    if (cutbuf_select(&cb, nc, MIP_NET_CUT_CAP,
                                      MIP_NET_PARALLEL, &work) < 0 ||
                        cutbuf_select(&agb, nc, MIP_NET_CUT_CAP,
                                      MIP_NET_PARALLEL, &work) < 0)
                        goto done;
                    for (int64_t k = 0; k < csb.n; k++)
                        if (!cutbuf_append(&cb, &csb, k))
                            goto done;
                    for (int64_t k = 0; k < vbb.n; k++)
                        if (!cutbuf_append(&cb, &vbb, k))
                            goto done;
                    vbb.n = vbb.nnz = 0;
                    cutsets += csb.n;
                    got = cb.n;
                }
                const double key_before = key;
                jaos_model *taken = nullptr;
                bool undone = false;
                for (int pass = 0; pass < 2 && !undone; pass++) {
                    const cutbuf *add = pass == 0 ? &cb : &agb;
                    if (add->n == 0)
                        continue;
                    if (pass == 1 && !net) {
                        agg_probes++;
                        jaos_model *pv = nullptr;
                        if (jaos_model_copy(lp, &pv) != JAOS_OK ||
                            cuts_add(pv, &agb) != JAOS_OK) {
                            jaos_model_free(pv);
                            goto done;
                        }
                        work += lp->num_nz + lp->num_row + lp->num_col;
                        pv->cfg.node_keep = lp->cfg.node_keep;
                        phase_to(&ph, work, PH_LP);
                        budget(pv, m, work);
                        const jaos_status pst = jaos_solve(pv);
                        solves++;
                        work += jaos_work_units(pv);
                        iters += jaos_iterations(pv);
                        phase_to(&ph, work, PH_CUTS);
                        double pobj = 0.0;
                        const bool solved =
                            pst == JAOS_OK &&
                            jaos_status_of(pv) == JAOS_SOLVE_OPTIMAL &&
                            jaos_objective(pv, &pobj) == JAOS_OK;
                        const double gain = solved
                            ? (sigma * pobj - key) / (1.0 + fabs(key)) : 0.0;
                        const bool pays = solved && gain > MIP_MIR_AGG_GAIN;
                        if (pays)
                            taken = pv;
                        else
                            jaos_model_free(pv);
                        jm_log(m, JAOS_LOG_DETAIL,
                               "root cuts, round %lld: %lld aggregated MIR "
                               "cuts lift the bound by %.3e of it on a copy; "
                               "%s", (long long)(r + 1), (long long)agb.n,
                               gain, pays ? "kept" : "dropped, and no more "
                               "aggregation");
                        if (!pays) {
                            agg_live = false;
                            continue;
                        }
                        agg_kept += agb.n;
                        mirs += agb.n;
                        got += agb.n;
                    } else if (pass == 1) {
                        agg_kept += agb.n;
                        mirs += agb.n;
                        got += agb.n;
                    }
                    const int64_t nrow0 = lp->num_row, act0 = act_n;
                    const int64_t copy0 = in_copy.n;
                    const bool undo = taken == nullptr && lp->sol_basis_ok;
                    if (undo) {
                        const int64_t nc0 = lp->num_col;
                        if (!JM_GROW(rp_basis, rp_basis_cap,
                                     nc0 + nrow0 + add->n + 1))
                            goto done;
                        memcpy(rp_basis, lp->sol_col_status,
                               (size_t)nc0 * sizeof *rp_basis);
                        memcpy(rp_basis + nc0, lp->sol_row_status,
                               (size_t)nrow0 * sizeof *rp_basis);
                    }
                    if (taken == nullptr && cuts_add(lp, add) != JAOS_OK)
                        goto done;
                    if (root_cut_drop) {
                        for (int64_t k = 0; k < add->n; k++) {
                            if (!cutbuf_append(&pool, add, k) ||
                                !JM_GROW(act, act_cap, act_n + 1) ||
                                !JM_GROW(in_copy.v, in_copy.cap,
                                         in_copy.n + 1)) {
                                jaos_model_free(taken);
                                goto done;
                            }
                            act[act_n++] = pool.n - 1;
                            in_copy.v[in_copy.n++] = pool.n - 1;
                        }
                    }
                    cuts += pass == 0 ? got : add->n;
                    if (taken != nullptr) {
                        jaos_model_free(lp);
                        lp = taken;
                        taken = nullptr;
                        st = JAOS_OK;
                    } else {
                        phase_to(&ph, work, PH_LP);
                        budget(lp, m, work);
                        st = jaos_solve(lp);
                        solves++;
                        work += jaos_work_units(lp);
                        iters += jaos_iterations(lp);
                        phase_to(&ph, work, PH_CUTS);
                    }
                    if (undo && (st == JAOS_ERR_NUMERICAL ||
                                 (st == JAOS_OK &&
                                  jaos_status_of(lp) ==
                                      JAOS_SOLVE_NUMERICAL_ERROR))) {
                        const int64_t nc0 = lp->num_col;
                        const int64_t nadd = lp->num_row - nrow0;
                        if (!JM_GROW(rp_del, rp_del_cap, nadd + 1))
                            goto done;
                        for (int64_t k = 0; k < nadd; k++) {
                            rp_del[k] = nrow0 + k;
                            rp_basis[nc0 + nrow0 + k] = JAOS_BASIS_BASIC;
                        }
                        if (jaos_set_basis(lp, rp_basis, rp_basis + nc0) !=
                                JAOS_OK ||
                            jaos_delete_rows(lp, nadd, rp_del) != JAOS_OK)
                            goto done;
                        lp->err[0] = '\0';
                        act_n = act0;
                        in_copy.n = copy0;
                        cuts -= pass == 0 ? got : add->n;
                        work += lp->num_nz + lp->num_row;
                        jm_log(m, JAOS_LOG_DETAIL,
                               "root cuts, round %lld: the re-solve ended "
                               "without an answer; its %lld cuts leave the "
                               "relaxation and the rounds stop",
                               (long long)(r + 1), (long long)nadd);
                        phase_to(&ph, work, PH_LP);
                        budget(lp, m, work);
                        st = jaos_solve(lp);
                        solves++;
                        work += jaos_work_units(lp);
                        iters += jaos_iterations(lp);
                        phase_to(&ph, work, PH_CUTS);
                        undone = true;
                    }
                    if (st != JAOS_OK) {
                        if (st == JAOS_ERR_NUMERICAL) {
                            outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                            jm_set_err(m, "root cuts, round %lld: %s",
                                       (long long)(r + 1),
                                       jaos_model_error(lp));
                            stop = true;
                            break;
                        }
                        goto done;
                    }
                    ns = jaos_status_of(lp);
                    if (ns != JAOS_SOLVE_OPTIMAL) {
                        outcome = ns;
                        stop = true;
                        break;
                    }
                    if (jaos_objective(lp, &obj) != JAOS_OK ||
                        jaos_solution(lp, x, nullptr, nullptr, nullptr) !=
                            JAOS_OK)
                        goto done;
                    key = sigma * obj;
                }
                if (undone)
                    break;
                jm_log(m, JAOS_LOG_DETAIL,
                       "root cuts, round %lld: %lld cuts, relaxation %.17g, "
                       "%lld rows", (long long)(r + 1), (long long)got,
                       sigma * key, (long long)lp->num_row);
                if (r + 1 >= rounds &&
                    (key - key_before <
                         MIP_GOMORY_MORE_STALL * (1.0 + fabs(key_before)) ||
                     (double)(lp->num_nz - round_nz) >
                         MIP_GOMORY_MORE_NZ * (double)m->num_nz))
                    gomory_live = false;
                if (stop || got == 0)
                    break;
                branch = select_branch(m, x, rule, pc_sum, pc_n);
                if (branch < 0)
                    break;

                if (cut_stall > 0.0 &&
                    key - key_before < cut_stall * (1.0 + fabs(key_before)))
                    break;
                if (pcut != nullptr && r + 1 < period_rounds) {
                    if ((r + 1) % MIP_PERIOD_WINDOW != 0)
                        continue;
                    if (key - key_window <
                        MIP_PERIOD_STALL * (1.0 + fabs(key_window)))
                        break;
                    key_window = key;
                    continue;
                }
                if (mir_more && r + 1 >= MIP_MIR_ROUNDS &&
                    !(hull_got > 0 && hull_got * MIP_HULL_KEEP >= m->num_row) &&
                    key - key_before <
                        MIP_MIR_MORE_STALL * (1.0 + fabs(key_before)))
                    break;
            }
            if (!stop && !net && mir_rounds > 0 && !quadratic &&
                !m->cfg.mip_mir_steps_off && !budget_gone(m, work) &&
                key - key_first > 1e-9 * (1.0 + fabs(key)) &&
                select_branch(m, x, rule, pc_sum, pc_n) >= 0) {
                const mir_tools tools = {
                    .cut = cut, .best = mbest, .delta = mdelta, .agg = magg,
                    .rule = rule, .pc_sum = pc_sum, .pc_n = pc_n,
                    .sigma = sigma, .first = key_first,
                };
                bb_spent spent = {0};
                const double before = key;
                const int64_t took =
                    root_mir_steps(m, &lp, x, ilo, ihi, &cb, &agb, &tools,
                                   &key, &obj, work, &spent);
                if (took < 0)
                    goto done;
                solves += spent.solves;
                if (took > 0) {
                    work += spent.work;
                    iters += spent.iters;
                    cuts += took;
                    mirs += took;
                    for (int64_t k = 0; k < agb.n && root_cut_drop; k++) {
                        if (!cutbuf_append(&pool, &agb, k) ||
                            !JM_GROW(act, act_cap, act_n + 1) ||
                            !JM_GROW(in_copy.v, in_copy.cap, in_copy.n + 1))
                            goto done;
                        act[act_n++] = pool.n - 1;
                        in_copy.v[in_copy.n++] = pool.n - 1;
                    }
                } else {
                    aside.work += spent.work;
                    aside.iters += spent.iters;
                    m->mip_base_work += spent.work;
                    m->mip_base_iters += spent.iters;
                    if (work_limit > 0)
                        m->cfg.work_limit = work_limit > aside.work
                                                ? work_limit - aside.work : 1;
                }
                jm_log(m, JAOS_LOG_SUMMARY,
                       "root: MIR over every row and cut lifts the relaxation "
                       "by %.6g past the cuts' %.6g with %lld cuts; %s",
                       took > 0 ? key - before : 0.0, before - key_first,
                       (long long)took, took > 0 ? "kept" : "dropped");
            }
            if (pcut != nullptr) {
                const bool pays = periods > 0 &&
                    key - key_first >=
                        MIP_PERIOD_STALL * (1.0 + fabs(key_first));
                jm_log(m, JAOS_LOG_SUMMARY,
                       "root: %lld cuts from cycles of the period; the nodes "
                       "%s them", (long long)periods,
                       pays ? "look for" : "do without");
                if (!pays) {
                    jm_percut_free(pcut);
                    pcut = nullptr;
                }
            }
            if (!stop && !net && !quadratic && root_cut_drop &&
                !m->cfg.mip_sub && rounds > 0 && mir_rounds > 0 &&
                mir_aggregate > 0 &&
                cut != nullptr && mbest != nullptr && mdelta != nullptr &&
                magg != nullptr && lp->sol_basis_ok &&
                lp->num_row == nfixed + in_copy.n) {
                if (jaos_model_copy(lp, &late.pos.lp) != JAOS_OK ||
                    jaos_set_basis(late.pos.lp, lp->sol_col_status,
                                   lp->sol_row_status) != JAOS_OK ||
                    !cutlist_set(&late.pos.in_copy, in_copy.v, in_copy.n))
                    goto done;
                late.pos.lp->cfg.node_keep = lp->cfg.node_keep;
                late.pos.lp->cfg.progress_cb = nullptr;
                late.pos.lp->cfg.progress_user = nullptr;
                late.pos.nfixed = nfixed;
                late.pos.nperm = nperm;
                late.pos.logn = sw.logn;
                late.first = key_first;
                late.key = key;
                late.live = true;
            }
            lp->cfg.cut_resolve = false;
            lp->cfg.perturb_degenerate = false;
            lp->cfg.node_devex = false;
            if (stop) {
                if (outcome == JAOS_SOLVE_TIME_LIMIT ||
                    outcome == JAOS_SOLVE_WORK_LIMIT)
                    best_bound = key;
                break;
            }

            if (node_cut_stall > 0.0 && cuts > 0 &&
                key - key_first < node_cut_stall * (1.0 + fabs(key_first)))
                stalled = true;
        }
        if (nodes == 1) {
            best_bound = key;

            nfixed = root_cut_drop ? nperm : lp->num_row;
            jm_log(m, JAOS_LOG_SUMMARY,
                   "root: relaxation %.17g after %lld cuts, %lld of them "
                   "covers, %lld cliques, %lld zero-half, %lld flow covers, "
                   "%lld hull cuts and %lld MIR",
                   obj, (long long)cuts, (long long)covers,
                   (long long)cliques, (long long)zero_halves,
                   (long long)flow_covers, (long long)hulls, (long long)mirs);
            if (gomory_more)
                jm_log(m, JAOS_LOG_SUMMARY, "root: %lld rounds of Gomory cuts",
                       (long long)gomory_done);
            if (mir_aggregate > 0 && !jm_model_has_quadratic(m))
                jm_log(m, JAOS_LOG_SUMMARY,
                       "root: MIR aggregation kept %lld cuts after %lld "
                       "probes on a copy", (long long)agg_kept,
                       (long long)agg_probes);
            if (cutsets > 0)
                jm_log(m, JAOS_LOG_SUMMARY, "root: %lld cuts from sets of the "
                       "network's nodes", (long long)cutsets);
            if (net && root_cut_drop)
                jm_log(m, JAOS_LOG_SUMMARY,
                       "root: %lld slack cuts left the relaxation between "
                       "rounds and %lld came back from the pool, %lld rows "
                       "at the end", (long long)rp_dropped,
                       (long long)rp_back, (long long)lp->num_row);
        }

        phase_to(&ph, work, PH_HEUR);
        if (nodes == 1 && heur_cap > 0.0)
            heur_amount = (int64_t)(heur_cap * (double)work) + 1;
        if (nodes == 1) {
            const int64_t floor_amount =
                MIP_HEUR_FLOOR * (m->num_nz + nc + m->num_row);
            root_heur_amount = (int64_t)(MIP_HEUR_ROOT * (double)work) + 1;
            if (root_heur_amount < floor_amount)
                root_heur_amount = floor_amount;
        }
        heur_stop = heur_amount > 0 ? work + heur_amount : 0;
        if (nodes == 1 && m->mip_start != nullptr) {
            double hobj = 0.0;
            work += m->num_nz + nc + nr;
            bool fits = false;
            if (jm_mip_start_partial(m)) {
                double *filled = jm_alloc_array(nc > 0 ? nc : 1,
                                                sizeof *filled);
                if (filled == nullptr)
                    goto done;
                int64_t spent = 0;
                const int got = jm_mip_start_complete(m, work, filled, &spent);
                work += spent;
                fits = got == 1 && rounded_point(m, filled, x2, ra, &hobj);
                free(filled);
                if (got < 0)
                    goto done;
                jm_log(m, JAOS_LOG_SUMMARY,
                       "root: the caller's partial start %s",
                       got == 1 ? "was completed by a tree over the columns "
                                  "it leaves open"
                                : "could not be completed");
            } else {
                fits = rounded_point(m, m->mip_start, x2, ra, &hobj);
            }
            if (fits) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key)
                    m->mip_start_taken = true;
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    jm_log(m, JAOS_LOG_SUMMARY,
                           "root: incumbent %.17g from the caller's starting "
                           "point", hobj);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key,
                                            true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            } else {
                jm_log(m, JAOS_LOG_SUMMARY,
                       "root: the caller's starting point is not a feasible "
                       "integer point of this model, and is not taken");
            }
        }

        if (nodes == 1 && quadratic && heur && dive_heur > 0 && branch >= 0 &&
            !inc.have && !budget_gone(m, work)) {
            const char *how = "the relaxation rounded and the rest solved";
            int got = fixed_for_point(m, lp, x, xr, &work, &solves);
            double hobj = 0.0;
            bool fits = got == 1 && rounded_point(m, xr, x2, ra, &hobj);
            if (got >= 0 && !fits && !budget_gone(m, work)) {
                how = "the halving dive";
                got = halve_for_point(m, lp, dive_heur, x, xr, &work,
                                      &solves);
                fits = got == 1 && rounded_point(m, xr, x2, ra, &hobj);
            }
            if (got < 0)
                goto done;
            if (fits) {
                work += m->num_nz + nc + nr;
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "root: incumbent %.17g by %s", hobj, how);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }

        for (int side = 0; side < 2 && nodes == 1 && heur &&
                           !quadratic && branch >= 0 && !budget_gone(m, work);
             side++) {
            const int got = locks_for_point(m, lp, x, side == 1, xr, &work,
                                            &solves);
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "root: incumbent %.17g by rounding %s and solving "
                           "the rest", hobj,
                           side == 1 ? "each column to the side no row locks"
                                     : "the relaxation away from its locks");
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }
        if (outcome == JAOS_SOLVE_INTERRUPTED)
            break;

        if (nodes == 1 && heur && !quadratic && branch >= 0 && !sched_done &&
            !budget_gone(m, work)) {
            sched_done = true;
            int64_t room = MIP_SCHED_WORK * (m->num_nz + nc + nr);
            if (m->cfg.work_limit > 0 && m->cfg.work_limit - work < room)
                room = m->cfg.work_limit - work > 1 ? m->cfg.work_limit - work : 1;
            const double zinc =
                inc.have && inc.key < cut_key ? inc.key : cut_key;
            const int got = sched_for_point(m, lp, ilo, ihi, x, zinc, key, room,
                                            xr, &work, &solves);
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "root: incumbent %.17g by a search over the jobs' "
                           "starts on the chain of profile columns", hobj);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }

        const int64_t jump_room =
            (int64_t)(MIP_FJ_SHARE * (double)work) - jump_spent;
        if (heur && !quadratic && !inc.have && branch >= 0 &&
            (nodes == 1 || (jump_room > 0 && !m->cfg.no_node_jump)) &&
            !budget_gone(m, work)) {
            const int64_t most = MIP_FJ_NODE_WORK * (m->num_nz + nc + nr);
            const int64_t fj_limit =
                nodes == 1 ? (int64_t)(MIP_FJ_ROOT * (double)work)
                           : jump_room < most ? jump_room : most;
            const int64_t before = work;
            int got = fj_for_point(m, lp, ilo, ihi, x, fj_limit, xr, &work,
                                   &solves);
            jump_spent += work - before;
            if (got == 0 && nodes == 1)
                got = fj_for_point(m, lp, ilo, ihi, nullptr, fj_limit, xr,
                                   &work, &solves);
            bool by_swap = false;
            if (got == 0 && nodes == 1) {
                int64_t room = fj_limit > 0 ? fj_limit : 1;
                if (m->cfg.work_limit > 0 && m->cfg.work_limit - work < room)
                    room = m->cfg.work_limit - work > 1
                               ? m->cfg.work_limit - work : 1;
                got = swap_for_point(m, lp, ilo, ihi, sigma * key, room, xr,
                                     &work, &solves);
                by_swap = got == 1;
            }
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jump_found = !by_swap;
                    char where[32] = "root";
                    if (nodes > 1)
                        snprintf(where, sizeof where, "node %lld",
                                 (long long)nodes);
                    jm_log(m, JAOS_LOG_PROGRESS, "%s: incumbent %.17g by %s",
                           where, hobj,
                           by_swap ? "exchanges between assignment rows"
                                   : "feasibility jump");
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }

        if (dive_heur > 0 && branch >= 0 && !budget_gone(m, work) &&
            (cur == nullptr || cur->depth <= dive_heur_depth)) {
            const int got = dive_for_point(m, lp, dive_heur, nullptr, nullptr,
                                           xr, &work, &solves,
                                           inc.have ? heur_stop
                                           : nodes == 1 ? work + root_heur_amount
                                           : 0, dive_solve_cap);
            if (got < 0)
                goto done;
            double hobj = 0.0;

            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    dive_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "node %lld: incumbent %.17g by the dive heuristic",
                           (long long)nodes, hobj);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }

            if (jaos_solution(lp, x, nullptr, nullptr, nullptr) != JAOS_OK)
                goto done;
            if (most_fractional_in(m, x, branch, branch + 1, false) < 0)
                branch = select_branch(m, x, rule, pc_sum, pc_n);
        }

        if (nodes == 1 && feaspump > 0 && branch >= 0 &&
            !budget_gone(m, work) && (!inc.have || pump_always)) {

            if (prnd == nullptr) {
                prnd = jm_alloc_array(nc > 0 ? nc : 1, sizeof *prnd);
                pprev = jm_alloc_array(nc > 0 ? nc : 1, sizeof *pprev);
                pprev2 = jm_alloc_array(nc > 0 ? nc : 1, sizeof *pprev2);
                if (prnd == nullptr || pprev == nullptr || pprev2 == nullptr)
                    goto done;
            }
            const int got = pump_for_point(m, lp, x, feaspump, pump_general,
                                           pump_obj, xr, prnd, pprev, pprev2,
                                           &work, &solves,
                                           inc.have ? heur_stop
                                           : nodes == 1 ? work + root_heur_amount
                                           : 0);
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);

                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    pump_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "root: incumbent %.17g by the feasibility pump",
                           hobj);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }

        ahead.on = lane_k >= 0;
        const bool sub_wait = ahead.of[AHEAD_RINS].sub != nullptr;
        const bool sub_here =
            heur && !quadratic && rins > 0 && branch >= 0 &&
            !budget_gone(m, work) &&
            (sub_wait
                 ? sub_ahead_due(&ahead, AHEAD_RINS)
                 : nodes == 1 ||
                       (inc.have && nodes - sub_last >= MIP_SUBMIP_EVERY &&
                        (double)sub_spent < MIP_SUBMIP_SHARE * (double)work));
        if (sub_here && jm_model_ensure_rowwise(m) != JAOS_OK)
            goto done;
        for (int pass = 0; pass < 2 && sub_here; pass++) {
            if (pass == 0 && (inc.have || nodes > 1))
                continue;
            if (pass == 1 && !inc.have)
                break;
            const int64_t sub_limit =
                nodes > 1 ? (int64_t)(MIP_SUBMIP_SHARE * (double)work) -
                                sub_spent + 1
                          : (int64_t)(MIP_SUBMIP_ROOT * (double)work) + 1;
            const int64_t sub_before = work;
            ahead.how = JAOS_SOLVE_NOT_RUN;
            const int got =
                sub_wait ? sub_ahead_take(&ahead, AHEAD_RINS, nc, &work, xr)
                         : submip_for_point(m, ilo, ihi,
                                            pass == 1 ? inc.x : nullptr,
                                            pass == 1 ? inc.obj : INFINITY, x,
                                            sub_limit, &work, xr, &ahead);
            sub_spent += work - sub_before;
            if (nodes > 1 && got == 0)
                submip_learn(&ahead);
            if (!sub_wait)
                sub_last = nodes;
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "node %lld: incumbent %.17g by a sub-MIP over the "
                           "columns %s", (long long)nodes, hobj,
                           pass == 1 ? "the incumbent and the relaxation "
                                       "disagree on"
                                     : "the relaxation leaves fractional");
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }
        if (outcome == JAOS_SOLVE_INTERRUPTED)
            break;

        if (nodes == 1 && heur && !quadratic && inc.have && jump_found &&
            branch >= 0 && !cutoff_done && !budget_gone(m, work)) {
            cutoff_done = true;
            const int64_t cut_room = (int64_t)(MIP_FJ_ROOT * (double)work);
            const int64_t cut_from = work;
            const int64_t cut_all = 2 * cut_room;
            bool mid = false;
            for (int64_t t = 0; t < MIP_FJ_CUTOFF_TRIES &&
                                work - cut_from < cut_all &&
                                !budget_gone(m, work); t++) {
                const double least = grid_up(&og, key);
                const double close = gap * (gap_shift + fabs(inc.key));
                const double target =
                    mid ? grid_up(&og, least + 0.5 * (inc.key - least)) : least;
                if (!(target < inc.key - close))
                    break;
                jaos_model *cm = cutoff_model(m, sigma, target);
                if (cm == nullptr)
                    break;
                work += m->num_nz + nc + nr;
                const int64_t left = cut_all - (work - cut_from);
                const int got = fj_for_point(cm, lp, ilo, ihi, x,
                                             left < cut_room ? left : cut_room,
                                             xr, &work, &solves);
                jaos_model_free(cm);
                if (got < 0)
                    goto done;
                double hobj = 0.0;
                bool took = false;
                if (got == 1)
                    work += m->num_nz + nc + nr;
                if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                    const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                               &nfixed, &nperm, nodes,
                                               depth_here, sigma * key, x2,
                                               hobj, &work);
                    if (sc == STEER_ERR)
                        goto done;
                    if (sc == STEER_STOP) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                    const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                    if (sc == STEER_OK)
                        spool_offer(&sp, x2, hkey, hobj);
                    if (hkey < cut_key && hkey < inc.key) {
                        if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj,
                                                  hkey))
                            goto done;
                        took = true;
                        heur_points++;
                        jm_log(m, JAOS_LOG_PROGRESS,
                               "root: incumbent %.17g by feasibility jump "
                               "under the objective row %.17g",
                               hobj, sigma * target);
                        if (!incumbent_announce(m, &inc, nodes, sigma * key,
                                                true)) {
                            outcome = JAOS_SOLVE_INTERRUPTED;
                            break;
                        }
                    }
                }
                if (!took && mid)
                    break;
                mid = !took;
            }
        }
        if (outcome == JAOS_SOLVE_INTERRUPTED)
            break;

        if (nodes == 1 && heur && !quadratic && branch >= 0 && !anneal_done &&
            !budget_gone(m, work)) {
            anneal_done = true;
            int64_t room = MIP_ANNEAL_WORK * (m->num_nz + nc + nr);
            if (m->cfg.work_limit > 0 && m->cfg.work_limit - work < room)
                room = m->cfg.work_limit - work > 1 ? m->cfg.work_limit - work : 1;
            const int got = anneal_for_point(m, lp, ilo, ihi,
                                             inc.have ? inc.x : nullptr, room,
                                             xr, &work, &solves);
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "root: incumbent %.17g by threshold accepting over "
                           "the items of the partitioning rows", hobj);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }

        for (int pass = nodes == 1 ? 0 : 1; pass < 2; pass++) {
            if (!heur || quadratic || branch < 0 || !bigm_shape ||
                budget_gone(m, work))
                break;
            if (pass == 0 && bigm_root)
                continue;
            if (pass == 1 &&
                !(inc.have &&
                  (nodes == 1 ? !bigm_seen || inc.key != bigm_key
                              : (!bigm_seen || inc.key != bigm_key ||
                                 nodes - bigm_last >= bigm_wait) &&
                                    (double)bigm_spent <
                                        MIP_BIGM_SHARE * (double)work)))
                break;
            bigm_root = true;
            const bool resume = pass == 1 && bigm_seen && inc.key == bigm_key;
            if (pass == 1) {
                bigm_seen = true;
                bigm_key = inc.key;
            }
            bigm_last = nodes;
            int64_t room = MIP_BIGM_WORK * (m->num_nz + nc + nr);
            if (m->cfg.work_limit > 0 && m->cfg.work_limit - work < room)
                room = m->cfg.work_limit - work > 1 ? m->cfg.work_limit - work : 1;
            const int64_t bigm_before = work;
            const int got = bigm_for_point(m, lp, ilo, ihi,
                                           pass == 1 ? inc.x : nullptr, x, room,
                                           xr, &work, &solves, resume,
                                           &bigm_rng, &bigm_shape);
            bigm_spent += work - bigm_before;
            if (got < 0)
                goto done;
            if (got == 0 && resume && bigm_wait < INT64_MAX / 2)
                bigm_wait *= 2;
            else if (got == 1)
                bigm_wait = MIP_BIGM_EVERY;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    bigm_seen = true;
                    bigm_key = inc.key;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "node %lld: incumbent %.17g by moves over the "
                           "disjunctions of the big-M rows",
                           (long long)nodes, hobj);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }
        if (outcome == JAOS_SOLVE_INTERRUPTED)
            break;

        if (nodes == 1 && heur && !quadratic && branch >= 0 && !link_done &&
            !m->cfg.mip_sub && !budget_gone(m, work)) {
            link_done = true;
            int64_t room = MIP_LINK_WORK * (m->num_nz + nc + nr);
            if (m->cfg.work_limit > 0 && m->cfg.work_limit - work < room)
                room = m->cfg.work_limit - work > 1 ? m->cfg.work_limit - work : 1;
            const int got = link_for_point(m, lp, ilo, ihi,
                                           inc.have ? inc.x : nullptr, x, room,
                                           xr, &work, &solves);
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "root: incumbent %.17g by threshold accepting over "
                           "the items of the partitioning rows, an LP pricing "
                           "the columns that link the rows", hobj);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }

        if (rins > 0 && inc.have && branch >= 0 && !budget_gone(m, work) &&
            (!rins_seen || inc.key != rins_key)) {
            rins_seen = true;
            rins_key = inc.key;
            const int got = dive_for_point(m, lp, rins, inc.x, x, xr, &work,
                                           &solves, inc.have ? heur_stop : 0,
                                           dive_solve_cap);
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && hkey < inc.key) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    rins_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "node %lld: incumbent %.17g by RINS",
                           (long long)nodes, hobj);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }

        const int64_t lb_now =
            lb_size > 0 || m->cfg.mip_local_branching_set || !slow_nodes
                ? lb_size : MIP_LOCAL_BRANCHING_SLOW;
        if (lb_now > 0 && inc.have && branch >= 0 &&
            !budget_gone(m, work) &&
            (!lb_seen || lb_key - inc.key > gap * (gap_shift + fabs(lb_key)))) {
            lb_seen = true;
            lb_key = inc.key;
            const int got = local_branching(m, inc.x, inc.obj, lb_now,
                                            &work, xr);
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && hkey < inc.key) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    lb_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "node %lld: incumbent %.17g by local branching",
                           (long long)nodes, hobj);
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }

        if (!inc.have && nodes >= open_node && m->cfg.mip_forms == 0 &&
            branch >= 0 && open_whole(m) && !budget_gone(m, work)) {
            jaos_model *f = nullptr;
            open_node *= MIP_OPEN_AGAIN;
            if (jm_point_search(m, nullptr, nullptr, nullptr, nullptr,
                                time_left(m, m->mip_started), work, &work, &f) !=
                JAOS_OK)
                goto done;
            const jaos_solve_status fs = jaos_status_of(f);
            double hobj = 0.0;
            const bool point = fs == JAOS_SOLVE_OPTIMAL &&
                               rounded_point(m, f->sol_col, x2, ra, &hobj);
            jaos_model_free(f);
            jm_log(m, JAOS_LOG_SUMMARY, "node %lld: with no point and integer "
                   "columns with no bound, the search for one over combinations "
                   "that have a bound ends %s", (long long)nodes,
                   jaos_solve_status_str(fs));
            if (fs == JAOS_SOLVE_INFEASIBLE) {
                outcome = fs;
                break;
            }
            if (point && sigma * hobj < cut_key) {
                const double hkey = sigma * hobj;
                spool_offer(&sp, x2, hkey, hobj);
                if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                    goto done;
                heur_points++;
                if (first_inc == 0)
                    first_inc = nodes;
                if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
            }
        }

        for (int gp = 0; gp < GH_PHASES; gp++) {
            if (!heur || quadratic || branch < 0 || budget_gone(m, work))
                break;
            int which = -1;
            const double gk = prune_at(
                &og, inc.have && inc.key < cut_key ? inc.key : cut_key, gap,
                gap_shift);
            double aim = INFINITY;
            if (og.step > 0.0 && gp == GH_PHASES - 1 && !late.live &&
                nodes > 1 && !m->cfg.mip_sub) {
                const double low = open_bound(&heap, &kh, dstack, dstack_n);
                aim = grid_up(&og, fmin(fmin(low, best_bound), key));
                if (!(aim < gk))
                    aim = INFINITY;
            }
            const int got = gh_for_point(
                m, lp, &gh, gp, nodes, x, inc.have ? inc.x : nullptr, sigma,
                sigma * gk, sp.x, sp.key, sp.n, ilo, ihi, xr, &work, &solves,
                &which, &ahead, aim, og.step);
            if (got < 0)
                goto done;
            double hobj = 0.0;
            if (got == 1)
                work += m->num_nz + nc + nr;
            if (got == 1 && rounded_point(m, xr, x2, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, x2,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, x2, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, x2, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    gh.points[which]++;
                    gh.last[which] = gh.calls[which];
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "node %lld: incumbent %.17g by %s",
                           (long long)nodes, hobj, gh_name(which));
                    if (!incumbent_announce(m, &inc, nodes, sigma * key, true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }
        if (outcome == JAOS_SOLVE_INTERRUPTED)
            break;

        phase_to(&ph, work, PH_CUTS);
        const double nbk = inc.have && inc.key < cut_key ? inc.key : cut_key;
        const bool node_open =
            !(nbk < INFINITY &&
              nbk - grid_up(&og, key) <= gap * (gap_shift + fabs(nbk)));
        const bool gomory_here = nodes > 1 && cur->depth <= cut_depth &&
                                 (m->cfg.mip_cut_depth_set ||
                                  !(sym_moved >= MIP_SYMMETRY_CUTS));
        const bool mir_here = mir_node.live && node_open;
        const bool period_here =
            nodes > 1 && pcut != nullptr && node_open &&
            cur->depth <= (m->cfg.mip_cut_depth_set ? cut_depth
                                                    : MIP_PERIOD_DEPTH);
        if (lane_k >= 0 && rec.cuts_ran) {
            const double before = branch_key;
            if (rec.cut_solve && node_cut_stall > 0.0 &&
                key - before < node_cut_stall * (1.0 + fabs(before)))
                stalled = true;
            if (rec.mir_ran)
                node_mir_learn(m, &mir_node, nodes,
                               key > before ? key - before : 0.0,
                               isfinite(cur->key) && before > cur->key
                                   ? before - cur->key : 0.0);
        } else if (nodes > 1 && branch >= 0 && !cur->no_cuts &&
                   (gomory_here || mir_here || period_here)) {
            const int64_t need = nc + lp->num_row + 1 + (nc > 0 ? nc : 1);
            if (need > row_cap) {
                double *grown = jm_realloc_array(row, need, sizeof *row);
                if (grown == nullptr)
                    goto done;
                row = grown;
                row_cap = need;
            }
            if (cut == nullptr)
                cut = jm_alloc_array(nc > 0 ? nc : 1, sizeof *cut);
            if (cut == nullptr)
                goto done;
            cb.n = cb.nnz = 0;
            int64_t got = gomory_here
                ? gomory_round(m, lp, gint, gom_row, nr, x, &cb, row, cut,
                               &work)
                : 0;
            if (got < 0)
                goto done;
            const double key_before = key;
            const double branch_gain =
                isfinite(cur->key) && key > cur->key ? key - cur->key : 0.0;

            if (mir_here) {
                if (mbest == nullptr)
                    mbest = jm_alloc_array(nc > 0 ? nc : 1, sizeof *mbest);
                if (mdelta == nullptr)
                    mdelta = jm_alloc_array(MIP_MIR_DELTAS + 1, sizeof *mdelta);
                if (magg == nullptr)
                    magg = jm_alloc_array(nc > 0 ? nc : 1, sizeof *magg);
                if (mbest == nullptr || mdelta == nullptr || magg == nullptr)
                    goto done;
                const int64_t mv = mir_round(m, lp, x, lp->col_lower,
                                             lp->col_upper, &cb, cut, mbest,
                                             mdelta, magg, nullptr, mir_rows,
                                             mir_nz, nr, &work);
                if (mv < 0)
                    goto done;
                got += mv;
            }

            if (got > 0 && node_cut_cap > 0)
                got = cutbuf_keep_best(&cb, node_cut_cap);
            if (period_here && got >= 0) {
                const int64_t pv = period_round(
                    m, lp, x, pcut, MIP_PERIOD_NODE_COST, MIP_PERIOD_NODE_CAP,
                    MIP_PERIOD_NODE_PARALLEL, &cb, &work);
                if (pv < 0)
                    goto done;
                periods += pv;
                got += pv;
            }
            if (got < 0)
                goto done;
            if (got > 0) {
                if (cuts_add(lp, &cb) != JAOS_OK)
                    goto done;
                for (int64_t r = 0; r < got; r++) {
                    if (!cutbuf_append(&pool, &cb, r) ||
                        !JM_GROW(act, act_cap, act_n + 1) ||
                        !JM_GROW(in_copy.v, in_copy.cap, in_copy.n + 1))
                        goto done;
                    act[act_n++] = pool.n - 1;
                    in_copy.v[in_copy.n++] = pool.n - 1;
                }
                cuts += got;
                local_cuts += got;
                phase_to(&ph, work, PH_LP);
                budget(lp, m, work);
                lp->cfg.perturb_node =
                    lp->cfg.node_devex &&
                    node_perturbs(inc.have, relax_it, relax_n);
                st = jaos_solve(lp);
                lp->cfg.perturb_node = false;
                solves++;
                work += jaos_work_units(lp);
                iters += jaos_iterations(lp);
                phase_to(&ph, work, PH_CUTS);
                if (st != JAOS_OK) {
                    if (st == JAOS_ERR_NUMERICAL) {
                        outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                        jm_set_err(m, "node %lld, cuts: %s", (long long)nodes,
                                   jaos_model_error(lp));
                        break;
                    }
                    goto done;
                }
                ns = jaos_status_of(lp);
                if (ns == JAOS_SOLVE_INFEASIBLE) {
                    if (mir_here)
                        node_mir_learn(m, &mir_node, nodes,
                                       isfinite(nbk) && nbk > key_before
                                           ? nbk - key_before : branch_gain,
                                       branch_gain);
                    continue;
                }
                if (ns != JAOS_SOLVE_OPTIMAL) {
                    outcome = ns;
                    break;
                }
                if (jaos_objective(lp, &obj) != JAOS_OK ||
                    jaos_solution(lp, x, nullptr, nullptr, nullptr) != JAOS_OK)
                    goto done;
                key = sigma * obj;
                branch = select_branch(m, x, rule, pc_sum, pc_n);

                if (node_cut_stall > 0.0 &&
                    key - key_before < node_cut_stall * (1.0 + fabs(key_before)))
                    stalled = true;
            }
            if (mir_here)
                node_mir_learn(m, &mir_node, nodes,
                               key > key_before ? key - key_before : 0.0,
                               branch_gain);
        }

        if (nodes == 1) {
            npool.root_n = pool.n;
            npool.from = m->cfg.node_pool_work > 0
                ? work + m->cfg.node_pool_work
                : work + (int64_t)(MIP_LATE_SHARE * (double)work) +
                      MIP_LATE_FLOOR * (m->num_nz + nc + nr);
        }
        if (npool.live && nodes > MIP_NODE_POOL_AFTER &&
            work > npool.from && branch >= 0 &&
            !cur->no_cuts &&
            !(nbk < INFINITY &&
              nbk - grid_up(&og, key) <= gap * (gap_shift + fabs(nbk)))) {
            const double key_in = key;
            const int64_t work_in = work;
            bool closed = false, stop = false, parted = false;
            if (npool.nodes == 0)
                npool.start = work;
            if (!node_pool_open(&npool, m, lp, ilo, ihi, longer,
                                longer || (ncut != nullptr &&
                                           jm_netcut_stock(ncut)), &work))
                goto done;
            for (int64_t r = 0; r < MIP_NODE_POOL_ROUNDS; r++) {
                const double before = key;
                if (!node_pool_track(&npool, &pool, false))
                    goto done;
                int64_t n = node_pool_violated(&npool, &pool, &in_copy, x,
                                               r == 0, &work);
                npool.back += n;
                if (n == 0 && npool.tl != nullptr) {
                    const int64_t walk = work;
                    n = node_pool_paths(&npool, m, lp, x, &pool, &work);
                    if (n < 0)
                        goto done;
                    npool.walked += n;
                    npool.walk += work - walk;
                    for (int64_t k = 0; k < n; k++)
                        npool.sel[k] = pool.n - n + k;
                }
                if (n == 0 && !parted &&
                    cur->depth % MIP_NODE_POOL_DEPTH == 0 &&
                    (double)npool.search <=
                        MIP_NODE_POOL_SHARE *
                            (double)(work_in - npool.start - npool.work)) {
                    const int64_t search = work;
                    parted = true;
                    npool.seps++;
                    n = node_pool_separate(&npool, m, lp, x, ilo, ihi, gint,
                                           &in_copy, nfixed, &pool, &work);
                    if (n < 0)
                        goto done;
                    npool.search += work - search;
                    npool.found += n;
                    for (int64_t k = 0; k < n; k++)
                        npool.sel[k] = pool.n - n + k;
                }
                if (n == 0)
                    break;
                if (pool_add(lp, &pool, npool.sel, n) != JAOS_OK ||
                    !JM_GROW(act, act_cap, act_n + n) ||
                    !JM_GROW(in_copy.v, in_copy.cap, in_copy.n + n))
                    goto done;
                for (int64_t k = 0; k < n; k++) {
                    act[act_n++] = npool.sel[k];
                    in_copy.v[in_copy.n++] = npool.sel[k];
                }
                cuts += n;
                local_cuts += n;
                phase_to(&ph, work, PH_LP);
                budget(lp, m, work);
                lp->cfg.perturb_node =
                    lp->cfg.node_devex &&
                    node_perturbs(inc.have, relax_it, relax_n);
                st = jaos_solve(lp);
                lp->cfg.perturb_node = false;
                solves++;
                work += jaos_work_units(lp);
                iters += jaos_iterations(lp);
                phase_to(&ph, work, PH_CUTS);
                if (st != JAOS_OK) {
                    if (st != JAOS_ERR_NUMERICAL)
                        goto done;
                    outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                    jm_set_err(m, "node %lld, the pool of cuts: %s",
                               (long long)nodes, jaos_model_error(lp));
                    stop = true;
                    break;
                }
                ns = jaos_status_of(lp);
                closed = ns == JAOS_SOLVE_INFEASIBLE;
                if (!closed && ns != JAOS_SOLVE_OPTIMAL) {
                    outcome = ns;
                    stop = true;
                }
                if (closed || stop)
                    break;
                if (jaos_objective(lp, &obj) != JAOS_OK ||
                    jaos_solution(lp, x, nullptr, nullptr, nullptr) != JAOS_OK)
                    goto done;
                key = sigma * obj;
                branch = select_branch(m, x, rule, pc_sum, pc_n);
                if (branch < 0 ||
                    (nbk < INFINITY &&
                     nbk - grid_up(&og, key) <= gap * (gap_shift + fabs(nbk))) ||
                    (parted &&
                     key - before < MIP_NODE_POOL_STALL * (1.0 + fabs(before))))
                    break;
            }
            if (stop)
                break;
            npool.work += work - work_in;
            const double gain = isfinite(cur->key) && branch_key > cur->key
                                    ? branch_key - cur->key : 0.0;
            node_pool_learn(m, &npool, nodes,
                            !closed ? key - key_in
                            : nbk < INFINITY && nbk > key_in ? nbk - key_in
                                                             : gain,
                            gain, work);
            if (closed)
                continue;
        }

        phase_to(&ph, work, PH_OTHER);
        if (m->cfg.node_cb != nullptr) {
            int leave = 0;
            for (int64_t round = 0; round < MIP_STEER_ROUNDS; round++) {
                int64_t want = branch;
                const double ok = open_bound(&heap, &kh, dstack, dstack_n);
                const jaos_callback_action a = steer_fire(
                    m, &sw, nodes, depth_here, obj,
                    sigma * (ok < key ? ok : key), x, branch < 0, &want);
                work += nc;
                bool violated = false;
                if (steer_flush(m, lp, &sw, &pool, &in_copy, &nfixed,
                                &nperm, x, &violated, &work) != JAOS_OK)
                    goto done;
                if (a == JAOS_CALLBACK_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    leave = 1;
                    break;
                }
                if (!violated) {

                    if (jaos_objective(lp, &obj) != JAOS_OK ||
                        jaos_solution(lp, x, nullptr, nullptr, nullptr)
                        != JAOS_OK)
                        goto done;
                    key = sigma * obj;
                    branch = select_branch(m, x, rule, pc_sum, pc_n);
                    if (want != branch && steer_branch_ok(m, x, want)) {
                        branch = want;
                        sw.steered++;
                    }
                    break;
                }
                if (branch < 0)
                    sw.rejected++;
                phase_to(&ph, work, PH_LP);
                budget(lp, m, work);
                st = jaos_solve(lp);
                solves++;
                work += jaos_work_units(lp);
                iters += jaos_iterations(lp);
                phase_to(&ph, work, PH_OTHER);
                if (st != JAOS_OK) {
                    if (st == JAOS_ERR_NUMERICAL) {
                        outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                        jm_set_err(m, "node %lld after the callback's rows: "
                                      "%s", (long long)nodes,
                                   jaos_model_error(lp));
                        leave = 1;
                        break;
                    }
                    goto done;
                }
                ns = jaos_status_of(lp);
                if (ns == JAOS_SOLVE_INFEASIBLE) {
                    leave = 2;
                    break;
                }
                if (ns != JAOS_SOLVE_OPTIMAL) {
                    outcome = ns;
                    leave = 1;
                    break;
                }
                if (jaos_objective(lp, &obj) != JAOS_OK ||
                    jaos_solution(lp, x, nullptr, nullptr, nullptr) != JAOS_OK)
                    goto done;
                key = sigma * obj;
                branch = select_branch(m, x, rule, pc_sum, pc_n);
            }
            if (leave == 1)
                break;
            if (leave == 2)
                continue;
            if (nodes == 1)
                best_bound = key;
        }

        phase_to(&ph, work, PH_HEUR);
        if (heur && branch >= 0 && !budget_gone(m, work)) {
            double hobj = 0.0;

            work += m->num_nz + nc + nr;
            if (rounded_point(m, x, xr, ra, &hobj)) {
                const int sc = steer_point(m, &sw, lp, &pool, &in_copy,
                                           &nfixed, &nperm, nodes,
                                           depth_here, sigma * key, xr,
                                           hobj, &work);
                if (sc == STEER_ERR)
                    goto done;
                if (sc == STEER_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                const double hkey = sc == STEER_OK ? sigma * hobj : INFINITY;
                if (sc == STEER_OK)
                    spool_offer(&sp, xr, hkey, hobj);
                if (hkey < cut_key && (!inc.have || hkey < inc.key)) {
                    if (!incumbent_take_point(&inc, lp, m, xr, ra, hobj, hkey))
                        goto done;
                    heur_points++;
                    if (first_inc == 0)
                        first_inc = nodes;
                    jm_log(m, JAOS_LOG_PROGRESS,
                           "node %lld: incumbent %.17g by rounding",
                           (long long)nodes, hobj);
                    const double ok = open_bound(&heap, &kh, dstack, dstack_n);
                    if (!incumbent_announce(m, &inc, nodes,
                            sigma * (ok < key ? ok : key), true)) {
                        outcome = JAOS_SOLVE_INTERRUPTED;
                        break;
                    }
                }
            }
        }

        phase_to(&ph, work, PH_OTHER);
        if (nodes == 1 && rs != nullptr && rs->want && inc.have &&
            branch >= 0 && inc.key >= key) {
            if (rcd == nullptr) {
                rcd = jm_alloc_array(nc > 0 ? nc : 1, sizeof *rcd);
                if (rcd == nullptr)
                    goto done;
            }
            if (jaos_solution(lp, nullptr, nullptr, nullptr, rcd) != JAOS_OK)
                goto done;
            work += nc;
            const double room = inc.key - key;
            int64_t nint = 0, fixed = 0;
            for (int64_t j = 0; j < nc; j++) {
                rs->lo[j] = ilo[j];
                rs->hi[j] = ihi[j];
                if (!m->col_integer[j] || semi_live(m, j))
                    continue;
                nint++;
                const double d = sigma * rcd[j];
                const jaos_basis_status bs = lp->sol_col_status[j];
                if (bs == JAOS_BASIS_AT_LOWER && d > 0.0 &&
                    ilo[j] > -INFINITY) {
                    const double nh =
                        ilo[j] + floor(room / d + MIP_RCFIX_SLACK);
                    if (nh < rs->hi[j])
                        rs->hi[j] = nh;
                } else if (bs == JAOS_BASIS_AT_UPPER && d < 0.0 &&
                           ihi[j] < INFINITY) {
                    const double nl =
                        ihi[j] - floor(room / -d + MIP_RCFIX_SLACK);
                    if (nl > rs->lo[j])
                        rs->lo[j] = nl;
                }
                fixed += rs->lo[j] >= rs->hi[j] && ilo[j] < ihi[j];
            }
            if (nint > 0 &&
                (double)fixed >= MIP_RESTART_FRAC * (double)nint) {
                rs->asked = true;
                if (nc > 0)
                    memcpy(rs->start, inc.x, (size_t)nc * sizeof *rs->start);
                for (int64_t k = 0; k < in_copy.n; k++)
                    if (!cutbuf_append(&rs->cuts, &pool, in_copy.v[k]))
                        goto done;
                rs->cuts_lp = rs->cuts.n;
                if (pool.n > 0) {
                    bool *inl = jm_calloc_array(pool.n, sizeof *inl);
                    if (inl == nullptr)
                        goto done;
                    for (int64_t k = 0; k < in_copy.n; k++)
                        inl[in_copy.v[k]] = true;
                    for (int64_t k = 0; k < pool.n; k++)
                        if (!inl[k] && !cutbuf_append(&rs->cuts, &pool, k)) {
                            free(inl);
                            goto done;
                        }
                    free(inl);
                }
                jm_log(m, JAOS_LOG_SUMMARY,
                       "root: %lld of %lld integer columns fixed by their "
                       "reduced costs, so the tree starts again from the root",
                       (long long)fixed, (long long)nint);
                break;
            }
        }
        if (nodes == 1 && rcfix && inc.have && branch >= 0 &&
            inc.key >= key) {
            if (rcd == nullptr) {
                rcd = jm_alloc_array(nc > 0 ? nc : 1, sizeof *rcd);
                if (rcd == nullptr)
                    goto done;
            }
            if (jaos_solution(lp, nullptr, nullptr, nullptr, rcd) != JAOS_OK)
                goto done;

            work += nc;
            const double room = inc.key - key;
            for (int64_t j = 0; j < nc; j++) {
                if (!m->col_integer[j])
                    continue;
                const double d = sigma * rcd[j];
                const jaos_basis_status bs = lp->sol_col_status[j];
                if (bs == JAOS_BASIS_AT_LOWER && d > 0.0 &&
                    ilo[j] > -INFINITY) {
                    const double t = floor(room / d + MIP_RCFIX_SLACK);
                    const double nh = ilo[j] + t;
                    if (nh < ihi[j]) {
                        ihi[j] = nh;
                        rcfixed++;
                    }
                } else if (bs == JAOS_BASIS_AT_UPPER && d < 0.0 &&
                           ihi[j] < INFINITY) {
                    const double t = floor(room / -d + MIP_RCFIX_SLACK);
                    const double nl = ihi[j] - t;
                    if (nl > ilo[j]) {
                        ilo[j] = nl;
                        rcfixed++;
                    }
                }
            }
            if (rcfixed > 0)
                jm_log(m, JAOS_LOG_SUMMARY,
                       "root: %lld column bounds fixed by their reduced costs",
                       (long long)rcfixed);
        }
        if (m->cfg.progress_cb != nullptr) {
            const double ok = open_bound(&heap, &kh, dstack, dstack_n);
            double lb = ok < best_bound ? ok : best_bound;
            if (inc.have && inc.key < lb)
                lb = inc.key;
            prog_bound = sigma * lb;
            const jaos_progress ev = {
                .iterations = m->mip_base_iters + iters,
                .work_units = m->mip_base_work + work,
                .nodes = m->mip_base_nodes + nodes,
                .bound = prog_bound,
                .has_incumbent = inc.have,
                .incumbent = inc.have ? inc.obj : 0.0,
            };
            if (m->cfg.progress_cb(&ev, m->cfg.progress_user) ==
                JAOS_CALLBACK_STOP) {
                outcome = JAOS_SOLVE_INTERRUPTED;
                break;
            }
        }
        if (nodes % MIP_LOG_EVERY == 0) {
            const double ok = open_bound(&heap, &kh, dstack, dstack_n);
            jm_log(m, JAOS_LOG_PROGRESS,
                   "node %lld: %lld open, bound %.17g, incumbent %s",
                   (long long)nodes, (long long)(heap.n + dstack_n),
                   sigma * (ok < best_bound ? ok : best_bound),
                   inc.have ? "yes" : "none");
        }
        {
            const double bk = inc.have && inc.key < cut_key ? inc.key
                                                            : cut_key;
            if (bk < INFINITY &&
                bk - grid_up(&og, key) <= gap * (gap_shift + fabs(bk)))
                continue;
            if (rcfix && nodes > 1 && bk < INFINITY && branch >= 0 &&
                !quadratic) {
                if (rcd == nullptr) {
                    rcd = jm_alloc_array(nc > 0 ? nc : 1, sizeof *rcd);
                    if (rcd == nullptr)
                        goto done;
                }
                if (jaos_solution(lp, nullptr, nullptr, nullptr, rcd) !=
                    JAOS_OK)
                    goto done;
                if (rcpos == nullptr) {
                    rcpos = jm_alloc_array(nc > 0 ? nc : 1, sizeof *rcpos);
                    if (rcpos == nullptr)
                        goto done;
                    for (int64_t j = 0; j < nc; j++)
                        rcpos[j] = -1;
                }
                for (int64_t k = 0; k < cur->nfix; k++)
                    rcpos[cur->col[k]] = k;
                work += nc + cur->nfix;
                const double room = prune_at(&og, bk, gap, gap_shift) - key;
                for (int64_t j = 0; room >= 0.0 && j < nc; j++) {
                    if (!m->col_integer[j] || semi_live(m, j))
                        continue;
                    const double lo = lp->col_lower[j], hi = lp->col_upper[j];
                    if (!(lo < hi))
                        continue;
                    const double d = sigma * rcd[j];
                    const jaos_basis_status bs = lp->sol_col_status[j];
                    double nlo = lo, nhi = hi;
                    if (bs == JAOS_BASIS_AT_LOWER && d > 0.0 && lo > -INFINITY)
                        nhi = lo + floor(room / d + MIP_RCFIX_SLACK);
                    else if (bs == JAOS_BASIS_AT_UPPER && d < 0.0 &&
                             hi < INFINITY)
                        nlo = hi - floor(room / -d + MIP_RCFIX_SLACK);
                    if (nhi < hi || nlo > lo) {
                        const double flo = nlo > lo ? nlo : lo;
                        const double fhi = nhi < hi ? nhi : hi;
                        const int64_t at = rcpos[j];
                        if (at >= 0) {
                            cur->lo[at] = flo;
                            cur->hi[at] = fhi;
                            cur->rcf[at] = true;
                            if (cur->keep > at)
                                cur->keep = at;
                        } else if (!node_add_fix(cur, j, flo, fhi, true)) {
                            goto done;
                        }
                        node_rcfixed++;
                    }
                }
                for (int64_t k = 0; k < cur->nfix; k++)
                    rcpos[cur->col[k]] = -1;
            }
        }

        int64_t sos_first = -1, sos_last = -1;
        const bool open = branch >= 0 && pieces && m->col_integer[branch] &&
                          (!isfinite(m->col_lower[branch]) ||
                           !isfinite(m->col_upper[branch]));
        const int64_t sos = branch < 0 || open
            ? sos_violated(m, x, 0, &sos_first, &sos_last) : -1;
        int64_t indrow = (branch < 0 || open) && sos < 0
            ? indicator_violated(m, x) : -1;
        if (open && indrow >= 0 && lp->col_lower[m->row_ind_col[indrow]] ==
                                       lp->col_upper[m->row_ind_col[indrow]])
            indrow = -1;
        const int64_t ind = indrow >= 0 ? m->row_ind_col[indrow] : -1;
        if (open && (sos >= 0 || ind >= 0))
            branch = -1;
        if (branch < 0 && sos < 0 && ind < 0) {
            if (!incumbent_take(&inc, lp, nr, key))
                goto done;
            if (first_inc == 0)
                first_inc = nodes;
            for (int64_t j = 0; j < nc; j++)
                if (m->col_integer[j])
                    inc.x[j] = jm_round(inc.x[j]);
            for (int64_t k = 0; k < m->num_sos; k++)
                for (int64_t t = m->sos_start[k]; t < m->sos_start[k + 1]; t++)
                    if (fabs(inc.x[m->sos_col[t]]) <= MIP_INT_TOL)
                        inc.x[m->sos_col[t]] = 0.0;
            spool_offer(&sp, inc.x, key, obj);
            jm_log(m, JAOS_LOG_PROGRESS, "node %lld: incumbent %.17g, integral",
                   (long long)nodes, obj);
            const double ok = open_bound(&heap, &kh, dstack, dstack_n);
            if (!incumbent_announce(m, &inc, nodes,
                    sigma * (ok < key ? ok : key), false)) {
                outcome = JAOS_SOLVE_INTERRUPTED;
                break;
            }
            continue;
        }
        if (ind >= 0 && lp->col_lower[ind] == lp->col_upper[ind]) {
            jm_log(m, JAOS_LOG_PROGRESS,
                   "node %lld: an indicator row breaks with its column "
                   "already fixed", (long long)nodes);
            continue;
        }
        const int64_t nrl = lp->num_row;

        if (nodes == 1 && orbital_on && sym_short) {
            const int64_t sym_size = m->num_nz + nc + nr + 1;
            int64_t spent = MIP_SYMMETRY_WORK * sym_size;
            int64_t room = MIP_SYMMETRY_MORE * sym_size;
            while (sym_short && !time_gone(m) &&
                   work_cap(m, work, room) > spent) {
                const int64_t before = work, cap = work_cap(m, work, room);
                jm_symmetry_free(&sym);
                if (jm_symmetry_find(m, cap, tree_deadline(m), &sym, &work) !=
                    JAOS_OK)
                    goto done;
                sym_moved = symmetry_moved(m, &sym);
                spent = room;
                sym_short = work - before >= cap &&
                            sym_moved >= MIP_SYMMETRY_CUTS;
                room = (int64_t)(MIP_SYMMETRY_FULL * (double)before);
            }
            sym_short = false;
            m->mip_sym_gen = sym.found;
            m->mip_sym_orbits = sym.norbit;
            if (sym.ngen > 0)
                jm_log(m, JAOS_LOG_SUMMARY,
                       "symmetry: the root's search ran out, and again "
                       "before the first branch: %lld generators, %lld "
                       "orbits of more than one column, the largest of %lld",
                       (long long)sym.found, (long long)sym.norbit,
                       (long long)sym.largest);
            if (sym.ngen > 0)
                jm_log(m, JAOS_LOG_SUMMARY,
                       "symmetry: %.3f of the integer columns in orbits of "
                       "more than one", sym_moved);
            if (!symmetry_close(m, &sym, sym_moved,
                                MIP_SYMMETRY_WORK * sym_size, &work))
                goto done;
        }
        if (nodes == 1 && orbital_on && sym.ngen > 0 && branch >= 0 &&
            m->col_integer[branch] && sym_moved >= MIP_SYMMETRY_CLOSE) {
            m->mip_ties_by_rows = true;
            branch = select_branch(m, x, rule, pc_sum, pc_n);
            if (noinc_propagate > 0 && propagate == 0 &&
                root_work >= (m->cfg.dear_root_work > 0
                                  ? m->cfg.dear_root_work : MIP_DEAR_ROOT)) {
                propagate = m->cfg.node_propagate = MIP_ORBIT_PROPAGATE;
                jm_log(m, JAOS_LOG_SUMMARY,
                       "symmetry: each node propagates its bounds first, "
                       "since a branch fixes whole orbits");
            }
        }

        if (branch >= 0 && reliability > 0 &&
            (probe_depth < 0 || depth_here <= probe_depth) &&
            (double)ph.sum[PH_BRANCH] <= MIP_PROBE_SHARE * (double)work) {
            phase_to(&ph, work, PH_BRANCH);
            jaos_basis_status *grown = jm_realloc_array(prs, nrl > 0 ? nrl : 1,
                                                        sizeof *prs);
            if (grown == nullptr)
                goto done;
            prs = grown;

            int64_t cap = 0;
            if (probe_cap > 0.0) {
                const double c = ceil(probe_cap * (double)node_work);
                cap = c < 1.0 ? 1 : (int64_t)c;
                if (node_iters > 0) {
                    const double ci = ceil((double)node_work *
                                           (double)MIP_PROBE_ITERS /
                                           (double)node_iters);
                    const int64_t by_iters = ci < 1.0 ? 1 : (int64_t)ci;
                    if (by_iters < cap)
                        cap = by_iters;
                }
            }
            const jaos_status ps = strong_probe(lp, m, x, key, sigma,
                                                reliability, cap, pc_sum, pc_n,
                                                &work, &solves, &probes,
                                                &capped, pcs, prs, cand,
                                                &sb_crew);
            if (ps != JAOS_OK) {
                if (ps == JAOS_ERR_NUMERICAL) {
                    outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                    jm_set_err(m, "node %lld, strong branching: %s",
                               (long long)nodes, jaos_model_error(lp));
                    break;
                }
                goto done;
            }
            branch = select_branch(m, x, rule, pc_sum, pc_n);
        }
        if (npos > 1)
            jm_probe_done(lp);
        phase_to(&ph, work, PH_OTHER);

        assert(lp->num_row == nfixed + act_n && act_n == in_copy.n);
        int64_t nr_child = nrl;
        const jaos_basis_status *child_rs = lp->sol_row_status;
        if (cut_drop && act_n > 0) {
            if (nrl > crs_cap) {
                jaos_basis_status *g = jm_realloc_array(crs, nrl, sizeof *crs);
                if (g == nullptr)
                    goto done;
                crs = g;
                crs_cap = nrl;
            }
            memcpy(crs, lp->sol_row_status, (size_t)nfixed * sizeof *crs);
            int64_t kept = 0;
            for (int64_t k = 0; k < act_n; k++) {
                const jaos_basis_status s = lp->sol_row_status[nfixed + k];
                if (s == JAOS_BASIS_BASIC)
                    continue;
                act[kept] = act[k];
                crs[nfixed + kept] = s;
                kept++;
            }
            act_n = kept;
            nr_child = nfixed + kept;
            child_rs = crs;
        }
        const double v = branch >= 0 ? x[branch] : 0.0;
        int64_t nfd = 1, nfu = 1;
        double f = 0.5, frac_d = 0.0, frac_u = 0.0;
        int64_t *const ucol = fcol + nc + 1;
        double *const ulo = flo + nc + 1, *const uhi = fhi + nc + 1;
        if (branch >= 0) {
            const bool sc = semi_broken(m, branch, v) &&
                            !(m->col_integer[branch] &&
                              v - floor(v) > MIP_INT_TOL &&
                              v - floor(v) < 1.0 - MIP_INT_TOL);
            const double sc_lo = !sc ? 0.0
                               : m->col_integer[branch]
                                     ? ceil(m->col_lower[branch])
                                     : m->col_lower[branch];
            f = sc ? v / m->col_lower[branch] : v - floor(v);
            frac_d = f;
            frac_u = 1.0 - f;
            fcol[0] = branch;
            flo[0] = lp->col_lower[branch];
            fhi[0] = sc ? 0.0 : floor(v);
            ucol[0] = branch;
            ulo[0] = sc ? sc_lo : ceil(v);
            uhi[0] = lp->col_upper[branch];
            if (orbital_on && sym.ngen > 0 && !sc && m->col_integer[branch] &&
                ilo[branch] == 0.0 && ihi[branch] == 1.0 && fhi[0] == 0.0 &&
                ulo[0] == 1.0) {
                if (ouf == nullptr) {
                    ouf = jm_alloc_array(nc > 0 ? nc : 1, sizeof *ouf);
                    ozero = calloc((size_t)(nc > 0 ? nc : 1), sizeof *ozero);
                    if (ouf == nullptr || ozero == nullptr)
                        goto done;
                }
                orbit_stabilizer(m, &sym, nodes > 1 ? cur : nullptr, ilo, ihi,
                                 ouf, &work);
                const int64_t rep = orbit_find(ouf, branch);
                int64_t widened = 0;
                for (int64_t l = 0; l < nc; l++) {
                    if (l == branch || orbit_find(ouf, l) != rep)
                        continue;
                    if (lp->col_lower[l] != 0.0 || lp->col_upper[l] != 1.0)
                        continue;
                    fcol[nfd] = l;
                    flo[nfd] = 0.0;
                    fhi[nfd] = 0.0;
                    nfd++;
                    widened++;
                }
                if (widened > 0)
                    orbital_branches++;
                work += nc;
            }
        } else if (ind >= 0) {
            const double val = (double)m->row_ind_val[indrow];
            const double cut = lp->col_lower[ind] < val ? val - 1.0 : val;
            fcol[0] = ind;
            flo[0] = lp->col_lower[ind];
            fhi[0] = cut;
            ucol[0] = ind;
            ulo[0] = cut + 1.0;
            uhi[0] = lp->col_upper[ind];
        } else {
            const int64_t b = m->sos_start[sos], e = m->sos_start[sos + 1];
            const int64_t n = e - b;
            double wsum = 0.0, wpos = 0.0;
            for (int64_t t = 0; t < n; t++) {
                const double a = fabs(x[m->sos_col[b + t]]);
                wsum += a;
                wpos += a * (double)t;
            }
            int64_t r = (int64_t)floor(wpos / wsum);
            const int64_t rlo = m->sos_type[sos] == 1 ? sos_first : sos_first + 1;
            const int64_t rhi = sos_last - 1;
            if (r < rlo)
                r = rlo;
            if (r > rhi)
                r = rhi;
            nfd = nfu = 0;
            for (int64_t t = 0; t < n; t++) {
                const int64_t j = m->sos_col[b + t];
                const double zlo = fmax(0.0, lp->col_lower[j]);
                const double zhi = fmin(0.0, lp->col_upper[j]);
                if (t > r) {
                    fcol[nfd] = j;
                    flo[nfd] = zlo;
                    fhi[nfd] = zhi;
                    nfd++;
                }
                const bool zero_up = m->sos_type[sos] == 1 ? t <= r : t < r;
                if (zero_up) {
                    ucol[nfu] = j;
                    ulo[nfu] = zlo;
                    uhi[nfu] = zhi;
                    nfu++;
                }
            }
        }

        const bool child_no_cuts = stalled || (nodes > 1 && cur->no_cuts);
        const bnode *const over = nodes > 0 ? cur : nullptr;
        nshare *share = node_share(over, nc, nr_child, lp->sol_col_status,
                                   child_rs, act, act_n);
        bnode *down = node_child(over, share, nfixed, nfd, fcol, flo, fhi, key,
                                 next_id++, frac_d, false, child_no_cuts);
        bnode *up = node_child(over, share, nfixed, nfu, ucol, ulo, uhi, key,
                               next_id++, frac_u, true, child_no_cuts);
        share_drop(share);
        if (down == nullptr || up == nullptr) {
            node_free(down);
            node_free(up);
            goto done;
        }
        down->est = up->est = key;
        pcmean typical = {0};
        if (heap.by_est && branch >= 0 && m->col_integer[branch]) {
            double sum = 0.0, own = 0.0;
            for (int64_t j = 0; j < nc; j++) {
                if (!m->col_integer[j])
                    continue;
                const double fj = x[j] - floor(x[j]);
                if (fj <= MIP_INT_TOL || fj >= 1.0 - MIP_INT_TOL)
                    continue;
                const double gd = fj * pseudocost(j, 0, nc, pc_sum, pc_n,
                                                  &typical);
                const double gu = (1.0 - fj) * pseudocost(j, 1, nc, pc_sum,
                                                          pc_n, &typical);
                const double g = gd < gu ? gd : gu;
                sum += g;
                if (j == branch)
                    own = g;
            }
            work += nc;
            const double rest = key + (sum - own);
            down->est = rest + frac_d * pseudocost(branch, 0, nc, pc_sum,
                                                   pc_n, &typical);
            up->est = rest + frac_u * pseudocost(branch, 1, nc, pc_sum, pc_n,
                                                 &typical);
        }

        const bool noinc_dive = !dive && !inc.have &&
                                nodes >= MIP_NOINC_DIVE_AFTER;
        if (noinc_dive && !noinc_told) {
            noinc_told = true;
            jm_log(m, JAOS_LOG_SUMMARY,
                   "node %lld: no incumbent yet; the tree dives, resuming "
                   "from its stack up to %lld times a dive",
                   (long long)nodes, (long long)MIP_NOINC_DIVE_BACKTRACKS);
        }
        const bool dive_here = (dive || noinc_dive) &&
            (degrade <= 0.0 || cur == nullptr ||
             branch_key - cur->key <= degrade * (1.0 + fabs(cur->key)));
        bnode *first = f < 0.5 ? down : up;
        if (dive_child == JAOS_DIVE_UP) {
            first = up;
        } else if (dive_child == JAOS_DIVE_DOWN) {
            first = down;
        } else if (dive_child == JAOS_DIVE_PSEUDOCOST && branch >= 0) {
            const double gd = f * pseudocost(branch, 0, nc, pc_sum, pc_n,
                                             &typical);
            const double gu = (1.0 - f) * pseudocost(branch, 1, nc, pc_sum,
                                                     pc_n, &typical);
            if (gd < gu)
                first = down;
            else if (gu < gd)
                first = up;
        }
        bnode *other = first == down ? up : down;
        if (dive_here) {

            if (stack_dive || noinc_dive) {
                if (!JM_GROW(dstack, dstack_cap, dstack_n + 1)) {
                    node_free(down);
                    node_free(up);
                    goto done;
                }
                dstack[dstack_n++] = other;
            } else if (!open_push(&heap, &kh, other)) {
                node_free(down);
                node_free(up);
                goto done;
            }
            next = first;
        } else if (!open_push(&heap, &kh, down)) {
            node_free(down);
            node_free(up);
            goto done;
        } else if (!open_push(&heap, &kh, up)) {
            node_free(up);
            goto done;
        }
    }

    if (sw.rb.has_sol &&
        (outcome == JAOS_SOLVE_WORK_LIMIT || outcome == JAOS_SOLVE_TIME_LIMIT ||
         outcome == JAOS_SOLVE_NODE_LIMIT ||
         outcome == JAOS_SOLVE_INTERRUPTED)) {
        const double ok = open_bound(&heap, &kh, dstack, dstack_n);
        if (steer_take(m, &sw, lp, &inc, &sp, cut_key, sigma, nodes,
                       sigma * (ok < best_bound ? ok : best_bound), x2, ra,
                       &work) == STEER_ERR)
            goto done;
    }

    if (rs != nullptr && rs->asked) {
        rs->work = work + aside.work;
        rs->iters = iters + aside.iters;
        rs->nodes = nodes;
        rs->solves = solves;
        rs->seconds = now_seconds() - t0;
        rc = JAOS_OK;
        goto done;
    }
    if (parked > 0) {
        const double bk = inc.have && inc.key < cut_key ? inc.key : cut_key;
        if (outcome == JAOS_SOLVE_INFEASIBLE ||
            (outcome == JAOS_SOLVE_OPTIMAL &&
             !(bk < INFINITY && bk - grid_up(&og, parked_key) <=
                                    gap * (gap_shift + fabs(bk))))) {
            outcome = JAOS_SOLVE_NUMERICAL_ERROR;
            jm_set_err(m, "%s", parked_why);
        }
    }
    if (outcome == JAOS_SOLVE_INFEASIBLE && !m->farkas_ok && !root_cert_tried)
        root_certificate(m, nullptr, &work);
    rc = JAOS_OK;
    m->solve_status = outcome;

    m->sol_basis_ok = false;
    m->solve_work = work + aside.work;
    m->solve_iters = iters + aside.iters;
    m->solve_time = now_seconds() - t0;
    m->mip_nodes = nodes;
    m->mip_solves = solves;
    m->mip_cuts = cuts;
    m->mip_heur = heur_points;
    m->mip_first_inc = first_inc;
    m->mip_rcfix_n = rcfixed;
    m->mip_prop_n = tightened;
    {
        double ok = open_bound(&heap, &kh, dstack, dstack_n);
        if (parked_key < ok)
            ok = parked_key;
        m->mip_bound = sigma * grid_up(&og, ok < best_bound ? ok : best_bound);
    }
    phase_to(&ph, work, PH_OTHER);
    if (work > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound work: node relaxations %.1f%%, cuts %.1f%%, "
               "heuristics %.1f%%, propagation, probing and conflicts "
               "%.1f%%, strong branching %.1f%%, the rest %.1f%%",
               100.0 * (double)ph.sum[PH_LP] / (double)work,
               100.0 * (double)ph.sum[PH_CUTS] / (double)work,
               100.0 * (double)ph.sum[PH_HEUR] / (double)work,
               100.0 * (double)ph.sum[PH_PROP] / (double)work,
               100.0 * (double)ph.sum[PH_BRANCH] / (double)work,
               100.0 * (double)ph.sum[PH_OTHER] / (double)work);
    jm_log(m, JAOS_LOG_SUMMARY,
           "branch and bound: %s after %lld nodes, %lld solves, %lld cuts "
           "(%lld below the root), %lld points by rounding, %lld of them "
           "by the dive heuristic, %lld by RINS, %lld by local branching "
           "and %lld by the pump, "
           "%lld probes, "
           "%lld of them capped, %lld columns fixed by cliques and %lld "
           "nodes cut by them, the callback fired %lld times, added %lld "
           "rows, rejected %lld points, chose %lld branches, handed %lld "
           "incumbents and %lld points refused, %lld "
           "conflicts over %lld binaries, %lld branchings widened to an orbit, "
           "%lld columns fixed by orbits and %lld nodes the relaxation "
           "failed on set aside with their bound",
           jaos_solve_status_str(outcome), (long long)nodes,
           (long long)solves, (long long)cuts, (long long)local_cuts,
           (long long)heur_points, (long long)dive_points,
           (long long)rins_points, (long long)lb_points,
           (long long)pump_points,
           (long long)probes, (long long)capped, (long long)clique_fixed,
           (long long)clique_cut_nodes, (long long)sw.fired,
           (long long)sw.rows, (long long)sw.rejected,
           (long long)sw.steered, (long long)sw.handed,
           (long long)sw.refused, (long long)conflicts,
           (long long)conflict_lits, (long long)orbital_branches,
           (long long)orbital_fixed, (long long)parked);
    if (cutoff_nodes > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: %lld node relaxations stopped once their "
               "bound reached the incumbent", (long long)cutoff_nodes);
    if (pf.made + pf.refused > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: %lld dual proofs from them, %lld refused "
               "and %lld replaced, %lld held of %lld; %lld nodes cut and %lld "
               "bounds tightened by them in %lld work units, the pool halved "
               "%lld times%s",
               (long long)pf.made, (long long)pf.refused,
               (long long)pf.replaced, (long long)pf.n, (long long)pf.cap,
               (long long)pf.pruned, (long long)pf.fixed, (long long)pf.work,
               (long long)pf.shrunk, pf.off ? ", then stopped" : "");
    sub_crew_end(&ahead);
    if (rounds_run > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: %lld rounds of up to %lld nodes took %lld "
               "nodes; %lld closed after their lane by a newer incumbent, "
               "with %lld work units in them; a position caught up with the "
               "permanent rows %lld times, and %lld nodes were solved again "
               "in their merge", (long long)rounds_run, (long long)batch,
               (long long)round_nodes, (long long)closed_after,
               (long long)closed_work, (long long)sw.caught,
               (long long)resolves);
    if (lane_cuts_n > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: %lld node cuts were found on the rounds' "
               "threads", (long long)lane_cuts_n);
    if (ahead.taken + ahead.dropped > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: %lld sub-MIPs ran beside the rounds, and "
               "%lld more were dropped at the end", (long long)ahead.taken,
               (long long)ahead.dropped);
    if (ahead.size.widened + ahead.size.narrowed > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: the sub-MIPs over the columns the incumbent "
               "and the relaxation disagree on were widened %lld times and "
               "narrowed %lld times, to %.3g times those columns",
               (long long)ahead.size.widened, (long long)ahead.size.narrowed,
               ahead.size.wide);
    if (node_rcfixed > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: %lld column bounds tightened at the nodes "
               "by their reduced costs", (long long)node_rcfixed);
    if (mir_nrows > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: MIR cuts over %lld integer rows at %lld "
               "nodes lifted the bound by %.6g against %.6g from branching, "
               "%s at the end", (long long)mir_nrows, (long long)mir_node.tries,
               mir_node.lift, mir_node.gain, mir_node.live ? "still on" : "off");
    if (npool.walked > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: %lld path and variable bound cuts at the "
               "nodes in %lld work units", (long long)npool.walked,
               (long long)npool.walk);
    if (npool.seps > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "branch and bound: a pool of MIR cuts that hold in the whole "
               "tree, %lld found in %lld rounds and %lld taken back, lifted "
               "the bound by %.6g at %lld nodes in %lld work units, against "
               "%.6g from branching, %s at the end", (long long)npool.found,
               (long long)npool.seps, (long long)npool.back, npool.lift,
               (long long)npool.nodes, (long long)npool.work, npool.gain,
               npool.live ? "still on" : "off");
    if (open_splits > 0)
        jm_log(m, JAOS_LOG_SUMMARY, "branch and bound: %lld nodes with an "
               "unbounded relaxation were split on an SOS set or an indicator "
               "row the node's box leaves open", (long long)open_splits);
    for (int h = 0; h < GH_N; h++)
        if (gh.calls[h] > 0)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "branch and bound: %s ran %lld times for %lld incumbents "
                   "in %lld work units", gh_name(h), (long long)gh.calls[h],
                   (long long)gh.points[h], (long long)gh.spent[h]);

    m->mip_pool_n = sp.n < pool_size ? sp.n : pool_size;
    m->mip_pool_x = sp.x;
    m->mip_pool_obj = sp.obj;
    sp.x = sp.obj = nullptr;
    for (int64_t k = 0; k < m->mip_pool_n; k++) {
        double *px = m->mip_pool_x + k * nc;
        for (int64_t j = 0; j < nc; j++)
            if (m->col_integer != nullptr && m->col_integer[j])
                px[j] = jm_round(px[j]);
        m->mip_pool_obj[k] = jm_model_objective_at(m, px);
    }
    if (inc.have) {
        m->mip_has_incumbent = true;
        m->mip_inc_x = inc.x;
        inc.x = nullptr;
        for (int64_t j = 0; j < nc; j++)
            if (m->col_integer != nullptr && m->col_integer[j])
                m->mip_inc_x[j] = jm_round(m->mip_inc_x[j]);
        m->mip_inc_obj = jm_model_objective_at(m, m->mip_inc_x);
        if (outcome == JAOS_SOLVE_OPTIMAL ||
            sigma * m->mip_bound > sigma * m->mip_inc_obj)
            m->mip_bound = m->mip_inc_obj;
    }
    if (outcome == JAOS_SOLVE_OPTIMAL) {
        if (jm_model_ensure_solution_arrays(m) != JAOS_OK) {
            rc = JAOS_ERR_OUT_OF_MEMORY;
            m->solve_status = JAOS_SOLVE_NOT_RUN;
            goto done;
        }

        if (nc > 0) {
            memcpy(m->sol_col, m->mip_inc_x, (size_t)nc * sizeof *m->sol_col);
            memcpy(m->sol_redcost, inc.cd, (size_t)nc * sizeof *m->sol_redcost);
            memcpy(m->sol_col_status, inc.cs, (size_t)nc * sizeof *m->sol_col_status);
        }
        if (nr > 0) {
            memcpy(m->sol_row, inc.ra, (size_t)nr * sizeof *m->sol_row);
            memcpy(m->sol_dual, inc.rd, (size_t)nr * sizeof *m->sol_dual);
            memcpy(m->sol_row_status, inc.rs, (size_t)nr * sizeof *m->sol_row_status);
        }

        m->sol_basis_ok = jm_model_basis_count_ok(m);
        if (!m->sol_basis_ok) {
            int64_t extra = 0;
            if (republish_at_the_incumbent(m, m->mip_inc_x, nc, nr, lp,
                                           &extra))
                m->sol_basis_ok = jm_model_basis_count_ok(m);

            m->solve_work += extra;
        }
        jm_model_publish_objective(m);
        jm_mip_take_published(m);
        assert(!m->sol_basis_ok || jm_model_basis_count_ok(m));
    }
    jm_mip_progress_end(m, nodes, work, iters);

done:
    m->cfg.work_limit = work_limit;
    m->cfg.node_propagate = passed_on;
    m->mip_base_work = base_work;
    m->mip_base_iters = base_iters;
    if (rc != JAOS_OK && m->solve_status != outcome)
        jm_set_err(m, "%s", m->err[0] ? m->err : "out of memory in branch and bound");
    free(x);
    free(xr);
    free(x2);
    free(ra);
    free(ilo);
    free(ihi);
    free(plo);
    free(phi);
    free(rcd);
    free(rcpos);
    if (m->cfg.mip_keep_pseudo && pc_sum != nullptr && pc_n != nullptr)
        pseudo_keep(m, pc_sum, pc_n);
    free(pc_sum);
    free(pc_n);
    sub_crew_end(&ahead);
    jm_pool_free(sb_crew.pool);
    free(cand);
    free(fcol);
    free(flo);
    free(fhi);
    free(pcs);
    free(prs);
    free(row);
    free(cut);
    free(act);
    free(items);
    free(pbuf);
    clique_table_free(&ctab);
    steer_free(&sw);
    jm_symmetry_free(&sym);
    free(ouf);
    free(ozero);
    free(cray);
    proofs_free(&pf);
    free(ppos);
    free(pdcol);
    free(cacol);
    free(clast);
    free(cstack);
    free(pextra);
    free(porder);
    free(mu);
    free(mbest);
    free(mir_rows);
    free(implied);
    free(gom_int);
    free(gom_row);
    free(mdelta);
    free(prnd);
    free(pprev);
    free(pprev2);
    free(magg);
    free(mcmag);
    free(mused);
    free(mpicked);
    cmir_free(&cmx);
    node_pool_free(&npool);
    jm_netcut_free(ncut);
    jm_percut_free(pcut);
    gh_free(&gh);
    free(rp_del);
    free(rp_basis);
    free(rp_mark);
    free(rp_sel);
    free(rp_nrm);
    free(rp_rk);
    free(crs);
    if (pos != nullptr) {
        pos_save(&pos[at], lp, nfixed, nperm, &in_copy, sw.logn);
        for (int64_t k = 0; k < npos; k++)
            pos_free(&pos[k]);
        free(pos);
        lp = nullptr;
        in_copy.v = nullptr;
    }
    free(in_copy.v);
    spool_free(&sp);
    cutbuf_free(&cb);
    cutbuf_free(&agb);
    cutbuf_free(&csb);
    cutbuf_free(&vbb);
    cutbuf_free(&pool);
    while (heap.n > 0)
        node_free(heap_pop(&heap));
    free(heap.v);
    free(kh.v);
    free(kh.byid);
    while (dstack_n > 0)
        node_free(dstack[--dstack_n]);
    free(dstack);
    while (round_at < round_n)
        node_free(round[round_at++]);
    node_free(cur);
    node_free(next);
    incumbent_free(&inc);
    jaos_model_free(lp);
    jaos_model_free(late.pos.lp);
    free(late.pos.in_copy.v);
    return rc;
}

jaos_status jaos_mip_result(const jaos_model *m, jaos_mip_report *out)
{
    if (m == nullptr || out == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    out->nodes = m->mip_nodes;
    out->lp_solves = m->mip_solves;
    out->has_incumbent = m->mip_has_incumbent;
    out->incumbent = m->mip_has_incumbent ? m->mip_inc_obj : 0.0;
    out->bound = m->mip_bound;
    out->cuts = m->mip_cuts;
    out->heuristic_points = m->mip_heur;
    out->first_incumbent_node = m->mip_first_inc;
    out->fixed_cols = m->mip_rcfix_n;
    out->tightened = m->mip_prop_n;
    out->symmetry_generators = m->mip_sym_gen;
    out->symmetry_orbits = m->mip_sym_orbits;
    out->start_accepted = m->mip_start_taken;
    return JAOS_OK;
}

jaos_status jaos_mip_pool_count(const jaos_model *m, int64_t *count)
{
    if (m == nullptr || count == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    *count = m->mip_pool_n;
    return JAOS_OK;
}

jaos_status jaos_mip_pool_solution(const jaos_model *m, int64_t k,
                                   double *col_value, double *objective)
{
    if (m == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    if (k < 0 || k >= m->mip_pool_n || m->mip_pool_x == nullptr) {
        jm_set_err((jaos_model *)m, "the solution pool holds %lld point(s); "
                   "there is no point %lld", (long long)m->mip_pool_n,
                   (long long)k);
        return JAOS_ERR_INVALID_INPUT;
    }
    if (col_value != nullptr && m->num_col > 0)
        memcpy(col_value, m->mip_pool_x + k * m->num_col,
               (size_t)m->num_col * sizeof *col_value);
    if (objective != nullptr)
        *objective = m->mip_pool_obj[k];
    return JAOS_OK;
}

jaos_status jaos_mip_incumbent(const jaos_model *m, double *col_value,
                               double *objective)
{
    if (m == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    if (!m->mip_has_incumbent || m->mip_inc_x == nullptr) {
        jm_set_err((jaos_model *)m, "no incumbent: the last solve found no "
                   "integer point");
        return JAOS_ERR_INVALID_INPUT;
    }
    if (col_value != nullptr && m->num_col > 0)
        memcpy(col_value, m->mip_inc_x, (size_t)m->num_col * sizeof *col_value);
    if (objective != nullptr)
        *objective = m->mip_inc_obj;
    return JAOS_OK;
}

static bool lat_eligible(const jaos_model *m)
{
    if (!(m->cfg.mip_lattice_set ? m->cfg.mip_lattice : MIP_LATTICE))
        return false;
    if (m->cfg.mip_node_limit > 0 &&
        m->cfg.mip_node_limit <= MIP_LATTICE_NODES)
        return false;
    const int64_t nc = m->num_col, nr = m->num_row;
    if (nc < 2 || nc > MIP_LATTICE_COLS || nr < 1 || m->col_integer == nullptr)
        return false;
    if (jm_model_has_quadratic(m) || jm_model_has_conic(m) ||
        m->num_sos > 0 || m->cfg.incumbent_cb != nullptr ||
        m->cfg.node_cb != nullptr || m->mip_user != nullptr)
        return false;
    if ((double)m->num_nz < MIP_LATTICE_DENSITY * (double)nc * (double)nr)
        return false;
    bool cost = false;
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j] || (m->col_semi != nullptr && m->col_semi[j]))
            return false;
        if (!(m->col_upper[j] - m->col_lower[j] > 1.0))
            return false;
        cost = cost || m->col_cost[j] != 0.0;
    }
    for (int64_t i = 0; i < nr; i++) {
        if (m->row_lower[i] == m->row_upper[i])
            return false;
        if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
            return false;
    }
    return cost;
}

static bool lat_cholesky(int64_t n, const double *a, double *l)
{
    for (int64_t j = 0; j < n; j++) {
        double d = a[j * n + j];
        for (int64_t k = 0; k < j; k++)
            d -= l[j * n + k] * l[j * n + k];
        if (!(d > 0.0))
            return false;
        const double s = sqrt(d);
        l[j * n + j] = s;
        for (int64_t i = j + 1; i < n; i++) {
            double v = a[i * n + j];
            for (int64_t k = 0; k < j; k++)
                v -= l[i * n + k] * l[j * n + k];
            l[i * n + j] = v / s;
        }
        for (int64_t i = 0; i < j; i++)
            l[i * n + j] = 0.0;
    }
    return true;
}

static int lat_center(const jaos_model *m, const double *xinc, double *hess,
                      int64_t *work)
{
    const int64_t n = m->num_col, nr = m->num_row;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    int64_t nt = 1;
    for (int64_t i = 0; i < nr; i++)
        nt += isfinite(m->row_upper[i]) + isfinite(m->row_lower[i]);
    for (int64_t j = 0; j < n; j++)
        nt += isfinite(m->col_upper[j]) + isfinite(m->col_lower[j]);
    double *a = jm_calloc_array(nr * n, sizeof *a);
    double *g = jm_calloc_array(nt * n, sizeof *g);
    double *h = jm_alloc_array(nt, sizeof *h);
    double *s = jm_alloc_array(nt, sizeof *s);
    double *x = jm_alloc_array(n + 1, sizeof *x);
    double *grad = jm_alloc_array(n, sizeof *grad);
    double *dx = jm_alloc_array(n, sizeof *dx);
    double *l = jm_alloc_array(n * n, sizeof *l);
    int64_t *cs = jm_alloc_array(n + 2, sizeof *cs);
    int64_t *ci = jm_alloc_array((n + 1) * nt, sizeof *ci);
    double *cv = jm_alloc_array((n + 1) * nt, sizeof *cv);
    double *cc = jm_calloc_array(n + 1, sizeof *cc);
    double *clo = jm_alloc_array(n + 1, sizeof *clo);
    double *chi = jm_alloc_array(n + 1, sizeof *chi);
    double *rlo = jm_alloc_array(nt, sizeof *rlo);
    jaos_model *ch = nullptr;
    int rc = -1;
    if (a == nullptr || g == nullptr || h == nullptr || s == nullptr ||
        x == nullptr || grad == nullptr || dx == nullptr || l == nullptr ||
        cs == nullptr || ci == nullptr || cv == nullptr || cc == nullptr ||
        clo == nullptr || chi == nullptr || rlo == nullptr)
        goto out;
    for (int64_t j = 0; j < n; j++)
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            a[m->a_index[k] * n + j] = m->a_value[k];
    int64_t t = 0;
    for (int64_t i = 0; i < nr; i++) {
        if (isfinite(m->row_upper[i])) {
            for (int64_t j = 0; j < n; j++)
                g[t * n + j] = a[i * n + j];
            h[t++] = m->row_upper[i];
        }
        if (isfinite(m->row_lower[i])) {
            for (int64_t j = 0; j < n; j++)
                g[t * n + j] = 0.0 - a[i * n + j];
            h[t++] = 0.0 - m->row_lower[i];
        }
    }
    for (int64_t j = 0; j < n; j++) {
        if (isfinite(m->col_upper[j])) {
            g[t * n + j] = 1.0;
            h[t++] = m->col_upper[j];
        }
        if (isfinite(m->col_lower[j])) {
            g[t * n + j] = -1.0;
            h[t++] = 0.0 - m->col_lower[j];
        }
    }
    double zc = 0.0;
    for (int64_t j = 0; j < n; j++) {
        g[t * n + j] = sigma * m->col_cost[j];
        zc += sigma * m->col_cost[j] * xinc[j];
    }
    h[t++] = zc;
    *work += (nt + nr) * n + m->num_nz;

    int64_t nz = 0;
    for (int64_t j = 0; j <= n; j++) {
        cs[j] = nz;
        for (int64_t r = 0; r < nt; r++) {
            double v;
            if (j < n) {
                v = g[r * n + j];
            } else {
                double q = 0.0;
                for (int64_t k = 0; k < n; k++)
                    q += g[r * n + k] * g[r * n + k];
                v = sqrt(q);
            }
            if (v != 0.0) {
                ci[nz] = r;
                cv[nz++] = v;
            }
        }
        clo[j] = j < n ? -INFINITY : 0.0;
        chi[j] = j < n ? INFINITY : 1.0;
    }
    cs[n + 1] = nz;
    cc[n] = 1.0;
    for (int64_t r = 0; r < nt; r++)
        rlo[r] = -INFINITY;
    *work += 2 * nt * n;
    if (jaos_model_new(&ch) != JAOS_OK ||
        jaos_load_lp(ch, n + 1, nt, JAOS_MAXIMIZE, 0.0, cc, clo, chi, rlo, h,
                     nz, cs, ci, cv) != JAOS_OK)
        goto out;
    if (m->cfg.work_limit > 0) {
        const int64_t left = m->cfg.work_limit - *work;
        if (jaos_set_work_limit(ch, left > 1 ? left : 1) != JAOS_OK)
            goto out;
    }
    if (jaos_solve(ch) != JAOS_OK)
        goto out;
    *work += jaos_work_units(ch);
    rc = 1;
    if (jaos_status_of(ch) != JAOS_SOLVE_OPTIMAL ||
        jaos_solution(ch, x, nullptr, nullptr, nullptr) != JAOS_OK ||
        !(x[n] > MIP_LATTICE_RADIUS))
        goto out;

    for (int64_t it = 0;; it++) {
        for (int64_t r = 0; r < nt; r++) {
            double v = h[r];
            for (int64_t j = 0; j < n; j++)
                v -= g[r * n + j] * x[j];
            if (!(v > 0.0))
                goto out;
            s[r] = v;
        }
        for (int64_t j = 0; j < n; j++) {
            grad[j] = 0.0;
            for (int64_t k = 0; k <= j; k++)
                hess[j * n + k] = 0.0;
        }
        for (int64_t r = 0; r < nt; r++) {
            const double w = 1.0 / s[r];
            const double *gr = g + r * n;
            for (int64_t j = 0; j < n; j++) {
                if (gr[j] == 0.0)
                    continue;
                grad[j] += gr[j] * w;
                const double gw = gr[j] * w * w;
                for (int64_t k = 0; k <= j; k++)
                    hess[j * n + k] += gw * gr[k];
            }
        }
        for (int64_t j = 0; j < n; j++)
            for (int64_t k = 0; k < j; k++)
                hess[k * n + j] = hess[j * n + k];
        *work += nt * n * (n + 3) + n * n * n;
        if (!lat_cholesky(n, hess, l))
            goto out;
        for (int64_t j = 0; j < n; j++) {
            double v = 0.0 - grad[j];
            for (int64_t k = 0; k < j; k++)
                v -= l[j * n + k] * dx[k];
            dx[j] = v / l[j * n + j];
        }
        for (int64_t j = n - 1; j >= 0; j--) {
            double v = dx[j];
            for (int64_t k = j + 1; k < n; k++)
                v -= l[k * n + j] * dx[k];
            dx[j] = v / l[j * n + j];
        }
        double dec = 0.0;
        for (int64_t j = 0; j < n; j++)
            dec -= grad[j] * dx[j];
        const double lam = dec > 0.0 ? sqrt(dec) : 0.0;
        if (lam <= MIP_LATTICE_CENTERED || it >= MIP_LATTICE_NEWTON)
            break;
        const double step = 1.0 / (1.0 + lam);
        for (int64_t j = 0; j < n; j++)
            x[j] += step * dx[j];
    }
    rc = 0;
out:
    jaos_model_free(ch);
    free(a); free(g); free(h); free(s); free(x); free(grad); free(dx);
    free(l); free(cs); free(ci); free(cv); free(cc); free(clo); free(chi);
    free(rlo);
    return rc;
}

static bool lat_entry_ok(int64_t v)
{
    return v <= MIP_LATTICE_ENTRY && v >= 0 - MIP_LATTICE_ENTRY;
}

static bool lat_red(int64_t n, int64_t k, int64_t lk, double *mu, int64_t *u,
                    int64_t *v, int64_t *work)
{
    const double mkl = mu[k * n + lk];
    if (!(fabs(mkl) > 0.5))
        return true;
    const double qd = jm_round(mkl);
    if (!(fabs(qd) <= (double)MIP_LATTICE_ENTRY))
        return false;
    const int64_t q = (int64_t)qd;
    for (int64_t i = 0; i < n; i++) {
        u[i * n + k] -= q * u[i * n + lk];
        v[i * n + lk] += q * v[i * n + k];
        if (!lat_entry_ok(u[i * n + k]) || !lat_entry_ok(v[i * n + lk]))
            return false;
    }
    mu[k * n + lk] -= qd;
    for (int64_t i = 0; i < lk; i++)
        mu[k * n + i] -= qd * mu[lk * n + i];
    *work += 2 * n + lk;
    return true;
}

static int lat_reduce(int64_t n, const double *hess, int64_t *u, int64_t *v,
                      int64_t *work)
{
    double *l = jm_alloc_array(n * n, sizeof *l);
    double *li = jm_calloc_array(n * n, sizeof *li);
    double *gram = jm_alloc_array(n * n, sizeof *gram);
    double *mu = jm_calloc_array(n * n, sizeof *mu);
    double *bb = jm_alloc_array(n, sizeof *bb);
    int rc = -1;
    if (l == nullptr || li == nullptr || gram == nullptr || mu == nullptr ||
        bb == nullptr)
        goto out;
    rc = 1;
    if (!lat_cholesky(n, hess, l))
        goto out;
    for (int64_t c = 0; c < n; c++) {
        li[c * n + c] = 1.0 / l[c * n + c];
        for (int64_t i = c + 1; i < n; i++) {
            double a = 0.0;
            for (int64_t k = c; k < i; k++)
                a -= l[i * n + k] * li[k * n + c];
            li[i * n + c] = a / l[i * n + i];
        }
    }
    for (int64_t j = 0; j < n; j++)
        for (int64_t k = 0; k <= j; k++) {
            double a = 0.0;
            for (int64_t i = j; i < n; i++)
                a += li[i * n + j] * li[i * n + k];
            gram[j * n + k] = gram[k * n + j] = a;
        }
    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < i; j++) {
            double a = gram[i * n + j];
            for (int64_t k = 0; k < j; k++)
                a -= mu[j * n + k] * mu[i * n + k] * bb[k];
            mu[i * n + j] = a / bb[j];
        }
        double d = gram[i * n + i];
        for (int64_t k = 0; k < i; k++)
            d -= mu[i * n + k] * mu[i * n + k] * bb[k];
        if (!(d > 0.0))
            goto out;
        bb[i] = d;
    }
    *work += 2 * n * n * n;
    for (int64_t i = 0; i < n * n; i++)
        u[i] = v[i] = 0;
    for (int64_t i = 0; i < n; i++)
        u[i * n + i] = v[i * n + i] = 1;

    int64_t k = 1, swaps = 0;
    while (k < n) {
        if (!lat_red(n, k, k - 1, mu, u, v, work))
            goto out;
        const double m1 = mu[k * n + k - 1];
        if (bb[k] < (MIP_LATTICE_DELTA - m1 * m1) * bb[k - 1]) {
            if (++swaps > MIP_LATTICE_SWAPS)
                goto out;
            for (int64_t i = 0; i < n; i++) {
                const int64_t tu = u[i * n + k];
                u[i * n + k] = u[i * n + k - 1];
                u[i * n + k - 1] = tu;
                const int64_t tv = v[i * n + k];
                v[i * n + k] = v[i * n + k - 1];
                v[i * n + k - 1] = tv;
            }
            for (int64_t j = 0; j < k - 1; j++) {
                const double tm = mu[k * n + j];
                mu[k * n + j] = mu[(k - 1) * n + j];
                mu[(k - 1) * n + j] = tm;
            }
            const double b = bb[k] + m1 * m1 * bb[k - 1];
            mu[k * n + k - 1] = m1 * bb[k - 1] / b;
            bb[k] = bb[k - 1] * bb[k] / b;
            bb[k - 1] = b;
            for (int64_t i = k + 1; i < n; i++) {
                const double tm = mu[i * n + k];
                mu[i * n + k] = mu[i * n + k - 1] - m1 * tm;
                mu[i * n + k - 1] = tm + mu[k * n + k - 1] * mu[i * n + k];
            }
            *work += 3 * n;
            if (k > 1)
                k--;
            continue;
        }
        for (int64_t lk = k - 2; lk >= 0; lk--)
            if (!lat_red(n, k, lk, mu, u, v, work))
                goto out;
        k++;
    }
    bool same = true;
    for (int64_t i = 0; i < n && same; i++)
        for (int64_t j = 0; j < n && same; j++)
            same = u[i * n + j] == (i == j);
    if (same)
        goto out;
    for (int64_t j = 0; j < n; j++)
        for (int64_t c = 0; c < n; c++) {
            int64_t a = 0;
            for (int64_t i = 0; i < n; i++)
                a += u[i * n + j] * v[i * n + c];
            if (a != (j == c))
                goto out;
        }
    *work += n * n * n;
    rc = 0;
out:
    free(l); free(li); free(gram); free(mu); free(bb);
    return rc;
}

static jaos_model *lat_build(const jaos_model *m, const int64_t *u,
                             const int64_t *v, const double *xinc,
                             int64_t *work)
{
    const int64_t n = m->num_col, nr = m->num_row;
    int64_t nb = 0;
    for (int64_t j = 0; j < n; j++)
        nb += isfinite(m->col_lower[j]) || isfinite(m->col_upper[j]);
    const int64_t nr2 = nr + nb;
    double *acc = jm_alloc_array(nr2, sizeof *acc);
    int64_t *brow = jm_alloc_array(n, sizeof *brow);
    int64_t *astart = jm_alloc_array(n + 1, sizeof *astart);
    int64_t *aidx = jm_alloc_array(n * nr2, sizeof *aidx);
    double *aval = jm_alloc_array(n * nr2, sizeof *aval);
    double *cost = jm_alloc_array(n, sizeof *cost);
    double *clo = jm_alloc_array(n, sizeof *clo);
    double *chi = jm_alloc_array(n, sizeof *chi);
    double *rlo = jm_alloc_array(nr2, sizeof *rlo);
    double *rhi = jm_alloc_array(nr2, sizeof *rhi);
    double *y = jm_alloc_array(n, sizeof *y);
    jaos_model *m2 = nullptr;
    bool ok = false;
    if (acc == nullptr || brow == nullptr || astart == nullptr ||
        aidx == nullptr || aval == nullptr || cost == nullptr ||
        clo == nullptr || chi == nullptr || rlo == nullptr || rhi == nullptr ||
        y == nullptr)
        goto out;
    for (int64_t i = 0; i < nr; i++) {
        rlo[i] = m->row_lower[i];
        rhi[i] = m->row_upper[i];
    }
    int64_t b = nr;
    for (int64_t j = 0; j < n; j++) {
        brow[j] = -1;
        if (!isfinite(m->col_lower[j]) && !isfinite(m->col_upper[j]))
            continue;
        brow[j] = b;
        rlo[b] = m->col_lower[j];
        rhi[b] = m->col_upper[j];
        b++;
    }
    int64_t nz = 0;
    for (int64_t k = 0; k < n; k++) {
        astart[k] = nz;
        for (int64_t i = 0; i < nr2; i++)
            acc[i] = 0.0;
        double ck = 0.0;
        for (int64_t j = 0; j < n; j++) {
            const int64_t q = v[j * n + k];
            if (q == 0)
                continue;
            const double qd = (double)q;
            ck += m->col_cost[j] * qd;
            for (int64_t t = m->a_start[j]; t < m->a_start[j + 1]; t++)
                acc[m->a_index[t]] += m->a_value[t] * qd;
            if (brow[j] >= 0)
                acc[brow[j]] = qd;
            *work += m->a_start[j + 1] - m->a_start[j] + 1;
        }
        cost[k] = ck;
        clo[k] = -INFINITY;
        chi[k] = INFINITY;
        for (int64_t i = 0; i < nr2; i++)
            if (acc[i] != 0.0) {
                aidx[nz] = i;
                aval[nz++] = acc[i];
            }
        double yk = 0.0;
        for (int64_t j = 0; j < n; j++)
            yk += (double)u[j * n + k] * xinc[j];
        y[k] = jm_round(yk);
        *work += 2 * nr2 + 2 * n;
    }
    astart[n] = nz;
    if (jaos_model_copy(m, &m2) != JAOS_OK)
        goto out;
    m2->cfg.mip_lattice_set = true;
    m2->cfg.mip_lattice = false;
    m2->cfg.mip_presolved = true;
    if (jaos_load_lp(m2, n, nr2, m->sense, m->obj_offset, cost, clo, chi, rlo,
                     rhi, nz, astart, aidx, aval) != JAOS_OK)
        goto out;
    for (int64_t k = 0; k < n; k++)
        if (jaos_set_col_integer(m2, k, true) != JAOS_OK)
            goto out;
    if (jaos_set_mip_start(m2, y) != JAOS_OK)
        goto out;
    ok = true;
out:
    if (!ok) {
        jaos_model_free(m2);
        m2 = nullptr;
    }
    free(acc); free(brow); free(astart); free(aidx); free(aval); free(cost);
    free(clo); free(chi); free(rlo); free(rhi); free(y);
    return m2;
}

static void lat_point(int64_t n, const int64_t *v, const double *y, double *x)
{
    for (int64_t j = 0; j < n; j++) {
        double a = 0.0;
        for (int64_t k = 0; k < n; k++)
            a += (double)v[j * n + k] * jm_round(y[k]);
        x[j] = a;
    }
}

static jaos_status bb_run_plain(jaos_model *m);

static jaos_status lat_fallback(jaos_model *m, int64_t spent, double t0)
{
    const int64_t limit = m->cfg.work_limit;
    const double tlimit = m->cfg.time_limit;
    if (limit > 0)
        m->cfg.work_limit = limit > spent ? limit - spent : 1;
    m->cfg.time_limit = time_left(m, t0);
    const jaos_status st = bb_run_plain(m);
    m->cfg.work_limit = limit;
    m->cfg.time_limit = tlimit;
    m->solve_work += spent;
    m->solve_time = now_seconds() - t0;
    return st;
}

typedef struct {
    int64_t work, iters, nodes, solves, cuts, heur, first, rcfix, prop;
    double seconds, floor;
} lat_spent;

static jaos_status lat_again(jaos_model *m, const lat_spent *sp, double *start)
{
    const int64_t limit = m->cfg.work_limit, nlimit = m->cfg.mip_node_limit;
    const double tlimit = m->cfg.time_limit;
    if (limit > 0)
        m->cfg.work_limit = limit > sp->work ? limit - sp->work : 1;
    if (nlimit > 0)
        m->cfg.mip_node_limit = nlimit > sp->nodes ? nlimit - sp->nodes : 1;
    if (tlimit > 0.0)
        m->cfg.time_limit = tlimit > sp->seconds ? tlimit - sp->seconds
                                                 : DBL_MIN;
    double *start0 = m->mip_start;
    const bool taken = m->mip_start_taken;
    m->mip_start = start;
    const jaos_status st = bb_run_plain(m);
    m->mip_start = start0;
    m->mip_start_taken = taken;
    m->cfg.work_limit = limit;
    m->cfg.mip_node_limit = nlimit;
    m->cfg.time_limit = tlimit;
    m->solve_work += sp->work;
    m->solve_iters += sp->iters;
    m->solve_time += sp->seconds;
    m->mip_nodes += sp->nodes;
    m->mip_solves += sp->solves;
    m->mip_cuts += sp->cuts;
    m->mip_heur += sp->heur;
    m->mip_rcfix_n += sp->rcfix;
    m->mip_prop_n += sp->prop;
    if (sp->first > 0)
        m->mip_first_inc = sp->first;
    const jaos_solve_status s = m->solve_status;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    if (st == JAOS_OK && m->mip_has_incumbent &&
        (s == JAOS_SOLVE_WORK_LIMIT || s == JAOS_SOLVE_TIME_LIMIT ||
         s == JAOS_SOLVE_NODE_LIMIT || s == JAOS_SOLVE_INTERRUPTED) &&
        sigma * sp->floor > sigma * m->mip_bound)
        m->mip_bound = sigma * sp->floor < sigma * m->mip_inc_obj
                           ? sp->floor : m->mip_inc_obj;
    return st;
}

static void lat_keep(jaos_model *m, const int64_t *u)
{
    const int64_t n = m->num_col;
    free(m->mip_form);
    m->mip_form = jm_alloc_array(n * n, sizeof *m->mip_form);
    m->mip_nform = m->mip_form != nullptr ? n : 0;
    for (int64_t k = 0; k < m->mip_nform; k++)
        for (int64_t j = 0; j < n; j++)
            m->mip_form[k * n + j] = u[j * n + k];
}

static jaos_status lat_run(jaos_model *m)
{
    const double t0 = now_seconds();
    const int64_t n = m->num_col, nr = m->num_row;
    const int64_t node_limit = m->cfg.mip_node_limit;
    m->cfg.mip_node_soft = MIP_LATTICE_NODES;
    jaos_status st = bb_tree(m, nullptr);
    m->cfg.mip_node_soft = 0;
    if (st != JAOS_OK || m->solve_status != JAOS_SOLVE_NODE_LIMIT ||
        (node_limit > 0 && m->mip_nodes >= node_limit))
        return st;
    int64_t spent = m->solve_work;
    const int64_t first_work = spent;
    const double first_bound = m->mip_bound;
    const int64_t root_iters = m->solve_iters, root_nodes = m->mip_nodes;
    const int64_t root_solves = m->mip_solves, root_cuts = m->mip_cuts;
    const int64_t root_heur = m->mip_heur, root_first = m->mip_first_inc;
    const int64_t root_rcfix = m->mip_rcfix_n, root_prop = m->mip_prop_n;
    if (!m->mip_has_incumbent || m->mip_inc_x == nullptr)
        return lat_fallback(m, spent, t0);

    int64_t lw = 0;
    double *xinc = jm_alloc_array(n, sizeof *xinc);
    double *hess = jm_alloc_array(n * n, sizeof *hess);
    int64_t *u = jm_alloc_array(n * n, sizeof *u);
    int64_t *v = jm_alloc_array(n * n, sizeof *v);
    double *x = nullptr, *xr = jm_alloc_array(n, sizeof *xr);
    double *ra = jm_alloc_array(nr > 0 ? nr : 1, sizeof *ra);
    jaos_model *m2 = nullptr;
    st = JAOS_ERR_OUT_OF_MEMORY;
    if (xinc == nullptr || hess == nullptr || u == nullptr || v == nullptr ||
        xr == nullptr || ra == nullptr)
        goto out;
    memcpy(xinc, m->mip_inc_x, (size_t)n * sizeof *xinc);
    int got = lat_center(m, xinc, hess, &lw);
    if (got == 0)
        got = lat_reduce(n, hess, u, v, &lw);
    if (got < 0)
        goto out;
    if (got == 0) {
        m2 = lat_build(m, u, v, xinc, &lw);
        if (m2 == nullptr)
            goto out;
    }
    if (m2 == nullptr) {
        jm_log(m, JAOS_LOG_SUMMARY,
               "lattice: no reduced basis for the improving region, so the "
               "tree branches on the columns");
        st = lat_fallback(m, spent + lw, t0);
        goto out;
    }
    int64_t terms = 0, big = 0;
    for (int64_t k = 0; k < n; k++) {
        int64_t tk = 0;
        for (int64_t j = 0; j < n; j++) {
            const int64_t uj = u[j * n + k];
            tk += uj != 0;
            const int64_t a = uj < 0 ? 0 - uj : uj;
            if (a > big)
                big = a;
        }
        if (tk > terms)
            terms = tk;
    }
    jm_log(m, JAOS_LOG_SUMMARY,
           "lattice: after %lld nodes the tree starts again on %lld integer "
           "combinations of the columns, a reduced basis of the improving "
           "region at the incumbent %.17g, each over up to %lld columns "
           "with coefficients up to %lld", (long long)root_nodes,
           (long long)n, m->mip_inc_obj, (long long)terms, (long long)big);
    spent += lw;
    const int64_t work_limit = m->cfg.work_limit;
    if (work_limit > 0)
        m2->cfg.work_limit = work_limit > spent ? work_limit - spent : 1;
    if (m->cfg.time_limit > 0.0) {
        const double used = now_seconds() - t0;
        m2->cfg.time_limit = m->cfg.time_limit > used
                                 ? m->cfg.time_limit - used : DBL_MIN;
    }
    if (node_limit > 0)
        m2->cfg.mip_node_limit = node_limit > root_nodes
                                     ? node_limit - root_nodes : 1;
    m2->mip_soft_work = first_work;
    m2->mip_soft_bound = first_bound;
    st = jm_branch_and_bound(m2);
    if (st != JAOS_OK) {
        jm_set_err(m, "%s", m2->err);
        goto out;
    }
    if (m2->mip_soft_lost) {
        jm_log(m, JAOS_LOG_SUMMARY,
               "lattice: after %lld work units the reduced tree's bound "
               "%.17g has not passed %.17g, the columns' bound after as many, "
               "so the tree starts again on the columns from the incumbent",
               (long long)first_work, m2->mip_soft_bound, first_bound);
        const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
        double *start = xinc;
        x = jm_alloc_array(n, sizeof *x);
        if (x == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto out;
        }
        if (m2->mip_has_incumbent && m2->mip_inc_x != nullptr) {
            double xobj = 0.0;
            lat_point(n, v, m2->mip_inc_x, x);
            spent += m->num_nz + n + nr;
            if (rounded_point(m, x, xr, ra, &xobj) &&
                sigma * xobj < sigma * jm_model_objective_at(m, xinc)) {
                memcpy(x, xr, (size_t)n * sizeof *x);
                start = x;
            }
        }
        const lat_spent sp = {
            .work = spent + m2->solve_work,
            .iters = root_iters + m2->solve_iters,
            .nodes = root_nodes + m2->mip_nodes,
            .solves = root_solves + m2->mip_solves,
            .cuts = root_cuts + m2->mip_cuts,
            .heur = root_heur + m2->mip_heur,
            .first = root_first,
            .rcfix = root_rcfix + m2->mip_rcfix_n,
            .prop = root_prop + m2->mip_prop_n,
            .seconds = now_seconds() - t0,
            .floor = sigma * m2->mip_soft_bound > sigma * first_bound
                         ? m2->mip_soft_bound : first_bound,
        };
        st = lat_again(m, &sp, start);
        goto out;
    }
    if (m2->mip_soft_work == 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "lattice: after %lld work units the reduced tree's bound "
               "%.17g has passed %.17g, the columns' bound after as many",
               (long long)first_work, m2->mip_soft_bound, first_bound);
    const jaos_solve_status outcome = m2->solve_status;
    if ((outcome != JAOS_SOLVE_OPTIMAL && outcome != JAOS_SOLVE_WORK_LIMIT &&
         outcome != JAOS_SOLVE_TIME_LIMIT &&
         outcome != JAOS_SOLVE_NODE_LIMIT &&
         outcome != JAOS_SOLVE_INTERRUPTED) ||
        !m2->mip_has_incumbent || m2->mip_inc_x == nullptr) {
        st = lat_fallback(m, spent + m2->solve_work, t0);
        goto out;
    }
    x = jm_alloc_array(n, sizeof *x);
    if (x == nullptr) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto out;
    }
    lat_point(n, v, m2->mip_inc_x, x);
    double xobj = 0.0;
    spent += m->num_nz + n + nr;
    if (!rounded_point(m, x, xr, ra, &xobj)) {
        st = lat_fallback(m, spent + m2->solve_work, t0);
        goto out;
    }
    memcpy(x, xr, (size_t)n * sizeof *x);
    if (m->cfg.mip_keep_pseudo)
        lat_keep(m, u);
    free(m->mip_inc_x);
    m->mip_inc_x = nullptr;
    free(m->mip_pool_x);
    m->mip_pool_x = nullptr;
    free(m->mip_pool_obj);
    m->mip_pool_obj = nullptr;
    m->mip_pool_n = 0;
    m->sol_basis_ok = false;
    m->farkas_ok = false;
    m->ray_ok = false;
    m->mip_nodes = root_nodes + m2->mip_nodes;
    m->mip_solves = root_solves + m2->mip_solves;
    m->mip_cuts = root_cuts + m2->mip_cuts;
    m->mip_heur = root_heur + m2->mip_heur;
    m->mip_first_inc = root_first > 0 ? root_first
                       : m2->mip_first_inc > 0 ? root_nodes + m2->mip_first_inc
                                               : 0;
    m->mip_rcfix_n = root_rcfix + m2->mip_rcfix_n;
    m->mip_prop_n = root_prop + m2->mip_prop_n;
    m->mip_sym_gen = m2->mip_sym_gen;
    m->mip_sym_orbits = m2->mip_sym_orbits;
    m->mip_bound = m2->mip_bound;
    m->mip_has_incumbent = false;
    m->solve_status = outcome;
    m->solve_work = spent + m2->solve_work;
    m->solve_iters = root_iters + m2->solve_iters;
    if (m2->mip_pool_n > 0) {
        m->mip_pool_x = jm_alloc_array(m2->mip_pool_n * n,
                                       sizeof *m->mip_pool_x);
        m->mip_pool_obj = jm_alloc_array(m2->mip_pool_n,
                                         sizeof *m->mip_pool_obj);
        if (m->mip_pool_x == nullptr || m->mip_pool_obj == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto out;
        }
        int64_t kept = 0;
        for (int64_t k = 0; k < m2->mip_pool_n; k++) {
            double *px = m->mip_pool_x + kept * n;
            double pobj = 0.0;
            lat_point(n, v, m2->mip_pool_x + k * n, xr);
            spent += m->num_nz + n + nr;
            if (!rounded_point(m, xr, px, ra, &pobj))
                continue;
            m->mip_pool_obj[kept++] = jm_model_objective_at(m, px);
        }
        m->mip_pool_n = kept;
        m->solve_work = spent + m2->solve_work;
    }
    m->mip_inc_x = x;
    x = nullptr;
    m->mip_has_incumbent = true;
    m->mip_inc_obj = jm_model_objective_at(m, m->mip_inc_x);
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    if (outcome == JAOS_SOLVE_OPTIMAL ||
        sigma * m->mip_bound > sigma * m->mip_inc_obj)
        m->mip_bound = m->mip_inc_obj;
    if (outcome == JAOS_SOLVE_OPTIMAL) {
        int64_t extra = 0;
        if (jm_model_ensure_solution_arrays(m) != JAOS_OK) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto out;
        }
        if (!republish_at_the_incumbent(m, m->mip_inc_x, n, nr, m, &extra)) {
            st = lat_fallback(m, m->solve_work + extra, t0);
            goto out;
        }
        m->solve_work += extra;
        m->sol_basis_ok = jm_model_basis_count_ok(m);
        jm_model_publish_objective(m);
        jm_mip_take_published(m);
    }
    m->solve_time = now_seconds() - t0;
    st = JAOS_OK;
out:
    jaos_model_free(m2);
    free(xinc); free(hess); free(u); free(v); free(x); free(xr); free(ra);
    return st;
}

static jaos_status bb_run(jaos_model *m)
{
    return lat_eligible(m) ? lat_run(m) : bb_run_plain(m);
}

static jaos_status mp_tree_again(jaos_model *m, const cutbuf *cuts,
                                 int64_t cuts_lp, bool *done);

static jaos_status bb_run_plain(jaos_model *m)
{
    const bool net = !jm_model_has_quadratic(m) && network_shape(m, nullptr);
    const bool restart = m->cfg.mip_restart_set ? m->cfg.mip_restart
                                                : MIP_RESTART || net;
    if (!restart)
        return bb_tree(m, nullptr);
    const int64_t nc = m->num_col;
    const int64_t n = nc > 0 ? nc : 1;
    bb_restart rs = { .want = true };
    rs.lo = jm_alloc_array(n, sizeof *rs.lo);
    rs.hi = jm_alloc_array(n, sizeof *rs.hi);
    rs.start = jm_alloc_array(n, sizeof *rs.start);
    double *lo0 = jm_alloc_array(n, sizeof *lo0);
    double *hi0 = jm_alloc_array(n, sizeof *hi0);
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (rs.lo == nullptr || rs.hi == nullptr || rs.start == nullptr ||
        lo0 == nullptr || hi0 == nullptr)
        goto out;
    st = bb_tree(m, &rs);
    if (st != JAOS_OK || !rs.asked)
        goto out;

    if (nc > 0) {
        memcpy(lo0, m->col_lower, (size_t)nc * sizeof *lo0);
        memcpy(hi0, m->col_upper, (size_t)nc * sizeof *hi0);
    }
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j] || semi_live(m, j))
            continue;
        if (rs.lo[j] > m->col_lower[j])
            m->col_lower[j] = rs.lo[j];
        if (rs.hi[j] < m->col_upper[j])
            m->col_upper[j] = rs.hi[j];
    }
    const int64_t work_limit = m->cfg.work_limit;
    const double time_limit = m->cfg.time_limit;
    const int64_t node_limit = m->cfg.mip_node_limit;
    if (work_limit > 0)
        m->cfg.work_limit = work_limit > rs.work ? work_limit - rs.work : 1;
    if (time_limit > 0.0)
        m->cfg.time_limit = time_limit > rs.seconds ? time_limit - rs.seconds
                                                    : DBL_MIN;
    if (node_limit > 0)
        m->cfg.mip_node_limit = node_limit > rs.nodes ? node_limit - rs.nodes
                                                      : 1;
    double *start0 = m->mip_start;
    const bool taken = m->mip_start_taken;
    m->mip_start = rs.start;
    m->mip_base_nodes = rs.nodes;
    m->mip_base_work = rs.work;
    m->mip_base_iters = rs.iters;
    bb_restart again = { .cuts = rs.cuts, .cuts_lp = rs.cuts_lp };
    bool done = false;
    st = mp_tree_again(m, &rs.cuts, rs.cuts_lp, &done);
    if (st == JAOS_OK && !done)
        st = bb_tree(m, &again);
    m->mip_base_nodes = m->mip_base_work = m->mip_base_iters = 0;
    m->mip_start = start0;
    m->mip_start_taken = taken;
    m->cfg.work_limit = work_limit;
    m->cfg.time_limit = time_limit;
    m->cfg.mip_node_limit = node_limit;
    if (nc > 0) {
        memcpy(m->col_lower, lo0, (size_t)nc * sizeof *lo0);
        memcpy(m->col_upper, hi0, (size_t)nc * sizeof *hi0);
    }
    m->solve_work += rs.work;
    m->solve_iters += rs.iters;
    m->solve_time += rs.seconds;
    m->mip_nodes += rs.nodes;
    m->mip_solves += rs.solves;
out:
    free(rs.lo);
    free(rs.hi);
    free(rs.start);
    cutbuf_free(&rs.cuts);
    free(lo0);
    free(hi0);
    return st;
}

typedef struct {
    int64_t keep, drop;
    double mul, add;
    int64_t team, team_n, own;
} mp_sub;

typedef struct {
    int64_t *row;
    double *val;
    int64_t n, cap;
} mp_col;

typedef struct {
    int64_t from, n;
    double a, lo, hi, rlo, rhi;
} mp_lone;

typedef struct {
    int64_t nc, nr;
    mp_col *col;
    double *cost, *lo, *hi, *rlo, *rhi, offset;
    const bool *integer;
    double *start;
    bool *col_gone, *row_gone, *used, *dirty, *flip;
    mp_sub *sub;
    int64_t nsub, sub_cap, nflip;
    mp_lone *lone;
    int64_t *lone_col;
    double *lone_val;
    int64_t nlone, lone_cap, lone_nz, lone_nz_cap;
    int64_t rows, fixed, dominated, equations, entries, packed, probes, probed;
    int64_t probe_work, probe_rounds, held, singles, followers, merged;
    int64_t held_from;
    bool hold, hold_pays, hold_fails;
    int64_t joined, replaced;
    int64_t ended, costed;
    int64_t *team;
    int64_t nteam, team_cap, alike, alike_to, shares;
} mp_state;

static void mp_free(mp_state *s)
{
    if (s->col != nullptr)
        for (int64_t j = 0; j < s->nc; j++) {
            free(s->col[j].row);
            free(s->col[j].val);
        }
    free(s->col);
    free(s->cost); free(s->lo); free(s->hi);
    free(s->rlo); free(s->rhi); free(s->start);
    free(s->col_gone); free(s->row_gone);
    free(s->used); free(s->dirty); free(s->sub); free(s->flip);
    free(s->lone); free(s->lone_col); free(s->lone_val); free(s->team);
    memset(s, 0, sizeof *s);
}

static bool mp_add(mp_col *c, int64_t row, double v)
{
    for (int64_t t = 0; t < c->n; t++)
        if (c->row[t] == row) {
            const double was = fabs(c->val[t]) + fabs(v);
            c->val[t] += v;
            if (fabs(c->val[t]) <= MIP_PRESOLVE_CANCEL * was) {
                c->row[t] = c->row[c->n - 1];
                c->val[t] = c->val[c->n - 1];
                c->n--;
            }
            return true;
        }
    if (c->n == c->cap) {
        const int64_t cap = c->cap > 0 ? 2 * c->cap : 4;
        int64_t *r2 = jm_realloc_array(c->row, cap, sizeof *r2);
        if (r2 == nullptr)
            return false;
        c->row = r2;
        double *v2 = jm_realloc_array(c->val, cap, sizeof *v2);
        if (v2 == nullptr)
            return false;
        c->val = v2;
        c->cap = cap;
    }
    c->row[c->n] = row;
    c->val[c->n] = v;
    c->n++;
    return true;
}

static void mp_remove(mp_col *c, int64_t row)
{
    for (int64_t t = 0; t < c->n; t++)
        if (c->row[t] == row) {
            c->row[t] = c->row[c->n - 1];
            c->val[t] = c->val[c->n - 1];
            c->n--;
            return;
        }
}

static bool mp_eligible(const jaos_model *m)
{
    if (m->cfg.mip_presolved ||
        !(m->cfg.mip_presolve_set ? m->cfg.mip_presolve : MIP_PRESOLVE))
        return false;
    return !jm_model_has_conic(m);
}

double jm_row_sign(const jaos_model *m, int64_t i)
{
    const double lo = m->row_lower[i], up = m->row_upper[i];
    if (isfinite(lo) != isfinite(up))
        return isfinite(up) ? 1.0 : -1.0;
    if (!isfinite(up))
        return 0.0;
    if (lo == up)
        return up > 0.0 ? 1.0 : up < 0.0 ? -1.0 : 0.0;
    return fabs(up) > fabs(lo) ? 1.0 : fabs(up) < fabs(lo) ? -1.0 : 0.0;
}

bool jm_column_mirrors(const jaos_model *m, int64_t j, const double *sign)
{
    const double lo = fabs(m->col_lower[j]), up = fabs(m->col_upper[j]);
    if (lo != up)
        return lo > up;
    if (m->col_lower[j] == m->col_upper[j] && m->col_lower[j] != 0.0)
        return m->col_lower[j] < 0.0;
    if (m->col_cost[j] != 0.0)
        return m->col_cost[j] < 0.0;
    double sum = 0.0, first = 0.0;
    for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
        const double t = sign[m->a_index[k]] * m->a_value[k];
        sum += t;
        if (first == 0.0)
            first = t;
    }
    return sum != 0.0 ? sum < 0.0 : first < 0.0;
}

static bool mp_mark_kept(const jaos_model *m, bool *keep)
{
    bool shaped = m->num_sos > 0;
    for (int64_t j = 0; m->col_semi != nullptr && j < m->num_col; j++)
        if (m->col_semi[j]) {
            keep[j] = true;
            shaped = true;
        }
    for (int64_t i = 0; m->row_ind_col != nullptr && i < m->num_row; i++)
        if (m->row_ind_col[i] >= 0) {
            keep[m->row_ind_col[i]] = true;
            shaped = true;
        }
    return shaped;
}

typedef struct {
    int64_t *start, *col;
    double *val, *least, *most;
} mp_rows;

static void mp_rows_free(mp_rows *r)
{
    free(r->start); free(r->col); free(r->val); free(r->least); free(r->most);
}

static bool mp_rows_of(const mp_state *s, mp_rows *r)
{
    for (int64_t i = 0; i <= s->nr; i++)
        r->start[i] = 0;
    int64_t nz = 0;
    for (int64_t j = 0; j < s->nc; j++)
        for (int64_t t = 0; !s->col_gone[j] && t < s->col[j].n; t++)
            if (!s->row_gone[s->col[j].row[t]]) {
                r->start[s->col[j].row[t] + 1]++;
                nz++;
            }
    for (int64_t i = 0; i < s->nr; i++)
        r->start[i + 1] += r->start[i];
    free(r->col);
    free(r->val);
    r->col = jm_alloc_array(nz, sizeof *r->col);
    r->val = jm_alloc_array(nz, sizeof *r->val);
    if (r->col == nullptr || r->val == nullptr)
        return false;
    for (int64_t j = 0; j < s->nc; j++)
        for (int64_t t = 0; !s->col_gone[j] && t < s->col[j].n; t++) {
            const int64_t i = s->col[j].row[t];
            if (s->row_gone[i])
                continue;
            r->col[r->start[i]] = j;
            r->val[r->start[i]++] = s->col[j].val[t];
        }
    for (int64_t i = s->nr; i > 0; i--)
        r->start[i] = r->start[i - 1];
    r->start[0] = 0;
    return true;
}

static double mp_floor(double v)
{
    return floor(v + MIP_INT_TOL);
}

static void mp_clip(mp_state *s, int64_t j, double lo, double hi)
{
    if (s->integer[j]) {
        lo = isfinite(lo) ? 0.0 - mp_floor(0.0 - lo) : lo;
        hi = isfinite(hi) ? mp_floor(hi) : hi;
    }
    if (lo > s->lo[j])
        s->lo[j] = lo;
    if (hi < s->hi[j])
        s->hi[j] = hi;
}

typedef struct {
    double least, most;
    int64_t least_inf, most_inf;
} mp_span;

typedef struct {
    int64_t row, count, first;
    double most, most2, least, least2;
} mp_pack;

typedef struct {
    bool *packs;
    mp_pack *of;
    int64_t *owner;
    int64_t cost, cap;
} mp_packs;

static void mp_row_fix(mp_state *s, const mp_rows *r, int64_t i,
                       const mp_span *x, const int64_t *owner, int64_t *done)
{
    const int64_t b = r->start[i], e = r->start[i + 1];
    const double rl = s->rlo[i], ru = s->rhi[i];
    for (int64_t t = b; t < e; t++) {
        const int64_t j = r->col[t];
        if ((owner != nullptr && owner[t - b] >= 0) || !s->integer[j] ||
            s->lo[j] == s->hi[j] || !isfinite(s->lo[j]) || !isfinite(s->hi[j]))
            continue;
        const double a = r->val[t], span = fabs(a) * (s->hi[j] - s->lo[j]);
        const double from_up = (ru - x->least) / fabs(a);
        const double from_lo = (x->most - rl) / fabs(a);
        double lo = s->lo[j], hi = s->hi[j];
        if (x->least_inf == 0 && x->least + span > ru && mp_floor(from_up) <= 0.0 &&
            from_up > -MIP_INT_TOL) {
            lo = hi = a > 0.0 ? lo : hi;
        } else if (x->most_inf == 0 && x->most - span < rl &&
                   mp_floor(from_lo) <= 0.0 && from_lo > -MIP_INT_TOL) {
            lo = hi = a > 0.0 ? hi : lo;
        } else {
            continue;
        }
        s->lo[j] = lo;
        s->hi[j] = hi;
        (*done)++;
    }
}

static bool mp_row_step(mp_state *s, const mp_rows *r, int64_t i, int64_t *done)
{
    const int64_t b = r->start[i], e = r->start[i + 1];
    double least = 0.0, most = 0.0, size = 0.0;
    int64_t least_inf = 0, most_inf = 0;
    for (int64_t t = b; t < e; t++) {
        const double a = r->val[t], lo = s->lo[r->col[t]], hi = s->hi[r->col[t]];
        const double x = a > 0.0 ? a * lo : a * hi;
        const double y = a > 0.0 ? a * hi : a * lo;
        if (isfinite(x)) {
            least += x;
            size += fabs(x);
        } else {
            least_inf++;
        }
        if (isfinite(y)) {
            most += y;
            size += fabs(y);
        } else {
            most_inf++;
        }
    }
    r->least[i] = least_inf > 0 ? -HUGE_VAL : least;
    r->most[i] = most_inf > 0 ? HUGE_VAL : most;
    const double tol = 16.0 * DBL_EPSILON * fmax(1.0, size);
    const double rl = s->rlo[i], ru = s->rhi[i];
    if (r->least[i] > ru + 1e-6 * fmax(1.0, size) ||
        r->most[i] < rl - 1e-6 * fmax(1.0, size))
        return false;
    if (r->least[i] >= rl - tol && r->most[i] <= ru + tol) {
        s->row_gone[i] = true;
        s->rows++;
        (*done)++;
        return true;
    }
    if (e == b)
        return true;
    const bool low = r->least[i] >= ru - tol, high = r->most[i] <= rl + tol;
    if (low || high) {
        for (int64_t t = b; t < e; t++) {
            const int64_t j = r->col[t];
            const double v = (r->val[t] > 0.0) == low ? s->lo[j] : s->hi[j];
            s->lo[j] = s->hi[j] = v;
        }
        s->row_gone[i] = true;
        s->rows++;
        (*done)++;
        return true;
    }
    if (e - b == 1) {
        const int64_t j = r->col[b];
        const double a = r->val[b];
        const double x = rl / a, y = ru / a;
        const double lo0 = s->lo[j], hi0 = s->hi[j];
        mp_clip(s, j, a > 0.0 ? x : y, a > 0.0 ? y : x);
        if (s->lo[j] > s->hi[j]) {
            s->lo[j] = lo0;
            s->hi[j] = hi0;
            return false;
        }
        s->row_gone[i] = true;
        s->rows++;
        (*done)++;
        return true;
    }
    mp_row_fix(s, r, i, &(mp_span){ least, most, least_inf, most_inf },
               nullptr, done);
    return true;
}

static void mp_packs_free(mp_packs *p)
{
    free(p->packs); free(p->of); free(p->owner);
}

static bool mp_is_pack(const mp_state *s, const mp_rows *r, int64_t i)
{
    const int64_t b = r->start[i], e = r->start[i + 1];
    if (s->row_gone[i] || e - b < 2)
        return false;
    const double sign = r->val[b] > 0.0 ? 1.0 : -1.0;
    const double most = sign > 0.0 ? s->rhi[i] : 0.0 - s->rlo[i];
    if (!isfinite(most))
        return false;
    double one = HUGE_VAL, two = HUGE_VAL;
    for (int64_t t = b; t < e; t++) {
        const int64_t j = r->col[t];
        const double a = sign * r->val[t];
        if (!s->integer[j] || s->lo[j] < 0.0 || s->hi[j] > 1.0 || a <= 0.0)
            return false;
        if (a < one) {
            two = one;
            one = a;
        } else if (a < two) {
            two = a;
        }
    }
    return one + two > most + MIP_INT_TOL * fmax(1.0, one + two);
}

static bool mp_packs_of(const mp_state *s, const mp_rows *r, mp_packs *p)
{
    int64_t widest = 0;
    for (int64_t i = 0; i < s->nr; i++) {
        p->packs[i] = mp_is_pack(s, r, i);
        p->of[i].row = -1;
        if (r->start[i + 1] - r->start[i] > widest)
            widest = r->start[i + 1] - r->start[i];
    }
    free(p->owner);
    p->owner = jm_alloc_array(widest > 0 ? widest : 1, sizeof *p->owner);
    p->cost = 0;
    p->cap = MIP_PRESOLVE_PACKS * r->start[s->nr];
    return p->owner != nullptr;
}

static bool mp_row_packs(const mp_state *s, const mp_rows *r, mp_packs *p,
                         int64_t i)
{
    const int64_t b = r->start[i], e = r->start[i + 1];
    int64_t free_binaries = 0;
    for (int64_t t = b; t < e; t++) {
        const int64_t j = r->col[t];
        const bool binary = s->integer[j] && s->lo[j] == 0.0 && s->hi[j] == 1.0;
        p->owner[t - b] = binary ? -2 : -1;
        free_binaries += binary;
    }
    if (free_binaries < 2)
        return false;
    for (int64_t t = b; t < e && p->cost < p->cap; t++) {
        if (p->owner[t - b] != -2)
            continue;
        const mp_col *c = &s->col[r->col[t]];
        p->cost += 2 * c->n;
        for (int64_t q = 0; q < c->n; q++) {
            const int64_t k = c->row[q];
            if (k == i || !p->packs[k] || s->row_gone[k])
                continue;
            if (p->of[k].row != i)
                p->of[k] = (mp_pack){ .row = i, .first = -1 };
            p->of[k].count++;
        }
    }
    bool any = false;
    for (int64_t t = b; t < e; t++) {
        if (p->owner[t - b] != -2)
            continue;
        const mp_col *c = &s->col[r->col[t]];
        int64_t best = -1;
        for (int64_t q = 0; q < c->n; q++) {
            const int64_t k = c->row[q];
            if (p->of[k].row != i || p->of[k].count < 2 || k == i)
                continue;
            if (best < 0 || p->of[k].count > p->of[best].count ||
                (p->of[k].count == p->of[best].count && k < best))
                best = k;
        }
        p->owner[t - b] = best;
        any = any || best >= 0;
    }
    return any;
}

static void mp_lower_entry(mp_state *s, int64_t i, int64_t j, double was,
                           double now, double size, int64_t *done)
{
    if (!(fabs(was) - fabs(now) > MIP_TIGHTEN_MIN * fmax(1.0, size)))
        return;
    if (fabs(now) <= 16.0 * DBL_EPSILON * fmax(1.0, size)) {
        mp_remove(&s->col[j], i);
    } else {
        for (int64_t q = 0; q < s->col[j].n; q++)
            if (s->col[j].row[q] == i)
                s->col[j].val[q] = now;
    }
    s->entries++;
    (*done)++;
}

static mp_span mp_row_span(const mp_state *s, const mp_rows *r, mp_packs *p,
                           int64_t i, double *size)
{
    const int64_t b = r->start[i], e = r->start[i + 1];
    mp_span a = {0};
    *size = 0.0;
    for (int64_t t = b; t < e; t++) {
        const double v = r->val[t];
        const int64_t k = p->owner[t - b];
        *size += fabs(v);
        if (k >= 0) {
            mp_pack *const c = &p->of[k];
            if (c->first < 0)
                c->first = t;
            if (v > c->most) {
                c->most2 = c->most;
                c->most = v;
            } else if (v > c->most2) {
                c->most2 = v;
            }
            if (v < c->least) {
                c->least2 = c->least;
                c->least = v;
            } else if (v < c->least2) {
                c->least2 = v;
            }
            continue;
        }
        const double lo = s->lo[r->col[t]], hi = s->hi[r->col[t]];
        const double x = v > 0.0 ? v * lo : v * hi;
        const double y = v > 0.0 ? v * hi : v * lo;
        if (isfinite(x)) {
            a.least += x;
            *size += fabs(x);
        } else {
            a.least_inf++;
        }
        if (isfinite(y)) {
            a.most += y;
            *size += fabs(y);
        } else {
            a.most_inf++;
        }
    }
    for (int64_t t = b; t < e; t++) {
        const int64_t k = p->owner[t - b];
        if (k >= 0 && p->of[k].first == t) {
            a.least += p->of[k].least;
            a.most += p->of[k].most;
        }
    }
    return a;
}

static void mp_tighten_row(mp_state *s, const mp_rows *r, const mp_packs *p,
                           int64_t i, const mp_span *a, double size,
                           int64_t *done)
{
    const bool above = s->rhi[i] < INFINITY;
    if (above == (s->rlo[i] > -INFINITY) ||
        (above ? a->most_inf : a->least_inf) > 0)
        return;
    const double g = above ? 1.0 : -1.0;
    const double least = MIP_TIGHTEN_MIN * fmax(1.0, size);
    double side = above ? s->rhi[i] : 0.0 - s->rlo[i];
    double most = above ? a->most : 0.0 - a->least;
    const int64_t b = r->start[i], e = r->start[i + 1];
    for (int64_t t = b; t < e; t++) {
        const int64_t j = r->col[t];
        if (!s->integer[j] || s->lo[j] != 0.0 || s->hi[j] != 1.0)
            continue;
        const double v = g * r->val[t];
        const int64_t k = p != nullptr ? p->owner[t - b] : -1;
        double at1 = most - fmax(v, 0.0), at0 = at1;
        if (k >= 0) {
            const mp_pack *const c = &p->of[k];
            const double big = above ? c->most : 0.0 - c->least;
            const double next = above ? c->most2 : 0.0 - c->least2;
            at1 = most - big;
            at0 = at1 + (v == big ? next : big);
        }
        if (v < 0.0) {
            mp_lower_entry(s, i, j, g * v, g * fmin(0.0, side - at1), size,
                           done);
            continue;
        }
        const double d = side - at0;
        if (!(d > 2.0 * least) || at1 + v <= side + least)
            continue;
        mp_lower_entry(s, i, j, g * v, g * (v - d), size, done);
        side -= d;
        most -= d;
        if (above)
            s->rhi[i] = side;
        else
            s->rlo[i] = 0.0 - side;
        if (k >= 0)
            return;
    }
}

static mp_span mp_plain_span(const mp_state *s, const mp_rows *r, int64_t i,
                             double *size)
{
    mp_span a = {0};
    *size = 0.0;
    for (int64_t t = r->start[i]; t < r->start[i + 1]; t++) {
        const double v = r->val[t];
        const double lo = s->lo[r->col[t]], hi = s->hi[r->col[t]];
        const double x = v > 0.0 ? v * lo : v * hi;
        const double y = v > 0.0 ? v * hi : v * lo;
        if (isfinite(x))
            a.least += x;
        else
            a.least_inf++;
        if (isfinite(y))
            a.most += y;
        else
            a.most_inf++;
        *size += fabs(v) + (isfinite(x) ? fabs(x) : 0.0) +
                 (isfinite(y) ? fabs(y) : 0.0);
    }
    return a;
}

static bool mp_pack_step(mp_state *s, const mp_rows *r, mp_packs *p, int64_t i,
                         int64_t *done)
{
    if (p->packs[i])
        return true;
    if (p->cost >= p->cap || !mp_row_packs(s, r, p, i)) {
        double wide;
        const mp_span a = mp_plain_span(s, r, i, &wide);
        mp_tighten_row(s, r, nullptr, i, &a, wide, done);
        return true;
    }
    const int64_t before = *done;
    const int64_t b = r->start[i], e = r->start[i + 1];
    double size;
    const mp_span a = mp_row_span(s, r, p, i, &size);
    const double tol = 16.0 * DBL_EPSILON * fmax(1.0, size);
    const double rl = s->rlo[i], ru = s->rhi[i];
    const double wide = 1e-6 * fmax(1.0, size);
    if ((a.least_inf == 0 && a.least > ru + wide) ||
        (a.most_inf == 0 && a.most < rl - wide))
        return false;
    if ((rl == -INFINITY || (a.least_inf == 0 && a.least >= rl - tol)) &&
        (ru == INFINITY || (a.most_inf == 0 && a.most <= ru + tol))) {
        s->row_gone[i] = true;
        s->rows++;
        (*done)++;
        return true;
    }
    for (int64_t t = b; t < e; t++) {
        const int64_t k = p->owner[t - b];
        if (k < 0)
            continue;
        const int64_t j = r->col[t];
        const double v = r->val[t];
        const mp_pack *const c = &p->of[k];
        const double most = a.most - c->most, least = a.least - c->least;
        const double gap = tol + MIP_INT_TOL * fmax(1.0, fmax(c->most, fabs(v)) -
                                                             c->least);
        const bool no_one = (a.most_inf == 0 && most + v < rl - gap) ||
                            (a.least_inf == 0 && least + v > ru + gap);
        const double most0 = most + (v == c->most ? c->most2 : c->most);
        const double least0 = least + (v == c->least ? c->least2 : c->least);
        const bool no_zero = (a.most_inf == 0 && most0 < rl - gap) ||
                             (a.least_inf == 0 && least0 > ru + gap);
        if (no_one && no_zero)
            return false;
        if (no_one)
            s->hi[j] = 0.0;
        else if (no_zero)
            s->lo[j] = 1.0;
        else if (rl > -INFINITY && ru == INFINITY && v > 0.0 &&
                 a.least_inf == 0)
            mp_lower_entry(s, i, j, v, fmax(0.0, rl - least), size, done);
        else if (ru < INFINITY && rl == -INFINITY && v < 0.0 &&
                 a.most_inf == 0)
            mp_lower_entry(s, i, j, v, fmin(0.0, ru - most), size, done);
        else
            continue;
    }
    for (int64_t t = b; t < e; t++)
        *done += p->owner[t - b] >= 0 && s->lo[r->col[t]] == s->hi[r->col[t]];
    mp_row_fix(s, r, i, &a, p->owner, done);
    if (*done == before)
        mp_tighten_row(s, r, p, i, &a, size, done);
    return true;
}

static bool mp_start_at(const mp_state *s, int64_t j, double v)
{
    return s->start == nullptr || fabs(s->start[j] - v) <= MIP_INT_TOL;
}

static bool mp_push(mp_state *s, int64_t keep, int64_t drop, double mul,
                    double add)
{
    if (!JM_GROW(s->sub, s->sub_cap, s->nsub + 1))
        return false;
    s->sub[s->nsub++] = (mp_sub){
        .keep = keep, .drop = drop, .mul = mul, .add = add };
    s->col_gone[drop] = true;
    return true;
}

static bool mp_whole(double v);

static bool mp_whole_row(const mp_state *s, const mp_rows *r, int64_t i,
                         int64_t j)
{
    if ((isfinite(s->rlo[i]) && !mp_whole(s->rlo[i])) ||
        (isfinite(s->rhi[i]) && !mp_whole(s->rhi[i])))
        return false;
    for (int64_t t = r->start[i]; t < r->start[i + 1]; t++)
        if (r->col[t] != j && (!s->integer[r->col[t]] || !mp_whole(r->val[t])))
            return false;
    return true;
}

static bool mp_singletons(mp_state *s, const mp_rows *r, int64_t *done,
                          int64_t *work)
{
    int64_t others = 0;
    for (int64_t i = 0; i < s->nr; i++)
        s->dirty[i] = false;
    for (int64_t j = 0; j < s->nc; j++)
        others += !s->col_gone[j] &&
                  (!s->integer[j] || s->hi[j] - s->lo[j] > 1.0);
    for (int64_t j = 0; j < s->nc; j++) {
        if (s->col_gone[j])
            continue;
        const mp_col *c = &s->col[j];
        *work += c->n + 1;
        int64_t i = -1, live = 0;
        double a = 0.0;
        for (int64_t t = 0; t < c->n; t++)
            if (!s->row_gone[c->row[t]]) {
                live++;
                i = c->row[t];
                a = c->val[t];
            }
        if (live != 1 || s->dirty[i] || a == 0.0 ||
            (s->cost[j] != 0.0 &&
             (others < 2 || s->rlo[i] != s->rhi[i] || isfinite(s->lo[j]) ||
              isfinite(s->hi[j]))))
            continue;
        if (s->integer[j]) {
            *work += r->start[i + 1] - r->start[i];
            if (fabs(a) != 1.0 || !mp_whole_row(s, r, i, j))
                continue;
        }
        if (s->cost[j] != 0.0) {
            const double k = s->cost[j] / a;
            for (int64_t t = r->start[i]; t < r->start[i + 1]; t++)
                if (r->col[t] != j)
                    s->cost[r->col[t]] -= k * r->val[t];
            s->offset += k * s->rlo[i];
            s->cost[j] = 0.0;
            s->costed++;
        }
        const double l = s->lo[j], u = s->hi[j];
        const double rl = s->rlo[i], ru = s->rhi[i];
        const double up = a > 0.0 ? u : l, down = a > 0.0 ? l : u;
        const double nl = isfinite(rl) && isfinite(up) ? rl - a * up : -INFINITY;
        const double nu = isfinite(ru) && isfinite(down) ? ru - a * down : INFINITY;
        const int64_t b = r->start[i], e = r->start[i + 1];
        const int64_t had = s->lone_nz_cap;
        if (!JM_GROW(s->lone, s->lone_cap, s->nlone + 1) ||
            !JM_GROW(s->lone_col, s->lone_nz_cap, s->lone_nz + (e - b) + 1))
            return false;
        if (s->lone_nz_cap != had) {
            double *v = realloc(s->lone_val,
                                (size_t)s->lone_nz_cap * sizeof *v);
            if (v == nullptr)
                return false;
            s->lone_val = v;
        }
        const int64_t from = s->lone_nz;
        for (int64_t t = b; t < e; t++)
            if (r->col[t] != j) {
                s->lone_col[s->lone_nz] = r->col[t];
                s->lone_val[s->lone_nz++] = r->val[t];
            }
        *work += e - b;
        s->lone[s->nlone] = (mp_lone){ from, s->lone_nz - from, a, l, u, rl, ru };
        if (!mp_push(s, -2 - s->nlone, j, 0.0, 0.0))
            return false;
        s->nlone++;
        s->rlo[i] = nl;
        s->rhi[i] = nu;
        s->col[j].n = 0;
        s->dirty[i] = true;
        if (!isfinite(nl) && !isfinite(nu)) {
            s->row_gone[i] = true;
            s->rows++;
        }
        s->singles++;
        (*done)++;
    }
    return true;
}

static bool mp_fix(mp_state *s, int64_t j, double v)
{
    for (int64_t t = 0; t < s->col[j].n; t++) {
        const int64_t i = s->col[j].row[t];
        s->rlo[i] -= s->col[j].val[t] * v;
        s->rhi[i] -= s->col[j].val[t] * v;
    }
    s->offset += s->cost[j] * v;
    s->fixed++;
    return mp_push(s, -1, j, 0.0, v);
}

static int mp_best_side(const mp_state *s, int64_t j, double cost, double *v)
{
    bool down = cost >= 0.0, up = cost <= 0.0;
    for (int64_t t = 0; t < s->col[j].n && (down || up); t++) {
        const int64_t i = s->col[j].row[t];
        if (s->row_gone[i])
            continue;
        const bool rises = s->col[j].val[t] > 0.0;
        const bool below = isfinite(s->rlo[i]), above = isfinite(s->rhi[i]);
        down = down && !(rises ? below : above);
        up = up && !(rises ? above : below);
    }
    if (down && isfinite(s->lo[j]) && mp_start_at(s, j, s->lo[j])) {
        *v = s->lo[j];
        return 1;
    }
    if (up && isfinite(s->hi[j]) && mp_start_at(s, j, s->hi[j])) {
        *v = s->hi[j];
        return 1;
    }
    return 0;
}

static double mp_row_rest(const mp_state *s, const mp_rows *r, int64_t i,
                          int64_t j, bool least, bool deep, int64_t *work);

static double mp_end_of(const mp_state *s, const mp_rows *r, int64_t j,
                        bool up, bool deep, int64_t *work)
{
    double end = up ? s->hi[j] : s->lo[j];
    if (isfinite(end) || !deep)
        return end;
    for (int64_t t = 0; t < s->col[j].n; t++) {
        const int64_t i = s->col[j].row[t];
        const double a = s->col[j].val[t];
        const bool top = (a > 0.0) == up;
        const double side = top ? s->rhi[i] : s->rlo[i];
        if (s->row_gone[i] || !isfinite(side))
            continue;
        const double v = (side - mp_row_rest(s, r, i, j, top, false, work)) / a;
        end = up ? fmin(end, v) : fmax(end, v);
    }
    return end;
}

static double mp_row_rest(const mp_state *s, const mp_rows *r, int64_t i,
                          int64_t j, bool least, bool deep, int64_t *work)
{
    double sum = 0.0;
    *work += r->start[i + 1] - r->start[i];
    for (int64_t t = r->start[i]; t < r->start[i + 1]; t++) {
        const int64_t k = r->col[t];
        const double a = r->val[t];
        if (k == j)
            continue;
        const double end = mp_end_of(s, r, k, (a > 0.0) != least, deep, work);
        if (!isfinite(end))
            return least ? -INFINITY : INFINITY;
        sum += a * end;
    }
    return sum;
}

static void mp_ends(mp_state *s, const mp_rows *r, double sigma, int64_t *done,
                    int64_t *work)
{
    const int64_t cap = *work + MIP_PRESOLVE_ENDS * r->start[s->nr];
    for (int64_t j = 0; j < s->nc && *work < cap; j++) {
        if (s->col_gone[j] || !s->integer[j] || !(s->hi[j] - s->lo[j] > 1.0))
            continue;
        const double cost = sigma * s->cost[j];
        for (int up = 0; up < 2; up++) {
            if (up ? cost > 0.0 : cost < 0.0)
                continue;
            double need = up ? s->hi[j] : s->lo[j];
            bool ok = true;
            for (int64_t t = 0; t < s->col[j].n && ok; t++) {
                const int64_t i = s->col[j].row[t];
                const double a = s->col[j].val[t];
                const bool low = (a > 0.0) == !up;
                const double side = low ? s->rlo[i] : s->rhi[i];
                if (s->row_gone[i] || !isfinite(side))
                    continue;
                const double rest = mp_row_rest(s, r, i, j, low, true, work);
                ok = isfinite(rest);
                need = up ? fmin(need, (side - rest) / a)
                          : fmax(need, (side - rest) / a);
            }
            if (!ok || !isfinite(need))
                continue;
            const double slip = 1e-12 * (1.0 + fabs(need));
            const double v = up ? floor(need + slip) : ceil(need - slip);
            if (up ? !(v > s->lo[j]) : !(v < s->hi[j]))
                continue;
            if (s->start != nullptr &&
                (up ? s->start[j] < v : s->start[j] > v))
                continue;
            if (up)
                s->lo[j] = v;
            else
                s->hi[j] = v;
            s->ended++;
            (*done)++;
        }
    }
}

static bool mp_columns(mp_state *s, double sigma, bool dual, int64_t *done,
                       int64_t *work)
{
    for (int64_t j = 0; j < s->nc; j++) {
        if (s->col_gone[j])
            continue;
        double v = s->lo[j];
        if (s->lo[j] != s->hi[j]) {
            if (!dual || mp_best_side(s, j, sigma * s->cost[j], &v) == 0)
                continue;
            s->dominated++;
        }
        *work += s->col[j].n + 1;
        if (!mp_fix(s, j, v))
            return false;
        (*done)++;
    }
    return true;
}

static bool mp_whole(double v)
{
    return v == jm_round(v) && fabs(v) <= 1e9;
}

static bool mp_expresses(const mp_state *s, int64_t p, int64_t q, double mul,
                         double add)
{
    if (s->integer[q])
        return s->integer[p] && mp_whole(mul) && mp_whole(add);
    return fabs(mul) <= MIP_PRESOLVE_RATIO && fabs(mul) * MIP_PRESOLVE_RATIO >= 1.0;
}

static bool mp_equations(mp_state *s, const mp_rows *r, int64_t *done,
                         int64_t *work)
{
    for (int64_t j = 0; j < s->nc; j++)
        s->used[j] = false;
    for (int64_t i = 0; i < s->nr; i++)
        s->dirty[i] = false;
    for (int64_t i = 0; i < s->nr; i++) {
        const int64_t b = r->start[i];
        if (s->row_gone[i] || s->dirty[i] || r->start[i + 1] - b != 2 ||
            s->rlo[i] != s->rhi[i] || !isfinite(s->rlo[i]))
            continue;
        int64_t p = r->col[b], q = r->col[b + 1];
        double a = r->val[b], d = r->val[b + 1];
        if (s->used[p] || s->used[q] || s->col_gone[p] || s->col_gone[q])
            continue;
        if (s->integer[p] == s->integer[q] ? s->col[p].n < s->col[q].n
                                           : s->integer[q]) {
            const int64_t t = p; p = q; q = t;
            const double v = a; a = d; d = v;
        }
        const double c = s->rlo[i];
        if (!mp_expresses(s, p, q, 0.0 - a / d, c / d)) {
            if (s->integer[p] != s->integer[q] ||
                !mp_expresses(s, q, p, 0.0 - d / a, c / a))
                continue;
            const int64_t t = p; p = q; q = t;
            const double v = a; a = d; d = v;
        }
        const double mul = 0.0 - a / d, add = c / d;
        const double x = (s->lo[q] - add) / mul, y = (s->hi[q] - add) / mul;
        const double lo0 = s->lo[p], hi0 = s->hi[p];
        mp_clip(s, p, mul > 0.0 ? x : y, mul > 0.0 ? y : x);
        if (!(s->lo[p] <= s->hi[p])) {
            s->lo[p] = lo0;
            s->hi[p] = hi0;
            continue;
        }
        for (int64_t t = 0; t < s->col[q].n; t++) {
            const int64_t k = s->col[q].row[t];
            const double v = s->col[q].val[t];
            if (k == i || s->row_gone[k])
                continue;
            s->rlo[k] -= v * add;
            s->rhi[k] -= v * add;
            if (!mp_add(&s->col[p], k, v * mul))
                return false;
            s->dirty[k] = true;
        }
        mp_remove(&s->col[p], i);
        s->offset += s->cost[q] * add;
        s->cost[p] += s->cost[q] * mul;
        *work += s->col[p].n + s->col[q].n;
        s->row_gone[i] = true;
        s->used[p] = s->used[q] = true;
        s->equations++;
        if (!mp_push(s, p, q, mul, add))
            return false;
        (*done)++;
    }
    return true;
}

static bool mp_follows(const mp_state *s, int64_t i, int64_t j, bool up,
                       double cost)
{
    if (up ? cost > 0.0 : cost < 0.0)
        return false;
    for (int64_t t = 0; t < s->col[j].n; t++) {
        const int64_t k = s->col[j].row[t];
        if (k == i || s->row_gone[k])
            continue;
        if (isfinite((s->col[j].val[t] > 0.0) == up ? s->rhi[k] : s->rlo[k]))
            return false;
    }
    return true;
}

static int64_t mp_follow_row(mp_state *s, const mp_rows *r, int64_t i,
                             bool above, double sigma, int64_t *work)
{
    const int64_t b = r->start[i], e = r->start[i + 1];
    const double sg = above ? 1.0 : -1.0;
    const double side = above ? s->rhi[i] : 0.0 - s->rlo[i];
    if (!isfinite(side))
        return 0;
    double least = 0.0, most = 0.0, size = fabs(side);
    for (int64_t t = b; t < e; t++) {
        const int64_t j = r->col[t];
        const double a = sg * r->val[t];
        const double x = a * s->lo[j], y = a * s->hi[j];
        if (!isfinite(x) || !isfinite(y))
            return 0;
        least += fmin(x, y);
        most += fmax(x, y);
        size += fmax(fabs(x), fabs(y));
    }
    *work += e - b;
    const double tol = 16.0 * DBL_EPSILON * fmax(1.0, size);
    int64_t took = 0;
    for (int64_t h = b; h < e && took == 0; h++) {
        const int64_t y = r->col[h];
        const double c = fabs(r->val[h]);
        if (!s->integer[y] || s->used[y] || s->col_gone[y] || s->hi[y] - s->lo[y] != 1.0 ||
            c < most - side - tol || c < side - least - tol)
            continue;
        const bool on_up = sg * r->val[h] < 0.0;
        const bool held = s->rlo[i] == s->rhi[i] &&
                          c <= most - side + tol && c <= side - least + tol;
        for (int64_t t = b; t < e; t++) {
            const int64_t j = r->col[t];
            if (j == y || s->used[j] || s->col_gone[j] || s->lo[j] == s->hi[j])
                continue;
            const bool up = sg * r->val[t] > 0.0;
            *work += s->col[j].n + 1;
            if (!held && !mp_follows(s, i, j, up, sigma * s->cost[j]))
                continue;
            const double span = up ? s->hi[j] - s->lo[j] : s->lo[j] - s->hi[j];
            const double near = up ? s->lo[j] : s->hi[j];
            const double mul = on_up ? span : 0.0 - span;
            const double add = near - mul * (on_up ? s->lo[y] : s->hi[y]);
            if (!mp_expresses(s, y, j, mul, add) ||
                (s->start != nullptr &&
                 !(fabs(mul * s->start[y] + add - s->start[j]) <= MIP_INT_TOL)))
                continue;
            for (int64_t q = 0; q < s->col[j].n; q++) {
                const int64_t k = s->col[j].row[q];
                const double v = s->col[j].val[q];
                if (s->row_gone[k])
                    continue;
                s->rlo[k] -= v * add;
                s->rhi[k] -= v * add;
                *work += s->col[y].n;
                if (!mp_add(&s->col[y], k, v * mul))
                    return -1;
                s->dirty[k] = true;
            }
            s->offset += s->cost[j] * add;
            s->cost[y] += s->cost[j] * mul;
            if (!mp_push(s, y, j, mul, add))
                return -1;
            took++;
        }
        if (took > 0)
            s->used[y] = true;
    }
    return took;
}

static bool mp_followers(mp_state *s, const mp_rows *r, double sigma,
                         int64_t *done, int64_t *work)
{
    for (int64_t j = 0; j < s->nc; j++)
        s->used[j] = false;
    for (int64_t i = 0; i < s->nr; i++)
        s->dirty[i] = false;
    *work += s->nc + s->nr;
    for (int64_t i = 0; i < s->nr; i++)
        for (int pass = 0; pass < 2; pass++) {
            if (s->row_gone[i] || s->dirty[i] ||
                r->start[i + 1] - r->start[i] < 2)
                continue;
            const int64_t got = mp_follow_row(s, r, i, pass == 0, sigma, work);
            if (got < 0)
                return false;
            s->followers += got;
            *done += got;
        }
    return true;
}

typedef struct {
    uint64_t hash;
    double cost;
    int64_t col;
} mp_key;

static int mp_key_order(const void *a, const void *b)
{
    const mp_key *const x = a, *const y = b;
    if (x->hash != y->hash)
        return x->hash < y->hash ? -1 : 1;
    if (x->cost != y->cost)
        return x->cost < y->cost ? -1 : 1;
    return (x->col > y->col) - (x->col < y->col);
}

static uint64_t mp_mix(uint64_t h)
{
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    h *= 0xc4ceb9fe1a85ec53ULL;
    return h ^ (h >> 33);
}

static bool mp_takes_over(const mp_state *s, const mp_rows *r, int64_t j,
                          int64_t k, const double *of_j)
{
    if (s->integer[j] && !s->integer[k])
        return false;
    int64_t n = 0;
    bool apart = !isfinite(s->hi[j]);
    const double step = s->integer[k] ? 1.0 : 0.0;
    for (int64_t t = 0; t < s->col[k].n; t++) {
        const int64_t i = s->col[k].row[t];
        const double a = s->col[k].val[t];
        if (s->row_gone[i])
            continue;
        if (of_j[i] != a)
            return false;
        n++;
        const double both = fabs(a) * (s->hi[j] - s->lo[j] + step);
        const double tol = 1e-6 * fmax(1.0, fabs(a));
        if (step > 0.0 && s->hi[k] - s->lo[k] == 1.0 &&
            s->hi[j] - s->lo[j] == 1.0 &&
            (a > 0.0 ? r->least[i] + both > s->rhi[i] + tol
                     : r->most[i] - both < s->rlo[i] - tol))
            apart = true;
    }
    int64_t of = 0;
    for (int64_t t = 0; t < s->col[j].n; t++)
        of += !s->row_gone[s->col[j].row[t]];
    return apart && n == of;
}

static bool mp_twins(mp_state *s, const mp_rows *r, double sigma, int64_t *done,
                     int64_t *work)
{
    mp_key *const key = jm_alloc_array(s->nc, sizeof *key);
    double *const of_j = jm_calloc_array(s->nr, sizeof *of_j);
    bool ok = key != nullptr && of_j != nullptr;
    int64_t n = 0;
    for (int64_t j = 0; ok && j < s->nc; j++) {
        if (s->col_gone[j] || s->lo[j] == s->hi[j] || s->col[j].n == 0)
            continue;
        uint64_t h = 0;
        for (int64_t t = 0; t < s->col[j].n; t++) {
            if (s->row_gone[s->col[j].row[t]])
                continue;
            uint64_t bits;
            memcpy(&bits, &s->col[j].val[t], sizeof bits);
            h += mp_mix(bits + mp_mix((uint64_t)s->col[j].row[t] + 1));
        }
        key[n++] = (mp_key){ h, sigma * s->cost[j], j };
        *work += s->col[j].n + 1;
    }
    if (ok && n > 1)
        qsort(key, (size_t)n, sizeof *key, mp_key_order);
    for (int64_t a = 0; ok && a < n;) {
        int64_t b = a + 1;
        while (b < n && key[b].hash == key[a].hash)
            b++;
        for (int64_t g = a; ok && g + 1 < b && g < a + 4; g++) {
            const int64_t j = key[g].col;
            if (s->lo[j] == s->hi[j])
                continue;
            for (int64_t t = 0; t < s->col[j].n; t++)
                of_j[s->col[j].row[t]] = s->col[j].val[t];
            for (int64_t h = g + 1; h < b; h++) {
                const int64_t k = key[h].col;
                *work += s->col[k].n;
                if (s->lo[k] == s->hi[k] || !isfinite(s->lo[k]) ||
                    !mp_start_at(s, k, s->lo[k]) ||
                    !mp_takes_over(s, r, j, k, of_j))
                    continue;
                s->hi[k] = s->lo[k];
                s->dominated++;
                (*done)++;
            }
            for (int64_t t = 0; t < s->col[j].n; t++)
                of_j[s->col[j].row[t]] = 0.0;
        }
        a = b;
    }
    free(key);
    free(of_j);
    return ok;
}

typedef struct {
    int64_t col, lit, group;
    double v;
    bool upper;
} mp_bound;

static int mp_bound_order(const void *pa, const void *pb)
{
    const mp_bound *const p = pa, *const q = pb;
    if (p->col != q->col)
        return p->col < q->col ? -1 : 1;
    if (p->upper != q->upper)
        return p->upper ? 1 : -1;
    if (p->v != q->v)
        return (p->v < q->v) == p->upper ? -1 : 1;
    return (p->lit > q->lit) - (p->lit < q->lit);
}

typedef struct {
    mp_bound *b;
    int64_t n, cap;
    int64_t *start, *lit;
    int64_t rows, start_cap, nz, lit_cap;
} mp_bounds;

static bool mp_row_bounds(const mp_state *s, const mp_rows *r,
                          const mp_packs *p, int64_t i, const mp_span *a,
                          double size, mp_bounds *o)
{
    const int64_t b = r->start[i], e = r->start[i + 1];
    const double tol = 16.0 * DBL_EPSILON * fmax(1.0, size);
    for (int64_t t = b; t < e; t++) {
        const int64_t j = r->col[t], k = p->owner[t - b];
        const double v = r->val[t];
        if (!s->integer[j] || s->lo[j] != 0.0 || s->hi[j] != 1.0)
            continue;
        const double least = a->least + v - (k >= 0 ? p->of[k].least : fmin(0.0, v));
        const double most = a->most + v - (k >= 0 ? p->of[k].most : fmax(0.0, v));
        for (int64_t q = b; q < e; q++) {
            const int64_t c = r->col[q];
            const double d = r->val[q];
            if (s->integer[c] || s->lo[c] == s->hi[c])
                continue;
            for (int side = 0; side < 2; side++) {
                const double edge = side == 0 ? s->rlo[i] : s->rhi[i];
                const double own = (d > 0.0) == (side == 0) ? s->hi[c] : s->lo[c];
                const int64_t open = side == 0 ? a->most_inf : a->least_inf;
                if (!isfinite(edge) || open != (isinf(own) ? 1 : 0))
                    continue;
                const double all = side == 0 ? most : least;
                const double rest = isinf(own) ? all : all - d * own;
                const double slack = prop_window(edge, rest, d) + tol / fabs(d);
                const bool upper = (d > 0.0) == (side == 1);
                const double x = (edge - rest) / d + (upper ? slack : -slack);
                if (upper ? x >= s->hi[c] : x <= s->lo[c])
                    continue;
                if (!JM_GROW(o->b, o->cap, o->n + 1))
                    return false;
                o->b[o->n++] = (mp_bound){ c, j, -1, x, upper };
            }
        }
    }
    return true;
}

static int64_t mp_shared_pack(const mp_state *s, mp_packs *p, int64_t stamp,
                              int64_t j, bool count)
{
    const mp_col *const c = &s->col[j];
    int64_t best = -1;
    for (int64_t q = 0; q < c->n; q++) {
        const int64_t k = c->row[q];
        if (!p->packs[k] || s->row_gone[k])
            continue;
        if (count) {
            if (p->of[k].row != stamp)
                p->of[k] = (mp_pack){ .row = stamp };
            p->of[k].count++;
        }
        if (best < 0 || p->of[k].count > p->of[best].count ||
            (p->of[k].count == p->of[best].count && k < best))
            best = k;
    }
    return best;
}

static bool mp_new_pack(const mp_state *s, mp_packs *p, int64_t *stamp,
                        const mp_bound *low, int64_t nlow, int64_t glow,
                        const mp_bound *up, int64_t nup, int64_t gup,
                        mp_bounds *o)
{
    if (!JM_GROW(o->lit, o->lit_cap, o->nz + nlow + nup) ||
        !JM_GROW(o->start, o->start_cap, o->rows + 2))
        return false;
    const int64_t from = o->nz;
    int64_t n = from, most = 0;
    (*stamp)++;
    for (int side = 0; side < 2; side++)
        for (int64_t t = 0; t < (side == 0 ? nlow : nup); t++) {
            const mp_bound *const b = side == 0 ? &low[t] : &up[t];
            if (b->group != (side == 0 ? glow : gup))
                continue;
            const int64_t k = mp_shared_pack(s, p, *stamp, b->lit, true);
            p->cost += s->col[b->lit].n;
            if (k >= 0 && p->of[k].count > most)
                most = p->of[k].count;
            o->lit[n++] = b->lit;
        }
    if (most >= n - from)
        return true;
    o->start[o->rows++] = from;
    o->start[o->rows] = n;
    o->nz = n;
    return true;
}

static bool mp_column_packs(const mp_state *s, mp_packs *p, int64_t *stamp,
                            mp_bound *low, int64_t nlow, mp_bound *up,
                            int64_t nup, mp_bounds *o)
{
    for (int side = 0; side < 2; side++) {
        mp_bound *const b = side == 0 ? low : up;
        const int64_t n = side == 0 ? nlow : nup;
        (*stamp)++;
        for (int64_t t = 0; t < n; t++) {
            mp_shared_pack(s, p, *stamp, b[t].lit, true);
            p->cost += 2 * s->col[b[t].lit].n;
        }
        for (int64_t t = 0; t < n; t++) {
            const int64_t k = mp_shared_pack(s, p, *stamp, b[t].lit, false);
            b[t].group = k >= 0 && p->of[k].count > 1 ? k : -2 - t;
        }
    }
    for (int64_t t = 0; t < nlow; t++) {
        int64_t next = t + 1;
        while (next < nlow && low[next].group != low[t].group)
            next++;
        for (int64_t q = 0; q < nup && up[q].v < low[t].v; q++) {
            int64_t first = 0;
            while (up[first].group != up[q].group)
                first++;
            p->cost += first + 1;
            if (p->cost >= p->cap)
                return true;
            if (first != q)
                continue;
            int64_t end = q;
            for (int64_t u = q; u < nup && up[u].v < low[t].v; u++)
                if (up[u].group == up[q].group)
                    end = u;
            if (next < nlow && up[end].v < low[next].v)
                continue;
            if (!mp_new_pack(s, p, stamp, low, t + 1, low[t].group, up, end + 1,
                             up[q].group, o))
                return false;
        }
    }
    return true;
}

static int64_t mp_bound_once(mp_state *s, mp_bound *b, int64_t n)
{
    int64_t w = 0;
    for (int64_t t = 0; t < n; t++) {
        if (s->used[b[t].lit])
            continue;
        s->used[b[t].lit] = true;
        b[w++] = b[t];
    }
    for (int64_t t = 0; t < w; t++)
        s->used[b[t].lit] = false;
    return w;
}

static int mp_bound_packs(mp_state *s, mp_rows *r, mp_packs *p, int64_t *work)
{
    if (!mp_rows_of(s, r) || !mp_packs_of(s, r, p))
        return -1;
    mp_bounds o = {0};
    int64_t live = 0, stamp = s->nr;
    bool ok = true;
    for (int64_t j = 0; j < s->nc; j++)
        s->used[j] = false;
    for (int64_t i = 0; i < s->nr && ok && p->cost < p->cap; i++) {
        if (s->row_gone[i])
            continue;
        live++;
        const int64_t b = r->start[i], e = r->start[i + 1];
        int64_t bins = 0, conts = 0;
        for (int64_t t = b; t < e; t++) {
            const int64_t j = r->col[t];
            bins += s->integer[j] && s->lo[j] == 0.0 && s->hi[j] == 1.0;
            conts += !s->integer[j] && s->lo[j] < s->hi[j];
        }
        if (bins == 0 || conts == 0 || bins * conts > MIP_PRESOLVE_PACKS * (e - b))
            continue;
        p->cost += bins * conts;
        mp_row_packs(s, r, p, i);
        double size;
        const mp_span a = mp_row_span(s, r, p, i, &size);
        ok = mp_row_bounds(s, r, p, i, &a, size, &o);
    }
    if (ok && o.n > 1)
        qsort(o.b, (size_t)o.n, sizeof *o.b, mp_bound_order);
    for (int64_t b = 0; ok && b < o.n && p->cost < p->cap;) {
        int64_t mid = b, e = b;
        while (e < o.n && o.b[e].col == o.b[b].col)
            mid += !o.b[e++].upper;
        if (mid > b && mid < e) {
            const int64_t nlow = mp_bound_once(s, o.b + b, mid - b);
            const int64_t nup = mp_bound_once(s, o.b + mid, e - mid);
            ok = mp_column_packs(s, p, &stamp, o.b + b, nlow, o.b + mid, nup,
                                 &o);
        }
        b = e;
    }
    *work += p->cost + r->start[s->nr];
    if (ok && o.rows > 0 && o.rows <= live) {
        const int64_t nr = s->nr + o.rows;
        double *lo = jm_realloc_array(s->rlo, nr, sizeof *lo);
        s->rlo = lo != nullptr ? lo : s->rlo;
        double *hi = jm_realloc_array(s->rhi, nr, sizeof *hi);
        s->rhi = hi != nullptr ? hi : s->rhi;
        bool *gone = jm_realloc_array(s->row_gone, nr, sizeof *gone);
        s->row_gone = gone != nullptr ? gone : s->row_gone;
        ok = lo != nullptr && hi != nullptr && gone != nullptr;
        for (int64_t k = 0; k < o.rows && ok; k++) {
            s->rlo[s->nr] = -INFINITY;
            s->rhi[s->nr] = 1.0;
            s->row_gone[s->nr] = false;
            for (int64_t t = o.start[k]; t < o.start[k + 1] && ok; t++)
                ok = mp_add(&s->col[o.lit[t]], s->nr, 1.0);
            s->nr++;
            s->packed++;
        }
    }
    free(o.b); free(o.start); free(o.lit);
    return ok ? 0 : -1;
}

typedef struct {
    int64_t col;
    double lo, hi;
} mp_was;

typedef struct {
    double *least, *most, *span, *tol, *sleast, *smost;
    int64_t *nleast, *nmost, *snl, *snm, *queue, *trow, *seen;
    bool *inq;
    mp_was *trail;
    int64_t head, count, ntr, ntc, tcap, stamp, spent;
    bool every;
    double *blo, *bhi;
    int64_t *bseen, *blist;
    int64_t nboth, bstamp;
} mp_prober;

static void mp_prober_free(mp_prober *p)
{
    free(p->least); free(p->most); free(p->span); free(p->tol);
    free(p->sleast); free(p->smost); free(p->nleast); free(p->nmost);
    free(p->snl); free(p->snm); free(p->queue); free(p->trow);
    free(p->seen); free(p->inq); free(p->trail);
    free(p->blo); free(p->bhi); free(p->bseen); free(p->blist);
}

static bool mp_prober_open(mp_prober *p, int64_t nr)
{
    p->least = jm_alloc_array(nr, sizeof *p->least);
    p->most = jm_alloc_array(nr, sizeof *p->most);
    p->span = jm_alloc_array(nr, sizeof *p->span);
    p->tol = jm_alloc_array(nr, sizeof *p->tol);
    p->sleast = jm_alloc_array(nr, sizeof *p->sleast);
    p->smost = jm_alloc_array(nr, sizeof *p->smost);
    p->nleast = jm_alloc_array(nr, sizeof *p->nleast);
    p->nmost = jm_alloc_array(nr, sizeof *p->nmost);
    p->snl = jm_alloc_array(nr, sizeof *p->snl);
    p->snm = jm_alloc_array(nr, sizeof *p->snm);
    p->queue = jm_alloc_array(nr, sizeof *p->queue);
    p->trow = jm_alloc_array(nr, sizeof *p->trow);
    p->seen = jm_calloc_array(nr, sizeof *p->seen);
    p->inq = jm_calloc_array(nr, sizeof *p->inq);
    return p->least != nullptr && p->most != nullptr && p->span != nullptr &&
           p->tol != nullptr && p->sleast != nullptr && p->smost != nullptr &&
           p->nleast != nullptr && p->nmost != nullptr && p->snl != nullptr &&
           p->snm != nullptr && p->queue != nullptr && p->trow != nullptr &&
           p->seen != nullptr && p->inq != nullptr;
}

static void mp_term(double a, double lo, double hi, double *x, double *y)
{
    *x = a > 0.0 ? a * lo : a * hi;
    *y = a > 0.0 ? a * hi : a * lo;
}

static void mp_probe_row(const mp_state *s, const mp_rows *r, mp_prober *p,
                         int64_t i)
{
    double least = 0.0, most = 0.0, size = 0.0, span = 0.0;
    int64_t nl = 0, nm = 0;
    for (int64_t t = r->start[i]; t < r->start[i + 1]; t++) {
        const int64_t j = r->col[t];
        double x, y;
        mp_term(r->val[t], s->lo[j], s->hi[j], &x, &y);
        if (isfinite(x)) {
            least += x;
            size += fabs(x);
        } else {
            nl++;
        }
        if (isfinite(y)) {
            most += y;
            size += fabs(y);
        } else {
            nm++;
        }
        if ((p->every || s->integer[j]) && s->lo[j] < s->hi[j])
            span = fmax(span, isfinite(x) && isfinite(y) ? y - x : HUGE_VAL);
    }
    p->least[i] = least;
    p->most[i] = most;
    p->nleast[i] = nl;
    p->nmost[i] = nm;
    p->span[i] = span;
    p->tol[i] = MIP_PRESOLVE_PROBE_TOL * fmax(1.0, size);
}

static bool mp_probe_set(mp_state *s, mp_prober *p, int64_t j, double lo,
                         double hi, bool trail)
{
    if (trail) {
        if (!JM_GROW(p->trail, p->tcap, p->ntc + 1))
            return false;
        p->trail[p->ntc++] = (mp_was){ j, s->lo[j], s->hi[j] };
    }
    const double lo0 = s->lo[j], hi0 = s->hi[j];
    s->lo[j] = lo;
    s->hi[j] = hi;
    const mp_col *c = &s->col[j];
    p->spent += c->n;
    for (int64_t t = 0; t < c->n; t++) {
        const int64_t i = c->row[t];
        if (s->row_gone[i])
            continue;
        if (trail && p->seen[i] != p->stamp) {
            p->seen[i] = p->stamp;
            p->trow[p->ntr++] = i;
            p->sleast[i] = p->least[i];
            p->smost[i] = p->most[i];
            p->snl[i] = p->nleast[i];
            p->snm[i] = p->nmost[i];
        }
        double x0, y0, x1, y1;
        mp_term(c->val[t], lo0, hi0, &x0, &y0);
        mp_term(c->val[t], lo, hi, &x1, &y1);
        if (isfinite(x0))
            p->least[i] -= x0;
        else
            p->nleast[i]--;
        if (isfinite(x1))
            p->least[i] += x1;
        else
            p->nleast[i]++;
        if (isfinite(y0))
            p->most[i] -= y0;
        else
            p->nmost[i]--;
        if (isfinite(y1))
            p->most[i] += y1;
        else
            p->nmost[i]++;
        if (!p->inq[i]) {
            p->inq[i] = true;
            p->queue[(p->head + p->count++) % s->nr] = i;
        }
    }
    return true;
}

static void mp_probe_clear(const mp_state *s, mp_prober *p)
{
    for (; p->count > 0; p->count--) {
        p->inq[p->queue[p->head]] = false;
        p->head = (p->head + 1) % s->nr;
    }
}

static int mp_probe_real(mp_state *s, mp_prober *p, int64_t i, int64_t j,
                         double a, bool down, bool up, bool trail)
{
    const double lo0 = s->lo[j], hi0 = s->hi[j];
    double lo = lo0, hi = hi0;
    if (down && p->nleast[i] == 0) {
        const double d = (s->rhi[i] - p->least[i] + p->tol[i]) / fabs(a);
        if (a > 0.0 && lo0 + d < hi)
            hi = lo0 + d;
        if (a < 0.0 && hi0 - d > lo)
            lo = hi0 - d;
    }
    if (up && p->nmost[i] == 0) {
        const double d = (p->most[i] - s->rlo[i] + p->tol[i]) / fabs(a);
        if (a > 0.0 && hi0 - d > lo)
            lo = hi0 - d;
        if (a < 0.0 && lo0 + d < hi)
            hi = lo0 + d;
    }
    if (lo > hi) {
        const double tol =
            MIP_PRESOLVE_PROBE_TOL * fmax(1.0, fmax(fabs(lo), fabs(hi)));
        if (lo - hi > tol)
            return 1;
        const double mid = 0.5 * (lo + hi);
        lo = fmax(lo0, mid - tol);
        hi = fmin(hi0, mid + tol);
    }
    const double least = isfinite(hi0 - lo0)
                             ? MIP_PRESOLVE_PROBE_MOVE * (hi0 - lo0) : 0.0;
    const bool l = lo > lo0 && (!isfinite(lo0) || lo - lo0 > least);
    const bool h = hi < hi0 && (!isfinite(hi0) || hi0 - hi > least);
    if ((!l && !h) ||
        hi0 - lo0 <= MIP_PRESOLVE_PROBE_WIDTH * fmax(1.0, fabs(lo)))
        return 0;
    return mp_probe_set(s, p, j, l ? lo : lo0, h ? hi : hi0, trail) ? 0 : -1;
}

static int mp_probe_run(mp_state *s, const mp_rows *r, mp_prober *p,
                        bool trail, int64_t cap)
{
    while (p->count > 0) {
        const int64_t i = p->queue[p->head];
        p->head = (p->head + 1) % s->nr;
        p->count--;
        p->inq[i] = false;
        if (p->spent > cap) {
            mp_probe_clear(s, p);
            return 2;
        }
        p->spent++;
        const double rl = s->rlo[i], ru = s->rhi[i], tol = p->tol[i];
        if ((p->nleast[i] == 0 && p->least[i] > ru + tol) ||
            (p->nmost[i] == 0 && p->most[i] < rl - tol)) {
            mp_probe_clear(s, p);
            return 1;
        }
        const bool down = p->nleast[i] == 0 && ru < INFINITY &&
                          ru - p->least[i] + tol < p->span[i];
        const bool up = p->nmost[i] == 0 && rl > -INFINITY &&
                        p->most[i] - rl + tol < p->span[i];
        if (!down && !up)
            continue;
        const int64_t b = r->start[i], e = r->start[i + 1];
        p->spent += e - b;
        for (int64_t t = b; t < e; t++) {
            const int64_t j = r->col[t];
            const double a = r->val[t];
            if (p->every && !s->integer[j] && s->lo[j] < s->hi[j]) {
                const int rc = mp_probe_real(s, p, i, j, a, down, up, trail);
                if (rc == 0)
                    continue;
                if (rc == 1)
                    mp_probe_clear(s, p);
                return rc;
            }
            if (!s->integer[j] || !(s->lo[j] < s->hi[j]) ||
                !isfinite(s->lo[j]) || !isfinite(s->hi[j]))
                continue;
            double lo = s->lo[j], hi = s->hi[j];
            if (down && p->nleast[i] == 0) {
                const double d = mp_floor((ru - p->least[i] + tol) / fabs(a));
                if (a > 0.0 && lo + d < hi)
                    hi = lo + d;
                if (a < 0.0 && hi - d > lo)
                    lo = hi - d;
            }
            if (up && p->nmost[i] == 0) {
                const double d = mp_floor((p->most[i] - rl + tol) / fabs(a));
                if (a > 0.0 && hi - d > lo)
                    lo = hi - d;
                if (a < 0.0 && lo + d < hi)
                    hi = lo + d;
            }
            if (lo > hi) {
                mp_probe_clear(s, p);
                return 1;
            }
            if ((lo != s->lo[j] || hi != s->hi[j]) &&
                !mp_probe_set(s, p, j, lo, hi, trail))
                return -1;
        }
    }
    return 0;
}

static void mp_probe_undo(mp_state *s, mp_prober *p)
{
    for (int64_t k = p->ntc - 1; k >= 0; k--) {
        s->lo[p->trail[k].col] = p->trail[k].lo;
        s->hi[p->trail[k].col] = p->trail[k].hi;
    }
    for (int64_t k = 0; k < p->ntr; k++) {
        const int64_t i = p->trow[k];
        p->least[i] = p->sleast[i];
        p->most[i] = p->smost[i];
        p->nleast[i] = p->snl[i];
        p->nmost[i] = p->snm[i];
    }
    p->ntc = 0;
    p->ntr = 0;
}

static bool mp_both_open(mp_prober *p, int64_t nc)
{
    p->blo = jm_alloc_array(nc, sizeof *p->blo);
    p->bhi = jm_alloc_array(nc, sizeof *p->bhi);
    p->bseen = jm_calloc_array(nc, sizeof *p->bseen);
    p->blist = jm_alloc_array(nc, sizeof *p->blist);
    return p->blo != nullptr && p->bhi != nullptr && p->bseen != nullptr &&
           p->blist != nullptr;
}

static void mp_both_first(const mp_state *s, mp_prober *p)
{
    p->bstamp += 2;
    for (int64_t k = 0; k < p->ntc; k++) {
        const int64_t c = p->trail[k].col;
        p->bseen[c] = p->bstamp;
        p->blo[c] = s->lo[c];
        p->bhi[c] = s->hi[c];
    }
}

static void mp_both_second(const mp_state *s, mp_prober *p, int64_t j)
{
    p->nboth = 0;
    for (int64_t k = 0; k < p->ntc; k++) {
        const int64_t c = p->trail[k].col;
        if (c == j || p->bseen[c] != p->bstamp)
            continue;
        p->bseen[c] = p->bstamp + 1;
        p->blo[c] = fmin(p->blo[c], s->lo[c]);
        p->bhi[c] = fmax(p->bhi[c], s->hi[c]);
        p->blist[p->nboth++] = c;
    }
}

static int64_t mp_both_keep(mp_state *s, mp_prober *p)
{
    int64_t won = 0;
    for (int64_t q = 0; q < p->nboth; q++) {
        const int64_t c = p->blist[q];
        const double lo0 = s->lo[c], hi0 = s->hi[c];
        double lo = p->blo[c], hi = p->bhi[c], least = 0.5;
        if (!s->integer[c]) {
            lo -= MIP_PRESOLVE_PROBE_SLACK * fmax(1.0, fabs(lo));
            hi += MIP_PRESOLVE_PROBE_SLACK * fmax(1.0, fabs(hi));
            least = isfinite(hi0 - lo0) ? MIP_PRESOLVE_PROBE_HOLD * (hi0 - lo0)
                                        : 0.0;
        }
        const bool l = lo > lo0 && (!isfinite(lo0) || lo - lo0 > least);
        const bool h = hi < hi0 && (!isfinite(hi0) || hi0 - hi > least);
        if (!l && !h)
            continue;
        if (!mp_probe_set(s, p, c, l ? lo : lo0, h ? hi : hi0, false))
            return -1;
        won++;
    }
    p->nboth = 0;
    return won;
}

static int mp_probe_try(mp_state *s, const mp_rows *r, mp_prober *p,
                        int64_t j, double v, int64_t cap)
{
    p->stamp++;
    p->spent = 0;
    int rc = mp_probe_set(s, p, j, v, v, true) ? mp_probe_run(s, r, p, true, cap)
                                               : -1;
    if (rc == 0 || rc == 2) {
        if (v == 1.0)
            mp_both_first(s, p);
        else
            mp_both_second(s, p, j);
    }
    mp_probe_clear(s, p);
    mp_probe_undo(s, p);
    return rc;
}

typedef struct {
    mp_state s;
    mp_rows r;
    mp_prober p;
    litval *order;
    double *lo, *hi;
    int64_t cap;
} divebox;

static void divebox_free(divebox *g)
{
    free(g->s.col); free(g->s.lo); free(g->s.hi);
    free(g->s.row_gone); free(g->s.col_gone);
    mp_rows_free(&g->r);
    mp_prober_free(&g->p);
    free(g->order); free(g->lo); free(g->hi);
}

static void divebox_rows(divebox *g, int64_t *work)
{
    for (int64_t i = 0; i < g->s.nr; i++)
        if (!g->s.row_gone[i])
            mp_probe_row(&g->s, &g->r, &g->p, i);
    *work += g->r.start[g->s.nr] + g->s.nc + g->s.nr;
}

static bool divebox_open(divebox *g, const jaos_model *m, const double *lo,
                         const double *hi, int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    mp_state *const s = &g->s;
    s->nc = nc;
    s->nr = nr;
    s->integer = m->col_integer;
    s->rlo = m->row_lower;
    s->rhi = m->row_upper;
    s->col = jm_alloc_array(nc, sizeof *s->col);
    s->lo = jm_alloc_array(nc, sizeof *s->lo);
    s->hi = jm_alloc_array(nc, sizeof *s->hi);
    s->col_gone = jm_calloc_array(nc, sizeof *s->col_gone);
    s->row_gone = jm_calloc_array(nr, sizeof *s->row_gone);
    g->r.start = jm_alloc_array(nr + 1, sizeof *g->r.start);
    g->order = jm_alloc_array(nc, sizeof *g->order);
    g->lo = jm_alloc_array(nc, sizeof *g->lo);
    g->hi = jm_alloc_array(nc, sizeof *g->hi);
    if (s->col == nullptr || s->lo == nullptr || s->hi == nullptr ||
        s->col_gone == nullptr || s->row_gone == nullptr ||
        g->r.start == nullptr || g->order == nullptr || g->lo == nullptr ||
        g->hi == nullptr)
        return false;
    g->cap = MIP_PRESOLVE_PROBE_STEP * (m->num_nz + nc + nr);
    for (int64_t j = 0; j < nc; j++) {
        s->col[j] = (mp_col){ m->a_index + m->a_start[j],
                              m->a_value + m->a_start[j],
                              m->a_start[j + 1] - m->a_start[j], 0 };
        s->lo[j] = semi_live(m, j) ? fmin(0.0, lo[j]) : lo[j];
        s->hi[j] = hi[j];
    }
    for (int64_t i = 0; m->row_ind_col != nullptr && i < nr; i++)
        s->row_gone[i] = m->row_ind_col[i] >= 0;
    *work += 2 * m->num_nz + nc + nr;
    if (!mp_rows_of(s, &g->r) || !mp_prober_open(&g->p, nr))
        return false;
    divebox_rows(g, work);
    return true;
}

static int divebox_set(divebox *g, int64_t j, double lo, double hi,
                       int64_t *work)
{
    mp_prober *const p = &g->p;
    p->stamp++;
    p->spent = 0;
    const int rc = mp_probe_set(&g->s, p, j, lo, hi, true)
                       ? mp_probe_run(&g->s, &g->r, p, true, g->cap) : -1;
    *work += p->spent + 1;
    mp_probe_clear(&g->s, p);
    if (rc == 1)
        mp_probe_undo(&g->s, p);
    p->ntc = p->ntr = 0;
    return rc < 0 ? -1 : rc == 1;
}

static int divebox_round(divebox *g, const jaos_model *m, const double *x,
                         bool single, int64_t *open, int64_t *first,
                         int64_t *count, int64_t *work)
{
    const int64_t nc = m->num_col;
    mp_state *const s = &g->s;
    int64_t n = 0;
    *first = -1;
    *count = 0;
    for (int64_t j = 0; j < nc; j++) {
        if (!m->col_integer[j] || semi_live(m, j))
            continue;
        const double r = jm_round(x[j]);
        if (fabs(x[j] - r) > MIP_INT_TOL) {
            g->order[n].lit = j;
            g->order[n++].v = ceil(x[j]) - x[j];
        } else if (!single && r > s->lo[j] && s->hi[j] - s->lo[j] == 1.0 &&
                   divebox_set(g, j, r, r, work) < 0) {
            return -1;
        }
    }
    *work += nc + n;
    *open = n;
    qsort(g->order, (size_t)n, sizeof *g->order, litval_cmp);
    const int64_t want =
        single ? 1 : (int64_t)(MIP_PDIVE_BATCH * (double)n) + 1;
    for (int64_t k = 0; k < n && *count < want; k++) {
        const int64_t j = g->order[k].lit;
        if (s->lo[j] == s->hi[j])
            continue;
        if (*count > 0 && g->order[k].v > 0.5)
            break;
        const double v = fmin(fmax(ceil(x[j]), s->lo[j]), s->hi[j]);
        int rc = divebox_set(g, j, v, v, work);
        if (rc == 1)
            rc = v > s->lo[j] ? divebox_set(g, j, s->lo[j], v - 1.0, work) : 1;
        else if (rc == 0 && *first < 0)
            *first = j;
        if (rc != 0)
            return rc;
        (*count)++;
    }
    return 0;
}

static int divebox_solve(const divebox *g, const jaos_model *m, jaos_model *hv,
                         double sigma, double bar, int64_t stop, double *x,
                         int64_t *work, int64_t *solves)
{
    for (int64_t j = 0; j < m->num_col; j++)
        if (m->col_integer[j] && !semi_live(m, j) &&
            (hv->col_lower[j] != g->s.lo[j] || hv->col_upper[j] != g->s.hi[j]) &&
            jaos_set_col_bounds(hv, j, g->s.lo[j], g->s.hi[j]) != JAOS_OK)
            return -1;
    if (!heur_budget(hv, m, *work, stop))
        return 2;
    const jaos_status st = jaos_solve(hv);
    *work += jaos_work_units(hv);
    (*solves)++;
    if (st != JAOS_OK)
        return st == JAOS_ERR_OUT_OF_MEMORY ? -1 : 2;
    const jaos_solve_status how = jaos_status_of(hv);
    if (how == JAOS_SOLVE_INFEASIBLE)
        return 1;
    double obj = 0.0;
    if (how != JAOS_SOLVE_OPTIMAL || jaos_objective(hv, &obj) != JAOS_OK)
        return 2;
    if (!(sigma * obj < bar))
        return 1;
    return jaos_solution(hv, x, nullptr, nullptr, nullptr) == JAOS_OK ? 0 : 2;
}

static int prop_dive(const jaos_model *m, const jaos_model *lp,
                     const double *x0, double sigma, double bar, int64_t limit,
                     double *x, int64_t *work, int64_t *solves)
{
    const int64_t nc = m->num_col, stop = *work + limit;
    if (m->num_row == 0 || !lp->sol_basis_ok)
        return 0;
    divebox g = {0};
    jaos_model *hv = nullptr;
    int rc = -1;
    if (!divebox_open(&g, m, lp->col_lower, lp->col_upper, work) ||
        jaos_model_copy(lp, &hv) != JAOS_OK ||
        jaos_set_basis(hv, lp->sol_col_status, lp->sol_row_status) != JAOS_OK)
        goto out;
    *work += lp->num_nz + nc + lp->num_row;
    memcpy(x, x0, (size_t)nc * sizeof *x);
    bool single = false;
    int64_t backs = 0;
    rc = 0;
    while (rc == 0 && *work < stop) {
        int64_t open = 0, first = -1, count = 0;
        memcpy(g.lo, g.s.lo, (size_t)nc * sizeof *g.lo);
        memcpy(g.hi, g.s.hi, (size_t)nc * sizeof *g.hi);
        *work += 2 * nc;
        int got = divebox_round(&g, m, x, single, &open, &first, &count,
                                work);
        if (got == 0 && open == 0) {
            rc = 1;
            break;
        }
        if (got == 0)
            got = divebox_solve(&g, m, hv, sigma, bar, stop, x, work, solves);
        single = false;
        if (got != 1) {
            rc = got;
            continue;
        }
        if (first < 0 || ++backs > MIP_PDIVE_BACKS) {
            rc = 2;
            break;
        }
        memcpy(g.s.lo, g.lo, (size_t)nc * sizeof *g.lo);
        memcpy(g.s.hi, g.hi, (size_t)nc * sizeof *g.hi);
        divebox_rows(&g, work);
        if (count > 1) {
            single = true;
            continue;
        }
        const double v = ceil(x[first]) - 1.0;
        got = v < g.s.lo[first]
                  ? 1 : divebox_set(&g, first, g.s.lo[first], v, work);
        if (got == 0)
            got = divebox_solve(&g, m, hv, sigma, bar, stop, x, work, solves);
        rc = got == 1 ? 2 : got;
    }
out:
    jaos_model_free(hv);
    divebox_free(&g);
    return rc < 0 ? -1 : rc == 1;
}

static int64_t mp_probe_cap(const jaos_model *m, int64_t cap, int64_t work)
{
    if (m->cfg.work_limit > 0 && m->cfg.work_limit - work < cap)
        return m->cfg.work_limit - work > 0 ? m->cfg.work_limit - work : 0;
    return cap;
}

static bool mp_mixed_rows(const mp_state *s, const mp_rows *r)
{
    for (int64_t i = 0; i < s->nr; i++) {
        bool binary = false, other = false;
        for (int64_t t = r->start[i]; t < r->start[i + 1] && !s->row_gone[i];
             t++) {
            const int64_t j = r->col[t];
            if (s->lo[j] == s->hi[j])
                continue;
            if (s->integer[j] && s->lo[j] == 0.0 && s->hi[j] == 1.0)
                binary = true;
            else
                other = true;
            if (binary && other)
                return true;
        }
    }
    return false;
}

static int mp_probe(const jaos_model *m, mp_state *s, const mp_rows *r,
                    double deadline, int64_t *done, int64_t *work)
{
    const int64_t nc = s->nc, nr = s->nr;
    int64_t nbin = 0;
    for (int64_t j = 0; j < nc; j++)
        if (!s->col_gone[j] && s->integer[j] && s->lo[j] == 0.0 &&
            s->hi[j] == 1.0)
            nbin++;
    if (nbin == 0 || nr == 0 || work_gone(m, *work))
        return 0;
    mp_prober p = {0};
    litval *order = jm_alloc_array(nbin, sizeof *order);
    int rc = -1;
    if (!mp_prober_open(&p, nr) || !mp_both_open(&p, nc) || order == nullptr)
        goto out;
    const bool mixed = mp_mixed_rows(s, r);
    p.every = mixed && s->hold;
    for (int64_t i = 0; i < nr; i++)
        if (!s->row_gone[i])
            mp_probe_row(s, r, &p, i);
    *work += 2 * r->start[nr] + nc + nr;
    int64_t n = 0;
    for (int64_t j = 0; j < nc; j++)
        if (!s->col_gone[j] && s->integer[j] && s->lo[j] == 0.0 &&
            s->hi[j] == 1.0) {
            order[n].lit = j;
            order[n].v = -(double)s->col[j].n;
            n++;
        }
    qsort(order, (size_t)n, sizeof *order, litval_cmp);
    const int64_t size0 = m->num_nz + m->num_col + m->num_row;
    const int64_t budget = MIP_PRESOLVE_PROBE_WORK * size0;
    const int64_t dry_cap =
        (mixed ? MIP_PRESOLVE_PROBE_DRY_MIXED : MIP_PRESOLVE_PROBE_DRY) * size0;
    const int64_t step_cap = MIP_PRESOLVE_PROBE_STEP * size0;
    int64_t dry = 0;
    rc = 0;
    for (int64_t k = 0; k < n && dry < dry_cap && s->probe_work < budget;
         k++) {
        if (work_gone(m, *work) || ((k & 63) == 0 && jm_past(deadline)))
            break;
        const int64_t j = order[k].lit;
        if (s->lo[j] != 0.0 || s->hi[j] != 1.0)
            continue;
        s->probes++;
        int64_t step = 0;
        double v = -1.0;
        for (int side = 1; side >= 0 && v < 0.0; side--) {
            const int got = mp_probe_try(s, r, &p, j, (double)side,
                                         mp_probe_cap(m, step_cap, *work));
            step += p.spent;
            *work += p.spent;
            if (got < 0) {
                rc = -1;
                goto out;
            }
            if (got == 1)
                v = (double)(1 - side);
        }
        s->probe_work += step;
        p.spent = 0;
        if (v < 0.0) {
            const int64_t won = s->hold ? mp_both_keep(s, &p) : 0;
            if (won < 0) {
                rc = -1;
                goto out;
            }
            if (won == 0) {
                dry += step;
                continue;
            }
            s->held += won;
            *done += won;
        } else {
            if (!mp_probe_set(s, &p, j, v, v, false)) {
                rc = -1;
                goto out;
            }
            s->probed++;
            (*done)++;
        }
        dry = 0;
        const int got = mp_probe_run(s, r, &p, false,
                                     mp_probe_cap(m, step_cap, *work));
        *work += p.spent;
        s->probe_work += p.spent;
        if (got < 0) {
            rc = -1;
            goto out;
        }
        if (got == 1)
            break;
    }
out:
    mp_probe_clear(s, &p);
    mp_prober_free(&p);
    free(order);
    return rc;
}

static int64_t mp_live(const mp_state *s, int64_t j)
{
    int64_t n = 0;
    for (int64_t q = 0; q < s->col[j].n; q++)
        n += !s->row_gone[s->col[j].row[q]];
    return n;
}

static bool mp_substitute(mp_state *s, const mp_rows *r, int64_t i, int64_t at,
                          int64_t *work)
{
    const int64_t b = r->start[i], e = r->start[i + 1], j = r->col[at];
    const double a = r->val[at], side = s->rlo[i];
    mp_col *const c = &s->col[j];
    int64_t w = 0;
    for (int64_t q = 0; q < c->n; q++) {
        const int64_t k = c->row[q];
        if (k == i || s->row_gone[k]) {
            c->row[w] = k;
            c->val[w++] = c->val[q];
            continue;
        }
        const double f = c->val[q] / a;
        for (int64_t t = b; t < e; t++)
            if (t != at) {
                *work += s->col[r->col[t]].n;
                if (!mp_add(&s->col[r->col[t]], k, 0.0 - f * r->val[t]))
                    return false;
            }
        s->rlo[k] -= f * side;
        s->rhi[k] -= f * side;
        s->dirty[k] = true;
    }
    c->n = w;
    const double f = s->cost[j] / a;
    for (int64_t t = b; t < e; t++)
        if (t != at) {
            double *const v = &s->cost[r->col[t]];
            const double take = f * r->val[t], was = fabs(*v) + fabs(take);
            *v -= take;
            if (fabs(*v) <= MIP_PRESOLVE_CANCEL * was)
                *v = 0.0;
        }
    s->offset += f * side;
    s->cost[j] = 0.0;
    s->dirty[i] = true;
    s->replaced++;
    return true;
}

static bool mp_aggregate(mp_state *s, const mp_rows *r, int64_t *done,
                         int64_t *work)
{
    for (int64_t i = 0; i < s->nr; i++)
        s->dirty[i] = false;
    *work += s->nr;
    for (int64_t i = 0; i < s->nr; i++) {
        const int64_t b = r->start[i], e = r->start[i + 1], n = e - b;
        if (s->row_gone[i] || s->dirty[i] || n < 3 ||
            n > MIP_PRESOLVE_REPLACE || s->rlo[i] != s->rhi[i])
            continue;
        *work += n;
        bool near = mp_whole_row(s, r, i, -1);
        bool one_of = fabs(s->rlo[i]) == 1.0;
        for (int64_t t = b; t < e && near; t++) {
            const int64_t j = r->col[t];
            near = fabs(r->val[t]) <= MIP_PRESOLVE_RATIO;
            one_of = one_of && r->val[t] == s->rlo[i] && s->lo[j] == 0.0 &&
                     s->hi[j] == 1.0;
        }
        if (!near || (one_of && n > MIP_PRESOLVE_ONE_OF))
            continue;
        int64_t at = -1, best = 0;
        for (int64_t t = b; t < e; t++) {
            const int64_t j = r->col[t];
            if (fabs(r->val[t]) != 1.0)
                continue;
            const int64_t live = mp_live(s, j);
            const int64_t more = (n - 1) * (live - 1) - n - live + 1;
            *work += s->col[j].n;
            if (more <= MIP_PRESOLVE_FILL && live > 1 && (at < 0 || more < best)) {
                at = t;
                best = more;
            }
        }
        if (at < 0)
            continue;
        if (!mp_substitute(s, r, i, at, work))
            return false;
        (*done)++;
    }
    return true;
}

typedef struct {
    int64_t *len, *mark, *mem;
    litval *order, *cand;
    bool *in;
    int64_t stamp;
} mp_merger;

static void mp_merger_free(mp_merger *g)
{
    free(g->len); free(g->mark); free(g->mem);
    free(g->order); free(g->cand); free(g->in);
}

static bool mp_unit_pack(const mp_state *s, const mp_rows *r,
                         const mp_packs *p, int64_t i, bool *equal)
{
    if (!p->packs[i])
        return false;
    const double a = r->val[r->start[i]];
    for (int64_t t = r->start[i] + 1; t < r->start[i + 1]; t++)
        if (r->val[t] != a)
            return false;
    const double least = a > 0.0 ? s->rlo[i] : s->rhi[i];
    *equal = least == a;
    return (a > 0.0 ? s->rhi[i] : s->rlo[i]) == a &&
           (*equal || !isfinite(least));
}

static int64_t mp_reach(const mp_state *s, const mp_rows *r, mp_packs *p,
                        int64_t j)
{
    const mp_col *const c = &s->col[j];
    int64_t w = 0;
    for (int64_t q = 0; q < c->n; q++)
        if (p->packs[c->row[q]])
            w += r->start[c->row[q] + 1] - r->start[c->row[q]];
    p->cost += c->n;
    return w;
}

static int64_t mp_neighbours(const mp_state *s, const mp_rows *r, mp_packs *p,
                             mp_merger *g, int64_t j, int64_t skip)
{
    const mp_col *const c = &s->col[j];
    int64_t n = 0;
    g->stamp++;
    p->cost += c->n;
    for (int64_t q = 0; q < c->n; q++) {
        const int64_t k = c->row[q];
        if (k == skip || !p->packs[k])
            continue;
        for (int64_t t = r->start[k]; t < r->start[k + 1]; t++) {
            const int64_t u = r->col[t];
            if (g->mark[u] == g->stamp || g->in[u] || s->hi[u] != 1.0)
                continue;
            g->mark[u] = g->stamp;
            g->cand[n++].lit = u;
        }
        p->cost += r->start[k + 1] - r->start[k];
    }
    return n;
}

static int64_t mp_keep_beside(const mp_state *s, const mp_rows *r, mp_packs *p,
                              mp_merger *g, int64_t j, int64_t skip,
                              int64_t from, int64_t n)
{
    const mp_col *const c = &s->col[j];
    int64_t one_by_one = 0, w = 0;
    for (int64_t t = from; t < n; t++)
        one_by_one += s->col[g->cand[t].lit].n;
    const bool scan = mp_reach(s, r, p, j) < one_by_one;
    p->cost += 2 * (n - from) + c->n;
    g->stamp++;
    for (int64_t q = 0; q < c->n; q++) {
        const int64_t k = c->row[q];
        if (k == skip || !p->packs[k])
            continue;
        p->of[k].row = g->stamp;
        if (!scan)
            continue;
        for (int64_t t = r->start[k]; t < r->start[k + 1]; t++)
            g->mark[r->col[t]] = g->stamp;
        p->cost += r->start[k + 1] - r->start[k];
    }
    for (int64_t t = from; t < n; t++) {
        const mp_col *const u = &s->col[g->cand[t].lit];
        bool beside = scan && g->mark[g->cand[t].lit] == g->stamp;
        for (int64_t q = 0; q < u->n && !scan && !beside; q++) {
            beside = p->of[u->row[q]].row == g->stamp;
            p->cost++;
        }
        if (beside)
            g->cand[w++] = g->cand[t];
    }
    return w;
}

static bool mp_merge_row(mp_state *s, const mp_rows *r, mp_packs *p,
                         mp_merger *g, int64_t i, bool equal, int64_t *done)
{
    const int64_t b = r->start[i], n0 = r->start[i + 1] - b;
    const double a = r->val[b];
    int64_t n = n0, least = -1, narrow = -1;
    for (int64_t t = 0; t < n; t++) {
        const int64_t j = r->col[b + t];
        g->mem[t] = j;
        g->in[j] = true;
        const int64_t w = mp_reach(s, r, p, j);
        if (narrow < 0 || w < least) {
            least = w;
            narrow = t;
        }
    }
    int64_t ncand = mp_neighbours(s, r, p, g, g->mem[narrow], i);
    for (int64_t t = 0; t < n && ncand > 0; t++)
        if (p->cost >= p->cap)
            ncand = 0;
        else if (t != narrow)
            ncand = mp_keep_beside(s, r, p, g, g->mem[t], i, 0, ncand);
    for (int64_t t = 0; t < ncand; t++)
        g->cand[t].v = (double)mp_reach(s, r, p, g->cand[t].lit);
    if (ncand > 1)
        qsort(g->cand, (size_t)ncand, sizeof *g->cand, litval_cmp);
    while (ncand > 0 && p->cost < p->cap) {
        const int64_t j = g->cand[0].lit;
        g->mem[n++] = j;
        ncand = mp_keep_beside(s, r, p, g, j, i, 1, ncand);
    }
    bool ok = true;
    g->stamp++;
    for (int64_t t = n0; t < n && ok; t++) {
        const int64_t j = g->mem[t];
        s->merged++;
        if (equal) {
            s->hi[j] = 0.0;
            (*done)++;
        } else {
            ok = mp_add(&s->col[j], i, a);
            g->len[i]++;
        }
    }
    for (int64_t t = 0; t < n && ok; t++) {
        const mp_col *const c = &s->col[g->mem[t]];
        for (int64_t q = 0; q < c->n; q++) {
            const int64_t k = c->row[q];
            if (p->of[k].row != g->stamp)
                p->of[k] = (mp_pack){ .row = g->stamp };
            bool eq;
            if (++p->of[k].count < g->len[k] || k == i || s->row_gone[k] ||
                !mp_unit_pack(s, r, p, k, &eq) || eq)
                continue;
            s->row_gone[k] = true;
            s->rows++;
        }
        p->cost += c->n;
    }
    for (int64_t t = 0; t < n0; t++)
        g->in[g->mem[t]] = false;
    return ok;
}

static bool mp_merge_packs(const jaos_model *m, mp_state *s, mp_rows *r,
                           mp_packs *p, int64_t *done, int64_t *work)
{
    if (!mp_rows_of(s, r) || !mp_packs_of(s, r, p))
        return false;
    p->cap = mp_probe_cap(m, MIP_PRESOLVE_MERGE * r->start[s->nr], *work);
    p->cost = r->start[s->nr] + s->nr;
    mp_merger g = {
        .len = jm_alloc_array(s->nr, sizeof *g.len),
        .mark = jm_calloc_array(s->nc, sizeof *g.mark),
        .mem = jm_alloc_array(s->nc, sizeof *g.mem),
        .order = jm_alloc_array(s->nr, sizeof *g.order),
        .cand = jm_alloc_array(s->nc, sizeof *g.cand),
        .in = jm_calloc_array(s->nc, sizeof *g.in),
    };
    int64_t *const had = jm_alloc_array(s->nc, sizeof *had);
    bool ok = g.len != nullptr && g.mark != nullptr && g.mem != nullptr &&
              g.order != nullptr && g.cand != nullptr && g.in != nullptr &&
              had != nullptr;
    const int64_t rows = s->rows, fixed = *done;
    int64_t n = 0;
    bool equal;
    for (int64_t j = 0; j < s->nc && ok; j++)
        had[j] = s->col[j].n;
    for (int64_t i = 0; i < s->nr && ok; i++) {
        g.len[i] = r->start[i + 1] - r->start[i];
        if (mp_unit_pack(s, r, p, i, &equal))
            g.order[n++] = (litval){ .lit = i, .v = (double)g.len[i] };
    }
    if (ok && n > 1)
        qsort(g.order, (size_t)n, sizeof *g.order, litval_cmp);
    for (int64_t k = 0; k < n && ok && p->cost < p->cap; k++) {
        const int64_t i = g.order[k].lit;
        if (!s->row_gone[i] && mp_unit_pack(s, r, p, i, &equal))
            ok = mp_merge_row(s, r, p, &g, i, equal, done);
    }
    if (ok && s->merged > 0 && s->rows == rows && *done == fixed) {
        for (int64_t j = 0; j < s->nc; j++)
            s->col[j].n = had[j];
        s->merged = 0;
        p->cost += s->nc;
    }
    free(had);
    *work += p->cost;
    mp_merger_free(&g);
    return ok;
}

typedef struct {
    uint64_t hash;
    int64_t row, x, from, n;
    double b;
} mp_unit;

static int mp_unit_order(const void *pa, const void *pb)
{
    const mp_unit *const p = pa, *const q = pb;
    if (p->hash != q->hash)
        return p->hash < q->hash ? -1 : 1;
    return (p->row > q->row) - (p->row < q->row);
}

static uint64_t mp_hash_of(double v)
{
    uint64_t bits;
    memcpy(&bits, &v, sizeof bits);
    return mp_mix(bits + 1);
}

typedef struct {
    mp_unit *unit;
    mp_key *slot;
    double *of, *least, *most;
    bool *spanned;
    int64_t n, nslot;
} mp_units;

static bool mp_unit_of(const mp_state *s, const mp_rows *r, int64_t i,
                       mp_units *u, int64_t *work)
{
    const int64_t b = r->start[i], e = r->start[i + 1];
    if (s->row_gone[i] || e - b < 3 ||
        (isfinite(s->rlo[i]) && s->rlo[i] != 0.0) ||
        (isfinite(s->rhi[i]) && s->rhi[i] != 0.0))
        return false;
    mp_unit q = { .row = i, .x = -1, .from = u->nslot };
    for (int64_t t = b; t < e; t++) {
        const int64_t j = r->col[t];
        if (s->integer[j]) {
            if (q.x >= 0 || s->lo[j] < 0.0)
                return false;
            q.x = j;
            q.b = r->val[t];
        } else if (s->lo[j] != 0.0 || !(s->hi[j] > 0.0)) {
            return false;
        }
    }
    *work += e - b;
    if (q.x < 0)
        return false;
    q.hash = mp_hash_of(q.b) + mp_mix((uint64_t)(e - b)) +
             (isfinite(s->rlo[i]) ? 1 : 0) + (isfinite(s->rhi[i]) ? 2 : 0);
    for (int64_t t = b; t < e; t++) {
        const int64_t j = r->col[t];
        if (j == q.x)
            continue;
        uint64_t h = mp_mix(mp_hash_of(r->val[t]) + 3 * mp_hash_of(s->hi[j]));
        for (int64_t k = 0; k < s->col[j].n; k++) {
            const int64_t o = s->col[j].row[k];
            if (o != i && !s->row_gone[o])
                h += mp_mix(mp_hash_of(s->col[j].val[k]) +
                            mp_mix((uint64_t)o + 1));
        }
        *work += s->col[j].n;
        u->slot[q.from + q.n++] = (mp_key){ h, s->cost[j], j };
        q.hash += mp_mix(h + mp_hash_of(s->cost[j]));
    }
    qsort(u->slot + q.from, (size_t)q.n, sizeof *u->slot, mp_key_order);
    u->nslot += q.n;
    u->unit[u->n++] = q;
    return true;
}

static bool mp_same_outside(const mp_state *s, double *of, int64_t j,
                            int64_t j_row, int64_t k, int64_t k_row)
{
    int64_t n = 0;
    for (int64_t t = 0; t < s->col[j].n; t++)
        if (s->col[j].row[t] != j_row && !s->row_gone[s->col[j].row[t]]) {
            of[s->col[j].row[t]] = s->col[j].val[t];
            n++;
        }
    bool same = s->cost[j] == s->cost[k] && s->hi[j] == s->hi[k];
    for (int64_t t = 0; t < s->col[k].n && same; t++)
        if (s->col[k].row[t] != k_row && !s->row_gone[s->col[k].row[t]]) {
            same = of[s->col[k].row[t]] == s->col[k].val[t];
            n--;
        }
    for (int64_t t = 0; t < s->col[j].n; t++)
        of[s->col[j].row[t]] = 0.0;
    return same && n == 0;
}

static double mp_entry_in(const mp_col *c, int64_t row)
{
    for (int64_t t = 0; t < c->n; t++)
        if (c->row[t] == row)
            return c->val[t];
    return 0.0;
}

static bool mp_top_from_others(const mp_state *s, const mp_rows *r,
                               mp_units *u, int64_t j, int64_t own,
                               int64_t *work)
{
    for (int64_t t = 0; t < s->col[j].n; t++) {
        const int64_t i = s->col[j].row[t];
        const double a = s->col[j].val[t];
        const double side = a > 0.0 ? s->rhi[i] : s->rlo[i];
        if (i == own || s->row_gone[i] || !isfinite(side))
            continue;
        if (!u->spanned[i]) {
            double size;
            const mp_span p = mp_plain_span(s, r, i, &size);
            u->least[i] = p.least_inf > 0 ? -INFINITY : p.least;
            u->most[i] = p.most_inf > 0 ? INFINITY : p.most;
            u->spanned[i] = true;
            *work += r->start[i + 1] - r->start[i];
        }
        if ((side - (a > 0.0 ? u->least[i] : u->most[i])) / a <= s->hi[j])
            return true;
    }
    return false;
}

static bool mp_top_from_own(const mp_state *s, const mp_units *u,
                            const mp_unit *q, double a, double top)
{
    const double g = q->b < 0.0 ? 1.0 : -1.0;
    if (!isfinite(g > 0.0 ? s->rhi[q->row] : s->rlo[q->row]) || g * a <= 0.0)
        return false;
    for (int64_t t = 0; t < q->n; t++)
        if (g * mp_entry_in(&s->col[u->slot[q->from + t].col], q->row) < 0.0)
            return false;
    return -q->b / a * s->hi[q->x] <= top;
}

static bool mp_units_match(const mp_state *s, mp_units *u, const mp_unit *p,
                           const mp_unit *q, int64_t *work)
{
    if (p->n != q->n || p->b != q->b || s->used[q->x] ||
        s->rlo[p->row] != s->rlo[q->row] || s->rhi[p->row] != s->rhi[q->row])
        return false;
    for (int64_t t = 0; t < p->n; t++) {
        const int64_t j = u->slot[p->from + t].col, k = u->slot[q->from + t].col;
        *work += s->col[j].n + s->col[k].n;
        if (s->used[k] || j == k ||
            mp_entry_in(&s->col[j], p->row) != mp_entry_in(&s->col[k], q->row) ||
            !mp_same_outside(s, u->of, j, p->row, k, q->row))
            return false;
    }
    return true;
}

static bool mp_share_one(mp_state *s, int64_t keep, int64_t drop, int64_t team,
                         int64_t team_n, int64_t own)
{
    if (!JM_GROW(s->sub, s->sub_cap, s->nsub + 1))
        return false;
    s->sub[s->nsub++] = (mp_sub){ .keep = keep, .drop = drop, .mul = 1.0,
                                  .team = team, .team_n = team_n, .own = own };
    s->shares++;
    return true;
}

static bool mp_merge_units(mp_state *s, const mp_units *u, const int64_t *of,
                           int64_t n, const bool *wide)
{
    const mp_unit *const p = &u->unit[of[0]];
    if (!JM_GROW(s->team, s->team_cap, s->nteam + n))
        return false;
    const int64_t team = s->nteam;
    for (int64_t g = 0; g < n; g++)
        s->team[s->nteam++] = u->unit[of[g]].x;
    for (int64_t t = 0; t < p->n; t++) {
        const int64_t j = u->slot[p->from + t].col;
        if (!mp_share_one(s, j, j, team, n, 0))
            return false;
        s->used[j] = true;
        for (int64_t g = 1; g < n; g++) {
            const int64_t k = u->slot[u->unit[of[g]].from + t].col;
            if (!mp_share_one(s, j, k, team, n, g))
                return false;
            if (s->start != nullptr)
                s->start[j] += s->start[k];
            s->used[k] = true;
            s->col_gone[k] = true;
            s->col[k].n = 0;
        }
        if (wide[t])
            s->hi[j] *= (double)n;
    }
    for (int64_t g = 1; g < n; g++) {
        const mp_unit *const q = &u->unit[of[g]];
        s->row_gone[q->row] = true;
        if (!mp_add(&s->col[q->x], p->row, q->b))
            return false;
    }
    s->rows += n - 1;
    s->alike += n;
    s->alike_to++;
    return true;
}

static bool mp_alike_rows(mp_state *s, const mp_rows *r, int64_t *done,
                          int64_t *work)
{
    const int64_t nr = s->nr, nz = r->start[nr];
    mp_units u = {
        .unit = jm_alloc_array(nr, sizeof *u.unit),
        .slot = jm_alloc_array(nz, sizeof *u.slot),
        .of = jm_calloc_array(nr, sizeof *u.of),
        .least = jm_alloc_array(nr, sizeof *u.least),
        .most = jm_alloc_array(nr, sizeof *u.most),
        .spanned = jm_calloc_array(nr, sizeof *u.spanned),
    };
    int64_t *const of = jm_alloc_array(nr, sizeof *of);
    bool *const wide = jm_alloc_array(nz, sizeof *wide);
    bool ok = u.unit != nullptr && u.slot != nullptr && u.of != nullptr &&
              u.least != nullptr && u.most != nullptr && u.spanned != nullptr &&
              of != nullptr && wide != nullptr;
    for (int64_t j = 0; j < s->nc; j++)
        s->used[j] = false;
    for (int64_t i = 0; ok && i < nr; i++)
        mp_unit_of(s, r, i, &u, work);
    if (ok && u.n > 1)
        qsort(u.unit, (size_t)u.n, sizeof *u.unit, mp_unit_order);
    for (int64_t a = 0; ok && a + 1 < u.n; a++) {
        const mp_unit *const p = &u.unit[a];
        if (u.unit[a + 1].hash != p->hash || s->row_gone[p->row])
            continue;
        bool can = !s->used[p->x];
        for (int64_t t = 0; t < p->n && can; t++)
            can = !s->used[u.slot[p->from + t].col];
        if (!can)
            continue;
        int64_t n = 1;
        of[0] = a;
        s->used[p->x] = true;
        double span = s->hi[p->x];
        for (int64_t b = a + 1; b < u.n && u.unit[b].hash == p->hash; b++)
            if (!s->row_gone[u.unit[b].row] &&
                mp_units_match(s, &u, p, &u.unit[b], work)) {
                of[n++] = b;
                s->used[u.unit[b].x] = true;
                span = fmax(span, s->hi[u.unit[b].x]);
            }
        for (int64_t t = 0; t < p->n && n > 1 && can; t++) {
            const int64_t j = u.slot[p->from + t].col;
            const mp_unit big = { .row = p->row, .from = p->from, .n = p->n,
                                  .b = p->b, .x = p->x };
            wide[t] = false;
            if (isinf(s->hi[j]) || mp_top_from_others(s, r, &u, j, p->row, work))
                continue;
            wide[t] = span == s->hi[p->x] &&
                      mp_top_from_own(s, &u, &big,
                                      mp_entry_in(&s->col[j], p->row), s->hi[j]);
            can = wide[t];
        }
        if (n > 1 && can) {
            ok = mp_merge_units(s, &u, of, n, wide);
            (*done)++;
        }
        for (int64_t g = 0; g < n; g++)
            s->used[u.unit[of[g]].x] = false;
    }
    free(u.unit); free(u.slot); free(u.of);
    free(u.least); free(u.most); free(u.spanned);
    free(of);
    free(wide);
    return ok;
}

static int mp_opposites(mp_state *s, const mp_rows *r, int64_t *done,
                        int64_t *work)
{
    mp_key *const key = jm_alloc_array(s->nr, sizeof *key);
    if (key == nullptr)
        return -1;
    int64_t n = 0;
    for (int64_t i = 0; i < s->nr; i++) {
        const int64_t b = r->start[i], e = r->start[i + 1];
        if (s->row_gone[i] || e - b < 2 || s->rlo[i] == s->rhi[i])
            continue;
        const double sign = r->val[b] > 0.0 ? 1.0 : -1.0;
        uint64_t h = 0;
        for (int64_t t = b; t < e; t++) {
            const double v = sign * r->val[t];
            uint64_t bits;
            memcpy(&bits, &v, sizeof bits);
            h += mp_mix(bits + mp_mix((uint64_t)r->col[t] + 1));
        }
        key[n++] = (mp_key){ h, 0.0, i };
        *work += e - b;
    }
    if (n > 1)
        qsort(key, (size_t)n, sizeof *key, mp_key_order);
    int rc = 0;
    for (int64_t q = 0; q + 1 < n && rc == 0; q++) {
        const int64_t i = key[q].col, k = key[q + 1].col;
        const int64_t b = r->start[i], len = r->start[i + 1] - b;
        const int64_t f = r->start[k];
        if (key[q].hash != key[q + 1].hash || s->row_gone[i] ||
            r->start[k + 1] - f != len)
            continue;
        const double z = (r->val[b] > 0.0) == (r->val[f] > 0.0) ? 1.0 : -1.0;
        bool same = true;
        for (int64_t t = 0; t < len && same; t++)
            same = r->col[b + t] == r->col[f + t] &&
                   r->val[b + t] == z * r->val[f + t];
        *work += len;
        const double lo = fmax(s->rlo[i], z > 0.0 ? s->rlo[k] : 0.0 - s->rhi[k]);
        const double hi = fmin(s->rhi[i], z > 0.0 ? s->rhi[k] : 0.0 - s->rlo[k]);
        if (!same || lo != hi)
            continue;
        s->rlo[i] = lo;
        s->rhi[i] = hi;
        s->row_gone[k] = true;
        s->rows++;
        s->joined++;
        (*done)++;
        q++;
    }
    free(key);
    return rc;
}

static bool mp_hold_pays(mp_state *s)
{
    if (s->held == 0 || s->hold_pays)
        return true;
    s->hold_pays = (double)(s->entries - s->held_from) >=
                   MIP_PRESOLVE_HOLD_PAYS * (double)s->held;
    s->hold_fails = !s->hold_pays;
    return s->hold_pays;
}

static int mp_reduce(const jaos_model *m, mp_state *s, bool dual,
                     int64_t *passes, double deadline, int64_t *work)
{
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    mp_rows r = {0};
    r.start = jm_alloc_array(s->nr + 1, sizeof *r.start);
    r.least = jm_alloc_array(s->nr, sizeof *r.least);
    r.most = jm_alloc_array(s->nr, sizeof *r.most);
    mp_packs p = {0};
    p.packs = jm_alloc_array(s->nr, sizeof *p.packs);
    p.of = jm_alloc_array(s->nr, sizeof *p.of);
    int rc = r.start != nullptr && r.least != nullptr && r.most != nullptr &&
                     p.packs != nullptr && p.of != nullptr
                 ? 0 : -1;
    bool feasible = true;
    int64_t probe_rounds = 0;
    bool merged = false;
    for (int64_t j = 0; j < s->nc && feasible; j++) {
        const double lo = s->lo[j], hi = s->hi[j];
        if (s->col_gone[j])
            continue;
        mp_clip(s, j, lo, hi);
        feasible = s->lo[j] <= s->hi[j];
        if (!feasible) {
            s->lo[j] = lo;
            s->hi[j] = hi;
        }
    }
    for (int64_t pass = 0; rc == 0 && feasible && pass < MIP_PRESOLVE_PASSES &&
                           !jm_past(deadline) && !work_gone(m, *work); pass++) {
        int64_t done = 0;
        (*passes)++;
        int64_t lone = 0;
        if (!mp_rows_of(s, &r) || !mp_singletons(s, &r, &lone, work) ||
            (lone > 0 && !mp_rows_of(s, &r)) || !mp_packs_of(s, &r, &p)) {
            rc = -1;
            break;
        }
        done += lone;
        *work += 2 * r.start[s->nr] + s->nc + s->nr;
        for (int64_t i = 0; i < s->nr && feasible; i++) {
            if (!s->row_gone[i])
                feasible = mp_row_step(s, &r, i, &done);
            if (!s->row_gone[i] && feasible)
                feasible = mp_pack_step(s, &r, &p, i, &done);
        }
        *work += p.cost;
        if (!feasible)
            break;
        if ((dual && !mp_twins(s, &r, sigma, &done, work)) ||
            !mp_columns(s, sigma, dual, &done, work))
            rc = -1;
        if (rc == 0 && done > 0) {
            *work += r.start[s->nr];
            rc = mp_rows_of(s, &r) ? 0 : -1;
        }
        if (rc == 0 && dual)
            mp_ends(s, &r, sigma, &done, work);
        int64_t follow = 0;
        if (rc == 0 && dual && !mp_followers(s, &r, sigma, &follow, work))
            rc = -1;
        if (rc == 0 && follow > 0) {
            done += follow;
            *work += r.start[s->nr];
            rc = mp_rows_of(s, &r) ? 0 : -1;
        }
        const int64_t merged_to = s->alike_to;
        if (rc == 0 && dual && !mp_alike_rows(s, &r, &done, work))
            rc = -1;
        if (rc == 0 && s->alike_to > merged_to) {
            *work += r.start[s->nr];
            rc = mp_rows_of(s, &r) ? 0 : -1;
        }
        if (rc == 0)
            rc = mp_opposites(s, &r, &done, work);
        if (rc == 0 && !mp_equations(s, &r, &done, work))
            rc = -1;
        if (rc == 0 && done == 0 && !mp_hold_pays(s))
            break;
        if (rc == 0 && done == 0 &&
            probe_rounds < (s->hold ? MIP_PRESOLVE_HOLD_ROUNDS
                                    : MIP_PRESOLVE_PROBE_ROUNDS)) {
            if (s->held == 0)
                s->held_from = s->entries;
            probe_rounds++;
            s->probe_rounds++;
            rc = mp_probe(m, s, &r, deadline, &done, work);
        }
        if (rc == 0 && done == 0 && !work_gone(m, *work) &&
            !mp_aggregate(s, &r, &done, work))
            rc = -1;
        if (rc == 0 && done == 0 && !merged && !work_gone(m, *work)) {
            merged = true;
            if (!mp_merge_packs(m, s, &r, &p, &done, work))
                rc = -1;
        }
        if (done == 0)
            break;
    }
    if (rc == 0 && feasible && mp_hold_pays(s) && !jm_past(deadline) &&
        !work_gone(m, *work))
        rc = mp_bound_packs(s, &r, &p, work);
    mp_rows_free(&r);
    mp_packs_free(&p);
    return rc;
}

static int mp_contract_once(const jaos_model *m, mp_state *s, bool mirror,
                            int64_t *passes, double deadline, int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    s->nc = nc;
    s->nr = nr;
    s->col = jm_calloc_array(nc > 0 ? nc : 1, sizeof *s->col);
    s->cost = jm_alloc_array(nc > 0 ? nc : 1, sizeof *s->cost);
    s->lo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *s->lo);
    s->hi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *s->hi);
    s->rlo = jm_alloc_array(nr, sizeof *s->rlo);
    s->rhi = jm_alloc_array(nr, sizeof *s->rhi);
    s->integer = m->col_integer;
    s->col_gone = jm_calloc_array(nc > 0 ? nc : 1, sizeof *s->col_gone);
    s->row_gone = jm_calloc_array(nr > 0 ? nr : 1, sizeof *s->row_gone);
    s->used = jm_calloc_array(nc > 0 ? nc : 1, sizeof *s->used);
    s->dirty = jm_calloc_array(nr > 0 ? nr : 1, sizeof *s->dirty);
    s->flip = jm_calloc_array(nc > 0 ? nc : 1, sizeof *s->flip);
    int64_t *cnt = jm_alloc_array(nr > 0 ? nr : 1, sizeof *cnt);
    int64_t *two = jm_alloc_array(2 * (nr > 0 ? nr : 1), sizeof *two);
    bool *keep = jm_calloc_array(nc > 0 ? nc : 1, sizeof *keep);
    double *sign = jm_alloc_array(nr > 0 ? nr : 1, sizeof *sign);
    int rc = -1;
    if (s->col == nullptr || s->cost == nullptr || s->lo == nullptr ||
        s->hi == nullptr || s->rlo == nullptr || s->rhi == nullptr ||
        s->col_gone == nullptr || s->row_gone == nullptr ||
        s->used == nullptr || s->dirty == nullptr || s->flip == nullptr ||
        cnt == nullptr || two == nullptr || keep == nullptr || sign == nullptr)
        goto out;
    const bool shaped = mp_mark_kept(m, keep);
    for (int64_t i = 0; i < nr; i++) {
        sign[i] = jm_row_sign(m, i);
        s->rlo[i] = m->row_lower[i];
        s->rhi[i] = m->row_upper[i];
    }
    for (int64_t j = 0; j < nc; j++) {
        const bool flip = mirror && !keep[j] && jm_column_mirrors(m, j, sign);
        s->flip[j] = flip;
        s->nflip += flip ? 1 : 0;
        s->cost[j] = flip ? 0.0 - m->col_cost[j] : m->col_cost[j];
        s->lo[j] = flip ? 0.0 - m->col_upper[j] : m->col_lower[j];
        s->hi[j] = flip ? 0.0 - m->col_lower[j] : m->col_upper[j];
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            if (m->a_value[k] != 0.0 &&
                !mp_add(&s->col[j], m->a_index[k],
                        flip ? 0.0 - m->a_value[k] : m->a_value[k]))
                goto out;
    }
    *work += m->num_nz + nc + nr;
    *passes = 0;
    if (m->mip_start != nullptr) {
        s->start = jm_alloc_array(nc, sizeof *s->start);
        if (s->start == nullptr)
            goto out;
        for (int64_t j = 0; j < nc; j++)
            s->start[j] = s->flip[j] ? 0.0 - m->mip_start[j] : m->mip_start[j];
    }
    const int64_t npass = jm_model_has_quadratic(m) || shaped
                              ? 0 : MIP_PRESOLVE_PASSES;
    for (int64_t pass = 0; pass < npass && !jm_past(deadline) &&
                           !work_gone(m, *work); pass++) {
        (*passes)++;
        for (int64_t i = 0; i < nr; i++) {
            cnt[i] = 0;
            s->dirty[i] = false;
        }
        for (int64_t j = 0; j < nc; j++) {
            s->used[j] = false;
            if (s->col_gone[j])
                continue;
            for (int64_t t = 0; t < s->col[j].n; t++) {
                const int64_t i = s->col[j].row[t];
                if (cnt[i] < 2)
                    two[2 * i + cnt[i]] = j;
                cnt[i]++;
            }
        }
        *work += m->num_nz + nc + nr;
        int64_t done_here = 0;
        for (int64_t r = 0; r < nr; r++) {
            if (s->row_gone[r] || s->dirty[r] || cnt[r] != 2)
                continue;
            if (m->row_lower[r] != 0.0 || m->row_upper[r] != 0.0)
                continue;
            const int64_t p = two[2 * r], q = two[2 * r + 1];
            if (m->col_integer[p] || m->col_integer[q] || s->used[p] ||
                s->used[q])
                continue;
            double a = 0.0, b = 0.0;
            for (int64_t t = 0; t < s->col[p].n; t++)
                if (s->col[p].row[t] == r)
                    a = s->col[p].val[t];
            for (int64_t t = 0; t < s->col[q].n; t++)
                if (s->col[q].row[t] == r)
                    b = s->col[q].val[t];
            if (a == 0.0 || a != -b)
                continue;
            const double nlo = fmax(s->lo[p], s->lo[q]);
            const double nhi = fmin(s->hi[p], s->hi[q]);
            if (!(nlo <= nhi))
                continue;
            if (!JM_GROW(s->sub, s->sub_cap, s->nsub + 1))
                goto out;
            s->sub[s->nsub++] = (mp_sub){.keep = p, .drop = q, .mul = 1.0};
            for (int64_t t = 0; t < s->col[q].n; t++) {
                const int64_t i = s->col[q].row[t];
                if (i == r)
                    continue;
                if (!mp_add(&s->col[p], i, s->col[q].val[t]))
                    goto out;
                s->dirty[i] = true;
            }
            mp_remove(&s->col[p], r);
            s->lo[p] = nlo;
            s->hi[p] = nhi;
            s->cost[p] += s->cost[q];
            *work += s->col[p].n + s->col[q].n;
            s->col[q].n = 0;
            s->col_gone[q] = true;
            s->row_gone[r] = true;
            s->used[p] = s->used[q] = true;
            done_here++;
        }
        if (done_here == 0)
            break;
    }
    rc = 0;
    if (npass > 0 && m->cfg.incumbent_cb == nullptr &&
        m->cfg.node_cb == nullptr)
        rc = mp_reduce(m, s, m->cfg.mip_pool_size <= 1, passes, deadline, work);
out:
    free(cnt);
    free(two);
    free(keep);
    free(sign);
    return rc;
}

static int mp_contract(const jaos_model *m, mp_state *s, bool mirror,
                       int64_t *passes, double deadline, int64_t *work)
{
    s->hold = true;
    const int rc = mp_contract_once(m, s, mirror, passes, deadline, work);
    if (rc != 0 || !s->hold_fails)
        return rc;
    jm_log(m, JAOS_LOG_SUMMARY,
           "MIP presolve: %lld columns took a bound that holds with a binary "
           "at 1 and at 0, which lowers %lld coefficients: too few, so they go "
           "back", (long long)s->held, (long long)(s->entries - s->held_from));
    mp_free(s);
    return mp_contract_once(m, s, mirror, passes, deadline, work);
}

static bool mp_carry_shapes(const jaos_model *m, jaos_model *m2, int64_t nc2,
                            int64_t nr2)
{
    const bool same = nc2 == m->num_col && nr2 == m->num_row;
    for (int64_t j = 0; m->col_semi != nullptr && j < m->num_col; j++)
        if (m->col_semi[j] &&
            (!same || jaos_set_col_semicontinuous(m2, j, true) != JAOS_OK))
            return false;
    for (int64_t k = 0; k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k], e = m->sos_start[k + 1];
        if (!same || jaos_add_sos(m2, m->sos_type[k], e - b, m->sos_col + b,
                                  m->sos_weight + b) != JAOS_OK)
            return false;
    }
    for (int64_t i = 0; m->row_ind_col != nullptr && i < m->num_row; i++)
        if (m->row_ind_col[i] >= 0 &&
            (!same || jaos_set_row_indicator(m2, i, m->row_ind_col[i],
                                             m->row_ind_val[i]) != JAOS_OK))
            return false;
    return true;
}

static jaos_model *mp_build(const jaos_model *m, const mp_state *s,
                            int64_t *map)
{
    const int64_t nc = s->nc, nr = s->nr;
    jaos_model *m2 = nullptr;
    int64_t *newrow = jm_alloc_array(nr > 0 ? nr : 1, sizeof *newrow);
    int64_t *astart = jm_alloc_array(nc + 1, sizeof *astart);
    double *rlo = jm_alloc_array(nr > 0 ? nr : 1, sizeof *rlo);
    double *rhi = jm_alloc_array(nr > 0 ? nr : 1, sizeof *rhi);
    double *ccost = jm_alloc_array(nc > 0 ? nc : 1, sizeof *ccost);
    double *clo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *clo);
    double *chi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *chi);
    double *start = nullptr;
    int64_t *aidx = nullptr;
    double *aval = nullptr;
    int64_t *qr = nullptr, *qc = nullptr;
    double *qv = nullptr;
    int64_t nr2 = 0, nc2 = 0, nz = 0, qn = 0;
    bool ok = false;
    if (newrow == nullptr || astart == nullptr || rlo == nullptr ||
        rhi == nullptr || ccost == nullptr || clo == nullptr || chi == nullptr)
        goto out;
    for (int64_t i = 0; i < nr; i++) {
        newrow[i] = s->row_gone[i] ? -1 : nr2;
        if (s->row_gone[i])
            continue;
        rlo[nr2] = s->rlo[i];
        rhi[nr2] = s->rhi[i];
        nr2++;
    }
    for (int64_t j = 0; j < nc; j++)
        if (!s->col_gone[j])
            nz += s->col[j].n;
    aidx = jm_alloc_array(nz > 0 ? nz : 1, sizeof *aidx);
    aval = jm_alloc_array(nz > 0 ? nz : 1, sizeof *aval);
    if (aidx == nullptr || aval == nullptr)
        goto out;
    nz = 0;
    for (int64_t j = 0; j < nc; j++) {
        if (s->col_gone[j])
            continue;
        map[nc2] = j;
        astart[nc2] = nz;
        ccost[nc2] = s->cost[j];
        clo[nc2] = s->lo[j];
        chi[nc2] = s->hi[j];
        for (int64_t t = 0; t < s->col[j].n; t++) {
            if (newrow[s->col[j].row[t]] < 0)
                continue;
            aidx[nz] = newrow[s->col[j].row[t]];
            aval[nz] = s->col[j].val[t];
            nz++;
        }
        nc2++;
    }
    astart[nc2] = nz;
    if (jaos_model_copy(m, &m2) != JAOS_OK)
        goto out;
    m2->cfg.mip_presolved = true;
    if (jaos_load_lp(m2, nc2, nr2, m->sense, m->obj_offset + s->offset, ccost,
                     clo, chi, rlo, rhi, nz, astart, aidx, aval) != JAOS_OK)
        goto out;
    for (int64_t k = 0; k < nc2; k++)
        if (m->col_integer[map[k]] &&
            jaos_set_col_integer(m2, k, true) != JAOS_OK)
            goto out;
    if (m2->col_integer == nullptr) {
        m2->col_integer = jm_calloc_array(nc2, sizeof *m2->col_integer);
        if (m2->col_integer == nullptr)
            goto out;
    }
    qn = jaos_quadratic_nz(m);
    if (qn > 0) {
        qr = jm_alloc_array(qn, sizeof *qr);
        qc = jm_alloc_array(qn, sizeof *qc);
        qv = jm_alloc_array(qn, sizeof *qv);
        if (nc2 != nc || qr == nullptr || qc == nullptr || qv == nullptr ||
            jaos_quadratic(m, qr, qc, qv) != JAOS_OK)
            goto out;
        for (int64_t t = 0; t < qn; t++)
            if (s->flip[qr[t]] != s->flip[qc[t]])
                qv[t] = 0.0 - qv[t];
        if (jaos_set_quadratic(m2, qn, qr, qc, qv) != JAOS_OK)
            goto out;
    }
    if (!mp_carry_shapes(m, m2, nc2, nr2))
        goto out;
    if (m->mip_start != nullptr) {
        start = jm_alloc_array(nc2 > 0 ? nc2 : 1, sizeof *start);
        if (start == nullptr)
            goto out;
        for (int64_t k = 0; k < nc2; k++)
            start[k] = s->start[map[k]];
        if (jaos_set_mip_start(m2, start) != JAOS_OK)
            goto out;
    }
    ok = true;
out:
    if (!ok) {
        jaos_model_free(m2);
        m2 = nullptr;
    }
    free(newrow); free(astart); free(rlo); free(rhi);
    free(ccost); free(clo); free(chi); free(start);
    free(aidx); free(aval); free(qr); free(qc); free(qv);
    return m2;
}

static void mp_postsolve(const mp_state *s, const int64_t *map, int64_t nc2,
                         const double *x2, double *x)
{
    for (int64_t j = 0; j < s->nc; j++)
        x[j] = 0.0;
    for (int64_t k = 0; k < nc2; k++)
        x[map[k]] = x2[k];
    for (int64_t t = s->nsub - 1; t >= 0; t--) {
        const mp_sub *const b = &s->sub[t];
        if (b->team_n > 0) {
            double open = 0.0;
            for (int64_t k = 0; k < b->team_n; k++)
                open += x[s->team[b->team + k]];
            const double part = open > 0.5 ? x[s->team[b->team + b->own]] / open
                                : b->own == 0 ? 1.0 : 0.0;
            x[b->drop] = part * x[b->keep];
            continue;
        }
        if (b->keep <= -2) {
            const mp_lone *const q = &s->lone[-2 - b->keep];
            double rest = 0.0;
            for (int64_t k = q->from; k < q->from + q->n; k++)
                rest += s->lone_val[k] * x[s->lone_col[k]];
            const double below = q->a > 0.0 ? q->rlo : q->rhi;
            const double above = q->a > 0.0 ? q->rhi : q->rlo;
            double lo = isfinite(below) ? (below - rest) / q->a : -INFINITY;
            double hi = isfinite(above) ? (above - rest) / q->a : INFINITY;
            lo = fmax(lo, q->lo);
            hi = fmin(hi, q->hi);
            double v = fmin(fmax(0.0, lo), hi);
            if (!(lo <= hi))
                v = isfinite(lo) ? lo : hi;
            x[b->drop] = s->integer[b->drop] ? jm_round(v) : v;
            continue;
        }
        const double v = b->keep < 0 ? b->add : b->mul * x[b->keep] + b->add;
        x[b->drop] = s->integer[b->drop] ? jm_round(v) : v;
    }
    for (int64_t j = 0; j < s->nc; j++)
        if (s->flip[j])
            x[j] = 0.0 - x[j];
}

typedef struct {
    const mp_state *s;
    const int64_t *map;
    int64_t nc2;
    int64_t *inv, *at, *ord;
    double *x, *acc;
} mp_user;

static int64_t mp_user_ncol(const jaos_model *m)
{
    const mp_user *u = m->mip_user;
    return u != nullptr ? u->s->nc : m->num_col;
}

static const double *mp_user_point(const jaos_model *m, const double *x)
{
    const mp_user *u = m->mip_user;
    if (u == nullptr || x == nullptr)
        return x;
    mp_postsolve(u->s, u->map, u->nc2, x, u->x);
    return u->x;
}

static int64_t mp_user_col(const jaos_model *m, int64_t k)
{
    const mp_user *u = m->mip_user;
    return u == nullptr || k < 0 || k >= u->nc2 ? k : u->map[k];
}

static int64_t mp_copy_col(const jaos_model *m, int64_t j)
{
    const mp_user *u = m->mip_user;
    if (u == nullptr || j < 0)
        return j;
    return j < u->s->nc ? u->inv[j] : u->nc2;
}

static void mp_rows_to_copy(const jaos_model *m, rowbuf *rb, int64_t from)
{
    const mp_user *u = m->mip_user;
    if (u == nullptr || from >= rb->n)
        return;
    int64_t w = rb->start[from];
    for (int64_t r = from; r < rb->n; r++) {
        const int64_t b = rb->start[r], e = rb->start[r + 1];
        int64_t n = 0;
        for (int64_t t = b; t < e; t++) {
            const int64_t j = rb->idx[t], k = u->inv[j];
            const double v = u->s->flip[j] ? 0.0 - rb->val[t] : rb->val[t];
            if (u->at[k] < 0) {
                u->at[k] = n;
                u->ord[n++] = k;
                u->acc[k] = v;
            } else {
                u->acc[k] += v;
            }
        }
        rb->start[r] = w;
        for (int64_t q = 0; q < n; q++) {
            const int64_t k = u->ord[q];
            u->at[k] = -1;
            if (u->acc[k] == 0.0)
                continue;
            rb->idx[w] = k;
            rb->val[w] = u->acc[k];
            w++;
        }
    }
    rb->start[rb->n] = w;
    rb->nnz = w;
}

static void mp_sol_to_copy(const jaos_model *m, rowbuf *rb)
{
    const mp_user *u = m->mip_user;
    if (u == nullptr || !rb->has_sol)
        return;
    for (int64_t k = 0; k < u->nc2; k++) {
        const int64_t j = u->map[k];
        rb->sol[k] = u->s->flip[j] ? 0.0 - rb->sol[j] : rb->sol[j];
    }
}

static bool mp_user_init(mp_user *u, const mp_state *s, const int64_t *map,
                         int64_t nc2)
{
    const int64_t nc = s->nc;
    u->s = s;
    u->map = map;
    u->nc2 = nc2;
    u->inv = jm_alloc_array(nc > 0 ? nc : 1, sizeof *u->inv);
    u->x = jm_alloc_array(nc > 0 ? nc : 1, sizeof *u->x);
    u->at = jm_alloc_array(nc2 > 0 ? nc2 : 1, sizeof *u->at);
    u->ord = jm_alloc_array(nc2 > 0 ? nc2 : 1, sizeof *u->ord);
    u->acc = jm_alloc_array(nc2 > 0 ? nc2 : 1, sizeof *u->acc);
    if (u->inv == nullptr || u->x == nullptr || u->at == nullptr ||
        u->ord == nullptr || u->acc == nullptr)
        return false;
    for (int64_t k = 0; k < nc2; k++) {
        u->at[k] = -1;
        u->inv[map[k]] = k;
    }
    for (int64_t t = s->nsub - 1; t >= 0; t--)
        u->inv[s->sub[t].drop] = u->inv[s->sub[t].keep];
    return true;
}

static void mp_user_free(mp_user *u)
{
    free(u->inv); free(u->x); free(u->at); free(u->ord); free(u->acc);
}

static jaos_status bb_run_marked(jaos_model *m)
{
    const bool was = m->cfg.mip_presolved;
    m->cfg.mip_presolved = true;
    const jaos_status st = bb_run(m);
    m->cfg.mip_presolved = was;
    return st;
}

static jaos_status bb_run_since(jaos_model *m, double t0)
{
    const double tlimit = m->cfg.time_limit;
    m->cfg.time_limit = time_left(m, t0);
    const jaos_status st = bb_run_marked(m);
    m->cfg.time_limit = tlimit;
    m->solve_time = now_seconds() - t0;
    return st;
}

static jaos_status bb_run_after(jaos_model *m, int64_t spent, double t0)
{
    const int64_t limit = m->cfg.work_limit;
    if (limit > 0)
        m->cfg.work_limit = limit > spent ? limit - spent : 1;
    const jaos_status st = bb_run_since(m, t0);
    m->cfg.work_limit = limit;
    m->solve_work += spent;
    return st;
}

static void mp_pseudo(jaos_model *m, const jaos_model *m2, const mp_state *s,
                      const int64_t *map)
{
    const int64_t nc = m->num_col, nk = m2->num_col;
    free(m->mip_form);
    m->mip_form = m2->mip_nform > 0
                      ? jm_calloc_array(m2->mip_nform * nc, sizeof *m->mip_form)
                      : nullptr;
    m->mip_nform = m->mip_form != nullptr ? m2->mip_nform : 0;
    for (int64_t k = 0; k < m->mip_nform; k++)
        for (int64_t t = 0; t < nk; t++) {
            const int64_t v = m2->mip_form[k * nk + t];
            m->mip_form[k * nc + map[t]] = s->flip[map[t]] ? 0 - v : v;
        }
    free(m->mip_pseudo);
    m->mip_pseudo = m2->mip_pseudo != nullptr
                        ? jm_calloc_array(4 * nc + 1, sizeof *m->mip_pseudo)
                        : nullptr;
    for (int64_t t = 0; m->mip_pseudo != nullptr && t < nk; t++) {
        const int64_t j = map[t];
        for (int k = 0; k < 4; k++)
            m->mip_pseudo[(k ^ (s->flip[j] ? 1 : 0)) * nc + j] =
                m2->mip_pseudo[k * nk + t];
    }
}

static jaos_status mp_adopt(jaos_model *m, const jaos_model *m2, const mp_state *s,
                            const int64_t *map, jaos_solve_status outcome,
                            int64_t pre_work, bool *again)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    double *x = jm_alloc_array(nc, sizeof *x);
    if (x == nullptr)
        return st;
    free(m->mip_inc_x);
    m->mip_inc_x = nullptr;
    free(m->mip_pool_x);
    m->mip_pool_x = nullptr;
    free(m->mip_pool_obj);
    m->mip_pool_obj = nullptr;
    m->mip_pool_n = 0;
    m->sol_basis_ok = false;
    m->farkas_ok = false;
    m->ray_ok = false;
    m->mip_nodes = m2->mip_nodes;
    m->mip_solves = m2->mip_solves;
    m->mip_cuts = m2->mip_cuts;
    m->mip_heur = m2->mip_heur;
    m->mip_first_inc = m2->mip_first_inc;
    m->mip_rcfix_n = m2->mip_rcfix_n;
    m->mip_prop_n = m2->mip_prop_n;
    m->mip_sym_gen = m2->mip_sym_gen;
    m->mip_sym_orbits = m2->mip_sym_orbits;
    m->mip_bound = m2->mip_bound;
    m->mip_start_taken = m2->mip_start_taken;
    m->mip_has_incumbent = false;
    m->solve_status = outcome;
    m->solve_work = m2->solve_work + pre_work;
    m->solve_iters = m2->solve_iters;
    if (outcome == JAOS_SOLVE_INFEASIBLE && m2->farkas_ok &&
        !root_certifies(m, m2))
        root_certificate(m, nullptr, &m->solve_work);
    mp_pseudo(m, m2, s, map);
    if (m2->mip_pool_n > 0) {
        m->mip_pool_x = jm_alloc_array(m2->mip_pool_n * (nc > 0 ? nc : 1),
                                       sizeof *m->mip_pool_x);
        m->mip_pool_obj = jm_alloc_array(m2->mip_pool_n,
                                         sizeof *m->mip_pool_obj);
        if (m->mip_pool_x == nullptr || m->mip_pool_obj == nullptr)
            goto done;
        for (int64_t k = 0; k < m2->mip_pool_n; k++) {
            double *px = m->mip_pool_x + k * nc;
            mp_postsolve(s, map, m2->num_col,
                         m2->mip_pool_x + k * m2->num_col, px);
            m->mip_pool_obj[k] = jm_model_objective_at(m, px);
        }
        m->mip_pool_n = m2->mip_pool_n;
    }
    if (m2->mip_has_incumbent && m2->mip_inc_x != nullptr) {
        mp_postsolve(s, map, m2->num_col, m2->mip_inc_x, x);
        m->mip_inc_x = x;
        x = nullptr;
        m->mip_has_incumbent = true;
        m->mip_inc_obj = jm_model_objective_at(m, m->mip_inc_x);
        if (outcome == JAOS_SOLVE_OPTIMAL)
            m->mip_bound = m->mip_inc_obj;
    }
    if (outcome == JAOS_SOLVE_OPTIMAL) {
        int64_t extra = 0;
        if (jm_model_ensure_solution_arrays(m) != JAOS_OK)
            goto done;
        *again = !m->mip_has_incumbent ||
                 !republish_at_the_incumbent(m, m->mip_inc_x, nc, nr, m, &extra);
        m->solve_work += extra;
        if (!*again) {
            m->sol_basis_ok = jm_model_basis_count_ok(m);
            jm_model_publish_objective(m);
            jm_mip_take_published(m);
        }
    }
    st = JAOS_OK;
done:
    free(x);
    return st;
}

static bool mp_outcome_stands(jaos_solve_status outcome)
{
    return outcome == JAOS_SOLVE_OPTIMAL || outcome == JAOS_SOLVE_WORK_LIMIT ||
           outcome == JAOS_SOLVE_TIME_LIMIT ||
           outcome == JAOS_SOLVE_NODE_LIMIT || outcome == JAOS_SOLVE_INTERRUPTED;
}

static bool mp_map_cuts(const mp_state *s, const int64_t *map, int64_t nc2,
                        const cutbuf *from, int64_t from_lp, cutbuf *to,
                        int64_t *to_lp)
{
    int64_t *const inv = jm_alloc_array(s->nc, sizeof *inv);
    double *const mul = jm_alloc_array(s->nc, sizeof *mul);
    double *const add = jm_alloc_array(s->nc, sizeof *add);
    double *const acc = jm_calloc_array(nc2, sizeof *acc);
    bool *const seen = jm_calloc_array(nc2, sizeof *seen);
    to->start = jm_alloc_array(from->n + 1, sizeof *to->start);
    to->idx = jm_alloc_array(from->nnz, sizeof *to->idx);
    to->val = jm_alloc_array(from->nnz, sizeof *to->val);
    to->lo = jm_alloc_array(from->n, sizeof *to->lo);
    to->eff = jm_alloc_array(from->n, sizeof *to->eff);
    const bool ok = inv && mul && add && acc && seen && to->start && to->idx &&
                    to->val && to->lo && to->eff;
    if (ok) {
        to->cap_start = from->n + 1;
        to->cap_lo = to->cap_eff = from->n;
        to->cap_idx = to->cap_val = from->nnz;
        for (int64_t k = 0; k < nc2; k++) {
            inv[map[k]] = k;
            mul[map[k]] = 1.0;
            add[map[k]] = 0.0;
        }
        for (int64_t t = s->nsub - 1; t >= 0; t--) {
            const mp_sub *const b = &s->sub[t];
            inv[b->drop] = b->team_n > 0 || b->keep <= -2 ? -2
                           : b->keep < 0 ? -1 : inv[b->keep];
            mul[b->drop] = b->keep < 0 ? 0.0 : b->mul * mul[b->keep];
            add[b->drop] = b->keep < 0 ? b->add : b->mul * add[b->keep] + b->add;
        }
        to->start[0] = 0;
        for (int64_t r = 0; r < from->n; r++) {
            const int64_t first = to->nnz;
            double lo = from->lo[r];
            bool lost = false;
            for (int64_t p = from->start[r]; p < from->start[r + 1]; p++) {
                const int64_t j = from->idx[p], k = inv[j];
                lo -= from->val[p] * add[j];
                lost = lost || k == -2;
                if (k < 0)
                    continue;
                if (!seen[k]) {
                    seen[k] = true;
                    to->idx[to->nnz++] = k;
                }
                acc[k] += from->val[p] * mul[j];
            }
            int64_t w = first;
            for (int64_t p = first; p < to->nnz; p++) {
                const int64_t k = to->idx[p];
                if (acc[k] != 0.0) {
                    to->idx[w] = k;
                    to->val[w++] = acc[k];
                }
                acc[k] = 0.0;
                seen[k] = false;
            }
            to->nnz = w;
            if (lost)
                to->nnz = first;
            if (lost || w == first)
                continue;
            to->lo[to->n] = lo;
            if (from->eff != nullptr)
                to->eff[to->n] = from->eff[r];
            to->start[++to->n] = w;
            *to_lp += r < from_lp;
        }
    }
    free(inv); free(mul); free(add); free(acc); free(seen);
    return ok;
}

static jaos_status mp_tree_again(jaos_model *m, const cutbuf *cuts,
                                 int64_t cuts_lp, bool *done)
{
    *done = false;
    if (!(m->cfg.mip_presolve_set ? m->cfg.mip_presolve : MIP_PRESOLVE) ||
        jm_model_has_conic(m) || jm_model_has_quadratic(m) || m->num_sos > 0 ||
        m->col_semi != nullptr || m->row_ind_col != nullptr ||
        m->cfg.incumbent_cb != nullptr || m->cfg.node_cb != nullptr)
        return JAOS_OK;
    const double t0 = now_seconds();
    mp_state s = {0};
    cutbuf mapped = {0};
    int64_t passes = 0, pre_work = 0, *map = nullptr;
    jaos_model *m2 = nullptr;
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (mp_contract(m, &s, false, &passes, jm_deadline(t0, m->cfg.time_limit),
                    &pre_work) != 0)
        goto out;
    if (s.nsub == 0 && s.rows == 0 && s.entries == 0 && s.packed == 0 &&
        s.merged == 0 && s.replaced == 0 && s.held == 0) {
        st = JAOS_OK;
        goto out;
    }
    map = jm_alloc_array(m->num_col, sizeof *map);
    if (map == nullptr)
        goto out;
    m2 = mp_build(m, &s, map);
    bb_restart again = {0};
    if (m2 == nullptr ||
        !mp_map_cuts(&s, map, m2->num_col, cuts, cuts_lp, &mapped, &again.cuts_lp))
        goto out;
    again.cuts = mapped;
    pre_work += m->num_nz + m->num_col + m->num_row + cuts->nnz;
    jm_log(m, JAOS_LOG_SUMMARY,
           "MIP presolve again after the restart: %lld columns fixed or "
           "substituted out and %lld rows dropped: %lld rows and %lld columns "
           "left", (long long)s.nsub, (long long)(s.rows + s.equations),
           (long long)m2->num_row, (long long)m2->num_col);
    m2->mip_base_nodes = m->mip_base_nodes;
    m2->mip_base_work = m->mip_base_work + pre_work;
    m2->mip_base_iters = m->mip_base_iters;
    if (m->cfg.work_limit > 0)
        m2->cfg.work_limit = m->cfg.work_limit > pre_work
                                 ? m->cfg.work_limit - pre_work : 1;
    m2->cfg.time_limit = time_left(m, t0);
    st = bb_tree(m2, &again);
    if (st != JAOS_OK) {
        jm_set_err(m, "%s", m2->err);
        goto out;
    }
    if (mp_outcome_stands(m2->solve_status)) {
        bool wrong = false;
        st = mp_adopt(m, m2, &s, map, m2->solve_status, pre_work, &wrong);
        *done = !wrong;
        m->solve_time = now_seconds() - t0;
    }
out:
    jaos_model_free(m2);
    mp_free(&s);
    cutbuf_free(&mapped);
    free(map);
    return st;
}

jaos_status jm_branch_and_bound(jaos_model *m)
{
    const double t0 = now_seconds();
    m->mip_started = t0;
    if (!mp_eligible(m))
        return bb_run_marked(m);
    const int64_t nc = m->num_col, nr = m->num_row;
    mp_state s = {0};
    mp_user u = {0};
    int64_t passes = 0, pre_work = 0;
    int64_t *map = nullptr;
    jaos_model *m2 = nullptr;
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (mp_contract(m, &s, true, &passes, jm_deadline(t0, m->cfg.time_limit),
                    &pre_work) != 0)
        goto out;
    if (s.nsub == 0 && s.nflip == 0 && s.rows == 0 && s.entries == 0 &&
        s.packed == 0 && s.merged == 0 && s.replaced == 0 && s.held == 0 &&
        s.ended == 0) {
        mp_free(&s);
        return bb_run_after(m, pre_work, t0);
    }
    map = jm_alloc_array(nc > 0 ? nc : 1, sizeof *map);
    if (map == nullptr)
        goto out;
    m2 = mp_build(m, &s, map);
    pre_work += m->num_nz + nc + nr;
    if (m2 == nullptr) {
        st = bb_run_after(m, pre_work, t0);
        goto out;
    }
    if (s.nflip > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld columns are mirrored, so that the tree "
               "reads each column in one sign whatever sign it was written in",
               (long long)s.nflip);
    if (s.nsub > 0 || s.rows > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld columns substituted out by an equality row, "
               "%lld fixed, %lld of them sent to one side by their cost and "
               "rows or by a twin, and %lld other rows dropped in %lld passes: "
               "%lld rows and %lld columns left",
               (long long)(s.nsub - s.fixed - s.singles - s.followers -
                           s.shares), (long long)s.fixed,
               (long long)s.dominated, (long long)s.rows, (long long)passes,
               (long long)m2->num_row, (long long)m2->num_col);
    if (s.costed > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld columns of cost leave through the one "
               "equality row that holds them", (long long)s.costed);
    if (s.ended > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld integer columns end where no row needs "
               "more of them", (long long)s.ended);
    if (s.entries > 0 || s.packed > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld coefficients lowered to what their row "
               "needs of them, and %lld rows added over binaries that "
               "together leave a continuous column no value",
               (long long)s.entries, (long long)s.packed);
    if (s.alike > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld rows that differ only in which integer "
               "column opens them became %lld, and their continuous columns "
               "were summed",
               (long long)s.alike, (long long)s.alike_to);
    if (s.joined > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld pairs of opposite rows whose sides meet "
               "became one equality",
               (long long)s.joined);
    if (s.replaced > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld integer columns written as the rest of an "
               "equality in their other rows",
               (long long)s.replaced);
    if (s.merged > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld binaries joined a row that lets one of "
               "its columns be 1, because other rows let none of them be 1 "
               "beside any column there",
               (long long)s.merged);
    if (s.followers > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld columns follow a binary that a row ties "
               "them to and nothing else holds back",
               (long long)s.followers);
    if (s.singles > s.costed)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld columns of no cost that sit in one row "
               "taken out, their bounds moved to the row's sides",
               (long long)(s.singles - s.costed));
    if (s.probes > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld binaries tried at 1 and at 0 in %lld rounds "
               "and %lld work units, %lld of them fixed because one side "
               "leaves a row no value",
               (long long)s.probes, (long long)s.probe_rounds,
               (long long)s.probe_work, (long long)s.probed);
    if (s.held > 0)
        jm_log(m, JAOS_LOG_SUMMARY,
               "MIP presolve: %lld columns took a bound that holds with a "
               "binary at 1 and at 0, and kept it", (long long)s.held);
    if (m->cfg.incumbent_cb != nullptr || m->cfg.node_cb != nullptr) {
        if (!mp_user_init(&u, &s, map, m2->num_col))
            goto out;
        m2->mip_user = &u;
    }
    m2->cfg.time_limit = time_left(m, t0);
    if (m->cfg.work_limit > 0)
        m2->cfg.work_limit = m->cfg.work_limit > pre_work
                                 ? m->cfg.work_limit - pre_work : 1;
    st = jm_branch_and_bound(m2);
    if (st != JAOS_OK) {
        jm_set_err(m, "%s", m2->err);
        goto out;
    }
    const jaos_solve_status outcome = m2->solve_status;
    if (!mp_outcome_stands(outcome) &&
        (s.nsub > 0 || (outcome != JAOS_SOLVE_INFEASIBLE &&
                        outcome != JAOS_SOLVE_UNBOUNDED))) {
        st = bb_run_after(m, m2->solve_work + pre_work, t0);
        goto out;
    }

    bool again = false;
    st = mp_adopt(m, m2, &s, map, outcome, pre_work, &again);
    if (st == JAOS_OK && again) {
        st = bb_run_after(m, m->solve_work, t0);
        goto out;
    }
    if (st != JAOS_OK)
        goto out;
    m->solve_time = now_seconds() - t0;
out:
    jaos_model_free(m2);
    mp_free(&s);
    mp_user_free(&u);
    free(map);
    return st;
}
