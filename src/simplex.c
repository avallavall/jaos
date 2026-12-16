/* SPDX-License-Identifier: Apache-2.0 */

#include "jaos_internal.h"
#include "jaos_sys.h"

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

constexpr double PRIMAL_TOL    = 1e-7;
constexpr double PIVOT_MIN     = 1e-9;

constexpr double PIVOT_MARGIN  = 1.0;

constexpr double PRIMAL_HARRIS_DELTA = 0.5;
constexpr double PROBE_CERT_TOL = 1e-6;
constexpr double PRESOLVE_CERT_TOL = 1e-9;

constexpr double DUAL_TOL      = 1e-9;

constexpr double LU_UPDATE_TOL = 1e-9;

constexpr double DSE_MIN = 1e-12;

constexpr double DSE_DRIFT = 10.0;

#ifndef JAOS_DSE_GUESS_RESTARTS
#define JAOS_DSE_GUESS_RESTARTS 64
#endif
constexpr int64_t DSE_GUESS_RESTARTS = JAOS_DSE_GUESS_RESTARTS;
constexpr int64_t DSE_RESOLVE_EXACT = 1;

constexpr double DEVEX_RESET = 3.0;

constexpr double DUAL_DEVEX_RESET = 10.0;

constexpr int64_t SPARSE_ALPHA_DEN = 4;

constexpr int64_t SPARSE_RHO_DEN = 4;

constexpr int64_t SPARSE_COL_DEN = 8;

constexpr int64_t BFRT_BLOCK = 64;

constexpr int64_t REFACTOR_EVERY = 64;

constexpr int64_t VERIFY_UPDATES = 8;

constexpr double LU_AGREE_TOL = 1e-5;

constexpr int64_t LOG_EVERY = 1000;

constexpr int64_t PROGRESS_EVERY = 64;

constexpr double ARTIFICIAL_BOUND = 1e10;

constexpr int64_t ITER_SANITY_FACTOR = 200;

static_assert(ITER_SANITY_FACTOR >= 60,
              "the iteration cap is shared across phases (D196)");

constexpr int64_t STALL_FACTOR = 10;

constexpr int64_t PERTURB_STALL_FACTOR = 1;

constexpr int64_t PERTURB_DEGENERATE_STEPS = 200;

#ifndef JAOS_DUAL_PERTURB
#define JAOS_DUAL_PERTURB 1e-6
#endif
constexpr double DUAL_PERTURB = JAOS_DUAL_PERTURB;

constexpr double PHASE1_RISE_MAX = 1.0;

constexpr double NOISE_MARGIN = 1e5;

constexpr int64_t SETTLE_ROUNDS = 32;
constexpr int64_t POLISH_ROUNDS = 4;
constexpr double LOAN_ROUND_ULPS = 8.0;
constexpr double INFEAS_CHECK_UNDER = 1e-3;
constexpr double INFEAS_ROUND_ULPS = 2.0;
constexpr double LU_PIVOT_TOL_STRICT = 0.5;
constexpr double PRIMAL_LEFT = 1e-5;
constexpr double ROW_LEFT = 1e-6;
constexpr int64_t PRIMAL_TRIES = 2;
constexpr int64_t SETTLE_ROUNDS_PRIMAL = 256;

constexpr int64_t SETTLE_ROUNDS_FREE = 8;

constexpr int64_t WARM_REPAIR_MAX_SHORT = 8;

constexpr int64_t PROBE_LANES_MAX = 64;

typedef enum { NOT_FAKE = 0, FAKE_LO, FAKE_UP } jm_fake;

typedef struct {
    jaos_model *m;
    int64_t nrow, ncol, nvar;

    double *av;

    double *arv;
    int64_t *pr_index, *pr_nb, *pr_at, *pr_k;
    bool pr_ok;

    double *lo, *up, *cost;
    double *cost0;
    double *shift;

    jm_var_status *status;
    int64_t *basis;
    int64_t *where;

    jm_fake *fake;

    double *xb;
    double *d;

    double *dse;

    double *pviol;
    double *blo, *bup;
    bool pviol_ok;
    uint64_t *ibits;

    double *devex;
    uint64_t *devref;
    bool devex_on;
    bool devex_stale;
    bool pse_on;
    double *pse_tau;

    jm_lu lu;
    jm_work work;

    double *col;
    double *raw;

    double *rhsc;
    double *resc;

    double *y;
    double *rho;
    double *tau;
    double *alpha;

    double farkas_sign;
    int64_t farkas_basic;

    double *uray;
    bool uray_ok;

    int64_t *apat;
    int64_t anpat;
    uint64_t *amark;

    uint64_t *nbmark;

    int64_t *rpat;
    int64_t nrpat;
    bool rho_by_pattern;
    int64_t raw_var;
    uint64_t *rmark;

    int64_t *cpat;
    int64_t ncpat;

    int64_t *cwr;
    int64_t ncwr;
    int64_t *twr;
    int64_t ntwr;
    int64_t *fin;
    uint64_t *fmark;

    int64_t *cand;
    double *rnum, *rden;

    int64_t *prow;
    double *pnum, *pden;
    double *rrange;
    double *rratio;
    int64_t *rhead;

#ifndef NDEBUG

    int64_t *dbg_cand;
    double *dbg_rnum, *dbg_rden;
    double *dbg_rrange;

    double *dbg_col;

    int64_t dbg_piv_since_verify;
#endif

    int64_t *bs, *bi;
    double *bv;
    int64_t bi_cap, bv_cap;

    jm_var_status *sav_status;
    int64_t *sav_basis;
    double *sav_lo, *sav_up;
    jm_fake *sav_fake;

    jm_var_status *bst_status;
    int64_t *bst_basis;
    double *bst_lo, *bst_up;
    jm_fake *bst_fake;
    double bst_obj;

    double bst_dviol;
    double bst_rel;
    bool bst_valid;

    int64_t settle_round;
    int64_t walk_from, settle_from;

    double started;
    int64_t iters;
    bool needs_refactor;
    bool lu_fresh;

    bool verified;

    bool shift_pending;

    bool costs_perturbed;
    int64_t n_perturb;
    int64_t degen_run;
    bool early_perturb_off;
    bool early_perturbed;
    bool early_stalled;

    bool primal_run;
    bool no_loans;
    bool finishing, strict, unproven;
    double finish_breach;

    bool dse_guess;
    bool cold;
    int64_t n_guess_restart;
    bool dse_exact_pending;
    bool resolve_exact_done;
    bool dual_devex;
    bool dual_devex_stale;
    uint64_t *dref;

    bool duals_dirty;

    double infeas_best;
    int64_t last_gain;
    bool bland;

    double dinfeas_best;

    double primal_tol;
    double dual_tol;

    int64_t n_refactor;
    int64_t n_weight_restart;
    int64_t n_pse_exact;
    int64_t n_pse_cheap;
    int64_t n_bland;

    int64_t n_stability;

    int64_t n_primal_iters;

    int64_t n_phase1_iters;

    double *c1;

    int64_t *c1_at;
    int64_t n_c1_at;

    bool in_phase1;

    int stage;
    bool resuming;
    int64_t p1_entered;
    double p1_best_total;
    int64_t p2_entered;

    bool held_valid, held_below;
    int64_t held_row;
    double held_violation, held_total;

    double cut_lag, cut_bound;
    bool cut_hit;
    double zobj;
    bool zobj_ok;
} sx;

enum { STAGE_NONE = 0, STAGE_DUAL, STAGE_PRIMAL_PHASE1, STAGE_PRIMAL,
       STAGE_REENTER };

typedef struct {
    sx s;
    jm_presolve p;
    bool reduced, allow_warm, allow_loan_free, allow_early_perturb, warm,
        quad_probe;
    int64_t barrier_iters;
    double elapsed;
    jm_config cfg;
} jm_parked;

static inline void set_verified(sx *s, bool v)
{
    s->verified = v;
#ifndef NDEBUG
    s->dbg_piv_since_verify = 0;
#endif
}

static inline bool verified_fresh(const sx *s)
{
    assert(!s->verified || s->dbg_piv_since_verify == 0);
    return s->verified;
}

static void sx_free(sx *s)
{
    free(s->av); free(s->arv);
    free(s->pr_index); free(s->pr_nb); free(s->pr_at); free(s->pr_k);
    free(s->lo); free(s->up); free(s->cost); free(s->cost0); free(s->shift);
    free(s->status); free(s->basis); free(s->where);
    free(s->xb); free(s->d); free(s->dse);
    free(s->pviol); free(s->ibits);
    free(s->blo); free(s->bup);
    free(s->devex); free(s->devref); free(s->pse_tau); free(s->dref);
    free(s->col); free(s->raw); free(s->rhsc); free(s->resc);
    free(s->y); free(s->rho);
    free(s->tau); free(s->alpha); free(s->apat); free(s->amark);
    free(s->nbmark);
    free(s->rpat); free(s->rmark); free(s->cpat);
    free(s->cwr); free(s->twr); free(s->fin); free(s->fmark);
    free(s->cand); free(s->rnum); free(s->rden); free(s->rrange);
    free(s->rratio); free(s->rhead);
    free(s->prow); free(s->pnum); free(s->pden);
#ifndef NDEBUG
    free(s->dbg_cand); free(s->dbg_rnum); free(s->dbg_rden);
    free(s->dbg_rrange); free(s->dbg_col);
#endif
    free(s->bs); free(s->bi); free(s->bv);
    free(s->fake); free(s->c1); free(s->c1_at);
    free(s->uray);
    free(s->sav_status); free(s->sav_basis);
    free(s->sav_lo); free(s->sav_up); free(s->sav_fake);
    free(s->bst_status); free(s->bst_basis);
    free(s->bst_lo); free(s->bst_up); free(s->bst_fake);
    jm_lu_free(&s->lu);
    memset(s, 0, sizeof *s);
}

typedef struct {
    sx s;
    sx tmpl;
    bool tmpl_ok;
    jm_presolve p;
    bool reduced;
} jm_kept;

#ifndef NDEBUG
#define SX_DEBUG_ARRAYS(X) \
    X(dbg_cand, s->nvar) X(dbg_rnum, s->nvar) X(dbg_rden, s->nvar) \
    X(dbg_rrange, s->nvar) X(dbg_col, s->nrow)
#else
#define SX_DEBUG_ARRAYS(X)
#endif

#define SX_ARRAYS(X) \
    X(av, s->m->num_nz) X(arv, s->m->num_nz) X(pr_index, s->m->num_nz) \
    X(pr_at, s->m->num_nz) X(pr_k, s->m->num_nz) X(pr_nb, s->nrow) \
    X(lo, s->nvar) X(up, s->nvar) X(cost, s->nvar) X(cost0, s->nvar) \
    X(shift, s->nvar) X(status, s->nvar) X(basis, s->nrow) \
    X(where, s->nvar) X(fake, s->nvar) X(xb, s->nrow) X(d, s->nvar) \
    X(dse, s->nrow) X(pviol, s->nrow) X(blo, s->nrow) X(bup, s->nrow) \
    X(ibits, (s->nrow + 63) / 64 + 1) \
    X(devex, s->nvar) X(devref, (s->nvar + 63) / 64) X(pse_tau, s->nrow) \
    X(col, s->nrow) X(raw, s->nrow) X(rhsc, s->nrow) X(resc, s->nrow) \
    X(y, s->nrow) X(rho, s->nrow) X(tau, s->nrow) X(alpha, s->nvar) \
    X(uray, s->ncol) X(apat, s->nvar) X(amark, (s->nvar + 63) / 64) \
    X(nbmark, (s->nvar + 63) / 64) X(rpat, s->nrow) \
    X(rmark, (s->nrow + 63) / 64) X(cpat, s->nrow) X(cand, s->nvar) \
    X(cwr, s->nrow) X(twr, s->nrow) X(fin, s->nrow) \
    X(fmark, (s->nrow + 63) / 64) \
    X(rnum, s->nvar) X(rden, s->nvar) X(prow, s->nrow) X(pnum, s->nrow) \
    X(pden, s->nrow) X(rrange, s->nvar) X(rratio, s->nvar) \
    X(rhead, s->nvar / BFRT_BLOCK + 1) \
    X(bs, s->nrow + 1) X(sav_status, s->nvar) X(sav_basis, s->nrow) \
    X(sav_lo, s->nvar) X(sav_up, s->nvar) X(sav_fake, s->nvar) \
    X(bst_status, s->nvar) X(bst_basis, s->nrow) X(bst_lo, s->nvar) \
    X(bst_up, s->nvar) X(bst_fake, s->nvar) X(dref, (s->nvar + 63) / 64) \
    X(c1, s->nvar) X(c1_at, s->nrow) SX_DEBUG_ARRAYS(X)

static bool sx_put(void **dst, const void *src, int64_t n, size_t el)
{
    if (src == nullptr) {
        free(*dst);
        *dst = nullptr;
        return true;
    }
    if (*dst == nullptr && (*dst = jm_alloc_array(n, el)) == nullptr)
        return false;
    if (n > 0)
        memcpy(*dst, src, (size_t)n * el);
    return true;
}

static bool sx_put_grown(void **dst, int64_t *cap, const void *src,
                         int64_t n, size_t el)
{
    if (src == nullptr || n <= 0)
        return true;
    if (*cap < n) {
        void *g = jm_realloc_array(*dst, n, el);
        if (g == nullptr)
            return false;
        *dst = g;
        *cap = n;
    }
    memcpy(*dst, src, (size_t)n * el);
    return true;
}

static bool sx_assign(sx *s, const sx *t)
{
    assert(t->cost == nullptr || t->cost != t->c1);
    const sx own = *s;
    *s = *t;
#define SX_OWN(f, n) s->f = own.f;
    SX_ARRAYS(SX_OWN)
#undef SX_OWN
    s->m = own.m;
    s->lu = own.lu;
    s->work = own.work;
    s->bi = own.bi;
    s->bv = own.bv;
    s->bi_cap = own.bi_cap;
    s->bv_cap = own.bv_cap;
    bool ok = true;
#define SX_PUT(f, n) \
    ok = ok && sx_put((void **)&s->f, t->f, (n), sizeof *s->f);
    SX_ARRAYS(SX_PUT)
#undef SX_PUT
    ok = ok && sx_put_grown((void **)&s->bi, &s->bi_cap, t->bi, t->bi_cap,
                            sizeof *s->bi);
    ok = ok && sx_put_grown((void **)&s->bv, &s->bv_cap, t->bv, t->bv_cap,
                            sizeof *s->bv);
    s->lu.ftran_density[0] = t->lu.ftran_density[0];
    s->lu.ftran_density[1] = t->lu.ftran_density[1];
    return ok;
}

static bool sx_clone(sx *d, const sx *t)
{
    *d = *t;
#define SX_NULL(f, n) d->f = nullptr;
    SX_ARRAYS(SX_NULL)
#undef SX_NULL
    d->bi = nullptr;
    d->bv = nullptr;
    d->bi_cap = 0;
    d->bv_cap = 0;
    jm_lu_init(&d->lu);
    if (sx_assign(d, t))
        return true;
    sx_free(d);
    return false;
}

static void kept_free(jm_kept *k)
{
    if (k == nullptr)
        return;
    sx_free(&k->s);
    if (k->tmpl_ok)
        sx_free(&k->tmpl);
    if (k->reduced)
        jm_presolve_free(&k->p);
    free(k);
}

void jm_model_drop_parked(jaos_model *m)
{
    if (m->kept != nullptr) {
        kept_free(m->kept);
        m->kept = nullptr;
    }
    jm_parked *pk = m->parked;
    if (pk == nullptr)
        return;
    m->parked = nullptr;
    sx_free(&pk->s);
    jm_presolve_free(&pk->p);
    free(pk);
}

static bool park_fits(const jaos_model *m, const jm_parked *pk)
{
    const jm_config *a = &m->cfg, *b = &pk->cfg;
    return a->force_primal == b->force_primal && a->barrier == b->barrier &&
           a->pdlp == b->pdlp && a->concurrent == b->concurrent &&
           a->primal_devex == b->primal_devex &&
           a->primal_dantzig == b->primal_dantzig &&
           a->primal_tol == b->primal_tol && a->dual_tol == b->dual_tol &&
           a->node_solve == b->node_solve &&
           pk->s.nrow + pk->s.ncol > 0;
}

static jaos_status sx_init(sx *s, jaos_model *m)
{
    memset(s, 0, sizeof *s);
    jm_lu_init(&s->lu);
    s->m = m;
    s->nrow = m->num_row;
    s->ncol = m->num_col;
    s->nvar = m->num_col + m->num_row;
    s->cut_lag = INFINITY;

    s->primal_tol = m->cfg.primal_tol > 0.0 ? m->cfg.primal_tol : PRIMAL_TOL;
    s->dual_tol   = m->cfg.dual_tol   > 0.0 ? m->cfg.dual_tol   : DUAL_TOL;
    s->primal_run = m->cfg.force_primal;

    if (!m->scale_valid) {
        jaos_status st = jm_model_scale(m, JM_SCALE_CURTIS_REID);
        if (st != JAOS_OK)
            return st;
    }

    {
        jaos_status st = jm_model_ensure_rowwise(m);
        if (st != JAOS_OK)
            return st;
    }

    s->av     = jm_alloc_array(m->num_nz, sizeof(double));
    s->arv    = jm_alloc_array(m->num_nz, sizeof(double));
    s->pr_index = jm_alloc_array(m->num_nz > 0 ? m->num_nz : 1,
                                 sizeof(int64_t));
    s->pr_at  = jm_alloc_array(m->num_nz > 0 ? m->num_nz : 1, sizeof(int64_t));
    s->pr_k   = jm_alloc_array(m->num_nz > 0 ? m->num_nz : 1, sizeof(int64_t));
    s->pr_nb  = jm_alloc_array(s->nrow > 0 ? s->nrow : 1, sizeof(int64_t));
    s->lo     = jm_alloc_array(s->nvar, sizeof(double));
    s->up     = jm_alloc_array(s->nvar, sizeof(double));
    s->cost   = jm_calloc_array(s->nvar, sizeof(double));
    s->cost0  = jm_calloc_array(s->nvar, sizeof(double));
    s->shift  = jm_calloc_array(s->nvar, sizeof(double));
    s->status = jm_alloc_array(s->nvar, sizeof(jm_var_status));
    s->basis  = jm_alloc_array(s->nrow, sizeof(int64_t));
    s->where  = jm_alloc_array(s->nvar, sizeof(int64_t));
    s->xb     = jm_calloc_array(s->nrow, sizeof(double));
    s->d      = jm_calloc_array(s->nvar, sizeof(double));
    s->dse    = jm_alloc_array(s->nrow, sizeof(double));
    s->pviol  = jm_alloc_array(s->nrow, sizeof(double));
    s->ibits  = jm_calloc_array((s->nrow + 63) / 64 + 1, sizeof(uint64_t));
    s->blo    = jm_alloc_array(s->nrow, sizeof(double));
    s->bup    = jm_alloc_array(s->nrow, sizeof(double));
    s->devex  = jm_alloc_array(s->nvar, sizeof(double));
    s->devref = jm_calloc_array((s->nvar + 63) / 64, sizeof(uint64_t));
    s->devex_on = false;
    s->devex_stale = false;
    s->dref   = jm_calloc_array((s->nvar + 63) / 64, sizeof(uint64_t));
    s->pse_tau = jm_alloc_array(s->nrow > 0 ? s->nrow : 1, sizeof(double));
    s->col    = jm_calloc_array(s->nrow, sizeof(double));
    s->raw    = jm_calloc_array(s->nrow, sizeof(double));
    s->rhsc   = jm_calloc_array(s->nrow, sizeof(double));
    s->resc   = jm_calloc_array(s->nrow, sizeof(double));
    s->y      = jm_calloc_array(s->nrow, sizeof(double));
    s->rho    = jm_calloc_array(s->nrow, sizeof(double));
    s->tau    = jm_calloc_array(s->nrow, sizeof(double));
    s->alpha  = jm_calloc_array(s->nvar, sizeof(double));
    s->apat   = jm_alloc_array(s->nvar, sizeof(int64_t));
    s->amark  = jm_calloc_array((s->nvar + 63) / 64, sizeof(uint64_t));
    s->nbmark = jm_calloc_array((s->nvar + 63) / 64, sizeof(uint64_t));
    s->rpat   = jm_alloc_array(s->nrow, sizeof(int64_t));
    s->rmark  = jm_calloc_array((s->nrow + 63) / 64, sizeof(uint64_t));
    s->cpat   = jm_alloc_array(s->nrow, sizeof(int64_t));
    s->cwr    = jm_alloc_array(s->nrow > 0 ? s->nrow : 1, sizeof(int64_t));
    s->twr    = jm_alloc_array(s->nrow > 0 ? s->nrow : 1, sizeof(int64_t));
    s->fin    = jm_alloc_array(s->nrow > 0 ? s->nrow : 1, sizeof(int64_t));
    s->fmark  = jm_calloc_array((s->nrow + 63) / 64 + 1, sizeof(uint64_t));
    s->ncwr   = 0;
    s->ntwr   = 0;
    s->ncpat  = -1;
    s->anpat  = -1;
    s->nrpat  = -1;
    s->raw_var = -1;
    s->duals_dirty = true;
    s->cand   = jm_alloc_array(s->nvar, sizeof(int64_t));
    s->rnum   = jm_alloc_array(s->nvar, sizeof(double));
    s->rden   = jm_alloc_array(s->nvar, sizeof(double));
    s->rrange = jm_alloc_array(s->nvar, sizeof(double));
    s->rratio = jm_alloc_array(s->nvar, sizeof(double));
    s->rhead  = jm_alloc_array(s->nvar / BFRT_BLOCK + 1, sizeof(int64_t));
    s->prow   = jm_alloc_array(s->nrow, sizeof(int64_t));
    s->pnum   = jm_alloc_array(s->nrow, sizeof(double));
    s->pden   = jm_alloc_array(s->nrow, sizeof(double));
    s->bs     = jm_alloc_array(s->nrow + 1, sizeof(int64_t));
    s->fake   = jm_calloc_array(s->nvar, sizeof *s->fake);
    s->uray   = jm_calloc_array(s->ncol, sizeof(double));

    if (!s->av || !s->arv || !s->pr_index || !s->pr_at || !s->pr_k ||
        !s->pr_nb || !s->lo || !s->up || !s->cost || !s->cost0 ||
        !s->shift ||
        !s->status || !s->basis ||
        !s->where || !s->xb || !s->d || !s->dse || !s->pviol ||
        !s->blo || !s->bup ||
        !s->ibits ||
        !s->devex || !s->devref ||
        !s->pse_tau || !s->dref ||
        !s->col || !s->raw || !s->rhsc || !s->resc ||
        !s->y || !s->rho || !s->tau || !s->alpha || !s->apat || !s->amark ||
        !s->nbmark ||
        !s->rpat || !s->rmark || !s->cpat || !s->cand || !s->rnum ||
        !s->cwr || !s->twr || !s->fin || !s->fmark ||
        !s->rden || !s->rrange || !s->rratio || !s->rhead || !s->prow ||
        !s->pnum || !s->pden ||
        !s->bs || !s->fake || !s->uray) {
        sx_free(s);
        return JAOS_ERR_OUT_OF_MEMORY;
    }

#ifndef NDEBUG

    s->dbg_cand   = jm_alloc_array(s->nvar, sizeof(int64_t));
    s->dbg_rnum   = jm_alloc_array(s->nvar, sizeof(double));
    s->dbg_rden   = jm_alloc_array(s->nvar, sizeof(double));
    s->dbg_rrange = jm_alloc_array(s->nvar, sizeof(double));
    s->dbg_col    = jm_alloc_array(s->nrow, sizeof(double));
    if (!s->dbg_cand || !s->dbg_rnum || !s->dbg_rden || !s->dbg_rrange ||
        !s->dbg_col) {
        sx_free(s);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
#endif

    const double *rho = m->row_scale, *gamma = m->col_scale;

    for (int64_t j = 0; j < s->ncol; j++)
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            s->av[k] = rho[m->a_index[k]] * m->a_value[k] * gamma[j];

    for (int64_t i = 0; i < s->nrow; i++)
        for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
            s->arv[p] = rho[i] * m->ar_value[p] * gamma[m->ar_index[p]];
            s->pr_index[p] = m->ar_index[p];
        }
    s->pr_ok = true;
    for (int64_t i = 0; i < s->nrow; i++)
        s->pr_nb[i] = m->ar_start[i];
    for (int64_t j = 0; j < s->ncol && s->pr_ok; j++)
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t p = s->pr_nb[m->a_index[k]]++;
            if (m->ar_index[p] != j) {
                s->pr_ok = false;
                break;
            }
            s->pr_at[k] = p;
            s->pr_k[p] = k;
        }
    for (int64_t i = 0; i < s->nrow; i++)
        s->pr_nb[i] = m->ar_start[i + 1] - m->ar_start[i];

    const double sigma = (m->sense == JAOS_MAXIMIZE) ? -1.0 : 1.0;
    for (int64_t j = 0; j < s->ncol; j++) {
        s->lo[j] = m->col_lower[j] / gamma[j];
        s->up[j] = m->col_upper[j] / gamma[j];
        s->cost[j] = sigma * m->col_cost[j] * gamma[j];
    }
    for (int64_t i = 0; i < s->nrow; i++) {
        s->lo[s->ncol + i] = m->row_lower[i] * rho[i];
        s->up[s->ncol + i] = m->row_upper[i] * rho[i];
        s->cost[s->ncol + i] = 0.0;
    }

    memcpy(s->cost0, s->cost, (size_t)s->nvar * sizeof *s->cost0);

#ifndef NDEBUG

    for (int64_t j = 0; j < s->ncol; j++) {
        assert(isfinite(s->lo[j]) == isfinite(m->col_lower[j]));
        assert(isfinite(s->up[j]) == isfinite(m->col_upper[j]));
    }
    for (int64_t i = 0; i < s->nrow; i++) {
        assert(isfinite(s->lo[s->ncol + i]) == isfinite(m->row_lower[i]));
        assert(isfinite(s->up[s->ncol + i]) == isfinite(m->row_upper[i]));
    }
#endif
    return JAOS_OK;
}

static double nonbasic_value(const sx *s, int64_t v)
{
    switch (s->status[v]) {
    case JM_AT_LOWER: return s->lo[v];
    case JM_AT_UPPER: return s->up[v];
    case JM_FREE:     return 0.0;
    case JM_BASIC:    break;
    }
    return 0.0;
}

static double var_value(const sx *s, int64_t v)
{
    return s->status[v] == JM_BASIC ? s->xb[s->where[v]]
                                    : nonbasic_value(s, v);
}

static double real_lower(const sx *s, int64_t v)
{
    return s->fake[v] == FAKE_LO ? -HUGE_VAL : s->lo[v];
}

static double real_upper(const sx *s, int64_t v)
{
    return s->fake[v] == FAKE_UP ? HUGE_VAL : s->up[v];
}

static void var_column(const sx *s, int64_t v, double *out)
{
    memset(out, 0, (size_t)s->nrow * sizeof *out);
    if (v < s->ncol) {
        const jaos_model *m = s->m;
        for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
            out[m->a_index[k]] = s->av[k];
    } else {
        out[v - s->ncol] = -1.0;
    }
}

static void raw_column(sx *s, int64_t v)
{
    const jaos_model *m = s->m;
    const int64_t prev = s->raw_var;
    if (prev < 0)
        memset(s->raw, 0, (size_t)s->nrow * sizeof *s->raw);
    else if (prev < s->ncol)
        for (int64_t k = m->a_start[prev]; k < m->a_start[prev + 1]; k++)
            s->raw[m->a_index[k]] = 0.0;
    else
        s->raw[prev - s->ncol] = 0.0;
    if (v < s->ncol) {
        for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
            s->raw[m->a_index[k]] = s->av[k];
    } else {
        s->raw[v - s->ncol] = -1.0;
    }
    s->raw_var = v;
}

