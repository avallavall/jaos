/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static double ps_published(double v)
{
    return v == 0.0 ? 0.0 : v;
}

static double ps_row_total(double s, double c)
{
    return ps_published((isfinite(s) && isfinite(c)) ? s + c : s);
}

static int64_t ps_restore_index(int64_t index, int64_t dim)
{
#if defined(JAOS_PRESOLVE_FAULT_OFFBYONE)
    return (index + 1) % dim;
#else
    (void)dim;
    return index;
#endif
}

#ifndef JAOS_PRESOLVE_ROUND_ULPS_VALUE
#define JAOS_PRESOLVE_ROUND_ULPS_VALUE 8
#endif
constexpr double PRESOLVE_ROUND_ULPS = JAOS_PRESOLVE_ROUND_ULPS_VALUE;

#ifndef JAOS_PRESOLVE_ROUNDS_VALUE
#define JAOS_PRESOLVE_ROUNDS_VALUE 16
#endif
constexpr int64_t JM_PRESOLVE_ROUNDS = JAOS_PRESOLVE_ROUNDS_VALUE;

typedef struct {
    double sum, comp;
} ps_acc;

static void ps_acc_add(ps_acc *a, double t)
{
    const double s = a->sum + t;
    a->comp += (fabs(a->sum) >= fabs(t)) ? ((a->sum - s) + t)
                                         : ((t - s) + a->sum);
    a->sum = s;
}

static double ps_acc_value(const ps_acc *a)
{
    return a->sum + a->comp;
}

static void ps_bound_shift(ps_acc *a, double *cur, double t)
{
    ps_acc_add(a, -t);
    if (!isfinite(a->sum) || !isfinite(a->comp))
        a->comp = 0.0;
    *cur = a->sum + a->comp;
}

typedef struct {
    int64_t *rs;
    int64_t *ridx;
    double  *rval;
} ps_rowwise;

static bool ps_build_rowwise(const jaos_model *m, ps_rowwise *rw)
{
    rw->rs = jm_calloc_array(m->num_row + 1, sizeof *rw->rs);
    rw->ridx = jm_alloc_array(m->num_nz, sizeof *rw->ridx);
    rw->rval = jm_alloc_array(m->num_nz, sizeof *rw->rval);
    int64_t *cursor = jm_alloc_array(m->num_row, sizeof *cursor);
    if (!rw->rs || !rw->ridx || !rw->rval || !cursor) {
        free(rw->rs); free(rw->ridx); free(rw->rval); free(cursor);
        rw->rs = nullptr; rw->ridx = nullptr; rw->rval = nullptr;
        return false;
    }
    for (int64_t k = 0; k < m->num_nz; k++)
        rw->rs[m->a_index[k] + 1]++;
    for (int64_t i = 0; i < m->num_row; i++)
        rw->rs[i + 1] += rw->rs[i];
    memcpy(cursor, rw->rs, (size_t)m->num_row * sizeof *cursor);
    for (int64_t j = 0; j < m->num_col; j++)
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const int64_t dst = cursor[i]++;
            rw->ridx[dst] = j;
            rw->rval[dst] = m->a_value[k];
        }
    free(cursor);
    return true;
}

static void ps_free_rowwise(ps_rowwise *rw)
{
    free(rw->rs); free(rw->ridx); free(rw->rval);
}

typedef struct {
    double lo_sum, hi_sum;
    int64_t lo_inf, hi_inf;
    double traffic, lo_traffic, hi_traffic;
} ps_range;

static bool ps_row_reads_up(const jaos_model *m, const ps_rowwise *rw,
                            int64_t i)
{
    const double lo = m->row_lower[i], up = m->row_upper[i];
    if (isfinite(lo) != isfinite(up))
        return isfinite(up);
    if (fabs(lo) != fabs(up))
        return fabs(up) > fabs(lo);
    if (lo == up && up != 0.0)
        return up > 0.0;
    double sum = 0.0, first = 0.0;
    for (int64_t k = rw->rs[i]; k < rw->rs[i + 1]; k++) {
        sum += rw->rval[k];
        if (first == 0.0)
            first = rw->rval[k];
    }
    if (sum != 0.0)
        return sum > 0.0;
    return !(first < 0.0);
}

static ps_range ps_row_range(const ps_rowwise *rw, int64_t i,
                             const double *cl, const double *cu,
                             const bool *col_dead, int64_t skip)
{
    ps_acc lo = {0.0, 0.0}, hi = {0.0, 0.0}, tr = {0.0, 0.0};
    ps_acc ltr = {0.0, 0.0}, htr = {0.0, 0.0};
    ps_range r = {0.0, 0.0, 0, 0, 0.0, 0.0, 0.0};

    for (int64_t k = rw->rs[i]; k < rw->rs[i + 1]; k++) {
        const int64_t j = rw->ridx[k];
        if (col_dead[j] || j == skip)
            continue;
        const double a = rw->rval[k];
        if (a == 0.0)
            continue;

        const double t_lo = a > 0.0 ? cl[j] : cu[j];
        const double t_hi = a > 0.0 ? cu[j] : cl[j];
        if (isfinite(t_lo)) {
            ps_acc_add(&lo, a * t_lo);
            ps_acc_add(&tr, fabs(a * t_lo));
            ps_acc_add(&ltr, fabs(a * t_lo));
        } else {
            r.lo_inf++;
        }
        if (isfinite(t_hi)) {
            ps_acc_add(&hi, a * t_hi);
            ps_acc_add(&tr, fabs(a * t_hi));
            ps_acc_add(&htr, fabs(a * t_hi));
        } else {
            r.hi_inf++;
        }
    }

    r.lo_sum = ps_acc_value(&lo);
    r.hi_sum = ps_acc_value(&hi);
    r.traffic = ps_acc_value(&tr);
    r.lo_traffic = ps_acc_value(&ltr);
    r.hi_traffic = ps_acc_value(&htr);
    return r;
}

static double ps_min_act(const ps_range *r)
{
    return r->lo_inf > 0 ? -HUGE_VAL : r->lo_sum;
}

static double ps_max_act(const ps_range *r)
{
    return r->hi_inf > 0 ? HUGE_VAL : r->hi_sum;
}

static double ps_round_tol(double scale)
{
    return PRESOLVE_ROUND_ULPS * DBL_EPSILON * (scale > 1.0 ? scale : 1.0);
}

static double ps_side_tol(double traffic)
{
    return 8.0 * DBL_EPSILON * (traffic > 1.0 ? traffic : 1.0);
}

#ifndef JAOS_PRESOLVE_IMPLIED_FREE_ULPS_VALUE
#define JAOS_PRESOLVE_IMPLIED_FREE_ULPS_VALUE 8
#endif
constexpr double PRESOLVE_IMPLIED_FREE_ULPS =
    JAOS_PRESOLVE_IMPLIED_FREE_ULPS_VALUE;

static double ps_implied_free_margin(double scale)
{
    return PRESOLVE_IMPLIED_FREE_ULPS * DBL_EPSILON *
           (scale > 1.0 ? scale : 1.0);
}

constexpr double PRESOLVE_IMPLIED_PIVOT = 0.01;
constexpr double PRESOLVE_DUAL_SLIP = 1e-9;
constexpr int64_t JM_PRESOLVE_COLUMN_PASSES = 4;
constexpr double PRESOLVE_COLUMN_SHARE = 0.1;

static double ps_bound_scale(double a, double b)
{
    double s = 1.0;
    if (isfinite(a) && fabs(a) > s)
        s = fabs(a);
    if (isfinite(b) && fabs(b) > s)
        s = fabs(b);
    return s;
}

bool jm_box_inverted(double lower, double upper)
{
    return lower > upper + ps_round_tol(ps_bound_scale(lower, upper));
}

#ifndef NDEBUG

static bool ps_traffic_usable(double rl, double ru, double traffic)
{
    if (!isfinite(rl) && !isfinite(ru))
        return true;
    return isfinite(traffic);
}
#endif

void jm_presolve_init(jm_presolve *p)
{
    memset(p, 0, sizeof *p);

    p->proof_index = -1;
}

static void ps_free_reduced(jaos_model *r)
{
    free(r->col_cost);
    free(r->col_lower);
    free(r->col_upper);
    free(r->row_lower);
    free(r->row_upper);
    free(r->a_start);
    free(r->a_index);
    free(r->a_value);
    free(r->ar_start);
    free(r->ar_index);
    free(r->ar_value);
    free(r->row_scale);
    free(r->col_scale);
    free(r->sol_col);
    free(r->sol_row);
    free(r->sol_dual);
    free(r->sol_redcost);
    free(r->sol_col_status);
    free(r->sol_row_status);
    free(r->sol_farkas);
    free(r->sol_ray);
    free(r->start_col_status);
    free(r->start_row_status);
}

void jm_presolve_free(jm_presolve *p)
{
    ps_free_reduced(&p->reduced);
    if (p->aggregated)
        ps_free_reduced(&p->stage1);

    free(p->orig_col);
    free(p->orig_row);
    free(p->col_map);
    free(p->row_map);
    free(p->arena);
    free(p->agg);
    free(p->agg_pidx);
    free(p->agg_pval);
    free(p->agg_col_map);
    free(p->agg_row_map);
    free(p->agg_orig_col);
    free(p->agg_orig_row);
    memset(p, 0, sizeof *p);
}

static bool ps_push(jm_presolve *p, jm_presolve_rec rec)
{

    assert(rec.index >= 0);
    if (!JM_GROW(p->arena, p->arena_cap, p->arena_len + 1))
        return false;
    p->arena[p->arena_len++] = rec;
    return true;
}

static bool ps_empty_col_value(double cl, double cu, double cost,
                               double *out_v)
{
    if (cost > 0.0) {
        if (isfinite(cl)) { *out_v = cl; return true; }
        return false;
    }
    if (cost < 0.0) {
        if (isfinite(cu)) { *out_v = cu; return true; }
        return false;
    }
    if (isfinite(cl)) { *out_v = cl; return true; }
    if (isfinite(cu)) { *out_v = cu; return true; }
    *out_v = 0.0;
    return true;
}

typedef struct {
    const jaos_model *m;
    jm_presolve *p;
    jm_work *w;
    const ps_rowwise *rw;
    double sigma;
    bool *col_dead, *row_dead, *row_frozen, *pending, *moved;
    double *traffic, *cl, *cu, *cost, *rl, *ru;
    ps_acc *rl_acc, *ru_acc;
    int64_t *col_deg, *row_deg;

    bool *loose;
    double *ilo, *ihi;
    int64_t *ilo_row, *ihi_row;
    double *ylo, *yhi;
    int64_t *ylo_col, *yhi_col;
} ps_state;

static bool ps_fix_dominated(ps_state *S, int64_t j, double v)
{
    const jaos_model *const m = S->m;
    S->p->reduced.obj_offset += S->cost[j] * v;
    jm_work_add(S->w, (m->a_start[j + 1] - m->a_start[j]) * JM_WORK_NONZERO);
    for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
        const int64_t i = m->a_index[k];
        if (S->row_dead[i])
            continue;
        const double t = m->a_value[k] * v;
        ps_bound_shift(&S->rl_acc[i], &S->rl[i], t);
        ps_bound_shift(&S->ru_acc[i], &S->ru[i], t);
        S->traffic[i] += fabs(t);
        S->row_deg[i]--;
    }
    S->col_dead[j] = true;
    S->p->counts.dominated_col++;
    return ps_push(S->p, (jm_presolve_rec){ .tag = JM_PS_FIXED_COL, .index = j,
                                            .value = v, .cost = S->cost[j] });
}

static void ps_implied_bounds(ps_state *S)
{
    const ps_rowwise *const rw = S->rw;
    for (int64_t j = 0; j < S->m->num_col; j++) {
        S->ilo[j] = -HUGE_VAL;
        S->ihi[j] = HUGE_VAL;
        S->ilo_row[j] = S->ihi_row[j] = -1;
    }
    for (int64_t i = 0; i < S->m->num_row; i++) {
        if (S->row_dead[i] || S->row_deg[i] < 2)
            continue;
        const ps_range g = ps_row_range(rw, i, S->cl, S->cu, S->col_dead, -1);
        jm_work_add(S->w, S->row_deg[i] * JM_WORK_NONZERO);
        const double rl = S->rl[i], ru = S->ru[i];
        const bool from_up = isfinite(ru) && g.lo_inf <= 1;
        const bool from_lo = isfinite(rl) && g.hi_inf <= 1;
        if (!from_up && !from_lo)
            continue;
        jm_work_add(S->w, S->row_deg[i] * JM_WORK_NONZERO);
        double top = 0.0;
        for (int64_t k = rw->rs[i]; k < rw->rs[i + 1]; k++)
            if (!S->col_dead[rw->ridx[k]] && fabs(rw->rval[k]) > top)
                top = fabs(rw->rval[k]);
        double scale = g.traffic > S->traffic[i] ? g.traffic : S->traffic[i];
        scale = ps_bound_scale(scale, ps_bound_scale(rl, ru));
        if (!isfinite(scale))
            continue;
        for (int64_t k = rw->rs[i]; k < rw->rs[i + 1]; k++) {
            const int64_t j = rw->ridx[k];
            const double a = rw->rval[k];
            if (S->col_dead[j] || fabs(a) < PRESOLVE_IMPLIED_PIVOT * top)
                continue;
            const double at_min = a > 0.0 ? S->cl[j] : S->cu[j];
            const double at_max = a > 0.0 ? S->cu[j] : S->cl[j];
            const double slip = ps_implied_free_margin(scale) / fabs(a);
            if (from_up && (g.lo_inf == 0 || !isfinite(at_min))) {
                const double rest = isfinite(at_min) ? g.lo_sum - a * at_min
                                                     : g.lo_sum;
                const double v = (ru - rest) / a;
                if (a > 0.0 && v + slip < S->ihi[j]) {
                    S->ihi[j] = v + slip;
                    S->ihi_row[j] = i;
                } else if (a < 0.0 && v - slip > S->ilo[j]) {
                    S->ilo[j] = v - slip;
                    S->ilo_row[j] = i;
                }
            }
            if (from_lo && (g.hi_inf == 0 || !isfinite(at_max))) {
                const double rest = isfinite(at_max) ? g.hi_sum - a * at_max
                                                     : g.hi_sum;
                const double v = (rl - rest) / a;
                if (a > 0.0 && v - slip > S->ilo[j]) {
                    S->ilo[j] = v - slip;
                    S->ilo_row[j] = i;
                } else if (a < 0.0 && v + slip < S->ihi[j]) {
                    S->ihi[j] = v + slip;
                    S->ihi_row[j] = i;
                }
            }
        }
    }
}

