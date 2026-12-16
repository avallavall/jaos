/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "jaos_sys.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr double EXACT_MIP_FRACTION = 1e-6;
constexpr double EXACT_MIP_NEAR = 1e-6;
constexpr double EXACT_MIP_LARGEST = 0x1p53;

typedef enum {
    NODE_CLOSED = 0,
    NODE_SPLIT,
    NODE_STOPPED,
    NODE_FAILED,
} xnode;

typedef struct {
    int64_t col;
    double lo, hi, at;
    double obj, frac;
    double *y;
    bool up_first, second;
} xframe;

typedef struct {
    double gain[2];
    int64_t seen[2];
} xpseudo;

typedef struct {
    jaos_model *m, *lp;
    int64_t nc, nr;
    const bool *integer;

    jm_rational *cost, *a, *zero;
    jm_rational grain;
    bool has_grain;

    bool have;
    jm_rational best;
    double *point;

    bool bounded;
    jm_rational root;
    bool feasibility;

    xframe *path;
    int64_t depth, cap, held;
    xpseudo *pseudo;
    double obj;

    int64_t nodes, solves, exact_solves, by_bound, by_ray;
    int64_t work, iters;
    double t0;

    int64_t col;
    double at, frac;

    jaos_solve_status stop;
    const char *why;
} xtree;

static const char *const XMIP_NUMBER = "a number outgrew the limb budget";

static bool xmip_value(const xtree *T, jm_rational *r, double d)
{
    return jm_rational_from_value(r, d, T->m->cfg.exact_decimal);
}

static bool rational_gcd(jm_rational *g, const jm_rational *a)
{
    if (jm_rational_is_zero(a))
        return true;
    if (jm_rational_is_zero(g)) {
        if (!jm_rational_copy(g, a))
            return false;
        if (jm_rational_sign(g) < 0)
            jm_rational_neg(g);
        return true;
    }
    jm_nat x = {0}, y = {0}, n = {0}, d = {0};
    jm_bigint num = {0}, den = {0};
    jm_rational q = {0}, w = {0};
    bool ok = jm_nat_mul(&x, &g->num.mag, &a->den) &&
              jm_nat_mul(&y, &a->num.mag, &g->den) && jm_nat_gcd(&n, &x, &y) &&
              jm_nat_mul(&d, &g->den, &a->den);
    if (ok) {
        jm_nat_swap(&num.mag, &n);
        num.sign = 1;
        jm_nat_swap(&den.mag, &d);
        den.sign = 1;
        ok = jm_rational_from_bigint(&q, &num) &&
             jm_rational_from_bigint(&w, &den) && jm_rational_div(g, &q, &w);
    }
    jm_nat_free(&x);
    jm_nat_free(&y);
    jm_nat_free(&n);
    jm_nat_free(&d);
    jm_bigint_free(&num);
    jm_bigint_free(&den);
    jm_rational_free(&q);
    jm_rational_free(&w);
    return ok;
}

static bool xmip_grain(xtree *T)
{
    jm_rational_set_zero(&T->grain);
    T->has_grain = false;
    for (int64_t j = 0; j < T->nc; j++) {
        if (jm_rational_is_zero(&T->cost[j]))
            continue;
        if (!T->integer[j])
            return true;
        if (!rational_gcd(&T->grain, &T->cost[j]))
            return false;
    }
    T->has_grain = !jm_rational_is_zero(&T->grain);
    return true;
}