static double price_entry(sx *s, const double *w, int64_t v)
{
    if (v >= s->ncol) {
        jm_work_add(&s->work, JM_WORK_NONZERO);
        return -w[v - s->ncol];
    }
    const jaos_model *m = s->m;
    double a = 0.0;
    for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
        a += w[m->a_index[k]] * s->av[k];
    jm_work_add(&s->work, (m->a_start[v + 1] - m->a_start[v]) *
                          JM_WORK_NONZERO);
    return a;
}

static void pr_swap(sx *s, int64_t p, int64_t q)
{
    if (p == q)
        return;
    const int64_t ti = s->pr_index[p], tk = s->pr_k[p];
    const double tv = s->arv[p];
    s->pr_index[p] = s->pr_index[q];
    s->arv[p] = s->arv[q];
    s->pr_k[p] = s->pr_k[q];
    s->pr_index[q] = ti;
    s->arv[q] = tv;
    s->pr_k[q] = tk;
    s->pr_at[s->pr_k[p]] = p;
    s->pr_at[s->pr_k[q]] = q;
}

static void pr_rebuild(sx *s)
{
    if (!s->pr_ok)
        return;
    const jaos_model *m = s->m;
    for (int64_t i = 0; i < s->nrow; i++) {
        int64_t lo = m->ar_start[i], hi = m->ar_start[i + 1] - 1;
        while (lo <= hi) {
            if (s->status[s->pr_index[lo]] != JM_BASIC) {
                lo++;
                continue;
            }
            pr_swap(s, lo, hi);
            hi--;
        }
        s->pr_nb[i] = lo - m->ar_start[i];
    }
    jm_work_add(&s->work, (m->num_nz + s->nrow) * JM_WORK_NONZERO);
}

static void pr_turn(sx *s, int64_t v, bool basic)
{
    if (!s->pr_ok || v >= s->ncol)
        return;
    const jaos_model *m = s->m;
    for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++) {
        const int64_t i = m->a_index[k], p = s->pr_at[k];
        if (basic) {
            pr_swap(s, p, m->ar_start[i] + s->pr_nb[i] - 1);
            s->pr_nb[i]--;
        } else {
            pr_swap(s, p, m->ar_start[i] + s->pr_nb[i]);
            s->pr_nb[i]++;
        }
    }
    jm_work_add(&s->work,
                (m->a_start[v + 1] - m->a_start[v]) * JM_WORK_NONZERO);
}

static jm_var_status bound_status(const sx *s, int64_t v)
{
    const bool has_lo = isfinite(s->lo[v]);
    const bool has_up = isfinite(s->up[v]);
    if (has_lo && has_up)
        return fabs(s->up[v]) < fabs(s->lo[v]) ? JM_AT_UPPER : JM_AT_LOWER;
    if (has_lo)
        return JM_AT_LOWER;
    return has_up ? JM_AT_UPPER : JM_FREE;
}

static bool start_tie(const sx *s, int64_t j)
{
    return s->cost[j] == 0.0 && s->up[j] > 0.0 && isfinite(s->up[j]) &&
           s->lo[j] == -s->up[j];
}

static double row_excess(double r, double lo, double up)
{
    if (r < lo)
        return lo - r;
    return r > up ? r - up : 0.0;
}

static double row_room(double r, double lo, double up)
{
    if (r < lo || r > up)
        return 0.0;
    const double below = r - lo, above = up - r;
    if (!isfinite(below))
        return isfinite(above) ? above : 0.0;
    return above < below ? above : below;
}

static bool tie_goes_up(sx *s, int64_t j, const double *r)
{
    const jaos_model *m = s->m;
    const double a = s->up[j];
    double out_lo = 0.0, out_up = 0.0, in_lo = 0.0, in_up = 0.0;
    for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
        const int64_t i = m->a_index[k], v = s->ncol + i;
        const double t = s->av[k] * a;
        out_lo += row_excess(r[i] - t, s->lo[v], s->up[v]);
        out_up += row_excess(r[i] + t, s->lo[v], s->up[v]);
        in_lo += row_room(r[i] - t, s->lo[v], s->up[v]);
        in_up += row_room(r[i] + t, s->lo[v], s->up[v]);
    }
    if (out_up != out_lo)
        return out_up > out_lo;
    return in_up < in_lo;
}

static void break_start_ties(sx *s)
{
    const jaos_model *m = s->m;
    double *r = s->col;
    s->ncwr = -1;
    memset(r, 0, (size_t)s->nrow * sizeof *r);
    for (int64_t j = 0; j < s->ncol; j++) {
        if (start_tie(s, j))
            continue;
        const double val = nonbasic_value(s, j);
        if (val == 0.0)
            continue;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            r[m->a_index[k]] += s->av[k] * val;
        jm_work_add(&s->work,
                    (m->a_start[j + 1] - m->a_start[j]) * JM_WORK_NONZERO);
    }
    for (int64_t j = 0; j < s->ncol; j++) {
        if (!start_tie(s, j))
            continue;
        s->status[j] = tie_goes_up(s, j, r) ? JM_AT_UPPER : JM_AT_LOWER;
        const double val = nonbasic_value(s, j);
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            r[m->a_index[k]] += s->av[k] * val;
        jm_work_add(&s->work, 2 * (m->a_start[j + 1] - m->a_start[j]) *
                                  JM_WORK_NONZERO);
    }
}

static void build_initial_basis(sx *s)
{
    s->pviol_ok = false;
    for (int64_t i = 0; i < s->nrow; i++) {
        int64_t v = s->ncol + i;
        s->basis[i] = v;
        s->status[v] = JM_BASIC;
        s->where[v] = i;

        s->dse[i] = 1.0;
    }
    s->dual_devex = false;
    s->dual_devex_stale = false;
    bool ties = false;
    for (int64_t j = 0; j < s->ncol; j++) {
        s->where[j] = -1;
        ties = ties || start_tie(s, j);
        bool has_lo = isfinite(s->lo[j]);
        bool has_up = isfinite(s->up[j]);

        if (s->no_loans) {
            if (s->cost[j] < 0.0 && has_up)
                s->status[j] = JM_AT_UPPER;
            else if (s->cost[j] > 0.0 && has_lo)
                s->status[j] = JM_AT_LOWER;
            else
                s->status[j] = bound_status(s, j);
        } else if (s->cost[j] > 0.0) {
            if (!has_lo) {
                s->lo[j] = -ARTIFICIAL_BOUND;
                s->fake[j] = FAKE_LO;
            }
            s->status[j] = JM_AT_LOWER;
        } else if (s->cost[j] < 0.0) {
            if (!has_up) {
                s->up[j] = ARTIFICIAL_BOUND;
                s->fake[j] = FAKE_UP;
            }
            s->status[j] = JM_AT_UPPER;
        } else {
            s->status[j] = bound_status(s, j);
        }
    }
    if (ties)
        break_start_ties(s);

    jm_nonbasic_build(s->nvar, s->status, s->nbmark);
    pr_rebuild(s);

#ifndef NDEBUG

    for (int64_t v = 0; v < s->nvar; v++) {
        assert(s->fake[v] != FAKE_LO || s->lo[v] == -ARTIFICIAL_BOUND);
        assert(s->fake[v] != FAKE_UP || s->up[v] == ARTIFICIAL_BOUND);

        assert(s->fake[v] == NOT_FAKE || s->fake[v] == FAKE_LO ||
               s->fake[v] == FAKE_UP);
    }
#endif
}

static bool build_warm_basis(sx *s)
{
    s->pviol_ok = false;
    const jaos_model *m = s->m;
    if (m->start_col_status == nullptr || m->start_row_status == nullptr)
        return false;

    jaos_basis_status *want_arr =
        jm_alloc_array(s->nvar > 0 ? s->nvar : 1, sizeof *want_arr);
    if (want_arr == nullptr)
        return false;
    for (int64_t v = 0; v < s->nvar; v++)
        want_arr[v] = v < s->ncol ? m->start_col_status[v]
                                  : m->start_row_status[v - s->ncol];

    int64_t nbasic = 0;
    for (int64_t v = 0; v < s->nvar; v++)
        nbasic += want_arr[v] == JAOS_BASIS_BASIC;

    if (nbasic < s->nrow && s->nrow - nbasic <= WARM_REPAIR_MAX_SHORT) {
        unsigned char *cov = jm_calloc_array(s->nrow > 0 ? s->nrow : 1,
                                             sizeof *cov);
        if (cov == nullptr) {
            free(want_arr);
            return false;
        }
        int64_t covnz = 0;
        for (int64_t v = 0; v < s->nvar; v++) {
            if (want_arr[v] != JAOS_BASIS_BASIC)
                continue;
            if (v < s->ncol) {
                for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
                    cov[m->a_index[k]] = 1;
                covnz += m->a_start[v + 1] - m->a_start[v];
            } else {
                cov[v - s->ncol] = 1;
                covnz++;
            }
        }
        jm_work_add(&s->work, covnz * JM_WORK_NONZERO);
        for (int64_t i = 0; i < s->nrow && nbasic < s->nrow; i++)
            if (!cov[i] && want_arr[s->ncol + i] != JAOS_BASIS_BASIC) {
                want_arr[s->ncol + i] = JAOS_BASIS_BASIC;
                nbasic++;
            }
        for (int64_t i = 0; i < s->nrow && nbasic < s->nrow; i++)
            if (want_arr[s->ncol + i] != JAOS_BASIS_BASIC) {
                want_arr[s->ncol + i] = JAOS_BASIS_BASIC;
                nbasic++;
            }
        free(cov);
        jm_log(s->m, JAOS_LOG_DETAIL,
               "the mapped starting basis arrived short and was repaired "
               "by promoting logicals");
    }
    if (nbasic != s->nrow) {
        jm_log(s->m, JAOS_LOG_DETAIL,
               "the mapped starting basis holds %lld basic variables for "
               "%lld rows, so the solve starts from the slack basis",
               (long long)nbasic, (long long)s->nrow);
        free(want_arr);
        return false;
    }

    int64_t p = 0;
    for (int64_t v = 0; v < s->nvar; v++) {
        jaos_basis_status want = want_arr[v];
        if (want == JAOS_BASIS_BASIC) {
            s->basis[p] = v;
            s->status[v] = JM_BASIC;
            s->where[v] = p;
            p++;
            continue;
        }

        s->where[v] = -1;
        if (want == JAOS_BASIS_AT_UPPER && isfinite(s->up[v]))
            s->status[v] = JM_AT_UPPER;
        else if (isfinite(s->lo[v]))
            s->status[v] = JM_AT_LOWER;
        else if (isfinite(s->up[v]))
            s->status[v] = JM_AT_UPPER;
        else
            s->status[v] = JM_FREE;
    }
    free(want_arr);

    jm_nonbasic_build(s->nvar, s->status, s->nbmark);
    pr_rebuild(s);

    for (int64_t i = 0; i < s->nrow; i++)
        s->dse[i] = 1.0;
    s->dse_guess = !m->cfg.node_solve && !s->primal_run;
    s->n_guess_restart = 0;
    s->dse_exact_pending = false;
    s->resolve_exact_done = false;
    s->dual_devex = false;
    s->dual_devex_stale = false;

    s->shift_pending = true;
    return true;
}

static jaos_status refactorize(sx *s)
{
    int64_t nz = 0;
    for (int64_t i = 0; i < s->nrow; i++) {
        int64_t v = s->basis[i];
        nz += v < s->ncol ? s->m->a_start[v + 1] - s->m->a_start[v] : 1;
    }

    int64_t room = nz > 0 ? nz : 1;
    if (!JM_GROW(s->bi, s->bi_cap, room) || !JM_GROW(s->bv, s->bv_cap, room))
        return JAOS_ERR_OUT_OF_MEMORY;

    int64_t p = 0;
    for (int64_t i = 0; i < s->nrow; i++) {
        s->bs[i] = p;
        int64_t v = s->basis[i];
        if (v < s->ncol) {
            for (int64_t k = s->m->a_start[v]; k < s->m->a_start[v + 1]; k++) {
                s->bi[p] = s->m->a_index[k];
                s->bv[p] = s->av[k];
                p++;
            }
        } else {
            s->bi[p] = v - s->ncol;
            s->bv[p] = -1.0;
            p++;
        }
    }
    s->bs[s->nrow] = p;

    jaos_status st = jm_lu_factor(&s->lu, s->nrow, s->bs, s->bi, s->bv,
                                  s->strict ? LU_PIVOT_TOL_STRICT : LU_PIVOT_TOL,
                                  &s->work);
    if (st != JAOS_OK)
        return st;
    s->needs_refactor = false;
    s->lu_fresh = true;
    return JAOS_OK;
}

static void subtract_basis_times(sx *s, double *r, const double *z)
{
    int64_t nz = 0;
    double *comp = s->resc;
    memset(comp, 0, (size_t)s->nrow * sizeof *comp);
    for (int64_t i = 0; i < s->nrow; i++) {
        double zi = z[i];
        if (zi == 0.0)
            continue;
        int64_t v = s->basis[i];
        if (v < s->ncol) {
            const jaos_model *m = s->m;
            for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++) {
                const int64_t ii = m->a_index[k];
                const double t = -(s->av[k] * zi);
                const double a = r[ii], u = a + t;
                comp[ii] += (fabs(a) >= fabs(t)) ? ((a - u) + t)
                                                 : ((t - u) + a);
                r[ii] = u;
            }
            nz += m->a_start[v + 1] - m->a_start[v];
        } else {
            const int64_t ii = v - s->ncol;
            const double a = r[ii], u = a + zi;
            comp[ii] += (fabs(a) >= fabs(zi)) ? ((a - u) + zi)
                                              : ((zi - u) + a);
            r[ii] = u;
            nz++;
        }
    }

    for (int64_t i = 0; i < s->nrow; i++)
        if (isfinite(r[i]) && isfinite(comp[i]))
            r[i] += comp[i];
    jm_work_add(&s->work, nz * JM_WORK_NONZERO);
}

static void pviol_bounds(sx *s, int64_t i)
{
    s->blo[i] = s->lo[s->basis[i]];
    s->bup[i] = s->up[s->basis[i]];
}

static double pviol_below(const sx *s, int64_t i)
{
    return isfinite(s->blo[i]) ? s->blo[i] - s->xb[i] : 0.0;
}

static double pviol_above(const sx *s, int64_t i)
{
    return isfinite(s->bup[i]) ? s->xb[i] - s->bup[i] : 0.0;
}

static void pviol_set(sx *s, int64_t i)
{
    assert(memcmp(&s->blo[i], &s->lo[s->basis[i]], sizeof *s->blo) == 0 &&
           memcmp(&s->bup[i], &s->up[s->basis[i]], sizeof *s->bup) == 0);
    const double below = pviol_below(s, i), above = pviol_above(s, i);
    const double viol = below >= above ? below : above;
    s->pviol[i] = viol;
    const uint64_t out = !(viol <= s->primal_tol);
    s->ibits[i >> 6] = (s->ibits[i >> 6] & ~(UINT64_C(1) << (i & 63))) |
                       out << (i & 63);
}

static void pviol_all(sx *s)
{
    const int64_t n = s->nrow;
    const double tol = s->primal_tol;
    const double *restrict const lo = s->blo, *restrict const up = s->bup;
    const double *restrict const xb = s->xb;
    double *restrict const viol = s->pviol;
    for (int64_t i = 0; i < n; i++) {
        const double under = lo[i] - xb[i], over = xb[i] - up[i];
        const double below = isfinite(lo[i]) ? under : 0.0;
        const double above = isfinite(up[i]) ? over : 0.0;
        viol[i] = below >= above ? below : above;
    }
    for (int64_t at = 0; at < n; at += 64) {
        const int64_t m = n - at < 64 ? n - at : 64;
        uint64_t word = 0;
        for (int64_t k = 0; k < m; k++)
            word |= (uint64_t)!(viol[at + k] <= tol) << k;
        s->ibits[at >> 6] = word;
    }
}

static void pviol_touch(sx *s, int64_t i)
{
    if (s->pviol_ok)
        pviol_set(s, i);
}

static void compute_primal(sx *s, bool refine)
{
    s->pviol_ok = false;
    s->zobj_ok = false;
    s->ncwr = -1;
    double *rhs = s->col;
    double *comp = s->rhsc;
    memset(rhs, 0, (size_t)s->nrow * sizeof *rhs);
    memset(comp, 0, (size_t)s->nrow * sizeof *comp);

    for (int64_t v = 0; v < s->nvar; v++) {
        if (s->status[v] == JM_BASIC)
            continue;
        double val = nonbasic_value(s, v);
        if (val == 0.0)
            continue;
        if (v < s->ncol) {
            const jaos_model *m = s->m;
            for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++) {
                const int64_t i = m->a_index[k];
                const double t = -(s->av[k] * val);
                const double a = rhs[i], u = a + t;
                comp[i] += (fabs(a) >= fabs(t)) ? ((a - u) + t)
                                                : ((t - u) + a);
                rhs[i] = u;
            }
            jm_work_add(&s->work, (m->a_start[v + 1] - m->a_start[v]) *
                                  JM_WORK_NONZERO);
        } else {
            const int64_t i = v - s->ncol;
            const double a = rhs[i], u = a + val;
            comp[i] += (fabs(a) >= fabs(val)) ? ((a - u) + val)
                                              : ((val - u) + a);
            rhs[i] = u;
            jm_work_add(&s->work, JM_WORK_NONZERO);
        }
    }

    for (int64_t i = 0; i < s->nrow; i++)
        if (isfinite(rhs[i]) && isfinite(comp[i]))
            rhs[i] += comp[i];

    if (refine) {
        memcpy(s->raw, rhs, (size_t)s->nrow * sizeof *s->raw);
        s->raw_var = -1;
    }

    jm_lu_ftran(&s->lu, rhs, &s->work);
    memcpy(s->xb, rhs, (size_t)s->nrow * sizeof *rhs);

    if (!refine)
        return;

    double *r = s->raw;
    subtract_basis_times(s, r, s->xb);
    jm_lu_ftran(&s->lu, r, &s->work);
    for (int64_t i = 0; i < s->nrow; i++)
        s->xb[i] += r[i];
    jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
}

static void compute_duals(sx *s, bool refine)
{
    double *y = s->y;
    for (int64_t i = 0; i < s->nrow; i++)
        y[i] = s->cost[s->basis[i]];
    jm_lu_btran(&s->lu, y, &s->work);

    if (refine) {

        s->ntwr = -1;
        double *r = s->tau;
        int64_t nz = 0;
        for (int64_t i = 0; i < s->nrow; i++) {
            int64_t v = s->basis[i];
            double dot;
            if (v < s->ncol) {
                const jaos_model *m = s->m;
                dot = 0.0;
                for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
                    dot += s->av[k] * y[m->a_index[k]];
                nz += m->a_start[v + 1] - m->a_start[v];
            } else {
                dot = -y[v - s->ncol];
                nz++;
            }
            r[i] = s->cost[v] - dot;
        }
        jm_work_add(&s->work, nz * JM_WORK_NONZERO);
        jm_lu_btran(&s->lu, r, &s->work);
        for (int64_t i = 0; i < s->nrow; i++)
            y[i] += r[i];
        jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
    }

    for (int64_t v = 0; v < s->nvar; v++) {
        if (s->status[v] == JM_BASIC) {
            s->d[v] = 0.0;
            continue;
        }
        s->d[v] = s->cost[v] - price_entry(s, s->y, v);
    }

    s->duals_dirty = true;
}

static void refine_published_duals(sx *s)
{
    const jaos_model *m = s->m;
    s->ntwr = -1;
    double *y = s->y, *r = s->tau;
    int64_t nz = 0;
    for (int64_t i = 0; i < s->nrow; i++) {
        const int64_t v = s->basis[i];
        if (v >= s->ncol) {
            r[i] = s->cost[v] + y[v - s->ncol];
            nz++;
            continue;
        }
        double sum = s->cost[v], comp = 0.0;
        for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++) {
            const double t = -(s->av[k] * y[m->a_index[k]]);
            const double u = sum + t;
            comp += (fabs(sum) >= fabs(t)) ? ((sum - u) + t)
                                           : ((t - u) + sum);
            sum = u;
        }
        r[i] = sum + comp;
        nz += m->a_start[v + 1] - m->a_start[v];
    }
    jm_work_add(&s->work, nz * JM_WORK_NONZERO);
    jm_lu_btran(&s->lu, r, &s->work);
    for (int64_t i = 0; i < s->nrow; i++)
        y[i] += r[i];
    jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);

    for (int64_t v = 0; v < s->nvar; v++)
        s->d[v] = s->status[v] == JM_BASIC
                      ? 0.0 : s->cost[v] - price_entry(s, y, v);
}

static inline void shift_to_feasible(sx *s, int64_t v);
static bool shifts_costs(const sx *s);

constexpr int REPAIR_ATTEMPTS = 4;

static inline bool dref_has(const sx *s, int64_t v)
{
    return (s->dref[v >> 6] >> (v & 63)) & 1u;
}

static void dual_devex_reset(sx *s)
{
    memset(s->dref, 0, (size_t)((s->nvar + 63) / 64) * sizeof *s->dref);
    for (int64_t i = 0; i < s->nrow; i++) {
        const int64_t v = s->basis[i];
        s->dref[v >> 6] |= (uint64_t)1 << (v & 63);
        s->dse[i] = 1.0;
    }
    s->dual_devex_stale = false;
    jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
}

static jm_var_status leaving_status(const sx *s, int64_t v)
{
    if (!isfinite(s->lo[v]) || !isfinite(s->up[v]) ||
        fabs(s->lo[v]) != fabs(s->up[v]))
        return bound_status(s, v);
    if (s->lo[v] == s->up[v] && s->lo[v] != 0.0)
        return s->lo[v] > 0.0 ? JM_AT_LOWER : JM_AT_UPPER;
    if (v < s->ncol)
        return s->cost0[v] < 0.0 ? JM_AT_UPPER : JM_AT_LOWER;
    const jaos_model *m = s->m;
    const int64_t i = v - s->ncol;
    for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++)
        if (m->ar_value[k] != 0.0)
            return m->ar_value[k] > 0.0 ? JM_AT_LOWER : JM_AT_UPPER;
    return JM_AT_LOWER;
}

static bool repair_singular_basis(sx *s)
{
    const int64_t n = s->nrow;
    const int64_t rank = s->lu.rank;

    if (rank < 0 || rank >= n)
        return false;

    bool *row_covered = jm_calloc_array(n, sizeof(bool));
    bool *pos_used    = jm_calloc_array(n, sizeof(bool));
    if (row_covered == nullptr || pos_used == nullptr) {
        free(row_covered);
        free(pos_used);
        return false;
    }

    for (int64_t k = 0; k < rank; k++) {
        row_covered[s->lu.perm_row[k]] = true;
        pos_used[s->lu.perm_col[k]] = true;
    }

    bool done = true;
    int64_t i = 0;
    for (int64_t p = 0; p < n; p++) {
        if (pos_used[p])
            continue;
        while (i < n && row_covered[i])
            i++;
        if (i >= n) {

            done = false;
            break;
        }

        int64_t leaving  = s->basis[p];
        int64_t entering = s->ncol + i;
        if (s->status[entering] == JM_BASIC) {
            done = false;
            break;
        }

        s->status[leaving] = leaving_status(s, leaving);
        jm_nonbasic_insert(s->nbmark, leaving);
        s->where[leaving] = -1;

        s->basis[p] = entering;
        s->status[entering] = JM_BASIC;
        jm_nonbasic_remove(s->nbmark, entering);
        pr_turn(s, leaving, false);
        pr_turn(s, entering, true);
        s->where[entering] = p;
        s->pviol_ok = false;
        i++;
    }

    free(row_covered);
    free(pos_used);
    if (!done)
        return false;

    for (int64_t k = 0; k < n; k++)
        s->dse[k] = 1.0;
    if (s->dual_devex)
        dual_devex_reset(s);
    return true;
}

#ifndef NDEBUG

static bool nbmark_consistent(const sx *s)
{
    for (int64_t v = 0; v < s->nvar; v++) {
        const bool in_map = (s->nbmark[v >> 6] >> (v & 63)) & 1;
        if (in_map != (s->status[v] != JM_BASIC))
            return false;
    }
    for (int64_t i = 0; s->pr_ok && i < s->nrow; i++) {
        const int64_t b = s->m->ar_start[i], e = s->m->ar_start[i + 1];
        for (int64_t p = b; p < e; p++) {
            if ((p < b + s->pr_nb[i]) != (s->status[s->pr_index[p]] != JM_BASIC))
                return false;
            if (s->pr_at[s->pr_k[p]] != p)
                return false;
        }
    }
    return true;
}
#endif

static jaos_status refresh(sx *s, bool *ok, bool refine)
{
    bool repaired = false;
    if (refine && !s->needs_refactor && s->lu_fresh &&
        s->lu.n_updates <= VERIFY_UPDATES && s->lu.rank == s->nrow) {
        compute_primal(s, true);
        compute_duals(s, true);
        if (shifts_costs(s)) {
            const bool sweep = s->shift_pending;
            s->shift_pending = false;
            if (sweep)
                for (int64_t v = 0; v < s->nvar; v++)
                    shift_to_feasible(s, v);
        }
        assert(nbmark_consistent(s));
        *ok = true;
        return JAOS_OK;
    }
    s->n_refactor++;

    for (int attempt = 0;; attempt++) {
        jaos_status st = refactorize(s);
        if (st != JAOS_OK)
            return st;
        if (s->lu.rank == s->nrow)
            break;
        if (attempt + 1 >= REPAIR_ATTEMPTS || !repair_singular_basis(s)) {
            jm_set_err(s->m, "the basis went singular at iteration %lld and "
                             "could not be repaired: rank %lld of %lld",
                       (long long)s->iters, (long long)s->lu.rank,
                       (long long)s->nrow);
            *ok = false;
            return JAOS_OK;
        }
        repaired = true;
    }

    compute_primal(s, refine);
    compute_duals(s, refine);

    if (shifts_costs(s)) {
        bool sweep = repaired || s->shift_pending;
        s->shift_pending = false;
        if (sweep)
            for (int64_t v = 0; v < s->nvar; v++)
                shift_to_feasible(s, v);
    }

    assert(nbmark_consistent(s));

    *ok = true;
    return JAOS_OK;
}