static bool ps_row_held(const ps_state *S, int64_t source, int64_t row)
{
    return source >= 0 && source != row && !S->row_dead[source];
}

static bool ps_rows_held_elsewhere(ps_state *S, bool *changed)
{
    const ps_rowwise *const rw = S->rw;
    for (int64_t i = 0; i < S->m->num_row; i++) {
        if (S->row_dead[i] || S->row_frozen[i] || S->row_deg[i] < 2)
            continue;
        ps_acc lo = {0.0, 0.0}, hi = {0.0, 0.0};
        double lo_tr = 0.0, hi_tr = 0.0;
        bool lo_open = !isfinite(S->rl[i]), hi_open = !isfinite(S->ru[i]);
        const bool want_lo = !lo_open, want_hi = !hi_open;
        int64_t used = 0, read = 0;
        for (int64_t k = rw->rs[i]; k < rw->rs[i + 1]; k++) {
            const int64_t j = rw->ridx[k];
            const double a = rw->rval[k];
            if (S->col_dead[j] || a == 0.0)
                continue;
            read++;
            double cl = S->cl[j], cu = S->cu[j];
            const bool tl = S->ilo[j] > cl && ps_row_held(S, S->ilo_row[j], i);
            const bool tu = S->ihi[j] < cu && ps_row_held(S, S->ihi_row[j], i);
            cl = tl ? S->ilo[j] : cl;
            cu = tu ? S->ihi[j] : cu;
            const double t_lo = a > 0.0 ? a * cl : a * cu;
            const double t_hi = a > 0.0 ? a * cu : a * cl;
            if ((want_lo && !isfinite(t_lo)) || (want_hi && !isfinite(t_hi))) {
                used = 0;
                break;
            }
            used += (want_lo && (a > 0.0 ? tl : tu)) +
                    (want_hi && (a > 0.0 ? tu : tl));
            if (want_lo) {
                ps_acc_add(&lo, t_lo);
                lo_tr += fabs(t_lo);
            }
            if (want_hi) {
                ps_acc_add(&hi, t_hi);
                hi_tr += fabs(t_hi);
            }
        }
        jm_work_add(S->w, read * JM_WORK_NONZERO);
        if (used == 0)
            continue;
        if ((want_lo && ps_acc_value(&lo) < S->rl[i] - ps_side_tol(lo_tr)) ||
            (want_hi && ps_acc_value(&hi) > S->ru[i] + ps_side_tol(hi_tr)))
            continue;
        if (!ps_push(S->p, (jm_presolve_rec){ .tag = JM_PS_REDUNDANT_ROW,
                                              .index = i }))
            return false;
        for (int64_t k = rw->rs[i]; k < rw->rs[i + 1]; k++)
            if (!S->col_dead[rw->ridx[k]])
                S->col_deg[rw->ridx[k]]--;
        S->row_dead[i] = true;
        S->p->counts.redundant_row++;
        S->p->counts.tightened_bound += used;
        *changed = true;
    }
    return true;
}

static void ps_sign_bounds(const ps_state *S, int64_t i, double *lo, double *hi)
{
    *lo = isfinite(S->ru[i]) ? -HUGE_VAL : 0.0;
    *hi = isfinite(S->rl[i]) ? HUGE_VAL : 0.0;
}

static bool ps_open(const ps_state *S, int64_t j, bool up, bool *relax)
{
    const double own = up ? S->cu[j] : S->cl[j];
    *relax = false;
    if (!isfinite(own))
        return true;
    const int64_t r = up ? S->ihi_row[j] : S->ilo_row[j];
    if (r < 0 || S->row_dead[r] || S->loose[r] ||
        !isfinite(up ? S->cl[j] : S->cu[j]))
        return false;
    *relax = up ? S->ihi[j] <= own : S->ilo[j] >= own;
    return *relax;
}

static void ps_dual_bounds(ps_state *S)
{
    const jaos_model *const m = S->m;
    for (int64_t i = 0; i < m->num_row; i++) {
        ps_sign_bounds(S, i, &S->ylo[i], &S->yhi[i]);
        S->ylo_col[i] = S->yhi_col[i] = -1;
    }
    for (int64_t j = 0; j < m->num_col; j++) {
        if (S->col_dead[j] || S->col_deg[j] == 0)
            continue;
        bool relax;
        const bool up = ps_open(S, j, true, &relax);
        const bool down = ps_open(S, j, false, &relax);
        if (!up && !down)
            continue;
        const double c = S->sigma * S->cost[j];
        int64_t lo_inf = 0, hi_inf = 0, lo_at = -1, hi_at = -1;
        jm_work_add(S->w, S->col_deg[j] * JM_WORK_NONZERO);
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double a = m->a_value[k];
            if (S->row_dead[i] || a == 0.0)
                continue;
            double lo, hi;
            ps_sign_bounds(S, i, &lo, &hi);
            if (!isfinite(a > 0.0 ? lo : hi)) {
                lo_inf++;
                lo_at = k;
            }
            if (!isfinite(a > 0.0 ? hi : lo)) {
                hi_inf++;
                hi_at = k;
            }
        }
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double a = m->a_value[k];
            if (S->row_dead[i] || a == 0.0)
                continue;
            const double v = c / a;
            if (up && (lo_inf == 0 || (lo_inf == 1 && lo_at == k))) {
                if (a > 0.0 && v < S->yhi[i]) {
                    S->yhi[i] = v;
                    S->yhi_col[i] = 2 * j + 1;
                } else if (a < 0.0 && v > S->ylo[i]) {
                    S->ylo[i] = v;
                    S->ylo_col[i] = 2 * j + 1;
                }
            }
            if (down && (hi_inf == 0 || (hi_inf == 1 && hi_at == k))) {
                if (a > 0.0 && v > S->ylo[i]) {
                    S->ylo[i] = v;
                    S->ylo_col[i] = 2 * j;
                } else if (a < 0.0 && v < S->yhi[i]) {
                    S->yhi[i] = v;
                    S->yhi_col[i] = 2 * j;
                }
            }
        }
    }
}

static bool ps_col_held(const ps_state *S, int64_t source, int64_t col,
                        int64_t *need)
{
    const int64_t j = source >> 1;
    bool relax;
    if (source < 0 || j == col || S->col_dead[j] ||
        !ps_open(S, j, (source & 1) != 0, &relax))
        return false;
    if (!relax)
        return true;
    if (*need >= 0 && *need != source)
        return false;
    *need = source;
    return true;
}

static void ps_relax(ps_state *S, int64_t j, bool up)
{
    *(up ? &S->cu[j] : &S->cl[j]) = up ? HUGE_VAL : -HUGE_VAL;
    for (int64_t k = S->m->a_start[j]; k < S->m->a_start[j + 1]; k++)
        S->loose[S->m->a_index[k]] = true;
    S->moved[j] = true;
    S->pending[j] = true;
    S->p->counts.tightened_bound++;
}

static bool ps_dominated(ps_state *S, bool *changed)
{
    const jaos_model *const m = S->m;
    ps_dual_bounds(S);
    for (int64_t j = 0; j < m->num_col; j++) {
        if (S->col_dead[j] || S->col_deg[j] == 0 || S->cl[j] == S->cu[j])
            continue;
        double lo = S->sigma * S->cost[j], hi = lo, size = fabs(lo);
        int64_t lo_need = -1, hi_need = -1, read = 0;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double a = m->a_value[k];
            if (S->row_dead[i] || a == 0.0)
                continue;
            read++;
            double yl, yh;
            ps_sign_bounds(S, i, &yl, &yh);
            if (ps_col_held(S, S->ylo_col[i], j, a > 0.0 ? &hi_need : &lo_need))
                yl = S->ylo[i];
            if (ps_col_held(S, S->yhi_col[i], j, a > 0.0 ? &lo_need : &hi_need))
                yh = S->yhi[i];
            lo -= a * (a > 0.0 ? yh : yl);
            hi -= a * (a > 0.0 ? yl : yh);
            size += fabs(a) * ((isfinite(yl) ? fabs(yl) : 0.0) +
                               (isfinite(yh) ? fabs(yh) : 0.0));
            if (!(lo > -HUGE_VAL) && !(hi < HUGE_VAL))
                break;
        }
        jm_work_add(S->w, read * JM_WORK_NONZERO);
        const double tol = ps_round_tol(size);
        const double least = tol <= PRESOLVE_DUAL_SLIP ? -tol : tol;
        const bool down = lo >= least && isfinite(S->cl[j]);
        const bool up = !down && hi <= -least && isfinite(S->cu[j]);
        if (!down && !up)
            continue;
        const int64_t need = down ? lo_need : hi_need;
        if (need >= 0)
            ps_relax(S, need >> 1, (need & 1) != 0);
        if (!ps_fix_dominated(S, j, down ? S->cl[j] : S->cu[j]))
            return false;
        *changed = true;
    }
    return true;
}

typedef struct {
    uint64_t hash;
    int64_t col;
} ps_key;

static int ps_key_order(const void *a, const void *b)
{
    const ps_key *const x = a, *const y = b;
    if (x->hash != y->hash)
        return x->hash < y->hash ? -1 : 1;
    return (x->col > y->col) - (x->col < y->col);
}

static uint64_t ps_mix(uint64_t h)
{
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    h *= 0xc4ceb9fe1a85ec53ULL;
    return h ^ (h >> 33);
}

static int64_t ps_first_entry(const ps_state *S, int64_t j)
{
    int64_t at = -1;
    for (int64_t k = S->m->a_start[j]; k < S->m->a_start[j + 1]; k++)
        if (!S->row_dead[S->m->a_index[k]] && S->m->a_value[k] != 0.0 &&
            (at < 0 || S->m->a_index[k] < S->m->a_index[at]))
            at = k;
    return at;
}

static uint64_t ps_column_key(const ps_state *S, int64_t j, double lead)
{
    uint64_t h = 0;
    for (int64_t k = S->m->a_start[j]; k < S->m->a_start[j + 1]; k++) {
        if (S->row_dead[S->m->a_index[k]] || S->m->a_value[k] == 0.0)
            continue;
        const double v = S->m->a_value[k] / lead;
        uint64_t bits;
        memcpy(&bits, &v, sizeof bits);
        h += ps_mix(bits + ps_mix((uint64_t)S->m->a_index[k] + 1));
    }
    return h;
}

static bool ps_proportional(const ps_state *S, const double *of_j, int64_t k,
                            double s, int64_t entries)
{
    int64_t n = 0;
    for (int64_t t = S->m->a_start[k]; t < S->m->a_start[k + 1]; t++) {
        const int64_t i = S->m->a_index[t];
        if (S->row_dead[i] || S->m->a_value[t] == 0.0)
            continue;
        if (of_j[i] == 0.0 || s * of_j[i] != S->m->a_value[t])
            return false;
        n++;
    }
    return n == entries;
}

static bool ps_fix_by_pair(ps_state *S, int64_t from, int64_t to, double s,
                           double delta, bool *done)
{
    for (int side = 0; side < 2 && !*done; side++) {
        const bool low = side == 0, up = (s > 0.0) == low;
        const double v = low ? S->cl[to] : S->cu[to];
        bool relax;
        if ((low ? delta < 0.0 : delta > 0.0) || !isfinite(v) ||
            !ps_open(S, from, up, &relax))
            continue;
        if (relax)
            ps_relax(S, from, up);
        *done = true;
        return ps_fix_dominated(S, to, v);
    }
    return true;
}

static bool ps_pair(ps_state *S, int64_t j, int64_t k, double s, bool *changed)
{
    const double cj = S->sigma * S->cost[j], ck = S->sigma * S->cost[k];
    double delta = ck - s * cj;
    if (fabs(delta) <= ps_round_tol(0.0) * (fabs(ck) + fabs(s * cj)))
        delta = 0.0;

    bool done = false;
    if (!ps_fix_by_pair(S, j, k, s, delta, &done))
        return false;
    if (!done && !ps_fix_by_pair(S, k, j, 1.0 / s, -delta / s, &done))
        return false;
    if (done) {
        *changed = true;
        return true;
    }
    if (delta != 0.0)
        return true;

    const double kl = s > 0.0 ? s * S->cl[k] : s * S->cu[k];
    const double ku = s > 0.0 ? s * S->cu[k] : s * S->cl[k];
    const double lo = S->cl[j] + kl, hi = S->cu[j] + ku;
    if (isnan(lo) || isnan(hi))
        return true;
    if (!isfinite(lo) && !isfinite(hi)) {
        const double bj = isfinite(S->cl[j]) ? S->cl[j] : S->cu[j];
        const double bk = isfinite(S->cl[k]) ? S->cl[k] : S->cu[k];
        if (!isfinite(bj) || !isfinite(bk) || bj + s * bk != 0.0)
            return true;
    }
    if (!ps_push(S->p, (jm_presolve_rec){
            .tag = JM_PS_DUPLICATE_COL, .index = k, .index2 = j, .coef = s,
            .cost = S->cost[k], .lo = S->cl[k], .hi = S->cu[k],
            .row_lo = S->cl[j], .row_hi = S->cu[j] }))
        return false;
    for (int64_t t = S->m->a_start[k]; t < S->m->a_start[k + 1]; t++)
        if (!S->row_dead[S->m->a_index[t]])
            S->row_deg[S->m->a_index[t]]--;
    S->col_dead[k] = true;
    S->cl[j] = lo;
    S->cu[j] = hi;
    S->ilo_row[j] = S->ihi_row[j] = -1;
    S->moved[j] = true;
    S->pending[j] = true;
    S->p->counts.duplicate_col++;
    *changed = true;
    return true;
}