static bool dual_bound(xtree *T, const double *y, double sign,
                       const jm_rational *cost, jm_rational *out, bool *finite)
{
    const jaos_model *const lp = T->lp;
    jm_rational *w = calloc((size_t)(T->nr > 0 ? T->nr : 1), sizeof *w);
    jm_rational d = {0}, t = {0}, b = {0};
    bool ok = w != nullptr;
    T->work += lp->num_nz + T->nc + T->nr;
    *finite = true;
    jm_rational_set_zero(out);
    for (int64_t i = 0; ok && i < T->nr; i++) {
        const double v = sign * y[i];
        const double side = v > 0.0 ? lp->row_lower[i] : lp->row_upper[i];
        if (v == 0.0 || !isfinite(v) || !isfinite(side)) {
            jm_rational_set_zero(&w[i]);
            continue;
        }
        ok = jm_rational_from_double(&w[i], v) && xmip_value(T, &b, side) &&
             jm_rational_mul(&t, &w[i], &b) && jm_rational_add(out, out, &t);
    }
    for (int64_t j = 0; ok && *finite && j < T->nc; j++) {
        ok = jm_rational_copy(&d, &cost[j]);
        for (int64_t k = lp->a_start[j]; ok && k < lp->a_start[j + 1]; k++) {
            const jm_rational *const wi = &w[lp->a_index[k]];
            if (jm_rational_is_zero(wi))
                continue;
            ok = jm_rational_mul(&t, &T->a[k], wi) && jm_rational_sub(&d, &d, &t);
        }
        if (!ok || jm_rational_is_zero(&d))
            continue;
        const double side = jm_rational_sign(&d) > 0 ? lp->col_lower[j]
                                                     : lp->col_upper[j];
        if (!isfinite(side)) {
            *finite = false;
            break;
        }
        ok = xmip_value(T, &b, side) && jm_rational_mul(&t, &d, &b) &&
             jm_rational_add(out, out, &t);
    }
    jm_rational_free_array(w, w != nullptr ? T->nr : 0);
    jm_rational_free(&d);
    jm_rational_free(&t);
    jm_rational_free(&b);
    return ok;
}

static bool beats_nothing(const xtree *T, const jm_rational *bound, bool *closed)
{
    *closed = false;
    if (!T->have)
        return true;
    int cmp = 0;
    if (!T->has_grain) {
        if (!jm_rational_cmp_checked(bound, &T->best, &cmp))
            return false;
        *closed = cmp >= 0;
        return true;
    }
    jm_rational next = {0};
    const bool ok = jm_rational_sub(&next, &T->best, &T->grain) &&
                    jm_rational_cmp_checked(bound, &next, &cmp);
    jm_rational_free(&next);
    *closed = cmp > 0;
    return ok;
}

static xnode node_fail(xtree *T, const char *why)
{
    T->why = why;
    return NODE_FAILED;
}

static bool limits_gone(xtree *T)
{
    const jm_config *const c = &T->m->cfg;
    if (c->work_limit > 0 && T->work >= c->work_limit)
        T->stop = JAOS_SOLVE_WORK_LIMIT;
    else if (c->time_limit > 0.0 &&
             jm_monotonic_seconds() - T->t0 >= c->time_limit)
        T->stop = JAOS_SOLVE_TIME_LIMIT;
    else if (c->mip_node_limit > 0 && T->nodes >= c->mip_node_limit)
        T->stop = JAOS_SOLVE_NODE_LIMIT;
    else
        return false;
    return true;
}

static jaos_status node_solve(xtree *T)
{
    const jm_config *const c = &T->m->cfg;
    if (c->work_limit > 0)
        T->lp->cfg.work_limit = c->work_limit > T->work ? c->work_limit - T->work
                                                        : 1;
    if (c->time_limit > 0.0) {
        const double left = c->time_limit - (jm_monotonic_seconds() - T->t0);
        T->lp->cfg.time_limit = left > 1e-3 ? left : 1e-3;
    }
    const jaos_status st = jaos_solve(T->lp);
    T->solves++;
    T->work += jaos_work_units(T->lp);
    T->iters += T->lp->solve_iters;
    return st;
}

static xnode split_at(xtree *T, int64_t col, double floor_at, double value)
{
    if (!(fabs(floor_at) < EXACT_MIP_LARGEST))
        return node_fail(T, "an integer column needs a value past 2^53");
    T->col = col;
    T->at = floor_at;
    T->frac = fmin(fmax(value - floor_at, 0.0), 1.0);
    return NODE_SPLIT;
}

static bool rational_floor(const jm_rational *v, double *at, bool *whole)
{
    *whole = jm_nat_is_one(&v->den) || jm_rational_is_zero(v);
    double f = floor(jm_rational_to_double(v));
    if (!(fabs(f) < EXACT_MIP_LARGEST)) {
        *at = f;
        return true;
    }
    jm_rational r = {0};
    int cmp = 0;
    bool ok = jm_rational_from_double(&r, f) &&
              jm_rational_cmp_checked(&r, v, &cmp);
    if (ok && cmp > 0)
        f -= 1.0;
    else if (ok && jm_rational_from_double(&r, f + 1.0) &&
             jm_rational_cmp_checked(&r, v, &cmp) && cmp <= 0)
        f += 1.0;
    jm_rational_free(&r);
    *at = f;
    return ok;
}

