/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"

#include "jaos_sys.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr double  BARRIER_TOL      = 1e-8;
constexpr double  BARRIER_TOL_QP   = 1e-10;
constexpr int64_t BARRIER_LEG2_ITERS = 50;
constexpr double  BARRIER_STEP     = 0.99995;
constexpr double  BARRIER_REG      = 1e-9;
constexpr double  BARRIER_FREE_REG = 1e-8;
constexpr double  BARRIER_DELTA    = 1e-10;
constexpr int64_t BARRIER_QP_REFINE = 1;
constexpr double  BARRIER_AUG_FLOOR = 1e-30;
constexpr double  BARRIER_AUG_EDGE = 1.0;
constexpr double  BARRIER_AUG_TRY = 1e8;
constexpr double  BARRIER_START_MIN = 1e-6;
constexpr int64_t BARRIER_MAX_ITER = 200;
#ifndef JAOS_CROSS_PUSH_VALUE
#define JAOS_CROSS_PUSH_VALUE 1
#endif
constexpr bool    CROSS_PUSH = JAOS_CROSS_PUSH_VALUE;
#ifndef JAOS_CROSS_PUSH_PRIMAL_VALUE
#define JAOS_CROSS_PUSH_PRIMAL_VALUE 1
#endif
constexpr bool    CROSS_PUSH_PRIMAL = JAOS_CROSS_PUSH_PRIMAL_VALUE;
#ifndef JAOS_CROSS_PUSH_SNAP_VALUE
#define JAOS_CROSS_PUSH_SNAP_VALUE 1e-9
#endif
constexpr double  CROSS_PUSH_SNAP = JAOS_CROSS_PUSH_SNAP_VALUE;
constexpr double  CROSS_PUSH_PIVOT = 1e-7;
constexpr double  CROSS_PUSH_FEAS = 1e-9;
constexpr double  CROSS_PUSH_UPDATE_TOL = 1e-9;
constexpr double  BARRIER_DIVERGE  = 1e6;
constexpr double  BARRIER_DIVERGE_QP = 1e10;
constexpr double  BARRIER_DIVERGE_FEAS = 1e-2;
constexpr double  BARRIER_DENSE_FACTOR = 10.0;
constexpr int64_t BARRIER_DENSE_MIN    = 30;
constexpr int64_t BARRIER_DENSE_MAX    = 100;
constexpr int64_t BARRIER_STALL_ITERS = 5;
constexpr double  BARRIER_STALL_DROP  = 0.9;
constexpr double  BARRIER_REG_RETRY   = 1e-8;
constexpr double  BARRIER_REG_GROWTH  = 100.0;
constexpr double  BARRIER_REG_MAX     = 1e-2;
constexpr double  BARRIER_STALL_SIGMA  = 0.5;
constexpr double  BARRIER_STALL_DELTA  = 1e-3;
constexpr double  BARRIER_NEAR_TOL     = 1e-6;
constexpr double  BARRIER_MU_DEAD      = 1e-30;
constexpr double  QP_PUSH_TOL    = 1e-9;
constexpr double  QP_PUSH_REG    = 1e-6;
constexpr double  QP_PUSH_DENSE_THETA = 1e-30;
constexpr double  QP_PUSH_DELTA  = 1e-8;
constexpr int64_t QP_PUSH_REFINE = 8;
constexpr double  QP_PUSH_NEAR   = 1e-7;
constexpr double  QP_PUSH_MARGIN = 1000.0;
constexpr double  QP_PUSH_USER_TOL = 1e-7;
constexpr double  QP_PUSH_ROUND  = 1e-13;
constexpr int64_t QP_PUSH_ROUNDS = 40;
constexpr int64_t QP_PUSH_FREE_ROUNDS = 8;
constexpr int64_t QP_PUSH_FREEINGS = 3;
constexpr double  QP_PUSH_EXTRAPOLATE = 1e6;
constexpr int64_t QP_PUSH_CG = 100;
constexpr double  QP_PUSH_GAP = 1e-8;
constexpr double  QP_PUSH_PIN_GAP = 1e-7;

enum { HAS_LO = JM_BX_LO, HAS_UP = JM_BX_UP, FIXED = JM_BX_FIXED };
enum { PUSH_FREE = 0, PUSH_LOWER = 1, PUSH_UPPER = 2 };

typedef struct {
    jaos_model *m;
    int64_t nrow, ncol, nvar;

    double *av, *arv;
    double *lo, *up, *cost, *quad;
    int64_t *qs, *qi;
    double  *qv, *qz;
    int64_t *qt_start, *qt_index;
    double  *qt_value;
    int64_t qnz;
    uint8_t *kind;
    bool quadratic;
    double norm_b, norm_c, norm_bound;
    double fixed_obj;

    double *z, *w, *v, *y, *zl, *zu;

    double *rp, *rw, *rv, *rd;
    double *rl, *ru, *rt, *theta;
    double *dz, *dw, *dv, *dy, *dzl, *dzu;
    double *dwa, *dva, *dzla, *dzua;
    double *rhs, *tmp, *b;

    int64_t *n_start, *n_index;
    double  *n_value;
    double  *acc;
    int64_t *mark;
    jm_chol chol;

    bool augmented;
    int64_t naug, nlive;
    int64_t *aug_start, *aug_index;
    double  *aug_value, *aug_rhs;
    int64_t *aug_of;
    int8_t  *aug_sign;
    double  *inv;
    jm_chol aug;

    jm_work work;
    double started;
    int64_t iters;
    int64_t bounded;
    bool handoff;
    double best_worst, reg_floor;
    int64_t stalled;
    double last_worst;
    bool factored;
    bool equal_steps, near, pushed, delta_locked;
    double tol_stop;
    bool early_push, early;
    int64_t iter_cap;
    double delta;

    bool *dense;
    int64_t *dense_idx;
    int64_t ndense;
    double *wmat, *smat, *tvec, *tvec2;

    const int8_t *pin;
    bool *dec;
    double push_delta, push_scale;
    bool push_plain, push_free, push_margin, push_lone;
    double *walk_point;
    bool walk_kept;
} bx;

static void bx_free(bx *s)
{
    free(s->av);    free(s->arv);
    free(s->lo);    free(s->up);    free(s->cost);  free(s->kind);
    free(s->quad);
    free(s->z);     free(s->w);     free(s->v);     free(s->y);
    free(s->zl);    free(s->zu);
    free(s->rp);    free(s->rw);    free(s->rv);    free(s->rd);
    free(s->rl);    free(s->ru);    free(s->rt);    free(s->theta);
    free(s->dz);    free(s->dw);    free(s->dv);    free(s->dy);
    free(s->dzl);   free(s->dzu);
    free(s->dwa);   free(s->dva);   free(s->dzla);  free(s->dzua);
    free(s->rhs);   free(s->tmp);   free(s->b);
    free(s->n_start); free(s->n_index); free(s->n_value);
    free(s->acc);   free(s->mark);
    free(s->dense); free(s->dense_idx);
    free(s->wmat);  free(s->smat);  free(s->tvec);  free(s->tvec2);
    free(s->qs); free(s->qi); free(s->qv); free(s->qz);
    free(s->qt_start); free(s->qt_index); free(s->qt_value);
    free(s->aug_start); free(s->aug_index); free(s->aug_value);
    free(s->aug_rhs);   free(s->aug_of);    free(s->aug_sign);
    free(s->inv);
    free(s->walk_point);
    jm_chol_free(&s->chol);
    jm_chol_free(&s->aug);
    memset(s, 0, sizeof *s);
}

static jaos_status bx_init(bx *s, jaos_model *m, bool augmented)
{
    memset(s, 0, sizeof *s);
    s->best_worst = HUGE_VAL;
    s->delta = BARRIER_DELTA;
    s->tol_stop = BARRIER_TOL;
    s->iter_cap = BARRIER_MAX_ITER;
    jm_chol_init(&s->chol);
    jm_chol_init(&s->aug);
    s->m = m;
    s->nrow = m->num_row;
    s->ncol = m->num_col;
    s->nvar = m->num_col + m->num_row;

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

    const int64_t nv = s->nvar, nr = s->nrow;
    s->av    = jm_alloc_array(m->num_nz, sizeof(double));
    s->arv   = jm_alloc_array(m->num_nz, sizeof(double));
    s->lo    = jm_alloc_array(nv, sizeof(double));
    s->up    = jm_alloc_array(nv, sizeof(double));
    s->cost  = jm_calloc_array(nv, sizeof(double));
    s->quad  = jm_calloc_array(nv, sizeof(double));
    s->kind  = jm_calloc_array(nv, sizeof(uint8_t));
    s->z     = jm_calloc_array(nv, sizeof(double));
    s->w     = jm_calloc_array(nv, sizeof(double));
    s->v     = jm_calloc_array(nv, sizeof(double));
    s->y     = jm_calloc_array(nr, sizeof(double));
    s->zl    = jm_calloc_array(nv, sizeof(double));
    s->zu    = jm_calloc_array(nv, sizeof(double));
    s->rp    = jm_calloc_array(nr, sizeof(double));
    s->rw    = jm_calloc_array(nv, sizeof(double));
    s->rv    = jm_calloc_array(nv, sizeof(double));
    s->rd    = jm_calloc_array(nv, sizeof(double));
    s->rl    = jm_calloc_array(nv, sizeof(double));
    s->ru    = jm_calloc_array(nv, sizeof(double));
    s->rt    = jm_calloc_array(nv, sizeof(double));
    s->theta = jm_calloc_array(nv, sizeof(double));
    s->dz    = jm_calloc_array(nv, sizeof(double));
    s->dw    = jm_calloc_array(nv, sizeof(double));
    s->dv    = jm_calloc_array(nv, sizeof(double));
    s->dy    = jm_calloc_array(nr, sizeof(double));
    s->dzl   = jm_calloc_array(nv, sizeof(double));
    s->dzu   = jm_calloc_array(nv, sizeof(double));
    s->dwa   = jm_calloc_array(nv, sizeof(double));
    s->dva   = jm_calloc_array(nv, sizeof(double));
    s->dzla  = jm_calloc_array(nv, sizeof(double));
    s->dzua  = jm_calloc_array(nv, sizeof(double));
    s->rhs   = jm_calloc_array(nr, sizeof(double));
    s->tmp   = jm_calloc_array(nv, sizeof(double));
    s->b     = jm_calloc_array(nr, sizeof(double));
    s->acc   = jm_calloc_array(nr, sizeof(double));
    s->mark  = jm_alloc_array(nr, sizeof(int64_t));
    if (!s->av || !s->arv || !s->lo || !s->up || !s->cost || !s->quad ||
        !s->kind ||
        !s->z || !s->w || !s->v || !s->y || !s->zl || !s->zu || !s->rp ||
        !s->rw || !s->rv || !s->rd || !s->rl || !s->ru || !s->rt ||
        !s->theta || !s->dz || !s->dw || !s->dv || !s->dy || !s->dzl ||
        !s->dzu || !s->dwa || !s->dva || !s->dzla || !s->dzua || !s->rhs ||
        !s->tmp || !s->b || !s->acc || !s->mark) {
        bx_free(s);
        return JAOS_ERR_OUT_OF_MEMORY;
    }

    const double *rho = m->row_scale, *gamma = m->col_scale;
    for (int64_t j = 0; j < s->ncol; j++)
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            s->av[k] = rho[m->a_index[k]] * m->a_value[k] * gamma[j];
    for (int64_t i = 0; i < nr; i++)
        for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
            s->arv[p] = rho[i] * m->ar_value[p] * gamma[m->ar_index[p]];

    const double sigma = (m->sense == JAOS_MAXIMIZE) ? -1.0 : 1.0;
    for (int64_t j = 0; j < s->ncol; j++) {
        s->lo[j] = m->col_lower[j] / gamma[j];
        s->up[j] = m->col_upper[j] / gamma[j];
        s->cost[j] = sigma * m->col_cost[j] * gamma[j];
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0) {
            s->quad[j] = sigma * m->col_quad[j] * gamma[j] * gamma[j];
            s->quadratic = true;
        }
    }
    if (m->q_nz > 0) {

        s->qs = jm_alloc_array(s->ncol + 1, sizeof *s->qs);
        s->qi = jm_alloc_array(m->q_nz, sizeof *s->qi);
        s->qv = jm_alloc_array(m->q_nz, sizeof *s->qv);
        s->qz = jm_calloc_array(nv, sizeof *s->qz);
        if (!s->qs || !s->qi || !s->qv || !s->qz) {
            bx_free(s);
            return JAOS_ERR_OUT_OF_MEMORY;
        }
        for (int64_t j = 0; j <= s->ncol; j++)
            s->qs[j] = m->q_start[j];
        for (int64_t j = 0; j < s->ncol; j++)
            for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
                s->qi[p] = m->q_index[p];
                s->qv[p] = sigma * m->q_value[p] * gamma[m->q_index[p]] *
                           gamma[j];
            }
        s->qnz = m->q_nz;
        s->quadratic = true;

        s->qt_start = jm_calloc_array(s->ncol + 1, sizeof *s->qt_start);
        s->qt_index = jm_alloc_array(m->q_nz, sizeof *s->qt_index);
        s->qt_value = jm_alloc_array(m->q_nz, sizeof *s->qt_value);
        int64_t *fill = jm_calloc_array(s->ncol > 0 ? s->ncol : 1,
                                        sizeof *fill);
        if (!s->qt_start || !s->qt_index || !s->qt_value || !fill) {
            free(fill);
            bx_free(s);
            return JAOS_ERR_OUT_OF_MEMORY;
        }
        for (int64_t p = 0; p < m->q_nz; p++)
            s->qt_start[s->qi[p] + 1]++;
        for (int64_t j = 0; j < s->ncol; j++)
            s->qt_start[j + 1] += s->qt_start[j];
        for (int64_t j = 0; j < s->ncol; j++)
            for (int64_t p = s->qs[j]; p < s->qs[j + 1]; p++) {
                const int64_t i = s->qi[p];
                const int64_t at = s->qt_start[i] + fill[i]++;
                s->qt_index[at] = j;
                s->qt_value[at] = s->qv[p];
            }
        free(fill);
    }
    for (int64_t i = 0; i < nr; i++) {
        s->lo[s->ncol + i] = m->row_lower[i] * rho[i];
        s->up[s->ncol + i] = m->row_upper[i] * rho[i];
    }

    s->norm_c = 0.0;
    s->norm_bound = 0.0;
    s->bounded = 0;
    for (int64_t j = 0; j < nv; j++) {
        uint8_t k = 0;
        if (isfinite(s->lo[j]))
            k |= HAS_LO;
        if (isfinite(s->up[j]))
            k |= HAS_UP;
        if (k == (HAS_LO | HAS_UP) && s->lo[j] == s->up[j])
            k = FIXED;
        s->kind[j] = k;
        if (k & HAS_LO) { s->bounded++; if (fabs(s->lo[j]) > s->norm_bound) s->norm_bound = fabs(s->lo[j]); }
        if (k & HAS_UP) { s->bounded++; if (fabs(s->up[j]) > s->norm_bound) s->norm_bound = fabs(s->up[j]); }
        if (fabs(s->cost[j]) > s->norm_c)
            s->norm_c = fabs(s->cost[j]);
        if (k == FIXED) {
            s->z[j] = s->lo[j];
            s->fixed_obj += s->cost[j] * s->lo[j];
        }
    }
    for (int64_t i = 0; i < nr; i++)
        s->mark[i] = -1;

    s->dense = jm_calloc_array(nv, sizeof(bool));
    if (s->dense == nullptr) {
        bx_free(s);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    s->augmented = augmented || m->cfg.barrier_augmented || m->q_nz > 0;
    if (!s->augmented) {
        const double avg = s->ncol > 0 ? (double)m->num_nz / (double)s->ncol
                                       : 0.0;
        double thr = BARRIER_DENSE_FACTOR * avg;
        if (thr < (double)BARRIER_DENSE_MIN)
            thr = (double)BARRIER_DENSE_MIN;
        int64_t k = 0;
        for (int64_t j = 0; j < s->ncol; j++)
            if (s->kind[j] != FIXED &&
                (double)(m->a_start[j + 1] - m->a_start[j]) > thr)
                k++;
        if (k > 0 && k <= BARRIER_DENSE_MAX && nr > 0) {
            s->dense_idx = jm_alloc_array(k, sizeof(int64_t));
            s->wmat = jm_alloc_array(k * nr, sizeof(double));
            s->smat = jm_alloc_array(k * k, sizeof(double));
            s->tvec = jm_alloc_array(k, sizeof(double));
            s->tvec2 = jm_alloc_array(k, sizeof(double));
            if (!s->dense_idx || !s->wmat || !s->smat || !s->tvec || !s->tvec2) {
                bx_free(s);
                return JAOS_ERR_OUT_OF_MEMORY;
            }
            for (int64_t j = 0; j < s->ncol; j++)
                if (s->kind[j] != FIXED &&
                    (double)(m->a_start[j + 1] - m->a_start[j]) > thr) {
                    s->dense[j] = true;
                    s->dense_idx[s->ndense++] = j;
                }
        }
        jm_work_add(&s->work, s->ncol * JM_WORK_NONZERO);
    }
    return JAOS_OK;
}

static void mul_q(bx *s, const double *z, double *out)
{
    for (int64_t j = 0; j < s->nvar; j++)
        out[j] = s->quad[j] * z[j];
    if (s->qnz == 0)
        return;
    for (int64_t j = 0; j < s->ncol; j++)
        for (int64_t p = s->qs[j]; p < s->qs[j + 1]; p++) {
            const int64_t i = s->qi[p];
            out[i] += s->qv[p] * z[j];
            out[j] += s->qv[p] * z[i];
        }
    jm_work_add(&s->work, 2 * s->qnz * JM_WORK_NONZERO);
}

static const double *grad_q(bx *s, const double *z)
{
    if (s->qnz == 0)
        return nullptr;
    mul_q(s, z, s->qz);
    return s->qz;
}