static bool ps_duplicates(ps_state *S, bool *changed)
{
    const jaos_model *const m = S->m;
    ps_key *const key = jm_alloc_array(m->num_col, sizeof *key);
    double *const of_j = jm_calloc_array(m->num_row, sizeof *of_j);
    bool ok = key && of_j;
    int64_t n = 0;
    for (int64_t j = 0; ok && j < m->num_col; j++) {
        if (S->col_dead[j] || S->col_deg[j] == 0 || S->cl[j] == S->cu[j])
            continue;
        const int64_t at = ps_first_entry(S, j);
        if (at < 0)
            continue;
        key[n++] = (ps_key){ ps_column_key(S, j, m->a_value[at]), j };
        jm_work_add(S->w, S->col_deg[j] * JM_WORK_NONZERO);
    }
    if (ok && n > 1)
        qsort(key, (size_t)n, sizeof *key, ps_key_order);
    for (int64_t a = 0; ok && a < n;) {
        int64_t b = a + 1;
        while (b < n && key[b].hash == key[a].hash)
            b++;
        for (int64_t g = a; ok && g + 1 < b; g++) {
            int64_t j = key[g].col;
            if (S->col_dead[j])
                continue;
            const double lead = m->a_value[ps_first_entry(S, j)];
            int64_t entries = 0;
            for (int64_t t = m->a_start[j]; t < m->a_start[j + 1]; t++)
                if (!S->row_dead[m->a_index[t]] && m->a_value[t] != 0.0) {
                    of_j[m->a_index[t]] = m->a_value[t];
                    entries++;
                }
            for (int64_t h = g + 1; ok && h < b && !S->col_dead[j]; h++) {
                const int64_t k = key[h].col;
                if (S->col_dead[k])
                    continue;
                const double s = m->a_value[ps_first_entry(S, k)] / lead;
                jm_work_add(S->w, entries * JM_WORK_NONZERO);
                if (!isfinite(s) || s == 0.0 ||
                    !ps_proportional(S, of_j, k, s, entries))
                    continue;
                ok = ps_pair(S, j, k, s, changed);
            }
            for (int64_t t = m->a_start[j]; t < m->a_start[j + 1]; t++)
                of_j[m->a_index[t]] = 0.0;
        }
        a = b;
    }
    free(key);
    free(of_j);
    return ok;
}

static bool ps_columns(ps_state *S, bool *changed)
{
    const int64_t nc = S->m->num_col, nr = S->m->num_row;
    S->loose = jm_calloc_array(nr, sizeof *S->loose);
    S->ilo = jm_alloc_array(nc, sizeof *S->ilo);
    S->ihi = jm_alloc_array(nc, sizeof *S->ihi);
    S->ilo_row = jm_alloc_array(nc, sizeof *S->ilo_row);
    S->ihi_row = jm_alloc_array(nc, sizeof *S->ihi_row);
    S->ylo = jm_alloc_array(nr, sizeof *S->ylo);
    S->yhi = jm_alloc_array(nr, sizeof *S->yhi);
    S->ylo_col = jm_alloc_array(nr, sizeof *S->ylo_col);
    S->yhi_col = jm_alloc_array(nr, sizeof *S->yhi_col);
    bool ok = S->loose && S->ilo && S->ihi && S->ilo_row && S->ihi_row && S->ylo &&
              S->yhi && S->ylo_col && S->yhi_col;
    if (ok) {
        ps_implied_bounds(S);
        ok = ps_rows_held_elsewhere(S, changed) && ps_dominated(S, changed) &&
             ps_duplicates(S, changed);
    }
    free(S->loose);
    free(S->ilo); free(S->ihi); free(S->ilo_row); free(S->ihi_row);
    free(S->ylo); free(S->yhi); free(S->ylo_col); free(S->yhi_col);
    return ok;
}

typedef struct {
    char *held;
    jm_presolve_counts counts;
    int64_t arena_len, live;
    double offset;
    int64_t rounds;
    bool undone;
} ps_mark;

static int64_t ps_live(const ps_state *S)
{
    int64_t n = 0;
    for (int64_t j = 0; j < S->m->num_col; j++)
        n += !S->col_dead[j];
    for (int64_t i = 0; i < S->m->num_row; i++)
        n += !S->row_dead[i];
    return n;
}

static bool ps_frozen_row_fails(ps_state *S)
{
    for (int64_t i = 0; i < S->m->num_row; i++) {
        if (S->row_dead[i] || !S->row_frozen[i])
            continue;
        const ps_range g = ps_row_range(S->rw, i, S->cl, S->cu, S->col_dead, -1);
        jm_work_add(S->w, (S->rw->rs[i + 1] - S->rw->rs[i]) * JM_WORK_NONZERO);

        double act = 1.0, bound = 1.0;
        if (isfinite(g.traffic) && g.traffic > act)
            act = g.traffic;
        if (isfinite(S->traffic[i]) && S->traffic[i] > bound)
            bound = S->traffic[i];
        const double tol = ps_round_tol(act) + ps_round_tol(bound);
        const bool over = isfinite(S->ru[i]) && ps_min_act(&g) > S->ru[i] + tol;
        const bool under = isfinite(S->rl[i]) && ps_max_act(&g) < S->rl[i] - tol;
        if (over || under) {
            S->p->proof_index = i;
            S->p->proof_sign = over ? -1.0 : 1.0;
            return true;
        }
    }
    return false;
}

static bool ps_pays(const ps_state *S, const ps_mark *k)
{
    return (double)(k->live - ps_live(S)) >=
           PRESOLVE_COLUMN_SHARE * (double)k->live;
}

static bool ps_copy_state(ps_state *S, ps_mark *k, bool back)
{
    const size_t nc = (size_t)S->m->num_col, nr = (size_t)S->m->num_row;
    const struct { void *at; size_t size; } part[] = {
        { S->col_dead, nc * sizeof *S->col_dead },
        { S->row_dead, nr * sizeof *S->row_dead },
        { S->row_frozen, nr * sizeof *S->row_frozen },
        { S->pending, nc * sizeof *S->pending },
        { S->moved, nc * sizeof *S->moved },
        { S->traffic, nr * sizeof *S->traffic },
        { S->cl, nc * sizeof *S->cl },
        { S->cu, nc * sizeof *S->cu },
        { S->cost, nc * sizeof *S->cost },
        { S->rl, nr * sizeof *S->rl },
        { S->ru, nr * sizeof *S->ru },
        { S->rl_acc, nr * sizeof *S->rl_acc },
        { S->ru_acc, nr * sizeof *S->ru_acc },
        { S->col_deg, nc * sizeof *S->col_deg },
        { S->row_deg, nr * sizeof *S->row_deg },
    };
    size_t size = 0;
    for (size_t t = 0; t < sizeof part / sizeof *part; t++)
        size += part[t].size;
    if (!back) {
        k->held = malloc(size > 0 ? size : 1);
        if (k->held == nullptr)
            return false;
        k->counts = S->p->counts;
        k->arena_len = S->p->arena_len;
        k->offset = S->p->reduced.obj_offset;
        k->live = ps_live(S);
    } else {
        S->p->counts = k->counts;
        S->p->arena_len = k->arena_len;
        S->p->reduced.obj_offset = k->offset;
    }
    size_t at = 0;
    for (size_t t = 0; t < sizeof part / sizeof *part; t++) {
        if (part[t].size > 0)
            memcpy(back ? (char *)part[t].at : k->held + at,
                   back ? k->held + at : (const char *)part[t].at, part[t].size);
        at += part[t].size;
    }
    jm_work_add(S->w, S->m->num_col + S->m->num_row);
    return true;
}

static bool ps_fall_back(ps_state *S, ps_mark *k)
{
    if (k->held == nullptr || k->undone)
        return false;
    (void)ps_copy_state(S, k, true);
    k->undone = true;
    S->p->proof_index = -1;
    S->p->proof_sign = 0.0;
    return true;
}