static xnode node_exact(xtree *T)
{
    jaos_model *const lp = T->lp;
    T->exact_solves++;
    T->work += lp->num_nz + T->nc + T->nr;
    if (jm_exact_finish(lp) != JAOS_OK)
        return node_fail(T, "a node's exact solve could not run");
    if (lp->solve_status == JAOS_SOLVE_INFEASIBLE)
        return NODE_CLOSED;
    const char *s = nullptr;
    if (lp->solve_status != JAOS_SOLVE_OPTIMAL ||
        jaos_exact_objective(lp, &s) != JAOS_OK)
        return node_fail(T, "a node's exact solve proved nothing");

    jm_rational v = {0};
    bool closed = false;
    xnode res = NODE_CLOSED;
    if (!jm_rational_from_decimal(&v, s)) {
        res = node_fail(T, XMIP_NUMBER);
        goto out;
    }
    if (T->m->sense == JAOS_MAXIMIZE)
        jm_rational_neg(&v);
    if (T->depth == 0 && !T->bounded) {
        if (!jm_rational_copy(&T->root, &v)) {
            res = node_fail(T, XMIP_NUMBER);
            goto out;
        }
        T->bounded = true;
    }
    if (!beats_nothing(T, &v, &closed)) {
        res = node_fail(T, XMIP_NUMBER);
        goto out;
    }
    if (closed)
        goto out;

    int64_t col = -1;
    double at = 0.0, away = 0.0, value = 0.0;
    jm_rational x = {0};
    for (int64_t j = 0; j < T->nc; j++) {
        if (!T->integer[j])
            continue;
        double f = 0.0;
        bool whole = false;
        if (jaos_exact_col_value(lp, j, &s) != JAOS_OK ||
            !jm_rational_from_decimal(&x, s) || !rational_floor(&x, &f, &whole)) {
            res = node_fail(T, XMIP_NUMBER);
            break;
        }
        if (whole)
            continue;
        const double d = jm_rational_to_double(&x);
        const double far = fmin(d - f, f + 1.0 - d);
        if (col < 0 || far > away) {
            col = j;
            at = f;
            away = far;
            value = d;
        }
    }
    jm_rational_free(&x);
    if (res != NODE_CLOSED)
        goto out;
    if (col >= 0) {
        res = split_at(T, col, at, value);
        goto out;
    }
    for (int64_t j = 0; j < T->nc; j++)
        T->point[j] = lp->sol_col[j];
    jm_rational_swap(&T->best, &v);
    T->have = true;
    jm_log(T->m, JAOS_LOG_SUMMARY,
           "exact: node %lld, incumbent %.15g, exact over the rationals",
           (long long)T->nodes, lp->objective);
out:
    jm_rational_free(&v);
    return res;
}

static void pseudo_learn(xtree *T, double obj)
{
    if (T->depth == 0)
        return;
    const xframe *const f = &T->path[T->depth - 1];
    const bool up = f->second != f->up_first;
    const double step = up ? 1.0 - f->frac : f->frac;
    const double rise = fmax(obj - f->obj, 0.0);
    if (!(step > EXACT_MIP_FRACTION) || !isfinite(rise))
        return;
    T->pseudo[f->col].gain[up] += rise / step;
    T->pseudo[f->col].seen[up]++;
}