static uint64_t perturb_hash(uint64_t x)
{
    x += UINT64_C(0x9E3779B97F4A7C15);
    x = (x ^ (x >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
    x = (x ^ (x >> 27)) * UINT64_C(0x94D049BB133111EB);
    return x ^ (x >> 31);
}

static void perturb_costs(sx *s)
{
    int64_t moved = 0;
    for (int64_t v = 0; v < s->nvar; v++) {
        if (!(s->lo[v] < s->up[v]))
            continue;
        double sign;
        if (s->status[v] == JM_AT_LOWER)
            sign = 1.0;
        else if (s->status[v] == JM_AT_UPPER)
            sign = -1.0;
        else
            continue;
        const double u = 0.5 + 0.5 * (double)(perturb_hash((uint64_t)v) >> 11) *
                                   (1.0 / 9007199254740992.0);
        const double delta = sign * DUAL_PERTURB * (1.0 + fabs(s->cost0[v])) * u;
        s->cost[v] += delta;
        s->shift[v] += delta;
        s->d[v] += delta;
        moved++;
    }
    jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);
    s->costs_perturbed = true;
    s->n_perturb++;
    jm_log(s->m, JAOS_LOG_DETAIL,
           "iter %lld: no progress for %lld iterations, perturbing %lld "
           "reduced costs", (long long)s->iters,
           (long long)(s->iters - s->last_gain), (long long)moved);
    s->last_gain = s->iters;
}

static int64_t price_row(sx *s, bool *below, double *violation)
{

    if (!s->bland && DUAL_PERTURB > 0.0 && !s->costs_perturbed &&
        !s->early_perturb_off && shifts_costs(s)) {
        const bool flat = s->m->cfg.perturb_degenerate &&
                          s->degen_run >= PERTURB_DEGENERATE_STEPS;
        if (flat)
            jm_log(s->m, JAOS_LOG_DETAIL,
                   "iter %lld: %lld degenerate dual steps in a row",
                   (long long)s->iters, (long long)s->degen_run);
        if (flat || s->iters - s->last_gain >
                        PERTURB_STALL_FACTOR * (s->nrow + s->ncol + 1)) {
            perturb_costs(s);
            s->early_perturbed = true;
        }
    }
    if (!s->bland &&
        s->iters - s->last_gain > STALL_FACTOR * (s->nrow + s->ncol + 1)) {
        if (s->early_perturbed) {
            s->early_stalled = true;
        } else if (DUAL_PERTURB > 0.0 && !s->costs_perturbed &&
                   shifts_costs(s)) {
            perturb_costs(s);
        } else {
        s->bland = true;
        s->n_bland++;
        jm_log(s->m, JAOS_LOG_DETAIL,
               "iter %lld: no progress for %lld iterations, switching to "
               "Bland's rule", (long long)s->iters,
               (long long)(s->iters - s->last_gain));
        }
    }

    int64_t best = -1;
    double best_score = 0.0;
    double total = 0.0;

    if (!s->pviol_ok) {
        for (int64_t i = 0; i < s->nrow; i++)
            pviol_bounds(s, i);
        pviol_all(s);
        s->pviol_ok = true;
    }
#ifndef NDEBUG
    for (int64_t i = 0; i < s->nrow; i++) {
        const double kept = s->pviol[i];
        const uint64_t kept_bit = s->ibits[i >> 6] & (UINT64_C(1) << (i & 63));
        pviol_set(s, i);
        const uint64_t bit = s->ibits[i >> 6] & (UINT64_C(1) << (i & 63));
        assert(kept_bit == bit &&
               (bit == 0 || memcmp(&kept, &s->pviol[i], sizeof kept) == 0));
    }
#endif

    const int64_t nwords = (s->nrow + 63) / 64;
    for (int64_t wd = 0; wd < nwords; wd++) {
        for (uint64_t bits = s->ibits[wd]; bits != 0; bits &= bits - 1) {
            const int64_t i = (wd << 6) + __builtin_ctzll(bits);
            const double viol = s->pviol[i];
            assert(!(viol <= s->primal_tol));

            total += viol;

            if (s->bland) {
                const int64_t v = s->basis[i];
                if (best < 0 || v < s->basis[best]) {
                    best = i;
                    *below = pviol_below(s, i) >= pviol_above(s, i);
                    *violation = viol;
                }
                continue;
            }

            double score = viol * viol / s->dse[i];
            if (score > best_score) {
                best_score = score;
                best = i;
                *below = pviol_below(s, i) >= pviol_above(s, i);
                *violation = viol;
            }
        }
    }
    jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);

    if (best >= 0 && total < s->infeas_best) {
        s->infeas_best = total;
        s->last_gain = s->iters;
        s->bland = false;
    }
    return best;
}

static bool weight_drifted(double carried, double exact, double factor)
{
    if (!isfinite(carried) || carried <= 0.0)
        return true;
    if (!isfinite(exact) || exact <= 0.0)
        return true;
    return carried > exact * factor || carried * factor < exact;
}

bool jm_dse_update(int64_t n, double *w, int64_t r,
                   const double *alpha, const double *tau,
                   double exact_r, double drift_factor,
                   const int64_t *pat, int64_t npat)
{
    if (weight_drifted(w[r], exact_r, drift_factor)) {
        for (int64_t i = 0; i < n; i++)
            w[i] = 1.0;
        return true;
    }
    w[r] = exact_r;

    double pivot = alpha[r];
    if (pivot == 0.0)
        return false;

    double wr = w[r];

    const int64_t nvisit = pat != nullptr ? npat : n;
    for (int64_t k = 0; k < nvisit; k++) {
        int64_t i = pat != nullptr ? pat[k] : k;
        if (i == r || alpha[i] == 0.0)
            continue;
        double kk = alpha[i] / pivot;
        double wi = w[i] - 2.0 * kk * tau[i] + kk * kk * wr;
        w[i] = wi > DSE_MIN ? wi : DSE_MIN;
    }
    double wnew = wr / (pivot * pivot);
    w[r] = wnew > DSE_MIN ? wnew : DSE_MIN;
    return false;
}

static void dual_devex_raise(int64_t n, double *restrict dse,
                             const double *restrict col, double inv, double ref)
{
    for (int64_t i = 0; i < n; i++) {
        assert(dse[i] >= 0.0);
        const double ratio = col[i] * inv;
        const double w = ratio * ratio * ref;
        dse[i] = w > dse[i] ? w : dse[i];
    }
}

static void dual_devex_update(sx *s, int64_t r)
{
    double ref = dref_has(s, s->basis[r]) ? 1.0 : 0.0;
    if (s->anpat < 0) {
        for (int64_t v = 0; v < s->nvar; v++)
            if (s->alpha[v] != 0.0 && dref_has(s, v))
                ref += s->alpha[v] * s->alpha[v];
        jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);
    } else {
        for (int64_t t = 0; t < s->anpat; t++) {
            const int64_t v = s->apat[t];
            if (dref_has(s, v))
                ref += s->alpha[v] * s->alpha[v];
        }
        jm_work_add(&s->work, s->anpat * JM_WORK_NONZERO);
    }
    const double wr = s->dse[r];
    if (ref > DUAL_DEVEX_RESET * wr || wr > DUAL_DEVEX_RESET * ref) {
        s->dual_devex_stale = true;
        s->n_weight_restart++;
        return;
    }
    const double pivot = s->col[r];
    if (pivot == 0.0)
        return;
    const double inv = 1.0 / pivot;
    const bool sparse_col = s->ncpat >= 0;
    const int64_t nvisit = sparse_col ? s->ncpat : s->nrow;
    if (sparse_col)
        for (int64_t k = 0; k < nvisit; k++) {
            const int64_t i = s->cpat[k];
            const double ratio = s->col[i] * inv;
            const double w = ratio * ratio * ref;
            if (w > s->dse[i])
                s->dse[i] = w;
        }
    else
        dual_devex_raise(s->nrow, s->dse, s->col, inv, ref);
    jm_work_add(&s->work, nvisit * JM_WORK_NONZERO);
    const double wn = ref * inv * inv;
    s->dse[r] = wn > 1.0 ? wn : 1.0;
}

static int64_t bfrt_least(const double *ratio, int64_t block, int64_t live)
{
    const int64_t lo = block * BFRT_BLOCK;
    const int64_t hi = live - lo < BFRT_BLOCK ? live : lo + BFRT_BLOCK;
    int64_t k = -1;
    double least = HUGE_VAL;
    for (int64_t j = lo; j < hi; j++) {
        if (ratio[j] < least) {
            least = ratio[j];
            k = j;
        }
    }
    return k;
}

static int64_t bfrt_walk(sx *s, int64_t n, double remaining)
{
    int64_t live = n;
    double absorbed = 0.0;
    double *ratio = s->rratio;
    int64_t *head = s->rhead;
    for (int64_t j = 0; j < live; j++)
        ratio[j] = s->rnum[j] / s->rden[j];
    for (int64_t b = 0; b * BFRT_BLOCK < live; b++)
        head[b] = bfrt_least(ratio, b, live);

    while (live > 0) {
        int64_t k = 0;
        double least = HUGE_VAL;
        for (int64_t b = 0; b * BFRT_BLOCK < live; b++) {
            if (head[b] >= 0 && ratio[head[b]] < least) {
                k = head[b];
                least = ratio[k];
            }
        }
#ifndef NDEBUG
        for (int64_t j = 0; j < live; j++)
            assert(!(ratio[j] < least) && (j >= k || !(ratio[j] <= least)));
#endif
        jm_work_add(&s->work, live * JM_WORK_NONZERO);

        double width = s->rrange[k];
        if (!isfinite(width))
            break;
        if (!(remaining - s->rden[k] * width > 0.0))
            break;
        remaining -= s->rden[k] * width;
        absorbed += s->rden[k] * width;

        live--;
        int64_t ci = s->cand[k];
        double a = s->rnum[k], b = s->rden[k], c = s->rrange[k];
        s->cand[k]   = s->cand[live];   s->cand[live]   = ci;
        s->rnum[k]   = s->rnum[live];   s->rnum[live]   = a;
        s->rden[k]   = s->rden[live];   s->rden[live]   = b;
        s->rrange[k] = s->rrange[live]; s->rrange[live] = c;
        ratio[k] = ratio[live];
        head[k / BFRT_BLOCK] = bfrt_least(ratio, k / BFRT_BLOCK, live);
        head[live / BFRT_BLOCK] = bfrt_least(ratio, live / BFRT_BLOCK, live);
    }

    if (live == 0 && remaining <= s->primal_tol * (1.0 + absorbed)) {

        live = 1;
    }
    return live;
}

static void col_clear(sx *s)
{
    if (s->ncwr < 0)
        memset(s->col, 0, (size_t)s->nrow * sizeof *s->col);
    else
        for (int64_t k = 0; k < s->ncwr; k++)
            s->col[s->cwr[k]] = 0.0;
    s->ncwr = 0;
}

static inline void fin_push(sx *s, int64_t i, int64_t *n)
{
    const uint64_t bit = UINT64_C(1) << (i & 63);
    if (s->fmark[i >> 6] & bit)
        return;
    s->fmark[i >> 6] |= bit;
    s->fin[(*n)++] = i;
}

static void apply_flips(sx *s, int64_t at, int64_t n)
{

    double *rhs = s->col;
    col_clear(s);
    int64_t nfin = 0;
    const bool track = s->zobj_ok && s->cut_lag < INFINITY;
    double dz = 0.0;

    for (int64_t k = at; k < n; k++) {

        assert(isfinite(s->rrange[k]));
        int64_t v = s->cand[k];
        double from = nonbasic_value(s, v);
        s->status[v] = s->status[v] == JM_AT_LOWER ? JM_AT_UPPER
                                                   : JM_AT_LOWER;
        double delta = nonbasic_value(s, v) - from;
        if (delta == 0.0)
            continue;
        dz += s->cost0[v] * delta;

        if (v < s->ncol) {
            const jaos_model *m = s->m;
            for (int64_t p = m->a_start[v]; p < m->a_start[v + 1]; p++) {
                rhs[m->a_index[p]] += s->av[p] * delta;
                fin_push(s, m->a_index[p], &nfin);
            }
            jm_work_add(&s->work, (m->a_start[v + 1] - m->a_start[v]) *
                                  JM_WORK_NONZERO);
        } else {
            rhs[v - s->ncol] -= delta;
            fin_push(s, v - s->ncol, &nfin);
            jm_work_add(&s->work, JM_WORK_NONZERO);
        }
    }
    for (int64_t k = 0; k < nfin; k++)
        s->fmark[s->fin[k] >> 6] = 0;

    int64_t nc = 0;
    jm_lu_ftran_in(&s->lu, rhs, s->fin, nfin, 1, false, &s->work, s->cpat,
                   &nc, s->cwr, &s->ncwr);
    if (nc * SPARSE_COL_DEN <= s->nrow) {
        for (int64_t k = 0; k < nc; k++) {
            const int64_t i = s->cpat[k];
            s->xb[i] -= rhs[i];
            pviol_touch(s, i);
            if (track)
                dz -= s->cost0[s->basis[i]] * rhs[i];
        }
        jm_work_add(&s->work, nc * JM_WORK_NONZERO);
    } else {
        for (int64_t i = 0; i < s->nrow; i++)
            s->xb[i] -= rhs[i];
        if (s->pviol_ok)
            pviol_all(s);
        if (track)
            for (int64_t i = 0; i < s->nrow; i++)
                dz -= s->cost0[s->basis[i]] * rhs[i];
        jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
    }
    if (track) {
        s->zobj += dz;
        jm_work_add(&s->work, (nc * SPARSE_COL_DEN <= s->nrow ? nc : s->nrow) *
                              JM_WORK_NONZERO);
    }

    s->ncpat = -1;
}

static void admit_candidate(sx *s, int64_t v, bool below, int64_t *n)
{
    double a = s->alpha[v];
    if (fabs(a) < PIVOT_MIN)
        return;
    if (s->status[v] == JM_BASIC)
        return;
    if (s->lo[v] == s->up[v])
        return;

    bool ok;
    double dist;
    if (s->status[v] == JM_AT_LOWER) {
        ok = below ? (a < 0.0) : (a > 0.0);
        dist = s->d[v];
    } else if (s->status[v] == JM_AT_UPPER) {
        ok = below ? (a > 0.0) : (a < 0.0);
        dist = -s->d[v];
    } else {
        ok = true;
        dist = 0.0;
    }
    if (!ok)
        return;

    int64_t k = (*n)++;
    s->cand[k] = v;
    s->rnum[k] = dist > 0.0 ? dist : 0.0;
    s->rden[k] = fabs(a);
    s->rrange[k] = s->up[v] - s->lo[v];
}

static int64_t admit_all(sx *s, bool below)
{
    const int64_t nvar = s->nvar;
    const double *const alpha = s->alpha;
    const jm_var_status *const status = s->status;
    int64_t *const cand = s->cand;
    int64_t m = 0, n = 0;
    for (int64_t v = 0; v < nvar; v++) {
        cand[m] = v;
        m += !(fabs(alpha[v]) < PIVOT_MIN) & (status[v] != JM_BASIC);
    }
    for (int64_t t = 0; t < m; t++) {
        const int64_t v = cand[t];
        const double a = alpha[v], toward = below ? -a : a;
        const bool lower = status[v] == JM_AT_LOWER;
        const bool upper = status[v] == JM_AT_UPPER;
        const double dist = lower ? s->d[v] : upper ? -s->d[v] : 0.0;
        cand[n] = v;
        s->rnum[n] = dist > 0.0 ? dist : 0.0;
        s->rden[n] = fabs(a);
        s->rrange[n] = s->up[v] - s->lo[v];
        n += (lower ? toward > 0.0 : upper ? toward < 0.0 : true) &
             (s->lo[v] != s->up[v]);
    }
    return n;
}

static int64_t dual_ratio_test(sx *s, bool below, double violation,
                               double *theta_out)
{
    int64_t n = 0;

    if (s->anpat >= 0) {
        for (int64_t t = 0; t < s->anpat; t++)
            admit_candidate(s, s->apat[t], below, &n);
        jm_work_add(&s->work, s->anpat * JM_WORK_NONZERO);
    } else {

        assert(nbmark_consistent(s));

        n = admit_all(s, below);
        jm_work_add(&s->work, (s->nvar - s->nrow) * JM_WORK_NONZERO);
    }

#ifndef NDEBUG

    {
        for (int64_t k = 0; k < n; k++) {
            s->dbg_cand[k]   = s->cand[k];
            s->dbg_rnum[k]   = s->rnum[k];
            s->dbg_rden[k]   = s->rden[k];
            s->dbg_rrange[k] = s->rrange[k];
        }
        int64_t dn = 0;
        for (int64_t v = 0; v < s->nvar; v++)
            admit_candidate(s, v, below, &dn);
        assert(dn == n);
        for (int64_t k = 0; k < n; k++) {
            assert(s->cand[k] == s->dbg_cand[k]);
            assert(s->rnum[k] == s->dbg_rnum[k]);
            assert(s->rden[k] == s->dbg_rden[k]);
            assert(s->rrange[k] == s->dbg_rrange[k]);
        }
    }
#endif

    if (n == 0)
        return -1;

    if (s->bland) {
        int64_t b = jm_bland_pick(n, s->cand, s->rnum, s->rden);
        jm_work_add(&s->work, 2 * n * JM_WORK_NONZERO);
        int64_t bv = s->cand[b];
        *theta_out = s->d[bv] / s->alpha[bv];
        return bv;
    }

    int64_t live = bfrt_walk(s, n, violation);
    if (live == 0)
        return -1;

    int64_t k = jm_harris_pick(live, s->rnum, s->rden, s->dual_tol);
    jm_work_add(&s->work, 2 * live * JM_WORK_NONZERO);
    int64_t best = s->cand[k];

    if (live < n)
        apply_flips(s, live, n);

    *theta_out = s->d[best] / s->alpha[best];
    return best;
}

int64_t jm_bland_pick(int64_t n, const int64_t *var, const double *num,
                      const double *den)
{
    if (n <= 0)
        return -1;

    double least = HUGE_VAL;
    for (int64_t k = 0; k < n; k++) {
        double t = num[k] / den[k];
        if (t < least)
            least = t;
    }

    int64_t best = -1;
    for (int64_t k = 0; k < n; k++)
        if (num[k] / den[k] <= least && (best < 0 || var[k] < var[best]))
            best = k;
    return best;
}

bool jm_primal_row_wins(double step, int64_t var,
                        double best_step, int64_t best_var, bool bland)
{
    if (step < best_step)
        return true;
    return bland && best_var >= 0 && step == best_step && var < best_var;
}

int64_t jm_pattern_order(int64_t n, int64_t *pos, uint64_t *mark,
                         int64_t limit, int64_t *words)
{
    *words = 0;
    if (n <= 0 || limit <= 0)
        return 0;

#ifndef NDEBUG
    const int64_t nwords_dbg = (limit + 63) / 64;
    for (int64_t w = 0; w < nwords_dbg; w++)
        assert(mark[w] == 0);
#endif

    int64_t lo = (limit + 63) / 64, hi = -1;
    for (int64_t t = 0; t < n; t++) {
        int64_t p = pos[t];
        if (p < 0 || p >= limit)
            continue;
        int64_t w = p >> 6;
        mark[w] |= UINT64_C(1) << (p & 63);
        if (w < lo) lo = w;
        if (w > hi) hi = w;
    }

    int64_t k = 0;
    for (int64_t w = lo; w <= hi; w++) {
        uint64_t bits = mark[w];
        if (bits == 0)
            continue;
        mark[w] = 0;
        while (bits != 0) {
            pos[k++] = (w << 6) + __builtin_ctzll(bits);
            bits &= bits - 1;
        }
    }
    *words = hi >= lo ? hi - lo + 1 : 0;
#ifndef NDEBUG

    assert(k <= n);
    for (int64_t w = lo; w <= hi; w++)
        assert(mark[w] == 0);

    for (int64_t t = 1; t < k; t++)
        assert(pos[t] > pos[t - 1]);
#endif
    return k;
}

int64_t jm_nonbasic_build(int64_t nvar, const jm_var_status *status,
                          uint64_t *mark)
{
    int64_t nwords = (nvar + 63) / 64;
    for (int64_t w = 0; w < nwords; w++)
        mark[w] = 0;

    int64_t k = 0;
    for (int64_t v = 0; v < nvar; v++) {
        if (status[v] == JM_BASIC)
            continue;
        mark[v >> 6] |= UINT64_C(1) << (v & 63);
        k++;
    }
    return k;
}

void jm_nonbasic_insert(uint64_t *mark, int64_t v)
{
    mark[v >> 6] |= UINT64_C(1) << (v & 63);
}

void jm_nonbasic_remove(uint64_t *mark, int64_t v)
{
    mark[v >> 6] &= ~(UINT64_C(1) << (v & 63));
}

int64_t jm_nonbasic_expand(int64_t nvar, const uint64_t *mark, int64_t *out)
{
    int64_t nwords = (nvar + 63) / 64, k = 0;
    for (int64_t w = 0; w < nwords; w++) {
        uint64_t bits = mark[w];
        while (bits != 0) {
            out[k++] = (w << 6) + __builtin_ctzll(bits);
            bits &= bits - 1;
        }
    }
    return k;
}

int64_t jm_harris_pick(int64_t n, const double *num, const double *den,
                       double dual_tol)
{
    if (n <= 0)
        return -1;

#ifndef NDEBUG
    for (int64_t k = 0; k < n; k++) {
        assert(num[k] >= 0.0);
        assert(den[k] > 0.0);
    }
#endif

    double window = HUGE_VAL;
    for (int64_t k = 0; k < n; k++) {
        double t = (num[k] + dual_tol) / den[k];
        if (t < window)
            window = t;
    }

    int64_t best = 0;
    double best_den = 0.0;
    for (int64_t k = 0; k < n; k++) {
        if (num[k] / den[k] <= window && den[k] > best_den) {
            best_den = den[k];
            best = k;
        }
    }

    assert(best >= 0 && best < n);
    return best;
}

static void price_all(sx *s)
{
    const jaos_model *m = s->m;

    if (s->anpat < 0)
        memset(s->alpha, 0, (size_t)s->nvar * sizeof *s->alpha);
    else
        for (int64_t k = 0; k < s->anpat; k++)
            s->alpha[s->apat[k]] = 0.0;

    const int64_t cap = s->nvar / SPARSE_ALPHA_DEN;
    int64_t np = 0, touched = 0;

    const bool sparse_rows = s->nrpat >= 0;
    const int64_t nvisit = sparse_rows ? s->nrpat : s->nrow;
    int64_t nfound = 0;

    for (int64_t k = 0; k < nvisit; k++) {
        int64_t i = sparse_rows ? s->rpat[k] : k;
        double w = s->rho[i];
        if (w == 0.0)
            continue;

        if (!sparse_rows)
            s->rpat[nfound++] = i;

        int64_t lg = s->ncol + i;
        if (!s->pr_ok || s->status[lg] != JM_BASIC) {
            if (np < cap)
                s->apat[np] = lg;
            np++;
            s->alpha[lg] = -w;
        }
        const int64_t *idx = s->pr_ok ? s->pr_index : m->ar_index;
        const int64_t end = s->pr_ok ? m->ar_start[i] + s->pr_nb[i]
                                     : m->ar_start[i + 1];
        if (np > cap) {
            for (int64_t p = m->ar_start[i]; p < end; p++)
                s->alpha[idx[p]] += w * s->arv[p];
            touched += end - m->ar_start[i];
            continue;
        }
        for (int64_t p = m->ar_start[i]; p < end; p++) {
            int64_t c = idx[p];
            double prev = s->alpha[c];
            if (prev == 0.0) {
                if (np < cap)
                    s->apat[np] = c;
                np++;
            }
            s->alpha[c] = prev + w * s->arv[p];
        }
        touched += end - m->ar_start[i];
    }
    if (!sparse_rows)
        s->nrpat = nfound;

    if (!s->pr_ok) {
        const bool sparse_zero = np <= cap && np < s->nrow;
        if (sparse_zero) {
            for (int64_t k = 0; k < np; k++) {
                int64_t v = s->apat[k];
                if (s->status[v] == JM_BASIC)
                    s->alpha[v] = 0.0;
            }
        } else {
            for (int64_t i = 0; i < s->nrow; i++)
                s->alpha[s->basis[i]] = 0.0;
        }
    }

    jm_work_add(&s->work, (touched + nvisit) * JM_WORK_NONZERO);

    if (np > cap) {
        s->anpat = -1;
        return;
    }
    int64_t words = 0;
    s->anpat = jm_pattern_order(np, s->apat, s->amark, s->nvar, &words);
    jm_work_add(&s->work, (np + words + s->anpat) * JM_WORK_NONZERO);

#ifndef NDEBUG

    int64_t nz_total = 0, nz_pat = 0;
    for (int64_t v = 0; v < s->nvar; v++)
        if (s->alpha[v] != 0.0)
            nz_total++;
    for (int64_t k = 0; k < s->anpat; k++)
        if (s->alpha[s->apat[k]] != 0.0)
            nz_pat++;
    assert(nz_total == nz_pat);
#endif
}

static void exact_weights(sx *s)
{
    memset(s->rho, 0, (size_t)s->nrow * sizeof *s->rho);
    for (int64_t i = 0; i < s->nrow; i++) {
        s->rho[i] = 1.0;
        int64_t nr = 0, words = 0;
        jm_lu_btran_sparse(&s->lu, s->rho, &s->work, s->rpat, &nr);
        double w = 0.0;
        if (nr * SPARSE_RHO_DEN <= s->nrow) {
            const int64_t np = jm_pattern_order(nr, s->rpat, s->rmark,
                                                s->nrow, &words);
            jm_work_add(&s->work, (nr + words + np) * JM_WORK_NONZERO);
            for (int64_t k = 0; k < np; k++) {
                const double v = s->rho[s->rpat[k]];
                w += v * v;
                s->rho[s->rpat[k]] = 0.0;
            }
        } else {
            for (int64_t k = 0; k < s->nrow; k++) {
                w += s->rho[k] * s->rho[k];
                s->rho[k] = 0.0;
            }
            jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
        }
        s->dse[i] = w > DSE_MIN ? w : DSE_MIN;
    }
    s->nrpat = -1;
    s->rho_by_pattern = false;
}

static void build_pricing_row(sx *s, int64_t r)
{
    if (s->rho_by_pattern)
        for (int64_t k = 0; k < s->nrpat; k++)
            s->rho[s->rpat[k]] = 0.0;
    else
        memset(s->rho, 0, (size_t)s->nrow * sizeof *s->rho);
    s->rho[r] = 1.0;
#ifndef NDEBUG
    for (int64_t i = 0; i < s->nrow; i++)
        assert(i == r || s->rho[i] == 0.0);
#endif

    int64_t nr = 0, words = 0;
    jm_lu_btran_in(&s->lu, s->rho, &r, 1, &s->work, s->rpat, &nr, nullptr,
                   nullptr);
    if (nr * SPARSE_RHO_DEN <= s->nrow) {
        s->nrpat = jm_pattern_order(nr, s->rpat, s->rmark, s->nrow, &words);
        jm_work_add(&s->work, (nr + words + s->nrpat) * JM_WORK_NONZERO);
        s->rho_by_pattern = true;
    } else {
        s->nrpat = -1;
        s->rho_by_pattern = false;
    }

    price_all(s);

#ifndef NDEBUG

    if (s->nrpat >= 0) {
        int64_t nz_total = 0, nz_pat = 0;
        for (int64_t i = 0; i < s->nrow; i++)
            if (s->rho[i] != 0.0)
                nz_total++;
        for (int64_t k = 0; k < s->nrpat; k++)
            if (s->rho[s->rpat[k]] != 0.0)
                nz_pat++;
        assert(nz_total == nz_pat);
    }
#endif
}

static int64_t price_and_select(sx *s, int64_t r, bool below,
                                double violation, double *theta_dual)
{
    build_pricing_row(s, r);
    return dual_ratio_test(s, below, violation, theta_dual);
}

static inline void shift_to_feasible(sx *s, int64_t v)
{
    if (s->lo[v] == s->up[v])
        return;
    double need = 0.0;
    if (s->status[v] == JM_AT_LOWER) {
        if (s->d[v] < 0.0)
            need = -s->d[v];
    } else if (s->status[v] == JM_AT_UPPER) {
        if (s->d[v] > 0.0)
            need = -s->d[v];
    } else if (s->status[v] == JM_FREE) {
        need = -s->d[v];
    } else {
        return;
    }
    if (need == 0.0)
        return;

    const double before = s->cost[v];
    s->cost[v] += need;
    s->shift[v] += s->cost[v] - before;
    s->d[v] = 0.0;
}

static bool shifts_costs(const sx *s)
{
    return !s->in_phase1 && !s->primal_run;
}

static void update_all_duals(sx *s, double theta_dual)
{
    const int64_t n = s->nvar;
    double *restrict const d = s->d;
    const double *restrict const alpha = s->alpha;
    for (int64_t v = 0; v < n; v++)
        d[v] -= theta_dual * alpha[v];
    if (!shifts_costs(s))
        return;
    for (int64_t v = 0; v < n; v++) {
        const jm_var_status at = s->status[v];
        const bool off = ((at == JM_AT_LOWER) & (d[v] < 0.0)) |
                         ((at == JM_AT_UPPER) & (d[v] > 0.0)) |
                         ((at == JM_FREE) & (d[v] != 0.0));
        if (off)
            shift_to_feasible(s, v);
    }
}

static void update_dual(sx *s, int64_t v, int64_t q, double theta_dual)
{
    if (s->status[v] == JM_BASIC || v == q)
        return;
    s->d[v] -= theta_dual * s->alpha[v];
    if (shifts_costs(s))
        shift_to_feasible(s, v);
}

static inline bool devref_has(const sx *s, int64_t v)
{
    return (s->devref[v >> 6] >> (v & 63)) & 1u;
}