static void mul_e(bx *s, const double *z, double *out)
{
    const jaos_model *m = s->m;
    for (int64_t i = 0; i < s->nrow; i++)
        out[i] = -z[s->ncol + i];
    for (int64_t j = 0; j < s->ncol; j++) {
        const double zj = z[j];
        if (zj == 0.0)
            continue;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            out[m->a_index[k]] += s->av[k] * zj;
    }
    jm_work_add(&s->work, (m->num_nz + s->nrow) * JM_WORK_NONZERO);
}

static void mul_et(bx *s, const double *y, double *out)
{
    const jaos_model *m = s->m;
    for (int64_t j = 0; j < s->ncol; j++) {
        double t = 0.0;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            t += s->av[k] * y[m->a_index[k]];
        out[j] = t;
    }
    for (int64_t i = 0; i < s->nrow; i++)
        out[s->ncol + i] = -y[i];
    jm_work_add(&s->work, (m->num_nz + s->nrow) * JM_WORK_NONZERO);
}

static jaos_status build_normal_pattern(bx *s)
{
    const jaos_model *m = s->m;
    const int64_t nr = s->nrow;
    s->n_start = jm_alloc_array(nr + 1, sizeof(int64_t));
    if (s->n_start == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;

    int64_t nnz = 0;
    for (int pass = 0; pass < 2; pass++) {
        nnz = 0;
        for (int64_t i = 0; i < nr; i++) {
            if (pass == 1)
                s->n_start[i] = nnz;
            s->mark[i] = i;
            if (pass == 1)
                s->n_index[nnz] = i;
            nnz++;
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
                const int64_t j = m->ar_index[p];
                if (s->kind[j] == FIXED || s->dense[j])
                    continue;
                for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++) {
                    const int64_t k = m->a_index[q];
                    if (s->mark[k] == i)
                        continue;
                    s->mark[k] = i;
                    if (pass == 1)
                        s->n_index[nnz] = k;
                    nnz++;
                }
            }
        }
        if (pass == 0) {
            s->n_index = jm_alloc_array(nnz, sizeof(int64_t));
            s->n_value = jm_alloc_array(nnz, sizeof(double));
            if (s->n_index == nullptr || s->n_value == nullptr)
                return JAOS_ERR_OUT_OF_MEMORY;
        }
        for (int64_t i = 0; i < nr; i++)
            s->mark[i] = -1;
    }
    s->n_start[nr] = nnz;
    jm_work_add(&s->work, 2 * nnz * JM_WORK_NONZERO);
    return jm_chol_symbolic(&s->chol, nr, s->n_start, s->n_index, &s->work);
}

static jaos_status build_aug_pattern(bx *s)
{
    const jaos_model *m = s->m;
    const int64_t nr = s->nrow, nv = s->nvar;

    s->aug_of = jm_alloc_array(nv > 0 ? nv : 1, sizeof *s->aug_of);
    if (s->aug_of == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    int64_t live = 0;
    for (int64_t j = 0; j < nv; j++)
        s->aug_of[j] = s->kind[j] == FIXED ? -1 : live++;
    s->nlive = live;
    s->naug = live + nr;

    s->aug_start = jm_alloc_array(s->naug + 1, sizeof *s->aug_start);
    s->aug_sign = jm_alloc_array(s->naug > 0 ? s->naug : 1,
                                 sizeof *s->aug_sign);
    s->aug_rhs = jm_alloc_array(s->naug > 0 ? s->naug : 1,
                                sizeof *s->aug_rhs);
    s->inv = jm_alloc_array(nv > 0 ? nv : 1, sizeof *s->inv);
    if (s->aug_start == nullptr || s->aug_sign == nullptr ||
        s->aug_rhs == nullptr || s->inv == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t k = 0; k < live; k++)
        s->aug_sign[k] = -1;
    for (int64_t i = 0; i < nr; i++)
        s->aug_sign[live + i] = 1;

    int64_t nnz = 0;
    for (int pass = 0; pass < 2; pass++) {
        nnz = 0;
        for (int64_t j = 0; j < nv; j++) {
            const int64_t c = s->aug_of[j];
            if (c < 0)
                continue;
            if (pass == 1) {
                s->aug_start[c] = nnz;
                s->aug_index[nnz] = c;
            }
            nnz++;
            if (j < s->ncol) {

                for (int64_t p = s->qs != nullptr ? s->qs[j] : 0;
                     s->qs != nullptr && p < s->qs[j + 1]; p++) {
                    const int64_t r = s->aug_of[s->qi[p]];
                    if (r < 0)
                        continue;
                    if (pass == 1)
                        s->aug_index[nnz] = r;
                    nnz++;
                }
                for (int64_t p = s->qt_start != nullptr ? s->qt_start[j] : 0;
                     s->qt_start != nullptr && p < s->qt_start[j + 1]; p++) {
                    const int64_t r = s->aug_of[s->qt_index[p]];
                    if (r < 0)
                        continue;
                    if (pass == 1)
                        s->aug_index[nnz] = r;
                    nnz++;
                }
                for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
                    if (pass == 1)
                        s->aug_index[nnz] = live + m->a_index[p];
                    nnz++;
                }
            } else {
                if (pass == 1)
                    s->aug_index[nnz] = live + (j - s->ncol);
                nnz++;
            }
        }

        for (int64_t i = 0; i < nr; i++) {
            if (pass == 1) {
                s->aug_start[live + i] = nnz;
                s->aug_index[nnz] = live + i;
            }
            nnz++;
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
                const int64_t c = s->aug_of[m->ar_index[p]];
                if (c < 0)
                    continue;
                if (pass == 1)
                    s->aug_index[nnz] = c;
                nnz++;
            }
            if (s->aug_of[s->ncol + i] >= 0) {
                if (pass == 1)
                    s->aug_index[nnz] = s->aug_of[s->ncol + i];
                nnz++;
            }
        }
        if (pass == 0) {
            s->aug_index = jm_alloc_array(nnz > 0 ? nnz : 1,
                                          sizeof *s->aug_index);
            s->aug_value = jm_alloc_array(nnz > 0 ? nnz : 1,
                                          sizeof *s->aug_value);
            if (s->aug_index == nullptr || s->aug_value == nullptr)
                return JAOS_ERR_OUT_OF_MEMORY;
        }
    }
    s->aug_start[s->naug] = nnz;
    jm_work_add(&s->work, 2 * nnz * JM_WORK_NONZERO);
    return jm_ldlt_symbolic(&s->aug, s->naug, s->aug_start, s->aug_index,
                            jm_chol_dense_limit(s->naug), &s->work);
}

static jaos_status form_aug(bx *s, bool with_q)
{
    const jaos_model *m = s->m;
    const int64_t nv = s->nvar, live = s->nlive;
    const int8_t *pin = s->pin;
    int64_t p = 0;
    for (int64_t j = 0; j < nv; j++) {
        if (s->aug_of[j] < 0)
            continue;
        const bool out = pin != nullptr && pin[j] != PUSH_FREE;
        s->aug_value[p++] = out ? -1.0 : -s->inv[j];
        if (j < s->ncol) {
            if (s->qs != nullptr)
                for (int64_t q = s->qs[j]; q < s->qs[j + 1]; q++)
                    if (s->aug_of[s->qi[q]] >= 0)
                        s->aug_value[p++] =
                            with_q && !out &&
                            (pin == nullptr || pin[s->qi[q]] == PUSH_FREE)
                                ? -s->qv[q] : 0.0;
            if (s->qt_start != nullptr)
                for (int64_t q = s->qt_start[j]; q < s->qt_start[j + 1]; q++)
                    if (s->aug_of[s->qt_index[q]] >= 0)
                        s->aug_value[p++] =
                            with_q && !out &&
                            (pin == nullptr ||
                             pin[s->qt_index[q]] == PUSH_FREE)
                                ? -s->qt_value[q] : 0.0;
            for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
                s->aug_value[p++] = out ? 0.0 : s->av[q];
        } else {
            s->aug_value[p++] = out ? 0.0 : -1.0;
        }
    }
    for (int64_t i = 0; i < s->nrow; i++) {
        const bool dec = s->dec != nullptr && s->dec[i];
        s->aug_value[p++] = dec ? 1.0
                          : pin != nullptr ? s->push_delta : s->delta;
        for (int64_t q = m->ar_start[i]; q < m->ar_start[i + 1]; q++)
            if (s->aug_of[m->ar_index[q]] >= 0)
                s->aug_value[p++] =
                    pin != nullptr && pin[m->ar_index[q]] != PUSH_FREE
                        ? 0.0 : s->arv[q];
        if (s->aug_of[s->ncol + i] >= 0)
            s->aug_value[p++] =
                pin != nullptr && pin[s->ncol + i] != PUSH_FREE ? 0.0 : -1.0;
    }
    (void)live;
    jm_work_add(&s->work, p * JM_WORK_NONZERO);
    const jaos_status st = jm_ldlt_numeric(&s->aug, s->aug_value, s->aug_sign,
                                           BARRIER_AUG_FLOOR, &s->work);
    if (st == JAOS_OK && s->aug.replaced > 0)
        jm_log(s->m, JAOS_LOG_DETAIL,
               "  augmented: %lld pivots replaced at the floor",
               (long long)s->aug.replaced);
    return st;
}

static void newton_aug(bx *s, const double *r, const double *rt, double *dy,
                       double *dz)
{
    const int64_t live = s->nlive;
    for (int64_t j = 0; j < s->nvar; j++)
        if (s->aug_of[j] >= 0)
            s->aug_rhs[s->aug_of[j]] = rt[j];
    for (int64_t i = 0; i < s->nrow; i++)
        s->aug_rhs[live + i] = r[i];
    jm_ldlt_solve(&s->aug, s->aug_rhs, &s->work);
    for (int64_t j = 0; j < s->nvar; j++)
        dz[j] = s->aug_of[j] < 0 ? 0.0 : s->aug_rhs[s->aug_of[j]];
    for (int64_t i = 0; i < s->nrow; i++)
        dy[i] = s->aug_rhs[live + i];
    jm_work_add(&s->work, 2 * s->naug * JM_WORK_NONZERO);
}

static jaos_status dense_update(bx *s)
{
    const jaos_model *m = s->m;
    const int64_t nr = s->nrow, k = s->ndense;
    int64_t dnz = 0;
    for (int64_t q = 0; q < k; q++) {
        const int64_t j = s->dense_idx[q];
        double *wq = s->wmat + q * nr;
        memset(wq, 0, (size_t)nr * sizeof(double));
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            wq[m->a_index[p]] = s->av[p];
        dnz += m->a_start[j + 1] - m->a_start[j];
        jm_chol_solve(&s->chol, wq, &s->work);
    }
    for (int64_t q = 0; q < k; q++) {
        const int64_t j = s->dense_idx[q];
        for (int64_t r = 0; r <= q; r++) {
            const double *wr = s->wmat + r * nr;
            double t = 0.0;
            for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
                t += s->av[p] * wr[m->a_index[p]];
            if (r == q)
                t += 1.0 / s->theta[j];
            s->smat[q * k + r] = t;
        }
    }
    for (int64_t q = 0; q < k; q++) {
        for (int64_t r = 0; r <= q; r++) {
            double t = s->smat[q * k + r];
            for (int64_t p = 0; p < r; p++)
                t -= s->smat[q * k + p] * s->smat[r * k + p];
            if (r == q) {
                if (!(t > 0.0) || !isfinite(t))
                    return JAOS_ERR_NUMERICAL;
                s->smat[q * k + q] = sqrt(t);
            } else {
                s->smat[q * k + r] = t / s->smat[r * k + r];
            }
        }
    }
    jm_work_add(&s->work,
                (k * nr + k * dnz + (k * k * k) / 6 + k * k) * JM_WORK_NONZERO);
    return JAOS_OK;
}

static void solve_normal(bx *s, double *x)
{
    jm_chol_solve(&s->chol, x, &s->work);
    const int64_t k = s->ndense;
    if (k == 0)
        return;
    const jaos_model *m = s->m;
    const int64_t nr = s->nrow;
    int64_t dnz = 0;
    for (int64_t q = 0; q < k; q++) {
        const int64_t j = s->dense_idx[q];
        double t = 0.0;
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            t += s->av[p] * x[m->a_index[p]];
        s->tvec[q] = t;
        dnz += m->a_start[j + 1] - m->a_start[j];
    }
    for (int64_t q = 0; q < k; q++) {
        double t = s->tvec[q];
        for (int64_t p = 0; p < q; p++)
            t -= s->smat[q * k + p] * s->tvec2[p];
        s->tvec2[q] = t / s->smat[q * k + q];
    }
    for (int64_t q = k - 1; q >= 0; q--) {
        double t = s->tvec2[q];
        for (int64_t p = q + 1; p < k; p++)
            t -= s->smat[p * k + q] * s->tvec[p];
        s->tvec[q] = t / s->smat[q * k + q];
    }
    for (int64_t q = 0; q < k; q++) {
        const double *wq = s->wmat + q * nr;
        const double zq = s->tvec[q];
        if (zq == 0.0)
            continue;
        for (int64_t i = 0; i < nr; i++)
            x[i] -= wq[i] * zq;
    }
    jm_work_add(&s->work, (k * nr + dnz + k * k) * JM_WORK_NONZERO);
}

static jaos_status drop_dense(bx *s)
{
    jm_log(s->m, JAOS_LOG_DETAIL,
           "the %lld dense columns' correction is not positive definite; "
           "they rejoin the normal matrix", (long long)s->ndense);
    memset(s->dense, 0, (size_t)s->nvar * sizeof(bool));
    s->ndense = 0;
    free(s->n_start);  s->n_start = nullptr;
    free(s->n_index);  s->n_index = nullptr;
    free(s->n_value);  s->n_value = nullptr;
    jm_chol_free(&s->chol);
    jm_chol_init(&s->chol);
    return build_normal_pattern(s);
}

static jaos_status form_normal(bx *s)
{
    const jaos_model *m = s->m;
    int64_t terms = 0;
    for (int64_t i = 0; i < s->nrow; i++) {
        for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
            const int64_t j = m->ar_index[p];
            if (s->kind[j] == FIXED || s->dense[j])
                continue;
            const double t = s->arv[p] * s->theta[j];
            for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
                s->acc[m->a_index[q]] += t * s->av[q];
            terms += m->a_start[j + 1] - m->a_start[j];
        }
        if (s->kind[s->ncol + i] != FIXED)
            s->acc[i] += s->theta[s->ncol + i];
        s->acc[i] += s->pin != nullptr ? s->push_delta : s->delta;
        if (s->dec != nullptr && s->dec[i])
            s->acc[i] = 1.0;
        for (int64_t q = s->n_start[i]; q < s->n_start[i + 1]; q++) {
            const int64_t k = s->n_index[q];
            s->n_value[q] = s->acc[k];
            s->acc[k] = 0.0;
        }
    }
    jm_work_add(&s->work, (terms + s->n_start[s->nrow]) * JM_WORK_NONZERO);
    s->chol.threads = jaos_threads_of(s->m);
    jaos_status st = jm_chol_numeric(&s->chol, s->n_value, &s->work);
    if (st != JAOS_OK || s->ndense == 0)
        return st;
    if (dense_update(s) == JAOS_OK)
        return JAOS_OK;
    st = drop_dense(s);
    if (st != JAOS_OK)
        return st;
    return form_normal(s);
}

static void newton(bx *s, const double *r, const double *rt, double *dy,
                   double *dz)
{
    if (s->augmented) {
        newton_aug(s, r, rt, dy, dz);
        return;
    }
    for (int64_t j = 0; j < s->nvar; j++)
        s->tmp[j] = s->kind[j] == FIXED ? 0.0 : s->theta[j] * rt[j];
    mul_e(s, s->tmp, s->rhs);
    for (int64_t i = 0; i < s->nrow; i++)
        dy[i] = r[i] + s->rhs[i];
    const int64_t refine = s->quadratic && s->m->cfg.barrier_refine && s->pin == nullptr &&
                           s->dec == nullptr ? BARRIER_QP_REFINE : 0;
    if (refine > 0)
        memcpy(s->rhs, dy, (size_t)s->nrow * sizeof *dy);
    solve_normal(s, dy);
    for (int64_t k = 0; k < refine; k++) {
        mul_et(s, dy, dz);
        for (int64_t j = 0; j < s->nvar; j++)
            dz[j] = s->kind[j] == FIXED ? 0.0 : s->theta[j] * dz[j];
        mul_e(s, dz, s->tmp);
        for (int64_t i = 0; i < s->nrow; i++)
            s->tmp[i] = s->rhs[i] - s->tmp[i] - s->delta * dy[i];
        solve_normal(s, s->tmp);
        for (int64_t i = 0; i < s->nrow; i++)
            dy[i] += s->tmp[i];
        jm_work_add(&s->work, (s->nvar + 3 * s->nrow) * JM_WORK_NONZERO);
    }
    mul_et(s, dy, dz);
    for (int64_t j = 0; j < s->nvar; j++)
        dz[j] = s->kind[j] == FIXED ? 0.0 : s->theta[j] * (dz[j] - rt[j]);
    jm_work_add(&s->work, 2 * s->nvar * JM_WORK_NONZERO);
}

static void residuals(bx *s, double *pobj, double *dobj, double *mu)
{
    mul_e(s, s->z, s->rp);
    for (int64_t i = 0; i < s->nrow; i++)
        s->rp[i] = -s->rp[i];
    mul_et(s, s->y, s->rd);
    const double *qz = grad_q(s, s->z);
    double po = s->fixed_obj, dob = 0.0, prod = 0.0;
    for (int64_t j = 0; j < s->nvar; j++) {
        const uint8_t k = s->kind[j];
        if (k == FIXED) {
            s->rd[j] = 0.0;
            s->rw[j] = s->rv[j] = 0.0;
            const double gqf = qz != nullptr ? qz[j] : s->quad[j] * s->z[j];
            if (gqf != 0.0) {
                const double half = 0.5 * gqf * s->z[j];
                po += half;
                dob += half;
            }
            continue;
        }
        po += s->cost[j] * s->z[j];
        const double gq = qz != nullptr ? qz[j] : s->quad[j] * s->z[j];
        if (gq != 0.0) {
            const double half = 0.5 * gq * s->z[j];
            po += half;
            dob -= half;
        }
        s->rd[j] = s->cost[j] + gq - s->rd[j] - s->zl[j] + s->zu[j];
        s->rw[j] = (k & HAS_LO) ? s->lo[j] - s->z[j] + s->w[j] : 0.0;
        s->rv[j] = (k & HAS_UP) ? s->up[j] - s->z[j] - s->v[j] : 0.0;
        if (k & HAS_LO) { dob += s->lo[j] * s->zl[j]; prod += s->w[j] * s->zl[j]; }
        if (k & HAS_UP) { dob -= s->up[j] * s->zu[j]; prod += s->v[j] * s->zu[j]; }
    }
    for (int64_t i = 0; i < s->nrow; i++)
        dob += s->b[i] * s->y[i];
    *pobj = po;
    *dobj = dob + s->fixed_obj;
    *mu = s->bounded > 0 ? prod / (double)s->bounded : 0.0;
    jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);
}