JAOS_NODISCARD jaos_status jm_presolve_run(const jaos_model *m, jm_presolve *p,
                                           jm_work *w)
{
    const int64_t nr = m->num_row, nc = m->num_col;

    const double sigma = (m->sense == JAOS_MAXIMIZE) ? -1.0 : 1.0;

    bool *col_dead = jm_calloc_array(nc, sizeof *col_dead);
    bool *row_dead = jm_calloc_array(nr, sizeof *row_dead);
    bool *row_frozen = jm_calloc_array(nr, sizeof *row_frozen);

    bool *col_pending_dual = jm_calloc_array(nc, sizeof *col_pending_dual);
    bool *col_moved = jm_calloc_array(nc, sizeof *col_moved);

    double *row_traffic = jm_calloc_array(nr, sizeof *row_traffic);
    double *cur_cl = jm_alloc_array(nc, sizeof *cur_cl);
    double *cur_cu = jm_alloc_array(nc, sizeof *cur_cu);

    double *cur_cost = jm_alloc_array(nc, sizeof *cur_cost);
    double *cur_rl = jm_alloc_array(nr, sizeof *cur_rl);
    double *cur_ru = jm_alloc_array(nr, sizeof *cur_ru);

    ps_acc *cur_rl_acc = jm_calloc_array(nr, sizeof *cur_rl_acc);
    ps_acc *cur_ru_acc = jm_calloc_array(nr, sizeof *cur_ru_acc);
    int64_t *col_deg = jm_alloc_array(nc, sizeof *col_deg);
    int64_t *row_deg = jm_alloc_array(nr, sizeof *row_deg);
    ps_rowwise rw = {0};
    ps_mark mark = {0};

    bool ok = col_dead && row_dead && row_frozen && col_pending_dual && col_moved &&
              row_traffic && cur_cl && cur_cu && cur_cost &&
              cur_rl && cur_ru && cur_rl_acc && cur_ru_acc &&
              col_deg && row_deg && ps_build_rowwise(m, &rw);

    jaos_status ret = JAOS_OK;
    if (!ok) {
        ret = JAOS_ERR_OUT_OF_MEMORY;
        goto cleanup_scratch;
    }

    for (int64_t j = 0; j < nc; j++) {
        cur_cl[j] = m->col_lower[j];
        cur_cu[j] = m->col_upper[j];
        cur_cost[j] = m->col_cost[j];
        col_deg[j] = m->a_start[j + 1] - m->a_start[j];
    }
    for (int64_t i = 0; i < nr; i++) {
        cur_rl[i] = m->row_lower[i];
        cur_ru[i] = m->row_upper[i];
        cur_rl_acc[i].sum = cur_rl[i];
        cur_ru_acc[i].sum = cur_ru[i];
        row_deg[i] = rw.rs[i + 1] - rw.rs[i];
    }

    p->outcome = JM_PRESOLVE_NONE;

    const bool from_basis = jm_starts_from_basis(m);

    ps_state S = {
        .m = m, .p = p, .w = w, .rw = &rw, .sigma = sigma,
        .col_dead = col_dead, .row_dead = row_dead, .row_frozen = row_frozen,
        .pending = col_pending_dual, .moved = col_moved,
        .traffic = row_traffic, .cl = cur_cl, .cu = cur_cu, .cost = cur_cost,
        .rl = cur_rl, .ru = cur_ru, .rl_acc = cur_rl_acc, .ru_acc = cur_ru_acc,
        .col_deg = col_deg, .row_deg = row_deg };

    int64_t rounds_done = 0, passes = 0;
    {
    int64_t cap = nr + nc + 1;
    if (JM_PRESOLVE_ROUNDS < cap)
        cap = JM_PRESOLVE_ROUNDS;

    for (int64_t round = 0; round < cap; round++) {
        if (jm_past(p->deadline))
            break;
        bool changed = false;

        for (int64_t i = 0; i < nr; i++) {
            if (row_dead[i] || row_frozen[i])
                continue;

            if (row_deg[i] == 0) {

                double etol = 0.0;
                assert(ps_traffic_usable(cur_rl[i], cur_ru[i], row_traffic[i]));
                if (row_traffic[i] > 0.0) {
                    const double scale = isfinite(row_traffic[i])
                        ? row_traffic[i]
                        : ps_bound_scale(cur_rl[i], cur_ru[i]);

                    etol = ps_round_tol(scale);
                }
                if (cur_rl[i] > etol || cur_ru[i] < -etol) {
                    if (ps_fall_back(&S, &mark))
                        goto settled;
                    p->outcome = JM_PRESOLVE_INFEASIBLE;

                    p->proof_index = i;
                    p->proof_sign = cur_rl[i] > etol ? 1.0 : -1.0;
                    goto done;
                }
                if (!ps_push(p, (jm_presolve_rec){
                        .tag = JM_PS_EMPTY_ROW, .index = i })) {
                    ret = JAOS_ERR_OUT_OF_MEMORY;
                    goto cleanup_scratch;
                }
                row_dead[i] = true;
                p->counts.empty_row++;
                changed = true;
                continue;
            }

            if (row_deg[i] == 1) {
                int64_t j = -1;
                double a = 0.0;
                for (int64_t k = rw.rs[i]; k < rw.rs[i + 1]; k++) {
                    if (!col_dead[rw.ridx[k]]) {
                        j = rw.ridx[k];
                        a = rw.rval[k];
                        break;
                    }
                }
                assert(j >= 0);

                if (col_deg[j] == 1 && cur_cost[j] == 0.0 &&
                    !isfinite(cur_cl[j]) && !isfinite(cur_cu[j])) {
                    jm_work_add(w, JM_WORK_NONZERO);
                    if (!ps_push(p, (jm_presolve_rec){
                            .tag = JM_PS_FREE_COL_SINGLETON,
                            .index = i, .index2 = j, .coef = a,
                            .lo = cur_rl[i], .hi = cur_ru[i] })) {
                        ret = JAOS_ERR_OUT_OF_MEMORY;
                        goto cleanup_scratch;
                    }
                    col_dead[j] = true;
                    row_dead[i] = true;
                    p->counts.free_col_singleton++;
                    changed = true;
                    continue;
                }

                double implied_lo, implied_hi;
                if (a > 0.0) {
                    implied_lo = isfinite(cur_rl[i]) ? cur_rl[i] / a : -HUGE_VAL;
                    implied_hi = isfinite(cur_ru[i]) ? cur_ru[i] / a : HUGE_VAL;
                } else {
                    implied_lo = isfinite(cur_ru[i]) ? cur_ru[i] / a : -HUGE_VAL;
                    implied_hi = isfinite(cur_rl[i]) ? cur_rl[i] / a : HUGE_VAL;
                }

                const bool tightens_lo = implied_lo > cur_cl[j];
                const bool tightens_hi = implied_hi < cur_cu[j];
                const double new_lo = implied_lo > cur_cl[j] ? implied_lo
                                                             : cur_cl[j];
                const double new_hi = implied_hi < cur_cu[j] ? implied_hi
                                                             : cur_cu[j];

                jm_work_add(w, JM_WORK_NONZERO);

                double fold_lo = new_lo, fold_hi = new_hi;

                assert(ps_traffic_usable(cur_rl[i], cur_ru[i], row_traffic[i]));
                double bscale = ps_bound_scale(new_lo, new_hi);
                if (row_traffic[i] > 0.0 && isfinite(row_traffic[i])) {
                    const double tscale = row_traffic[i] / fabs(a);
                    if (tscale > bscale)
                        bscale = tscale;
                }

                const double btol = ps_round_tol(bscale);

                if (new_lo > new_hi + btol) {

                    if (ps_fall_back(&S, &mark))
                        goto settled;
                    p->outcome = JM_PRESOLVE_INFEASIBLE;
                    if (implied_lo > cur_cu[j]) {
                        p->proof_index = i;
                        p->proof_sign = a > 0.0 ? 1.0 : -1.0;
                    } else if (implied_hi < cur_cl[j]) {
                        p->proof_index = i;
                        p->proof_sign = a > 0.0 ? -1.0 : 1.0;
                    }
                    goto done;
                }
                if (new_lo > new_hi) {

                    const double mid = 0.5 * (new_lo + new_hi);
                    if (cur_cl[j] <= cur_cu[j]) {
                        fold_lo = fold_hi = mid < cur_cl[j] ? cur_cl[j]
                                          : mid > cur_cu[j] ? cur_cu[j]
                                                            : mid;
                        assert(fold_lo >= cur_cl[j] && fold_hi <= cur_cu[j]);
                    } else {

                        fold_lo = fold_hi = mid;
                    }
                }

                if (!ps_push(p, (jm_presolve_rec){
                        .tag = JM_PS_SINGLETON_ROW,
                        .index = i, .index2 = j, .coef = a,
                        .lo = fold_lo, .hi = fold_hi,
                        .row_lo = cur_cl[j], .row_hi = cur_cu[j],
                        .row_tightens_lo = tightens_lo,
                        .row_tightens_hi = tightens_hi })) {
                    ret = JAOS_ERR_OUT_OF_MEMORY;
                    goto cleanup_scratch;
                }
                cur_cl[j] = fold_lo;
                cur_cu[j] = fold_hi;
                row_dead[i] = true;
                col_deg[j]--;
                col_pending_dual[j] = true;
                p->counts.singleton_row++;
                changed = true;
            }
        }

        for (int64_t j = 0; j < nc; j++) {
            if (col_dead[j])
                continue;

            if (cur_cl[j] == cur_cu[j] &&
                !(m->cfg.node_solve && m->start_col_status != nullptr &&
                  m->start_row_status != nullptr &&
                  m->start_col_status[j] == JAOS_BASIS_BASIC)) {
                const double v = cur_cl[j];
                p->reduced.obj_offset += cur_cost[j] * v;
                jm_work_add(w, (m->a_start[j + 1] - m->a_start[j]) *
                               JM_WORK_NONZERO);
                for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
                    const int64_t i = m->a_index[k];
                    if (row_dead[i])
                        continue;
                    const double t = m->a_value[k] * v;
                    ps_bound_shift(&cur_rl_acc[i], &cur_rl[i], t);
                    ps_bound_shift(&cur_ru_acc[i], &cur_ru[i], t);
                    row_traffic[i] += fabs(t);
                    row_deg[i]--;
                }
                if (!ps_push(p, (jm_presolve_rec){
                        .tag = JM_PS_FIXED_COL, .index = j,
                        .value = v, .cost = cur_cost[j] })) {
                    ret = JAOS_ERR_OUT_OF_MEMORY;
                    goto cleanup_scratch;
                }
                col_dead[j] = true;
                p->counts.fixed_col++;
                changed = true;
                continue;
            }

            if (col_deg[j] == 0) {
                double v;
                if (!ps_empty_col_value(cur_cl[j], cur_cu[j],
                                        sigma * cur_cost[j], &v)) {
                    memset(&p->counts, 0, sizeof p->counts);
                    p->arena_len = 0;
                    p->reduced.obj_offset = 0.0;
                    p->outcome = JM_PRESOLVE_NONE;
                    p->proof_index = -1;
                    goto done;
                }
                p->reduced.obj_offset += cur_cost[j] * v;
                if (!ps_push(p, (jm_presolve_rec){
                        .tag = JM_PS_EMPTY_COL, .index = j,
                        .value = v, .cost = cur_cost[j] })) {
                    ret = JAOS_ERR_OUT_OF_MEMORY;
                    goto cleanup_scratch;
                }
                col_dead[j] = true;
                p->counts.empty_col++;
                changed = true;
                continue;
            }

            if (col_deg[j] == 1 && cur_cost[j] == 0.0) {

                assert(cur_cost[j] == 0.0);
                int64_t i = -1;
                double a = 0.0;
                for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
                    if (!row_dead[m->a_index[k]]) {
                        i = m->a_index[k];
                        a = m->a_value[k];
                        break;
                    }
                }
                assert(i >= 0);

                const bool free_col = !isfinite(cur_cl[j]) &&
                                      !isfinite(cur_cu[j]);

                if (free_col && !row_frozen[i] && row_deg[i] == 1) {

                    jm_work_add(w, JM_WORK_NONZERO);
                    if (!ps_push(p, (jm_presolve_rec){
                            .tag = JM_PS_FREE_COL_SINGLETON,
                            .index = i, .index2 = j, .coef = a,
                            .lo = cur_rl[i], .hi = cur_ru[i] })) {
                        ret = JAOS_ERR_OUT_OF_MEMORY;
                        goto cleanup_scratch;
                    }
                    col_dead[j] = true;
                    row_dead[i] = true;
                    p->counts.free_col_singleton++;
                    changed = true;
                    continue;
                }
                if (!free_col) {

                    jm_work_add(w, JM_WORK_NONZERO);
                    const double c1 = a * cur_cl[j], c2 = a * cur_cu[j];
                    const double cmin = c1 < c2 ? c1 : c2;
                    const double cmax = c1 > c2 ? c1 : c2;
                    if (!ps_push(p, (jm_presolve_rec){
                            .tag = JM_PS_SINGLETON_COL,
                            .index = i, .index2 = j, .coef = a,
                            .lo = cur_cl[j], .hi = cur_cu[j],
                            .row_lo = cur_rl[i], .row_hi = cur_ru[i] })) {
                        ret = JAOS_ERR_OUT_OF_MEMORY;
                        goto cleanup_scratch;
                    }
                    const bool lo_absorbs = isfinite(cur_rl[i]);
                    const bool hi_absorbs = isfinite(cur_ru[i]);

                    if (lo_absorbs)
                        ps_bound_shift(&cur_rl_acc[i], &cur_rl[i], cmax);
                    if (hi_absorbs)
                        ps_bound_shift(&cur_ru_acc[i], &cur_ru[i], cmin);

                    double moved = 0.0;
                    if (lo_absorbs && isfinite(cmax) && fabs(cmax) > moved)
                        moved = fabs(cmax);
                    if (hi_absorbs && isfinite(cmin) && fabs(cmin) > moved)
                        moved = fabs(cmin);

                    assert(lo_absorbs || !isfinite(cur_rl[i]));
                    assert(hi_absorbs || !isfinite(cur_ru[i]));
                    assert(moved >= 0.0 && isfinite(moved));
                    row_traffic[i] += moved;
                    col_dead[j] = true;
                    row_deg[i]--;
                    row_frozen[i] = true;
                    p->counts.singleton_col++;
                    changed = true;
                    continue;
                }

            }

            if (col_deg[j] == 1 &&
                m->a_start[j + 1] - m->a_start[j] == 1) {
                const int64_t i = m->a_index[m->a_start[j]];
                const double a = m->a_value[m->a_start[j]];

                if (a != 0.0 && !row_dead[i] && !row_frozen[i] &&
                    m->row_lower[i] == m->row_upper[i] &&
                    isfinite(cur_rl[i]) && cur_rl[i] == cur_ru[i]) {
                    const double b = cur_rl[i];
                    const ps_range rg =
                        ps_row_range(&rw, i, cur_cl, cur_cu, col_dead, j);
                    jm_work_add(w, row_deg[i] * JM_WORK_NONZERO);

                    const double minact = ps_min_act(&rg);
                    const double maxact = ps_max_act(&rg);

                    const double loside = isfinite(maxact) ? b - maxact
                                                           : -HUGE_VAL;
                    const double upside = isfinite(minact) ? b - minact
                                                           : HUGE_VAL;
                    double ilo, iup;
                    if (a > 0.0) {
                        ilo = loside / a;
                        iup = upside / a;
                    } else {
                        ilo = upside / a;
                        iup = loside / a;
                    }

                    const double margin = ps_implied_free_margin(
                        ps_bound_scale(b, rg.traffic) / fabs(a));
                    const bool lo_ok = !isfinite(cur_cl[j]) ||
                                       ilo >= cur_cl[j] + margin;
                    const bool up_ok = !isfinite(cur_cu[j]) ||
                                       iup <= cur_cu[j] - margin;

                    if (lo_ok && up_ok) {
                        const double yi = cur_cost[j] / a;
                        if (!ps_push(p, (jm_presolve_rec){
                                .tag = JM_PS_IMPLIED_FREE_COL,
                                .index = i, .index2 = j, .coef = a,
                                .value = b, .cost = cur_cost[j],
                                .lo = ilo, .hi = iup })) {
                            ret = JAOS_ERR_OUT_OF_MEMORY;
                            goto cleanup_scratch;
                        }
                        p->reduced.obj_offset += yi * b;
                        jm_work_add(w, row_deg[i] * JM_WORK_NONZERO);
                        for (int64_t kk = rw.rs[i]; kk < rw.rs[i + 1]; kk++) {
                            const int64_t k2 = rw.ridx[kk];
                            if (k2 == j || col_dead[k2])
                                continue;
                            cur_cost[k2] -= yi * rw.rval[kk];
                            col_deg[k2]--;
                        }
                        col_dead[j] = true;
                        row_dead[i] = true;
                        p->counts.implied_free_col++;
                        changed = true;
                        continue;
                    }
                }
            }
        }

        for (int64_t i = 0; i < nr; i++) {
            if (row_dead[i] || row_frozen[i] || row_deg[i] < 2)
                continue;

            const ps_range rg =
                ps_row_range(&rw, i, cur_cl, cur_cu, col_dead, -1);
            jm_work_add(w, row_deg[i] * JM_WORK_NONZERO);

            const double lo_tol = ps_side_tol(rg.lo_traffic);
            const double hi_tol = ps_side_tol(rg.hi_traffic);
            const double min_act = ps_min_act(&rg);
            const double max_act = ps_max_act(&rg);
            const double rl = cur_rl[i], ru = cur_ru[i];

            assert(ps_traffic_usable(rl, ru, row_traffic[i]));

            double ibnd = 1.0;
            if (isfinite(row_traffic[i]) && row_traffic[i] > ibnd)
                ibnd = row_traffic[i];
            const double itol_lo = lo_tol + 8.0 * DBL_EPSILON * ibnd;
            const double itol_hi = hi_tol + 8.0 * DBL_EPSILON * ibnd;
            const bool over = isfinite(ru) && min_act > ru + itol_lo;
            const bool under = isfinite(rl) && max_act < rl - itol_hi;
            if (over || under) {
                if (ps_fall_back(&S, &mark))
                    goto settled;
                p->outcome = JM_PRESOLVE_INFEASIBLE;

                p->proof_index = i;
                p->proof_sign = over ? -1.0 : 1.0;
                goto done;
            }

            const bool forced_hi = isfinite(ru) && min_act >= ru - lo_tol;
            const bool force_lo = isfinite(rl) && max_act <= rl + hi_tol;
            const bool force_hi =
                forced_hi && (!force_lo || ps_row_reads_up(m, &rw, i));
            if (force_hi || force_lo) {

                bool at_own_bounds = true;
                for (int64_t k = rw.rs[i]; k < rw.rs[i + 1]; k++) {
                    const int64_t j = rw.ridx[k];
                    if (col_dead[j] || rw.rval[k] == 0.0)
                        continue;
                    if (col_pending_dual[j]) {
                        at_own_bounds = false;
                        break;
                    }
                    const bool want_lo =
                        force_hi ? (rw.rval[k] > 0.0) : (rw.rval[k] < 0.0);
                    if (want_lo ? (cur_cl[j] != m->col_lower[j])
                                : (cur_cu[j] != m->col_upper[j])) {
                        at_own_bounds = false;
                        break;
                    }
                }

                if (at_own_bounds) {
                    int64_t nfix = 0;
                    bool oom = false;
                    for (int64_t k = rw.rs[i]; k < rw.rs[i + 1]; k++) {
                        const int64_t j = rw.ridx[k];
                        if (col_dead[j])
                            continue;
                        if (rw.rval[k] == 0.0) {

                            col_deg[j]--;
                            col_pending_dual[j] = true;
                            continue;
                        }
                        const bool want_lo = force_hi ? (rw.rval[k] > 0.0)
                                                      : (rw.rval[k] < 0.0);
                        const double v = want_lo ? cur_cl[j] : cur_cu[j];
                        assert(isfinite(v));

                        assert(v == m->col_lower[j] || v == m->col_upper[j]);

                        p->reduced.obj_offset += cur_cost[j] * v;
                        jm_work_add(w, (m->a_start[j + 1] - m->a_start[j]) *
                                       JM_WORK_NONZERO);
                        for (int64_t kk = m->a_start[j];
                             kk < m->a_start[j + 1]; kk++) {
                            const int64_t ii = m->a_index[kk];
                            if (row_dead[ii])
                                continue;
                            const double t = m->a_value[kk] * v;
                            ps_bound_shift(&cur_rl_acc[ii], &cur_rl[ii], t);
                            ps_bound_shift(&cur_ru_acc[ii], &cur_ru[ii], t);
                            row_traffic[ii] += fabs(t);
                            row_deg[ii]--;
                        }

                        if (!ps_push(p, (jm_presolve_rec){
                                .tag = JM_PS_FIXED_COL, .index = j,
                                .value = v, .cost = cur_cost[j],
                                .coef = rw.rval[k] })) {
                            oom = true;
                            break;
                        }
                        col_dead[j] = true;
                        nfix++;
                    }
                    if (oom) {
                        ret = JAOS_ERR_OUT_OF_MEMORY;
                        goto cleanup_scratch;
                    }

                    if (!ps_push(p, (jm_presolve_rec){
                            .tag = JM_PS_FORCING_ROW, .index = i,
                            .index2 = nfix,
                            .row_tightens_hi = force_hi })) {
                        ret = JAOS_ERR_OUT_OF_MEMORY;
                        goto cleanup_scratch;
                    }
                    row_dead[i] = true;
                    p->counts.forcing_row++;
                    p->counts.fixed_col += nfix;
                    changed = true;
                    continue;
                }
            }

            if ((!isfinite(rl) || min_act >= rl - lo_tol) &&
                (!isfinite(ru) || max_act <= ru + hi_tol)) {
                if (!ps_push(p, (jm_presolve_rec){
                        .tag = JM_PS_REDUNDANT_ROW, .index = i })) {
                    ret = JAOS_ERR_OUT_OF_MEMORY;
                    goto cleanup_scratch;
                }
                for (int64_t k = rw.rs[i]; k < rw.rs[i + 1]; k++)
                    if (!col_dead[rw.ridx[k]])
                        col_deg[rw.ridx[k]]--;
                row_dead[i] = true;
                p->counts.redundant_row++;
                changed = true;
                continue;
            }

        }

        if (!changed && passes == 1 && !ps_pays(&S, &mark))
            break;
        if (!changed && !m->cfg.node_solve && !m->cfg.no_column_presolve &&
            !from_basis && passes < JM_PRESOLVE_COLUMN_PASSES) {
            if (passes == 0 && ps_frozen_row_fails(&S))
                break;
            if (passes == 0)
                mark.rounds = rounds_done;
            if ((passes++ == 0 && !ps_copy_state(&S, &mark, false)) ||
                !ps_columns(&S, &changed)) {
                ret = JAOS_ERR_OUT_OF_MEMORY;
                goto cleanup_scratch;
            }
        }
        if (!changed)
            break;
        rounds_done++;
    }