static void devex_reset(sx *s)
{
    memset(s->devref, 0, (size_t)((s->nvar + 63) / 64) * sizeof *s->devref);
    for (int64_t v = 0; v < s->nvar; v++) {
        s->devex[v] = 1.0;
        if (s->status[v] != JM_BASIC)
            s->devref[v >> 6] |= (uint64_t)1 << (v & 63);
    }
    s->devex_stale = false;
    jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);
}

static void devex_update(sx *s, int64_t q, int64_t leaving, double alpha_q)
{
    const double wq = s->devex[q];
    double truew = devref_has(s, q) ? 1.0 : 0.0;
    if (s->ncpat >= 0) {
        for (int64_t k = 0; k < s->ncpat; k++) {
            const int64_t i = s->cpat[k];
            if (devref_has(s, s->basis[i]))
                truew += s->col[i] * s->col[i];
        }
        jm_work_add(&s->work, s->ncpat * JM_WORK_NONZERO);
    } else {
        for (int64_t i = 0; i < s->nrow; i++)
            if (devref_has(s, s->basis[i]))
                truew += s->col[i] * s->col[i];
        jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
    }
    if (truew > DEVEX_RESET * wq || wq > DEVEX_RESET * truew) {
        s->devex_stale = true;
        s->n_weight_restart++;
        return;
    }
    const double inv = 1.0 / alpha_q;
    if (s->anpat < 0) {
        for (int64_t v = 0; v < s->nvar; v++) {
            if (s->status[v] == JM_BASIC || v == q)
                continue;
            const double ratio = s->alpha[v] * inv;
            const double w = ratio * ratio * wq;
            if (w > s->devex[v])
                s->devex[v] = w;
        }
        jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);
    } else {
        for (int64_t t = 0; t < s->anpat; t++) {
            const int64_t v = s->apat[t];
            if (s->status[v] == JM_BASIC || v == q)
                continue;
            const double ratio = s->alpha[v] * inv;
            const double w = ratio * ratio * wq;
            if (w > s->devex[v])
                s->devex[v] = w;
        }
        jm_work_add(&s->work, s->anpat * JM_WORK_NONZERO);
    }
    const double wl = wq * inv * inv;
    s->devex[leaving] = wl > 1.0 ? wl : 1.0;
}

static void pse_reset(sx *s)
{
    const jaos_model *m = s->m;
    for (int64_t v = 0; v < s->ncol; v++) {
        double n = 1.0;
        for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
            n += s->av[k] * s->av[k];
        s->devex[v] = n;
    }
    for (int64_t i = 0; i < s->nrow; i++)
        s->devex[s->ncol + i] = 2.0;
    jm_work_add(&s->work, (m->num_nz + s->nrow) * JM_WORK_NONZERO);
    s->devex_stale = false;
}

static void pse_exact(sx *s)
{
    double *col = jm_alloc_array(s->nrow > 0 ? s->nrow : 1, sizeof *col);
    if (col == nullptr)
        return;
    for (int64_t v = 0; v < s->nvar; v++) {
        if (s->status[v] == JM_BASIC) {
            s->devex[v] = 1.0;
            continue;
        }
        var_column(s, v, col);
        jm_lu_ftran(&s->lu, col, &s->work);
        double n = 1.0;
        for (int64_t i = 0; i < s->nrow; i++)
            n += col[i] * col[i];
        s->devex[v] = n;
    }
    free(col);
    jm_work_add(&s->work, (int64_t)s->nvar * (s->nrow + 1) * JM_WORK_NONZERO);
    s->devex_stale = false;
    s->n_pse_exact++;
}

constexpr int64_t PSE_CHEAP_RESTARTS = 64;

static void pse_refresh(sx *s)
{
    if (s->in_phase1 || s->n_pse_cheap < PSE_CHEAP_RESTARTS) {
        s->n_pse_cheap += !s->in_phase1;
        pse_reset(s);
    } else {
        pse_exact(s);
    }
}

static void primal_weights_reset(sx *s)
{
    if (s->pse_on)
        pse_refresh(s);
    else
        devex_reset(s);
}

static void pse_update(sx *s, int64_t q, int64_t leaving, double alpha_q)
{
    double exact = 1.0;
    if (s->ncpat >= 0) {
        for (int64_t k = 0; k < s->ncpat; k++) {
            const double v = s->col[s->cpat[k]];
            exact += v * v;
        }
        jm_work_add(&s->work, s->ncpat * JM_WORK_NONZERO);
    } else {
        for (int64_t i = 0; i < s->nrow; i++)
            exact += s->col[i] * s->col[i];
        jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
    }
    if (weight_drifted(s->devex[q], exact, DSE_DRIFT)) {
        s->devex_stale = true;
        s->n_weight_restart++;
        return;
    }

    double *tau = s->pse_tau;
    memcpy(tau, s->col, (size_t)s->nrow * sizeof *tau);
    jm_lu_btran(&s->lu, tau, &s->work);

    const jaos_model *m = s->m;
    const double inv = 1.0 / alpha_q;
    const int64_t nvisit = s->anpat < 0 ? s->nvar : s->anpat;
    int64_t touched = 0;
    for (int64_t t = 0; t < nvisit; t++) {
        const int64_t v = s->anpat < 0 ? t : s->apat[t];
        if (s->status[v] == JM_BASIC || v == q || s->alpha[v] == 0.0)
            continue;
        double sv;
        if (v >= s->ncol) {
            sv = -tau[v - s->ncol];
            touched++;
        } else {
            sv = 0.0;
            for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++) {
                const double w = tau[m->a_index[k]];
                if (w == 0.0)
                    continue;
                sv += w * s->av[k];
            }
            touched += m->a_start[v + 1] - m->a_start[v];
        }
        const double ratio = s->alpha[v] * inv;
        const double w = s->devex[v] - 2.0 * ratio * sv +
                         ratio * ratio * exact;
        const double floor = 1.0 + ratio * ratio;
        s->devex[v] = w > floor ? w : floor;
    }
    jm_work_add(&s->work, (touched + nvisit) * JM_WORK_NONZERO);
    const double wl = exact * inv * inv;
    const double floor_l = 1.0 + inv * inv;
    s->devex[leaving] = wl > floor_l ? wl : floor_l;
}

static jaos_status pivot(sx *s, int64_t r, int64_t q, bool below,
                         double theta_dual, bool *took)
{
#ifndef NDEBUG

    s->dbg_piv_since_verify++;
#endif
    int64_t leaving = s->basis[r];
    double bound = below ? s->lo[leaving] : s->up[leaving];
    double alpha_q = s->alpha[q];

    raw_column(s, q);
    {
        int64_t one = 0, nin = 1;
        const int64_t *in = &one;
        if (q < s->ncol) {
            in = s->m->a_index + s->m->a_start[q];
            nin = s->m->a_start[q + 1] - s->m->a_start[q];
        } else {
            one = q - s->ncol;
        }
        col_clear(s);
        for (int64_t k = 0; k < nin; k++)
            s->col[in[k]] = s->raw[in[k]];
#ifndef NDEBUG
        for (int64_t i = 0; i < s->nrow; i++)
            assert(s->col[i] == s->raw[i]);
#endif
        int64_t nc = 0;
        jm_lu_ftran_in(&s->lu, s->col, in, nin, 1, true, &s->work, s->cpat,
                       &nc, s->cwr, &s->ncwr);
        s->ncpat = nc * SPARSE_COL_DEN <= s->nrow ? nc : -1;
    }

    {
        double a = fabs(alpha_q), c = fabs(s->col[r]);
        double big = a > c ? a : c;
        if (big > 0.0 && fabs(alpha_q - s->col[r]) > LU_AGREE_TOL * big &&
            s->lu.n_updates > 0) {
            s->needs_refactor = true;
            s->n_stability++;
            *took = false;
            return JAOS_OK;
        }
    }
    *took = true;

    double theta_primal = (s->xb[r] - bound) / alpha_q;

    if (s->duals_dirty || s->anpat < 0) {
        assert(isfinite(theta_dual));
#ifndef NDEBUG
        for (int64_t i = 0; i < s->nrow; i++)
            assert(s->alpha[s->basis[i]] == 0.0 && s->d[s->basis[i]] == 0.0);
#endif
        const double aq = s->alpha[q];
        s->alpha[q] = 0.0;
        s->d[q] = 0.0;
        update_all_duals(s, theta_dual);
        s->alpha[q] = aq;
        s->duals_dirty = false;
        jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);
    } else {
        for (int64_t t = 0; t < s->anpat; t++)
            update_dual(s, s->apat[t], q, theta_dual);
        jm_work_add(&s->work, s->anpat * JM_WORK_NONZERO);
    }
    s->d[leaving] = -theta_dual;
    s->d[q] = 0.0;

    if (s->devex_on) {
        if (s->pse_on)
            pse_update(s, q, leaving, alpha_q);
        else
            devex_update(s, q, leaving, alpha_q);
    }

    const bool sparse_col = s->ncpat >= 0;
    if (s->dual_devex) {
        dual_devex_update(s, r);
    } else {
        if (s->nrpat >= 0) {
            if (s->ntwr < 0)
                memset(s->tau, 0, (size_t)s->nrow * sizeof *s->tau);
            else
                for (int64_t k = 0; k < s->ntwr; k++)
                    s->tau[s->twr[k]] = 0.0;
            for (int64_t k = 0; k < s->nrpat; k++)
                s->tau[s->rpat[k]] = s->rho[s->rpat[k]];
#ifndef NDEBUG
            for (int64_t i = 0; i < s->nrow; i++)
                assert(s->tau[i] == s->rho[i]);
#endif
            jm_lu_ftran_in(&s->lu, s->tau, s->rpat, s->nrpat, 0, false,
                           &s->work, nullptr, nullptr, s->twr, &s->ntwr);
        } else {
            memcpy(s->tau, s->rho, (size_t)s->nrow * sizeof *s->tau);
            jm_lu_ftran(&s->lu, s->tau, &s->work);
            s->ntwr = -1;
        }

        double exact = 0.0;
        if (s->nrpat >= 0) {
            for (int64_t k = 0; k < s->nrpat; k++) {
                double v = s->rho[s->rpat[k]];
                exact += v * v;
            }
            jm_work_add(&s->work, s->nrpat * JM_WORK_NONZERO);
        } else {
            for (int64_t i = 0; i < s->nrow; i++)
                exact += s->rho[i] * s->rho[i];
            jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
        }

        if (jm_dse_update(s->nrow, s->dse, r, s->col, s->tau, exact,
                          DSE_DRIFT, sparse_col ? s->cpat : nullptr,
                          s->ncpat)) {
            s->n_weight_restart++;
            if (s->dse_guess) {
                if (++s->n_guess_restart >= DSE_GUESS_RESTARTS) {
                    s->dse_guess = false;
                    s->dse_exact_pending = true;
                }
            } else if (!s->m->cfg.node_solve || s->cold) {
                s->dual_devex = true;
                s->dual_devex_stale = true;
                jm_log(s->m, JAOS_LOG_DETAIL,
                       "iter %lld: a steepest-edge weight drifted; "
                       "pricing by dual Devex from here",
                       (long long)s->iters);
            }
        }
        jm_work_add(&s->work,
                    (sparse_col ? s->ncpat : s->nrow) * JM_WORK_NONZERO);
    }

    double q_value = nonbasic_value(s, q);
    const bool track = s->zobj_ok && s->cut_lag < INFINITY;
    double dz = 0.0;
    if (sparse_col) {
        for (int64_t k = 0; k < s->ncpat; k++) {
            int64_t i = s->cpat[k];
            s->xb[i] -= theta_primal * s->col[i];
            if (track)
                dz += s->cost0[s->basis[i]] * s->col[i];
        }
    } else {
        for (int64_t i = 0; i < s->nrow; i++)
            s->xb[i] -= theta_primal * s->col[i];
        if (track)
            for (int64_t i = 0; i < s->nrow; i++)
                dz += s->cost0[s->basis[i]] * s->col[i];
    }
    if (track) {
        s->zobj += theta_primal * (s->cost0[q] - dz);
        jm_work_add(&s->work,
                    (sparse_col ? s->ncpat : s->nrow) * JM_WORK_NONZERO);
    }
    s->xb[r] = q_value + theta_primal;

    s->status[leaving] = below ? JM_AT_LOWER : JM_AT_UPPER;
    jm_nonbasic_insert(s->nbmark, leaving);
    s->where[leaving] = -1;
    s->basis[r] = q;
    s->status[q] = JM_BASIC;
    jm_nonbasic_remove(s->nbmark, q);
    pr_turn(s, leaving, false);
    pr_turn(s, q, true);
    s->where[q] = r;
    if (s->pviol_ok) {
        pviol_bounds(s, r);
        if (sparse_col) {
            for (int64_t k = 0; k < s->ncpat; k++)
                pviol_set(s, s->cpat[k]);
            pviol_set(s, r);
        } else {
            pviol_all(s);
        }
    }

    if (s->devex_on && s->devex_stale && !s->pse_on)
        primal_weights_reset(s);
    if (s->dual_devex && s->dual_devex_stale)
        dual_devex_reset(s);

    if (shifts_costs(s))
        shift_to_feasible(s, leaving);

    if (s->lu.n_updates >= REFACTOR_EVERY) {
        s->needs_refactor = true;
        return JAOS_OK;
    }
    jaos_status ust = jm_lu_update_kept(&s->lu, r, s->raw, LU_UPDATE_TOL,
                                        &s->work);
    if (ust == JAOS_ERR_NUMERICAL || ust == JAOS_ERR_OUT_OF_MEMORY) {
        s->needs_refactor = true;
        return JAOS_OK;
    }
    return ust;
}

static void repair_dual_infeasibility(sx *s)
{
    for (int64_t v = 0; v < s->nvar; v++) {
        if (s->status[v] == JM_BASIC || s->fake[v] != NOT_FAKE ||
            s->lo[v] == s->up[v])
            continue;

        double to;
        if (s->status[v] == JM_AT_LOWER && s->d[v] < 0.0)
            to = s->up[v];
        else if (s->status[v] == JM_AT_UPPER && s->d[v] > 0.0)
            to = s->lo[v];
        else
            continue;
        if (!isfinite(to))
            continue;

        double delta = to - nonbasic_value(s, v);
        s->ncwr = -1;
        var_column(s, v, s->col);
        for (int64_t i = 0; i < s->nrow; i++)
            s->col[i] *= delta;
        jm_lu_ftran(&s->lu, s->col, &s->work);

        bool safe = true;
        for (int64_t i = 0; i < s->nrow; i++) {
            double x = s->xb[i] - s->col[i];
            int64_t b = s->basis[i];
            if (x < s->lo[b] - s->primal_tol ||
                x > s->up[b] + s->primal_tol) {
                safe = false;
                break;
            }

            if ((s->fake[b] == FAKE_LO && x <= s->lo[b] + s->primal_tol) ||
                (s->fake[b] == FAKE_UP && x >= s->up[b] - s->primal_tol)) {
                safe = false;
                break;
            }
        }
        jm_work_add(&s->work, 2 * s->nrow * JM_WORK_NONZERO);
        if (!safe)
            continue;

        for (int64_t i = 0; i < s->nrow; i++)
            s->xb[i] -= s->col[i];
        s->pviol_ok = false;
        s->status[v] = s->status[v] == JM_AT_LOWER ? JM_AT_UPPER
                                                   : JM_AT_LOWER;
    }
}

static bool repay_shifts(sx *s)
{
    bool any = false;
    for (int64_t v = 0; v < s->nvar; v++) {
        if (s->cost[v] == s->cost0[v] && s->shift[v] == 0.0)
            continue;
        s->cost[v] = s->cost0[v];
        s->shift[v] = 0.0;
        any = true;
    }
    return any;
}

static bool shifts_outstanding(const sx *s)
{
    for (int64_t v = 0; v < s->nvar; v++)
        if (s->cost[v] != s->cost0[v] || s->shift[v] != 0.0)
            return true;
    return false;
}

static void settle_fixed(sx *s)
{
    for (int64_t v = 0; v < s->nvar; v++) {
        if (s->lo[v] != s->up[v])
            continue;
        if (s->status[v] == JM_AT_LOWER && s->d[v] < 0.0)
            s->status[v] = JM_AT_UPPER;
        else if (s->status[v] == JM_AT_UPPER && s->d[v] > 0.0)
            s->status[v] = JM_AT_LOWER;
    }
}

static void settle_shifts(sx *s)
{
    if (repay_shifts(s)) {
        compute_duals(s, false);
        repair_dual_infeasibility(s);
    }
    settle_fixed(s);
}

static jaos_status run(sx *s, jaos_solve_status *out);

static double dual_breach(const sx *s, int64_t v)
{
    if (s->lo[v] == s->up[v])
        return 0.0;
    switch (s->status[v]) {
    case JM_AT_LOWER: return s->d[v] < -s->dual_tol ? -s->d[v] : 0.0;
    case JM_AT_UPPER: return s->d[v] > s->dual_tol ? s->d[v] : 0.0;
    case JM_FREE:     return fabs(s->d[v]) > s->dual_tol ? fabs(s->d[v]) : 0.0;
    case JM_BASIC:    break;
    }
    return 0.0;
}

static double published_breach(const sx *s, int64_t v)
{
    const jaos_model *m = s->m;
    if (s->lo[v] == s->up[v])
        return 0.0;
    const double d = v < s->ncol ? s->d[v] / m->col_scale[v]
                                 : s->d[v] * m->row_scale[v - s->ncol];
    switch (s->status[v]) {
    case JM_AT_LOWER: return d < -s->dual_tol ? -d : 0.0;
    case JM_AT_UPPER: return d > s->dual_tol ? d : 0.0;
    case JM_FREE:     return fabs(d) > s->dual_tol ? fabs(d) : 0.0;
    case JM_BASIC:    break;
    }
    return 0.0;
}

static bool breached(const sx *s, int64_t v)
{
    return dual_breach(s, v) != 0.0 || published_breach(s, v) != 0.0;
}

static bool save_settled(sx *s)
{
    if (s->sav_status == nullptr) {
        s->sav_status = jm_alloc_array(s->nvar, sizeof *s->sav_status);
        s->sav_basis  = jm_alloc_array(s->nrow, sizeof *s->sav_basis);
        s->sav_lo     = jm_alloc_array(s->nvar, sizeof *s->sav_lo);
        s->sav_up     = jm_alloc_array(s->nvar, sizeof *s->sav_up);
        s->sav_fake   = jm_alloc_array(s->nvar, sizeof *s->sav_fake);
        if (!s->sav_status || !s->sav_basis || !s->sav_lo || !s->sav_up ||
            !s->sav_fake)
            return false;
    }
    memcpy(s->sav_status, s->status, (size_t)s->nvar * sizeof *s->status);
    memcpy(s->sav_basis, s->basis, (size_t)s->nrow * sizeof *s->basis);
    memcpy(s->sav_lo, s->lo, (size_t)s->nvar * sizeof *s->lo);
    memcpy(s->sav_up, s->up, (size_t)s->nvar * sizeof *s->up);
    memcpy(s->sav_fake, s->fake, (size_t)s->nvar * sizeof *s->fake);
    return true;
}

static double point_objective(const sx *s)
{
    double sum = 0.0, comp = 0.0;
    for (int64_t v = 0; v < s->nvar; v++) {
        const double x = s->status[v] == JM_BASIC ? s->xb[s->where[v]]
                                                  : nonbasic_value(s, v);
        const double c = s->cost0[v];
        const double t = c * x;
        jm_obj_add(&sum, &comp, t);
        const double e = jm_two_product_residue(c, x, t);
        if (e != 0.0)
            jm_obj_add(&sum, &comp, e);
    }

    return (isfinite(sum) && isfinite(comp)) ? sum + comp : sum;
}

static double settled_objective(const sx *s)
{
#ifndef NDEBUG

    for (int64_t v = 0; v < s->nvar; v++)
        assert(s->shift[v] == 0.0 && s->cost[v] == s->cost0[v]);
#endif
    return point_objective(s);
}

static bool stop_bound_in(sx *s, double *y, double *out)
{
    if (s->needs_refactor)
        return false;
    if (y == s->tau)
        s->ntwr = -1;
    for (int64_t i = 0; i < s->nrow; i++)
        y[i] = s->cost0[s->basis[i]];
    jm_lu_btran(&s->lu, y, &s->work);
    double sum = 0.0, comp = 0.0;
    for (int64_t v = 0; v < s->nvar; v++) {
        if (s->status[v] == JM_BASIC)
            continue;
        const double d = s->cost0[v] - price_entry(s, y, v);
        if (d == 0.0)
            continue;
        const double b = d > 0.0 ? real_lower(s, v) : real_upper(s, v);
        if (!isfinite(b))
            return false;
        jm_obj_add(&sum, &comp, d * b);
    }
    *out = sum + comp;
    return isfinite(*out);
}

static bool stop_bound(sx *s, double *out)
{
    return stop_bound_in(s, s->y, out);
}

static bool past_cutoff(sx *s)
{
    if (!s->zobj_ok) {
        s->zobj = point_objective(s);
        s->zobj_ok = true;
        jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);
    }
    if (!(s->zobj >= s->cut_lag))
        return false;
    jm_work_add(&s->work, (s->m->num_nz + s->nvar) * JM_WORK_NONZERO);
    double lag = 0.0;
    if (stop_bound_in(s, s->tau, &lag) && lag >= s->cut_lag) {
        s->cut_bound = lag;
        s->cut_hit = true;
        return true;
    }
    s->cut_lag = INFINITY;
    return false;
}

static double settled_dual_violation(const sx *s)
{
    double worst = 0.0;
    for (int64_t v = 0; v < s->nvar; v++) {
        double br = published_breach(s, v);
        if (br > worst)
            worst = br;
    }
    return worst;
}

static double published_terms(const sx *s, int64_t j)
{
    const jaos_model *m = s->m;
    double size = fabs(s->cost0[j]);
    for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
        size += fabs(s->av[k] * s->y[m->a_index[k]]);
    size /= m->col_scale[j];
    return size > 1.0 ? size : 1.0;
}

static double settled_violation_by_terms(sx *s)
{
    const jaos_model *m = s->m;
    double worst = 0.0;
    bool rows = false;
    for (int64_t v = 0; v < s->nvar; v++) {
        const double br = published_breach(s, v);
        if (br == 0.0)
            continue;
        if (v >= s->ncol) {
            rows = true;
            continue;
        }
        const double rel = br / published_terms(s, v);
        if (rel > worst)
            worst = rel;
    }
    if (!rows)
        return worst;

    s->ntwr = -1;
    double *reach = s->tau;
    for (int64_t i = 0; i < s->nrow; i++)
        reach[i] = 0.0;
    for (int64_t j = 0; j < s->ncol; j++) {
        const double per = 1.0 / (m->col_scale[j] * published_terms(s, j));
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double t = fabs(s->av[k]) * per;
            if (t > reach[i])
                reach[i] = t;
        }
    }
    for (int64_t i = 0; i < s->nrow; i++) {
        const double br = published_breach(s, s->ncol + i);
        if (br == 0.0)
            continue;
        const double t = reach[i] / m->row_scale[i];
        const double rel = t > 0.0 && t < 1.0 ? br * t : br;
        if (rel > worst)
            worst = rel;
    }
    return worst;
}

static int settled_class(double tol, double dviol, double rel)
{
    if (dviol <= tol)
        return 0;
    return rel <= tol ? 1 : 2;
}

static bool better_point(double tol, double dviol_a, double rel_a,
                         double obj_a, double dviol_b, double rel_b,
                         double obj_b)
{
    const int a = settled_class(tol, dviol_a, rel_a);
    const int b = settled_class(tol, dviol_b, rel_b);
    if (a != b)
        return a < b;
    return a == 0 ? obj_a < obj_b : dviol_a < dviol_b;
}

static bool beats_best(sx *s)
{
    return better_point(s->dual_tol, settled_dual_violation(s),
                        settled_violation_by_terms(s), settled_objective(s),
                        s->bst_dviol, s->bst_rel, s->bst_obj);
}

static bool save_best(sx *s)
{
    if (s->bst_status == nullptr) {
        s->bst_status = jm_alloc_array(s->nvar, sizeof *s->bst_status);
        s->bst_basis  = jm_alloc_array(s->nrow, sizeof *s->bst_basis);
        s->bst_lo     = jm_alloc_array(s->nvar, sizeof *s->bst_lo);
        s->bst_up     = jm_alloc_array(s->nvar, sizeof *s->bst_up);
        s->bst_fake   = jm_alloc_array(s->nvar, sizeof *s->bst_fake);
        if (!s->bst_status || !s->bst_basis || !s->bst_lo || !s->bst_up ||
            !s->bst_fake)
            return false;
    }
    memcpy(s->bst_status, s->status, (size_t)s->nvar * sizeof *s->status);
    memcpy(s->bst_basis, s->basis, (size_t)s->nrow * sizeof *s->basis);
    memcpy(s->bst_lo, s->lo, (size_t)s->nvar * sizeof *s->lo);
    memcpy(s->bst_up, s->up, (size_t)s->nvar * sizeof *s->up);
    memcpy(s->bst_fake, s->fake, (size_t)s->nvar * sizeof *s->fake);
    s->bst_obj = settled_objective(s);
    s->bst_dviol = settled_dual_violation(s);
    s->bst_rel = settled_violation_by_terms(s);
    s->bst_valid = true;
    return true;
}

static jaos_status take_best_if_better(sx *s, bool *ok)
{
    *ok = true;
    if (!s->bst_valid ||
        !better_point(s->dual_tol, s->bst_dviol, s->bst_rel, s->bst_obj,
                      settled_dual_violation(s),
                      settled_violation_by_terms(s), settled_objective(s)))
        return JAOS_OK;

    repay_shifts(s);
    memcpy(s->status, s->bst_status, (size_t)s->nvar * sizeof *s->status);
    memcpy(s->basis, s->bst_basis, (size_t)s->nrow * sizeof *s->basis);
    memcpy(s->lo, s->bst_lo, (size_t)s->nvar * sizeof *s->lo);
    memcpy(s->up, s->bst_up, (size_t)s->nvar * sizeof *s->up);
    memcpy(s->fake, s->bst_fake, (size_t)s->nvar * sizeof *s->fake);
    s->pviol_ok = false;

    for (int64_t v = 0; v < s->nvar; v++)
        s->where[v] = -1;
    for (int64_t i = 0; i < s->nrow; i++)
        s->where[s->basis[i]] = i;

    jm_nonbasic_build(s->nvar, s->status, s->nbmark);
    pr_rebuild(s);

    s->needs_refactor = true;
    set_verified(s, false);
    return refresh(s, ok, true);
}

static jaos_status restore_settled(sx *s, bool *ok)
{
    repay_shifts(s);
    memcpy(s->status, s->sav_status, (size_t)s->nvar * sizeof *s->status);
    memcpy(s->basis, s->sav_basis, (size_t)s->nrow * sizeof *s->basis);
    memcpy(s->lo, s->sav_lo, (size_t)s->nvar * sizeof *s->lo);
    memcpy(s->up, s->sav_up, (size_t)s->nvar * sizeof *s->up);
    memcpy(s->fake, s->sav_fake, (size_t)s->nvar * sizeof *s->fake);
    s->pviol_ok = false;

    for (int64_t v = 0; v < s->nvar; v++)
        s->where[v] = -1;
    for (int64_t i = 0; i < s->nrow; i++)
        s->where[s->basis[i]] = i;
    jm_nonbasic_build(s->nvar, s->status, s->nbmark);
    pr_rebuild(s);

    s->needs_refactor = true;
    return refresh(s, ok, true);
}

static double column_traffic(const sx *s, int64_t v)
{
    double t = fabs(s->cost[v]);
    if (v >= s->ncol)
        return t + fabs(s->y[v - s->ncol]);

    const jaos_model *m = s->m;
    for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
        t += fabs(s->y[m->a_index[k]] * s->av[k]);
    return t;
}

static double alpha_traffic(sx *s, int64_t v)
{
    if (v >= s->ncol) {
        jm_work_add(&s->work, JM_WORK_NONZERO);
        return fabs(s->rho[v - s->ncol]);
    }
    const jaos_model *m = s->m;
    double t = 0.0;
    for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
        t += fabs(s->rho[m->a_index[k]] * s->av[k]);
    jm_work_add(&s->work, (m->a_start[v + 1] - m->a_start[v]) *
                          JM_WORK_NONZERO);
    return t;
}