static double inf_norm(const double *x, int64_t n)
{
    double t = 0.0;
    for (int64_t i = 0; i < n; i++)
        if (fabs(x[i]) > t)
            t = fabs(x[i]);
    return t;
}

static void complementarity(bx *s, double target, bool corrector)
{
    for (int64_t j = 0; j < s->nvar; j++) {
        const uint8_t k = s->kind[j];
        if (k == FIXED) {
            s->rl[j] = s->ru[j] = 0.0;
            continue;
        }
        s->rl[j] = (k & HAS_LO) ? target - s->w[j] * s->zl[j] -
                                      (corrector ? s->dwa[j] * s->dzla[j] : 0.0)
                                : 0.0;
        s->ru[j] = (k & HAS_UP) ? target - s->v[j] * s->zu[j] -
                                      (corrector ? s->dva[j] * s->dzua[j] : 0.0)
                                : 0.0;
    }
}

static void direction(bx *s, double *dw, double *dv, double *dzl, double *dzu)
{
    for (int64_t j = 0; j < s->nvar; j++) {
        const uint8_t k = s->kind[j];
        if (k == FIXED) {
            s->rt[j] = 0.0;
            continue;
        }
        double t = s->rd[j];
        if (k & HAS_LO)
            t -= (s->rl[j] + s->zl[j] * s->rw[j]) / s->w[j];
        if (k & HAS_UP)
            t += (s->ru[j] - s->zu[j] * s->rv[j]) / s->v[j];
        s->rt[j] = t;
    }
    newton(s, s->rp, s->rt, s->dy, s->dz);
    for (int64_t j = 0; j < s->nvar; j++) {
        const uint8_t k = s->kind[j];
        dw[j] = dv[j] = dzl[j] = dzu[j] = 0.0;
        if (k == FIXED)
            continue;
        if (k & HAS_LO) {
            dw[j] = s->dz[j] - s->rw[j];
            dzl[j] = (s->rl[j] - s->zl[j] * dw[j]) / s->w[j];
        }
        if (k & HAS_UP) {
            dv[j] = s->rv[j] - s->dz[j];
            dzu[j] = (s->ru[j] - s->zu[j] * dv[j]) / s->v[j];
        }
    }
    jm_work_add(&s->work, 2 * s->nvar * JM_WORK_NONZERO);
}

static void step_lengths(bx *s, const double *dw, const double *dv,
                         const double *dzl, const double *dzu, double *ap,
                         double *ad)
{
    double p = 1.0, d = 1.0;
    for (int64_t j = 0; j < s->nvar; j++) {
        const uint8_t k = s->kind[j];
        if (k == FIXED)
            continue;
        if (k & HAS_LO) {
            if (dw[j] < 0.0 && -s->w[j] / dw[j] < p)
                p = -s->w[j] / dw[j];
            if (dzl[j] < 0.0 && -s->zl[j] / dzl[j] < d)
                d = -s->zl[j] / dzl[j];
        }
        if (k & HAS_UP) {
            if (dv[j] < 0.0 && -s->v[j] / dv[j] < p)
                p = -s->v[j] / dv[j];
            if (dzu[j] < 0.0 && -s->zu[j] / dzu[j] < d)
                d = -s->zu[j] / dzu[j];
        }
    }
    *ap = p;
    *ad = d;
    jm_work_add(&s->work, s->nvar * JM_WORK_NONZERO);
}

static jaos_status starting_point(bx *s)
{
    const int64_t nv = s->nvar;
    for (int64_t j = 0; j < nv; j++) {
        s->theta[j] = s->kind[j] == FIXED ? 0.0 : 1.0;
        if (s->augmented)
            s->inv[j] = 1.0;
    }
    jaos_status st = s->augmented ? form_aug(s, false)
                                  : form_normal(s);
    if (st != JAOS_OK)
        return st;

    for (int64_t j = 0; j < nv; j++)
        s->tmp[j] = s->kind[j] == FIXED ? s->z[j] : 0.0;
    mul_e(s, s->tmp, s->b);
    for (int64_t i = 0; i < s->nrow; i++)
        s->b[i] = -s->b[i];
    s->norm_b = inf_norm(s->b, s->nrow);
    if (s->norm_bound > s->norm_b)
        s->norm_b = s->norm_bound;

    memset(s->rt, 0, (size_t)nv * sizeof(double));
    for (int64_t i = 0; i < s->nrow; i++)
        s->rp[i] = s->b[i];
    newton(s, s->rp, s->rt, s->dy, s->dz);
    for (int64_t j = 0; j < nv; j++)
        if (s->kind[j] != FIXED)
            s->z[j] = s->dz[j];

    memset(s->rp, 0, (size_t)s->nrow * sizeof(double));
    newton(s, s->rp, s->cost, s->y, s->dz);

    double min_p = HUGE_VAL, min_d = HUGE_VAL;
    for (int64_t j = 0; j < nv; j++) {
        const uint8_t k = s->kind[j];
        if (k == FIXED)
            continue;
        const double d = -s->dz[j];
        if (k & HAS_LO) {
            s->w[j] = s->z[j] - s->lo[j];
            s->zl[j] = (k & HAS_UP) ? (d > 0.0 ? d : 0.0) : d;
            if (s->w[j] < min_p) min_p = s->w[j];
            if (s->zl[j] < min_d) min_d = s->zl[j];
        }
        if (k & HAS_UP) {
            s->v[j] = s->up[j] - s->z[j];
            s->zu[j] = (k & HAS_LO) ? (d < 0.0 ? -d : 0.0) : -d;
            if (s->v[j] < min_p) min_p = s->v[j];
            if (s->zu[j] < min_d) min_d = s->zu[j];
        }
    }
    if (s->bounded == 0)
        return JAOS_OK;

    double shift_p = min_p < 0.0 ? -1.5 * min_p : 0.0;
    double shift_d = min_d < 0.0 ? -1.5 * min_d : 0.0;
    double prod = 0.0, sum_p = 0.0, sum_d = 0.0;
    for (int64_t j = 0; j < nv; j++) {
        const uint8_t k = s->kind[j];
        if (k == FIXED)
            continue;
        if (k & HAS_LO) {
            s->w[j] += shift_p;  s->zl[j] += shift_d;
            prod += s->w[j] * s->zl[j];
            sum_p += s->w[j];    sum_d += s->zl[j];
        }
        if (k & HAS_UP) {
            s->v[j] += shift_p;  s->zu[j] += shift_d;
            prod += s->v[j] * s->zu[j];
            sum_p += s->v[j];    sum_d += s->zu[j];
        }
    }
    double add_p = sum_d > 0.0 ? 0.5 * prod / sum_d : 0.0;
    double add_d = sum_p > 0.0 ? 0.5 * prod / sum_p : 0.0;
    if (prod <= 0.0 || add_p < BARRIER_START_MIN || add_d < BARRIER_START_MIN)
        add_p = add_d = 1.0;
    for (int64_t j = 0; j < nv; j++) {
        const uint8_t k = s->kind[j];
        if (k == FIXED)
            continue;
        if (k & HAS_LO) {
            s->w[j] += add_p;
            s->zl[j] += add_d;
            if (!(s->w[j] > 0.0))  s->w[j] = 1.0;
            if (!(s->zl[j] > 0.0)) s->zl[j] = 1.0;
        }
        if (k & HAS_UP) {
            s->v[j] += add_p;
            s->zu[j] += add_d;
            if (!(s->v[j] > 0.0))  s->v[j] = 1.0;
            if (!(s->zu[j] > 0.0)) s->zu[j] = 1.0;
        }
        if (k == HAS_LO)
            s->z[j] = s->lo[j] + s->w[j];
        else if (k == HAS_UP)
            s->z[j] = s->up[j] - s->v[j];
    }
    jm_work_add(&s->work, 3 * nv * JM_WORK_NONZERO);
    return JAOS_OK;
}

static double published(double x)
{
    return x == 0.0 ? 0.0 : x;
}

static jaos_status bx_publish(bx *s, jaos_solve_status status, jm_presolve *p)
{
    jaos_model *m = s->m;
    const double sigma = (m->sense == JAOS_MAXIMIZE) ? -1.0 : 1.0;
    (void)p;

    m->solve_status = status;
    m->solve_iters = s->iters;
    jaos_status st = jm_model_ensure_solution_arrays(m);
    if (st != JAOS_OK)
        return st;

    memset(m->sol_farkas, 0, (size_t)m->num_row * sizeof(double));
    memset(m->sol_ray, 0, (size_t)m->num_col * sizeof(double));
    memset(m->sol_col_status, 0, (size_t)m->num_col * sizeof *m->sol_col_status);
    memset(m->sol_row_status, 0, (size_t)m->num_row * sizeof *m->sol_row_status);
    m->sol_basis_ok = false;
    m->solve_work = s->work.units;
    m->solve_time = jm_monotonic_seconds() - s->started;

    if (status != JAOS_SOLVE_OPTIMAL) {
        m->objective = 0.0;
        memset(m->sol_col, 0, (size_t)m->num_col * sizeof(double));
        memset(m->sol_row, 0, (size_t)m->num_row * sizeof(double));
        memset(m->sol_dual, 0, (size_t)m->num_row * sizeof(double));
        memset(m->sol_redcost, 0, (size_t)m->num_col * sizeof(double));
    } else {
        const double *rho = m->row_scale, *gamma = m->col_scale;
        mul_et(s, s->y, s->tmp);
        const double *qz = grad_q(s, s->z);
        for (int64_t j = 0; j < m->num_col; j++) {
            const double gq = qz != nullptr ? qz[j] : s->quad[j] * s->z[j];
            m->sol_col[j] = published(gamma[j] * s->z[j]);
            m->sol_redcost[j] = published(
                sigma * (s->cost[j] + gq - s->tmp[j]) / gamma[j]);
        }
        for (int64_t i = 0; i < m->num_row; i++) {
            m->sol_row[i] = published(s->z[m->num_col + i] / rho[i]);
            m->sol_dual[i] = published(sigma * s->y[i] * rho[i]);
        }
        for (int64_t j = 0; j < s->nvar; j++) {
            const uint8_t k = s->kind[j];
            jaos_basis_status b = JAOS_BASIS_BASIC;
            if (k == FIXED)
                b = JAOS_BASIS_AT_LOWER;
            else if (k == 0)
                b = JAOS_BASIS_FREE;
            else {
                const bool at_lo = (k & HAS_LO) && s->w[j] < s->zl[j];
                const bool at_up = (k & HAS_UP) && s->v[j] < s->zu[j];
                if (at_lo && (!at_up || s->w[j] <= s->v[j]))
                    b = JAOS_BASIS_AT_LOWER;
                else if (at_up)
                    b = JAOS_BASIS_AT_UPPER;
            }
            if (j < m->num_col)
                m->sol_col_status[j] = b;
            else
                m->sol_row_status[j - m->num_col] = b;
        }
        jm_model_publish_objective(m);
        m->sol_basis_ok = jm_model_basis_count_ok(m);
        if (m->sol_basis_ok)
            (void)jm_model_remember_basis(m);
    }
#if !defined(JAOS_NO_PRESOLVE)
    if (p->outcome == JM_PRESOLVE_REDUCED) {
        jaos_status pst = jm_postsolve_expand(p);
        if (pst != JAOS_OK)
            return pst;
    }
#endif
    return JAOS_OK;
}

static double chol_flops(const jm_chol *c)
{
    double f = 0.0;
    if (c->l_start == nullptr)
        return f;
    for (int64_t j = 0; j < c->n; j++) {
        const double h = (double)(c->l_start[j + 1] - c->l_start[j]);
        f += h * h;
    }
    return f;
}

static jaos_status bx_pick_system(bx *s)
{
    jaos_status st = build_normal_pattern(s);
    if (st != JAOS_OK || s->m->col_quad == nullptr)
        return st;
    const double normal = chol_flops(&s->chol);
    if (normal < BARRIER_AUG_TRY)
        return st;
    st = build_aug_pattern(s);
    if (st != JAOS_OK)
        return st;
    const double aug = chol_flops(&s->aug);
    s->augmented = aug * BARRIER_AUG_EDGE < normal;
    jm_log(s->m, JAOS_LOG_SUMMARY, "barrier: the normal matrix factors in "
           "%.3g operations and the augmented system in %.3g; the %s one is "
           "taken", normal, aug, s->augmented ? "augmented" : "normal");
    if (s->augmented) {
        jm_chol_free(&s->chol);
        jm_chol_init(&s->chol);
        free(s->n_index);
        s->n_index = nullptr;
        free(s->n_value);
        s->n_value = nullptr;
        memset(s->dense, 0, (size_t)s->nvar * sizeof *s->dense);
        s->ndense = 0;
    } else {
        jm_chol_free(&s->aug);
        jm_chol_init(&s->aug);
        free(s->aug_index);
        s->aug_index = nullptr;
        free(s->aug_value);
        s->aug_value = nullptr;
    }
    return JAOS_OK;
}

static void bx_null_part(bx *s, double *v)
{
    for (int k = 0; k < 3; k++) {
        solve_normal(s, v);
        for (int64_t i = 0; i < s->nrow; i++)
            v[i] *= s->delta;
    }
}

static bool bx_held(const bx *s, int64_t j)
{
    const jaos_model *m = s->m;
    const uint8_t k = s->kind[j];
    if (k == FIXED)
        return true;
    if (k == 0)
        return false;
    double big = 1.0;
    if (j < s->ncol) {
        big = 0.0;
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
            if (fabs(s->av[q]) > big)
                big = fabs(s->av[q]);
    }
    const double bl = (k & HAS_LO) ? s->zl[j] / s->w[j] : 0.0;
    const double bu = (k & HAS_UP) ? s->zu[j] / s->v[j] : 0.0;
    const double theta = 1.0 / (s->quad[j] + (bl + bu));
    return theta * big * big < s->delta;
}

static bool bx_closed_row(bx *s, double tol)
{
    const jaos_model *m = s->m;
    int64_t read = 0;
    bool closed = false;
    for (int64_t i = 0; !closed && i < s->nrow; i++) {
        if (!(fabs(s->rp[i]) > tol))
            continue;
        closed = bx_held(s, s->ncol + i);
        for (int64_t p = m->ar_start[i]; closed && p < m->ar_start[i + 1];
             p++) {
            const int64_t j = m->ar_index[p];
            closed = bx_held(s, j);
            read += m->a_start[j + 1] - m->a_start[j];
        }
    }
    jm_work_add(&s->work, (s->nrow + read) * JM_WORK_NONZERO);
    return closed;
}

static int64_t bx_lift(bx *s)
{
    const jaos_model *m = s->m;
    const int64_t nv = s->nvar, nr = s->nrow;
    const double tol = s->tol_stop * (1.0 + s->norm_b);
    if (s->augmented || nr == 0 || !bx_closed_row(s, tol))
        return 0;
    double *g = jm_alloc_array(nr, sizeof *g);
    double *u = jm_alloc_array(nr, sizeof *u);
    double *h = jm_alloc_array(nv, sizeof *h);
    double *zb = jm_alloc_array(nv, sizeof *zb);
    double *amax = jm_calloc_array(nv, sizeof *amax);
    int8_t *side = jm_calloc_array(nv, sizeof *side);
    int64_t lifted = 0;
    if (!g || !u || !h || !zb || !amax || !side)
        goto out;
    for (int64_t j = 0; j < s->ncol; j++)
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            if (fabs(s->av[k]) > amax[j])
                amax[j] = fabs(s->av[k]);
    for (int64_t i = 0; i < nr; i++)
        amax[s->ncol + i] = 1.0;
    jm_work_add(&s->work, (m->num_nz + nr) * JM_WORK_NONZERO);
    for (int64_t round = 0; round < nr; round++) {
        int64_t nblocked = 0;
        for (int64_t j = 0; j < nv; j++) {
            const uint8_t k = s->kind[j];
            side[j] = PUSH_FREE;
            zb[j] = s->z[j];
            if (k == FIXED) {
                s->theta[j] = 0.0;
                continue;
            }
            double inv = s->quad[j] + (k == 0 ? BARRIER_FREE_REG : 0.0);
            const double bl = (k & HAS_LO) ? s->zl[j] / s->w[j] : 0.0;
            const double bu = (k & HAS_UP) ? s->zu[j] / s->v[j] : 0.0;
            inv += bl + bu;
            s->theta[j] = 1.0 / inv;
            if (k == 0 || !(s->theta[j] * amax[j] * amax[j] < s->delta))
                continue;
            side[j] = (k & HAS_LO) && (!(k & HAS_UP) || bl >= bu) ? PUSH_LOWER
                                                                 : PUSH_UPPER;
            zb[j] = side[j] == PUSH_LOWER ? s->lo[j] : s->up[j];
            nblocked++;
        }
        jm_work_add(&s->work, 3 * nv * JM_WORK_NONZERO);
        if (nblocked == 0)
            break;
        mul_e(s, zb, g);
        for (int64_t i = 0; i < nr; i++)
            g[i] = -g[i];
        if (!(round == 0 && s->factored)) {
            s->factored = false;
            if (form_normal(s) != JAOS_OK)
                break;
        }
        memcpy(u, g, (size_t)nr * sizeof *u);
        bx_null_part(s, u);
        double ug = 0.0;
        for (int64_t i = 0; i < nr; i++)
            ug += u[i] * g[i];
        if (!(inf_norm(u, nr) > tol) || !(ug > 0.0))
            break;
        mul_et(s, u, h);
        int64_t e = -1;
        double best = HUGE_VAL;
        for (int64_t j = 0; j < nv; j++) {
            if (side[j] == PUSH_FREE)
                continue;
            double r = HUGE_VAL;
            if (side[j] == PUSH_LOWER && h[j] > 0.0)
                r = s->zl[j] / h[j];
            else if (side[j] == PUSH_UPPER && h[j] < 0.0)
                r = s->zu[j] / -h[j];
            if (r < best) {
                best = r;
                e = j;
            }
        }
        jm_work_add(&s->work, 2 * nv * JM_WORK_NONZERO);
        if (e < 0)
            break;
        const uint8_t ke = s->kind[e];
        const bool lo_side = side[e] == PUSH_LOWER;
        double d = ug / h[e];
        double room = HUGE_VAL;
        if (lo_side && (ke & HAS_UP))
            room = 0.5 * s->v[e];
        else if (!lo_side && (ke & HAS_LO))
            room = 0.5 * s->w[e];
        if (fabs(d) > room)
            d = d > 0.0 ? room : -room;
        const double gap_old = lo_side ? s->w[e] : s->v[e];
        const double dual_old = lo_side ? s->zl[e] : s->zu[e];
        const double gap_new = gap_old + fabs(d);
        const double dual_new = gap_old * dual_old / gap_new;
        if (!(gap_old < fabs(d)) ||
            !(gap_new / dual_new * amax[e] * amax[e] >= s->delta))
            break;
        double t = best - dual_new / fabs(h[e]);
        if (!(t > 0.0))
            t = 0.0;
        double ybig = 0.0, ynew = 0.0;
        for (int64_t i = 0; i < nr; i++) {
            if (fabs(s->y[i]) > ybig)
                ybig = fabs(s->y[i]);
            if (fabs(s->y[i] + t * u[i]) > ynew)
                ynew = fabs(s->y[i] + t * u[i]);
        }
        if (!(ynew <= ybig))
            break;
        for (int64_t i = 0; i < nr; i++)
            s->y[i] += t * u[i];
        for (int64_t j = 0; j < nv; j++) {
            if (side[j] == PUSH_LOWER)
                s->zl[j] -= t * h[j];
            else if (side[j] == PUSH_UPPER)
                s->zu[j] += t * h[j];
        }
        s->z[e] += d;
        if (ke & HAS_LO)
            s->w[e] += d;
        if (ke & HAS_UP)
            s->v[e] -= d;
        jm_work_add(&s->work, (2 * nv + 3 * nr) * JM_WORK_NONZERO);
        lifted++;
    }
out:
    free(g); free(u); free(h); free(zb); free(amax); free(side);
    return lifted;
}