static int64_t pseudo_pick(const xtree *T)
{
    const double *const x = T->lp->sol_col;
    double mean[2] = {0.0, 0.0};
    for (int up = 0; up < 2; up++) {
        double sum = 0.0;
        int64_t n = 0;
        for (int64_t j = 0; j < T->nc; j++)
            if (T->pseudo[j].seen[up] > 0) {
                sum += T->pseudo[j].gain[up] / (double)T->pseudo[j].seen[up];
                n++;
            }
        mean[up] = n > 0 ? sum / (double)n : 1.0;
    }
    int64_t col = -1;
    double best = -1.0;
    for (int64_t j = 0; j < T->nc; j++) {
        if (!T->integer[j])
            continue;
        const double f = x[j] - floor(x[j]);
        if (!(fmin(f, 1.0 - f) > EXACT_MIP_FRACTION))
            continue;
        double side[2];
        for (int up = 0; up < 2; up++) {
            const xpseudo *const p = &T->pseudo[j];
            const double g = p->seen[up] > 0
                                 ? p->gain[up] / (double)p->seen[up] : mean[up];
            side[up] = fmax(g * (up ? 1.0 - f : f), EXACT_MIP_FRACTION);
        }
        const double score = side[0] * side[1];
        if (score > best) {
            best = score;
            col = j;
        }
    }
    return col;
}

static xnode node_process(xtree *T)
{
    jaos_model *const lp = T->lp;
    if (limits_gone(T))
        return NODE_STOPPED;
    T->nodes++;
    for (int64_t j = 0; j < T->nc; j++)
        if (lp->col_lower[j] > lp->col_upper[j])
            return NODE_CLOSED;
    if (node_solve(T) != JAOS_OK)
        return node_fail(T, "a node's linear program could not be solved");
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    jm_rational b = {0};
    bool finite = false, closed = false;
    xnode res = NODE_FAILED;

    switch (lp->solve_status) {
    case JAOS_SOLVE_INFEASIBLE:
        if (lp->farkas_ok && lp->sol_farkas != nullptr)
            for (int side = 0; side < 2 && !closed; side++) {
                if (!dual_bound(T, lp->sol_farkas, side == 0 ? 1.0 : -1.0,
                                T->zero, &b, &finite)) {
                    res = node_fail(T, XMIP_NUMBER);
                    goto out;
                }
                closed = finite && jm_rational_sign(&b) > 0;
            }
        if (closed) {
            T->by_ray++;
            res = NODE_CLOSED;
            goto out;
        }
        res = node_exact(T);
        goto out;
    case JAOS_SOLVE_OPTIMAL:
        break;
    case JAOS_SOLVE_WORK_LIMIT:
    case JAOS_SOLVE_TIME_LIMIT:
    case JAOS_SOLVE_INTERRUPTED:
        T->stop = lp->solve_status;
        res = NODE_STOPPED;
        goto out;
    case JAOS_SOLVE_UNBOUNDED:
        res = node_fail(T, "a node's linear program is unbounded");
        goto out;
    default:
        res = node_fail(T, "a node's linear program ended without an answer");
        goto out;
    }

    const double best = T->have ? jm_rational_to_double(&T->best) : INFINITY;
    const double here = sigma * lp->objective;
    T->obj = here;
    pseudo_learn(T, here);
    const double grain = T->has_grain ? jm_rational_to_double(&T->grain) : 0.0;
    const double slack = EXACT_MIP_NEAR * (1.0 + fabs(best));
    const bool near = T->have && here >= best - grain - slack;
    const bool root = T->depth == 0 && !T->bounded;
    if (near || root) {
        if (!dual_bound(T, lp->sol_dual, sigma, T->cost, &b, &finite)) {
            res = node_fail(T, XMIP_NUMBER);
            goto out;
        }
        if (finite) {
            jm_rational off = {0};
            bool ok = xmip_value(T, &off, sigma * lp->obj_offset) &&
                      jm_rational_add(&b, &b, &off);
            jm_rational_free(&off);
            if (ok && !T->bounded) {
                ok = jm_rational_copy(&T->root, &b);
                T->bounded = ok;
            }
            if (!ok || !beats_nothing(T, &b, &closed)) {
                res = node_fail(T, XMIP_NUMBER);
                goto out;
            }
            if (closed) {
                T->by_bound++;
                res = NODE_CLOSED;
                goto out;
            }
        }
        if ((root && !T->bounded) || (near && here >= best - slack)) {
            res = node_exact(T);
            goto out;
        }
    }

    const int64_t col = pseudo_pick(T);
    res = col >= 0 ? split_at(T, col, floor(lp->sol_col[col]), lp->sol_col[col])
                   : node_exact(T);
out:
    jm_rational_free(&b);
    return res;
}