static bool alpha_unusable(sx *s, int64_t q, double *min_alpha)
{
    const double a = fabs(s->alpha[q]);
    *min_alpha = PIVOT_MIN;
    if (a < PIVOT_MIN)
        return true;
    const double rel = PIVOT_MARGIN * DBL_EPSILON * alpha_traffic(s, q);
    if (a < rel) {
        *min_alpha = rel;
        return true;
    }
    return false;
}

static bool can_move(const sx *s, int64_t v)
{
    double wrong_way;
    switch (s->status[v]) {
    case JM_AT_LOWER: wrong_way = s->d[v] < 0.0 ? -s->d[v] : 0.0; break;
    case JM_AT_UPPER: wrong_way = s->d[v] > 0.0 ? s->d[v] : 0.0; break;
    default:          return false;
    }
    if (wrong_way == 0.0)
        return false;
    if (wrong_way <= NOISE_MARGIN * DBL_EPSILON * column_traffic(s, v))
        return false;

    double other = s->status[v] == JM_AT_LOWER ? real_upper(s, v)
                                               : real_lower(s, v);
    if (!isfinite(other))
        return false;

    return breached(s, v);
}

static bool anything_to_move(const sx *s)
{
    for (int64_t v = 0; v < s->nvar; v++)
        if (can_move(s, v))
            return true;
    return false;
}

static void arm_reentry(sx *s)
{
    for (int64_t v = 0; v < s->nvar; v++) {
        if (can_move(s, v)) {
            s->status[v] = s->status[v] == JM_AT_LOWER ? JM_AT_UPPER
                                                       : JM_AT_LOWER;
        } else if (dual_breach(s, v) != 0.0) {

            shift_to_feasible(s, v);
        }
    }
}

static bool wants_a_pivot(const sx *s, int64_t v)
{
    if (!breached(s, v))
        return false;
    double wrong_way = fabs(s->d[v]);
    if (wrong_way <= NOISE_MARGIN * DBL_EPSILON * column_traffic(s, v))
        return false;
    if (s->status[v] == JM_FREE)
        return true;
    return !isfinite(s->status[v] == JM_AT_LOWER ? real_upper(s, v)
                                                : real_lower(s, v));
}

static int64_t primal_apply_floor(sx *s, int64_t n, double cmax)
{
    const double rel = PIVOT_MARGIN * DBL_EPSILON * cmax;
    if (!(rel > PIVOT_MIN) || n == 0)
        return n;
    int64_t m = 0;
    for (int64_t k = 0; k < n; k++) {
        if (s->pden[k] < rel)
            continue;
        s->prow[m] = s->prow[k];
        s->pnum[m] = s->pnum[k];
        s->pden[m] = s->pden[k];
        m++;
    }
    jm_work_add(&s->work, n * JM_WORK_NONZERO);
    return m > 0 ? m : n;
}

static int64_t primal_pick(sx *s, int64_t n, bool bland)
{
    if (n <= 0)
        return -1;
#ifndef NDEBUG
    for (int64_t k = 0; k < n; k++)
        assert(s->pden[k] > 0.0 && s->pnum[k] >= 0.0);
#endif
    if (!bland) {
        const double width = PRIMAL_HARRIS_DELTA * s->primal_tol;

        assert(PRIMAL_HARRIS_DELTA > 0.0 && PRIMAL_HARRIS_DELTA <= 1.0);
        assert(width >= 0.0 && width <= s->primal_tol);
        const int64_t k = jm_harris_pick(n, s->pnum, s->pden, width);
        jm_work_add(&s->work, 2 * n * JM_WORK_NONZERO);
        return k;
    }
    int64_t best = -1;
    double best_step = HUGE_VAL;
    for (int64_t k = 0; k < n; k++) {
        const double t = s->pnum[k] / s->pden[k];
        if (jm_primal_row_wins(t, s->basis[s->prow[k]], best_step,
                               best >= 0 ? s->basis[s->prow[best]] : -1,
                               true)) {
            best_step = t;
            best = k;
        }
    }
    jm_work_add(&s->work, n * JM_WORK_NONZERO);
    return best;
}

static void snap_if_past(sx *s, int64_t r, bool below)
{
    const int64_t v = s->basis[r];
    const double bound = below ? real_lower(s, v) : real_upper(s, v);
    if (below ? s->xb[r] < bound : s->xb[r] > bound) {
        s->xb[r] = bound;
        pviol_touch(s, r);
    }
}

static double primal_dir(const sx *s, int64_t q)
{
    return s->d[q] < 0.0 ? 1.0 : -1.0;
}

static int64_t primal_ratio_test(sx *s, int64_t q, double dir, bool bland,
                                 bool *below, double *step)
{
    s->ncwr = -1;
    var_column(s, q, s->col);
    jm_lu_ftran(&s->lu, s->col, &s->work);

    int64_t n = 0;
    double cmax = 0.0;

    for (int64_t i = 0; i < s->nrow; i++) {
        const double move = -dir * s->col[i];
        const double amove = fabs(move);
        if (amove > cmax)
            cmax = amove;
        if (!(amove >= PIVOT_MIN))
            continue;

        const int64_t b = s->basis[i];
        const double limit = move < 0.0 ? real_lower(s, b) : real_upper(s, b);
        if (!isfinite(limit))
            continue;

        double dist = move > 0.0 ? limit - s->xb[i] : s->xb[i] - limit;
        if (dist < 0.0)
            dist = 0.0;
        s->prow[n] = i;
        s->pnum[n] = dist;
        s->pden[n] = amove;
        n++;
    }
    jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);

    n = primal_apply_floor(s, n, cmax);
    const int64_t k = primal_pick(s, n, bland);
    if (k < 0) {
        *step = HUGE_VAL;
        return -1;
    }
    const int64_t r = s->prow[k];
    *below = -dir * s->col[r] < 0.0;
    *step = s->pnum[k] / s->pden[k];
    if (*step == 0.0)
        snap_if_past(s, r, *below);
    return r;
}

static jaos_status primal_cleanup(sx *s, int64_t *pivots)
{
    *pivots = 0;

    int64_t n = 0;
    for (int64_t v = 0; v < s->nvar; v++)
        if (wants_a_pivot(s, v))
            s->cand[n++] = v;

    for (int64_t k = 0; k < n; k++) {
        int64_t q = s->cand[k];
        if (s->status[q] == JM_BASIC)
            continue;

        if (s->cost[q] != s->cost0[q] || s->shift[q] != 0.0) {
            const double give_back = s->cost[q] - s->cost0[q];
            s->cost[q] = s->cost0[q];
            s->d[q] -= give_back;
            s->shift[q] = 0.0;
            s->duals_dirty = true;
        }
        if (!breached(s, q))
            continue;

        bool below = false;
        double step = 0.0;

        int64_t r = primal_ratio_test(s, q, primal_dir(s, q), false, &below,
                                      &step);
        if (r < 0)
            continue;

        build_pricing_row(s, r);

        double min_alpha = 0.0;
        if (alpha_unusable(s, q, &min_alpha))
            continue;

        bool took = false;
        jaos_status st = pivot(s, r, q, below, s->d[q] / s->alpha[q], &took);
        if (st != JAOS_OK)
            return st;
        if (!took) {

            break;
        }

        s->iters++;
        (*pivots)++;

        if (s->needs_refactor)
            break;
    }
    return JAOS_OK;
}

static jaos_status settle_without_moves(sx *s, bool *done)
{
    *done = true;
    if (!save_settled(s))
        return JAOS_ERR_OUT_OF_MEMORY;

    int64_t pivots = 0;
    jaos_status st = primal_cleanup(s, &pivots);
    if (st != JAOS_OK)
        return st;
    if (pivots == 0) {

        bool ok = false;
        st = take_best_if_better(s, &ok);
        if (st != JAOS_OK)
            return st;
        return ok ? JAOS_OK : JAOS_ERR_NUMERICAL;
    }

    bool ok = false;
    set_verified(s, false);
    s->needs_refactor = true;
    st = refresh(s, &ok, true);
    if (st != JAOS_OK)
        return st;
    if (!ok) {
        st = restore_settled(s, &ok);
        if (st != JAOS_OK)
            return st;
        if (!ok)
            return JAOS_ERR_NUMERICAL;

        s->m->err[0] = '\0';
        return JAOS_OK;
    }
    settle_shifts(s);
    if (beats_best(s) && !save_best(s))
        return JAOS_ERR_OUT_OF_MEMORY;
    *done = false;
    return JAOS_OK;
}

static jaos_status reenter_after_settling(sx *s, jaos_solve_status *stopped,
                                          bool resume)
{
    if (!resume) {
        s->bst_valid = false;
        if (!save_best(s))
            return JAOS_ERR_OUT_OF_MEMORY;
        s->settle_round = 0;
        s->settle_from = s->work.units;
    }

    const int64_t rounds = s->primal_run ? SETTLE_ROUNDS_PRIMAL
                                         : SETTLE_ROUNDS;

    for (int64_t round = s->settle_round; round < rounds; round++) {
        s->settle_round = round;
        if (resume) {
            resume = false;
        } else if (!anything_to_move(s)) {
            bool done = false;
            const jaos_status st = settle_without_moves(s, &done);
            if (st != JAOS_OK || done)
                return st;
            continue;
        } else if (!s->primal_run && round >= SETTLE_ROUNDS_FREE &&
                   s->work.units - s->settle_from >
                       s->settle_from - s->walk_from) {
            break;
        } else {
            if (!save_settled(s))
                return JAOS_ERR_OUT_OF_MEMORY;
            arm_reentry(s);
            set_verified(s, false);
            s->needs_refactor = true;
        }

        jaos_solve_status again = JAOS_SOLVE_NOT_RUN;
        jaos_status st = run(s, &again);
        if (st != JAOS_OK)
            return st;

        if (again == JAOS_SOLVE_OPTIMAL) {
            settle_shifts(s);
            if (beats_best(s) && !save_best(s))
                return JAOS_ERR_OUT_OF_MEMORY;
            continue;
        }

        const bool halted = again == JAOS_SOLVE_WORK_LIMIT ||
                            again == JAOS_SOLVE_TIME_LIMIT ||
                            again == JAOS_SOLVE_INTERRUPTED;
        if (halted && !s->m->cfg.node_solve) {
            s->stage = STAGE_REENTER;
            *stopped = again;
            return JAOS_OK;
        }

        bool ok = false;
        st = restore_settled(s, &ok);
        if (st != JAOS_OK)
            return st;
        if (!ok)
            return JAOS_ERR_NUMERICAL;
        settle_shifts(s);
        if (halted) {
            *stopped = again;
            return JAOS_OK;
        }
        st = take_best_if_better(s, &ok);
        if (st != JAOS_OK)
            return st;
        return ok ? JAOS_OK : JAOS_ERR_NUMERICAL;
    }

    bool ok = false;
    jaos_status st = take_best_if_better(s, &ok);
    if (st != JAOS_OK)
        return st;
    return ok ? JAOS_OK : JAOS_ERR_NUMERICAL;
}

static bool held_by_an_invented_bound(const sx *s, int64_t j)
{
    if (s->fake[j] == FAKE_LO)
        return s->status[j] == JM_AT_LOWER && s->d[j] > s->dual_tol;
    if (s->fake[j] == FAKE_UP)
        return s->status[j] == JM_AT_UPPER && s->d[j] < -s->dual_tol;
    return false;
}

static bool improves_without_limit(sx *s, int64_t j)
{
    s->ncwr = -1;
    var_column(s, j, s->col);
    jm_lu_ftran(&s->lu, s->col, &s->work);

    const double sgn = (s->fake[j] == FAKE_LO) ? 1.0 : -1.0;

    bool unlimited = true;
    for (int64_t i = 0; i < s->nrow; i++) {
        double step = sgn * s->col[i];
        if (fabs(step) < PIVOT_MIN)
            continue;
        int64_t b = s->basis[i];
        double limit = step > 0.0 ? real_upper(s, b) : real_lower(s, b);
        if (isfinite(limit)) {
            unlimited = false;
            break;
        }
    }
    jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
    return unlimited;
}

static bool combined_improves_without_limit(sx *s)
{
    const jaos_model *m = s->m;

    s->ncwr = -1;
    memset(s->col, 0, (size_t)s->nrow * sizeof *s->col);
    for (int64_t j = 0; j < s->ncol; j++) {
        if (!held_by_an_invented_bound(s, j))
            continue;
        const double sgn = (s->fake[j] == FAKE_LO) ? 1.0 : -1.0;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            s->col[m->a_index[k]] += sgn * s->av[k];
        jm_work_add(&s->work,
                    (m->a_start[j + 1] - m->a_start[j]) * JM_WORK_NONZERO);
    }
    jm_lu_ftran(&s->lu, s->col, &s->work);

    bool unlimited = true;
    for (int64_t i = 0; i < s->nrow; i++) {
        const double step = s->col[i];
        if (fabs(step) < PIVOT_MIN)
            continue;
        const int64_t b = s->basis[i];
        const double limit = step > 0.0 ? real_upper(s, b) : real_lower(s, b);
        if (isfinite(limit)) {
            unlimited = false;
            break;
        }
    }
    jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
    return unlimited;
}

static void ray_basics(sx *s, double bsign)
{
    memset(s->uray, 0, (size_t)s->ncol * sizeof *s->uray);
    for (int64_t i = 0; i < s->nrow; i++) {
        if (fabs(s->col[i]) < PIVOT_MIN)
            continue;
        const int64_t b = s->basis[i];
        if (b < s->ncol)
            s->uray[b] = bsign * s->col[i];
    }
}

static jaos_solve_status classify_optimum(sx *s)
{
    int64_t blocked = -1;

    for (int64_t j = 0; j < s->ncol; j++) {
        if (!held_by_an_invented_bound(s, j))
            continue;
        if (improves_without_limit(s, j)) {

            const double sgn = (s->fake[j] == FAKE_LO) ? 1.0 : -1.0;
            ray_basics(s, sgn);
            s->uray[j] = -sgn;
            s->uray_ok = true;
            return JAOS_SOLVE_UNBOUNDED;
        }
        if (blocked < 0)
            blocked = j;
    }

    if (blocked < 0)
        return JAOS_SOLVE_OPTIMAL;

    if (combined_improves_without_limit(s)) {

        ray_basics(s, 1.0);
        for (int64_t j = 0; j < s->ncol; j++)
            if (held_by_an_invented_bound(s, j))
                s->uray[j] = (s->fake[j] == FAKE_LO) ? -1.0 : 1.0;
        s->uray_ok = true;
        return JAOS_SOLVE_UNBOUNDED;
    }

    jm_set_err(s->m, "column %lld improves past the bound dual phase 1 lent "
                     "it; moving that column alone runs into a constraint, "
                     "and so does the one direction that moves several "
                     "columns together at unit rate; the model is therefore "
                     "either bounded at an optimum beyond the reach of this "
                     "phase 1, or unbounded along a direction neither test "
                     "tries, and this verdict decides neither",
                     (long long)blocked);
    return JAOS_SOLVE_NUMERICAL_ERROR;
}

static double elapsed_seconds(const sx *s)
{
    return jm_monotonic_seconds() - s->started;
}

static bool out_of_time(const sx *s)
{
    if (s->m->cfg.time_limit <= 0.0)
        return false;
    return elapsed_seconds(s) >= s->m->cfg.time_limit;
}

static bool row_proves_infeasible(sx *s, int64_t r, bool below,
                                  double violation)
{
    bool lent = false;
    for (int64_t j = 0; j < s->ncol && !lent; j++)
        lent = s->fake[j] != NOT_FAKE;
    if (!lent && violation >= INFEAS_CHECK_UNDER)
        return true;

    const jaos_model *const m = s->m;
    double reach = 0.0, lost = 0.0, size = 0.0;
    for (int64_t v = 0; v < s->nvar; v++) {
        double g = v == s->basis[r] ? 1.0 : 0.0;
        if (s->status[v] != JM_BASIC) {
            if (v >= s->ncol)
                g = -s->rho[v - s->ncol];
            else
                for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
                    g += s->av[k] * s->rho[m->a_index[k]];
        }
        if (fabs(g) < PIVOT_MIN)
            continue;
        const double b = (g > 0.0) == below ? real_lower(s, v) : real_upper(s, v);
        if (!isfinite(b))
            return false;
        const double t = g * b, sum = reach + t;
        lost += fabs(reach) >= fabs(t) ? (reach - sum) + t : (t - sum) + reach;
        reach = sum;
        size += fabs(t);
    }
    reach += lost;
    jm_work_add(&s->work, (m->num_nz + s->nvar) * JM_WORK_NONZERO);
    return (below ? reach : -reach) > INFEAS_ROUND_ULPS * DBL_EPSILON * size;
}

static double primal_worst_violation(const sx *s)
{
    double worst = 0.0;
    for (int64_t i = 0; i < s->nrow; i++) {
        const int64_t v = s->basis[i];
        const double lo = real_lower(s, v), up = real_upper(s, v);
        double viol = 0.0;
        if (isfinite(lo) && lo - s->xb[i] > viol)
            viol = lo - s->xb[i];
        if (isfinite(up) && s->xb[i] - up > viol)
            viol = s->xb[i] - up;
        if (viol > worst)
            worst = viol;
    }
    return worst;
}

static int64_t primal_price(sx *s, double *total)
{

    if (!s->bland &&
        s->iters - s->last_gain > STALL_FACTOR * (s->nrow + s->ncol + 1)) {
        s->bland = true;
        s->n_bland++;
        jm_log(s->m, JAOS_LOG_DETAIL,
               "iter %lld: no progress for %lld iterations, switching to "
               "Bland's rule", (long long)s->iters,
               (long long)(s->iters - s->last_gain));
    }

    int64_t best = -1;
    double best_breach = 0.0;
    double sum = 0.0;

    for (int64_t v = 0; v < s->nvar; v++) {
        if (s->status[v] == JM_BASIC)
            continue;
        if (s->lo[v] == s->up[v])
            continue;
        const double breach = dual_breach(s, v);
        if (breach == 0.0)
            continue;
        sum += breach;

        if (s->bland) {
            if (best < 0)
                best = v;
            continue;
        }
        const double score = s->devex_on ? breach * breach / s->devex[v]
                                         : breach;
        if (score > best_breach) {
            best_breach = score;
            best = v;
        }
    }
    jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);
    *total = sum;
    return best;
}

static void primal_move_to(sx *s, int64_t q, double delta, jm_var_status to)
{
#ifndef NDEBUG

    {
        double *chk = s->dbg_col;
        const jm_work saved = s->work;
        var_column(s, q, chk);
        jm_lu_ftran(&s->lu, chk, &s->work);
        s->work = saved;
        assert(memcmp(chk, s->col, (size_t)s->nrow * sizeof *chk) == 0);
    }
#endif
    for (int64_t i = 0; i < s->nrow; i++)
        s->xb[i] -= delta * s->col[i];
    jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
    s->pviol_ok = false;

    s->status[q] = to;
}

static void primal_bound_flip(sx *s, int64_t q, double delta)
{
    primal_move_to(s, q, delta,
                   s->status[q] == JM_AT_LOWER ? JM_AT_UPPER : JM_AT_LOWER);
}

static jaos_status retire_one_loan(sx *s, int64_t j, bool *off)
{
    *off = false;

    const bool lent_low = s->fake[j] == FAKE_LO;
    const double dir = lent_low ? 1.0 : -1.0;
    const double target = lent_low ? s->up[j] : s->lo[j];
    const double from = nonbasic_value(s, j);

    bool below = false;
    double step = 0.0;
    const int64_t r = primal_ratio_test(s, j, dir, false, &below, &step);
    const double reach = isfinite(target) ? fabs(target - from) : HUGE_VAL;

    if (r >= 0 && step < reach) {
        build_pricing_row(s, r);
        double min_alpha = 0.0;
        if (alpha_unusable(s, j, &min_alpha))
            return JAOS_OK;
        bool took = false;
        const jaos_status st = pivot(s, r, j, below, s->d[j] / s->alpha[j],
                                     &took);
        if (st != JAOS_OK)
            return st;
        if (!took)
            return JAOS_OK;
        s->iters++;
    } else if (isfinite(target)) {
        primal_bound_flip(s, j, target - from);
    } else {
        primal_move_to(s, j, -from, JM_FREE);
    }

    assert(s->status[j] != (lent_low ? JM_AT_LOWER : JM_AT_UPPER));
    if (lent_low)
        s->lo[j] = -HUGE_VAL;
    else
        s->up[j] = HUGE_VAL;
    s->fake[j] = NOT_FAKE;
    s->pviol_ok = false;
    set_verified(s, false);
    *off = true;
    return JAOS_OK;
}

static bool rests_on_a_loan(const sx *s, int64_t j)
{
    return (s->fake[j] == FAKE_LO && s->status[j] == JM_AT_LOWER) ||
           (s->fake[j] == FAKE_UP && s->status[j] == JM_AT_UPPER);
}

static double loan_reach(const sx *s, int64_t j)
{
    const double from = nonbasic_value(s, j);
    const double target = s->fake[j] == FAKE_LO ? s->up[j] : s->lo[j];
    return isfinite(target) ? fabs(target - from) : fabs(from);
}

static double objective_traffic(const sx *s)
{
    double t = 0.0;
    for (int64_t v = 0; v < s->nvar; v++) {
        const double x = s->status[v] == JM_BASIC ? s->xb[s->where[v]]
                                                  : nonbasic_value(s, v);
        t += fabs(s->cost0[v] * x);
    }
    return isfinite(t) ? t : 0.0;
}

static bool loan_moves_the_objective(const sx *s, int64_t j, double bar)
{
    const double d = fabs(s->d[j]);
    return d * loan_reach(s, j) > bar &&
           d > LOAN_ROUND_ULPS * DBL_EPSILON * s->m->col_scale[j] *
                   published_terms(s, j);
}

static jaos_status retirement_undone(sx *s, int64_t retired, double dviol,
                                     double pviol)
{
    bool ok = false;
    const jaos_status st = restore_settled(s, &ok);
    if (st != JAOS_OK)
        return st;
    if (!ok)
        return JAOS_ERR_NUMERICAL;
    s->m->err[0] = '\0';
    settle_shifts(s);
    jm_log(s->m, JAOS_LOG_DETAIL,
           "%lld lent bounds retired and put back: the point that came out "
           "breaches its dual signs by %.6g and its own bounds by %.6g",
           (long long)retired, dviol, pviol);
    return JAOS_OK;
}

static jaos_status retire_lent_bounds(sx *s)
{
    bool any = false;
    for (int64_t j = 0; j < s->ncol && !any; j++)
        any = rests_on_a_loan(s, j);
    if (!any)
        return JAOS_OK;

    if (!save_settled(s))
        return JAOS_ERR_OUT_OF_MEMORY;

    int64_t retired = 0, declined = 0, priced = 0;

    for (int pass = 0; pass < 2; pass++) {
        bool rebuilt = false;
        for (int64_t j = 0; j < s->ncol; j++) {
            if (!rests_on_a_loan(s, j))
                continue;

            const double bar = DBL_EPSILON * objective_traffic(s);
            if (loan_moves_the_objective(s, j, bar)) {
                if (pass == 0)
                    priced++;
                continue;
            }
            bool off = false;
            const jaos_status st = retire_one_loan(s, j, &off);
            if (st != JAOS_OK)
                return st;
            if (off)
                retired++;
            else
                declined++;

            if (s->needs_refactor) {
                bool ok = false;
                const jaos_status rst = refresh(s, &ok, true);
                if (rst != JAOS_OK)
                    return rst;
                rebuilt = true;
                if (!ok)
                    return retirement_undone(s, retired, HUGE_VAL, HUGE_VAL);
            }
        }
        if (!rebuilt)
            break;
    }

    {
        bool ok = false;
        s->needs_refactor = true;
        const jaos_status st = refresh(s, &ok, true);
        if (st != JAOS_OK)
            return st;
        if (!ok)
            return retirement_undone(s, retired, HUGE_VAL, HUGE_VAL);
    }

    settle_shifts(s);

    const double dviol = settled_dual_violation(s);
    const double pviol = primal_worst_violation(s);
    if (dviol != 0.0 || pviol > s->primal_tol)
        return retirement_undone(s, retired, dviol, pviol);

    jm_log(s->m, JAOS_LOG_DETAIL,
           "%lld lent bounds retired, %lld declined by the pricing row, "
           "%lld left because moving them would move the objective; worst "
           "bound breach %.6g", (long long)retired, (long long)declined,
           (long long)priced, pviol);
    return JAOS_OK;
}

static double primal_phase1_costs(sx *s)
{

    const int64_t cleared = s->n_c1_at;
    for (int64_t k = 0; k < cleared; k++)
        s->c1[s->c1_at[k]] = 0.0;
    s->n_c1_at = 0;
#ifndef NDEBUG

    for (int64_t v = 0; v < s->nvar; v++)
        assert(s->c1[v] == 0.0);
#endif

    double total = 0.0;
    for (int64_t i = 0; i < s->nrow; i++) {
        const int64_t v = s->basis[i];
        const double lo = real_lower(s, v), up = real_upper(s, v);
        if (isfinite(lo) && s->xb[i] < lo - s->primal_tol) {
            s->c1[v] = -1.0;
            s->c1_at[s->n_c1_at++] = v;
            total += lo - s->xb[i];
        } else if (isfinite(up) && s->xb[i] > up + s->primal_tol) {
            s->c1[v] = 1.0;
            s->c1_at[s->n_c1_at++] = v;
            total += s->xb[i] - up;
        }
    }

    assert(s->n_c1_at <= s->nrow);

    jm_work_add(&s->work, (cleared + s->nrow) * JM_WORK_NONZERO);
    return total;
}

static void primal_phase1_duals(sx *s)
{

    assert(s->cost != s->c1);
    double *real_cost = s->cost;
    s->cost = s->c1;
    compute_duals(s, false);
    s->cost = real_cost;
}

static bool phase1_lands_low(const sx *s, int64_t i, double move)
{
    const int64_t v = s->basis[i];
    const double lo = real_lower(s, v), up = real_upper(s, v);
    if (isfinite(lo) && s->xb[i] < lo - s->primal_tol)
        return true;
    if (isfinite(up) && s->xb[i] > up + s->primal_tol)
        return false;
    return move < 0.0;
}

static int64_t primal_phase1_ratio(sx *s, int64_t q, bool bland, bool *below,
                                   double *step)
{
    s->ncwr = -1;
    var_column(s, q, s->col);
    jm_lu_ftran(&s->lu, s->col, &s->work);

    const double dir = s->d[q] < 0.0 ? 1.0 : -1.0;
    int64_t n = 0;
    double cmax = 0.0;

    for (int64_t i = 0; i < s->nrow; i++) {
        const double move = -dir * s->col[i];
        const double amove = fabs(move);
        if (amove > cmax)
            cmax = amove;
        if (!(amove >= PIVOT_MIN))
            continue;

        const int64_t v = s->basis[i];
        const double lo = real_lower(s, v), up = real_upper(s, v);
        const bool under = isfinite(lo) && s->xb[i] < lo - s->primal_tol;
        const bool over  = isfinite(up) && s->xb[i] > up + s->primal_tol;

        double limit;
        assert(phase1_lands_low(s, i, move) == (under || (!over && move < 0.0)));
        if (under) {
            if (move < 0.0)
                continue;
            limit = lo;
        } else if (over) {
            if (move > 0.0)
                continue;
            limit = up;
        } else {
            limit = move < 0.0 ? lo : up;
            if (!isfinite(limit))
                continue;
        }

        double dist = move > 0.0 ? limit - s->xb[i] : s->xb[i] - limit;
        if (dist < 0.0)
            dist = 0.0;
        s->prow[n] = i;
        s->pnum[n] = dist;
        s->pden[n] = amove;
        n++;
    }
    jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);

    n = primal_apply_floor(s, n, cmax);
    const int64_t k = primal_pick(s, n, bland);
    if (k < 0) {
        *step = HUGE_VAL;
        return -1;
    }
    const int64_t r = s->prow[k];
    *step = s->pnum[k] / s->pden[k];
    *below = phase1_lands_low(s, r, -dir * s->col[r]);
    if (*step == 0.0)
        snap_if_past(s, r, *below);
    return r;
}