static jaos_status bx_run(bx *s, jaos_solve_status *out, bool resume)
{
    jaos_model *m = s->m;
    jaos_status st = JAOS_OK;
    if (!resume) {
        st = s->augmented ? build_aug_pattern(s) : bx_pick_system(s);
        if (st != JAOS_OK)
            return st;
        st = starting_point(s);
        if (st != JAOS_OK)
            return st;
    }
    s->factored = false;

    for (;;) {
        double pobj, dobj, mu;
        residuals(s, &pobj, &dobj, &mu);
        const double pres = inf_norm(s->rp, s->nrow);
        double pinf = pres, t;
        if ((t = inf_norm(s->rw, s->nvar)) > pinf) pinf = t;
        if ((t = inf_norm(s->rv, s->nvar)) > pinf) pinf = t;
        const double dinf = inf_norm(s->rd, s->nvar);
        const double rel_p = pinf / (1.0 + s->norm_b);
        const double rel_d = dinf / (1.0 + s->norm_c);
        const double gap = fabs(pobj - dobj) / (1.0 + fabs(pobj));
        double worst_now = rel_p > rel_d ? rel_p : rel_d;
        if (gap > worst_now)
            worst_now = gap;
        const bool progressed = worst_now < BARRIER_STALL_DROP * s->best_worst;
        s->last_worst = worst_now;

        jm_log(m, JAOS_LOG_PROGRESS,
               "barrier %lld: primal %.3e dual %.3e gap %.3e mu %.3e "
               "objective %.10g, %lld work units",
               (long long)s->iters, rel_p, rel_d, gap, mu, pobj,
               (long long)s->work.units);

        if (!isfinite(pobj) || !isfinite(dobj) || !isfinite(mu) ||
            !isfinite(pinf) || !isfinite(dinf)) {
            jm_set_err(m, "the barrier diverged after %lld iterations: the "
                          "model may be infeasible or unbounded, which the "
                          "barrier does not certify; the dual simplex does",
                       (long long)s->iters);
            s->handoff = true;
            *out = JAOS_SOLVE_NUMERICAL_ERROR;
            return JAOS_OK;
        }
        if (rel_p <= s->tol_stop && rel_d <= s->tol_stop && gap <= s->tol_stop) {
            *out = JAOS_SOLVE_OPTIMAL;
            return JAOS_OK;
        }
        if (s->early_push && s->quadratic && mu < BARRIER_MU_DEAD &&
            rel_p <= BARRIER_NEAR_TOL && rel_d <= BARRIER_NEAR_TOL &&
            gap <= BARRIER_NEAR_TOL) {
            s->early = true;
            *out = JAOS_SOLVE_OPTIMAL;
            return JAOS_OK;
        }
        {
            const double pn = inf_norm(s->z, s->nvar);
            double dn = inf_norm(s->y, s->nrow);
            if ((t = inf_norm(s->zl, s->nvar)) > dn) dn = t;
            if ((t = inf_norm(s->zu, s->nvar)) > dn) dn = t;
            const double pgrow = pn / (1.0 + s->norm_b + s->norm_bound);
            const double dgrow = dn / (1.0 + s->norm_c);
            jm_work_add(&s->work, (3 * s->nvar + s->nrow) * JM_WORK_NONZERO);
            jm_log(m, JAOS_LOG_DETAIL, "  iterate %.3e/%.3e of the data",
                   pgrow, dgrow);
            const double far = s->quadratic ? BARRIER_DIVERGE_QP
                                            : BARRIER_DIVERGE;
            const bool grown = pgrow > far ||
                               (dgrow > far && (!s->quadratic ||
                                                rel_p > BARRIER_DIVERGE_FEAS));
            const bool held = s->quadratic && dgrow > BARRIER_DIVERGE &&
                              s->stalled >= BARRIER_STALL_ITERS &&
                              s->stalled % BARRIER_STALL_ITERS == 0 &&
                              pres > s->tol_stop * (1.0 + s->norm_b);
            if (s->quadratic && ((grown && !progressed) || held)) {
                const int64_t got = bx_lift(s);
                if (got > 0) {
                    jm_log(m, JAOS_LOG_SUMMARY,
                           "barrier %lld: rows that only the regularisation "
                           "moves keep a residual; %lld column%s lifted off "
                           "the bound%s that close%s them",
                           (long long)s->iters, (long long)got,
                           got == 1 ? "" : "s", got == 1 ? "" : "s",
                           got == 1 ? "s" : "");
                    s->best_worst = HUGE_VAL;
                    s->stalled = 0;
                    continue;
                }
            }
            if (grown && !progressed) {
                jm_set_err(m, "the barrier's iterate grew past %.3g times "
                              "the data after %lld iterations (primal %.3e, "
                              "dual %.3e): the model may be infeasible or "
                              "unbounded, which the barrier does not "
                              "certify; the dual simplex does",
                           far, (long long)s->iters, pgrow, dgrow);
                s->handoff = true;
                *out = JAOS_SOLVE_NUMERICAL_ERROR;
                return JAOS_OK;
            }
        }
        if (m->cfg.work_limit > 0 && s->work.units >= m->cfg.work_limit) {
            *out = JAOS_SOLVE_WORK_LIMIT;
            return JAOS_OK;
        }
        if (m->cfg.time_limit > 0.0 &&
            jm_monotonic_seconds() - s->started >= m->cfg.time_limit) {
            *out = JAOS_SOLVE_TIME_LIMIT;
            return JAOS_OK;
        }
        if (m->cfg.progress_cb != nullptr) {
            const jaos_progress pr = {
                .iterations = s->iters,
                .work_units = s->work.units,
                .primal_infeasibility = pres,
                .bound = jm_no_bound(m),
            };
            if (m->cfg.progress_cb(&pr, m->cfg.progress_user) ==
                JAOS_CALLBACK_STOP) {
                *out = JAOS_SOLVE_INTERRUPTED;
                return JAOS_OK;
            }
        }
        if (s->iters >= s->iter_cap) {
            jm_set_err(m, "the barrier did not converge in %lld iterations "
                          "(primal %.3e, dual %.3e, gap %.3e): the model may "
                          "be infeasible or unbounded, which the barrier does "
                          "not certify; the dual simplex does",
                       (long long)s->iters, rel_p, rel_d, gap);
            s->near = worst_now <= BARRIER_NEAR_TOL;
            s->handoff = true;
            *out = JAOS_SOLVE_NUMERICAL_ERROR;
            return JAOS_OK;
        }

        double worst = rel_p > rel_d ? rel_p : rel_d;
        if (gap > worst)
            worst = gap;
        if (worst < BARRIER_STALL_DROP * s->best_worst) {
            s->best_worst = worst;
            s->stalled = 0;
        } else if (s->quadratic && ++s->stalled >= BARRIER_STALL_ITERS &&
                   !s->equal_steps) {
            s->equal_steps = true;
            jm_log(m, JAOS_LOG_SUMMARY,
                   "barrier %lld: no progress over %lld iterations; one step "
                   "length for both sides from here",
                   (long long)s->iters, (long long)BARRIER_STALL_ITERS);
        }
        if (s->equal_steps && s->delta == BARRIER_DELTA && !s->delta_locked &&
            rel_p > BARRIER_TOL && rel_p >= rel_d) {
            s->delta = BARRIER_DELTA * BARRIER_STALL_DELTA;
            jm_log(m, JAOS_LOG_DETAIL,
                   "  the rows hold the walk; their regularisation drops to "
                   "%.1e", s->delta);
        }
        for (;;) {
            double reg = BARRIER_REG * (worst < 1.0 ? worst : 1.0);
            if (reg < s->reg_floor)
                reg = s->reg_floor;
            for (int64_t j = 0; j < s->nvar; j++) {
                const uint8_t k = s->kind[j];
                if (k == FIXED) {
                    s->theta[j] = 0.0;
                    continue;
                }
                double inv = (k == 0 && reg < BARRIER_FREE_REG
                                  ? BARRIER_FREE_REG : reg) + s->quad[j];
                if (k & HAS_LO) inv += s->zl[j] / s->w[j];
                if (k & HAS_UP) inv += s->zu[j] / s->v[j];
                if (s->augmented)
                    s->inv[j] = inv;
                s->theta[j] = 1.0 / inv;
            }
            st = s->augmented ? form_aug(s, true) : form_normal(s);
            if (st != JAOS_OK)
                return st;
            const int64_t lost = s->augmented ? s->aug.replaced
                                              : s->chol.replaced;
            if (lost > 0 && s->delta < BARRIER_DELTA) {
                s->delta = BARRIER_DELTA;
                s->delta_locked = true;
                jm_log(m, JAOS_LOG_DETAIL,
                       "  %lld pivots replaced with the rows' regularisation "
                       "dropped; it goes back to %.1e for good",
                       (long long)lost, s->delta);
                continue;
            }
            if (!s->augmented || s->aug.replaced == 0 ||
                s->reg_floor >= BARRIER_REG_MAX)
                break;
            s->reg_floor = s->reg_floor == 0.0
                               ? BARRIER_REG_RETRY
                               : s->reg_floor * BARRIER_REG_GROWTH;
            if (s->reg_floor > BARRIER_REG_MAX)
                s->reg_floor = BARRIER_REG_MAX;
            jm_log(m, JAOS_LOG_DETAIL,
                   "  %lld pivots replaced; refactoring with a "
                   "regularisation of %.1e",
                   (long long)s->aug.replaced, s->reg_floor);
        }
        s->factored = !s->augmented;

        complementarity(s, 0.0, false);
        direction(s, s->dwa, s->dva, s->dzla, s->dzua);
        double ap, ad;
        step_lengths(s, s->dwa, s->dva, s->dzla, s->dzua, &ap, &ad);
        double prod = 0.0;
        for (int64_t j = 0; j < s->nvar; j++) {
            const uint8_t k = s->kind[j];
            if (k == FIXED)
                continue;
            if (k & HAS_LO)
                prod += (s->w[j] + ap * s->dwa[j]) * (s->zl[j] + ad * s->dzla[j]);
            if (k & HAS_UP)
                prod += (s->v[j] + ap * s->dva[j]) * (s->zu[j] + ad * s->dzua[j]);
        }
        const double mu_aff = s->bounded > 0 ? prod / (double)s->bounded : 0.0;
        double sig = mu > 0.0 ? mu_aff / mu : 0.0;
        sig = sig * sig * sig;
        if (sig > 1.0) sig = 1.0;
        if (sig < 0.0) sig = 0.0;
        if (s->equal_steps && sig < BARRIER_STALL_SIGMA)
            sig = BARRIER_STALL_SIGMA;

        complementarity(s, sig * mu, true);
        direction(s, s->dw, s->dv, s->dzl, s->dzu);
        step_lengths(s, s->dw, s->dv, s->dzl, s->dzu, &ap, &ad);
        ap *= BARRIER_STEP;
        ad *= BARRIER_STEP;
        if (ap > 1.0) ap = 1.0;
        if (ad > 1.0) ad = 1.0;
        if (s->equal_steps)
            ap = ad = ap < ad ? ap : ad;

        jm_log(m, JAOS_LOG_DETAIL, "  step %.3e/%.3e, sigma %.3e", ap, ad, sig);

        for (int64_t j = 0; j < s->nvar; j++) {
            const uint8_t k = s->kind[j];
            if (k == FIXED)
                continue;
            s->z[j] += ap * s->dz[j];
            if (k & HAS_LO) { s->w[j] += ap * s->dw[j]; s->zl[j] += ad * s->dzl[j]; }
            if (k & HAS_UP) { s->v[j] += ap * s->dv[j]; s->zu[j] += ad * s->dzu[j]; }
        }
        for (int64_t i = 0; i < s->nrow; i++)
            s->y[i] += ad * s->dy[i];
        jm_work_add(&s->work, (2 * s->nvar + s->nrow) * JM_WORK_NONZERO);
        s->iters++;
    }
}

typedef struct {
    double score;
    int64_t index;
} ranked;

static int by_score(const void *a, const void *b)
{
    const ranked *x = a, *y = b;
    if (x->score != y->score)
        return x->score > y->score ? -1 : 1;
    return x->index < y->index ? -1 : x->index > y->index;
}

jaos_status jm_crash_basis(jaos_model *m, const uint8_t *kind,
                           const double *w, const double *v,
                           const double *zl, const double *zu,
                           const double *av, jm_work *work)
{
    const int64_t nv = m->num_col + m->num_row, nr = m->num_row;
    const int64_t ncol = m->num_col;
    ranked *order = jm_alloc_array(nv > 0 ? nv : 1, sizeof *order);
    jaos_basis_status *want = jm_alloc_array(nv > 0 ? nv : 1, sizeof *want);
    int64_t *basis = jm_alloc_array(nr > 0 ? nr : 1, sizeof *basis);
    int64_t *bs = jm_alloc_array(nr + 1, sizeof *bs);
    int64_t *bi = jm_alloc_array(m->num_nz + nr + 1, sizeof *bi);
    double *bv = jm_alloc_array(m->num_nz + nr + 1, sizeof *bv);
    bool *covered = jm_calloc_array(nr > 0 ? nr : 1, sizeof *covered);
    bool *used = jm_calloc_array(nr > 0 ? nr : 1, sizeof *used);
    jm_lu lu;
    jm_lu_init(&lu);
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (!order || !want || !basis || !bs || !bi || !bv || !covered || !used)
        goto done;

    for (int64_t j = 0; j < nv; j++) {
        const uint8_t k = kind[j];
        double sc;
        if (k == FIXED)
            sc = -1.0;
        else if (k == 0)
            sc = 2.0;
        else {
            double pd = HUGE_VAL, dd = 0.0;
            if (k & HAS_LO) { pd = w[j]; dd = zl[j]; }
            if (k & HAS_UP) {
                if (v[j] < pd) pd = v[j];
                if (zu[j] > dd) dd = zu[j];
            }
            sc = pd + dd > 0.0 ? pd / (pd + dd) : 0.5;
        }
        order[j].score = sc;
        order[j].index = j;
    }
    qsort(order, (size_t)nv, sizeof *order, by_score);
    {
        int64_t bits = 0;
        for (int64_t t = nv; t > 1; t >>= 1)
            bits++;
        jm_work_add(work, nv * (bits + 2) * JM_WORK_NONZERO);
    }

    for (int64_t j = 0; j < nv; j++) {
        const uint8_t k = kind[j];
        if (k == 0)
            want[j] = JAOS_BASIS_FREE;
        else if (k == HAS_UP)
            want[j] = JAOS_BASIS_AT_UPPER;
        else if (k == (HAS_LO | HAS_UP) && v[j] < w[j])
            want[j] = JAOS_BASIS_AT_UPPER;
        else
            want[j] = JAOS_BASIS_AT_LOWER;
    }
    for (int64_t q = 0; q < nr && q < nv; q++) {
        basis[q] = order[q].index;
        want[basis[q]] = JAOS_BASIS_BASIC;
    }

    for (int attempt = 0; attempt < 4 && nr > 0; attempt++) {
        int64_t p = 0;
        for (int64_t q = 0; q < nr; q++) {
            bs[q] = p;
            const int64_t var = basis[q];
            if (var < ncol) {
                for (int64_t k = m->a_start[var]; k < m->a_start[var + 1]; k++) {
                    bi[p] = m->a_index[k];
                    bv[p] = av[k];
                    p++;
                }
            } else {
                bi[p] = var - ncol;
                bv[p] = -1.0;
                p++;
            }
        }
        bs[nr] = p;
        st = jm_lu_factor(&lu, nr, bs, bi, bv, LU_PIVOT_TOL, work);
        if (st != JAOS_OK)
            goto done;
        if (lu.rank == nr)
            break;
        memset(covered, 0, (size_t)nr * sizeof *covered);
        memset(used, 0, (size_t)nr * sizeof *used);
        for (int64_t k = 0; k < lu.rank; k++) {
            covered[lu.perm_row[k]] = true;
            used[lu.perm_col[k]] = true;
        }
        int64_t i = 0;
        for (int64_t q = 0; q < nr; q++) {
            if (used[q])
                continue;
            while (i < nr && (covered[i] || want[ncol + i] == JAOS_BASIS_BASIC))
                i++;
            if (i >= nr)
                break;
            const int64_t leaving = basis[q];
            want[leaving] = kind[leaving] == 0 ? JAOS_BASIS_FREE
                            : (kind[leaving] == HAS_UP ? JAOS_BASIS_AT_UPPER
                                                       : JAOS_BASIS_AT_LOWER);
            basis[q] = ncol + i;
            want[ncol + i] = JAOS_BASIS_BASIC;
            i++;
        }
        jm_work_add(work, 2 * nr * JM_WORK_NONZERO);
    }

    st = jm_model_ensure_solution_arrays(m);
    if (st != JAOS_OK)
        goto done;
    for (int64_t j = 0; j < m->num_col; j++)
        m->sol_col_status[j] = want[j];
    for (int64_t i = 0; i < m->num_row; i++)
        m->sol_row_status[i] = want[m->num_col + i];
    st = jm_model_remember_basis(m);
    int64_t structural = 0;
    for (int64_t q = 0; q < nr; q++)
        structural += basis[q] < ncol;
    jm_log(m, JAOS_LOG_DETAIL,
           "crossover: %lld of %lld basics are structural, the guess "
           "factored at rank %lld",
           (long long)structural, (long long)nr, (long long)lu.rank);

done:
    jm_lu_free(&lu);
    free(order);  free(want);  free(basis);
    free(bs);     free(bi);    free(bv);
    free(covered); free(used);
    return st;
}