settled:
    if (mark.held != nullptr && !ps_pays(&S, &mark))
        (void)ps_fall_back(&S, &mark);
    p->counts.rounds = mark.undone ? mark.rounds : rounds_done;

    assert(p->counts.rounds <= nr + nc + 1);
    }

#ifndef NDEBUG

    for (int64_t i = 0; i < nr; i++) {
        assert(ps_traffic_usable(cur_rl[i], cur_ru[i], row_traffic[i]));

        assert(row_traffic[i] >= 0.0);
    }

    for (int64_t j = 0; j < nc; j++) {
        if (col_dead[j] || col_moved[j] || m->col_lower[j] > m->col_upper[j])
            continue;
        assert(cur_cl[j] >= m->col_lower[j]);
        assert(cur_cu[j] <= m->col_upper[j]);
    }
#endif

    if (ps_frozen_row_fails(&S)) {
        if (ps_fall_back(&S, &mark))
            goto settled;
        p->outcome = JM_PRESOLVE_INFEASIBLE;
        goto done;
    }

    {

    int64_t rcol = 0, rrow = 0;
    for (int64_t j = 0; j < nc; j++)
        if (!col_dead[j])
            rcol++;
    for (int64_t i = 0; i < nr; i++)
        if (!row_dead[i])
            rrow++;

    p->col_map  = jm_alloc_array(nc, sizeof *p->col_map);
    p->row_map  = jm_alloc_array(nr, sizeof *p->row_map);
    p->orig_col = jm_alloc_array(rcol, sizeof *p->orig_col);
    p->orig_row = jm_alloc_array(rrow, sizeof *p->orig_row);
    if (!p->col_map || !p->row_map || (rcol > 0 && !p->orig_col) ||
        (rrow > 0 && !p->orig_row)) {
        ret = JAOS_ERR_OUT_OF_MEMORY;
        goto cleanup_scratch;
    }

    int64_t rj = 0;
    for (int64_t j = 0; j < nc; j++) {
        if (col_dead[j]) { p->col_map[j] = -1; continue; }
        p->col_map[j] = rj;
        p->orig_col[rj] = j;
        rj++;
    }
    int64_t ri = 0;
    for (int64_t i = 0; i < nr; i++) {
        if (row_dead[i]) { p->row_map[i] = -1; continue; }
        p->row_map[i] = ri;
        p->orig_row[ri] = i;
        ri++;
    }
    assert(rj == rcol && ri == rrow);

    if (rcol == nc && rrow == nr) {
        p->outcome = JM_PRESOLVE_NONE;
        goto cleanup_scratch;
    }

    const double accumulated_offset = p->reduced.obj_offset;
    p->reduced = *m;
    p->reduced.obj_offset = m->obj_offset + accumulated_offset;
    p->reduced.num_col = rcol;
    p->reduced.num_row = rrow;
    p->reduced.rowwise_valid = false;
    p->reduced.ar_start = nullptr;
    p->reduced.ar_index = nullptr;
    p->reduced.ar_value = nullptr;
    p->reduced.scale_valid = false;
    p->reduced.scale_clamped = false;
    p->reduced.row_scale = nullptr;
    p->reduced.col_scale = nullptr;
    p->reduced.sol_col = nullptr;
    p->reduced.sol_row = nullptr;
    p->reduced.sol_dual = nullptr;
    p->reduced.sol_redcost = nullptr;
    p->reduced.sol_col_status = nullptr;
    p->reduced.sol_row_status = nullptr;
    p->reduced.sol_farkas = nullptr;
    p->reduced.farkas_ok = false;
    p->reduced.sol_ray = nullptr;
    p->reduced.ray_ok = false;
    p->reduced.start_col_status = nullptr;
    p->reduced.start_row_status = nullptr;
    p->reduced.solve_status = JAOS_SOLVE_NOT_RUN;
    p->reduced.objective = 0.0;
    p->reduced.solve_work = 0;
    p->reduced.solve_iters = 0;
    p->reduced.solve_primal_iters = 0;
    p->reduced.solve_phase1_iters = 0;
    p->reduced.solve_time = 0.0;
    p->reduced.err[0] = '\0';

    p->reduced.col_cost  = jm_alloc_array(rcol, sizeof(double));
    p->reduced.col_lower = jm_alloc_array(rcol, sizeof(double));
    p->reduced.col_upper = jm_alloc_array(rcol, sizeof(double));
    p->reduced.row_lower = jm_alloc_array(rrow, sizeof(double));
    p->reduced.row_upper = jm_alloc_array(rrow, sizeof(double));
    p->reduced.a_start   = jm_alloc_array(rcol + 1, sizeof(int64_t));
    if ((rcol > 0 && (!p->reduced.col_cost || !p->reduced.col_lower ||
                      !p->reduced.col_upper)) ||
        (rrow > 0 && (!p->reduced.row_lower || !p->reduced.row_upper)) ||
        !p->reduced.a_start) {
        ret = JAOS_ERR_OUT_OF_MEMORY;
        goto cleanup_scratch;
    }

    for (int64_t ri2 = 0; ri2 < rrow; ri2++) {
        const int64_t i = p->orig_row[ri2];
        p->reduced.row_lower[ri2] = cur_rl[i];
        p->reduced.row_upper[ri2] = cur_ru[i];
    }

    p->reduced.a_start[0] = 0;
    for (int64_t rj2 = 0; rj2 < rcol; rj2++) {
        const int64_t j = p->orig_col[rj2];
        p->reduced.col_cost[rj2]  = cur_cost[j];
        p->reduced.col_lower[rj2] = cur_cl[j];
        p->reduced.col_upper[rj2] = cur_cu[j];
        int64_t n = 0;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            if (!row_dead[m->a_index[k]])
                n++;
        p->reduced.a_start[rj2 + 1] = p->reduced.a_start[rj2] + n;
    }
    p->reduced.num_nz = p->reduced.a_start[rcol];

    p->reduced.a_index = jm_alloc_array(p->reduced.num_nz, sizeof(int64_t));
    p->reduced.a_value = jm_alloc_array(p->reduced.num_nz, sizeof(double));
    if (p->reduced.num_nz > 0 &&
        (!p->reduced.a_index || !p->reduced.a_value)) {
        ret = JAOS_ERR_OUT_OF_MEMORY;
        goto cleanup_scratch;
    }

    for (int64_t rj2 = 0; rj2 < rcol; rj2++) {
        const int64_t j = p->orig_col[rj2];
        int64_t dst = p->reduced.a_start[rj2];
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            if (row_dead[i])
                continue;
            p->reduced.a_index[dst] = p->row_map[i];

            assert(p->reduced.a_index[dst] >= 0);
            p->reduced.a_value[dst] = m->a_value[k];
            dst++;
        }

        assert(dst == p->reduced.a_start[rj2 + 1]);
    }

    if (m->start_col_status != nullptr && m->start_row_status != nullptr) {
        p->reduced.start_col_status =
            jm_alloc_array(rcol, sizeof *p->reduced.start_col_status);
        p->reduced.start_row_status =
            jm_alloc_array(rrow, sizeof *p->reduced.start_row_status);
        if ((rcol > 0 && !p->reduced.start_col_status) ||
            (rrow > 0 && !p->reduced.start_row_status)) {
            ret = JAOS_ERR_OUT_OF_MEMORY;
            goto cleanup_scratch;
        }
        for (int64_t j = 0; j < nc; j++) {
            const int64_t rjj = p->col_map[j];
            if (rjj >= 0)
                p->reduced.start_col_status[rjj] = m->start_col_status[j];
        }
        for (int64_t i = 0; i < nr; i++) {
            const int64_t rii = p->row_map[i];
            if (rii < 0)
                continue;
            jaos_basis_status st = m->start_row_status[i];
            if (st != JAOS_BASIS_BASIC && !isfinite(cur_rl[i]) &&
                !isfinite(cur_ru[i]) &&
                (isfinite(m->row_lower[i]) || isfinite(m->row_upper[i])))
                st = JAOS_BASIS_BASIC;
            p->reduced.start_row_status[rii] = st;
        }

        for (int64_t r = 0; r < p->arena_len; r++) {
            const jm_presolve_rec *rec = &p->arena[r];
            if (rec->tag != JM_PS_SINGLETON_ROW &&
                rec->tag != JM_PS_DUPLICATE_COL)
                continue;
            const int64_t j = rec->index2;
            const int64_t rjj = p->col_map[j];
            if (rjj < 0)
                continue;
            if (rec->tag == JM_PS_DUPLICATE_COL) {
                if (m->start_col_status[rec->index] == JAOS_BASIS_BASIC)
                    p->reduced.start_col_status[rjj] = JAOS_BASIS_BASIC;
                continue;
            }

            const jaos_basis_status rst = m->start_row_status[rec->index];
            if (rst == JAOS_BASIS_AT_LOWER || rst == JAOS_BASIS_AT_UPPER) {
                const bool row_at_hi = (rst == JAOS_BASIS_AT_UPPER);
                const bool x_at_lo = (rec->coef > 0.0) ? !row_at_hi
                                                        : row_at_hi;
                p->reduced.start_col_status[rjj] =
                    x_at_lo ? JAOS_BASIS_AT_LOWER : JAOS_BASIS_AT_UPPER;
            } else if (m->start_col_status[j] == JAOS_BASIS_BASIC &&
                      m->sol_col != nullptr) {
                if (m->sol_col[j] == cur_cl[j])
                    p->reduced.start_col_status[rjj] = JAOS_BASIS_AT_LOWER;
                else if (m->sol_col[j] == cur_cu[j])
                    p->reduced.start_col_status[rjj] = JAOS_BASIS_AT_UPPER;
            }
        }

        int64_t short_by = rrow;
        for (int64_t k = 0; k < rcol; k++)
            short_by -= p->reduced.start_col_status[k] == JAOS_BASIS_BASIC;
        for (int64_t k = 0; k < rrow; k++)
            short_by -= p->reduced.start_row_status[k] == JAOS_BASIS_BASIC;
        int64_t *moved = short_by > 0
                             ? jm_alloc_array(short_by, sizeof *moved)
                             : nullptr;
        jaos_basis_status *was = short_by > 0
                                     ? jm_alloc_array(short_by, sizeof *was)
                                     : nullptr;
        int64_t nmoved = 0;
        for (int64_t r = 0; r < p->arena_len && moved && was &&
                            nmoved < short_by; r++) {
            const jm_presolve_rec *rec = &p->arena[r];
            if (rec->tag != JM_PS_SINGLETON_COL)
                continue;
            const int64_t rii = p->row_map[rec->index];
            if (rii >= 0 &&
                m->start_col_status[rec->index2] == JAOS_BASIS_BASIC &&
                p->reduced.start_row_status[rii] != JAOS_BASIS_BASIC) {
                moved[nmoved] = rii;
                was[nmoved++] = p->reduced.start_row_status[rii];
                p->reduced.start_row_status[rii] = JAOS_BASIS_BASIC;
            }
        }
        if (nmoved < short_by)
            while (nmoved > 0) {
                nmoved--;
                p->reduced.start_row_status[moved[nmoved]] = was[nmoved];
            }
        free(moved);
        free(was);
    }

    p->outcome = (rcol == 0) ? JM_PRESOLVE_SOLVED : JM_PRESOLVE_REDUCED;
    }

done:

    p->reduced.solve_work = (w != nullptr) ? w->units : 0;