static jaos_status run_primal_phase1(sx *s, jaos_solve_status *out,
                                     bool *feasible)
{
    *feasible = false;

    if (!s->resuming && (s->c1 == nullptr || s->c1_at == nullptr)) {
        free(s->c1);    s->c1 = nullptr;
        free(s->c1_at); s->c1_at = nullptr;
        s->c1 = jm_calloc_array(s->nvar, sizeof *s->c1);
        s->c1_at = jm_alloc_array(s->nrow, sizeof *s->c1_at);
        s->n_c1_at = 0;
        if (s->c1 == nullptr || s->c1_at == nullptr)
            return JAOS_ERR_OUT_OF_MEMORY;
    }

    const int64_t iter_cap = ITER_SANITY_FACTOR * (s->nrow + s->ncol + 1);
    if (s->resuming) {
        s->resuming = false;
    } else {
        s->p1_entered = s->iters;
        s->p1_best_total = HUGE_VAL;
        s->last_gain = s->iters;
        s->bland = false;
    }
    s->stage = STAGE_PRIMAL_PHASE1;

    for (;;) {

        if (s->m->cfg.work_limit > 0 && s->work.units >= s->m->cfg.work_limit) {
            *out = JAOS_SOLVE_WORK_LIMIT;
            return JAOS_OK;
        }
        if (out_of_time(s)) {
            *out = JAOS_SOLVE_TIME_LIMIT;
            return JAOS_OK;
        }

        if (s->iters > iter_cap) {
            jm_set_err(s->m, "internal iteration guard tripped after %lld "
                             "iterations in the primal phase 1 (%lld into the "
                             "solve, against a shared cap of %lld), the last "
                             "%lld without the total infeasibility improving; "
                             "this is a JAOS defect",
                       (long long)(s->iters - s->p1_entered),
                       (long long)s->iters, (long long)iter_cap,
                       (long long)(s->iters - s->last_gain));
            return JAOS_ERR_NUMERICAL;
        }

        if (s->needs_refactor) {
            bool ok = false;
            jaos_status st = refresh(s, &ok, false);
            if (st != JAOS_OK)
                return st;
            if (!ok) {

                *out = JAOS_SOLVE_NUMERICAL_ERROR;
                return JAOS_OK;
            }
        }
        if (s->devex_on && s->pse_on && s->devex_stale) {
            pse_refresh(s);
            if (s->devex_stale)
                return JAOS_ERR_OUT_OF_MEMORY;
        }

        double total;
        if (s->held_valid) {
            total = s->held_total;
            s->held_valid = false;
        } else {
            total = primal_phase1_costs(s);

            if (s->iters % LOG_EVERY == 0)
                jm_log(s->m, JAOS_LOG_PROGRESS,
                       "phase 1, iter %lld: infeasibility %.6g, work %lld",
                       (long long)s->iters, total, (long long)s->work.units);
            if (total == 0.0) {
                *feasible = true;
                jm_log(s->m, JAOS_LOG_DETAIL,
                       "phase 1 reached a feasible point in %lld iterations",
                       (long long)(s->iters - s->p1_entered));
                return JAOS_OK;
            }
            if (total < s->p1_best_total) {
                s->p1_best_total = total;
                s->infeas_best = total;
                s->last_gain = s->iters;
                s->bland = false;
            }
            if (s->m->cfg.progress_cb != nullptr &&
                s->iters % PROGRESS_EVERY == 0) {
                const jaos_progress p = {
                    .iterations = s->iters,
                    .work_units = s->work.units,
                    .primal_infeasibility = s->infeas_best,
                    .bound = jm_no_bound(s->m),
                };
                if (s->m->cfg.progress_cb(&p, s->m->cfg.progress_user) ==
                    JAOS_CALLBACK_STOP) {
                    s->held_valid = true;
                    s->held_total = total;
                    *out = JAOS_SOLVE_INTERRUPTED;
                    return JAOS_OK;
                }
            }
        }

        if (!isfinite(total) ||
            (total > s->p1_best_total &&
             total / s->p1_best_total > 1.0 + PHASE1_RISE_MAX)) {

            if (!verified_fresh(s)) {
                bool okv = false;
                const jaos_status stv = refresh(s, &okv, true);
                if (stv != JAOS_OK)
                    return stv;
                if (!okv) {
                    *out = JAOS_SOLVE_NUMERICAL_ERROR;
                    return JAOS_OK;
                }
                set_verified(s, true);
                continue;
            }
            jm_set_err(s->m,
                       "the primal phase 1's total infeasibility stands at "
                       "%.6g at iteration %lld, %.6g times its own best of "
                       "%.6g, on a freshly computed point; the basis it is "
                       "pivoting on is too ill-conditioned for another pivot "
                       "to repair the start",
                       total, (long long)s->iters, total / s->p1_best_total,
                       s->p1_best_total);
            *out = JAOS_SOLVE_NUMERICAL_ERROR;
            return JAOS_OK;
        }

        if (!s->bland &&
            s->iters - s->last_gain > STALL_FACTOR * (s->nrow + s->ncol + 1)) {
            s->bland = true;
            s->n_bland++;
            jm_log(s->m, JAOS_LOG_DETAIL,
                   "iter %lld: the primal phase 1 has not reduced its "
                   "infeasibility for %lld iterations, switching to Bland's "
                   "rule", (long long)s->iters,
                   (long long)(s->iters - s->last_gain));
        }

        primal_phase1_duals(s);

        int64_t q = -1;
        double best_score = 0.0;
        for (int64_t v = 0; v < s->nvar; v++) {
            if (s->status[v] == JM_BASIC || s->lo[v] == s->up[v])
                continue;
            double gain;
            switch (s->status[v]) {
            case JM_AT_LOWER: gain = -s->d[v]; break;
            case JM_AT_UPPER: gain =  s->d[v]; break;
            case JM_FREE:     gain = fabs(s->d[v]); break;
            default:          continue;
            }
            if (gain <= s->dual_tol)
                continue;

            if (s->bland) {
                if (q < 0)
                    q = v;
                continue;
            }
            const double score = s->devex_on ? gain * gain / s->devex[v]
                                             : gain;
            if (score > best_score) {
                best_score = score;
                q = v;
            }
        }
        jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);

        if (q < 0) {

            if (!verified_fresh(s)) {
                bool okv = false;
                const jaos_status stv = refresh(s, &okv, true);
                if (stv != JAOS_OK)
                    return stv;
                if (!okv) {

                    *out = JAOS_SOLVE_NUMERICAL_ERROR;
                    return JAOS_OK;
                }
                set_verified(s, true);
                continue;
            }
            jm_set_err(s->m,
                       "the primal phase 1 cannot reduce a total bound "
                       "violation of %.6g any further, on a freshly computed "
                       "point; reading that as an infeasible model needs the "
                       "proof D19 requires, and the columns may be held by "
                       "bounds dual phase 1 invented rather than by the "
                       "model", total);
            return JAOS_ERR_NUMERICAL;
        }

        bool below = false;
        double step = 0.0;
        int64_t r = primal_phase1_ratio(s, q, s->bland, &below, &step);

        {
            const double other = s->d[q] < 0.0 ? real_upper(s, q)
                                               : real_lower(s, q);
            if (isfinite(other)) {
                const double delta = other - nonbasic_value(s, q);
                if (fabs(delta) <= step) {
                    primal_bound_flip(s, q, delta);
                    set_verified(s, false);
                    s->iters++;
                    s->n_primal_iters++;
                    continue;
                }
            }
        }

        if (r < 0) {

            if (!verified_fresh(s)) {
                bool okv = false;
                const jaos_status stv = refresh(s, &okv, true);
                if (stv != JAOS_OK)
                    return stv;
                if (!okv) {

                    *out = JAOS_SOLVE_NUMERICAL_ERROR;
                    return JAOS_OK;
                }
                set_verified(s, true);
                continue;
            }
            jm_set_err(s->m,
                       "column %lld reduces the primal phase 1's objective "
                       "and no declared bound stops it, on a freshly computed "
                       "point, which cannot happen on an objective bounded "
                       "below by zero; this is a JAOS defect", (long long)q);
            return JAOS_ERR_NUMERICAL;
        }

        build_pricing_row(s, r);
        double min_alpha = 0.0;
        if (alpha_unusable(s, q, &min_alpha)) {
            if (s->lu.n_updates > 0) {
                s->needs_refactor = true;
                s->n_stability++;
                continue;
            }

            jm_set_err(s->m,
                       "column %lld prices at %.6g in row %lld of the primal "
                       "phase 1 on a freshly built factorization, against a "
                       "floor of %.6g; this is a JAOS defect",
                       (long long)q, s->alpha[q], (long long)r, min_alpha);
            return JAOS_ERR_NUMERICAL;
        }

        set_verified(s, false);
        bool took = false;

        jaos_status st = pivot(s, r, q, below, s->d[q] / s->alpha[q], &took);
        if (st != JAOS_OK)
            return st;
        if (!took)
            continue;

        s->iters++;
        s->n_primal_iters++;
    }
}

static jaos_status run_primal(sx *s, jaos_solve_status *out)
{
    const bool into_phase1 = s->resuming && s->stage == STAGE_PRIMAL_PHASE1;
    const bool into_phase2 = s->resuming && s->stage == STAGE_PRIMAL;
    bool ok = false;
    jaos_status st = JAOS_OK;
    if (!into_phase1 && !into_phase2) {
        s->dinfeas_best = HUGE_VAL;
        s->last_gain = s->iters;
        s->bland = false;

        s->infeas_best = HUGE_VAL;

        s->shift_pending = false;

        s->devex_on = !s->m->cfg.primal_dantzig;
        s->pse_on = s->devex_on && !s->m->cfg.primal_devex;
        if (s->pse_on)
            s->devex_stale = true;
        else if (s->devex_on)
            primal_weights_reset(s);

        st = refresh(s, &ok, false);
        if (st != JAOS_OK)
            return st;
        if (!ok) {
            *out = JAOS_SOLVE_NUMERICAL_ERROR;
            return JAOS_OK;
        }
    }

    if (into_phase1 ||
        (!into_phase2 && primal_worst_violation(s) > s->primal_tol)) {
        bool feasible = false;
        s->in_phase1 = true;
        st = run_primal_phase1(s, out, &feasible);
        s->in_phase1 = false;

        s->n_phase1_iters = s->iters - s->p1_entered;
        if (st != JAOS_OK)
            return st;
        if (!feasible)
            return JAOS_OK;

        s->needs_refactor = true;
        bool ok2 = false;
        st = refresh(s, &ok2, false);
        if (st != JAOS_OK)
            return st;
        if (!ok2) {
            *out = JAOS_SOLVE_NUMERICAL_ERROR;
            return JAOS_OK;
        }

        const double left = primal_worst_violation(s);
        if (left > s->primal_tol) {
            jm_set_err(s->m,
                       "the primal phase 1 returned with a declared bound "
                       "still violated by %.6g; this is a JAOS defect", left);
            return JAOS_ERR_NUMERICAL;
        }

        s->last_gain = s->iters;
        s->bland = false;
        s->dinfeas_best = HUGE_VAL;
        if (s->pse_on)
            s->devex_stale = true;
        else if (s->devex_on)
            primal_weights_reset(s);
    }

    if (into_phase2) {
        s->resuming = false;
    } else {
        s->infeas_best = 0.0;
        s->p2_entered = s->iters;
    }
    s->stage = STAGE_PRIMAL;

    const int64_t iter_cap = ITER_SANITY_FACTOR * (s->nrow + s->ncol + 1);

    for (;;) {
        if (s->m->cfg.work_limit > 0 && s->work.units >= s->m->cfg.work_limit) {
            *out = JAOS_SOLVE_WORK_LIMIT;
            return JAOS_OK;
        }
        if (out_of_time(s)) {
            *out = JAOS_SOLVE_TIME_LIMIT;
            return JAOS_OK;
        }
        if (s->m->cfg.progress_cb != nullptr &&
            s->iters % PROGRESS_EVERY == 0) {
            const jaos_progress p = {
                .iterations = s->iters,
                .work_units = s->work.units,
                .primal_infeasibility = s->infeas_best,
                .bound = jm_no_bound(s->m),
            };
            if (s->m->cfg.progress_cb(&p, s->m->cfg.progress_user) ==
                JAOS_CALLBACK_STOP) {
                *out = JAOS_SOLVE_INTERRUPTED;
                return JAOS_OK;
            }
        }
        if (s->iters > iter_cap) {
            jm_set_err(s->m, "internal iteration guard tripped after %lld "
                             "primal phase-2 iterations (%lld into the solve, "
                             "%lld of them phase 1, against a shared cap of "
                             "%lld), the last %lld without the total dual "
                             "infeasibility improving%s, %lld pivots declined "
                             "on factorization disagreement; this is a JAOS "
                             "defect",
                       (long long)(s->iters - s->p2_entered),
                       (long long)s->iters, (long long)s->p2_entered,
                       (long long)iter_cap,
                       (long long)(s->iters - s->last_gain),
                       s->bland ? ", under Bland's rule" : "",
                       (long long)s->n_stability);
            return JAOS_ERR_NUMERICAL;
        }

        if (s->needs_refactor) {
            st = refresh(s, &ok, false);
            if (st != JAOS_OK)
                return st;
            if (!ok) {
                *out = JAOS_SOLVE_NUMERICAL_ERROR;
                return JAOS_OK;
            }
        }
        if (s->devex_on && s->pse_on && s->devex_stale) {
            pse_refresh(s);
            if (s->devex_stale)
                return JAOS_ERR_OUT_OF_MEMORY;
        }

        double total = 0.0;
        int64_t q = primal_price(s, &total);
        if (s->finishing && s->bland) {
            *out = JAOS_SOLVE_NUMERICAL_ERROR;
            return JAOS_OK;
        }

        if (s->iters % LOG_EVERY == 0)
            jm_log(s->m, JAOS_LOG_PROGRESS,
                   "iter %lld: best dual infeasibility %.6g, work %lld",
                   (long long)s->iters, s->dinfeas_best,
                   (long long)s->work.units);

        if (q >= 0 && total < s->dinfeas_best) {
            s->dinfeas_best = total;
            s->last_gain = s->iters;
            s->bland = false;
        }

        if (q < 0) {

            if (!verified_fresh(s)) {
                st = refresh(s, &ok, true);
                if (st != JAOS_OK)
                    return st;
                if (!ok) {
                    *out = JAOS_SOLVE_NUMERICAL_ERROR;
                    return JAOS_OK;
                }
                set_verified(s, true);
                continue;
            }
            *out = JAOS_SOLVE_OPTIMAL;
            return JAOS_OK;
        }

        bool below = false;
        double step = 0.0;
        int64_t r = primal_ratio_test(s, q, primal_dir(s, q), s->bland, &below,
                                      &step);

        {
            const double other = s->d[q] < 0.0 ? real_upper(s, q)
                                               : real_lower(s, q);
            if (isfinite(other)) {
                const double delta = other - nonbasic_value(s, q);
                if (fabs(delta) <= step) {
                    primal_bound_flip(s, q, delta);

                    set_verified(s, false);
                    s->iters++;
                    s->n_primal_iters++;
                    continue;
                }
            }
        }

        if (r < 0) {

            if (!verified_fresh(s)) {
                st = refresh(s, &ok, true);
                if (st != JAOS_OK)
                    return st;
                if (!ok) {
                    *out = JAOS_SOLVE_NUMERICAL_ERROR;
                    return JAOS_OK;
                }
                set_verified(s, true);
                continue;
            }

            if (!shifts_outstanding(s)) {

                const double dir = s->d[q] < 0.0 ? 1.0 : -1.0;
                ray_basics(s, -dir);
                if (q < s->ncol)
                    s->uray[q] = dir;
                s->uray_ok = true;
                *out = JAOS_SOLVE_UNBOUNDED;
                return JAOS_OK;
            }
            jm_set_err(s->m,
                       "column %lld improves and no declared bound stops it, "
                       "on a freshly computed point, but a cost this solve "
                       "borrowed is still outstanding: the reduced cost that "
                       "says the column improves belongs to a shifted "
                       "objective, and a ray of that is not the ray D19 "
                       "requires of the model's own",
                       (long long)q);
            return JAOS_ERR_NUMERICAL;
        }

        build_pricing_row(s, r);
        double min_alpha = 0.0;
        if (alpha_unusable(s, q, &min_alpha)) {

            if (s->lu.n_updates > 0) {
                s->needs_refactor = true;
                s->n_stability++;
                continue;
            }
            jm_set_err(s->m,
                       "column %lld prices at %.6g in row %lld on a freshly "
                       "built factorization, against a floor of %.6g, which "
                       "no pivot can use; this is a JAOS defect",
                       (long long)q, s->alpha[q], (long long)r, min_alpha);
            return JAOS_ERR_NUMERICAL;
        }

        set_verified(s, false);
        bool took = false;
        st = pivot(s, r, q, below, s->d[q] / s->alpha[q], &took);
        if (st != JAOS_OK)
            return st;
        if (!took)
            continue;

        s->iters++;
        s->n_primal_iters++;
    }
}

static jaos_status run(sx *s, jaos_solve_status *out)
{
    bool ok = false;
    jaos_status st = JAOS_OK;
    if (s->resuming) {
        s->resuming = false;
    } else {
        s->devex_on = false;
        s->infeas_best = HUGE_VAL;
        s->last_gain = s->iters;
        s->bland = false;
        s->degen_run = 0;

        st = refresh(s, &ok, false);
        if (st != JAOS_OK)
            return st;
        if (!ok) {
            *out = JAOS_SOLVE_NUMERICAL_ERROR;
            return JAOS_OK;
        }
        if (s->m->cfg.node_devex && !s->dual_devex) {
            s->dual_devex = true;
            jm_log(s->m, JAOS_LOG_DETAIL,
                   "a node solve below the root: pricing by dual Devex");
        }
        if (s->dual_devex)
            dual_devex_reset(s);
    }
    s->stage = STAGE_DUAL;

    const int64_t iter_cap = ITER_SANITY_FACTOR * (s->nrow + s->ncol + 1);

    for (;;) {
        if (s->m->cfg.work_limit > 0 && s->work.units >= s->m->cfg.work_limit) {
            *out = JAOS_SOLVE_WORK_LIMIT;
            return JAOS_OK;
        }
        if (out_of_time(s)) {
            *out = JAOS_SOLVE_TIME_LIMIT;
            return JAOS_OK;
        }

        if (s->iters > iter_cap) {

            jm_set_err(s->m, "internal iteration guard tripped after %lld "
                             "iterations, the last %lld without the total "
                             "infeasibility improving%s, %lld pivots declined "
                             "on factorization disagreement; this is a JAOS "
                             "defect",
                       (long long)s->iters,
                       (long long)(s->iters - s->last_gain),
                       s->bland ? ", under Bland's rule" : "",
                       (long long)s->n_stability);
            return JAOS_ERR_NUMERICAL;
        }

        if (s->needs_refactor) {
            st = refresh(s, &ok, false);
            if (st != JAOS_OK)
                return st;
            if (!ok) {
                *out = JAOS_SOLVE_NUMERICAL_ERROR;
                return JAOS_OK;
            }
        }

        if (s->m->cfg.cut_resolve && !s->resolve_exact_done &&
            s->iters > DSE_RESOLVE_EXACT * (s->nrow + s->ncol + 1)) {
            s->resolve_exact_done = true;
            exact_weights(s);
            jm_log(s->m, JAOS_LOG_DETAIL,
                   "iter %lld: a re-solve after root cuts ran past its size "
                   "in iterations; weights replaced by exact ones",
                   (long long)s->iters);
        }
        if (s->dse_exact_pending) {
            exact_weights(s);
            s->dse_exact_pending = false;
            jm_log(s->m, JAOS_LOG_DETAIL,
                   "iter %lld: the starting weights drifted %lld times; "
                   "replaced by exact ones", (long long)s->iters,
                   (long long)s->n_guess_restart);
        }

        bool below = false;
        double violation = 0.0;
        int64_t r;
        if (s->held_valid) {
            r = s->held_row;
            below = s->held_below;
            violation = s->held_violation;
            s->held_valid = false;
        } else {
            r = price_row(s, &below, &violation);
            if (s->early_stalled) {
                jm_set_err(s->m, "no progress for %lld iterations after the "
                           "early cost perturbation at a plateau of the "
                           "model's size",
                           (long long)(s->iters - s->last_gain));
                return JAOS_ERR_NUMERICAL;
            }

            if (s->iters % LOG_EVERY == 0)
                jm_log(s->m, JAOS_LOG_PROGRESS,
                       "iter %lld: best infeasibility %.6g, work %lld",
                       (long long)s->iters, s->infeas_best,
                       (long long)s->work.units);
            if (s->m->cfg.progress_cb != nullptr &&
                s->iters % PROGRESS_EVERY == 0) {
                const jaos_progress p = {
                    .iterations = s->iters,
                    .work_units = s->work.units,
                    .primal_infeasibility = r < 0 ? 0.0 : s->infeas_best,
                    .bound = jm_no_bound(s->m),
                };
                if (s->m->cfg.progress_cb(&p, s->m->cfg.progress_user) ==
                    JAOS_CALLBACK_STOP) {
                    s->held_valid = true;
                    s->held_row = r;
                    s->held_below = below;
                    s->held_violation = violation;
                    *out = JAOS_SOLVE_INTERRUPTED;
                    return JAOS_OK;
                }
            }
        }
        if (r < 0) {

            if (!verified_fresh(s)) {
                st = refresh(s, &ok, true);
                if (st != JAOS_OK)
                    return st;
                if (!ok) {
                    *out = JAOS_SOLVE_NUMERICAL_ERROR;
                    return JAOS_OK;
                }
                set_verified(s, true);
                continue;
            }

            *out = JAOS_SOLVE_OPTIMAL;
            return JAOS_OK;
        }

        double theta_dual = 0.0;
        int64_t q = price_and_select(s, r, below, violation, &theta_dual);
        if (q < 0) {

            if (!verified_fresh(s)) {
                st = refresh(s, &ok, true);
                if (st != JAOS_OK)
                    return st;
                if (!ok) {
                    *out = JAOS_SOLVE_NUMERICAL_ERROR;
                    return JAOS_OK;
                }
                set_verified(s, true);
                continue;
            }

            if (!row_proves_infeasible(s, r, below, violation)) {
                s->unproven = true;
                jm_set_err(s->m, "no column can bring a row inside its bound, "
                                 "which it leaves by %.6g, but over the "
                                 "model's own bounds that is rounding and "
                                 "proves nothing", violation);
                *out = JAOS_SOLVE_NUMERICAL_ERROR;
                return JAOS_OK;
            }
            s->farkas_sign = below ? -1.0 : 1.0;
            s->farkas_basic = s->basis[r];
            *out = JAOS_SOLVE_INFEASIBLE;
            return JAOS_OK;
        }

        set_verified(s, false);
        bool took = false;
        const bool degenerate = fabs(s->d[q]) <= s->dual_tol;
        st = pivot(s, r, q, below, theta_dual, &took);
        if (st != JAOS_OK)
            return st;

        if (!took)
            continue;

        s->degen_run = degenerate ? s->degen_run + 1 : 0;
        s->iters++;
        if (s->cut_lag < INFINITY && !s->needs_refactor && past_cutoff(s)) {
            *out = JAOS_SOLVE_WORK_LIMIT;
            return JAOS_OK;
        }
    }
}

jaos_status jm_model_ensure_solution_arrays(jaos_model *m)
{
    if (m->sol_col != nullptr && m->sol_row != nullptr &&
        m->sol_dual != nullptr && m->sol_redcost != nullptr &&
        m->sol_col_status != nullptr && m->sol_row_status != nullptr &&
        m->sol_farkas != nullptr && m->sol_ray != nullptr)
        return JAOS_OK;

    free(m->sol_col);        m->sol_col = nullptr;
    free(m->sol_row);        m->sol_row = nullptr;
    free(m->sol_dual);       m->sol_dual = nullptr;
    free(m->sol_redcost);    m->sol_redcost = nullptr;
    free(m->sol_col_status); m->sol_col_status = nullptr;
    free(m->sol_row_status); m->sol_row_status = nullptr;
    free(m->sol_farkas);     m->sol_farkas = nullptr;
    free(m->sol_ray);        m->sol_ray = nullptr;

    m->sol_col     = jm_alloc_array(m->num_col, sizeof(double));
    m->sol_row     = jm_alloc_array(m->num_row, sizeof(double));
    m->sol_dual    = jm_alloc_array(m->num_row, sizeof(double));
    m->sol_redcost = jm_alloc_array(m->num_col, sizeof(double));
    m->sol_col_status = jm_alloc_array(m->num_col, sizeof(jaos_basis_status));
    m->sol_row_status = jm_alloc_array(m->num_row, sizeof(jaos_basis_status));
    m->sol_farkas  = jm_alloc_array(m->num_row, sizeof(double));
    m->sol_ray     = jm_alloc_array(m->num_col, sizeof(double));
    if (!m->sol_col || !m->sol_row || !m->sol_dual || !m->sol_redcost ||
        !m->sol_col_status || !m->sol_row_status || !m->sol_farkas ||
        !m->sol_ray) {
        free(m->sol_col);        m->sol_col = nullptr;
        free(m->sol_row);        m->sol_row = nullptr;
        free(m->sol_dual);       m->sol_dual = nullptr;
        free(m->sol_redcost);    m->sol_redcost = nullptr;
        free(m->sol_col_status); m->sol_col_status = nullptr;
        free(m->sol_row_status); m->sol_row_status = nullptr;
        free(m->sol_farkas);     m->sol_farkas = nullptr;
        free(m->sol_ray);        m->sol_ray = nullptr;
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    return JAOS_OK;
}

static double published(double v)
{
    return v == 0.0 ? 0.0 : v;
}

static jaos_basis_status published_status(jm_var_status st)
{
    switch (st) {
    case JM_BASIC:    return JAOS_BASIS_BASIC;
    case JM_AT_LOWER: return JAOS_BASIS_AT_LOWER;
    case JM_AT_UPPER: return JAOS_BASIS_AT_UPPER;
    case JM_FREE:     return JAOS_BASIS_FREE;
    }
    return JAOS_BASIS_BASIC;
}

static double row_residue_share(const sx *s, const double *r)
{
    const jaos_model *m = s->m;
    double *const size = s->resc;
    for (int64_t i = 0; i < s->nrow; i++)
        size[i] = 1.0;
    for (int64_t j = 0; j < s->ncol; j++) {
        const double xj = fabs(m->col_scale[j] * var_value(s, j));
        for (int64_t k = m->a_start[j]; xj != 0.0 && k < m->a_start[j + 1]; k++)
            size[m->a_index[k]] += fabs(m->a_value[k]) * xj;
    }
    double worst = 0.0;
    for (int64_t i = 0; i < s->nrow; i++)
        worst = fmax(worst, fabs(r[i]) / size[i]);
    return worst;
}

static double polish_unscaled(sx *s)
{
    const jaos_model *m = s->m;
    const double *rho = m->row_scale, *gamma = m->col_scale;
    double *r = s->raw, *comp = s->resc;
    s->raw_var = -1;

    for (int64_t round = 0; round < POLISH_ROUNDS; round++) {
        memset(comp, 0, (size_t)s->nrow * sizeof *comp);
        for (int64_t i = 0; i < s->nrow; i++)
            r[i] = -var_value(s, s->ncol + i) / rho[i];
        int64_t nz = 0;
        for (int64_t j = 0; j < s->ncol; j++) {
            const double xj = gamma[j] * var_value(s, j);
            if (xj == 0.0)
                continue;
            for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
                const int64_t i = m->a_index[k];
                const double t = m->a_value[k] * xj;
                const double a = r[i], u = a + t;
                comp[i] += (fabs(a) >= fabs(t)) ? ((a - u) + t)
                                                : ((t - u) + a);
                r[i] = u;
            }
            nz += m->a_start[j + 1] - m->a_start[j];
        }
        jm_work_add(&s->work, (nz + 2 * s->nrow) * JM_WORK_NONZERO);

        double worst = 0.0;
        for (int64_t i = 0; i < s->nrow; i++) {
            if (isfinite(comp[i]))
                r[i] += comp[i];
            if (fabs(r[i]) > worst)
                worst = fabs(r[i]);
        }
        if (!(worst > s->primal_tol))
            return 0.0;
        jm_log(m, JAOS_LOG_DETAIL,
               "the point leaves a row by %.6g in the model's units; "
               "polishing", worst);
        if (round + 1 == POLISH_ROUNDS) {
            const double share = row_residue_share(s, r);
            jm_work_add(&s->work, (m->num_nz + s->nrow) * JM_WORK_NONZERO);
            if (share > ROW_LEFT)
                return share;
        }
        for (int64_t i = 0; i < s->nrow; i++)
            r[i] *= rho[i];
        jm_lu_ftran(&s->lu, r, &s->work);
        for (int64_t i = 0; i < s->nrow; i++)
            s->xb[i] -= r[i];
        jm_work_add(&s->work, s->nrow * JM_WORK_NONZERO);
        s->pviol_ok = false;
    }
    return 0.0;
}