static jaos_status crash_basis(bx *s)
{
    return jm_crash_basis(s->m, s->kind, s->w, s->v, s->zl, s->zu, s->av,
                          &s->work);
}

static void push_column(const bx *s, int64_t v, double *col, jm_work *w)
{
    const jaos_model *m = s->m;
    if (v < s->ncol) {
        for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
            col[m->a_index[k]] += s->av[k];
        jm_work_add(w, (m->a_start[v + 1] - m->a_start[v]) * JM_WORK_NONZERO);
    } else {
        col[v - s->ncol] -= 1.0;
        jm_work_add(w, JM_WORK_NONZERO);
    }
}

static jaos_status push_factor(bx *s, const int64_t *basis, jm_lu *lu,
                               int64_t *bs, int64_t *bi, double *bv)
{
    const jaos_model *m = s->m;
    int64_t p = 0;
    for (int64_t q = 0; q < s->nrow; q++) {
        bs[q] = p;
        const int64_t v = basis[q];
        if (v < s->ncol) {
            for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++) {
                bi[p] = m->a_index[k];
                bv[p] = s->av[k];
                p++;
            }
        } else {
            bi[p] = v - s->ncol;
            bv[p] = -1.0;
            p++;
        }
    }
    bs[s->nrow] = p;
    jm_lu_free(lu);
    jm_lu_init(lu);
    jaos_status st = jm_lu_factor(lu, s->nrow, bs, bi, bv, LU_PIVOT_TOL,
                                  &s->work);
    if (st == JAOS_OK && lu->rank < s->nrow)
        st = JAOS_ERR_NUMERICAL;
    return st;
}

static jaos_status push_basis(bx *s, bool *pushed)
{
    jaos_model *m = s->m;
    const int64_t nr = s->nrow, nc = s->ncol, nv = s->nvar;
    *pushed = false;
    if (nr == 0)
        return JAOS_OK;
    int64_t *basis = jm_alloc_array(nr, sizeof *basis);
    int64_t *where = jm_alloc_array(nv, sizeof *where);
    int8_t *side = jm_calloc_array(nv, sizeof *side);
    double *x = jm_alloc_array(nv, sizeof *x);
    double *raw = jm_alloc_array(nr, sizeof *raw);
    double *alpha = jm_alloc_array(nr, sizeof *alpha);
    int64_t *bs = jm_alloc_array(nr + 1, sizeof *bs);
    int64_t *bi = jm_alloc_array(m->num_nz + nr + 1, sizeof *bi);
    double *bv = jm_alloc_array(m->num_nz + nr + 1, sizeof *bv);
    jm_lu lu;
    jm_lu_init(&lu);
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (!basis || !where || !side || !x || !raw || !alpha || !bs || !bi ||
        !bv)
        goto out;

    int64_t q = 0;
    for (int64_t v = 0; v < nv; v++) {
        const jaos_basis_status b = v < nc ? m->sol_col_status[v]
                                           : m->sol_row_status[v - nc];
        where[v] = -1;
        if (b == JAOS_BASIS_BASIC) {
            if (q == nr) {
                jm_log(m, JAOS_LOG_DETAIL,
                       "crossover: the guess has more basics than %lld rows, "
                       "so it stands", (long long)nr);
                st = JAOS_OK;
                goto out;
            }
            basis[q] = v;
            where[v] = q++;
        }
    }
    if (q != nr) {
        jm_log(m, JAOS_LOG_DETAIL,
               "crossover: the guess has %lld basics for %lld rows, so it "
               "stands", (long long)q, (long long)nr);
        st = JAOS_OK;
        goto out;
    }

    for (int64_t v = 0; v < nv; v++) {
        x[v] = s->z[v];
        if (where[v] >= 0)
            continue;
        const double lo = s->lo[v], up = s->up[v];
        const double snap_lo = CROSS_PUSH_SNAP * (1.0 + fabs(lo));
        const double snap_up = CROSS_PUSH_SNAP * (1.0 + fabs(up));
        if (s->kind[v] == FIXED) {
            x[v] = lo;
            side[v] = -1;
        } else if (isfinite(lo) && x[v] - lo <= snap_lo) {
            x[v] = lo;
            side[v] = -1;
        } else if (isfinite(up) && up - x[v] <= snap_up) {
            x[v] = up;
            side[v] = 1;
        } else if (!isfinite(lo) && !isfinite(up) && x[v] == 0.0) {
            side[v] = 2;
        }
    }

    st = push_factor(s, basis, &lu, bs, bi, bv);
    if (st != JAOS_OK) {
        jm_log(m, JAOS_LOG_DETAIL,
               "crossover: the guess factored at rank %lld of %lld, so it "
               "stands", (long long)lu.rank, (long long)nr);
        st = st == JAOS_ERR_NUMERICAL ? JAOS_OK : st;
        goto out;
    }

    memset(raw, 0, (size_t)nr * sizeof *raw);
    for (int64_t v = 0; v < nv; v++) {
        if (where[v] >= 0 || x[v] == 0.0)
            continue;
        const double xv = x[v];
        if (v < nc) {
            for (int64_t k = m->a_start[v]; k < m->a_start[v + 1]; k++)
                raw[m->a_index[k]] -= s->av[k] * xv;
        } else {
            raw[v - nc] += xv;
        }
    }
    jm_work_add(&s->work, m->num_nz + nv);
    jm_lu_ftran(&lu, raw, &s->work);
    for (int64_t k = 0; k < nr; k++)
        x[basis[k]] = raw[k];

    int64_t left = 0, pivots = 0;
    for (int64_t v = 0; v < nv; v++) {
        if (where[v] >= 0 || side[v] != 0)
            continue;
        const double lo = s->lo[v], up = s->up[v];
        double sgn, tmax;
        if (isfinite(lo) && (!isfinite(up) || x[v] - lo <= up - x[v])) {
            sgn = -1.0;
            tmax = x[v] - lo;
        } else if (isfinite(up)) {
            sgn = 1.0;
            tmax = up - x[v];
        } else {
            sgn = x[v] > 0.0 ? -1.0 : 1.0;
            tmax = INFINITY;
        }
        if (tmax < 0.0)
            tmax = 0.0;

        memset(raw, 0, (size_t)nr * sizeof *raw);
        push_column(s, v, raw, &s->work);
        memcpy(alpha, raw, (size_t)nr * sizeof *alpha);
        jm_lu_ftran(&lu, alpha, &s->work);
        double amax = 0.0;
        for (int64_t k = 0; k < nr; k++)
            if (fabs(alpha[k]) > amax)
                amax = fabs(alpha[k]);
        jm_work_add(&s->work, 2 * nr);

        double t1 = tmax;
        for (int64_t k = 0; k < nr; k++) {
            const double a = alpha[k];
            if (fabs(a) <= CROSS_PUSH_PIVOT * amax || a == 0.0)
                continue;
            const int64_t b = basis[k];
            const double rate = -sgn * a;
            double t;
            if (rate < 0.0 && isfinite(s->lo[b]))
                t = (x[b] - s->lo[b] +
                     CROSS_PUSH_FEAS * (1.0 + fabs(s->lo[b]))) / -rate;
            else if (rate > 0.0 && isfinite(s->up[b]))
                t = (s->up[b] - x[b] +
                     CROSS_PUSH_FEAS * (1.0 + fabs(s->up[b]))) / rate;
            else
                continue;
            if (t < t1)
                t1 = t;
        }
        int64_t r = -1;
        double tblock = tmax, rmag = 0.0;
        int8_t rside = 0;
        for (int64_t k = 0; t1 < tmax && k < nr; k++) {
            const double a = alpha[k];
            if (fabs(a) <= CROSS_PUSH_PIVOT * amax || a == 0.0)
                continue;
            const int64_t b = basis[k];
            const double rate = -sgn * a;
            double t;
            int8_t hit;
            if (rate < 0.0 && isfinite(s->lo[b])) {
                t = (x[b] - s->lo[b]) / -rate;
                hit = -1;
            } else if (rate > 0.0 && isfinite(s->up[b])) {
                t = (s->up[b] - x[b]) / rate;
                hit = 1;
            } else {
                continue;
            }
            if (t < 0.0)
                t = 0.0;
            if (t <= t1 && fabs(a) > rmag) {
                tblock = t;
                r = k;
                rmag = fabs(a);
                rside = hit;
            }
        }
        jm_work_add(&s->work, 2 * nr);
        if (r < 0 && !isfinite(tmax)) {
            left++;
            continue;
        }
        const double t = tblock;
        for (int64_t k = 0; k < nr; k++)
            if (alpha[k] != 0.0)
                x[basis[k]] -= sgn * t * alpha[k];
        x[v] += sgn * t;
        if (r < 0) {
            x[v] = sgn < 0.0 ? lo : up;
            side[v] = sgn < 0.0 ? -1 : 1;
            continue;
        }
        const int64_t b = basis[r];
        x[b] = rside < 0 ? s->lo[b] : s->up[b];
        side[b] = rside;
        where[b] = -1;
        basis[r] = v;
        where[v] = r;
        pivots++;
        const jaos_status ust =
            jm_lu_update(&lu, r, raw, CROSS_PUSH_UPDATE_TOL, &s->work);
        if (ust == JAOS_ERR_OUT_OF_MEMORY) {
            st = ust;
            goto out;
        }
        if (ust != JAOS_OK) {
            st = push_factor(s, basis, &lu, bs, bi, bv);
            if (st != JAOS_OK) {
                jm_log(m, JAOS_LOG_DETAIL,
                       "crossover: the push's basis went singular after "
                       "%lld pivots, so the basis guess stands",
                       (long long)pivots);
                st = st == JAOS_ERR_NUMERICAL ? JAOS_OK : st;
                goto out;
            }
        }
    }
    if (left > 0) {
        jm_log(m, JAOS_LOG_DETAIL,
               "crossover: the push left %lld free columns off a bound, "
               "so the basis guess stands", (long long)left);
        st = JAOS_OK;
        goto out;
    }

    for (int64_t v = 0; v < nv; v++) {
        jaos_basis_status b = JAOS_BASIS_BASIC;
        if (where[v] < 0)
            b = side[v] == 2 ? JAOS_BASIS_FREE
                : side[v] > 0 ? JAOS_BASIS_AT_UPPER : JAOS_BASIS_AT_LOWER;
        if (v < nc)
            m->sol_col_status[v] = b;
        else
            m->sol_row_status[v - nc] = b;
    }
    st = jm_model_remember_basis(m);
    *pushed = st == JAOS_OK;
    jm_log(m, JAOS_LOG_DETAIL,
           "crossover: the push moved every column onto a bound with %lld "
           "pivots", (long long)pivots);

out:
    jm_lu_free(&lu);
    free(basis); free(where); free(side); free(x); free(raw); free(alpha);
    free(bs); free(bi); free(bv);
    return st;
}

static void push_rows(bx *s, const double *v, double *t, double *out)
{
    mul_et(s, v, t);
    for (int64_t j = 0; j < s->nvar; j++)
        t[j] = s->kind[j] == FIXED ? 0.0 : s->theta[j] * t[j];
    mul_e(s, t, out);
}

static double push_row_residual(bx *s, const double *z,
                                const double *row_tol, double *r)
{
    mul_e(s, z, r);
    double worst = 0.0;
    for (int64_t i = 0; i < s->nrow; i++) {
        r[i] = s->dec[i] ? 0.0 : -r[i];
        if (fabs(r[i]) / row_tol[i] > worst)
            worst = fabs(r[i]) / row_tol[i];
    }
    return worst;
}

static bool push_wrong(const bx *s, int64_t j, double dj, double thr)
{
    const uint8_t k = s->kind[j];
    const double gap = QP_PUSH_PIN_GAP * s->push_scale;
    if (s->pin[j] == PUSH_LOWER)
        return dj < -thr ||
               (dj < 0.0 && (k & HAS_UP) && -dj * (s->up[j] - s->lo[j]) > gap);
    if (s->pin[j] == PUSH_UPPER)
        return dj > thr ||
               (dj > 0.0 && (k & HAS_LO) && dj * (s->up[j] - s->lo[j]) > gap);
    return false;
}

static int64_t push_signs(bx *s, const double *zn, const double *yn,
                          double *d, double tol_d, double *worst,
                          int64_t *loose, double *gap)
{
    const double *gamma = s->m->col_scale, *rho = s->m->row_scale;
    const int8_t *pin = s->pin;
    mul_et(s, yn, s->tmp);
    const double *qz = grad_q(s, zn);
    int64_t wrong = 0;
    double obj = 0.0, far = 0.0;
    *worst = 0.0;
    *loose = 0;
    for (int64_t j = 0; j < s->nvar; j++) {
        const uint8_t k = s->kind[j];
        const double gq = qz != nullptr ? qz[j] : s->quad[j] * zn[j];
        if (j < s->ncol)
            obj += (s->cost[j] + 0.5 * gq) * zn[j];
        d[j] = k == FIXED ? 0.0 : s->cost[j] + gq - s->tmp[j];
    }
    s->push_scale = 1.0 + fabs(obj);
    for (int64_t j = 0; j < s->nvar; j++) {
        const uint8_t k = s->kind[j];
        if (k == FIXED)
            continue;
        const double thr_user = j < s->ncol
                                    ? QP_PUSH_USER_TOL * gamma[j]
                                    : QP_PUSH_USER_TOL / rho[j - s->ncol];
        const double thr = thr_user < tol_d ? thr_user : tol_d;
        if (pin[j] == PUSH_FREE) {
            if (fabs(d[j]) > thr)
                (*loose)++;
            const double room = d[j] > 0.0
                ? ((k & HAS_LO) ? zn[j] - s->lo[j] : 0.0)
                : ((k & HAS_UP) ? s->up[j] - zn[j] : 0.0);
            if (room > 0.0)
                far += fabs(d[j]) * room;
        } else if (push_wrong(s, j, d[j], thr)) {
            wrong++;
            if (fabs(d[j]) > *worst)
                *worst = fabs(d[j]);
        }
    }
    *gap = far / (1.0 + fabs(obj));
    jm_work_add(&s->work, 2 * s->nvar * JM_WORK_NONZERO);
    return wrong;
}

static void push_snap(bx *s, double *yn)
{
    const jaos_model *m = s->m;
    for (int64_t i = 0; i < s->nrow; i++) {
        const int64_t j = s->ncol + i;
        if (s->kind[j] != FIXED && s->pin[j] == PUSH_FREE)
            yn[i] = 0.0;
    }
    for (int64_t j = 0; j < s->ncol; j++) {
        const int64_t p = m->a_start[j];
        if (s->kind[j] == FIXED || s->pin[j] != PUSH_FREE ||
            m->a_start[j + 1] != p + 1 || s->quad[j] != 0.0 ||
            (s->qnz > 0 && (s->qs[j + 1] > s->qs[j] ||
                            s->qt_start[j + 1] > s->qt_start[j])))
            continue;
        const int64_t i = m->a_index[p], sl = s->ncol + i;
        if (s->kind[sl] != FIXED && s->pin[sl] == PUSH_FREE)
            continue;
        yn[i] = s->cost[j] / s->av[p];
    }
    jm_work_add(&s->work, (s->nrow + s->ncol) * JM_WORK_NONZERO);
}