cleanup_scratch:
    free(col_dead); free(row_dead); free(row_frozen);
    free(col_pending_dual); free(col_moved); free(row_traffic);
    free(mark.held);
    free(cur_cl); free(cur_cu); free(cur_cost);
    free(cur_rl); free(cur_ru);
    free(cur_rl_acc); free(cur_ru_acc);
    free(col_deg); free(row_deg);
    ps_free_rowwise(&rw);
    return ret;
}

static void ps_row_add(jaos_model *orig, double *rowc, int64_t i, double t)
{
    const double s = orig->sol_row[i];
    const double n = s + t;
    rowc[i] += (fabs(s) >= fabs(t)) ? ((s - n) + t) : ((t - n) + s);
    orig->sol_row[i] = n;
}

static void ps_add_to_other_rows(jaos_model *orig, double *rowc, int64_t j,
                                 int64_t skip_row, double xv)
{
    for (int64_t k = orig->a_start[j]; k < orig->a_start[j + 1]; k++) {
        const int64_t i = orig->a_index[k];
        if (i == skip_row)
            continue;
        ps_row_add(orig, rowc, i, orig->a_value[k] * xv);
    }
}

static jaos_basis_status ps_equality_side(const jaos_model *orig, double dual,
                                          double coef)
{
    const double y = orig->sense == JAOS_MAXIMIZE ? 0.0 - dual : dual;
    if (y != 0.0)
        return y > 0.0 ? JAOS_BASIS_AT_LOWER : JAOS_BASIS_AT_UPPER;
    return coef < 0.0 ? JAOS_BASIS_AT_UPPER : JAOS_BASIS_AT_LOWER;
}

static jaos_basis_status ps_fixed_status(const jaos_model *orig, int64_t j,
                                         double value, double dc)
{
    if (orig->col_lower[j] == orig->col_upper[j])
        return dc < 0.0 ? JAOS_BASIS_AT_UPPER : JAOS_BASIS_AT_LOWER;
    if (!isfinite(orig->col_lower[j]) && !isfinite(orig->col_upper[j]))
        return JAOS_BASIS_FREE;
    return (value == orig->col_upper[j] && value != orig->col_lower[j])
               ? JAOS_BASIS_AT_UPPER : JAOS_BASIS_AT_LOWER;
}

static double ps_reduced_cost_now(const jaos_model *orig, int64_t j,
                                  double cost)
{
    double dw = cost;
    for (int64_t k = orig->a_start[j]; k < orig->a_start[j + 1]; k++) {
        const int64_t i = orig->a_index[k];
        assert(i >= 0 && i < orig->num_row);
        dw -= orig->a_value[k] * orig->sol_dual[i];
    }
    return dw;
}

static void ps_split_duplicate(jaos_model *orig, const jm_presolve_rec *rec,
                               double *rowc)
{
    const int64_t k = rec->index, j = rec->index2;
    const double s = rec->coef, z = orig->sol_col[j];
    const double jl = rec->row_lo, ju = rec->row_hi, kl = rec->lo, ku = rec->hi;
    const bool held = orig->sol_col_status[j] != JAOS_BASIS_BASIC;
    const double k_low = s > 0.0 ? kl : ku, k_high = s > 0.0 ? ku : kl;

    double xj = 0.0, xk = 0.0, best = HUGE_VAL;
    bool j_held = false, k_held = false;
    if (held && (z == jl + s * k_low || z == ju + s * k_high)) {
        const bool low = z == jl + s * k_low;
        xj = low ? jl : ju;
        xk = low ? k_low : k_high;
        j_held = k_held = true;
    } else if (held && orig->sol_col_status[j] == JAOS_BASIS_FREE) {
        xj = isfinite(jl) ? jl : ju;
        xk = isfinite(kl) ? kl : ku;
        j_held = k_held = true;
    } else {
        for (int t = 0; t < 4; t++) {
            const bool of_k = t < 2;
            const double b = of_k ? (t == 0 ? kl : ku) : (t == 2 ? jl : ju);
            if (!isfinite(b))
                continue;
            const double v = of_k ? z - s * b : (z - b) / s;
            const double lo = of_k ? jl : kl, hi = of_k ? ju : ku;
            const double off = v < lo ? lo - v : v > hi ? v - hi : 0.0;
            if (off >= best)
                continue;
            best = off;
            const double in = v < lo ? lo : v > hi ? hi : v;
            xj = of_k ? in : b;
            xk = of_k ? b : in;
            j_held = !of_k;
            k_held = of_k;
        }
        j_held = j_held || held;
    }

    if (j_held)
        orig->sol_col_status[j] = xj == ju && xj != jl ? JAOS_BASIS_AT_UPPER
                                                       : JAOS_BASIS_AT_LOWER;
    else
        orig->sol_redcost[j] = 0.0;
    orig->sol_col_status[k] = !k_held ? JAOS_BASIS_BASIC
                              : xk == ku && xk != kl ? JAOS_BASIS_AT_UPPER
                                                     : JAOS_BASIS_AT_LOWER;
    orig->sol_redcost[k] =
        k_held ? ps_published(ps_reduced_cost_now(orig, k, rec->cost)) : 0.0;
    orig->sol_col[j] = ps_published(xj);
    orig->sol_col[k] = ps_published(xk);
    ps_add_to_other_rows(orig, rowc, j, -1, xj - z);
    ps_add_to_other_rows(orig, rowc, k, -1, xk);
}

static void ps_replay_one(jaos_model *orig, const jm_presolve *p, int64_t r,
                          double *rowc)
{
    const jm_presolve_rec *rec = &p->arena[r];

    const double sigma = (orig->sense == JAOS_MAXIMIZE) ? -1.0 : 1.0;

    switch (rec->tag) {
    case JM_PS_FIXED_COL:
    case JM_PS_EMPTY_COL: {
        const int64_t j = ps_restore_index(rec->index, orig->num_col);
        assert(j >= 0 && j < orig->num_col);

        orig->sol_col[j] = ps_published(rec->value);

        const double dw = ps_reduced_cost_now(orig, j, rec->cost);

        if (rec->coef == 0.0) {
            orig->sol_col_status[j] =
                ps_fixed_status(orig, j, rec->value, sigma * dw);
        } else {

#ifndef NDEBUG
            int64_t k = r + 1;
            while (k < p->arena_len && p->arena[k].tag == JM_PS_FIXED_COL &&
                   p->arena[k].coef != 0.0)
                k++;
            assert(k < p->arena_len &&
                   p->arena[k].tag == JM_PS_FORCING_ROW &&
                   p->arena[k].index2 >= k - r);
#endif
        }

        orig->sol_redcost[j] =
            (orig->sol_col_status[j] == JAOS_BASIS_BASIC) ? 0.0
                                                          : ps_published(dw);

        for (int64_t k = orig->a_start[j]; k < orig->a_start[j + 1]; k++) {
            const int64_t i = orig->a_index[k];
            ps_row_add(orig, rowc, i, orig->a_value[k] * rec->value);
        }
        break;
    }

    case JM_PS_EMPTY_ROW: {
        const int64_t i = ps_restore_index(rec->index, orig->num_row);
        assert(i >= 0 && i < orig->num_row);

        orig->sol_row[i] = 0.0;
        rowc[i] = 0.0;
        orig->sol_dual[i] = 0.0;
        orig->sol_row_status[i] = JAOS_BASIS_BASIC;
        break;
    }

    case JM_PS_SINGLETON_ROW: {
        const int64_t i = ps_restore_index(rec->index, orig->num_row);
        const int64_t j = rec->index2;
        assert(i >= 0 && i < orig->num_row);
        assert(j >= 0 && j < orig->num_col);

        const double d0 = orig->sol_redcost[j];
        const double v0 = orig->sol_col[j];

        const double dc = sigma * d0;
        const bool nonbasic_j = orig->sol_col_status[j] != JAOS_BASIS_BASIC;
        const bool sign_decides = rec->lo == rec->hi;
        const bool held_by_own_bound =
            (v0 == rec->row_lo && (!sign_decides || dc >= 0.0)) ||
            (v0 == rec->row_hi && (!sign_decides || dc <= 0.0));
        const bool owns_lo = rec->row_tightens_lo && v0 == rec->lo &&
                             (!sign_decides || dc >= 0.0);
        const bool owns_hi = rec->row_tightens_hi && v0 == rec->hi &&
                             (!sign_decides || dc <= 0.0);

        assert(rec->coef != 0.0);

        double y_i;
        if (orig->cfg.barrier_no_crossover) {
            const bool takes = dc > 0.0 ? rec->row_tightens_lo
                               : dc < 0.0 && rec->row_tightens_hi;
            y_i = takes ? d0 / rec->coef : 0.0;
            orig->sol_row_status[i] =
                !takes ? JAOS_BASIS_BASIC
                : (dc > 0.0) == (rec->coef > 0.0) ? JAOS_BASIS_AT_LOWER
                                                  : JAOS_BASIS_AT_UPPER;
            if (takes) {
                orig->sol_redcost[j] = 0.0;
                orig->sol_col_status[j] = JAOS_BASIS_BASIC;
            }
        } else if (nonbasic_j && !held_by_own_bound && (owns_lo || owns_hi)) {

            const bool from_lo = owns_lo;

            assert(from_lo ? v0 > rec->row_lo : v0 < rec->row_hi);
            orig->sol_row_status[i] =
                (from_lo == (rec->coef > 0.0)) ? JAOS_BASIS_AT_LOWER
                                               : JAOS_BASIS_AT_UPPER;
            y_i = d0 / rec->coef;
            orig->sol_redcost[j] = 0.0;
            orig->sol_col_status[j] = JAOS_BASIS_BASIC;
        } else {
            y_i = 0.0;
            orig->sol_row_status[i] = JAOS_BASIS_BASIC;
        }
#if defined(JAOS_PRESOLVE_FAULT_WRONGDUAL)

        y_i = orig->sol_redcost[j] / rec->coef;
        orig->sol_redcost[j] = orig->sol_redcost[j] - rec->coef * y_i;
#endif
        orig->sol_dual[i] = ps_published(y_i);

        const double xv = orig->sol_col[j];
        orig->sol_row[i] = ps_published(rec->coef * xv);
        rowc[i] = 0.0;

        break;
    }

    case JM_PS_SINGLETON_COL: {
        const int64_t i = rec->index;
        const int64_t j = ps_restore_index(rec->index2, orig->num_col);
        assert(i >= 0 && i < orig->num_row);
        assert(j >= 0 && j < orig->num_col);

        const double rest = orig->sol_row[i] + rowc[i];

        assert(isfinite(rest));
        const double rl = rec->row_lo, ru = rec->row_hi;
        double lo_j, hi_j;
        if (rec->coef > 0.0) {
            lo_j = isfinite(rl) ? (rl - rest) / rec->coef : -HUGE_VAL;
            hi_j = isfinite(ru) ? (ru - rest) / rec->coef : HUGE_VAL;
        } else {
            lo_j = isfinite(ru) ? (ru - rest) / rec->coef : -HUGE_VAL;
            hi_j = isfinite(rl) ? (rl - rest) / rec->coef : HUGE_VAL;
        }

        const double want_lo = rec->lo > lo_j ? rec->lo : lo_j;
        const double want_hi = rec->hi < hi_j ? rec->hi : hi_j;
        assert(rec->lo <= rec->hi);

        const jaos_basis_status rs = orig->sol_row_status[i];
        double xv;
        if (orig->cfg.barrier_no_crossover &&
            (rs == JAOS_BASIS_AT_LOWER || rs == JAOS_BASIS_AT_UPPER)) {
            const bool take_hi = (rs == JAOS_BASIS_AT_LOWER) == (rec->coef > 0.0);
            const double side = take_hi ? lo_j : hi_j;
            xv = side < rec->lo ? rec->lo : side > rec->hi ? rec->hi : side;
            orig->sol_col_status[j] = take_hi ? JAOS_BASIS_AT_UPPER
                                              : JAOS_BASIS_AT_LOWER;
        } else if (rs == JAOS_BASIS_AT_LOWER || rs == JAOS_BASIS_AT_UPPER) {
            const bool take_hi = (rs == JAOS_BASIS_AT_LOWER) == (rec->coef > 0.0);
            xv = take_hi ? rec->hi : rec->lo;

            assert(isfinite(xv));
            orig->sol_col_status[j] = take_hi ? JAOS_BASIS_AT_UPPER
                                              : JAOS_BASIS_AT_LOWER;
        } else if (want_lo == rec->lo && isfinite(rec->lo)) {

            xv = rec->lo;
            orig->sol_col_status[j] = JAOS_BASIS_AT_LOWER;
        } else if (want_lo == -HUGE_VAL) {

            assert(isfinite(rec->hi) && isfinite(want_hi));
            if (want_hi == rec->hi) {
                xv = rec->hi;
                orig->sol_col_status[j] = JAOS_BASIS_AT_UPPER;
            } else {
                xv = want_hi;
                orig->sol_col_status[j] = JAOS_BASIS_BASIC;
                orig->sol_row_status[i] = (rec->coef > 0.0)
                                              ? JAOS_BASIS_AT_UPPER
                                              : JAOS_BASIS_AT_LOWER;
            }
        } else if (want_lo >= rec->hi) {

            xv = rec->hi;
            orig->sol_col_status[j] = JAOS_BASIS_AT_UPPER;
        } else {
            xv = want_lo;
            orig->sol_col_status[j] = JAOS_BASIS_BASIC;

            orig->sol_row_status[i] = (rec->coef > 0.0) ? JAOS_BASIS_AT_LOWER
                                                        : JAOS_BASIS_AT_UPPER;
        }
        assert(xv >= rec->lo && xv <= rec->hi);

        orig->sol_col[j] = ps_published(xv);

        orig->sol_redcost[j] = ps_published(-rec->coef * orig->sol_dual[i]);

        if (orig->col_lower[j] == orig->col_upper[j] &&
            orig->sol_col_status[j] != JAOS_BASIS_BASIC)
            orig->sol_col_status[j] =
                ps_fixed_status(orig, j, xv, sigma * orig->sol_redcost[j]);

        ps_row_add(orig, rowc, i, rec->coef * xv);
        ps_add_to_other_rows(orig, rowc, j, i, xv);
        break;
    }

    case JM_PS_FREE_COL_SINGLETON: {
        const int64_t i = ps_restore_index(rec->index, orig->num_row);
        const int64_t j = rec->index2;
        assert(i >= 0 && i < orig->num_row);
        assert(j >= 0 && j < orig->num_col);

        const double target = isfinite(rec->lo) ? rec->lo :
                              (isfinite(rec->hi) ? rec->hi : 0.0);
        const double xv = target / rec->coef;

        orig->sol_col[j] = ps_published(xv);

        orig->sol_col_status[j] = (xv == 0.0) ? JAOS_BASIS_FREE
                                              : JAOS_BASIS_BASIC;
        orig->sol_redcost[j] = 0.0;
        orig->sol_dual[i] = 0.0;

        ps_row_add(orig, rowc, i, rec->coef * xv);
        ps_add_to_other_rows(orig, rowc, j, i, xv);

        orig->sol_row_status[i] =
            (orig->sol_col_status[j] == JAOS_BASIS_FREE) ? JAOS_BASIS_BASIC
            : rec->lo == rec->hi ? ps_equality_side(orig, 0.0, rec->coef)
            : isfinite(rec->lo) ? JAOS_BASIS_AT_LOWER : JAOS_BASIS_AT_UPPER;
        break;
    }

    case JM_PS_IMPLIED_FREE_COL: {
        const int64_t i = ps_restore_index(rec->index, orig->num_row);
        const int64_t j = rec->index2;
        assert(i >= 0 && i < orig->num_row);
        assert(j >= 0 && j < orig->num_col);

        const double xv = (rec->value - (orig->sol_row[i] + rowc[i])) /
                          rec->coef;

        const double yi = rec->cost / rec->coef;

        orig->sol_col[j] = ps_published(xv);
        orig->sol_redcost[j] = 0.0;
        orig->sol_dual[i] = ps_published(yi);
        ps_row_add(orig, rowc, i, rec->coef * xv);

        orig->sol_col_status[j] = JAOS_BASIS_BASIC;
        orig->sol_row_status[i] =
            orig->row_lower[i] == orig->row_upper[i]
                ? ps_equality_side(orig, yi, rec->coef) : JAOS_BASIS_AT_LOWER;
        break;
    }

    case JM_PS_DUPLICATE_COL:
        ps_split_duplicate(orig, rec, rowc);
        break;

    case JM_PS_REDUNDANT_ROW: {
        const int64_t i = ps_restore_index(rec->index, orig->num_row);
        assert(i >= 0 && i < orig->num_row);

        orig->sol_dual[i] = 0.0;
        orig->sol_row_status[i] = JAOS_BASIS_BASIC;
        break;
    }

    case JM_PS_FORCING_ROW: {
        const int64_t i = ps_restore_index(rec->index, orig->num_row);
        assert(i >= 0 && i < orig->num_row);

        double y = 0.0;
        int64_t pick = -1;
        for (int64_t t = 1; t <= rec->index2; t++) {

            assert(r - t >= 0);
            const jm_presolve_rec *cr = &p->arena[r - t];
            assert(cr->tag == JM_PS_FIXED_COL);

            assert(cr->coef != 0.0);
            const int64_t j = cr->index;
            assert(j >= 0 && j < orig->num_col);

            orig->sol_col_status[j] = ps_fixed_status(orig, j, cr->value, 0.0);

            const double d0 = ps_reduced_cost_now(orig, j, cr->cost);

            const double lim = sigma * (d0 / cr->coef);
            if (t == 1 || (rec->row_tightens_hi ? (lim < y) : (lim > y))) {
                y = lim;
                pick = j;
            }
        }
        if (rec->row_tightens_hi ? (y > 0.0) : (y < 0.0))
            y = 0.0;

        orig->sol_dual[i] = ps_published(sigma * y);

        if (y == 0.0) {
            orig->sol_row_status[i] = JAOS_BASIS_BASIC;
        } else {
            assert(pick >= 0);
            orig->sol_col_status[pick] = JAOS_BASIS_BASIC;
            orig->sol_row_status[i] = rec->row_tightens_hi
                                          ? JAOS_BASIS_AT_UPPER
                                          : JAOS_BASIS_AT_LOWER;
        }

        for (int64_t t = 1; t <= rec->index2; t++) {
            const jm_presolve_rec *cr = &p->arena[r - t];
            const int64_t j = cr->index;
            if (orig->col_lower[j] != orig->col_upper[j] ||
                orig->sol_col_status[j] == JAOS_BASIS_BASIC)
                continue;
            orig->sol_col_status[j] = ps_fixed_status(
                orig, j, cr->value,
                sigma * ps_reduced_cost_now(orig, j, cr->cost));
        }
        break;
    }
    }
}