static jaos_status publish(sx *s, jaos_solve_status status, jm_presolve *p)
{
    jaos_model *m = s->m;
    const double sigma = (m->sense == JAOS_MAXIMIZE) ? -1.0 : 1.0;
    (void)p;

    m->solve_status = status;
    m->solve_iters = s->iters;

    jaos_status st = jm_model_ensure_solution_arrays(m);
    if (st != JAOS_OK)
        return st;

    if (status != JAOS_SOLVE_OPTIMAL) {

        m->objective = 0.0;
        memset(m->sol_col, 0, (size_t)m->num_col * sizeof(double));
        memset(m->sol_row, 0, (size_t)m->num_row * sizeof(double));
        memset(m->sol_dual, 0, (size_t)m->num_row * sizeof(double));
        memset(m->sol_redcost, 0, (size_t)m->num_col * sizeof(double));

        memset(m->sol_farkas, 0, (size_t)m->num_row * sizeof(double));
        if (status == JAOS_SOLVE_INFEASIBLE && s->farkas_sign != 0.0) {
            for (int64_t i = 0; i < m->num_row; i++) {

                const int64_t sl = m->num_col + i;
                if ((s->status[sl] == JM_BASIC ||
                     fabs(s->rho[i]) < PIVOT_MIN) && sl != s->farkas_basic) {
                    m->sol_farkas[i] = 0.0;
                    continue;
                }
                m->sol_farkas[i] = published(s->farkas_sign * s->rho[i] *
                                             m->row_scale[i]);
            }
            m->farkas_ok = true;
        }

        memset(m->sol_ray, 0, (size_t)m->num_col * sizeof(double));
        if (status == JAOS_SOLVE_UNBOUNDED && s->uray_ok) {
            for (int64_t j = 0; j < m->num_col; j++)
                m->sol_ray[j] = published(m->col_scale[j] * s->uray[j]);
            m->ray_ok = true;
        }

        if (status == JAOS_SOLVE_WORK_LIMIT ||
            status == JAOS_SOLVE_TIME_LIMIT ||
            status == JAOS_SOLVE_INTERRUPTED ||
            status == JAOS_SOLVE_INFEASIBLE ||
            status == JAOS_SOLVE_UNBOUNDED ||
            (status == JAOS_SOLVE_NUMERICAL_ERROR && p->aggregated &&
             m == &p->reduced)) {
            for (int64_t j = 0; j < m->num_col; j++)
                m->sol_col_status[j] = published_status(s->status[j]);
            for (int64_t i = 0; i < m->num_row; i++)
                m->sol_row_status[i] =
                    published_status(s->status[m->num_col + i]);
            (void)jm_model_remember_basis(m);
            m->sol_basis_ok = true;
        } else {
            memset(m->sol_col_status, 0,
                   (size_t)m->num_col * sizeof *m->sol_col_status);
            memset(m->sol_row_status, 0,
                   (size_t)m->num_row * sizeof *m->sol_row_status);
        }
        m->solve_work = s->work.units;

        m->solve_time = elapsed_seconds(s);
#if !defined(JAOS_NO_PRESOLVE)
        if (p->outcome == JM_PRESOLVE_REDUCED) {
            jaos_status pst = jm_postsolve_expand(p);
            if (pst != JAOS_OK)
                return pst;
        }
#endif
        return JAOS_OK;
    }

#ifndef NDEBUG

    for (int64_t v = 0; v < s->nvar; v++)
        assert(s->shift[v] == 0.0 && s->cost[v] == s->cost0[v]);
#endif

    const double *rho = m->row_scale, *gamma = m->col_scale;

    for (int64_t j = 0; j < m->num_col; j++)
        m->sol_col[j] = published(gamma[j] * var_value(s, j));
    for (int64_t i = 0; i < m->num_row; i++)
        m->sol_row[i] = published(var_value(s, m->num_col + i) / rho[i]);

    double *y = s->y;
    for (int64_t i = 0; i < s->nrow; i++)
        y[i] = s->cost[s->basis[i]];
    jm_lu_btran(&s->lu, y, &s->work);
    if (s->dual_devex || s->n_perturb > 0)
        refine_published_duals(s);
    for (int64_t i = 0; i < m->num_row; i++)
        m->sol_dual[i] = published(sigma * y[i] * rho[i]);
    for (int64_t j = 0; j < m->num_col; j++)
        m->sol_redcost[j] = published(sigma * s->d[j] / gamma[j]);

    for (int64_t j = 0; j < m->num_col; j++)
        m->sol_col_status[j] = published_status(s->status[j]);
    for (int64_t i = 0; i < m->num_row; i++)
        m->sol_row_status[i] = published_status(s->status[m->num_col + i]);

    for (int64_t j = 0; j < m->num_col; j++) {
        if (m->col_lower[j] != m->col_upper[j] ||
            m->sol_col_status[j] == JAOS_BASIS_BASIC)
            continue;
        const double dc = sigma * m->sol_redcost[j];
        if (dc < 0.0)
            m->sol_col_status[j] = JAOS_BASIS_AT_UPPER;
        else if (dc > 0.0)
            m->sol_col_status[j] = JAOS_BASIS_AT_LOWER;
    }

    jm_model_publish_objective(m);
    m->solve_work = s->work.units;
    m->solve_time = elapsed_seconds(s);

    (void)jm_model_remember_basis(m);
    m->sol_basis_ok = true;

#if !defined(JAOS_NO_PRESOLVE)

    if (p->outcome == JM_PRESOLVE_REDUCED) {
        jaos_status pst = jm_postsolve_expand(p);
        if (pst != JAOS_OK)
            return pst;
    }
#endif
    return JAOS_OK;
}

static jaos_status publish_inverted_box(jaos_model *m)
{
    jaos_status est = jm_model_ensure_solution_arrays(m);
    if (est != JAOS_OK)
        return est;
    m->solve_status = JAOS_SOLVE_INFEASIBLE;
    m->solve_work = 0;
    m->solve_time = 0.0;
    m->objective = 0.0;
    m->presolve_num_row = m->num_row;
    m->presolve_num_col = m->num_col;
    m->presolve_num_nz  = m->num_nz;
    memset(m->sol_col, 0, (size_t)m->num_col * sizeof(double));
    memset(m->sol_row, 0, (size_t)m->num_row * sizeof(double));
    memset(m->sol_dual, 0, (size_t)m->num_row * sizeof(double));
    memset(m->sol_redcost, 0, (size_t)m->num_col * sizeof(double));
    memset(m->sol_col_status, 0,
           (size_t)m->num_col * sizeof *m->sol_col_status);
    memset(m->sol_row_status, 0,
           (size_t)m->num_row * sizeof *m->sol_row_status);
    memset(m->sol_farkas, 0, (size_t)m->num_row * sizeof(double));
    memset(m->sol_ray, 0, (size_t)m->num_col * sizeof(double));
    return JAOS_OK;
}

static bool has_inverted_box(const jaos_model *m, bool *is_row, int64_t *at)
{
    for (int64_t j = 0; j < m->num_col; j++)
        if (jm_box_inverted(m->col_lower[j], m->col_upper[j])) {
            *is_row = false;
            *at = j;
            return true;
        }
    for (int64_t i = 0; i < m->num_row; i++)
        if (jm_box_inverted(m->row_lower[i], m->row_upper[i])) {
            *is_row = true;
            *at = i;
            return true;
        }
    return false;
}

static jaos_status qp_ray_probe(jaos_model *m, bool *found, int64_t *work)
{
    *found = false;
    *work = 0;
    const int64_t nc = m->num_col, nr = m->num_row;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    const bool pairs = m->q_start != nullptr && m->q_nz > 0;
    jaos_model *r = nullptr;
    double *cost = nullptr, *lo = nullptr, *hi = nullptr, *rl = nullptr,
           *ru = nullptr, *rv = nullptr, *d = nullptr;
    int64_t *rmap = nullptr, *qmap = nullptr, *rs = nullptr, *ri = nullptr,
            *fill = nullptr;
    jaos_status st = jaos_model_new(&r);
    if (st != JAOS_OK)
        return st;
    st = JAOS_ERR_OUT_OF_MEMORY;
    cost = jm_alloc_array(nc, sizeof *cost);
    lo = jm_alloc_array(nc, sizeof *lo);
    hi = jm_alloc_array(nc, sizeof *hi);
    d = jm_alloc_array(nc, sizeof *d);
    rmap = jm_alloc_array(nr, sizeof *rmap);
    qmap = jm_alloc_array(nc, sizeof *qmap);
    if (!cost || !lo || !hi || !d || !rmap || !qmap)
        goto out;
    for (int64_t j = 0; j < nc; j++) {
        cost[j] = sigma * m->col_cost[j];
        lo[j] = isfinite(m->col_lower[j]) ? 0.0 : -1.0;
        hi[j] = isfinite(m->col_upper[j]) ? 0.0 : 1.0;
        qmap[j] = -1;
    }
    int64_t nrow2 = 0;
    for (int64_t i = 0; i < nr; i++)
        rmap[i] = (isfinite(m->row_lower[i]) || isfinite(m->row_upper[i]))
                      ? nrow2++ : -1;
    for (int64_t j = 0; j < nc; j++) {
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0)
            qmap[j] = 0;
        if (pairs)
            for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++)
                qmap[j] = qmap[m->q_index[p]] = 0;
    }
    for (int64_t j = 0; j < nc; j++)
        if (qmap[j] == 0)
            qmap[j] = nrow2++;
    rl = jm_alloc_array(nrow2, sizeof *rl);
    ru = jm_alloc_array(nrow2, sizeof *ru);
    rs = jm_calloc_array(nrow2 + 1, sizeof *rs);
    fill = jm_alloc_array(nrow2, sizeof *fill);
    if (!rl || !ru || !rs || !fill)
        goto out;
    for (int64_t i = 0; i < nr; i++) {
        if (rmap[i] < 0)
            continue;
        rl[rmap[i]] = isfinite(m->row_lower[i]) ? 0.0 : -INFINITY;
        ru[rmap[i]] = isfinite(m->row_upper[i]) ? 0.0 : INFINITY;
    }
    for (int64_t j = 0; j < nc; j++)
        if (qmap[j] >= 0)
            rl[qmap[j]] = ru[qmap[j]] = 0.0;
    for (int64_t j = 0; j < nc; j++) {
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            if (rmap[m->a_index[p]] >= 0)
                rs[rmap[m->a_index[p]] + 1]++;
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0)
            rs[qmap[j] + 1]++;
        if (pairs)
            for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
                rs[qmap[j] + 1]++;
                rs[qmap[m->q_index[p]] + 1]++;
            }
    }
    for (int64_t k = 0; k < nrow2; k++)
        rs[k + 1] += rs[k];
    const int64_t nz = rs[nrow2];
    ri = jm_alloc_array(nz, sizeof *ri);
    rv = jm_alloc_array(nz, sizeof *rv);
    if (!ri || !rv)
        goto out;
    memcpy(fill, rs, (size_t)nrow2 * sizeof *fill);
    for (int64_t j = 0; j < nc; j++) {
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            const int64_t k = rmap[m->a_index[p]];
            if (k < 0)
                continue;
            ri[fill[k]] = j;
            rv[fill[k]++] = m->a_value[p];
        }
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0) {
            ri[fill[qmap[j]]] = j;
            rv[fill[qmap[j]]++] = m->col_quad[j];
        }
        if (pairs)
            for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
                const int64_t i = m->q_index[p];
                ri[fill[qmap[j]]] = i;
                rv[fill[qmap[j]]++] = m->q_value[p];
                ri[fill[qmap[i]]] = j;
                rv[fill[qmap[i]]++] = m->q_value[p];
            }
    }
    st = jaos_load_lp(r, nc, 0, JAOS_MINIMIZE, 0.0, cost, lo, hi, nullptr,
                      nullptr, 0, nullptr, nullptr, nullptr);
    if (st == JAOS_OK && nrow2 > 0)
        st = jaos_add_rows(r, nrow2, rl, ru, nz, rs, ri, rv);
    if (st == JAOS_OK)
        st = jaos_solve(r);
    *work = r->solve_work;
    if (st != JAOS_OK || jaos_status_of(r) != JAOS_SOLVE_OPTIMAL)
        goto out;
    st = jaos_solution(r, d, nullptr, nullptr, nullptr);
    if (st != JAOS_OK)
        goto out;
    jaos_ray_report rep = {0};
    st = jaos_check_ray(m, d, PROBE_CERT_TOL, &rep);
    if (st != JAOS_OK)
        goto out;
    if (rep.certified) {
        for (int64_t j = 0; j < nc; j++)
            m->sol_ray[j] = published(d[j]);
        m->ray_ok = true;
        *found = true;
    }
out:
    jaos_model_free(r);
    free(cost); free(lo); free(hi); free(d); free(rmap); free(qmap);
    free(rl); free(ru); free(rs); free(ri); free(rv); free(fill);
    return st;
}

static jaos_status restart_without_early_perturb(sx *s, jaos_model *m,
                                                 jaos_model *target)
{
    jm_log(m, JAOS_LOG_SUMMARY,
           "%s; restarting from the same start without it after %lld "
           "iterations", target->err, (long long)s->iters);
    const jm_work carried = s->work;
    const double t0 = s->started;
    sx_free(s);
    const jaos_status st = sx_init(s, target);
    if (st != JAOS_OK)
        return st;
    s->work = carried;
    s->started = t0;
    target->err[0] = '\0';
    m->err[0] = '\0';
    return JAOS_OK;
}