static bool child_set(xtree *T, const xframe *f, bool up)
{
    return jaos_set_col_bounds(T->lp, f->col, up ? f->at + 1.0 : f->lo,
                               up ? f->hi : f->at) == JAOS_OK;
}

static xframe *path_push(xtree *T)
{
    if (!JM_GROW(T->path, T->cap, T->depth + 1))
        return nullptr;
    if (T->depth == T->held) {
        T->path[T->depth].y = jm_alloc_array(T->nr > 0 ? T->nr : 1,
                                             sizeof(double));
        if (T->path[T->depth].y == nullptr)
            return nullptr;
        T->held++;
    }
    xframe *const f = &T->path[T->depth++];
    f->col = T->col;
    f->lo = T->lp->col_lower[T->col];
    f->hi = T->lp->col_upper[T->col];
    f->at = T->at;
    f->frac = T->frac;
    f->obj = T->obj;
    f->up_first = T->frac > 0.5;
    f->second = false;
    if (T->nr > 0)
        memcpy(f->y, T->lp->sol_dual, (size_t)T->nr * sizeof *f->y);
    return f;
}

static bool open_bound(xtree *T, const double *y, jm_rational *least,
                       bool *known)
{
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    jm_rational b = {0}, off = {0};
    bool finite = false;
    bool ok = dual_bound(T, y, sigma, T->cost, &b, &finite) &&
              xmip_value(T, &off, sigma * T->m->obj_offset) &&
              jm_rational_add(&b, &b, &off);
    int cmp = 0;
    if (ok && finite && *known)
        ok = jm_rational_cmp_checked(&b, least, &cmp);
    if (ok && finite && cmp < 0)
        jm_rational_swap(least, &b);
    *known = *known && ok && finite;
    jm_rational_free(&b);
    jm_rational_free(&off);
    return ok;
}

static void bound_at_stop(xtree *T)
{
    if (T->depth == 0 || !T->bounded || T->feasibility)
        return;
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    jm_rational least = {0}, off = {0};
    bool finite = false;
    bool known = dual_bound(T, T->path[T->depth - 1].y, sigma, T->cost, &least,
                            &finite) && finite &&
                 xmip_value(T, &off, sigma * T->m->obj_offset) &&
                 jm_rational_add(&least, &least, &off);
    while (known && T->depth > 0) {
        const xframe *const f = &T->path[T->depth - 1];
        if (!f->second)
            known = child_set(T, f, !f->up_first) &&
                    open_bound(T, f->y, &least, &known);
        known = known && jaos_set_col_bounds(T->lp, f->col, f->lo, f->hi) ==
                             JAOS_OK;
        T->depth--;
    }
    int cmp = 0;
    if (known && T->have && jm_rational_cmp_checked(&T->best, &least, &cmp) &&
        cmp < 0)
        known = jm_rational_copy(&least, &T->best);
    if (known && jm_rational_cmp_checked(&least, &T->root, &cmp) && cmp > 0)
        jm_rational_swap(&T->root, &least);
    jm_rational_free(&least);
    jm_rational_free(&off);
}

static xnode tree_run(xtree *T)
{
    T->depth = 0;
    for (;;) {
        const xnode n = node_process(T);
        if (n == NODE_STOPPED || n == NODE_FAILED)
            return n;
        if (T->feasibility && T->have)
            return NODE_CLOSED;
        if (n == NODE_SPLIT) {
            xframe *const f = path_push(T);
            if (f == nullptr)
                return node_fail(T, "out of memory");
            if (!child_set(T, f, f->up_first))
                return node_fail(T, "out of memory");
            continue;
        }
        while (T->depth > 0 && T->path[T->depth - 1].second) {
            const xframe *const f = &T->path[--T->depth];
            if (jaos_set_col_bounds(T->lp, f->col, f->lo, f->hi) != JAOS_OK)
                return node_fail(T, "out of memory");
        }
        if (T->depth == 0)
            return NODE_CLOSED;
        xframe *const f = &T->path[T->depth - 1];
        f->second = true;
        if (!child_set(T, f, !f->up_first))
            return node_fail(T, "out of memory");
    }
}