static double ps_merged_side(const jm_presolve_rec *rec, bool up)
{
    const double of_k = (rec->coef > 0.0) == up ? rec->hi : rec->lo;
    return (up ? rec->row_hi : rec->row_lo) + rec->coef * of_k;
}

static void ps_final_boxes(const jm_presolve *p, double *lo, double *hi)
{
    const jaos_model *orig = p->orig;
    for (int64_t j = 0; j < orig->num_col; j++) {
        lo[j] = orig->col_lower[j];
        hi[j] = orig->col_upper[j];
    }
    for (int64_t r = 0; r < p->arena_len; r++) {
        const jm_presolve_rec *rec = &p->arena[r];
        switch (rec->tag) {
        case JM_PS_SINGLETON_ROW:
            lo[rec->index2] = rec->lo;
            hi[rec->index2] = rec->hi;
            break;
        case JM_PS_DUPLICATE_COL:
            lo[rec->index2] = ps_merged_side(rec, false);
            hi[rec->index2] = ps_merged_side(rec, true);
            break;
        case JM_PS_FIXED_COL:
        case JM_PS_EMPTY_COL:
            lo[rec->index] = rec->value;
            hi[rec->index] = rec->value;
            break;
        default:
            break;
        }
    }
}

static double ps_column_dot(const jaos_model *orig, const double *y,
                            int64_t j)
{
    double g = 0.0;
    for (int64_t k = orig->a_start[j]; k < orig->a_start[j + 1]; k++)
        g += orig->a_value[k] * y[orig->a_index[k]];
    return g;
}

JAOS_NODISCARD static bool ps_lift_farkas(const jm_presolve *p, double *y)
{
    const jaos_model *orig = p->orig;
    const int64_t nr = orig->num_row, nc = orig->num_col;

    double *lo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *lo);
    double *hi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *hi);
    bool *absorbed = calloc((size_t)(nc > 0 ? nc : 1), sizeof *absorbed);
    if (lo == nullptr || hi == nullptr || absorbed == nullptr) {
        free(lo);
        free(hi);
        free(absorbed);
        return false;
    }
    ps_final_boxes(p, lo, hi);

    for (int64_t r = p->arena_len - 1; r >= 0; r--) {
        const jm_presolve_rec *rec = &p->arena[r];
        switch (rec->tag) {
        case JM_PS_SINGLETON_ROW: {
            const int64_t i = ps_restore_index(rec->index, nr);
            const int64_t j = rec->index2;
            assert(i >= 0 && i < nr && j >= 0 && j < nc);
            if (absorbed[j])
                break;
            const double g = ps_column_dot(orig, y, j);
            if (g == 0.0)
                break;
            const bool up = g > 0.0;
            const double used = up ? hi[j] : lo[j];
            if (used == (up ? rec->row_hi : rec->row_lo))
                break;
            const bool this_row_owns =
                up ? (rec->row_tightens_hi && rec->hi == used)
                   : (rec->row_tightens_lo && rec->lo == used);
            if (!this_row_owns)
                break;

            assert(rec->coef != 0.0);
            y[i] = ps_published(-g / rec->coef);
            absorbed[j] = true;
            break;
        }

        case JM_PS_DUPLICATE_COL: {
            const int64_t k = rec->index, j = rec->index2;
            lo[k] = rec->lo;
            hi[k] = rec->hi;
            lo[j] = rec->row_lo;
            hi[j] = rec->row_hi;
            absorbed[k] = absorbed[j];
            break;
        }

        case JM_PS_FORCING_ROW: {
            const int64_t i = ps_restore_index(rec->index, nr);
            assert(i >= 0 && i < nr);
            double yi = 0.0;
            for (int64_t t = 1; t <= rec->index2; t++) {
                assert(r - t >= 0);
                const jm_presolve_rec *cr = &p->arena[r - t];
                assert(cr->tag == JM_PS_FIXED_COL);
                assert(cr->coef != 0.0);
                const int64_t j = cr->index;
                assert(j >= 0 && j < nc);
                const double lim = -ps_column_dot(orig, y, j) / cr->coef;
                if (t == 1)
                    yi = lim;
                else if (rec->row_tightens_hi ? (lim < yi) : (lim > yi))
                    yi = lim;
            }
            if (rec->row_tightens_hi ? (yi > 0.0) : (yi < 0.0))
                yi = 0.0;
            y[i] = ps_published(yi);
            break;
        }

        default:
            break;
        }
    }

    free(lo);
    free(hi);
    free(absorbed);
    return true;
}

static void ps_ray_move(const jaos_model *orig, double *move, int64_t j,
                        double dj)
{
    for (int64_t k = orig->a_start[j]; k < orig->a_start[j + 1]; k++)
        move[orig->a_index[k]] += orig->a_value[k] * dj;
}

JAOS_NODISCARD static bool ps_lift_ray(const jm_presolve *p, double *d)
{
    const jaos_model *orig = p->orig;
    const int64_t nr = orig->num_row, nc = orig->num_col;

    double *move = calloc((size_t)(nr > 0 ? nr : 1), sizeof *move);
    double *lo = jm_alloc_array(nc, sizeof *lo);
    double *hi = jm_alloc_array(nc, sizeof *hi);
    if (move == nullptr || lo == nullptr || hi == nullptr) {
        free(move);
        free(lo);
        free(hi);
        return false;
    }
    for (int64_t j = 0; j < nc; j++) {
        lo[j] = orig->col_lower[j];
        hi[j] = orig->col_upper[j];
    }
    for (int64_t r = 0; r < p->arena_len; r++)
        if (p->arena[r].tag == JM_PS_DUPLICATE_COL) {
            const jm_presolve_rec *rec = &p->arena[r];
            lo[rec->index2] = ps_merged_side(rec, false);
            hi[rec->index2] = ps_merged_side(rec, true);
        }
    for (int64_t j = 0; j < nc; j++)
        if (d[j] != 0.0)
            ps_ray_move(orig, move, j, d[j]);

    for (int64_t r = p->arena_len - 1; r >= 0; r--) {
        const jm_presolve_rec *rec = &p->arena[r];
        switch (rec->tag) {
        case JM_PS_SINGLETON_COL: {
            const int64_t i = rec->index;
            const int64_t j = ps_restore_index(rec->index2, nc);
            assert(i >= 0 && i < nr && j >= 0 && j < nc);
            const double mi = move[i];
            if (mi == 0.0)
                break;
            const double side = mi > 0.0 ? orig->row_upper[i]
                                         : orig->row_lower[i];
            if (!isfinite(side))
                break;
            assert(rec->coef != 0.0);
            const double dj = -mi / rec->coef;
            const double open = dj > 0.0 ? hi[j] : lo[j];
            if (isfinite(open))
                break;
            d[j] = ps_published(dj);
            ps_ray_move(orig, move, j, dj);
            break;
        }

        case JM_PS_DUPLICATE_COL: {
            const int64_t k = rec->index, j = rec->index2;
            const double dz = d[j];
            lo[j] = isfinite(rec->row_lo) ? orig->col_lower[j] : rec->row_lo;
            hi[j] = isfinite(rec->row_hi) ? orig->col_upper[j] : rec->row_hi;
            if (dz == 0.0 || !isfinite(dz > 0.0 ? rec->row_hi : rec->row_lo))
                break;
            const double dk = dz / rec->coef;
            if (isfinite(dk > 0.0 ? rec->hi : rec->lo))
                break;
            d[j] = 0.0;
            d[k] = ps_published(dk);
            ps_ray_move(orig, move, j, -dz);
            ps_ray_move(orig, move, k, dk);
            break;
        }

        case JM_PS_IMPLIED_FREE_COL:
        case JM_PS_FREE_COL_SINGLETON: {
            const int64_t i = ps_restore_index(rec->index, nr);
            const int64_t j = rec->index2;
            assert(i >= 0 && i < nr && j >= 0 && j < nc);
            const double mi = move[i];
            if (mi == 0.0)
                break;
            assert(rec->coef != 0.0);
            const double dj = -mi / rec->coef;

            const double open = dj > 0.0 ? hi[j] : lo[j];
            if (isfinite(open))
                break;
            d[j] = ps_published(dj);
            ps_ray_move(orig, move, j, dj);
            break;
        }

        default:
            break;
        }
    }

    free(move);
    free(lo);
    free(hi);
    return true;
}

#ifndef NDEBUG
#if !defined(JAOS_PRESOLVE_FAULT_OFFBYONE) && !defined(JAOS_PRESOLVE_FAULT_WRONGDUAL)

typedef struct {
    double *act, *traffic;
    int64_t *nnz;
} ps_row_sums;

static void ps_row_sums_free(ps_row_sums *r)
{
    free(r->act);
    free(r->traffic);
    free(r->nnz);
}

static bool ps_row_sums_of(const jaos_model *m, ps_row_sums *r)
{
    const size_t nr = (size_t)(m->num_row > 0 ? m->num_row : 1);
    r->act = calloc(nr, sizeof *r->act);
    r->traffic = calloc(nr, sizeof *r->traffic);
    r->nnz = calloc(nr, sizeof *r->nnz);
    if (r->act == nullptr || r->traffic == nullptr || r->nnz == nullptr) {
        ps_row_sums_free(r);
        return false;
    }
    for (int64_t j = 0; j < m->num_col; j++) {
        const double xv = m->sol_col[j];
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double t = m->a_value[k] * xv;
            r->act[i] += t;
            r->traffic[i] += fabs(t);
            r->nnz[i]++;
        }
    }
    return true;
}