static jaos_status dual_simplex_once(jaos_model *m, bool *aggregated,
                                     bool *by_presolve, int64_t *units,
                                     int64_t *iters)
{
    const double entered = jm_monotonic_seconds();
    *aggregated = false;
    *by_presolve = false;
    *units = 0;
    *iters = 0;
    m->cutoff_hit = false;
    m->stop_duals_ok = false;
    jm_presolve p;
    jm_presolve_init(&p);
    p.orig = m;
    p.started = entered;
    p.deadline = jm_deadline(entered, m->cfg.time_limit);

    sx s;
    jaos_status st = JAOS_OK;
    jaos_model *target = m;
    jm_work pre_work = {0};
    int64_t barrier_iters = 0;
    bool quad_probe = false;
    bool allow_warm = true;
    bool allow_loan_free = true;
    bool allow_early_perturb = true;
    bool warm = false;
    bool resumed = false;
    bool at_settle = false;

    if (m->parked != nullptr) {
        jm_parked *pk = m->parked;
        if (park_fits(m, pk)) {
            m->parked = nullptr;
            s = pk->s;
            p = pk->p;
            p.orig = m;
            target = pk->reduced ? &p.reduced : m;
            if (pk->reduced)
                p.reduced.cfg = m->cfg;
            s.m = target;
            allow_warm = pk->allow_warm;
            allow_loan_free = pk->allow_loan_free;
            allow_early_perturb = pk->allow_early_perturb;
            warm = pk->warm;
            quad_probe = pk->quad_probe;
            barrier_iters = pk->barrier_iters;
            s.started = jm_monotonic_seconds() - pk->elapsed;
            at_settle = s.stage == STAGE_REENTER;
            s.resuming = true;
            resumed = true;
            free(pk);
            m->farkas_ok = false;
            m->ray_ok = false;
            m->sol_basis_ok = false;
            jm_log(m, JAOS_LOG_SUMMARY,
                   "resuming the %s simplex after %lld iterations and %lld "
                   "work units, from the state it stopped in",
                   s.primal_run ? "primal" : "dual", (long long)s.iters,
                   (long long)s.work.units);
        } else {
            jm_model_drop_parked(m);
        }
    }

    if (!resumed) {
        m->solve_iters = 0;
        m->solve_primal_iters = 0;
        m->solve_phase1_iters = 0;
        m->solve_barrier_iters = 0;

        m->farkas_ok = false;
        m->ray_ok = false;

        m->sol_basis_ok = false;

        {
            bool is_row = false;
            int64_t at = -1;
            if (has_inverted_box(m, &is_row, &at)) {
                jm_log(m, JAOS_LOG_SUMMARY,
                       "%s %lld has its lower bound %.17g above its upper %.17g: "
                       "infeasible, no simplex run",
                       is_row ? "row" : "column", (long long)at,
                       is_row ? m->row_lower[at] : m->col_lower[at],
                       is_row ? m->row_upper[at] : m->col_upper[at]);
                jm_presolve_free(&p);
                return publish_inverted_box(m);
            }
        }

    #if !defined(JAOS_NO_PRESOLVE)

        const bool quadratic = jm_model_has_quadratic(m);
        const bool node_skip = m->cfg.node_solve && m->cfg.node_no_presolve &&
                               m->start_col_status != nullptr &&
                               m->start_row_status != nullptr;
        const bool off = m->cfg.no_presolve || m->cfg.presolve_off;
        jaos_status pst = quadratic || node_skip || off
                              ? JAOS_OK
                              : jm_presolve_run(m, &p, &pre_work);
        if (pst != JAOS_OK) {
            jm_presolve_free(&p);
            return pst;
        }
        if ((node_skip || off) && !quadratic)
            p.outcome = JM_PRESOLVE_NONE;
        if (quadratic) {
            p.outcome = JM_PRESOLVE_NONE;
            jm_log(m, JAOS_LOG_SUMMARY,
                   "presolve: skipped, the objective has a quadratic term");
        }
        if ((p.outcome == JM_PRESOLVE_REDUCED ||
             (p.outcome == JM_PRESOLVE_NONE && !quadratic)) &&
            !m->cfg.node_solve && !m->cfg.no_aggregate &&
            !m->cfg.presolve_off &&
            !jm_model_has_integer(m) && !jm_model_has_conic(m) &&
            m->rq_nz == 0) {
            pst = jm_aggregate(&p,
                               p.outcome == JM_PRESOLVE_REDUCED ? &p.reduced : m,
                               &pre_work);
            if (pst != JAOS_OK) {
                jm_presolve_free(&p);
                return pst;
            }
            *aggregated = p.counts.aggregated_col > 0;
        }

        m->presolve_counts = p.counts;

        if (p.outcome == JM_PRESOLVE_NONE) {
            if (!quadratic)
                jm_log(m, JAOS_LOG_SUMMARY, "presolve: nothing fired");
        } else if (p.outcome == JM_PRESOLVE_INFEASIBLE ||
                  p.outcome == JM_PRESOLVE_UNBOUNDED) {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "presolve: %s, no simplex run; "
                   "empty_row=%lld empty_col=%lld singleton_row=%lld "
                   "singleton_col=%lld free_col_singleton=%lld rounds=%lld",
                   p.outcome == JM_PRESOLVE_INFEASIBLE ? "infeasible"
                                                        : "unbounded",
                   (long long)p.counts.empty_row, (long long)p.counts.empty_col,
                   (long long)p.counts.singleton_row,
                   (long long)p.counts.singleton_col,
                   (long long)p.counts.free_col_singleton,
                   (long long)p.counts.rounds);
        } else {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "presolve: %lld rows, %lld columns, %lld nonzeros -> "
                   "%lld rows, %lld columns, %lld nonzeros; "
                   "fixed_col=%lld empty_row=%lld empty_col=%lld "
                   "singleton_row=%lld singleton_col=%lld "
                   "free_col_singleton=%lld forcing_row=%lld "
                   "redundant_row=%lld implied_free_col=%lld "
                   "tightened_bound=%lld duplicate_col=%lld "
                   "dominated_col=%lld aggregated_col=%lld rounds=%lld",
                   (long long)m->num_row, (long long)m->num_col,
                   (long long)m->num_nz, (long long)p.reduced.num_row,
                   (long long)p.reduced.num_col, (long long)p.reduced.num_nz,
                   (long long)p.counts.fixed_col, (long long)p.counts.empty_row,
                   (long long)p.counts.empty_col,
                   (long long)p.counts.singleton_row,
                   (long long)p.counts.singleton_col,
                   (long long)p.counts.free_col_singleton,
                   (long long)p.counts.forcing_row,
                   (long long)p.counts.redundant_row,
                   (long long)p.counts.implied_free_col,
                   (long long)p.counts.tightened_bound,
                   (long long)p.counts.duplicate_col,
                   (long long)p.counts.dominated_col,
                   (long long)p.counts.aggregated_col,
                   (long long)p.counts.rounds);
        }
    #endif

        if (p.outcome == JM_PRESOLVE_SOLVED) {

            m->presolve_num_row = p.reduced.num_row;
            m->presolve_num_col = p.reduced.num_col;
            m->presolve_num_nz  = p.reduced.num_nz;
            jaos_status st = jm_postsolve_solved(&p);
            jm_presolve_free(&p);
            return st;
        }

        if (p.outcome == JM_PRESOLVE_INFEASIBLE ||
            p.outcome == JM_PRESOLVE_UNBOUNDED) {

            m->presolve_num_row = p.reduced.num_row;
            m->presolve_num_col = p.reduced.num_col;
            m->presolve_num_nz  = p.reduced.num_nz;
            const jaos_solve_status status = (p.outcome == JM_PRESOLVE_INFEASIBLE)
                ? JAOS_SOLVE_INFEASIBLE : JAOS_SOLVE_UNBOUNDED;
            jaos_status st = jm_postsolve_infeasible_or_unbounded(&p, status);
            jm_presolve_free(&p);
            *by_presolve = true;
            return st;
        }

        target = (p.outcome == JM_PRESOLVE_REDUCED) ? &p.reduced : m;
        m->presolve_num_row = target->num_row;
        m->presolve_num_col = target->num_col;
        m->presolve_num_nz  = target->num_nz;

        if (jm_model_has_quadratic(m) ||
            ((m->cfg.barrier || m->cfg.pdlp) && !m->cfg.node_solve)) {
            bool crossover = false, handoff = false;
            jaos_status bst = m->cfg.pdlp
                ? jm_pdlp(m, target, &p, &pre_work, &crossover, &handoff,
                          &barrier_iters)
                : jm_barrier(m, target, &p, &pre_work, &crossover, &handoff,
                             &barrier_iters);
            m->solve_barrier_iters = barrier_iters;
            if (bst != JAOS_OK || (!crossover && !handoff)) {
                jm_presolve_free(&p);
                return bst;
            }
            quad_probe = handoff && jm_model_has_quadratic(m);
        }

        st = sx_init(&s, target);
        if (st != JAOS_OK) {
            jm_presolve_free(&p);
            return st;
        }
        if (m->lu_spare != nullptr) {
            jm_lu_unstash(&s.lu, m->lu_spare);
            m->lu_spare = nullptr;
        }
        if (quad_probe) {
            memset(s.cost, 0, (size_t)s.nvar * sizeof *s.cost);
            memcpy(s.cost0, s.cost, (size_t)s.nvar * sizeof *s.cost0);
        }
        if (target->crossover_pushed) {
            s.primal_run = true;
            target->crossover_pushed = false;
        }

        s.work = pre_work;
        s.started = entered;

        jm_log(m, JAOS_LOG_SUMMARY,
               "%s simplex: %lld rows, %lld columns, %lld nonzeros, "
               "primal tol %.3g, dual tol %.3g",
               s.primal_run ? "primal" : "dual",
               (long long)m->num_row, (long long)m->num_col,
               (long long)m->num_nz, s.primal_tol, s.dual_tol);
    }

    jaos_solve_status outcome = JAOS_SOLVE_NOT_RUN;
    bool finish_primal = false;
    int64_t primal_tries = 0;
    for (;;) {
        if (resumed) {
            resumed = false;
        } else if (finish_primal) {
            finish_primal = false;
        } else {
            s.early_perturb_off = !allow_early_perturb;
            warm = allow_warm && build_warm_basis(&s);
            if (!warm)
                build_initial_basis(&s);
            s.cold = !warm;
            s.walk_from = s.work.units;
            jm_log(m, JAOS_LOG_DETAIL, "starting from %s",
                   warm ? "the basis on the model" : "the slack basis");
        }

        bool settle_resume = false;
        if (at_settle) {
            at_settle = false;
            settle_resume = true;
            st = JAOS_OK;
            outcome = JAOS_SOLVE_OPTIMAL;
        } else {
            const double tsg = target->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
            s.cut_lag = !s.primal_run && m->cfg.node_cutoff_set
                ? m->cfg.node_cutoff - tsg * target->obj_offset : INFINITY;
            s.cut_hit = false;
            st = s.primal_run ? run_primal(&s, &outcome)
                              : run(&s, &outcome);
        }

        if (s.finishing &&
            (st == JAOS_ERR_NUMERICAL ||
             (st == JAOS_OK && outcome == JAOS_SOLVE_NUMERICAL_ERROR))) {
            if (primal_tries > 0)
                jm_set_err(m, "the settled point leaves the model by %.6g, and "
                              "the primal simplex from there stopped after "
                              "%lld iterations; publishing that as OPTIMAL "
                              "would certify a point outside the model",
                           s.finish_breach, (long long)s.n_primal_iters);
            else
                jm_set_err(m, "the settled point is not dual feasible: a "
                              "reduced cost breaches its bound by %.6g after "
                              "settling, from a cold start, and the primal "
                              "simplex from there stopped after %lld "
                              "iterations; publishing that as OPTIMAL would "
                              "certify a point the reduced costs do not "
                              "support",
                           s.finish_breach, (long long)s.n_primal_iters);
            st = JAOS_OK;
            outcome = JAOS_SOLVE_NUMERICAL_ERROR;
            break;
        }

        if (st == JAOS_ERR_NUMERICAL && s.early_stalled) {
            st = restart_without_early_perturb(&s, m, target);
            if (st != JAOS_OK) {
                jm_presolve_free(&p);
                return st;
            }
            allow_early_perturb = false;
            continue;
        }

        if (st == JAOS_OK && outcome == JAOS_SOLVE_NUMERICAL_ERROR &&
            s.unproven && allow_loan_free) {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "%s; restarting cold on the primal with no bound lent",
                   target->err);
            const jm_work carried = s.work;
            const double t0 = s.started;
            const int64_t done_iters = s.iters;
            sx_free(&s);
            st = sx_init(&s, target);
            if (st != JAOS_OK) {
                jm_presolve_free(&p);
                return st;
            }
            s.work = carried;
            s.started = t0;
            s.iters = done_iters;
            s.primal_run = true;
            s.no_loans = true;
            target->err[0] = '\0';
            m->err[0] = '\0';
            allow_warm = false;
            allow_loan_free = false;
            continue;
        }

        if (st == JAOS_ERR_NUMERICAL && warm) {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "the supplied basis reached no answer (%s); restarting "
                   "cold from the slack basis after %lld iterations, %lld "
                   "refactorizations, %lld stalls, %lld stability rebuilds",
                   target->err, (long long)s.iters, (long long)s.n_refactor,
                   (long long)s.n_bland, (long long)s.n_stability);
            const jm_work carried = s.work;
            const double t0 = s.started;
            sx_free(&s);
            st = sx_init(&s, target);
            if (st != JAOS_OK) {
                jm_presolve_free(&p);
                return st;
            }
            s.work = carried;
            s.started = t0;
            target->err[0] = '\0';
            allow_warm = false;
            continue;
        }
        if (st == JAOS_ERR_NUMERICAL && s.primal_run && m->cfg.force_primal &&
            !m->cfg.concurrent_arm) {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "the primal simplex reached no answer (%s); the dual "
                   "simplex decides the model from the slack basis after "
                   "%lld iterations", target->err, (long long)s.iters);
            const jm_work carried = s.work;
            const double t0 = s.started;
            const int64_t done_iters = s.iters;
            const int64_t done_primal = s.n_primal_iters;
            const int64_t done_phase1 = s.n_phase1_iters;
            sx_free(&s);
            st = sx_init(&s, target);
            if (st != JAOS_OK) {
                jm_presolve_free(&p);
                return st;
            }
            s.work = carried;
            s.started = t0;
            s.iters = done_iters;
            s.n_primal_iters = done_primal;
            s.n_phase1_iters = done_phase1;
            s.primal_run = false;
            target->err[0] = '\0';
            m->err[0] = '\0';
            allow_warm = false;
            continue;
        }
        if (st != JAOS_OK || outcome != JAOS_SOLVE_OPTIMAL)
            break;

        if (!settle_resume)
            settle_shifts(&s);
        jaos_solve_status stopped = JAOS_SOLVE_NOT_RUN;
        st = reenter_after_settling(&s, &stopped, settle_resume);
        if (st == JAOS_ERR_NUMERICAL && s.early_stalled) {
            st = restart_without_early_perturb(&s, m, target);
            if (st != JAOS_OK) {
                jm_presolve_free(&p);
                return st;
            }
            allow_early_perturb = false;
            continue;
        }
        if (st != JAOS_OK)
            break;
        if (stopped != JAOS_SOLVE_NOT_RUN) {

            outcome = stopped;
            break;
        }

        settle_shifts(&s);
        const double breach = settled_dual_violation(&s);
        if (breach != 0.0) {
            if (warm) {
                jm_log(m, JAOS_LOG_SUMMARY,
                       "the settled point from the supplied basis is not "
                       "dual feasible; restarting cold from the slack "
                       "basis after %lld iterations, %lld refactorizations, "
                       "%lld weight restarts, %lld stalls, %lld stability "
                       "rebuilds",
                       (long long)s.iters, (long long)s.n_refactor,
                       (long long)s.n_weight_restart, (long long)s.n_bland,
                       (long long)s.n_stability);
                const jm_work carried = s.work;
                const double t0 = s.started;
                sx_free(&s);
                st = sx_init(&s, target);
                if (st != JAOS_OK) {
                    jm_presolve_free(&p);
                    return st;
                }
                s.work = carried;
                s.started = t0;

                target->err[0] = '\0';
                allow_warm = false;
                continue;
            }
            const double rel = settled_violation_by_terms(&s);
            if (rel > s.dual_tol && !s.primal_run) {
                jm_log(m, JAOS_LOG_SUMMARY,
                       "a reduced cost breaches its bound by %.6g after "
                       "settling, %.3g of its terms; the primal simplex "
                       "goes on from the settled basis after %lld "
                       "iterations", breach, rel, (long long)s.iters);
                s.primal_run = true;
                s.finishing = true;
                s.finish_breach = breach;
                finish_primal = true;
                continue;
            }
            if (rel > s.dual_tol) {
                jm_set_err(m, "the settled point is not dual feasible: a "
                              "reduced cost breaches its bound by %.6g after "
                              "settling, from a %s start; publishing that as "
                              "OPTIMAL would certify a point the reduced "
                              "costs do not support", breach,
                           warm ? "warm" : "cold");
                outcome = JAOS_SOLVE_NUMERICAL_ERROR;
                break;
            }
            jm_log(m, JAOS_LOG_SUMMARY,
                   "a reduced cost breaches its bound by %.6g after "
                   "settling, within %.3g of its terms; the point stands",
                   breach, s.dual_tol);
        }
        outcome = classify_optimum(&s);

        if (outcome == JAOS_SOLVE_NUMERICAL_ERROR && allow_loan_free) {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "neither test decides the bound dual phase 1 lent (%s); "
                   "restarting cold on the primal with nothing lent, where "
                   "a column with no bound of its own is nonbasic free and "
                   "the pricing moves it either way",
                   target->err);
            const jm_work carried = s.work;
            const double t0 = s.started;
            sx_free(&s);
            st = sx_init(&s, target);
            if (st != JAOS_OK) {
                jm_presolve_free(&p);
                return st;
            }
            s.work = carried;
            s.started = t0;
            s.primal_run = true;
            s.no_loans = true;

            target->err[0] = '\0';
            m->err[0] = '\0';
            allow_warm = false;
            allow_loan_free = false;
            continue;
        }

        if (outcome == JAOS_SOLVE_OPTIMAL)
            st = retire_lent_bounds(&s);
        if (st != JAOS_OK || outcome != JAOS_SOLVE_OPTIMAL)
            break;
        double off = primal_worst_violation(&s), row = 0.0;
        if (off <= PRIMAL_LEFT) {
            row = polish_unscaled(&s);
            off = primal_worst_violation(&s);
        }
        if (row == 0.0 && off <= PRIMAL_LEFT)
            break;
        off = fmax(off, row);
        jm_log(m, JAOS_LOG_SUMMARY,
               "the settled point leaves %s by %.6g after %lld iterations; "
               "the primal simplex goes on from it",
               row > 0.0 ? "a row" : "a bound", off, (long long)s.iters);
        if (primal_tries == PRIMAL_TRIES) {
            jm_set_err(m, "the settled point leaves the model by %.6g after %lld "
                          "runs of the primal simplex; publishing that as "
                          "OPTIMAL would certify a point outside the model",
                       off, (long long)primal_tries);
            outcome = JAOS_SOLVE_NUMERICAL_ERROR;
            break;
        }
        primal_tries++;
        s.strict = true;
        s.primal_run = true;
        s.finishing = true;
        s.finish_breach = off;
        s.needs_refactor = true;
        finish_primal = true;
    }

    bool qp_ray = false;
    if (quad_probe) {
        if (st == JAOS_OK && outcome == JAOS_SOLVE_INFEASIBLE) {
            m->err[0] = '\0';
            target->err[0] = '\0';
        } else {
            qp_ray = st == JAOS_OK && outcome == JAOS_SOLVE_OPTIMAL;
            outcome = JAOS_SOLVE_NUMERICAL_ERROR;
            st = JAOS_OK;
        }
    }

    if (target != m && target->err[0] != '\0' &&
        (st != JAOS_OK || outcome == JAOS_SOLVE_NUMERICAL_ERROR))
        memcpy(m->err, target->err, sizeof m->err);

    m->stop_bound_ok = false;
    m->cutoff_hit = false;
    if (st == JAOS_OK && s.cut_hit && outcome == JAOS_SOLVE_WORK_LIMIT) {
        const double sgn = target->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
        m->stop_bound = sgn * s.cut_bound + target->obj_offset;
        m->stop_bound_ok = true;
        m->cutoff_hit = true;
    } else if (st == JAOS_OK && m->cfg.node_probe && !s.primal_run &&
        (outcome == JAOS_SOLVE_WORK_LIMIT ||
         outcome == JAOS_SOLVE_TIME_LIMIT ||
         outcome == JAOS_SOLVE_INTERRUPTED)) {
        double lag = 0.0;
        if (stop_bound(&s, &lag)) {
            const double sgn = target->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
            m->stop_bound = sgn * lag + target->obj_offset;
            m->stop_bound_ok = true;
        }
    }
    if (st == JAOS_OK)
        st = publish(&s, outcome, &p);
    m->stop_duals_ok = false;
    if (st == JAOS_OK && m->cutoff_hit && m->cfg.node_stop_duals &&
        m->sol_dual != nullptr && (target == m || p.orig_row != nullptr)) {
        double lag = 0.0;
        if (stop_bound_in(&s, s.tau, &lag)) {
            const double sgn = target->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
            memset(m->sol_dual, 0, (size_t)m->num_row * sizeof *m->sol_dual);
            bool ok = true;
            for (int64_t ri = 0; ri < target->num_row && ok; ri++) {
                const int64_t i = target == m ? ri : p.orig_row[ri];
                ok = i >= 0 && i < m->num_row;
                if (ok)
                    m->sol_dual[i] = s.status[target->num_col + ri] == JM_BASIC
                        ? 0.0 : sgn * s.tau[ri] * target->row_scale[ri];
            }
            m->stop_duals_ok = ok;
        }
        m->solve_work += (target->num_nz + s.nvar + m->num_row) *
                         JM_WORK_NONZERO;
    }
    if (st == JAOS_OK && quad_probe && outcome == JAOS_SOLVE_INFEASIBLE) {
        jaos_certificate_report rep = {0};
        const bool certified =
            m->farkas_ok &&
            jaos_check_certificate(m, m->sol_farkas, PROBE_CERT_TOL, &rep) ==
                JAOS_OK &&
            rep.certified;
        if (!certified) {
            outcome = JAOS_SOLVE_NUMERICAL_ERROR;
            m->solve_status = outcome;
            m->farkas_ok = false;
            jm_set_err(m, "the dual simplex called the rows and bounds "
                          "infeasible but its ray does not certify it, so "
                          "the quadratic model has no answer");
        } else {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "the rows and bounds are infeasible, with a certified "
                   "ray, so the quadratic model is infeasible");
        }
    }
    if (st == JAOS_OK && qp_ray) {
        bool found = false;
        int64_t ray_work = 0;
        st = qp_ray_probe(m, &found, &ray_work);
        m->solve_work += ray_work;
        if (st == JAOS_OK && found) {
            outcome = JAOS_SOLVE_UNBOUNDED;
            m->solve_status = outcome;
            m->err[0] = '\0';
            jm_log(m, JAOS_LOG_SUMMARY,
                   "the rows and bounds are feasible, and the ray LP found "
                   "a direction the rows admit along which the quadratic "
                   "term is zero and the objective improves, certified, so "
                   "the quadratic model is unbounded; %lld work units for "
                   "the ray", (long long)ray_work);
        } else if (st == JAOS_OK) {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "the rows and bounds are feasible and the ray LP found "
                   "no certified direction along which the quadratic term "
                   "is zero and the objective improves, so the barrier's "
                   "stop stands; %lld work units for the ray",
                   (long long)ray_work);
        }
    }

    if (st != JAOS_OK)
        m->solve_iters = s.iters;
    m->solve_iters += barrier_iters;
    m->solve_primal_iters = s.n_primal_iters;
    m->solve_phase1_iters = s.n_phase1_iters;

    if (st == JAOS_OK)
        jm_log(m, JAOS_LOG_SUMMARY,
               "%s after %lld iterations, %lld work units; "
               "%lld refactorizations, %lld weight restarts, %lld stalls, "
               "%lld stability rebuilds, %lld primal iterations, %lld of them "
               "phase 1",
               jaos_solve_status_str(outcome), (long long)s.iters,
               (long long)s.work.units, (long long)s.n_refactor,
               (long long)s.n_weight_restart, (long long)s.n_bland,
               (long long)s.n_stability, (long long)s.n_primal_iters,
               (long long)s.n_phase1_iters);
    else
        jm_log(m, JAOS_LOG_SUMMARY,
               "abandoned after %lld iterations, %lld work units: %s; "
               "%lld refactorizations, %lld weight restarts, %lld stalls, "
               "%lld stability rebuilds, %lld primal iterations, %lld of them "
               "phase 1",
               (long long)s.iters, (long long)s.work.units,
               jaos_status_str(st), (long long)s.n_refactor,
               (long long)s.n_weight_restart, (long long)s.n_bland,
               (long long)s.n_stability, (long long)s.n_primal_iters,
               (long long)s.n_phase1_iters);

    if (st == JAOS_OK && !m->cfg.node_solve &&
        (outcome == JAOS_SOLVE_WORK_LIMIT ||
         outcome == JAOS_SOLVE_TIME_LIMIT ||
         outcome == JAOS_SOLVE_INTERRUPTED)) {
        jm_parked *pk = malloc(sizeof *pk);
        if (pk != nullptr) {
            pk->s = s;
            pk->s.m = nullptr;
            pk->p = p;
            pk->reduced = target == &p.reduced;
            pk->allow_warm = allow_warm;
            pk->allow_loan_free = allow_loan_free;
            pk->allow_early_perturb = allow_early_perturb;
            pk->warm = warm;
            pk->quad_probe = quad_probe;
            pk->barrier_iters = barrier_iters;
            pk->elapsed = elapsed_seconds(&s);
            pk->cfg = m->cfg;
            m->parked = pk;
            *units = s.work.units;
            *iters = s.iters;
            return st;
        }
    }

    *units = s.work.units;
    *iters = s.iters;
    if (m->kept != nullptr) {
        kept_free(m->kept);
        m->kept = nullptr;
    }
    if (st == JAOS_OK && m->cfg.node_solve && m->cfg.node_keep &&
        outcome == JAOS_SOLVE_OPTIMAL &&
        (target == m || target == &p.reduced) && !p.aggregated &&
        !s.primal_run && !s.needs_refactor) {
        jm_kept *k = calloc(1, sizeof *k);
        if (k != nullptr) {
            k->s = s;
            k->reduced = target == &p.reduced;
            if (k->reduced) {
                k->p = p;
                k->s.m = &k->p.reduced;
            } else {
                jm_presolve_free(&p);
            }
            m->kept = k;
            return st;
        }
    }
    if (m->cfg.node_solve && m->lu_spare == nullptr)
        m->lu_spare = jm_lu_stash(&s.lu);
    sx_free(&s);
    jm_presolve_free(&p);
    return st;
}

static bool probe_ready(sx *s, const sx *t)
{
    if (!sx_assign(s, t))
        return false;
    const size_t nv = (size_t)s->nvar, nr = (size_t)s->nrow;
    s->pviol_ok = false;
    s->ncpat = -1;
    s->anpat = -1;
    s->nrpat = -1;
    s->raw_var = -1;
    s->rho_by_pattern = false;
    s->held_valid = false;
    memset(s->col, 0, nr * sizeof *s->col);
    s->ncwr = 0;
    s->ntwr = 0;
    memset(s->raw, 0, nr * sizeof *s->raw);
    memset(s->rhsc, 0, nr * sizeof *s->rhsc);
    memset(s->resc, 0, nr * sizeof *s->resc);
    memset(s->rho, 0, nr * sizeof *s->rho);
    memset(s->tau, 0, nr * sizeof *s->tau);
    memset(s->alpha, 0, nv * sizeof *s->alpha);
    memset(s->amark, 0, ((nv + 63) / 64) * sizeof *s->amark);
    memset(s->rmark, 0, ((nr + 63) / 64) * sizeof *s->rmark);
    jm_nonbasic_build(s->nvar, s->status, s->nbmark);
    pr_rebuild(s);
    s->needs_refactor = true;
    set_verified(s, false);
    return true;
}

static void probe_task(sx *s, jaos_model *t, const jm_kept *k,
                       jm_probe_task *tk)
{
    tk->out = JAOS_SOLVE_NOT_RUN;
    tk->st = JAOS_OK;
    tk->bound = 0.0;
    tk->work = 0;
    tk->iters = 0;
    const int64_t jr = k->reduced ? k->p.col_map[tk->col] : tk->col;
    if (jr < 0)
        return;
    const double plo = tk->lo > t->col_lower[jr] ? tk->lo : t->col_lower[jr];
    const double phi = tk->hi < t->col_upper[jr] ? tk->hi : t->col_upper[jr];
    if (plo > phi) {
        tk->out = JAOS_SOLVE_INFEASIBLE;
        return;
    }
    if (!probe_ready(s, &k->tmpl)) {
        tk->st = JAOS_ERR_OUT_OF_MEMORY;
        return;
    }
    const int64_t w0 = s->work.units, i0 = s->iters;
    s->lo[jr] = plo / t->col_scale[jr];
    s->up[jr] = phi / t->col_scale[jr];
    const int64_t limit = t->cfg.work_limit;
    t->cfg.work_limit = tk->cap > 0 ? s->work.units + tk->cap : 0;
    s->cut_lag = INFINITY;
    s->cut_hit = false;
    jaos_solve_status o = JAOS_SOLVE_NOT_RUN;
    jaos_status st = run(s, &o);
    t->cfg.work_limit = limit;
    if (st == JAOS_OK && o != JAOS_SOLVE_INFEASIBLE &&
        o != JAOS_SOLVE_NUMERICAL_ERROR && s->needs_refactor) {
        bool ok = false;
        st = refresh(s, &ok, false);
        if (st == JAOS_OK && !ok)
            o = JAOS_SOLVE_NUMERICAL_ERROR;
    }
    if (st == JAOS_ERR_OUT_OF_MEMORY) {
        tk->work = s->work.units - w0;
        tk->st = st;
        return;
    }
    if (st != JAOS_OK)
        o = JAOS_SOLVE_NUMERICAL_ERROR;
    if (o == JAOS_SOLVE_OPTIMAL || o == JAOS_SOLVE_WORK_LIMIT) {
        double lag = 0.0;
        const bool have = stop_bound(s, &lag);
        if (!have && o == JAOS_SOLVE_OPTIMAL)
            lag = point_objective(s);
        if (have || o == JAOS_SOLVE_OPTIMAL) {
            const double sgn = t->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
            tk->bound = sgn * lag + t->obj_offset;
        } else {
            o = JAOS_SOLVE_NUMERICAL_ERROR;
        }
    }
    tk->out = o;
    tk->work = s->work.units - w0;
    tk->iters = s->iters - i0;
}

typedef struct {
    sx *s;
    jaos_model shell;
    const jm_kept *k;
    jm_probe_task *task;
    int64_t n;
    _Atomic int64_t *next;
} probe_lane;

typedef struct {
    sx s[PROBE_LANES_MAX - 1];
    int64_t nz[PROBE_LANES_MAX - 1];
} probe_spare;

void jm_probe_spare_free(void *spare)
{
    probe_spare *sp = spare;
    if (sp == nullptr)
        return;
    for (int64_t l = 0; l < PROBE_LANES_MAX - 1; l++)
        if (sp->s[l].status != nullptr)
            sx_free(&sp->s[l]);
    free(sp);
}

static sx *probe_spare_lane(probe_spare *sp, int64_t l, const sx *t,
                            int64_t nz)
{
    sx *c = &sp->s[l];
    if (c->status != nullptr && c->nrow == t->nrow && c->ncol == t->ncol &&
        c->nvar == t->nvar && sp->nz[l] == nz)
        return c;
    if (c->status != nullptr)
        sx_free(c);
    if (!sx_clone(c, t))
        return nullptr;
    sp->nz[l] = nz;
    return c;
}

static void probe_lane_run(void *arg, int64_t id)
{
    probe_lane *l = (probe_lane *)arg + id;
    for (;;) {
        const int64_t i = atomic_fetch_add_explicit(l->next, 1,
                                                    memory_order_relaxed);
        if (i >= l->n)
            return;
        probe_task(l->s, &l->shell, l->k, &l->task[i]);
    }
}

jaos_status jm_probe_many(jaos_model *m, jm_probe_task *task, int64_t n,
                          int64_t lanes, jm_pool *pool)
{
    jm_kept *k = m->kept;
    if (k == nullptr || n < 0 || (n > 0 && task == nullptr))
        return JAOS_ERR_INVALID_INPUT;
    for (int64_t i = 0; i < n; i++)
        if (task[i].col < 0 || task[i].col >= m->num_col)
            return JAOS_ERR_INVALID_INPUT;
    if (n == 0)
        return JAOS_OK;
    if (!k->tmpl_ok) {
        if (!sx_clone(&k->tmpl, &k->s))
            return JAOS_ERR_OUT_OF_MEMORY;
        k->tmpl_ok = true;
    }
    jaos_model *t = k->reduced ? &k->p.reduced : m;
    if (lanes > n)
        lanes = n;
    if (lanes > jm_pool_workers(pool) + 1)
        lanes = jm_pool_workers(pool) + 1;
    if (lanes > PROBE_LANES_MAX)
        lanes = PROBE_LANES_MAX;
    if (lanes < 1)
        lanes = 1;
    probe_lane *lane = jm_calloc_array(lanes, sizeof *lane);
    if (lane == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    _Atomic int64_t next;
    atomic_init(&next, 0);
    for (int64_t l = 0; l < lanes; l++) {
        lane[l].shell = *t;
        lane[l].shell.cfg.log_cb = nullptr;
        lane[l].shell.cfg.progress_cb = nullptr;
        lane[l].k = k;
        lane[l].task = task;
        lane[l].n = n;
        lane[l].next = &next;
    }
    if (lanes > 1 && m->probe_spare == nullptr)
        m->probe_spare = calloc(1, sizeof(probe_spare));
    lane[0].s = &k->s;
    k->s.m = &lane[0].shell;
    int64_t made = 1;
    for (; made < lanes && m->probe_spare != nullptr; made++) {
        sx *c = probe_spare_lane(m->probe_spare, made - 1, &k->tmpl,
                                 t->num_nz);
        if (c == nullptr)
            break;
        c->m = &lane[made].shell;
        lane[made].s = c;
    }
    jm_pool_run(pool, made, probe_lane_run, lane);
    k->s.m = t;
    free(lane);
    m->err[0] = '\0';
    t->err[0] = '\0';
    for (int64_t i = 0; i < n; i++)
        if (task[i].st != JAOS_OK)
            return task[i].st;
    return JAOS_OK;
}

jaos_status jm_probe(jaos_model *m, int64_t j, double lo, double hi,
                     int64_t cap, double *bound, jaos_solve_status *out,
                     int64_t *work, int64_t *iters)
{
    jm_probe_task tk = { .col = j, .lo = lo, .hi = hi, .cap = cap,
                         .out = JAOS_SOLVE_NOT_RUN };
    const jaos_status st = jm_probe_many(m, &tk, 1, 1, nullptr);
    *bound = tk.bound;
    *out = tk.out;
    *work = tk.work;
    *iters = tk.iters;
    return st;
}

static bool presolve_answer_certified(jaos_model *m)
{
    if (m->solve_status == JAOS_SOLVE_INFEASIBLE) {
        jaos_certificate_report rep = {0};
        return m->farkas_ok &&
               jaos_check_certificate(m, m->sol_farkas, PRESOLVE_CERT_TOL,
                                      &rep) == JAOS_OK &&
               rep.certified;
    }
    if (m->solve_status == JAOS_SOLVE_UNBOUNDED) {
        jaos_ray_report rep = {0};
        return m->ray_ok &&
               jaos_check_ray(m, m->sol_ray, PRESOLVE_CERT_TOL, &rep) ==
                   JAOS_OK &&
               rep.certified;
    }
    return true;
}

static jaos_status solve_without_presolve(jaos_model *m, double t0,
                                          int64_t units, int64_t iters,
                                          bool for_basis)
{
    const jm_config saved = m->cfg;
    if (saved.work_limit > 0) {
        if (units >= saved.work_limit)
            return JAOS_OK;
        m->cfg.work_limit = saved.work_limit - units;
    }
    if (saved.time_limit > 0.0) {
        const double left = saved.time_limit - (jm_monotonic_seconds() - t0);
        if (!(left > 0.0))
            return JAOS_OK;
        m->cfg.time_limit = left;
    }
    const bool infeasible = m->solve_status == JAOS_SOLVE_INFEASIBLE;
    if (for_basis)
        jm_log(m, JAOS_LOG_SUMMARY,
               "the model is %s, and the exact %s comes from a basis of the "
               "model as loaded; the simplex decides again without presolve "
               "or the aggregator",
               infeasible ? "infeasible" : "unbounded",
               infeasible ? "certificate" : "ray");
    else
        jm_log(m, JAOS_LOG_SUMMARY,
               "presolve called the model %s, but its %s does not certify "
               "it; the simplex decides without presolve",
               infeasible ? "infeasible" : "unbounded",
               infeasible ? "certificate" : "ray");
    m->err[0] = '\0';
    m->cfg.no_presolve = true;
    if (for_basis)
        m->cfg.no_aggregate = true;
    bool aggregated = false, by_presolve = false;
    int64_t units2 = 0, iters2 = 0;
    const jaos_status st = dual_simplex_once(m, &aggregated, &by_presolve,
                                             &units2, &iters2);
    m->cfg = saved;
    if (m->parked != nullptr) {
        jm_parked *pk = m->parked;
        pk->cfg = saved;
    }
    m->solve_work += units;
    m->solve_iters += iters;
    return st;
}

jaos_status jm_dual_simplex(jaos_model *m)
{
    bool aggregated = false, by_presolve = false;
    int64_t units = 0, iters = 0;
    const double t0 = jm_monotonic_seconds();
    jaos_status st = dual_simplex_once(m, &aggregated, &by_presolve, &units,
                                       &iters);
    if (st == JAOS_OK && by_presolve && !presolve_answer_certified(m))
        return solve_without_presolve(m, t0, units, iters, false);
    const bool reduced = by_presolve || aggregated ||
                         m->presolve_num_row != m->num_row ||
                         m->presolve_num_col != m->num_col;
    if (st == JAOS_OK && m->cfg.exact && !m->cfg.node_solve && reduced &&
        (m->solve_status == JAOS_SOLVE_INFEASIBLE ||
         m->solve_status == JAOS_SOLVE_UNBOUNDED))
        return solve_without_presolve(m, t0, units, iters, true);
    const bool failed = st == JAOS_ERR_NUMERICAL ||
                        (st == JAOS_OK &&
                         m->solve_status == JAOS_SOLVE_NUMERICAL_ERROR);
    if (!failed || !aggregated || m->parked != nullptr)
        return st;

    const jm_config saved = m->cfg;
    if (saved.work_limit > 0) {
        if (units >= saved.work_limit)
            return st;
        m->cfg.work_limit = saved.work_limit - units;
    }
    if (saved.time_limit > 0.0) {
        const double left = saved.time_limit - (jm_monotonic_seconds() - t0);
        if (!(left > 0.0))
            return st;
        m->cfg.time_limit = left;
    }
    jaos_basis_status *start_col = m->start_col_status;
    jaos_basis_status *start_row = m->start_row_status;
    bool handed = st == JAOS_OK && jm_model_basis_count_ok(m);
    if (handed) {
        m->start_col_status = nullptr;
        m->start_row_status = nullptr;
        if (jm_model_remember_basis(m) != JAOS_OK) {
            m->start_col_status = start_col;
            m->start_row_status = start_row;
            handed = false;
        }
    }
    jm_log(m, JAOS_LOG_SUMMARY,
           "the aggregated model ended with a numerical error (%s); solving "
           "again without the aggregator after %lld iterations and %lld work "
           "units, from %s", m->err, (long long)iters, (long long)units,
           handed ? "its last basis" : "the start it had");
    m->err[0] = '\0';
    m->cfg.no_aggregate = true;
    bool again = false, again_presolved = false;
    int64_t units2 = 0, iters2 = 0;
    st = dual_simplex_once(m, &again, &again_presolved, &units2, &iters2);
    if (handed) {
        if (st == JAOS_OK && m->sol_basis_ok) {
            free(start_col);
            free(start_row);
        } else {
            free(m->start_col_status);
            free(m->start_row_status);
            m->start_col_status = start_col;
            m->start_row_status = start_row;
        }
    }
    m->cfg = saved;
    if (m->parked != nullptr) {
        jm_parked *pk = m->parked;
        pk->cfg = saved;
    }
    m->solve_work += units;
    m->solve_iters += iters;
    return st;
}

double jm_primal_tolerance(const jaos_model *m)
{
    return m->cfg.primal_tol > 0.0 ? m->cfg.primal_tol : PRIMAL_TOL;
}

double jm_dual_tolerance(const jaos_model *m)
{
    return m->cfg.dual_tol > 0.0 ? m->cfg.dual_tol : DUAL_TOL;
}