static bool tree_build(xtree *T, jaos_model *m)
{
    T->m = m;
    T->nc = m->num_col;
    T->nr = m->num_row;
    T->integer = m->col_integer;
    if (jaos_model_copy(m, &T->lp) != JAOS_OK)
        return false;
    jaos_model *const lp = T->lp;
    free(lp->col_integer);
    lp->col_integer = nullptr;
    jm_config *const c = &lp->cfg;
    c->exact = false;
    c->force_primal = c->pdlp = c->concurrent = c->barrier = false;
    c->no_presolve = c->no_aggregate = true;
    c->log_cb = nullptr;
    c->progress_cb = m->cfg.progress_cb;
    c->progress_user = m->cfg.progress_user;

    const int64_t nc = T->nc > 0 ? T->nc : 1, nz = m->num_nz > 0 ? m->num_nz : 1;
    T->cost = calloc((size_t)nc, sizeof *T->cost);
    T->zero = calloc((size_t)nc, sizeof *T->zero);
    T->a = calloc((size_t)nz, sizeof *T->a);
    T->point = jm_alloc_array(nc, sizeof *T->point);
    T->pseudo = jm_calloc_array(nc, sizeof *T->pseudo);
    if (T->cost == nullptr || T->zero == nullptr || T->a == nullptr ||
        T->point == nullptr || T->pseudo == nullptr)
        return false;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    for (int64_t j = 0; j < T->nc; j++)
        if (!xmip_value(T, &T->cost[j], sigma * m->col_cost[j]))
            return false;
    for (int64_t k = 0; k < m->num_nz; k++)
        if (!xmip_value(T, &T->a[k], m->a_value[k]))
            return false;
    for (int64_t j = 0; j < T->nc; j++)
        if (T->integer[j] &&
            jaos_set_col_bounds(lp, j, ceil(m->col_lower[j]),
                                floor(m->col_upper[j])) != JAOS_OK)
            return false;
    return xmip_grain(T);
}

static void tree_free(xtree *T)
{
    jm_rational_free_array(T->cost, T->cost != nullptr ? T->nc : 0);
    jm_rational_free_array(T->zero, T->zero != nullptr ? T->nc : 0);
    jm_rational_free_array(T->a, T->a != nullptr ? T->m->num_nz : 0);
    jm_rational_free(&T->grain);
    jm_rational_free(&T->best);
    jm_rational_free(&T->root);
    for (int64_t k = 0; k < T->held; k++)
        free(T->path[k].y);
    free(T->point);
    free(T->path);
    free(T->pseudo);
    jaos_model_free(T->lp);
}

static bool hold_integers(xtree *T, const double *at)
{
    for (int64_t j = 0; j < T->nc; j++) {
        if (!T->integer[j])
            continue;
        const double v = floor(at[j] + 0.5);
        if (!(fabs(v) < EXACT_MIP_LARGEST) ||
            v < T->m->col_lower[j] || v > T->m->col_upper[j] ||
            jaos_set_col_bounds(T->lp, j, v, v) != JAOS_OK)
            return false;
    }
    return true;
}

static bool free_integers(xtree *T)
{
    for (int64_t j = 0; j < T->nc; j++)
        if (T->integer[j] &&
            jaos_set_col_bounds(T->lp, j, ceil(T->m->col_lower[j]),
                                floor(T->m->col_upper[j])) != JAOS_OK)
            return false;
    return true;
}

static void seed(xtree *T, const double *x)
{
    if (hold_integers(T, x) && node_solve(T) == JAOS_OK &&
        T->lp->solve_status == JAOS_SOLVE_OPTIMAL) {
        T->bounded = true;
        (void)node_exact(T);
        T->bounded = false;
        T->why = nullptr;
    }
}

static double bound_below(const jm_rational *v)
{
    double d = jm_rational_to_double(v);
    jm_rational r = {0};
    int cmp = 0;
    if (!isfinite(d) || !jm_rational_from_double(&r, d) ||
        !jm_rational_cmp_checked(&r, v, &cmp))
        d = -INFINITY;
    else if (cmp > 0)
        d = nextafter(d, -INFINITY);
    jm_rational_free(&r);
    return d;
}