static jaos_status push_polish(bx *s, double *zn, double *yn, double *d,
                               const double *row_tol, const double *col_tol,
                               double tol_d, int64_t round)
{
    const int64_t nv = s->nvar, nr = s->nrow;
    double *r = jm_alloc_array(nr > 0 ? nr : 1, sizeof *r);
    double *zv = jm_alloc_array(nr > 0 ? nr : 1, sizeof *zv);
    double *p = jm_alloc_array(nr > 0 ? nr : 1, sizeof *p);
    double *ap = jm_alloc_array(nr > 0 ? nr : 1, sizeof *ap);
    double *y = jm_calloc_array(nr > 0 ? nr : 1, sizeof *y);
    double *t = jm_alloc_array(nv > 0 ? nv : 1, sizeof *t);
    double *zc = jm_alloc_array(nv > 0 ? nv : 1, sizeof *zc);
    double *dc = jm_alloc_array(nv > 0 ? nv : 1, sizeof *dc);
    if (r == nullptr || zv == nullptr || p == nullptr || ap == nullptr ||
        y == nullptr || t == nullptr || zc == nullptr || dc == nullptr) {
        free(r); free(zv); free(p); free(ap); free(y); free(t); free(zc);
        free(dc);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    double before = 0.0;
    for (int64_t i = 0; i < nr; i++) {
        r[i] = s->dec[i] ? 0.0 : -s->rp[i];
        if (fabs(r[i]) / row_tol[i] > before)
            before = fabs(r[i]) / row_tol[i];
    }
    if (before > 0.01) {
        memcpy(zv, r, (size_t)nr * sizeof *zv);
        solve_normal(s, zv);
        double rz = 0.0;
        for (int64_t i = 0; i < nr; i++) {
            if (s->dec[i])
                zv[i] = 0.0;
            p[i] = zv[i];
            rz += r[i] * zv[i];
        }
        double rres = before;
        int64_t it = 0;
        for (; it < QP_PUSH_CG && rres > 0.01 && rz > 0.0; it++) {
            push_rows(s, p, t, ap);
            double pap = 0.0;
            for (int64_t i = 0; i < nr; i++) {
                if (s->dec[i])
                    ap[i] = 0.0;
                pap += p[i] * ap[i];
            }
            if (!(pap > 0.0))
                break;
            const double alpha = rz / pap;
            rres = 0.0;
            for (int64_t i = 0; i < nr; i++) {
                y[i] += alpha * p[i];
                r[i] -= alpha * ap[i];
                if (fabs(r[i]) / row_tol[i] > rres)
                    rres = fabs(r[i]) / row_tol[i];
            }
            memcpy(zv, r, (size_t)nr * sizeof *zv);
            solve_normal(s, zv);
            double rz_new = 0.0;
            for (int64_t i = 0; i < nr; i++) {
                if (s->dec[i])
                    zv[i] = 0.0;
                rz_new += r[i] * zv[i];
            }
            const double beta = rz_new / rz;
            rz = rz_new;
            for (int64_t i = 0; i < nr; i++)
                p[i] = zv[i] + beta * p[i];
            jm_work_add(&s->work, 6 * nr * JM_WORK_NONZERO);
        }
        mul_et(s, y, t);
        bool inside = true;
        for (int64_t j = 0; j < nv; j++) {
            const uint8_t k = s->kind[j];
            zc[j] = zn[j];
            if (k == FIXED || s->pin[j] != PUSH_FREE)
                continue;
            zc[j] += s->theta[j] * t[j];
            inside = inside && isfinite(zc[j]) &&
                     !((k & HAS_LO) && zc[j] < s->lo[j] - col_tol[j]) &&
                     !((k & HAS_UP) && zc[j] > s->up[j] + col_tol[j]);
        }
        const double after = push_row_residual(s, zc, row_tol, r);
        for (int64_t i = 0; i < nr; i++)
            y[i] += yn[i];
        double worst = 0.0, gap = 0.0;
        int64_t loose = 0, wrong = 0;
        const bool closer = inside && isfinite(after) && after < before;
        if (closer)
            wrong = push_signs(s, zc, y, dc, tol_d, &worst, &loose, &gap);
        const bool kept = closer && wrong == 0 && loose == 0;
        if (kept) {
            memcpy(zn, zc, (size_t)nv * sizeof *zn);
            memcpy(yn, y, (size_t)nr * sizeof *yn);
            memcpy(d, dc, (size_t)nv * sizeof *d);
        }
        jm_log(s->m, JAOS_LOG_DETAIL,
               "  push round %lld: conjugate gradients take the rows from "
               "%.3e to %.3e of their tolerance in %lld steps, %lld wrong "
               "signs and %lld free reduced costs after, %s",
               (long long)round, before, after, (long long)it,
               (long long)wrong, (long long)loose, kept ? "kept" : "refused");
    }
    free(r); free(zv); free(p); free(ap); free(y); free(t); free(zc); free(dc);
    return JAOS_OK;
}

static bool bx_passes(jaos_model *m, jaos_check_report *ck)
{
    return jaos_check_solution(m, m->sol_col, m->sol_dual,
                               jm_primal_tolerance(m), ck) == JAOS_OK &&
           ck->primal_feasible && ck->dual_feasible;
}

static bool bx_holds(jaos_model *m, jaos_check_report *ck, bool pushed)
{
    *ck = (jaos_check_report){};
    if (jaos_check_solution(m, m->sol_col, m->sol_dual,
                            jm_primal_tolerance(m), ck) != JAOS_OK)
        return false;
    return ck->primal_feasible && (ck->dual_feasible || pushed);
}

static double bx_polish_rows(bx *s, const double *zt, const double *row_tol,
                             const bool *dec, double *r)
{
    mul_e(s, zt, r);
    double worst = 0.0;
    for (int64_t i = 0; i < s->nrow; i++) {
        r[i] = dec[i] ? 0.0 : -r[i];
        if (fabs(r[i]) / row_tol[i] > worst)
            worst = fabs(r[i]) / row_tol[i];
    }
    return worst;
}

static int64_t bx_free_broken_rows(bx *s, double *zt, int8_t *pin)
{
    const jaos_model *m = s->m;
    int64_t freed = 0;
    for (int64_t round = 0; round < s->nrow; round++) {
        mul_e(s, zt, s->rp);
        int64_t now = 0;
        for (int64_t i = 0; i < s->nrow; i++) {
            const int64_t sl = s->ncol + i;
            if (s->kind[sl] != FIXED && pin[sl] == PUSH_FREE)
                continue;
            double traffic = 1.0;
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
                const int64_t j = m->ar_index[p];
                traffic += fabs(m->ar_value[p] * m->col_scale[j] * zt[j]);
            }
            if (!(fabs(s->rp[i]) >
                  QP_PUSH_USER_TOL * m->row_scale[i] * traffic))
                continue;
            int64_t pick = -1;
            double far = 0.0;
            if (s->kind[sl] != FIXED && fabs(zt[sl] - s->z[sl]) > far) {
                far = fabs(zt[sl] - s->z[sl]);
                pick = sl;
            }
            bool open = false;
            for (int64_t p = m->ar_start[i]; !open && p < m->ar_start[i + 1];
                 p++) {
                const int64_t j = m->ar_index[p];
                if (s->kind[j] == FIXED)
                    continue;
                open = pin[j] == PUSH_FREE;
                if (!open && fabs(zt[j] - s->z[j]) > far) {
                    far = fabs(zt[j] - s->z[j]);
                    pick = j;
                }
            }
            if (open || pick < 0)
                continue;
            pin[pick] = PUSH_FREE;
            zt[pick] = s->z[pick];
            now++;
        }
        jm_work_add(&s->work, (2 * m->num_nz + s->nrow) * JM_WORK_NONZERO);
        freed += now;
        if (now == 0)
            break;
    }
    return freed;
}

static bool bx_drop_dual_shift(bx *s)
{
    const int64_t nv = s->nvar, nr = s->nrow;
    if (s->augmented || nr == 0)
        return false;
    double *v = jm_alloc_array(nr, sizeof *v);
    double *t = jm_alloc_array(nv > 0 ? nv : 1, sizeof *t);
    if (v == nullptr || t == nullptr) {
        free(v);
        free(t);
        return false;
    }
    for (int64_t j = 0; j < nv; j++)
        s->theta[j] = s->kind[j] == FIXED ? 0.0 : 1.0;
    const double delta = s->delta;
    const int8_t *pin = s->pin;
    bool *dec = s->dec;
    s->pin = nullptr;
    s->dec = nullptr;
    s->delta = QP_PUSH_DELTA;
    bool dropped = false;
    if (form_normal(s) == JAOS_OK) {
        memcpy(v, s->y, (size_t)nr * sizeof *v);
        bx_null_part(s, v);
        mul_et(s, v, t);
        double worst = 0.0, big = 0.0;
        for (int64_t j = 0; j < s->ncol; j++)
            if (s->kind[j] != FIXED && fabs(t[j]) > worst)
                worst = fabs(t[j]);
        for (int64_t i = 0; i < nr; i++) {
            if (s->kind[s->ncol + i] != FIXED && fabs(v[i]) > worst)
                worst = fabs(v[i]);
            if (fabs(v[i]) > big)
                big = fabs(v[i]);
        }
        dropped = big > 0.0 && worst <= QP_PUSH_TOL * big;
        if (dropped)
            for (int64_t i = 0; i < nr; i++)
                s->y[i] -= v[i];
        jm_work_add(&s->work, (4 * nr + nv) * JM_WORK_NONZERO);
    }
    s->delta = delta;
    s->pin = pin;
    s->dec = dec;
    free(v);
    free(t);
    return dropped;
}

static jaos_status bx_polish(bx *s, bool free_rows, bool *done)
{
    const jaos_model *m = s->m;
    const int64_t nv = s->nvar, nr = s->nrow;
    *done = false;
    if (s->augmented)
        return JAOS_OK;
    double *zt = jm_alloc_array(nv > 0 ? nv : 1, sizeof *zt);
    double *t = jm_alloc_array(nv > 0 ? nv : 1, sizeof *t);
    double *r = jm_alloc_array(nr > 0 ? nr : 1, sizeof *r);
    double *row_tol = jm_alloc_array(nr > 0 ? nr : 1, sizeof *row_tol);
    bool *dec = jm_calloc_array(nr > 0 ? nr : 1, sizeof *dec);
    int8_t *held = jm_calloc_array(nv > 0 ? nv : 1, sizeof *held);
    double *ys = jm_alloc_array(nr > 0 ? nr : 1, sizeof *ys);
    const double delta = s->delta;
    int64_t nheld = 0;
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (zt == nullptr || t == nullptr || r == nullptr || row_tol == nullptr ||
        dec == nullptr || held == nullptr || ys == nullptr)
        goto out;
    for (int64_t j = 0; j < nv; j++) {
        const uint8_t k = s->kind[j];
        zt[j] = s->z[j];
        if (k == FIXED)
            continue;
        const bool at_lo = (k & HAS_LO) && s->w[j] < s->zl[j];
        const bool at_up = (k & HAS_UP) && s->v[j] < s->zu[j];
        if (at_lo && (!at_up || s->w[j] <= s->v[j])) {
            zt[j] = s->lo[j];
            held[j] = PUSH_LOWER;
        } else if (at_up) {
            zt[j] = s->up[j];
            held[j] = PUSH_UPPER;
        }
    }
    const double tol_p = QP_PUSH_TOL * (1.0 + s->norm_b);
    for (int64_t i = 0; i < nr; i++)
        row_tol[i] = 1.0;
    for (int64_t j = 0; j < s->ncol; j++) {
        const double xj = fabs(m->col_scale[j] * zt[j]);
        for (int64_t q = m->a_start[j]; q < m->a_start[j + 1]; q++)
            row_tol[m->a_index[q]] += fabs(m->a_value[q]) * xj;
    }
    for (int64_t i = 0; i < nr; i++) {
        const double traffic = m->row_scale[i] * row_tol[i];
        const double user = QP_PUSH_USER_TOL * traffic;
        row_tol[i] = user < tol_p ? user : tol_p;
        if (row_tol[i] < QP_PUSH_ROUND * traffic)
            row_tol[i] = QP_PUSH_ROUND * traffic;
    }
    if (free_rows && bx_free_broken_rows(s, zt, held) == 0) {
        st = JAOS_OK;
        goto out;
    }
    for (int64_t j = 0; j < nv; j++) {
        const uint8_t k = s->kind[j];
        if (k == FIXED) {
            s->theta[j] = 0.0;
            continue;
        }
        if (held[j]) {
            nheld++;
            s->theta[j] = s->dense[j] ? QP_PUSH_DENSE_THETA : 0.0;
            continue;
        }
        double inv = s->quad[j] + QP_PUSH_REG;
        if (k & HAS_LO) inv += s->zl[j] / s->w[j];
        if (k & HAS_UP) inv += s->zu[j] / s->v[j];
        s->theta[j] = 1.0 / inv;
    }
    for (int64_t i = 0; i < nr; i++) {
        bool any = s->kind[s->ncol + i] != FIXED && !held[s->ncol + i];
        for (int64_t q = m->ar_start[i]; !any && q < m->ar_start[i + 1]; q++) {
            const int64_t j = m->ar_index[q];
            any = s->kind[j] != FIXED && !held[j];
        }
        dec[i] = !any;
    }
    jm_work_add(&s->work, (m->num_nz + nv + nr) * JM_WORK_NONZERO);
    s->dec = dec;
    s->delta = QP_PUSH_DELTA;
    st = form_normal(s);
    s->delta = delta;
    s->dec = nullptr;
    if (st != JAOS_OK)
        goto out;
    const double before = bx_polish_rows(s, zt, row_tol, dec, r);
    double after = before;
    int64_t pass = 0;
    for (; pass < QP_PUSH_REFINE && after > 0.01; pass++) {
        solve_normal(s, r);
        for (int64_t i = 0; i < nr; i++)
            if (dec[i])
                r[i] = 0.0;
        mul_et(s, r, t);
        for (int64_t j = 0; j < nv; j++)
            if (s->kind[j] != FIXED && !held[j])
                zt[j] += s->theta[j] * t[j];
        jm_work_add(&s->work, 2 * nv * JM_WORK_NONZERO);
        after = bx_polish_rows(s, zt, row_tol, dec, r);
    }
    memcpy(ys, s->y, (size_t)nr * sizeof *ys);
    for (int64_t q = 0; q < QP_PUSH_REFINE; q++) {
        mul_et(s, ys, t);
        const double *qz = grad_q(s, zt);
        for (int64_t j = 0; j < nv; j++) {
            if (s->kind[j] == FIXED || held[j]) {
                t[j] = 0.0;
                continue;
            }
            const double gq = qz != nullptr ? qz[j] : s->quad[j] * zt[j];
            t[j] = s->theta[j] * (s->cost[j] + gq - t[j]);
        }
        mul_e(s, t, r);
        for (int64_t i = 0; i < nr; i++)
            if (dec[i])
                r[i] = 0.0;
        solve_normal(s, r);
        for (int64_t i = 0; i < nr; i++)
            if (!dec[i])
                ys[i] += r[i];
        jm_work_add(&s->work, 2 * nv * JM_WORK_NONZERO);
    }
    bool inside = true;
    for (int64_t j = 0; j < nv && inside; j++) {
        const uint8_t k = s->kind[j];
        const double tol_c = j < s->ncol ? QP_PUSH_USER_TOL / m->col_scale[j]
                                         : QP_PUSH_USER_TOL * m->row_scale[j - s->ncol];
        inside = isfinite(zt[j]) &&
                 !((k & HAS_LO) && zt[j] < s->lo[j] - tol_c) &&
                 !((k & HAS_UP) && zt[j] > s->up[j] + tol_c);
    }
    jm_log(m, JAOS_LOG_DETAIL,
           "  polish: %lld columns set on the bound the barrier reads them "
           "at; the rows go from %.3e to %.3e of their tolerance in %lld "
           "passes, %s", (long long)nheld, before, after, (long long)pass,
           inside && after <= 1.0 ? "kept" : "refused");
    if (inside && after <= 1.0) {
        memcpy(s->z, zt, (size_t)nv * sizeof *zt);
        memcpy(s->y, ys, (size_t)nr * sizeof *ys);
        *done = true;
    }
    st = JAOS_OK;
out:
    free(zt); free(t); free(r); free(row_tol); free(dec); free(held);
    free(ys);
    return st;
}

static void bx_walk_point(bx *s, bool save)
{
    const int64_t nv = s->nvar, nr = s->nrow;
    double *const v[5] = {s->z, s->w, s->v, s->zl, s->zu};
    for (int k = 0; k < 5; k++) {
        if (save)
            memcpy(s->walk_point + k * nv, v[k], (size_t)nv * sizeof *v[k]);
        else
            memcpy(v[k], s->walk_point + k * nv, (size_t)nv * sizeof *v[k]);
    }
    if (save)
        memcpy(s->walk_point + 5 * nv, s->y, (size_t)nr * sizeof *s->y);
    else
        memcpy(s->y, s->walk_point + 5 * nv, (size_t)nr * sizeof *s->y);
}