static double ps_sum_window(const ps_row_sums *r, int64_t i)
{
    const double w = ps_round_tol(r->traffic[i]);
    return r->nnz[i] > 1 ? w * (double)(r->nnz[i] - 1) : w;
}
#endif

static void ps_verify_row_activities(const jaos_model *orig,
                                     const jaos_model *red,
                                     const int64_t *row_map)
{
#if defined(JAOS_PRESOLVE_FAULT_OFFBYONE) || defined(JAOS_PRESOLVE_FAULT_WRONGDUAL)

    (void)orig;
    (void)red;
    (void)row_map;
    return;
#else
    if (orig->solve_status != JAOS_SOLVE_OPTIMAL)
        return;

    for (int64_t j = 0; j < orig->num_col; j++)
        assert(orig->sol_col_status[j] != JAOS_BASIS_FREE ||
               (!isfinite(orig->col_lower[j]) && !isfinite(orig->col_upper[j])));
    for (int64_t i = 0; i < orig->num_row; i++)
        assert(orig->sol_row_status[i] != JAOS_BASIS_FREE ||
               (!isfinite(orig->row_lower[i]) && !isfinite(orig->row_upper[i])));

    if (orig->num_row <= 0 || orig->sol_row == nullptr ||
        orig->sol_col == nullptr)
        return;

    ps_row_sums o = {0}, r = {0};
    if (!ps_row_sums_of(orig, &o))
        return;
    const bool carried = red != nullptr && red->num_row > 0 &&
                         red->sol_row != nullptr && red->sol_col != nullptr;
    if (carried && !ps_row_sums_of(red, &r)) {
        ps_row_sums_free(&o);
        return;
    }

    for (int64_t i = 0; i < orig->num_row; i++) {
        if (orig->sol_row_status[i] != JAOS_BASIS_BASIC)
            continue;
        if (!isfinite(o.act[i]) || !isfinite(orig->sol_row[i]))
            continue;
        double window = ps_sum_window(&o, i);
        const int64_t ri = carried ? row_map[i] : -1;
        if (ri >= 0) {
            if (!isfinite(r.act[ri]) || !isfinite(red->sol_row[ri]))
                continue;
            window += ps_sum_window(&r, ri) +
                      fabs(red->sol_row[ri] - r.act[ri]);
        }
        assert(fabs(orig->sol_row[i] - o.act[i]) <= window);
    }

    ps_row_sums_free(&o);
    ps_row_sums_free(&r);
#endif
}
#endif

JAOS_NODISCARD jaos_status jm_postsolve_expand(jm_presolve *p)
{

    assert(p->outcome == JM_PRESOLVE_REDUCED);
    jaos_model *orig = p->orig;
    if (p->aggregated) {
        jaos_status ast = jm_aggregate_expand(p);
        if (ast != JAOS_OK)
            return ast;
    }
    const jaos_model *red = p->aggregated ? &p->stage1 : &p->reduced;

    assert(red->a_start != orig->a_start && red->a_index != orig->a_index &&
           red->a_value != orig->a_value);
    assert(red->col_lower != orig->col_lower &&
           red->col_upper != orig->col_upper);
    assert(red->row_lower != orig->row_lower &&
           red->row_upper != orig->row_upper);
    assert(red->col_cost != orig->col_cost);

    jaos_status est = jm_model_ensure_solution_arrays(orig);
    if (est != JAOS_OK)
        return est;

    double *rowc = calloc((size_t)orig->num_row + 1, sizeof *rowc);
    if (rowc == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;

    orig->solve_status = red->solve_status;
    orig->solve_iters  = red->solve_iters;
    orig->solve_work   = red->solve_work;
    orig->solve_time   = red->solve_time;

    if (red->solve_status != JAOS_SOLVE_OPTIMAL) {

        orig->objective = 0.0;
        memset(orig->sol_col, 0, (size_t)orig->num_col * sizeof(double));
        memset(orig->sol_row, 0, (size_t)orig->num_row * sizeof(double));
        memset(orig->sol_dual, 0, (size_t)orig->num_row * sizeof(double));
        memset(orig->sol_redcost, 0, (size_t)orig->num_col * sizeof(double));

        memset(orig->sol_farkas, 0, (size_t)orig->num_row * sizeof(double));
        memset(orig->sol_ray, 0, (size_t)orig->num_col * sizeof(double));
        if (red->solve_status == JAOS_SOLVE_INFEASIBLE && red->farkas_ok) {
            for (int64_t ri = 0; ri < red->num_row; ri++)
                orig->sol_farkas[p->orig_row[ri]] = red->sol_farkas[ri];
            orig->farkas_ok = ps_lift_farkas(p, orig->sol_farkas);
        }
        if (red->solve_status == JAOS_SOLVE_UNBOUNDED && red->ray_ok) {
            for (int64_t rj = 0; rj < red->num_col; rj++)
                orig->sol_ray[p->orig_col[rj]] = red->sol_ray[rj];
            orig->ray_ok = ps_lift_ray(p, orig->sol_ray);
        }

        for (int64_t i = 0; i < orig->num_row; i++) {
            const int64_t ri = p->row_map[i];
            orig->sol_row_status[i] =
                (ri >= 0 && red->start_row_status != nullptr)
                    ? red->start_row_status[ri] : JAOS_BASIS_BASIC;
        }
        for (int64_t j = 0; j < orig->num_col; j++) {
            const int64_t rj = p->col_map[j];
            orig->sol_col_status[j] =
                (rj >= 0 && red->start_col_status != nullptr)
                    ? red->start_col_status[rj] : JAOS_BASIS_AT_LOWER;
        }
        if (red->start_col_status == nullptr ||
            red->start_row_status == nullptr) {

            free(rowc);
            return JAOS_OK;
        }

        for (int64_t r = 0; r < p->arena_len; r++) {
            const jm_presolve_rec *rec = &p->arena[r];
            if (rec->tag == JM_PS_FREE_COL_SINGLETON) {
                if (orig->sol_col_status[rec->index2] != JAOS_BASIS_BASIC)
                    orig->sol_col_status[rec->index2] = JAOS_BASIS_FREE;
            } else if (rec->tag == JM_PS_DUPLICATE_COL) {
                if (orig->sol_col_status[rec->index] != JAOS_BASIS_BASIC &&
                    !isfinite(rec->lo))
                    orig->sol_col_status[rec->index] = JAOS_BASIS_AT_UPPER;
            } else if (rec->tag == JM_PS_IMPLIED_FREE_COL) {
                if (orig->sol_col_status[rec->index2] == JAOS_BASIS_BASIC)
                    continue;
                orig->sol_col_status[rec->index2] = JAOS_BASIS_BASIC;
                orig->sol_row_status[rec->index] = JAOS_BASIS_AT_LOWER;
            } else if (rec->tag == JM_PS_SINGLETON_ROW) {
                const int64_t i = ps_restore_index(rec->index, orig->num_row);
                const int64_t j = rec->index2;
                const bool tightens =
                    rec->row_tightens_hi || rec->row_tightens_lo;
                if (tightens &&
                    orig->sol_col_status[j] != JAOS_BASIS_BASIC) {
                    orig->sol_row_status[i] = rec->row_tightens_hi
                        ? JAOS_BASIS_AT_UPPER : JAOS_BASIS_AT_LOWER;
                    orig->sol_col_status[j] = JAOS_BASIS_BASIC;
                } else {
                    orig->sol_row_status[i] = JAOS_BASIS_BASIC;
                }
            }
        }
#if !defined(NDEBUG) && !defined(JAOS_PRESOLVE_FAULT_OFFBYONE)

        if (red->sol_basis_ok) {
            int64_t nb = 0;
            for (int64_t j = 0; j < orig->num_col; j++)
                nb += (orig->sol_col_status[j] == JAOS_BASIS_BASIC);
            for (int64_t i = 0; i < orig->num_row; i++)
                nb += (orig->sol_row_status[i] == JAOS_BASIS_BASIC);
            assert(nb == orig->num_row);
        }
#endif

        free(rowc);

        if (red->solve_status != JAOS_SOLVE_NUMERICAL_ERROR) {
            (void)jm_model_remember_basis(orig);
            orig->sol_basis_ok = red->sol_basis_ok;
        }
        return JAOS_OK;
    }

    memset(orig->sol_row, 0, (size_t)orig->num_row * sizeof(double));
    memset(orig->sol_dual, 0, (size_t)orig->num_row * sizeof(double));

    for (int64_t i = 0; i < orig->num_row; i++) {
        const int64_t ri = p->row_map[i];
        if (ri < 0)
            continue;
        orig->sol_dual[i] = red->sol_dual[ri];
        orig->sol_row_status[i] = red->sol_row_status[ri];
        orig->sol_row[i] = red->sol_row[ri];
    }

    for (int64_t j = 0; j < orig->num_col; j++) {
        const int64_t rj = p->col_map[j];
        if (rj < 0)
            continue;
        orig->sol_col[j] = red->sol_col[rj];
        orig->sol_col_status[j] = red->sol_col_status[rj];
        orig->sol_redcost[j] = red->sol_redcost[rj];
    }

    for (int64_t j = 0; j < orig->num_col; j++) {
        if (p->col_map[j] < 0)
            continue;
        const double xv = orig->sol_col[j];
        for (int64_t k = orig->a_start[j]; k < orig->a_start[j + 1]; k++) {
            const int64_t i = orig->a_index[k];
            if (p->row_map[i] < 0)
                ps_row_add(orig, rowc, i, orig->a_value[k] * xv);
        }
    }

    for (int64_t r = p->arena_len - 1; r >= 0; r--)
        ps_replay_one(orig, p, r, rowc);

    for (int64_t i = 0; i < orig->num_row; i++)
        orig->sol_row[i] = ps_row_total(orig->sol_row[i], rowc[i]);
    free(rowc);

#ifndef NDEBUG
    ps_verify_row_activities(orig, red, p->row_map);
#endif

    jm_model_publish_objective(orig);
    (void)jm_model_remember_basis(orig);
    orig->sol_basis_ok = true;
    return JAOS_OK;
}

JAOS_NODISCARD jaos_status jm_postsolve_solved(jm_presolve *p)
{
    jaos_model *orig = p->orig;

    jaos_status est = jm_model_ensure_solution_arrays(orig);
    if (est != JAOS_OK)
        return est;

    double *rowc = calloc((size_t)orig->num_row + 1, sizeof *rowc);
    if (rowc == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;

    orig->solve_status = JAOS_SOLVE_OPTIMAL;
    orig->solve_iters  = 0;
    orig->solve_primal_iters = 0;
    orig->solve_phase1_iters = 0;
    orig->solve_work   = p->reduced.solve_work;

    orig->solve_time   = 0.0;

    orig->presolve_num_row = p->reduced.num_row;
    orig->presolve_num_col = p->reduced.num_col;
    orig->presolve_num_nz  = p->reduced.num_nz;

    memset(orig->sol_row, 0, (size_t)orig->num_row * sizeof(double));
    memset(orig->sol_dual, 0, (size_t)orig->num_row * sizeof(double));

    memset(orig->sol_row_status, 0,
           (size_t)orig->num_row * sizeof *orig->sol_row_status);
    memset(orig->sol_col_status, 0,
           (size_t)orig->num_col * sizeof *orig->sol_col_status);
    static_assert(JAOS_BASIS_BASIC == 0,
                  "the two memsets above publish BASIC by writing zero");

    for (int64_t r = p->arena_len - 1; r >= 0; r--)
        ps_replay_one(orig, p, r, rowc);

    for (int64_t i = 0; i < orig->num_row; i++)
        orig->sol_row[i] = ps_row_total(orig->sol_row[i], rowc[i]);
    free(rowc);

#ifndef NDEBUG
    ps_verify_row_activities(orig, nullptr, nullptr);
#endif

    jm_model_publish_objective(orig);
    (void)jm_model_remember_basis(orig);

    orig->sol_basis_ok = jm_model_basis_count_ok(orig);
    return JAOS_OK;
}

JAOS_NODISCARD jaos_status jm_postsolve_infeasible_or_unbounded(jm_presolve *p,
    jaos_solve_status status)
{
    jaos_model *orig = p->orig;

    jaos_status est = jm_model_ensure_solution_arrays(orig);
    if (est != JAOS_OK)
        return est;

    orig->solve_status = status;
    orig->solve_iters  = 0;
    orig->solve_primal_iters = 0;
    orig->solve_phase1_iters = 0;
    orig->solve_work   = p->reduced.solve_work;
    orig->solve_time   = 0.0;
    orig->objective = 0.0;
    orig->presolve_num_row = p->reduced.num_row;
    orig->presolve_num_col = p->reduced.num_col;
    orig->presolve_num_nz  = p->reduced.num_nz;

    memset(orig->sol_col, 0, (size_t)orig->num_col * sizeof(double));
    memset(orig->sol_row, 0, (size_t)orig->num_row * sizeof(double));
    memset(orig->sol_dual, 0, (size_t)orig->num_row * sizeof(double));
    memset(orig->sol_redcost, 0, (size_t)orig->num_col * sizeof(double));
    memset(orig->sol_col_status, 0,
           (size_t)orig->num_col * sizeof *orig->sol_col_status);
    memset(orig->sol_row_status, 0,
           (size_t)orig->num_row * sizeof *orig->sol_row_status);

    memset(orig->sol_farkas, 0, (size_t)orig->num_row * sizeof(double));
    memset(orig->sol_ray, 0, (size_t)orig->num_col * sizeof(double));
    if (p->proof_index >= 0) {
        if (status == JAOS_SOLVE_INFEASIBLE) {
            assert(p->proof_index < orig->num_row);
            orig->sol_farkas[p->proof_index] = p->proof_sign;
            orig->farkas_ok = ps_lift_farkas(p, orig->sol_farkas);
        } else {
            assert(p->proof_index < orig->num_col);
            orig->sol_ray[p->proof_index] = p->proof_sign;
            orig->ray_ok = ps_lift_ray(p, orig->sol_ray);
        }
    }
    return JAOS_OK;
}