static bool keep_point(jaos_model *m, const double *x, double obj)
{
    const int64_t nc = m->num_col;
    if (m->mip_inc_x == nullptr)
        m->mip_inc_x = jm_alloc_array(nc > 0 ? nc : 1, sizeof *m->mip_inc_x);
    if (m->mip_inc_x == nullptr)
        return false;
    bool same = m->mip_pool_n > 0;
    for (int64_t j = 0; j < nc; j++) {
        same = same && (!m->col_integer[j] || m->mip_pool_x[j] == x[j]);
        m->mip_inc_x[j] = x[j];
    }
    if (!same)
        m->mip_pool_n = 0;
    m->mip_inc_obj = obj;
    m->mip_has_incumbent = true;
    return true;
}

static bool same_optimum(const xtree *T)
{
    jm_rational v = {0};
    int cmp = 1;
    bool ok = jm_rational_from_decimal(&v, T->lp->exact_obj);
    if (ok && T->m->sense == JAOS_MAXIMIZE)
        jm_rational_neg(&v);
    ok = ok && jm_rational_cmp_checked(&v, &T->best, &cmp) && cmp == 0;
    jm_rational_free(&v);
    return ok;
}

static bool publish_optimum(xtree *T)
{
    jaos_model *const m = T->m, *const lp = T->lp;
    const size_t nc = (size_t)T->nc, nr = (size_t)T->nr;
    if (!hold_integers(T, T->point) || node_solve(T) != JAOS_OK ||
        jm_exact_finish(lp) != JAOS_OK ||
        lp->solve_status != JAOS_SOLVE_OPTIMAL || lp->exact_obj == nullptr ||
        !same_optimum(T) || jm_model_ensure_solution_arrays(m) != JAOS_OK)
        return false;
    if (nc > 0) {
        memcpy(m->sol_col, lp->sol_col, nc * sizeof *m->sol_col);
        memcpy(m->sol_redcost, lp->sol_redcost, nc * sizeof *m->sol_redcost);
        memcpy(m->sol_col_status, lp->sol_col_status,
               nc * sizeof *m->sol_col_status);
    }
    if (nr > 0) {
        memcpy(m->sol_row, lp->sol_row, nr * sizeof *m->sol_row);
        memcpy(m->sol_dual, lp->sol_dual, nr * sizeof *m->sol_dual);
        memcpy(m->sol_row_status, lp->sol_row_status,
               nr * sizeof *m->sol_row_status);
    }
    jm_model_drop_exact(m);
    m->exact_col = lp->exact_col;
    m->exact_obj = lp->exact_obj;
    lp->exact_col = nullptr;
    lp->exact_obj = nullptr;
    m->sol_basis_ok = jm_model_basis_count_ok(m);
    m->objective = lp->objective;
    m->farkas_ok = m->ray_ok = false;
    m->solve_status = JAOS_SOLVE_OPTIMAL;
    if (!keep_point(m, m->sol_col, m->objective))
        return false;
    m->mip_bound = m->objective;
    jm_mip_take_published(m);
    return true;
}

static jaos_status exact_mip_fail(jaos_model *m, const char *why)
{
    jm_model_drop_exact(m);
    m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
    jm_set_err(m, "exact solving: %s", why != nullptr ? why : "no proof");
    return JAOS_OK;
}

static xnode root_unbounded(xtree *T, bool *unbounded)
{
    jaos_model *const lp = T->lp;
    *unbounded = false;
    if (node_solve(T) != JAOS_OK)
        return node_fail(T, "the root's linear program could not be solved");
    if (lp->solve_status != JAOS_SOLVE_UNBOUNDED)
        return NODE_CLOSED;
    if (jm_exact_finish(lp) != JAOS_OK ||
        lp->solve_status != JAOS_SOLVE_UNBOUNDED)
        return node_fail(T, "the root's unbounded direction has no exact proof");
    *unbounded = true;
    for (int64_t j = 0; j < T->nc; j++) {
        jm_rational_set_zero(&T->cost[j]);
        if (jaos_set_col_cost(lp, j, 0.0) != JAOS_OK)
            return node_fail(T, "out of memory");
    }
    jm_rational_set_zero(&T->grain);
    T->has_grain = false;
    T->have = false;
    T->feasibility = true;
    return NODE_CLOSED;
}