static jaos_status qp_push(bx *s)
{
    const jaos_model *m = s->m;
    const int64_t nv = s->nvar, nr = s->nrow;
    if (!s->pushed) {
        if (s->walk_point == nullptr)
            s->walk_point = jm_alloc_array(5 * nv + nr + 1, sizeof *s->walk_point);
        if (s->walk_point != nullptr) {
            bx_walk_point(s, true);
            s->walk_kept = true;
        }
    }
    int8_t *pin = jm_alloc_array(nv > 0 ? nv : 1, sizeof *pin);
    double *zn = jm_alloc_array(nv > 0 ? nv : 1, sizeof *zn);
    double *yn = jm_alloc_array(nr > 0 ? nr : 1, sizeof *yn);
    double *d = jm_calloc_array(nv > 0 ? nv : 1, sizeof *d);
    bool *dec = jm_calloc_array(nr > 0 ? nr : 1, sizeof *dec);
    double *rt2 = jm_alloc_array(nv > 0 ? nv : 1, sizeof *rt2);
    double *rp2 = jm_alloc_array(nr > 0 ? nr : 1, sizeof *rp2);
    double *dz2 = jm_alloc_array(nv > 0 ? nv : 1, sizeof *dz2);
    double *dy2 = jm_alloc_array(nr > 0 ? nr : 1, sizeof *dy2);
    double *row_tol = jm_alloc_array(nr > 0 ? nr : 1, sizeof *row_tol);
    double *col_tol = jm_alloc_array(nv > 0 ? nv : 1, sizeof *col_tol);
    int8_t *once = jm_calloc_array(nv > 0 ? nv : 1, sizeof *once);
    if (pin == nullptr || zn == nullptr || yn == nullptr || d == nullptr ||
        dec == nullptr || rt2 == nullptr || rp2 == nullptr ||
        dz2 == nullptr || dy2 == nullptr || row_tol == nullptr ||
        col_tol == nullptr || once == nullptr) {
        free(once);
        free(pin);
        free(zn);
        free(yn);
        free(d);
        free(dec);
        free(rt2);
        free(rp2);
        free(dz2);
        free(dy2);
        free(row_tol);
        free(col_tol);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    s->pin = pin;
    s->dec = dec;
    jaos_status st = JAOS_OK;
    memcpy(zn, s->z, (size_t)nv * sizeof *zn);
    memcpy(yn, s->y, (size_t)nr * sizeof *yn);
    int64_t pinned = 0;
    for (int64_t j = 0; j < nv; j++) {
        const uint8_t k = s->kind[j];
        pin[j] = PUSH_FREE;
        if (k == FIXED || k == 0)
            continue;
        const double near = s->push_plain
            ? -1.0 : QP_PUSH_NEAR * (1.0 + s->norm_b);
        const double margin = s->push_margin ? QP_PUSH_MARGIN : 1.0;
        const bool at_lo = (k & HAS_LO) &&
                           (s->w[j] * margin < s->zl[j] ||
                            (s->w[j] <= near &&
                             s->zl[j] >= QP_PUSH_NEAR * s->w[j]));
        const bool at_up = (k & HAS_UP) &&
                           (s->v[j] * margin < s->zu[j] ||
                            (s->v[j] <= near &&
                             s->zu[j] >= QP_PUSH_NEAR * s->v[j]));
        if (at_lo && (!at_up || s->w[j] <= s->v[j]))
            pin[j] = PUSH_LOWER;
        else if (at_up)
            pin[j] = PUSH_UPPER;
        if (pin[j] != PUSH_FREE)
            pinned++;
    }
    const double tol_p = QP_PUSH_TOL * (1.0 + s->norm_b);
    const double tol_d = QP_PUSH_TOL * (1.0 + s->norm_c);
    for (int64_t i = 0; i < nr; i++)
        row_tol[i] = 1.0;
    for (int64_t j = 0; j < s->ncol; j++) {
        const double xj = fabs(m->col_scale[j] * s->z[j]);
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            row_tol[m->a_index[p]] += fabs(m->a_value[p]) * xj;
    }
    for (int64_t i = 0; i < nr; i++) {
        const double traffic = m->row_scale[i] * row_tol[i];
        const double user = QP_PUSH_USER_TOL * traffic;
        row_tol[i] = user < tol_p ? user : tol_p;
        if (row_tol[i] < QP_PUSH_ROUND * traffic)
            row_tol[i] = QP_PUSH_ROUND * traffic;
    }
    jm_work_add(&s->work, (m->num_nz + nr) * JM_WORK_NONZERO);
    for (int64_t j = 0; j < nv; j++) {
        const double user = j < s->ncol ? QP_PUSH_USER_TOL / m->col_scale[j]
                                        : QP_PUSH_USER_TOL * m->row_scale[j - s->ncol];
        col_tol[j] = user < tol_p ? user : tol_p;
    }
    bool idle = false;
    if (s->push_free) {
        const bool shifted = bx_drop_dual_shift(s);
        if (shifted)
            memcpy(yn, s->y, (size_t)nr * sizeof *yn);
        for (int64_t j = 0; j < nv; j++)
            s->dw[j] = pin[j] == PUSH_LOWER ? s->lo[j]
                     : pin[j] == PUSH_UPPER ? s->up[j] : s->z[j];
        const int64_t got = bx_free_broken_rows(s, s->dw, pin);
        pinned -= got;
        idle = got == 0 && !shifted;
    }
    int64_t round = 0, moved = -1, wrong = 0, freed = 0, releases = 0;
    int64_t last_wrong = INT64_MAX, freed_at = -2;
    bool stuck = false, undone = false;
    const bool lone = !s->push_free && !s->push_plain && !s->push_margin;
    double worst_sign = 0.0, gap = 0.0, last_gap = HUGE_VAL;
    double *zt = s->dw;
    bool settled = false, fresh = true, stagnant = false;
    double push_reg = QP_PUSH_REG;
    s->push_delta = QP_PUSH_DELTA;
    const double *gamma = m->col_scale, *rho = m->row_scale;
    double alpha = 1.0;
    const int64_t rounds = s->push_free ? QP_PUSH_FREE_ROUNDS : QP_PUSH_ROUNDS;
    for (round = 1; !idle && round <= rounds; round++) {
        for (int64_t j = 0; j < nv; j++) {
            const uint8_t k = s->kind[j];
            zt[j] = pin[j] == PUSH_LOWER ? s->lo[j]
                  : pin[j] == PUSH_UPPER ? s->up[j] : zn[j];
            if (k == FIXED || pin[j] != PUSH_FREE) {
                s->theta[j] = s->dense[j] ? QP_PUSH_DENSE_THETA : 0.0;
                continue;
            }
            const double inv = s->quad[j] + push_reg;
            if (s->augmented)
                s->inv[j] = inv;
            s->theta[j] = 1.0 / inv;
        }
        for (int64_t i = 0; i < nr; i++) {
            bool any = s->kind[s->ncol + i] != FIXED &&
                       pin[s->ncol + i] == PUSH_FREE;
            for (int64_t p = m->ar_start[i]; !any && p < m->ar_start[i + 1];
                 p++) {
                const int64_t j = m->ar_index[p];
                any = s->kind[j] != FIXED && pin[j] == PUSH_FREE;
            }
            dec[i] = !any;
        }
        jm_work_add(&s->work, (nv + nr + m->num_nz) * JM_WORK_NONZERO);
        mul_e(s, zt, s->rp);
        for (int64_t i = 0; i < nr; i++)
            s->rp[i] = -s->rp[i];
        mul_et(s, yn, s->tmp);
        const double *qz = grad_q(s, zt);
        for (int64_t j = 0; j < nv; j++) {
            const double gq = qz != nullptr ? qz[j] : s->quad[j] * zt[j];
            s->rt[j] = (s->kind[j] == FIXED || pin[j] != PUSH_FREE)
                           ? 0.0
                           : s->cost[j] + gq - s->tmp[j];
        }
        if (fresh) {
            st = s->augmented ? form_aug(s, true) : form_normal(s);
            if (st != JAOS_OK)
                break;
            fresh = false;
        }
        newton(s, s->rp, s->rt, s->dy, s->dz);
        for (int64_t pass = 0; pass < QP_PUSH_REFINE; pass++) {
            mul_e(s, s->dz, rp2);
            double rres = 0.0;
            for (int64_t i = 0; i < nr; i++) {
                rp2[i] = s->rp[i] - rp2[i];
                if (fabs(rp2[i]) / row_tol[i] > rres)
                    rres = fabs(rp2[i]) / row_tol[i];
            }
            jm_log(s->m, JAOS_LOG_DETAIL,
                   "  push round %lld refinement %lld: rows off by %.3e of "
                   "their tolerance",
                   (long long)round, (long long)pass, rres);
            if (rres <= 0.01)
                break;
            mul_et(s, s->dy, s->tmp);
            const double *qd = grad_q(s, s->dz);
            for (int64_t j = 0; j < nv; j++) {
                if (s->kind[j] == FIXED || pin[j] != PUSH_FREE) {
                    rt2[j] = 0.0;
                    continue;
                }
                const double qdz = (qd != nullptr ? qd[j] : s->quad[j] * s->dz[j]) +
                                   push_reg * s->dz[j];
                rt2[j] = s->rt[j] + qdz - s->tmp[j];
            }
            newton(s, rp2, rt2, dy2, dz2);
            for (int64_t j = 0; j < nv; j++)
                s->dz[j] += dz2[j];
            for (int64_t i = 0; i < nr; i++)
                s->dy[i] += dy2[i];
            jm_work_add(&s->work, (2 * nv + nr) * JM_WORK_NONZERO);
        }
        bool finite = true;
        for (int64_t j = 0; finite && j < nv; j++)
            finite = isfinite(s->dz[j]);
        for (int64_t i = 0; finite && i < nr; i++)
            finite = isfinite(s->dy[i]);
        if (!finite) {
            if (push_reg * BARRIER_REG_GROWTH > BARRIER_REG_MAX) {
                stuck = true;
                break;
            }
            push_reg *= BARRIER_REG_GROWTH;
            s->push_delta *= BARRIER_REG_GROWTH;
            jm_log(s->m, JAOS_LOG_DETAIL,
                   "  push round %lld: the step is not finite; the proximal "
                   "term goes to %.1e and the rows' to %.1e",
                   (long long)round, push_reg, s->push_delta);
            fresh = true;
            continue;
        }

        alpha = 1.0;
        for (int64_t j = 0; j < nv; j++) {
            const uint8_t k = s->kind[j];
            if (k == FIXED || pin[j] != PUSH_FREE)
                continue;
            const double dj = s->dz[j];
            if ((k & HAS_LO) && dj < 0.0 && zn[j] + dj < s->lo[j] - col_tol[j]) {
                const double a = (s->lo[j] - zn[j]) / dj;
                if (a < alpha)
                    alpha = a;
            }
            if ((k & HAS_UP) && dj > 0.0 && zn[j] + dj > s->up[j] + col_tol[j]) {
                const double a = (s->up[j] - zn[j]) / dj;
                if (a < alpha)
                    alpha = a;
            }
        }
        if (!(alpha > 0.0))
            alpha = 0.0;
        bool extended = false;
        if (stagnant && alpha == 1.0) {
            for (int64_t i = 0; i < nr; i++)
                rp2[i] = 0.0;
            newton(s, rp2, s->rt, dy2, dz2);
            const double *qd = grad_q(s, dz2);
            double slope = 0.0, curv = 0.0, reach = HUGE_VAL;
            for (int64_t j = 0; j < nv; j++) {
                const uint8_t k = s->kind[j];
                if (k == FIXED || pin[j] != PUSH_FREE || dz2[j] == 0.0)
                    continue;
                const double dj = dz2[j], at = zn[j] + s->dz[j];
                slope += s->rt[j] * dj;
                curv += dj * (qd != nullptr ? qd[j] : s->quad[j] * dj);
                if ((k & HAS_LO) && dj < 0.0 && (s->lo[j] - at) / dj < reach)
                    reach = (s->lo[j] - at) / dj;
                if ((k & HAS_UP) && dj > 0.0 && (s->up[j] - at) / dj < reach)
                    reach = (s->up[j] - at) / dj;
            }
            jm_work_add(&s->work, (3 * nv + nr) * JM_WORK_NONZERO);
            const double best = curv > 0.0 ? -slope / curv - 1.0 : HUGE_VAL;
            double extra = best < reach ? best : reach;
            if (extra > QP_PUSH_EXTRAPOLATE)
                extra = QP_PUSH_EXTRAPOLATE;
            bool keeps_rows = slope < 0.0 && extra >= 1.0;
            if (keeps_rows) {
                mul_e(s, dz2, rp2);
                for (int64_t i = 0; keeps_rows && i < nr; i++)
                    keeps_rows = fabs(rp2[i]) * extra <= 0.1 * row_tol[i];
            }
            if (keeps_rows) {
                for (int64_t j = 0; j < nv; j++)
                    if (s->kind[j] != FIXED && pin[j] == PUSH_FREE)
                        s->dz[j] += extra * dz2[j];
                extended = true;
                jm_log(s->m, JAOS_LOG_DETAIL,
                       "  push round %lld: the proximal step stalls on a "
                       "flat face, so the step goes %.3e times further "
                       "along the rows' null space (the line minimum %.3e "
                       "further, the first bound %.3e)",
                       (long long)round, extra, best, reach);
            }
        }
        stagnant = false;
        moved = 0;
        for (int64_t j = 0; j < nv; j++) {
            const uint8_t k = s->kind[j];
            if (k == FIXED)
                continue;
            if (pin[j] != PUSH_FREE) {
                zn[j] = alpha >= 1.0 ? zt[j] : zn[j] + alpha * (zt[j] - zn[j]);
                continue;
            }
            const double dj = s->dz[j];
            zn[j] += alpha * dj;
            if (alpha == 1.0 && !extended)
                continue;
            if ((k & HAS_LO) && dj < 0.0 &&
                zn[j] <= s->lo[j] + QP_PUSH_NEAR * (1.0 + fabs(s->lo[j]))) {
                pin[j] = PUSH_LOWER;
                zn[j] = s->lo[j];
                moved++;
            } else if ((k & HAS_UP) && dj > 0.0 &&
                       zn[j] >= s->up[j] -
                                    QP_PUSH_NEAR * (1.0 + fabs(s->up[j]))) {
                pin[j] = PUSH_UPPER;
                zn[j] = s->up[j];
                moved++;
            }
        }
        for (int64_t i = 0; i < nr; i++)
            yn[i] += s->dy[i];
        pinned += moved;
        jm_work_add(&s->work, (3 * nv + nr) * JM_WORK_NONZERO);
        if (moved > 0)
            fresh = true;
        if (alpha < 1.0) {
            jm_log(s->m, JAOS_LOG_DETAIL,
                   "  push round %lld: step %.3e, %lld more pinned, %lld "
                   "pinned in all",
                   (long long)round, alpha, (long long)moved,
                   (long long)pinned);
            if (moved == 0) {
                stuck = true;
                break;
            }
            if (lone && round == freed_at + 1) {
                if (undone) {
                    stuck = true;
                    break;
                }
                undone = true;
            }
            fresh = true;
            continue;
        }

        mul_e(s, zn, s->rp);
        wrong = 0;
        double pres = 0.0;
        for (int64_t i = 0; i < nr; i++) {
            if (!(fabs(s->rp[i]) <= row_tol[i]))
                wrong++;
            if (!(fabs(s->rp[i]) <= pres))
                pres = fabs(s->rp[i]);
        }
        for (int64_t j = 0; j < nv; j++)
            if (!isfinite(zn[j]))
                wrong++;
        for (int64_t i = 0; i < nr; i++)
            if (!isfinite(yn[i]))
                wrong++;
        if (wrong > 0) {
            int64_t released = 0;
            if (isfinite(pres)) {
                int64_t one = -1, one_new = -1;
                double one_sl = HUGE_VAL, one_new_sl = HUGE_VAL;
                for (int64_t i = 0; i < nr; i++) {
                    if (!(fabs(s->rp[i]) > row_tol[i]))
                        continue;
                    int64_t best = -1;
                    double slack = HUGE_VAL;
                    const int64_t sj = s->ncol + i;
                    for (int64_t p = m->ar_start[i]; p <= m->ar_start[i + 1];
                         p++) {
                        const int64_t j = p < m->ar_start[i + 1]
                                              ? m->ar_index[p] : sj;
                        if (s->kind[j] == FIXED || pin[j] == PUSH_FREE)
                            continue;
                        const double sl = pin[j] == PUSH_LOWER ? s->zl[j]
                                                               : s->zu[j];
                        if (sl < slack) {
                            slack = sl;
                            best = j;
                        }
                        if (sl < one_sl) {
                            one_sl = sl;
                            one = j;
                        }
                        if (!once[j] && sl < one_new_sl) {
                            one_new_sl = sl;
                            one_new = j;
                        }
                    }
                    if (!undone && best >= 0) {
                        pin[best] = PUSH_FREE;
                        pinned--;
                        released++;
                    }
                }
                if (undone) {
                    const int64_t j = one_new >= 0 ? one_new : one;
                    if (j >= 0) {
                        pin[j] = PUSH_FREE;
                        once[j] = 1;
                        pinned--;
                        released++;
                    }
                }
                freed_at = round;
                jm_work_add(&s->work, (nr + m->num_nz) * JM_WORK_NONZERO);
            }
            jm_log(s->m, JAOS_LOG_DETAIL,
                   "  push round %lld: full step, %lld rows or values off, "
                   "the rows by up to %.3e against %.3e, %lld pins released",
                   (long long)round, (long long)wrong, pres, tol_p,
                   (long long)released);
            if (released == 0) {
                stuck = true;
                break;
            }
            releases += released;
            fresh = true;
            continue;
        }
        int64_t loose = 0;
        wrong = push_signs(s, zn, yn, d, tol_d, &worst_sign, &loose, &gap);
        jm_log(s->m, JAOS_LOG_DETAIL,
               "  push round %lld: full step, %lld pinned, %lld with the "
               "wrong sign, %lld free with a reduced cost, a gap of %.3e of "
               "the objective on the free ones",
               (long long)round, (long long)pinned, (long long)wrong,
               (long long)loose, gap);
        if (wrong == 0 && loose == 0 && gap > QP_PUSH_GAP &&
            gap < 0.5 * last_gap && round < rounds) {
            last_gap = gap;
            stagnant = false;
            continue;
        }
        if (wrong == 0 && loose == 0) {
            settled = true;
            if (!s->augmented && s->qnz == 0)
                st = push_polish(s, zn, yn, d, row_tol, col_tol, tol_d,
                                 round);
            break;
        }
        if (wrong == 0) {
            stagnant = !fresh;
            continue;
        }
        if (freed >= QP_PUSH_FREEINGS && wrong >= last_wrong)
            break;
        last_wrong = wrong;
        for (int64_t j = 0; j < nv; j++) {
            if (s->kind[j] == FIXED || pin[j] == PUSH_FREE)
                continue;
            const double thr_user = j < s->ncol
                                        ? QP_PUSH_USER_TOL * gamma[j]
                                        : QP_PUSH_USER_TOL / rho[j - s->ncol];
            const double thr = thr_user < tol_d ? thr_user : tol_d;
            if (push_wrong(s, j, d[j], thr)) {
                pin[j] = PUSH_FREE;
                pinned--;
            }
        }
        freed++;
        fresh = true;
    }
    if (st == JAOS_OK && settled) {
        memcpy(dy2, yn, (size_t)nr * sizeof *yn);
        push_snap(s, dy2);
        double worst = 0.0, snap_gap = 0.0;
        int64_t loose = 0;
        const int64_t off = push_signs(s, zn, dy2, dz2, tol_d, &worst, &loose,
                                       &snap_gap);
        if (off == 0 && loose == 0) {
            memcpy(yn, dy2, (size_t)nr * sizeof *yn);
            memcpy(d, dz2, (size_t)nv * sizeof *d);
        }
    }
    if (st == JAOS_OK && settled) {
        s->pushed = true;
        s->push_lone = undone;
        memcpy(s->z, zn, (size_t)nv * sizeof *zn);
        memcpy(s->y, yn, (size_t)nr * sizeof *yn);
        for (int64_t j = 0; j < nv; j++) {
            const uint8_t k = s->kind[j];
            if (k == FIXED)
                continue;
            s->w[j] = (k & HAS_LO) ? s->z[j] - s->lo[j] : 0.0;
            s->v[j] = (k & HAS_UP) ? s->up[j] - s->z[j] : 0.0;
            s->zl[j] = pin[j] == PUSH_LOWER && d[j] > 0.0 ? d[j] : 0.0;
            s->zu[j] = pin[j] == PUSH_UPPER && d[j] < 0.0 ? -d[j] : 0.0;
        }
        jm_log(s->m, JAOS_LOG_SUMMARY,
               "push: %lld of %lld variables pinned on a bound, settled in "
               "%lld round%s, %lld freed",
               (long long)pinned, (long long)nv, (long long)round,
               round == 1 ? "" : "s", (long long)freed);
    } else if (st == JAOS_OK && idle) {
        jm_log(s->m, JAOS_LOG_SUMMARY,
               "push: no row has all its columns pinned and broken, and "
               "the duals carry no shift; the barrier's point stands");
    } else if (st == JAOS_OK && stuck) {
        jm_log(s->m, JAOS_LOG_SUMMARY,
               "push: the step of round %lld left %lld rows unsatisfied; "
               "the barrier's point stands",
               (long long)round, (long long)wrong);
    } else if (st == JAOS_OK && releases > 0 && !settled && round > rounds) {
        jm_log(s->m, JAOS_LOG_SUMMARY,
               "push: the rows stayed unsatisfied after %lld rounds and %lld "
               "pins released; the barrier's point stands",
               (long long)rounds, (long long)releases);
    } else if (st == JAOS_OK && wrong > 0) {
        jm_log(s->m, JAOS_LOG_SUMMARY,
               "push: %lld pinned variables have a reduced cost of the wrong "
               "sign after %lld freeings, the worst %.3e against %.3e; the "
               "barrier's point stands",
               (long long)wrong, (long long)freed, worst_sign, tol_d);
    } else if (st == JAOS_OK) {
        jm_log(s->m, JAOS_LOG_SUMMARY,
               "push: the active set did not settle in %lld rounds, %lld "
               "pinned; the barrier's point stands",
               (long long)rounds, (long long)pinned);
    } else {
        jm_log(s->m, JAOS_LOG_SUMMARY,
               "push: the factorisation failed in round %lld (%s); the "
               "barrier's point stands",
               (long long)round, jaos_status_str(st));
        st = JAOS_OK;
    }
    s->pin = nullptr;
    s->dec = nullptr;
    free(pin);
    free(zn);
    free(yn);
    free(d);
    free(dec);
    free(rt2);
    free(rp2);
    free(dz2);
    free(dy2);
    free(row_tol);
    free(col_tol);
    free(once);
    return st;
}

jaos_status jm_barrier(jaos_model *m, jaos_model *target, jm_presolve *p,
                       jm_work *work, bool *crossover, bool *handoff,
                       int64_t *iters)
{
    *crossover = false;
    *handoff = false;
    *iters = 0;
    m->barrier_refused = false;
    bx s;
    jaos_status st = bx_init(&s, target, false);
    if (st != JAOS_OK)
        return st;
    s.work = *work;
    s.started = p->started > 0.0 ? p->started : jm_monotonic_seconds();

    jm_log(m, JAOS_LOG_SUMMARY,
           "barrier: %lld rows, %lld columns, %lld nonzeros, tolerance %.3g, "
           "%lld dense columns left out of the normal matrix",
           (long long)m->num_row, (long long)m->num_col,
           (long long)m->num_nz, BARRIER_TOL, (long long)s.ndense);

    jaos_solve_status outcome = JAOS_SOLVE_NUMERICAL_ERROR;
    s.early_push = s.quadratic && !m->cfg.barrier_no_crossover;
    st = bx_run(&s, &outcome, false);
    *iters = s.iters;
    if (st == JAOS_OK && outcome == JAOS_SOLVE_OPTIMAL && s.early) {
        const int64_t at = s.iters;
        s.early = false;
        s.early_push = false;
        st = qp_push(&s);
        jm_log(m, JAOS_LOG_SUMMARY,
               "barrier %lld: within %.1e of converged with mu below %.1e; "
               "the push %s", (long long)at, BARRIER_NEAR_TOL,
               BARRIER_MU_DEAD,
               s.pushed ? "settled from there"
                        : "did not settle, and the walk goes on");
        if (st == JAOS_OK && !s.pushed)
            st = bx_run(&s, &outcome, true);
        *iters = s.iters;
    }
    if (st == JAOS_OK && outcome == JAOS_SOLVE_OPTIMAL &&
        !m->cfg.barrier_no_crossover && !s.quadratic) {
        st = crash_basis(&s);
        bool pushed = false;
        if (st == JAOS_OK && CROSS_PUSH)
            st = push_basis(&s, &pushed);
        target->crossover_pushed = pushed && CROSS_PUSH_PRIMAL;
        *work = s.work;
        *crossover = st == JAOS_OK;
        jm_log(m, JAOS_LOG_SUMMARY,
               "barrier converged after %lld iterations, %lld work units; "
               "crossing over to the %s simplex from its %s",
               (long long)s.iters, (long long)s.work.units,
               target->crossover_pushed ? "primal" : "dual",
               pushed ? "pushed basis" : "basis guess");
        bx_free(&s);
        return st;
    }
    if (st == JAOS_OK && outcome == JAOS_SOLVE_NUMERICAL_ERROR && s.handoff &&
        s.quadratic && s.near && !m->cfg.barrier_no_crossover) {
        st = qp_push(&s);
        if (st != JAOS_OK) {
            bx_free(&s);
            return st;
        }
        if (s.pushed) {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "barrier stopped after %lld iterations within %.1e of "
                   "converged, and the push settled from there",
                   (long long)s.iters, BARRIER_NEAR_TOL);
            outcome = JAOS_SOLVE_OPTIMAL;
            s.handoff = false;
            target->err[0] = '\0';
            m->err[0] = '\0';
        }
    }
    if (st == JAOS_OK && outcome == JAOS_SOLVE_NUMERICAL_ERROR && s.handoff &&
        s.quadratic && s.ndense > 0) {
        const jm_work spent = s.work;
        const double started = s.started;
        const int64_t first = s.iters, ndense = s.ndense;
        bx_free(&s);
        st = bx_init(&s, target, true);
        if (st != JAOS_OK)
            return st;
        s.work = spent;
        s.started = started;
        target->err[0] = '\0';
        m->err[0] = '\0';
        jm_log(m, JAOS_LOG_SUMMARY,
               "barrier: the walk with %lld dense columns left out of the "
               "normal matrix stopped after %lld iterations; it starts again "
               "on the augmented system", (long long)ndense, (long long)first);
        st = bx_run(&s, &outcome, false);
        s.iters += first;
        *iters = s.iters;
        if (st == JAOS_OK && outcome == JAOS_SOLVE_NUMERICAL_ERROR &&
            s.handoff && s.near && !m->cfg.barrier_no_crossover) {
            st = qp_push(&s);
            if (st != JAOS_OK) {
                bx_free(&s);
                return st;
            }
            if (s.pushed) {
                outcome = JAOS_SOLVE_OPTIMAL;
                s.handoff = false;
                target->err[0] = '\0';
                m->err[0] = '\0';
            }
        }
    }
    if (st == JAOS_OK && outcome == JAOS_SOLVE_NUMERICAL_ERROR && s.handoff) {
        if (s.quadratic)
            jm_log(m, JAOS_LOG_SUMMARY,
                   "barrier stopped after %lld iterations, %lld work units: "
                   "%s; the dual simplex decides feasibility over the same "
                   "rows and bounds, which the quadratic term does not change",
                   (long long)s.iters, (long long)s.work.units, target->err);
        else
            jm_log(m, JAOS_LOG_SUMMARY,
                   "barrier stopped after %lld iterations, %lld work units: "
                   "%s; the dual simplex takes over from the slack basis",
                   (long long)s.iters, (long long)s.work.units, target->err);
        if (!s.quadratic)
            target->err[0] = '\0';
        *work = s.work;
        *handoff = true;
        bx_free(&s);
        return JAOS_OK;
    }
    if (st == JAOS_OK && outcome == JAOS_SOLVE_OPTIMAL && s.quadratic &&
        !s.pushed && !m->cfg.barrier_no_crossover)
        st = qp_push(&s);
    if (st == JAOS_OK && outcome == JAOS_SOLVE_OPTIMAL && s.quadratic &&
        !s.pushed && !m->cfg.barrier_no_crossover) {
        const size_t nvb = (size_t)s.nvar * sizeof(double);
        const size_t nrb = (size_t)s.nrow * sizeof(double);
        double *kz = jm_alloc_array(s.nvar, sizeof(double));
        double *kw = jm_alloc_array(s.nvar, sizeof(double));
        double *kv = jm_alloc_array(s.nvar, sizeof(double));
        double *kl = jm_alloc_array(s.nvar, sizeof(double));
        double *ku = jm_alloc_array(s.nvar, sizeof(double));
        double *ky = jm_alloc_array(s.nrow > 0 ? s.nrow : 1, sizeof(double));
        if (kz && kw && kv && kl && ku && ky) {
            memcpy(kz, s.z, nvb);  memcpy(kw, s.w, nvb);  memcpy(kv, s.v, nvb);
            memcpy(kl, s.zl, nvb); memcpy(ku, s.zu, nvb); memcpy(ky, s.y, nrb);
            const int64_t first_iters = s.iters;
            s.tol_stop = BARRIER_TOL_QP;
            s.iter_cap = s.iters + BARRIER_LEG2_ITERS;
            s.handoff = false;
            jaos_solve_status again = JAOS_SOLVE_NUMERICAL_ERROR;
            st = bx_run(&s, &again, true);
            const bool stayed = st == JAOS_OK &&
                              again == JAOS_SOLVE_NUMERICAL_ERROR &&
                              s.last_worst <= BARRIER_TOL;
            if (stayed) {
                s.handoff = false;
                target->err[0] = '\0';
                jm_log(m, JAOS_LOG_SUMMARY,
                       "the push did not settle at %.1e; the walk could not "
                       "reach %.1e in %lld more iterations but stayed within "
                       "%.1e, at %.3g, so its last point stands",
                       BARRIER_TOL, BARRIER_TOL_QP,
                       (long long)(s.iters - first_iters), BARRIER_TOL,
                       s.last_worst);
            } else if (st == JAOS_OK && again == JAOS_SOLVE_OPTIMAL) {
                st = qp_push(&s);
                jm_log(m, JAOS_LOG_SUMMARY,
                       "the push did not settle at %.1e, so the walk went on "
                       "to %.1e in %lld more iterations and the push %s",
                       BARRIER_TOL, BARRIER_TOL_QP,
                       (long long)(s.iters - first_iters),
                       s.pushed ? "settled" : "did not settle there either");
            } else if (st == JAOS_OK) {
                memcpy(s.z, kz, nvb);  memcpy(s.w, kw, nvb);  memcpy(s.v, kv, nvb);
                memcpy(s.zl, kl, nvb); memcpy(s.zu, ku, nvb); memcpy(s.y, ky, nrb);
                s.handoff = false;
                target->err[0] = '\0';
                jm_log(m, JAOS_LOG_SUMMARY,
                       "the push did not settle at %.1e, the walk could not "
                       "reach %.1e in %lld more iterations, and the point at "
                       "%.1e stands",
                       BARRIER_TOL, BARRIER_TOL_QP,
                       (long long)(s.iters - first_iters), BARRIER_TOL);
            }
        }
        free(kz); free(kw); free(kv); free(kl); free(ku); free(ky);
        *iters = s.iters;
    }
    if (st == JAOS_OK && outcome == JAOS_SOLVE_OPTIMAL && s.quadratic &&
        !s.pushed && !m->cfg.barrier_no_crossover) {
        s.push_plain = true;
        st = qp_push(&s);
        s.push_plain = false;
        jm_log(m, JAOS_LOG_SUMMARY,
               "the push from the variables the barrier reads at a bound "
               "alone %s", s.pushed ? "settled" : "did not settle either");
    }
    if (st == JAOS_OK)
        st = bx_publish(&s, outcome, p);

    jaos_check_report ck = {};
    bool pushed = s.pushed && !s.push_lone;
    bool refused = st == JAOS_OK && outcome == JAOS_SOLVE_OPTIMAL &&
                   s.quadratic && !m->cfg.barrier_no_crossover &&
                   m->sol_col != nullptr && !bx_holds(m, &ck, pushed);
    bool reduced = false;
#if !defined(JAOS_NO_PRESOLVE)
    reduced = p->outcome == JM_PRESOLVE_REDUCED;
#endif
    if (refused && !reduced) {
        double *keep = jm_alloc_array(s.nvar + s.nrow, sizeof *keep);
        if (keep == nullptr)
            st = JAOS_ERR_OUT_OF_MEMORY;
        if (st == JAOS_OK) {
            memcpy(keep, s.z, (size_t)s.nvar * sizeof *keep);
            memcpy(keep + s.nvar, s.y, (size_t)s.nrow * sizeof *keep);
        }
        for (int pass = 0; pass < 3 && st == JAOS_OK && refused; pass++) {
            if (pass == 2) {
                if (s.pushed && !s.walk_kept)
                    break;
                if (s.pushed) {
                    bx_walk_point(&s, false);
                    s.pushed = false;
                } else {
                    memcpy(s.z, keep, (size_t)s.nvar * sizeof *keep);
                    memcpy(s.y, keep + s.nvar, (size_t)s.nrow * sizeof *keep);
                }
                s.push_plain = true;
                s.push_margin = true;
                st = qp_push(&s);
                s.push_plain = false;
                s.push_margin = false;
                jm_log(m, JAOS_LOG_SUMMARY,
                       "the push that pins only the variables whose dual is "
                       "%g times their slack %s", QP_PUSH_MARGIN,
                       s.pushed ? "settled" : "did not settle either");
                if (st == JAOS_OK && !s.pushed) {
                    memcpy(s.z, keep, (size_t)s.nvar * sizeof *keep);
                    memcpy(s.y, keep + s.nvar, (size_t)s.nrow * sizeof *keep);
                }
                if (st != JAOS_OK || !s.pushed)
                    break;
                pushed = true;
                st = bx_publish(&s, outcome, p);
                refused = st == JAOS_OK && !bx_holds(m, &ck, pushed);
                if (st != JAOS_OK || !refused)
                    break;
                memcpy(keep, s.z, (size_t)s.nvar * sizeof *keep);
                memcpy(keep + s.nvar, s.y, (size_t)s.nrow * sizeof *keep);
            }
            if (pass == 1 && !s.pushed) {
                s.push_free = true;
                st = qp_push(&s);
                s.push_free = false;
                jm_log(m, JAOS_LOG_SUMMARY,
                       "the push with the duals' shift dropped and a pin "
                       "freed in each row its pins break %s",
                       s.pushed ? "settled" : "did not settle either");
                if (st == JAOS_OK && s.pushed) {
                    pushed = true;
                    st = bx_publish(&s, outcome, p);
                    refused = st == JAOS_OK && !bx_holds(m, &ck, pushed);
                    if (st != JAOS_OK || !refused)
                        break;
                    memcpy(keep, s.z, (size_t)s.nvar * sizeof *keep);
                    memcpy(keep + s.nvar, s.y, (size_t)s.nrow * sizeof *keep);
                }
                if (st != JAOS_OK)
                    break;
            }
            bool done = false;
            st = bx_polish(&s, pass >= 1, &done);
            if (st != JAOS_OK || !done)
                continue;
            st = bx_publish(&s, outcome, p);
            refused = st == JAOS_OK && !bx_holds(m, &ck, pushed);
            jm_log(m, JAOS_LOG_SUMMARY,
                   "the checker refused the barrier's point; polished, %s "
                   "(columns off by %.3g, rows by %.3g of their traffic, "
                   "duals by %.3g, gap %.3g)",
                   refused ? "it is still refused and the point before it "
                             "stands" : "it passes",
                   ck.max_col_violation, ck.max_row_violation_relative,
                   ck.max_dual_violation_relative, ck.objective_gap);
            if (st == JAOS_OK && refused) {
                memcpy(s.z, keep, (size_t)s.nvar * sizeof *keep);
                memcpy(s.y, keep + s.nvar, (size_t)s.nrow * sizeof *keep);
                st = bx_publish(&s, outcome, p);
                if (st == JAOS_OK)
                    (void)bx_passes(m, &ck);
            }
        }
        free(keep);
    }
    if (st == JAOS_OK && refused) {
        outcome = JAOS_SOLVE_NUMERICAL_ERROR;
        m->barrier_refused = true;
        m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
        m->solve_work = s.work.units;
        m->solve_time = jm_monotonic_seconds() - s.started;
        jm_set_err(m, "the barrier stopped near an optimum that the checker "
                      "does not pass (columns off by %.3g, rows by %.3g, "
                      "%.3g of their traffic, duals by %.3g)",
                   ck.max_col_violation, ck.max_row_violation,
                   ck.max_row_violation_relative,
                   ck.max_dual_violation_relative);
    }

    if (target != m && target->err[0] != '\0' &&
        (st != JAOS_OK || outcome == JAOS_SOLVE_NUMERICAL_ERROR))
        memcpy(m->err, target->err, sizeof m->err);

    if (st != JAOS_OK)
        m->solve_iters = s.iters;
    m->solve_primal_iters = 0;
    m->solve_phase1_iters = 0;

    if (st == JAOS_OK)
        jm_log(m, JAOS_LOG_SUMMARY,
               "%s after %lld barrier iterations, %lld work units; %lld "
               "nonzeros in the Cholesky factor, %lld pivots replaced in the "
               "last factorisation",
               jaos_solve_status_str(outcome), (long long)s.iters,
               (long long)s.work.units,
               (long long)(s.augmented ? s.aug.nnz : s.chol.nnz),
               (long long)(s.augmented ? s.aug.replaced : s.chol.replaced));
    else
        jm_log(m, JAOS_LOG_SUMMARY,
               "abandoned after %lld barrier iterations, %lld work units: %s",
               (long long)s.iters, (long long)s.work.units,
               jaos_status_str(st));

    bx_free(&s);
    return st;
}