jaos_status jm_exact_branch_and_bound(jaos_model *m)
{
    const double t0 = jm_monotonic_seconds();
    if (m->cfg.node_cb != nullptr) {
        jm_set_err(m, "exact solving of a model with integer columns takes no "
                      "node callback: its proof is about the model alone");
        return JAOS_ERR_INVALID_INPUT;
    }
    m->cfg.exact = false;
    jaos_status st = jm_branch_and_bound(m);
    m->cfg.exact = true;
    if (st != JAOS_OK)
        return st;
    const jaos_solve_status found = m->solve_status;
    if (found != JAOS_SOLVE_OPTIMAL && found != JAOS_SOLVE_INFEASIBLE &&
        found != JAOS_SOLVE_UNBOUNDED && found != JAOS_SOLVE_NUMERICAL_ERROR)
        return JAOS_OK;

    xtree T = { .t0 = t0, .work = m->solve_work, .nodes = m->mip_nodes,
                .iters = m->solve_iters, .solves = m->mip_solves };
    const int64_t before = T.nodes;
    bool unbounded = false;
    xnode n = NODE_FAILED;
    if (!tree_build(&T, m)) {
        st = exact_mip_fail(m, "out of memory, or a number of the model "
                               "outgrew the limb budget");
        goto out;
    }
    n = root_unbounded(&T, &unbounded);
    if (n == NODE_CLOSED) {
        if (m->mip_has_incumbent && m->mip_inc_x != nullptr)
            seed(&T, m->mip_inc_x);
        n = free_integers(&T) ? tree_run(&T) : node_fail(&T, "out of memory");
    }

    if (n == NODE_CLOSED && T.have && !unbounded) {
        if (!publish_optimum(&T)) {
            n = node_fail(&T, "the optimum could not be published");
        } else {
            jm_log(m, JAOS_LOG_SUMMARY,
                   "exact: optimum proved over the rationals by a tree of "
                   "%lld nodes, %lld closed by an exact bound, %lld by an "
                   "exact ray, %lld nodes solved exactly",
                   (long long)(T.nodes - before), (long long)T.by_bound,
                   (long long)T.by_ray, (long long)T.exact_solves);
        }
    } else if (n == NODE_CLOSED && T.have) {
        if (found != JAOS_SOLVE_UNBOUNDED)
            m->farkas_ok = m->ray_ok = m->sol_basis_ok = false;
        m->solve_status = JAOS_SOLVE_UNBOUNDED;
        m->mip_bound = m->sense == JAOS_MAXIMIZE ? INFINITY : -INFINITY;
        jm_log(m, JAOS_LOG_SUMMARY, "exact: an integer point and an exact "
               "direction prove the model unbounded");
    } else if (n == NODE_CLOSED) {
        if (found != JAOS_SOLVE_INFEASIBLE)
            m->farkas_ok = m->ray_ok = m->sol_basis_ok = false;
        m->solve_status = JAOS_SOLVE_INFEASIBLE;
        m->mip_has_incumbent = false;
        m->mip_pool_n = 0;
        m->mip_bound = m->sense == JAOS_MAXIMIZE ? -INFINITY : INFINITY;
        jm_log(m, JAOS_LOG_SUMMARY, "exact: infeasibility proved over the "
               "rationals by a tree of %lld nodes",
               (long long)(T.nodes - before));
    } else if (n == NODE_STOPPED) {
        m->solve_status = T.stop;
        bound_at_stop(&T);
        m->sol_basis_ok = m->farkas_ok = m->ray_ok = false;
        const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
        m->mip_bound = T.bounded && !unbounded
                           ? sigma * bound_below(&T.root)
                           : sigma * -INFINITY;
        m->mip_has_incumbent = false;
        if (T.have && !unbounded &&
            !keep_point(m, T.point, sigma * jm_rational_to_double(&T.best)))
            st = JAOS_ERR_OUT_OF_MEMORY;
    }
    if (n == NODE_FAILED)
        st = exact_mip_fail(m, T.why);
    m->solve_work = T.work;
    m->solve_iters = T.iters;
    m->mip_nodes = T.nodes;
    m->mip_solves = T.solves;
out:
    m->solve_time = jm_monotonic_seconds() - t0;
    tree_free(&T);
    return st;
}
