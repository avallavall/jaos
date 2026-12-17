/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "jaos_sys.h"

#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr double EXACT_MIP_FRACTION = 1e-6;
constexpr double EXACT_MIP_NEAR = 1e-6;
constexpr double EXACT_MIP_LARGEST = 0x1p53;
constexpr int EXACT_MIP_IMPLIED = 4;
constexpr int EXACT_MIP_DUAL_BITS = 30;
constexpr int EXACT_MIP_POINT_BITS = 26;
constexpr int EXACT_MIP_CUT_ROUNDS = 6;
constexpr int64_t EXACT_MIP_CUTS = 20;
constexpr double EXACT_MIP_CUT_AWAY = 0.01;
constexpr int EXACT_MIP_CUT_WEIGHT = 24;
constexpr int EXACT_MIP_CUT_BITS = 17;
constexpr double EXACT_MIP_CUT_DEPTH = 1e-4;

typedef enum {
    NODE_CLOSED = 0,
    NODE_SPLIT,
    NODE_STOPPED,
    NODE_FAILED,
} xnode;

typedef enum {
    CUT_COLUMN = 0,
    CUT_SEMI,
    CUT_SET,
} xcut;

typedef struct {
    xcut kind;
    int64_t who, mark;
    double at;
    double obj, frac;
    double *y;
    bool up_first, second, blind;
} xframe;

typedef struct {
    int64_t col;
    double lo, hi;
} xbox;

typedef struct {
    double gain[2];
    int64_t seen[2];
} xpseudo;

typedef struct {
    jaos_model *m, *lp;
    int64_t nc, nr;
    const bool *integer;

    jm_rational *cost, *a, *zero;
    bool quadratic;
    jm_symmetric q;
    jm_rational *slope, *near_x, base;
    double *short_x;
    int64_t na;
    double *implied_lo, *implied_hi;
    int64_t *ind_start, *ind_row;
    bool *whole_row;
    int64_t cuts;
    jm_rational grain;
    bool has_grain;

    bool have;
    jm_rational best;
    double *point;

    bool bounded;
    jm_rational root;
    bool feasibility, found;
    int64_t feas_depth;

    xframe *path;
    int64_t depth, cap, held;
    xbox *undo, *tight;
    int64_t nundo, undo_cap, ntight, tight_cap;
    xpseudo *pseudo;
    double obj;

    int64_t nodes, solves, exact_solves, by_bound, by_ray;
    int64_t work, iters;
    double t0;

    xcut kind;
    int64_t who;
    double at, frac;
    bool blind;

    jaos_solve_status stop;
    const char *why;
    char text[320];

    bool keep, logging;
    jm_text log, fix, where, ray;
    int64_t *cut_id;
} xtree;

static const char *const XMIP_NUMBER = "a number outgrew the limb budget";

static bool xmip_value(const xtree *T, jm_rational *r, double d)
{
    return jm_rational_from_value(r, d, T->m->cfg.exact_decimal);
}

static bool quadratic_grain(xtree *T, int64_t j)
{
    jm_rational half = {0}, v = {0}, two = {0};
    bool ok = true;
    jm_rational_set_i64(&two, 2);
    jm_rational_set_zero(&half);
    for (int64_t p = T->q.start[j]; ok && p < T->q.start[j + 1]; p++) {
        ok = xmip_value(T, &v, T->q.value[p]) && jm_rational_gcd(&T->grain, &v);
        if (ok && T->q.index[p] == j)
            ok = jm_rational_div(&half, &v, &two);
    }
    ok = ok && jm_rational_add(&v, &T->cost[j], &half) && jm_rational_gcd(&T->grain, &v);
    jm_rational_free(&half);
    jm_rational_free(&v);
    jm_rational_free(&two);
    return ok;
}

static bool xmip_grain(xtree *T)
{
    jm_rational_set_zero(&T->grain);
    T->has_grain = false;
    for (int64_t j = 0; T->quadratic && j < T->nc; j++) {
        if (T->q.start[j + 1] == T->q.start[j] && jm_rational_is_zero(&T->cost[j]))
            continue;
        if (!T->integer[j])
            return true;
        if (!quadratic_grain(T, j))
            return false;
    }
    if (T->quadratic) {
        T->has_grain = !jm_rational_is_zero(&T->grain);
        return true;
    }
    for (int64_t j = 0; j < T->nc; j++) {
        if (jm_rational_is_zero(&T->cost[j]))
            continue;
        if (!T->integer[j])
            return true;
        if (!jm_rational_gcd(&T->grain, &T->cost[j]))
            return false;
    }
    T->has_grain = !jm_rational_is_zero(&T->grain);
    return true;
}

static bool semi(const jaos_model *m, int64_t j)
{
    return m->col_semi != nullptr && m->col_semi[j] && m->col_lower[j] > 0.0;
}

static bool side_known(const xtree *T, int64_t j, bool up)
{
    return isfinite(up ? T->lp->col_upper[j] : T->lp->col_lower[j]) ||
           isfinite(up ? T->implied_hi[j] : T->implied_lo[j]);
}

static bool side_value(const xtree *T, jm_rational *r, int64_t j, bool up)
{
    const double own = up ? T->lp->col_upper[j] : T->lp->col_lower[j];
    return isfinite(own) ? xmip_value(T, r, own)
                         : jm_rational_from_double(r, up ? T->implied_hi[j]
                                                         : T->implied_lo[j]);
}

static bool rows_follow(xtree *T, int64_t j)
{
    if (T->ind_start == nullptr)
        return true;
    const jaos_model *const m = T->m;
    const double lo = T->lp->col_lower[j], hi = T->lp->col_upper[j];
    for (int64_t k = T->ind_start[j]; k < T->ind_start[j + 1]; k++) {
        const int64_t i = T->ind_row[k];
        const bool on = lo == hi && lo == (double)m->row_ind_val[i];
        const double a = on ? m->row_lower[i] : -INFINITY;
        const double b = on ? m->row_upper[i] : INFINITY;
        if ((T->lp->row_lower[i] != a || T->lp->row_upper[i] != b) &&
            jaos_set_row_bounds(T->lp, i, a, b) != JAOS_OK)
            return false;
    }
    return true;
}

static bool col_set(xtree *T, int64_t j, double lo, double hi)
{
    if (!JM_GROW(T->undo, T->undo_cap, T->nundo + 1))
        return false;
    T->undo[T->nundo++] = (xbox){ .col = j, .lo = T->lp->col_lower[j],
                                  .hi = T->lp->col_upper[j] };
    return jaos_set_col_bounds(T->lp, j, lo, hi) == JAOS_OK && rows_follow(T, j);
}

static bool col_zero(xtree *T, int64_t j)
{
    const bool can = T->lp->col_lower[j] <= 0.0 && T->lp->col_upper[j] >= 0.0;
    return col_set(T, j, can ? 0.0 : 1.0, 0.0);
}

static bool undo_to(xtree *T, int64_t mark)
{
    bool ok = true;
    while (ok && T->nundo > mark) {
        const xbox *const b = &T->undo[--T->nundo];
        ok = jaos_set_col_bounds(T->lp, b->col, b->lo, b->hi) == JAOS_OK &&
             rows_follow(T, b->col);
    }
    return ok;
}

static void put_rational(jm_text *t, const jm_rational *v)
{
    char *const s = jm_rational_decimal(v);
    if (s == nullptr)
        t->bad = true;
    else
        jm_text_put(t, "%s", s);
    free(s);
}

static void put_value(const xtree *T, jm_text *t, double v)
{
    jm_rational r = {0};
    if (!xmip_value(T, &r, v))
        t->bad = true;
    else
        put_rational(t, &r);
    jm_rational_free(&r);
}

static int64_t row_id(const xtree *T, int64_t i)
{
    const int64_t own = T->m->num_row;
    return i < own || T->cut_id == nullptr ? i : T->cut_id[i - own];
}

static int dual_step(const xtree *T, const double *y, int bits)
{
    double most = 0.0;
    for (int64_t i = 0; i < T->nr; i++)
        most = fmax(most, fabs(y[i]));
    return bits > 0 && most > 0.0 && isfinite(most) ? bits - ilogb(most)
                                                    : INT_MIN;
}

static double dual_round(double v, int e)
{
    return e == INT_MIN ? v : scalbn(floor(scalbn(v, e) + 0.5), -e);
}

static bool row_counts(const xtree *T, int64_t i, double v)
{
    return v != 0.0 && isfinite(v) &&
           isfinite(v > 0.0 ? T->lp->row_lower[i] : T->lp->row_upper[i]);
}

static int lowest_bit(double v)
{
    int e = 0;
    uint64_t k = (uint64_t)scalbn(fabs(frexp(v, &e)), 53);
    for (e -= 53; (k & 1) == 0; k >>= 1)
        e++;
    return e;
}

static void put_weights(const xtree *T, jm_text *t, const double *y, double sign,
                        int bits)
{
    const int e = dual_step(T, y, bits);
    int low = INT_MAX, top = INT_MIN;
    for (int64_t i = 0; i < T->nr; i++) {
        const double v = dual_round(sign * y[i], e);
        if (!row_counts(T, i, v))
            continue;
        const int b = lowest_bit(v), h = ilogb(v);
        low = b < low ? b : low;
        top = h > top ? h : top;
    }
    const bool whole = low <= top && top - low < 62;
    jm_text_put(t, " %d", whole ? -low : 0);
    jm_rational r = {0};
    for (int64_t i = 0; i < T->nr; i++) {
        const double v = dual_round(sign * y[i], e);
        if (!row_counts(T, i, v))
            continue;
        jm_text_put(t, " %" PRId64 ":", row_id(T, i));
        if (whole)
            jm_text_put(t, "%" PRId64, (int64_t)scalbn(v, -low));
        else if (jm_rational_from_double(&r, v))
            put_rational(t, &r);
        else
            t->bad = true;
    }
    jm_rational_free(&r);
}

static void put_point(const xtree *T, jm_text *t)
{
    if (!T->quadratic)
        return;
    jm_text_put(t, " @");
    for (int64_t j = 0; j < T->nc; j++)
        if (T->short_x[j] != 0.0 && T->q.start[j + 1] > T->q.start[j]) {
            jm_text_put(t, " %" PRId64 ":", j);
            put_rational(t, &T->near_x[j]);
        }
}

static void put_leaf(xtree *T, const char *kind, const double *y, double sign,
                     int bits)
{
    if (!T->logging)
        return;
    jm_text_put(&T->log, "%s", kind);
    if (y != nullptr)
        put_weights(T, &T->log, y, sign, bits);
    if (kind[0] == 'b')
        put_point(T, &T->log);
    jm_text_put(&T->log, "\n");
}

static void put_pairs(const xtree *T, jm_text *t, char *const *v, int64_t n,
                      bool rows, bool minus)
{
    for (int64_t k = 0; k < n; k++)
        if (v[k] != nullptr && strcmp(v[k], "0") != 0)
            jm_text_put(t, " %" PRId64 ":%s%s", rows ? row_id(T, k) : k,
                        minus && v[k][0] != '-' ? "-" : "",
                        v[k] + (minus && v[k][0] == '-'));
}

static void put_exact_leaf(xtree *T, const char *kind, char *const *y, bool minus)
{
    if (!T->logging)
        return;
    if (!jm_exact_fill(T->lp))
        T->log.bad = true;
    jm_text_put(&T->log, "%s 0", kind);
    if (y != nullptr)
        put_pairs(T, &T->log, y, T->nr, true, minus);
    if (kind[0] == 'b' && T->quadratic) {
        jm_text_put(&T->log, " @");
        put_pairs(T, &T->log, T->lp->exact_col, T->nc, false, false);
    }
    jm_text_put(&T->log, "\n");
}

static double round_out(const jm_rational *v, bool up)
{
    double d = jm_rational_to_double(v);
    jm_rational r = {0};
    int cmp = 0;
    if (!isfinite(d) || !jm_rational_from_double(&r, d) ||
        !jm_rational_cmp_checked(&r, v, &cmp))
        d = up ? INFINITY : -INFINITY;
    else if (up ? cmp < 0 : cmp > 0)
        d = nextafter(d, up ? INFINITY : -INFINITY);
    jm_rational_free(&r);
    return d;
}

static bool rational_floor(const jm_rational *v, double *at, bool *whole);

static bool implied_side(const xtree *T, int64_t j, const jm_rational *b, bool up,
                         double *v)
{
    if (!T->integer[j]) {
        *v = round_out(b, up);
        return true;
    }
    bool whole = false;
    if (!rational_floor(b, v, &whole))
        return false;
    *v += !up && !whole ? 1.0 : 0.0;
    if (!(fabs(*v) < EXACT_MIP_LARGEST))
        *v = INFINITY;
    return true;
}

static bool imply_from_row(xtree *T, int64_t i, bool upper, bool *moved)
{
    const jaos_model *const lp = T->lp;
    const double end = upper ? lp->row_upper[i] : lp->row_lower[i];
    if (!isfinite(end))
        return true;
    jm_rational acc = {0}, a = {0}, b = {0}, t = {0}, rhs = {0};
    int64_t open = 0, at = -1;
    bool missing = false;
    bool ok = xmip_value(T, &rhs, end);
    for (int64_t k = lp->ar_start[i]; ok && k < lp->ar_start[i + 1]; k++) {
        const int64_t j = lp->ar_index[k];
        const double c = upper ? lp->ar_value[k] : -lp->ar_value[k];
        if (c == 0.0)
            continue;
        missing = missing || !side_known(T, j, c > 0.0);
        if (!side_known(T, j, c < 0.0)) {
            open++;
            at = k;
            continue;
        }
        ok = xmip_value(T, &a, c) && side_value(T, &b, j, c < 0.0) &&
             jm_rational_mul(&t, &a, &b) && jm_rational_add(&acc, &acc, &t);
    }
    if (!upper)
        jm_rational_neg(&rhs);
    for (int64_t k = lp->ar_start[i];
         ok && missing && open < 2 && k < lp->ar_start[i + 1]; k++) {
        const int64_t j = lp->ar_index[k];
        const double c = upper ? lp->ar_value[k] : -lp->ar_value[k];
        if (c == 0.0 || (open == 1 && k != at) || side_known(T, j, c > 0.0))
            continue;
        ok = xmip_value(T, &a, c) && jm_rational_sub(&t, &rhs, &acc);
        if (ok && open == 0) {
            jm_rational own = {0};
            ok = side_value(T, &b, j, c < 0.0) && jm_rational_mul(&own, &a, &b) &&
                 jm_rational_add(&t, &t, &own);
            jm_rational_free(&own);
        }
        ok = ok && jm_rational_div(&b, &t, &a);
        if (!ok)
            break;
        double v = INFINITY;
        ok = implied_side(T, j, &b, c > 0.0, &v);
        if (ok && isfinite(v)) {
            *(c > 0.0 ? &T->implied_hi[j] : &T->implied_lo[j]) = v;
            *moved = true;
            if (T->keep && jm_rational_from_double(&b, v)) {
                jm_text_put(&T->log, "side %" PRId64 " %c ", j,
                            c > 0.0 ? 'u' : 'l');
                put_rational(&T->log, &b);
                jm_text_put(&T->log, " %" PRId64 " %c\n", i,
                            upper ? 'u' : 'l');
            }
        }
    }
    jm_rational_free(&acc);
    jm_rational_free(&a);
    jm_rational_free(&b);
    jm_rational_free(&t);
    jm_rational_free(&rhs);
    return ok;
}

static bool imply_sides(xtree *T)
{
    jaos_model *const lp = T->lp;
    bool any = false;
    for (int64_t j = 0; j < T->nc; j++)
        any = any || !isfinite(lp->col_lower[j]) || !isfinite(lp->col_upper[j]);
    if (!any)
        return true;
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return false;
    bool moved = true;
    for (int pass = 0; moved && pass < EXACT_MIP_IMPLIED; pass++) {
        moved = false;
        T->work += lp->num_nz + T->nc + T->nr;
        for (int64_t i = 0; i < T->nr; i++)
            if (!imply_from_row(T, i, true, &moved) ||
                !imply_from_row(T, i, false, &moved))
                return false;
    }
    return true;
}

static bool dual_sum(xtree *T, const double *y, double sign, int bits,
                     const jm_rational *cost, jm_rational *out,
                     jm_rational *reduced, bool *finite)
{
    const jaos_model *const lp = T->lp;
    jm_rational *w = calloc((size_t)(T->nr > 0 ? T->nr : 1), sizeof *w);
    jm_rational d = {0}, t = {0}, b = {0};
    bool ok = w != nullptr;
    T->work += lp->num_nz + T->nc + T->nr;
    *finite = true;
    jm_rational_set_zero(out);
    const int e = dual_step(T, y, bits);
    for (int64_t i = 0; ok && i < T->nr; i++) {
        const double v = dual_round(sign * y[i], e);
        if (!row_counts(T, i, v)) {
            jm_rational_set_zero(&w[i]);
            continue;
        }
        ok = jm_rational_from_double(&w[i], v) &&
             xmip_value(T, &b, v > 0.0 ? lp->row_lower[i] : lp->row_upper[i]) &&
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
        if (ok && reduced != nullptr)
            ok = jm_rational_copy(&reduced[j], &d);
        if (!ok || jm_rational_is_zero(&d))
            continue;
        const bool up = jm_rational_sign(&d) < 0;
        if (!side_known(T, j, up)) {
            *finite = false;
            break;
        }
        ok = side_value(T, &b, j, up) && jm_rational_mul(&t, &d, &b) &&
             jm_rational_add(out, out, &t);
    }
    jm_rational_free_array(w, w != nullptr ? T->nr : 0);
    jm_rational_free(&d);
    jm_rational_free(&t);
    jm_rational_free(&b);
    return ok;
}

static bool slope_at(xtree *T)
{
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    jm_rational g = {0}, t = {0}, half = {0};
    bool ok = xmip_value(T, &T->base, sigma * T->m->obj_offset);
    if (!T->quadratic)
        return ok;
    T->work += T->q.start[T->nc] + T->nc;
    jm_rational_set_i64(&half, 1);
    ok = ok && jm_rational_scale2(&half, -1);
    for (int64_t j = 0; ok && j < T->nc; j++) {
        const double x = T->lp->sol_col[j];
        const int e = x != 0.0 && isfinite(x) ? EXACT_MIP_POINT_BITS - ilogb(x) : 0;
        T->short_x[j] = isfinite(x) ? scalbn(floor(scalbn(x, e) + 0.5), -e) : 0.0;
        ok = jm_rational_from_double(&T->near_x[j], T->short_x[j]);
    }
    for (int64_t j = 0; ok && j < T->nc; j++) {
        jm_rational_set_zero(&g);
        for (int64_t p = T->q.start[j]; ok && p < T->q.start[j + 1]; p++)
            if (T->short_x[T->q.index[p]] != 0.0)
                ok = xmip_value(T, &t, T->q.value[p]) &&
                     jm_rational_mul(&t, &t, &T->near_x[T->q.index[p]]) &&
                     jm_rational_add(&g, &g, &t);
        ok = ok && jm_rational_add(&T->slope[j], &T->cost[j], &g) &&
             jm_rational_mul(&t, &g, &T->near_x[j]) && jm_rational_mul(&t, &t, &half) &&
             jm_rational_sub(&T->base, &T->base, &t);
    }
    jm_rational_free(&g);
    jm_rational_free(&t);
    jm_rational_free(&half);
    return ok;
}

static bool dual_bound(xtree *T, const double *y, double sign,
                       const jm_rational *cost, jm_rational *out,
                       jm_rational *reduced, bool *finite)
{
    return dual_sum(T, y, sign, 0, cost, out, reduced, finite);
}

static bool beats_nothing(const xtree *T, const jm_rational *bound, bool *closed)
{
    *closed = false;
    if (!T->have || T->feasibility)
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

static xnode split_blind(xtree *T, const char *why)
{
    for (int64_t j = 0; j < T->nc; j++) {
        const double lo = T->lp->col_lower[j], hi = T->lp->col_upper[j];
        if (!T->integer[j] || !(lo < hi) || !isfinite(lo) || !isfinite(hi) ||
            !(fabs(lo) < EXACT_MIP_LARGEST) || !(fabs(hi) < EXACT_MIP_LARGEST))
            continue;
        T->kind = CUT_COLUMN;
        T->who = j;
        T->at = lo + floor(0.5 * (hi - lo - 1.0));
        T->frac = 0.0;
        T->blind = true;
        return NODE_SPLIT;
    }
    return node_fail(T, why);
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
    T->kind = CUT_COLUMN;
    T->who = col;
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

static bool exact_value(const xtree *T, int64_t j, jm_rational *x)
{
    const char *s = nullptr;
    return jaos_exact_col_value(T->lp, j, &s) == JAOS_OK &&
           jm_rational_from_decimal(x, s);
}

static xnode split_semi(xtree *T, int64_t j)
{
    T->kind = CUT_SEMI;
    T->who = j;
    T->at = 0.0;
    T->frac = 0.0;
    return NODE_SPLIT;
}

static xnode split_set(xtree *T, int64_t k, int64_t first, int64_t last)
{
    const int64_t two = T->m->sos_type[k] == 2;
    T->kind = CUT_SET;
    T->who = k;
    T->at = (double)(first + (last - first) / 2);
    if (two && T->at < (double)(first + 1))
        T->at = (double)(first + 1);
    T->frac = 0.0;
    return NODE_SPLIT;
}

static xnode split_indicator(xtree *T, int64_t i)
{
    const int64_t j = T->m->row_ind_col[i];
    const double v = (double)T->m->row_ind_val[i];
    return split_at(T, j, T->lp->col_lower[j] < v ? v - 1.0 : v, v);
}

static bool row_holds(const xtree *T, int64_t i, bool *holds)
{
    const jaos_model *const m = T->m, *const lp = T->lp;
    jm_rational acc = {0}, a = {0}, x = {0}, t = {0};
    bool ok = true;
    int cmp = 0;
    *holds = true;
    for (int64_t k = lp->ar_start[i]; ok && k < lp->ar_start[i + 1]; k++)
        ok = xmip_value(T, &a, lp->ar_value[k]) &&
             exact_value(T, lp->ar_index[k], &x) && jm_rational_mul(&t, &a, &x) &&
             jm_rational_add(&acc, &acc, &t);
    if (ok && isfinite(m->row_lower[i])) {
        ok = xmip_value(T, &a, m->row_lower[i]) &&
             jm_rational_cmp_checked(&acc, &a, &cmp);
        *holds = cmp >= 0;
    }
    if (ok && *holds && isfinite(m->row_upper[i])) {
        ok = xmip_value(T, &a, m->row_upper[i]) &&
             jm_rational_cmp_checked(&acc, &a, &cmp);
        *holds = cmp <= 0;
    }
    jm_rational_free(&acc);
    jm_rational_free(&a);
    jm_rational_free(&x);
    jm_rational_free(&t);
    return ok;
}

static bool row_undecided(const xtree *T, int64_t i, double at)
{
    const jaos_model *const m = T->m;
    if (m->row_ind_col[i] < 0 || at != (double)m->row_ind_val[i])
        return false;
    const int64_t j = m->row_ind_col[i];
    return T->lp->col_lower[j] != T->lp->col_upper[j];
}

static xnode structure_exact(xtree *T)
{
    const jaos_model *const m = T->m;
    jm_rational x = {0}, l = {0};
    xnode res = NODE_CLOSED;
    for (int64_t j = 0; res == NODE_CLOSED && m->col_semi != nullptr && j < T->nc;
         j++) {
        if (!semi(m, j))
            continue;
        int cmp = 0;
        if (!exact_value(T, j, &x) || !xmip_value(T, &l, m->col_lower[j]) ||
            !jm_rational_cmp_checked(&x, &l, &cmp))
            res = node_fail(T, XMIP_NUMBER);
        else if (!jm_rational_is_zero(&x) && cmp < 0)
            res = split_semi(T, j);
    }
    for (int64_t k = 0; res == NODE_CLOSED && k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k];
        int64_t first = -1, last = -1;
        for (int64_t t = b; res == NODE_CLOSED && t < m->sos_start[k + 1]; t++) {
            if (!exact_value(T, m->sos_col[t], &x)) {
                res = node_fail(T, XMIP_NUMBER);
            } else if (!jm_rational_is_zero(&x)) {
                first = first < 0 ? t - b : first;
                last = t - b;
            }
        }
        if (res == NODE_CLOSED && first >= 0 && last - first >= m->sos_type[k])
            res = split_set(T, k, first, last);
    }
    for (int64_t i = 0; res == NODE_CLOSED && m->row_ind_col != nullptr &&
                        i < m->num_row; i++) {
        if (m->row_ind_col[i] < 0)
            continue;
        bool holds = true;
        if (!exact_value(T, m->row_ind_col[i], &x)) {
            res = node_fail(T, XMIP_NUMBER);
        } else if (row_undecided(T, i, jm_rational_to_double(&x))) {
            if (!row_holds(T, i, &holds))
                res = node_fail(T, XMIP_NUMBER);
            else if (!holds)
                res = split_indicator(T, i);
        }
    }
    jm_rational_free(&x);
    jm_rational_free(&l);
    return res;
}

static xnode structure_near(xtree *T)
{
    const jaos_model *const m = T->m, *const lp = T->lp;
    const double *const x = lp->sol_col;
    const double tol = EXACT_MIP_FRACTION;
    for (int64_t j = 0; m->col_semi != nullptr && j < T->nc; j++)
        if (semi(m, j) && x[j] > tol && x[j] < m->col_lower[j] - tol)
            return split_semi(T, j);
    for (int64_t k = 0; k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k];
        int64_t first = -1, last = -1;
        for (int64_t t = b; t < m->sos_start[k + 1]; t++)
            if (fabs(x[m->sos_col[t]]) > tol) {
                first = first < 0 ? t - b : first;
                last = t - b;
            }
        if (first >= 0 && last - first >= m->sos_type[k])
            return split_set(T, k, first, last);
    }
    for (int64_t i = 0; m->row_ind_col != nullptr && i < m->num_row; i++) {
        if (m->row_ind_col[i] < 0 ||
            !row_undecided(T, i, floor(x[m->row_ind_col[i]] + 0.5)))
            continue;
        double act = 0.0, size = 1.0;
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
            act += lp->ar_value[k] * x[lp->ar_index[k]];
            size += fabs(lp->ar_value[k] * x[lp->ar_index[k]]);
        }
        if (act < m->row_lower[i] - tol * size ||
            act > m->row_upper[i] + tol * size)
            return split_indicator(T, i);
    }
    return NODE_CLOSED;
}

static xnode node_exact(xtree *T)
{
    jaos_model *const lp = T->lp;
    T->exact_solves++;
    T->work += lp->num_nz + T->nc + T->nr;
    if (jm_exact_finish(lp) != JAOS_OK)
        return split_blind(T, "a node's exact solve could not run");
    if (lp->solve_status == JAOS_SOLVE_INFEASIBLE) {
        put_exact_leaf(T, "farkas", lp->exact_farkas, false);
        return NODE_CLOSED;
    }
    const char *s = nullptr;
    if (lp->solve_status != JAOS_SOLVE_OPTIMAL ||
        jaos_exact_objective(lp, &s) != JAOS_OK) {
        snprintf(T->text, sizeof T->text, "a node's exact solve: %s",
                 lp->err[0] != '\0' ? lp->err : "no reason given");
        return split_blind(T, T->text);
    }

    jm_rational v = {0};
    bool closed = false;
    xnode res = NODE_CLOSED;
    if (!jm_rational_from_decimal(&v, s)) {
        res = node_fail(T, XMIP_NUMBER);
        goto out;
    }
    if (T->m->sense == JAOS_MAXIMIZE)
        jm_rational_neg(&v);
    if (T->depth == 0 && !T->bounded && !T->feasibility) {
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
    const bool minus = T->m->sense == JAOS_MAXIMIZE;
    if (closed) {
        put_exact_leaf(T, "bound", lp->exact_dual, minus);
        goto out;
    }

    int64_t col = -1;
    double at = 0.0, away = 0.0, value = 0.0;
    jm_rational x = {0};
    for (int64_t j = 0; j < T->nc; j++) {
        if (!T->integer[j])
            continue;
        double f = 0.0;
        bool whole = false;
        if (!exact_value(T, j, &x) || !rational_floor(&x, &f, &whole)) {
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
    res = structure_exact(T);
    if (res != NODE_CLOSED)
        goto out;
    for (int64_t j = 0; j < T->nc; j++)
        T->point[j] = lp->sol_col[j];
    put_exact_leaf(T, "bound", lp->exact_dual, minus);
    if (T->keep) {
        T->where.n = 0;
        if (!T->feasibility)
            jm_text_put(&T->where, "objective %s\n", s);
        jm_text_put(&T->where, "point");
        if (!jm_exact_fill(lp))
            T->where.bad = true;
        put_pairs(T, &T->where, lp->exact_col, T->nc, false, false);
        jm_text_put(&T->where, "\n");
    }
    jm_rational_swap(&T->best, &v);
    T->have = true;
    T->found = T->feasibility;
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
    if (f->kind != CUT_COLUMN || f->blind)
        return;
    const bool up = f->second != f->up_first;
    const double step = up ? 1.0 - f->frac : f->frac;
    const double rise = fmax(obj - f->obj, 0.0);
    if (!(step > EXACT_MIP_FRACTION) || !isfinite(rise))
        return;
    T->pseudo[f->who].gain[up] += rise / step;
    T->pseudo[f->who].seen[up]++;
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

static bool quick_close(xtree *T, const double *y, double sigma, bool *closed)
{
    jm_rational b = {0};
    bool finite = false;
    bool ok = dual_sum(T, y, sigma, EXACT_MIP_DUAL_BITS,
                       T->quadratic ? T->slope : T->cost, &b, nullptr, &finite);
    if (ok && finite)
        ok = jm_rational_add(&b, &b, &T->base) && beats_nothing(T, &b, closed);
    if (ok && *closed)
        put_leaf(T, "bound", y, sigma, EXACT_MIP_DUAL_BITS);
    jm_rational_free(&b);
    return ok;
}

static bool fix_by_cost(xtree *T, const jm_rational *bound,
                        const jm_rational *reduced)
{
    const jaos_model *const lp = T->lp;
    jm_rational gap = {0}, q = {0}, d = {0};
    bool ok = jm_rational_sub(&gap, &T->best, bound) &&
              (!T->has_grain || jm_rational_sub(&gap, &gap, &T->grain));
    for (int64_t j = 0; ok && j < T->nc; j++) {
        const double lo = lp->col_lower[j], hi = lp->col_upper[j];
        const bool up = jm_rational_sign(&reduced[j]) < 0;
        if (!T->integer[j] || lo == hi || jm_rational_is_zero(&reduced[j]) ||
            !isfinite(up ? hi : lo))
            continue;
        double most = 0.0;
        bool whole = false;
        ok = jm_rational_copy(&d, &reduced[j]);
        if (up)
            jm_rational_neg(&d);
        ok = ok && jm_rational_div(&q, &gap, &d) &&
             rational_floor(&q, &most, &whole);
        if (!ok)
            break;
        if (whole && !T->has_grain)
            most -= 1.0;
        if (!(most >= 0.0) || !(most < hi - lo) ||
            !(most + fabs(up ? hi : lo) < EXACT_MIP_LARGEST))
            continue;
        ok = JM_GROW(T->tight, T->tight_cap, T->ntight + 1);
        if (ok)
            T->tight[T->ntight++] = (xbox){ .col = j, .lo = up ? hi - most : lo,
                                            .hi = up ? hi : lo + most };
    }
    if (ok && T->keep && T->ntight > 0) {
        T->fix.n = 0;
        jm_text_put(&T->fix, "fix");
        put_weights(T, &T->fix, lp->sol_dual,
                    T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0, 0);
        put_point(T, &T->fix);
        jm_text_put(&T->fix, " =");
        for (int64_t k = 0; k < T->ntight; k++)
            jm_text_put(&T->fix, " %" PRId64 ":%.0f:%.0f", T->tight[k].col,
                        T->tight[k].lo, T->tight[k].hi);
        jm_text_put(&T->fix, "\n");
    }
    jm_rational_free(&gap);
    jm_rational_free(&q);
    jm_rational_free(&d);
    return ok;
}

static bool costs_set(xtree *T, bool feasibility)
{
    bool ok = true;
    for (int64_t j = 0; ok && j < T->nc; j++)
        ok = T->m->col_cost[j] == 0.0 ||
             jaos_set_col_cost(T->lp, j, feasibility ? 0.0 : T->m->col_cost[j]) ==
                 JAOS_OK;
    T->feasibility = feasibility;
    T->feas_depth = T->depth;
    return ok;
}

static bool ray_meets_row(const xtree *T, int64_t i, bool *meets)
{
    const jaos_model *const m = T->m, *const lp = T->lp;
    jm_rational acc = {0}, a = {0}, d = {0}, t = {0};
    bool ok = true;
    for (int64_t k = lp->ar_start[i]; ok && k < lp->ar_start[i + 1]; k++)
        ok = xmip_value(T, &a, lp->ar_value[k]) &&
             jm_rational_from_decimal(&d, lp->exact_uray[lp->ar_index[k]]) &&
             jm_rational_mul(&t, &a, &d) && jm_rational_add(&acc, &acc, &t);
    const int32_t sg = jm_rational_sign(&acc);
    *meets = sg > 0 ? isfinite(m->row_upper[i]) : sg < 0 && isfinite(m->row_lower[i]);
    jm_rational_free(&acc);
    jm_rational_free(&a);
    jm_rational_free(&d);
    jm_rational_free(&t);
    return ok;
}

static bool ray_moves(const xtree *T, int64_t j)
{
    return strcmp(T->lp->exact_uray[j], "0") != 0;
}

static xnode ray_splits(xtree *T)
{
    const jaos_model *const m = T->m, *const lp = T->lp;
    for (int64_t j = 0; m->col_semi != nullptr && j < T->nc; j++)
        if (semi(m, j) && lp->col_lower[j] == 0.0 && ray_moves(T, j))
            return split_semi(T, j);
    for (int64_t k = 0; k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k];
        int64_t first = -1, last = -1;
        bool moves = false;
        for (int64_t t = b; t < m->sos_start[k + 1]; t++) {
            const int64_t j = m->sos_col[t];
            if (lp->col_lower[j] == 0.0 && lp->col_upper[j] == 0.0)
                continue;
            moves = moves || ray_moves(T, j);
            first = first < 0 ? t - b : first;
            last = t - b;
        }
        if (moves && last - first >= m->sos_type[k])
            return split_set(T, k, first, last);
    }
    for (int64_t i = 0; m->row_ind_col != nullptr && i < m->num_row; i++) {
        bool meets = false;
        if (m->row_ind_col[i] < 0 || ray_moves(T, m->row_ind_col[i]) ||
            !row_undecided(T, i, (double)m->row_ind_val[i]))
            continue;
        if (!ray_meets_row(T, i, &meets))
            return node_fail(T, XMIP_NUMBER);
        if (meets)
            return split_indicator(T, i);
    }
    return NODE_CLOSED;
}

static xnode node_unbounded(xtree *T)
{
    if (T->quadratic)
        return node_fail(T, "a node's quadratic program is unbounded");
    if (T->feasibility || jm_exact_finish(T->lp) != JAOS_OK ||
        T->lp->solve_status != JAOS_SOLVE_UNBOUNDED)
        return node_fail(T, "a node's unbounded direction has no exact proof");
    const xnode res = ray_splits(T);
    if (res != NODE_CLOSED)
        return res;
    if (T->keep) {
        T->ray.n = 0;
        jm_text_put(&T->ray, "ray");
        put_pairs(T, &T->ray, T->lp->exact_uray, T->nc, false, false);
        jm_text_put(&T->ray, "\n");
    }
    return costs_set(T, true) ? NODE_CLOSED : node_fail(T, "out of memory");
}

static xnode node_process(xtree *T)
{
    jaos_model *const lp = T->lp;
    T->ntight = 0;
    T->blind = false;
    if (limits_gone(T))
        return NODE_STOPPED;
    T->nodes++;
    for (int64_t j = 0; j < T->nc; j++)
        if (lp->col_lower[j] > lp->col_upper[j]) {
            put_leaf(T, "empty", nullptr, 1.0, 0);
            return NODE_CLOSED;
        }
    if (node_solve(T) != JAOS_OK)
        return node_fail(T, "a node's linear program could not be solved");
    if (lp->solve_status == JAOS_SOLVE_NUMERICAL_ERROR) {
        jaos_clear_basis(lp);
        if (node_solve(T) != JAOS_OK)
            return node_fail(T, "a node's linear program could not be solved");
    }
    if (lp->solve_status == JAOS_SOLVE_UNBOUNDED) {
        T->obj = T->depth > 0 ? T->path[T->depth - 1].obj : -INFINITY;
        const xnode r = node_unbounded(T);
        if (r != NODE_CLOSED) {
            T->blind = true;
            return r;
        }
        if (node_solve(T) != JAOS_OK)
            return node_fail(T, "a node's linear program could not be solved");
    }
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    const jm_rational *const cost = T->feasibility ? T->zero
                                    : T->quadratic ? T->slope : T->cost;
    jm_rational b = {0};
    jm_rational *reduced = nullptr;
    bool finite = false, closed = false;
    xnode res = NODE_FAILED;

    switch (lp->solve_status) {
    case JAOS_SOLVE_INFEASIBLE:
        if (lp->farkas_ok && lp->sol_farkas != nullptr)
            for (int turn = 0; turn < 4 && !closed; turn++) {
                if (!dual_sum(T, lp->sol_farkas, turn % 2 == 0 ? 1.0 : -1.0,
                              turn < 2 ? EXACT_MIP_DUAL_BITS : 0, T->zero, &b,
                              nullptr, &finite)) {
                    res = node_fail(T, XMIP_NUMBER);
                    goto out;
                }
                closed = finite && jm_rational_sign(&b) > 0;
                if (closed)
                    put_leaf(T, "farkas", lp->sol_farkas,
                             turn % 2 == 0 ? 1.0 : -1.0,
                             turn < 2 ? EXACT_MIP_DUAL_BITS : 0);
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
        res = split_blind(T, "a node's linear program ended without an answer");
        goto out;
    }

    const double best = T->have ? jm_rational_to_double(&T->best) : INFINITY;
    const double here = sigma * lp->objective;
    T->obj = here;
    pseudo_learn(T, here);
    const double grain = T->has_grain ? jm_rational_to_double(&T->grain) : 0.0;
    const double slack = EXACT_MIP_NEAR * (1.0 + fabs(best));
    const bool near = T->have && !T->feasibility && here >= best - grain - slack;
    const bool root = T->depth == 0 && !T->bounded && !T->feasibility;
    if (near || root) {
        if (!slope_at(T)) {
            res = node_fail(T, XMIP_NUMBER);
            goto out;
        }
        if (root && T->have)
            reduced = calloc((size_t)(T->nc > 0 ? T->nc : 1), sizeof *reduced);
        if (!root && !quick_close(T, lp->sol_dual, sigma, &closed)) {
            res = node_fail(T, XMIP_NUMBER);
            goto out;
        }
        if (closed) {
            T->by_bound++;
            res = NODE_CLOSED;
            goto out;
        }
        if (!dual_bound(T, lp->sol_dual, sigma, cost, &b, reduced,
                        &finite)) {
            res = node_fail(T, XMIP_NUMBER);
            goto out;
        }
        if (finite) {
            bool ok = jm_rational_add(&b, &b, &T->base);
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
                put_leaf(T, "bound", lp->sol_dual, sigma, 0);
                res = NODE_CLOSED;
                goto out;
            }
            if (reduced != nullptr && !fix_by_cost(T, &b, reduced)) {
                res = node_fail(T, XMIP_NUMBER);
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
                   : structure_near(T);
    if (res == NODE_CLOSED)
        res = node_exact(T);
out:
    jm_rational_free(&b);
    jm_rational_free_array(reduced, reduced != nullptr ? T->nc : 0);
    return res;
}

static bool child_set(xtree *T, const xframe *f, bool up)
{
    if (!undo_to(T, f->mark))
        return false;
    const jaos_model *const m = T->m;
    const double lo = T->lp->col_lower[f->kind == CUT_SET ? 0 : f->who];
    const double hi = T->lp->col_upper[f->kind == CUT_SET ? 0 : f->who];
    if (f->kind == CUT_COLUMN)
        return col_set(T, f->who, up ? f->at + 1.0 : lo, up ? hi : f->at);
    if (f->kind == CUT_SEMI) {
        const double from = m->col_integer[f->who] ? ceil(m->col_lower[f->who])
                                                   : m->col_lower[f->who];
        return up ? col_set(T, f->who, fmax(from, lo), hi)
                  : col_zero(T, f->who);
    }
    const int64_t b = m->sos_start[f->who], at = (int64_t)f->at;
    const int64_t keep = at + (m->sos_type[f->who] == 1 ? 1 : 0);
    for (int64_t t = b; t < m->sos_start[f->who + 1]; t++)
        if ((up ? t - b < keep : t - b > at) && !col_zero(T, m->sos_col[t]))
            return false;
    return true;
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
    f->kind = T->kind;
    f->who = T->who;
    f->at = T->at;
    f->frac = T->frac;
    f->blind = T->blind;
    f->obj = T->blind ? (T->depth > 1 ? f[-1].obj : -INFINITY) : T->obj;
    f->up_first = T->frac > 0.5;
    f->second = false;
    const double *const y = !T->blind ? T->lp->sol_dual
                            : T->depth > 1 ? f[-1].y : nullptr;
    if (T->nr > 0 && y != nullptr)
        memcpy(f->y, y, (size_t)T->nr * sizeof *f->y);
    else if (T->nr > 0)
        memset(f->y, 0, (size_t)T->nr * sizeof *f->y);
    for (int64_t k = 0; k < T->ntight; k++)
        if (!col_set(T, T->tight[k].col, T->tight[k].lo, T->tight[k].hi))
            return nullptr;
    f->mark = T->nundo;
    if (T->logging) {
        if (T->ntight > 0)
            jm_text_put(&T->log, "%s", T->fix.s);
        jm_text_put(&T->log, "split %c %" PRId64 " %" PRId64 " %c\n",
                    f->kind == CUT_COLUMN ? 'c' : f->kind == CUT_SEMI ? 'z' : 's',
                    f->who, (int64_t)f->at, f->up_first ? 'u' : 'd');
    }
    return f;
}

static bool open_bound(xtree *T, const double *y, jm_rational *least,
                       bool *known)
{
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    jm_rational b = {0}, off = {0};
    bool finite = false;
    bool ok = dual_bound(T, y, sigma, T->cost, &b, nullptr, &finite) &&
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
    if (T->depth == 0 || !T->bounded || T->quadratic)
        return;
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    jm_rational least = {0}, off = {0};
    bool finite = false;
    bool known = dual_bound(T, T->path[T->depth - 1].y, sigma, T->cost, &least,
                            nullptr, &finite) && finite &&
                 xmip_value(T, &off, sigma * T->m->obj_offset) &&
                 jm_rational_add(&least, &least, &off);
    while (known && T->depth > 0) {
        const xframe *const f = &T->path[T->depth - 1];
        if (!f->second)
            known = child_set(T, f, !f->up_first) &&
                    open_bound(T, f->y, &least, &known);
        known = known && undo_to(T, f->mark);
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
    T->logging = T->keep;
    for (;;) {
        const xnode n = node_process(T);
        if (n == NODE_STOPPED || n == NODE_FAILED)
            return n;
        if (T->found)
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
            if (!undo_to(T, f->mark))
                return node_fail(T, "out of memory");
        }
        if (T->feasibility && T->depth <= T->feas_depth && !costs_set(T, false))
            return node_fail(T, "out of memory");
        if (T->depth == 0)
            return NODE_CLOSED;
        xframe *const f = &T->path[T->depth - 1];
        f->second = true;
        if (!child_set(T, f, !f->up_first))
            return node_fail(T, "out of memory");
    }
}

static bool matrix_read(xtree *T, bool first)
{
    const jaos_model *const lp = T->lp;
    if (!first)
        jm_rational_free_array(T->a, T->na);
    T->a = nullptr;
    T->na = lp->num_nz;
    T->nr = lp->num_row;
    T->a = calloc((size_t)(T->na > 0 ? T->na : 1), sizeof *T->a);
    if (T->a == nullptr)
        return false;
    for (int64_t k = 0; k < T->na; k++)
        if (!xmip_value(T, &T->a[k], lp->a_value[k]))
            return false;
    return true;
}

static bool rational_part(const jm_rational *v, jm_rational *f)
{
    double at = 0.0;
    bool whole = false;
    jm_rational r = {0};
    const bool ok = rational_floor(v, &at, &whole) &&
                    fabs(at) < EXACT_MIP_LARGEST &&
                    jm_rational_from_double(&r, at) && jm_rational_sub(f, v, &r);
    jm_rational_free(&r);
    return ok;
}

typedef struct {
    jm_rational *w, *g, *pi;
    jm_rational f0, g0, rhs, t, u, b;
    bool *high;
    double *row, *p;
    uint64_t *mark;
    int scale;
    int64_t part;
    bool whole;
} xround;

static bool mir_weight(xround *c, jm_rational *out, const jm_rational *g,
                       bool high, bool whole)
{
    if (!jm_rational_copy(&c->t, g))
        return false;
    if (high)
        jm_rational_neg(&c->t);
    if (!whole) {
        if (jm_rational_sign(&c->t) >= 0)
            return jm_rational_mul(out, &c->t, &c->g0);
        jm_rational_neg(&c->t);
        return jm_rational_mul(out, &c->t, &c->f0);
    }
    int cmp = 0;
    if (!rational_part(&c->t, &c->u) ||
        !jm_rational_cmp_checked(&c->u, &c->f0, &cmp))
        return false;
    if (cmp <= 0)
        return jm_rational_mul(out, &c->u, &c->g0);
    jm_rational_set_i64(&c->t, 1);
    return jm_rational_sub(&c->t, &c->t, &c->u) &&
           jm_rational_mul(out, &c->t, &c->f0);
}

static bool term_side(const xtree *T, int64_t v, bool high, jm_rational *b,
                      bool *known)
{
    if (v < T->nc) {
        *known = side_known(T, v, high);
        return !*known || side_value(T, b, v, high);
    }
    const double d = high ? T->lp->row_upper[v - T->nc]
                          : T->lp->row_lower[v - T->nc];
    *known = isfinite(d);
    return !*known || xmip_value(T, b, d);
}

static bool nearer_high(const xtree *T, int64_t v)
{
    const jaos_model *const lp = T->lp;
    const bool row = v >= T->nc;
    const int64_t i = v - T->nc;
    const double lo = row ? lp->row_lower[i] : lp->col_lower[v];
    const double hi = row ? lp->row_upper[i] : lp->col_upper[v];
    const double at = row ? lp->sol_row[i] : lp->sol_col[v];
    if (!isfinite(lo) || !isfinite(hi))
        return !isfinite(lo);
    return hi - at < at - lo;
}

static bool term_whole(const xtree *T, int64_t v)
{
    if (v < T->nc)
        return T->integer[v];
    return v - T->nc < T->m->num_row && T->whole_row[v - T->nc];
}

static bool mir_aggregate(xtree *T, xround *c, bool *fit)
{
    const jaos_model *const lp = T->lp;
    *fit = true;
    jm_rational_set_zero(&c->rhs);
    for (int64_t v = 0; v < T->nc + T->nr; v++) {
        jm_rational *const g = &c->g[v];
        if (v < T->nc) {
            jm_rational_set_zero(g);
            for (int64_t k = lp->a_start[v]; k < lp->a_start[v + 1]; k++) {
                const jm_rational *const wi = &c->w[lp->a_index[k]];
                if (!jm_rational_is_zero(wi) &&
                    (!jm_rational_mul(&c->t, &T->a[k], wi) ||
                     !jm_rational_add(g, g, &c->t)))
                    return false;
            }
        } else {
            if (!jm_rational_copy(g, &c->w[v - T->nc]))
                return false;
            jm_rational_neg(g);
        }
        if (jm_rational_is_zero(g))
            continue;
        bool known = false;
        c->high[v] = nearer_high(T, v);
        if (!term_side(T, v, c->high[v], &c->b, &known))
            return false;
        if (!known) {
            *fit = false;
            return true;
        }
        if (!jm_rational_mul(&c->t, g, &c->b) ||
            !jm_rational_sub(&c->rhs, &c->rhs, &c->t))
            return false;
    }
    return true;
}

static bool mir_combine(xtree *T, xround *c)
{
    const jaos_model *const lp = T->lp;
    jm_rational weight = {0};
    bool known = false;
    bool ok = jm_rational_mul(&c->rhs, &c->f0, &c->g0);
    for (int64_t j = 0; j < T->nc; j++)
        jm_rational_set_zero(&c->pi[j]);
    for (int64_t v = 0; ok && v < T->nc + T->nr; v++) {
        if (v >= T->nc)
            jm_rational_set_zero(&c->w[v - T->nc]);
        if (jm_rational_is_zero(&c->g[v]))
            continue;
        ok = mir_weight(c, &weight, &c->g[v], c->high[v], term_whole(T, v)) &&
             term_side(T, v, c->high[v], &c->b, &known);
        if (!ok || jm_rational_is_zero(&weight))
            continue;
        if (c->high[v])
            jm_rational_neg(&weight);
        ok = jm_rational_mul(&c->t, &weight, &c->b) &&
             jm_rational_add(&c->rhs, &c->rhs, &c->t) &&
             jm_rational_copy(v < T->nc ? &c->pi[v] : &c->w[v - T->nc], &weight);
    }
    for (int64_t j = 0; ok && j < T->nc; j++)
        for (int64_t k = lp->a_start[j]; ok && k < lp->a_start[j + 1]; k++) {
            const jm_rational *const wi = &c->w[lp->a_index[k]];
            if (!jm_rational_is_zero(wi))
                ok = jm_rational_mul(&c->t, &T->a[k], wi) &&
                     jm_rational_add(&c->pi[j], &c->pi[j], &c->t);
        }
    jm_rational_free(&weight);
    return ok;
}

static bool pay_for(xtree *T, xround *c, int64_t j, bool *fit)
{
    jm_rational_set_zero(&c->b);
    if ((c->p[j] != 0.0 && !xmip_value(T, &c->b, c->p[j])) ||
        !jm_rational_sub(&c->t, &c->pi[j], &c->b))
        return false;
    *fit = true;
    if (jm_rational_is_zero(&c->t))
        return true;
    const bool up = jm_rational_sign(&c->t) > 0;
    if (!side_known(T, j, up)) {
        *fit = false;
        return true;
    }
    return side_value(T, &c->b, j, up) && jm_rational_mul(&c->u, &c->t, &c->b) &&
           jm_rational_sub(&c->rhs, &c->rhs, &c->u);
}

static bool read_below(const xtree *T, xround *c, double *rhs)
{
    int cmp = 1;
    *rhs = jm_rational_to_double(&c->rhs);
    for (int turn = 0; turn < 3 && isfinite(*rhs); turn++) {
        if (!xmip_value(T, &c->u, *rhs) ||
            !jm_rational_cmp_checked(&c->u, &c->rhs, &cmp))
            return false;
        if (cmp <= 0)
            return true;
        *rhs = nextafter(*rhs, -INFINITY);
    }
    return false;
}

static bool mir_round(xtree *T, xround *c, double *rhs, double *depth, bool *fit)
{
    double most = 0.0, act = 0.0, norm = 0.0;
    bool whole = true;
    *fit = false;
    for (int64_t j = 0; j < T->nc; j++)
        most = fmax(most, fabs(jm_rational_to_double(&c->pi[j])));
    if (!(most > 0.0) || !isfinite(most))
        return true;
    const int e = EXACT_MIP_CUT_BITS - ilogb(most);
    if (!jm_rational_scale2(&c->rhs, e))
        return false;
    for (int64_t j = 0; j < T->nc; j++) {
        c->p[j] = 0.0;
        if (jm_rational_is_zero(&c->pi[j]))
            continue;
        if (!jm_rational_scale2(&c->pi[j], e))
            return false;
        const double v = jm_rational_to_double(&c->pi[j]);
        bool paid = false;
        c->p[j] = floor(v + 0.5);
        if (!pay_for(T, c, j, &paid))
            return false;
        if (!paid) {
            c->p[j] += jm_rational_sign(&c->t) > 0 ? 1.0 : -1.0;
            if (!pay_for(T, c, j, &paid))
                return false;
        }
        if (!paid)
            return true;
        whole = whole && (c->p[j] == 0.0 || T->integer[j]);
        act += c->p[j] * T->lp->sol_col[j];
        norm += c->p[j] * c->p[j];
    }
    double at = 0.0;
    bool exact = false;
    if (!(norm > 0.0) || (!whole && !jm_rational_scale2(&c->rhs, EXACT_MIP_CUT_BITS)) ||
        !rational_floor(&c->rhs, &at, &exact) || !(fabs(at) < EXACT_MIP_LARGEST))
        return true;
    *rhs = whole ? (exact ? at : at + 1.0) : scalbn(at, -EXACT_MIP_CUT_BITS);
    *depth = (*rhs - act) / sqrt(norm);
    *fit = *depth > EXACT_MIP_CUT_DEPTH;
    const int64_t part = T->m->cfg.exact_decimal ? 10000 : 8192;
    c->scale = e;
    c->part = part;
    c->whole = whole;
    for (int64_t j = 0; j < T->nc; j++)
        c->p[j] /= (double)part;
    jm_rational_set_i64(&c->b, part);
    return jm_rational_from_double(&c->rhs, *rhs) &&
           jm_rational_div(&c->rhs, &c->rhs, &c->b) && read_below(T, c, rhs);
}

static bool mir_cut(xtree *T, xround *c, double *rhs, double *depth, bool *fit)
{
    T->work += T->lp->num_nz + T->nc + T->nr;
    if (!mir_aggregate(T, c, fit))
        return false;
    if (!*fit)
        return true;
    *fit = false;
    if (!rational_part(&c->rhs, &c->f0))
        return true;
    const double f = jm_rational_to_double(&c->f0);
    if (f < EXACT_MIP_CUT_AWAY || f > 1.0 - EXACT_MIP_CUT_AWAY)
        return true;
    jm_rational_set_i64(&c->g0, 1);
    return jm_rational_sub(&c->g0, &c->g0, &c->f0) && mir_combine(T, c) &&
           mir_round(T, c, rhs, depth, fit);
}

static double side_near(const xtree *T, int64_t v, bool high)
{
    const jaos_model *const lp = T->lp;
    if (v >= T->nc)
        return high ? lp->row_upper[v - T->nc] : lp->row_lower[v - T->nc];
    const double own = high ? lp->col_upper[v] : lp->col_lower[v];
    return isfinite(own) ? own : high ? T->implied_hi[v] : T->implied_lo[v];
}

static double cut_guess(const xtree *T, const double *w, double *g, double *pi)
{
    const jaos_model *const lp = T->lp;
    double beta = 0.0;
    for (int64_t v = 0; v < T->nc + T->nr; v++) {
        g[v] = v < T->nc ? 0.0 : -w[v - T->nc];
        for (int64_t k = v < T->nc ? lp->a_start[v] : 0;
             v < T->nc && k < lp->a_start[v + 1]; k++)
            g[v] += lp->a_value[k] * w[lp->a_index[k]];
        const double b = g[v] != 0.0 ? side_near(T, v, nearer_high(T, v)) : 0.0;
        if (!isfinite(b))
            return -1.0;
        beta -= g[v] * b;
    }
    const double f0 = beta - floor(beta), g0 = 1.0 - f0;
    if (!(fmin(f0, g0) >= EXACT_MIP_CUT_AWAY))
        return -1.0;
    double rhs = f0 * g0, act = 0.0, norm = 0.0;
    memset(pi, 0, (size_t)T->nc * sizeof *pi);
    for (int64_t v = 0; v < T->nc + T->nr; v++) {
        if (g[v] == 0.0)
            continue;
        const bool high = nearer_high(T, v);
        const double t = high ? -g[v] : g[v], f = t - floor(t);
        double q = !term_whole(T, v) ? (t >= 0.0 ? t * g0 : -t * f0)
                                     : (f <= f0 ? f * g0 : (1.0 - f) * f0);
        q = high ? -q : q;
        rhs += q * side_near(T, v, high);
        g[v] = q;
        if (v < T->nc)
            pi[v] = q;
    }
    for (int64_t j = 0; j < T->nc; j++) {
        for (int64_t k = lp->a_start[j]; k < lp->a_start[j + 1]; k++)
            pi[j] += lp->a_value[k] * g[T->nc + lp->a_index[k]];
        act += pi[j] * lp->sol_col[j];
        norm += pi[j] * pi[j];
    }
    return norm > 0.0 ? (rhs - act) / sqrt(norm) : -1.0;
}

typedef struct {
    double depth, rhs;
    int64_t from, to;
} xcutrow;

static int deeper(const void *a, const void *b)
{
    const xcutrow *p = a, *q = b;
    if (p->depth != q->depth)
        return p->depth > q->depth ? -1 : 1;
    return (p->from > q->from) - (p->from < q->from);
}

static bool round_make(xtree *T, xround *c)
{
    const size_t nc = (size_t)(T->nc > 0 ? T->nc : 1);
    const size_t nr = (size_t)(T->nr > 0 ? T->nr : 1);
    c->w = calloc(nr, sizeof *c->w);
    c->g = calloc(nc + nr, sizeof *c->g);
    c->pi = calloc(nc, sizeof *c->pi);
    c->high = calloc(nc + nr, sizeof *c->high);
    c->row = calloc(nc + nr, sizeof *c->row);
    c->p = calloc(nc, sizeof *c->p);
    c->mark = calloc((nc + nr + 63) / 64 + 1, sizeof *c->mark);
    return c->w && c->g && c->pi && c->high && c->row && c->p && c->mark;
}

static void round_free(const xtree *T, xround *c)
{
    const int64_t nc = T->nc > 0 ? T->nc : 1, nr = T->nr > 0 ? T->nr : 1;
    jm_rational_free_array(c->w, c->w != nullptr ? nr : 0);
    jm_rational_free_array(c->g, c->g != nullptr ? nc + nr : 0);
    jm_rational_free_array(c->pi, c->pi != nullptr ? nc : 0);
    jm_rational *const one[] = {&c->f0, &c->g0, &c->rhs, &c->t, &c->u, &c->b};
    for (size_t k = 0; k < sizeof one / sizeof *one; k++)
        jm_rational_free(one[k]);
    free(c->high);
    free(c->row);
    free(c->p);
    free(c->mark);
}

static bool tableau_weights(const xtree *T, xround *c, double *w)
{
    double most = 0.0;
    for (int64_t i = 0; i < T->nr; i++)
        most = fmax(most, fabs(c->row[T->nc + i]));
    const bool ok = most > 0.0 && isfinite(most);
    const int e = ok ? EXACT_MIP_CUT_WEIGHT - ilogb(most) : 0;
    for (int64_t i = 0; ok && i < T->nr; i++)
        w[i] = scalbn(floor(scalbn(-c->row[T->nc + i], e) + 0.5), -e);
    memset(c->row, 0, (size_t)(T->nc + T->nr) * sizeof *c->row);
    memset(c->mark, 0, (size_t)((T->nc + T->nr + 63) / 64) * sizeof *c->mark);
    return ok;
}

static bool cuts_guess(xtree *T, xround *c, xcutrow **pick, double **weights,
                       int64_t *n)
{
    jaos_model *const lp = T->lp;
    jm_tableau *tb = nullptr;
    int64_t cap_p = 0, cap_w = 0;
    bool ok = true;
    *n = 0;
    if (jm_tableau_build(lp, &tb) != JAOS_OK)
        return true;
    double *const g = jm_alloc_array(T->nc + T->nr + 1, sizeof *g);
    double *const pi = jm_alloc_array(T->nc + 1, sizeof *pi);
    ok = g != nullptr && pi != nullptr;
    for (int64_t j = 0; ok && j < T->nc; j++) {
        const double f = lp->sol_col[j] - floor(lp->sol_col[j]);
        if (!T->integer[j] || !(fmin(f, 1.0 - f) >= EXACT_MIP_CUT_AWAY))
            continue;
        const int64_t p = jm_tableau_position(tb, j);
        if (p < 0)
            continue;
        ok = JM_GROW(*pick, cap_p, *n + 1) &&
             JM_GROW(*weights, cap_w, (*n + 1) * (T->nr + 1)) &&
             jm_tableau_row(tb, p, c->row, c->mark) == JAOS_OK;
        if (!ok)
            break;
        double *const w = *weights + *n * T->nr;
        if (!tableau_weights(T, c, w))
            continue;
        const double depth = cut_guess(T, w, g, pi);
        T->work += lp->num_nz + T->nc + T->nr;
        if (depth > EXACT_MIP_CUT_DEPTH) {
            (*pick)[*n] = (xcutrow){ .depth = depth, .from = *n };
            (*n)++;
        }
    }
    T->work += jm_tableau_work(tb);
    jm_tableau_free(tb);
    free(g);
    free(pi);
    if (*n > 0)
        qsort(*pick, (size_t)*n, sizeof **pick, deeper);
    return ok;
}

static void put_cut(xtree *T, xround *c, const double *w, double rhs)
{
    jm_text *const t = &T->log;
    jm_rational_set_i64(&c->b, c->part);
    if (!jm_rational_scale2(&c->b, -c->scale))
        t->bad = true;
    jm_text_put(t, "cut ");
    put_rational(t, &c->b);
    jm_text_put(t, " ");
    put_value(T, t, rhs);
    jm_text_put(t, " %" PRId64, c->whole ? c->part : 0);
    for (int64_t j = 0; j < T->nc; j++)
        if (c->p[j] != 0.0) {
            jm_text_put(t, " %" PRId64 ":", j);
            put_value(T, t, c->p[j]);
        }
    jm_text_put(t, " =");
    for (int64_t v = 0; v < T->nc + T->nr; v++)
        if (c->high[v] && !jm_rational_is_zero(&c->g[v]))
            jm_text_put(t, " %c%" PRId64, v < T->nc ? 'c' : 'r',
                        v < T->nc ? v : v - T->nc);
    jm_text_put(t, " =");
    int low = INT_MAX;
    for (int64_t i = 0; i < T->nr; i++)
        if (w[i] != 0.0 && lowest_bit(w[i]) < low)
            low = lowest_bit(w[i]);
    jm_text_put(t, " %d", low < INT_MAX ? -low : 0);
    for (int64_t i = 0; i < T->nr; i++)
        if (w[i] != 0.0)
            jm_text_put(t, " %" PRId64 ":%.0f", i, scalbn(w[i], -low));
    jm_text_put(t, "\n");
}

static bool cut_round(xtree *T, int64_t *added)
{
    jaos_model *const lp = T->lp;
    xround c = {0};
    xcutrow *pick = nullptr;
    double *weights = nullptr, *value = nullptr, *lo = nullptr, *up = nullptr;
    int64_t *index = nullptr, *start = nullptr;
    int64_t n = 0, ncut = 0, nz = 0, cap_i = 0, cap_v = 0;
    *added = 0;
    start = jm_calloc_array(EXACT_MIP_CUTS + 1, sizeof *start);
    lo = jm_alloc_array(EXACT_MIP_CUTS, sizeof *lo);
    up = jm_alloc_array(EXACT_MIP_CUTS, sizeof *up);
    bool ok = start != nullptr && lo != nullptr && up != nullptr &&
              round_make(T, &c) && cuts_guess(T, &c, &pick, &weights, &n);
    for (int64_t k = 0; ok && k < n && ncut < EXACT_MIP_CUTS; k++) {
        const double *const w = weights + pick[k].from * T->nr;
        double rhs = 0.0, depth = 0.0;
        bool fit = true;
        for (int64_t i = 0; fit && i < T->nr; i++)
            fit = jm_rational_from_double(&c.w[i], w[i]);
        if (!fit || !mir_cut(T, &c, &rhs, &depth, &fit) || !fit)
            continue;
        ok = JM_GROW(index, cap_i, nz + T->nc) && JM_GROW(value, cap_v, nz + T->nc);
        for (int64_t q = 0; ok && q < T->nc; q++)
            if (c.p[q] != 0.0) {
                index[nz] = q;
                value[nz++] = c.p[q];
            }
        if (T->keep)
            put_cut(T, &c, w, rhs);
        lo[ncut] = rhs;
        up[ncut] = INFINITY;
        start[++ncut] = nz;
    }
    if (ok && ncut > 0) {
        ok = jaos_add_rows(lp, ncut, lo, up, nz, start, index, value) == JAOS_OK;
        *added = ok ? ncut : 0;
    }
    round_free(T, &c);
    free(pick);
    free(weights);
    free(index);
    free(value);
    free(start);
    free(lo);
    free(up);
    return ok;
}

static bool cuts_drop(xtree *T, bool all)
{
    jaos_model *const lp = T->lp;
    const int64_t own = T->m->num_row;
    if (lp->num_row == own)
        return true;
    int64_t *gone = jm_alloc_array(lp->num_row - own, sizeof *gone);
    if (gone == nullptr)
        return false;
    int64_t n = 0, left = 0;
    free(T->cut_id);
    T->cut_id = jm_alloc_array(lp->num_row - own, sizeof *T->cut_id);
    if (T->cut_id == nullptr) {
        free(gone);
        return false;
    }
    for (int64_t i = own; i < lp->num_row; i++) {
        if (all || lp->sol_row_status[i] == JAOS_BASIS_BASIC)
            gone[n++] = i;
        else
            T->cut_id[left++] = i;
    }
    const bool ok = n == 0 || jaos_delete_rows(lp, n, gone) == JAOS_OK;
    free(gone);
    return ok;
}

static bool root_cuts(xtree *T)
{
    jaos_model *const lp = T->lp;
    if (T->quadratic)
        return true;
    if (node_solve(T) != JAOS_OK)
        return false;
    const double before = lp->objective;
    double last = before;
    for (int r = 0; r < EXACT_MIP_CUT_ROUNDS && !limits_gone(T); r++) {
        if (lp->solve_status != JAOS_SOLVE_OPTIMAL || !lp->sol_basis_ok)
            break;
        int64_t added = 0;
        if (!cut_round(T, &added))
            return false;
        if (added == 0)
            break;
        if (!matrix_read(T, false) || node_solve(T) != JAOS_OK)
            return false;
        if (lp->solve_status == JAOS_SOLVE_OPTIMAL)
            last = lp->objective;
    }
    if (lp->solve_status == JAOS_SOLVE_OPTIMAL && !cuts_drop(T, false))
        return false;
    T->cuts = lp->num_row - T->m->num_row;
    jm_log(T->m, JAOS_LOG_SUMMARY, "exact: root relaxation %.15g, %.15g after "
           "cuts proved over the rationals, %lld kept", before, last,
           (long long)T->cuts);
    return matrix_read(T, false) &&
           (T->ind_start == nullptr || jm_model_ensure_rowwise(lp) == JAOS_OK);
}

static bool indicators_build(xtree *T)
{
    const jaos_model *const m = T->m;
    if (m->row_ind_col == nullptr)
        return true;
    T->ind_start = jm_calloc_array(T->nc + 1, sizeof *T->ind_start);
    T->ind_row = jm_alloc_array(T->nr > 0 ? T->nr : 1, sizeof *T->ind_row);
    if (T->ind_start == nullptr || T->ind_row == nullptr ||
        jm_model_ensure_rowwise(T->lp) != JAOS_OK)
        return false;
    for (int64_t i = 0; i < T->nr; i++)
        if (m->row_ind_col[i] >= 0)
            T->ind_start[m->row_ind_col[i] + 1]++;
    for (int64_t j = 0; j < T->nc; j++)
        T->ind_start[j + 1] += T->ind_start[j];
    for (int64_t i = T->nr - 1; i >= 0; i--)
        if (m->row_ind_col[i] >= 0)
            T->ind_row[--T->ind_start[m->row_ind_col[i] + 1]] = i;
    for (int64_t j = 0; j < T->nc; j++)
        T->ind_start[j] = T->ind_start[j + 1];
    int64_t n = 0;
    for (int64_t i = 0; i < T->nr; i++)
        n += m->row_ind_col[i] >= 0;
    T->ind_start[T->nc] = n;
    for (int64_t j = 0; j < T->nc; j++)
        if (!rows_follow(T, j))
            return false;
    return true;
}

static bool whole_number(double v)
{
    return floor(v) == v;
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
    free(lp->col_semi);
    lp->col_semi = nullptr;
    lp->num_sos = 0;
    free(lp->row_ind_col);
    lp->row_ind_col = nullptr;
    free(lp->row_ind_val);
    lp->row_ind_val = nullptr;
    jm_config *const c = &lp->cfg;
    c->exact = false;
    c->force_primal = c->pdlp = c->concurrent = c->barrier = false;
    c->no_presolve = c->no_aggregate = true;
    c->log_cb = nullptr;
    c->progress_cb = m->cfg.progress_cb;
    c->progress_user = m->cfg.progress_user;

    const int64_t nc = T->nc > 0 ? T->nc : 1, nr = T->nr > 0 ? T->nr : 1;
    T->cost = calloc((size_t)nc, sizeof *T->cost);
    T->zero = calloc((size_t)nc, sizeof *T->zero);
    T->whole_row = jm_alloc_array(nr, sizeof *T->whole_row);
    T->point = jm_alloc_array(nc, sizeof *T->point);
    T->pseudo = jm_calloc_array(nc, sizeof *T->pseudo);
    T->implied_lo = jm_alloc_array(nc, sizeof *T->implied_lo);
    T->implied_hi = jm_alloc_array(nc, sizeof *T->implied_hi);
    if (T->cost == nullptr || T->zero == nullptr || T->whole_row == nullptr ||
        T->point == nullptr || T->pseudo == nullptr ||
        T->implied_lo == nullptr || T->implied_hi == nullptr)
        return false;
    for (int64_t j = 0; j < T->nc; j++) {
        T->implied_lo[j] = -INFINITY;
        T->implied_hi[j] = INFINITY;
    }
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    for (int64_t j = 0; j < T->nc; j++)
        if (!xmip_value(T, &T->cost[j], sigma * m->col_cost[j]))
            return false;
    if (!matrix_read(T, true))
        return false;
    T->quadratic = jm_model_has_quadratic(m);
    if (T->quadratic) {
        T->slope = calloc((size_t)nc, sizeof *T->slope);
        T->near_x = calloc((size_t)nc, sizeof *T->near_x);
        T->short_x = jm_calloc_array(nc, sizeof *T->short_x);
        if (T->slope == nullptr || T->near_x == nullptr || T->short_x == nullptr ||
            !jm_symmetric_of(m, sigma, &T->q))
            return false;
        if (jm_quadratic_psd(m, c->exact_decimal) != JM_PSD_YES) {
            T->why = "the quadratic objective has no exact proof of convexity";
            return false;
        }
        c->exact_convex = true;
    }
    for (int64_t i = 0; i < T->nr; i++)
        T->whole_row[i] =
            (!isfinite(m->row_lower[i]) || whole_number(m->row_lower[i])) &&
            (!isfinite(m->row_upper[i]) || whole_number(m->row_upper[i]));
    for (int64_t j = 0; j < T->nc; j++)
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            if (!T->integer[j] || !whole_number(m->a_value[k]))
                T->whole_row[m->a_index[k]] = false;
    for (int64_t j = 0; j < T->nc; j++) {
        const double lo = semi(m, j) ? 0.0 : m->col_lower[j];
        const double hi = m->col_upper[j];
        if ((T->integer[j] || semi(m, j)) &&
            jaos_set_col_bounds(lp, j, T->integer[j] ? ceil(lo) : lo,
                                T->integer[j] ? floor(hi) : hi) != JAOS_OK)
            return false;
    }
    return indicators_build(T) && imply_sides(T) && xmip_grain(T);
}

static void tree_free(xtree *T)
{
    jm_rational_free_array(T->cost, T->cost != nullptr ? T->nc : 0);
    jm_rational_free_array(T->zero, T->zero != nullptr ? T->nc : 0);
    jm_rational_free_array(T->a, T->a != nullptr ? T->na : 0);
    jm_rational_free_array(T->slope, T->slope != nullptr ? T->nc : 0);
    jm_rational_free_array(T->near_x, T->near_x != nullptr ? T->nc : 0);
    jm_rational_free(&T->base);
    free(T->short_x);
    jm_symmetric_free(&T->q);
    free(T->whole_row);
    jm_rational_free(&T->grain);
    jm_rational_free(&T->best);
    jm_rational_free(&T->root);
    for (int64_t k = 0; k < T->held; k++)
        free(T->path[k].y);
    free(T->point);
    free(T->path);
    free(T->pseudo);
    free(T->undo);
    free(T->tight);
    free(T->implied_lo);
    free(T->implied_hi);
    free(T->ind_start);
    free(T->ind_row);
    free(T->cut_id);
    jm_text_free(&T->log);
    jm_text_free(&T->fix);
    jm_text_free(&T->where);
    jm_text_free(&T->ray);
    jaos_model_free(T->lp);
}

static bool hold_structure(xtree *T, const double *at, double tol)
{
    const jaos_model *const m = T->m;
    if (!undo_to(T, 0))
        return false;
    for (int64_t k = 0; k < m->num_sos; k++)
        for (int64_t t = m->sos_start[k]; t < m->sos_start[k + 1]; t++)
            if (fabs(at[m->sos_col[t]]) <= tol && !col_zero(T, m->sos_col[t]))
                return false;
    for (int64_t j = 0; j < T->nc; j++) {
        const double lo = T->lp->col_lower[j], hi = T->lp->col_upper[j];
        const double v = floor(at[j] + 0.5);
        if (semi(m, j)) {
            if (at[j] < 0.5 * m->col_lower[j]) {
                if (!col_zero(T, j))
                    return false;
                continue;
            }
            if (!T->integer[j] && !col_set(T, j, fmax(lo, m->col_lower[j]), hi))
                return false;
        }
        if (T->integer[j] &&
            (!(fabs(v) < EXACT_MIP_LARGEST) || v < lo || v > hi ||
             !col_set(T, j, v, v)))
            return false;
    }
    return true;
}

static void seed(xtree *T, const double *x)
{
    if (hold_structure(T, x, EXACT_MIP_FRACTION) && node_solve(T) == JAOS_OK &&
        T->lp->solve_status == JAOS_SOLVE_OPTIMAL) {
        T->bounded = true;
        (void)node_exact(T);
        T->bounded = false;
        T->why = nullptr;
    }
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
    const size_t nc = (size_t)T->nc, nr = (size_t)m->num_row;
    if (!cuts_drop(T, true) || !matrix_read(T, false) ||
        !hold_structure(T, T->point, 0.0) || node_solve(T) != JAOS_OK ||
        jm_exact_finish(lp) != JAOS_OK ||
        lp->solve_status != JAOS_SOLVE_OPTIMAL || lp->exact_obj == nullptr ||
        !same_optimum(T) || !jm_exact_fill(lp) ||
        jm_model_ensure_solution_arrays(m) != JAOS_OK)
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

static void keep_tree(xtree *T, bool unbounded)
{
    jm_text all = {0};
    if (!T->keep)
        return;
    if (T->have)
        jm_text_put(&all, "%s", T->where.s != nullptr ? T->where.s : "");
    const char *const body = unbounded ? T->ray.s : T->log.s;
    jm_text_put(&all, "%s", body != nullptr ? body : "");
    if (all.bad || T->where.bad || T->log.bad || T->fix.bad || T->ray.bad) {
        jm_text_free(&all);
        return;
    }
    free(T->m->exact_tree);
    T->m->exact_tree = all.s;
}

static jaos_status exact_mip_fail(jaos_model *m, const char *why)
{
    jm_model_drop_exact(m);
    m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
    jm_set_err(m, "exact solving: %s", why != nullptr ? why : "no proof");
    return JAOS_OK;
}

jaos_status jm_exact_root_cuts(jaos_model *m, jaos_model **out)
{
    xtree T = { .t0 = jm_monotonic_seconds() };
    *out = nullptr;
    const bool ok = tree_build(&T, m) && root_cuts(&T);
    if (ok) {
        *out = T.lp;
        T.lp = nullptr;
    }
    tree_free(&T);
    return ok ? JAOS_OK : JAOS_ERR_NUMERICAL;
}

jaos_status jm_exact_branch_and_bound(jaos_model *m)
{
    const double t0 = jm_monotonic_seconds();
    if (m->cfg.node_cb != nullptr) {
        jm_set_err(m, "exact solving of a model with discrete structure takes no "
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
                .iters = m->solve_iters, .solves = m->mip_solves,
                .keep = m->cfg.exact_proof };
    const int64_t before = T.nodes;
    xnode n = NODE_FAILED;
    if (!tree_build(&T, m)) {
        st = exact_mip_fail(m, T.why != nullptr
                                   ? T.why
                                   : "out of memory, or a number of the model "
                                     "outgrew the limb budget");
        goto out;
    }
    if (m->mip_has_incumbent && m->mip_inc_x != nullptr)
        seed(&T, m->mip_inc_x);
    n = undo_to(&T, 0) && root_cuts(&T) ? tree_run(&T)
                                        : node_fail(&T, "out of memory");
    const bool unbounded = T.found;

    if (n == NODE_CLOSED && T.have && !unbounded) {
        if (!publish_optimum(&T)) {
            n = node_fail(&T, "the optimum could not be published");
        } else {
            keep_tree(&T, false);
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
        keep_tree(&T, true);
        jm_log(m, JAOS_LOG_SUMMARY, "exact: an integer point and an exact "
               "direction prove the model unbounded");
    } else if (n == NODE_CLOSED) {
        if (found != JAOS_SOLVE_INFEASIBLE)
            m->farkas_ok = m->ray_ok = m->sol_basis_ok = false;
        m->solve_status = JAOS_SOLVE_INFEASIBLE;
        m->mip_has_incumbent = false;
        m->mip_pool_n = 0;
        m->mip_bound = m->sense == JAOS_MAXIMIZE ? -INFINITY : INFINITY;
        keep_tree(&T, false);
        jm_log(m, JAOS_LOG_SUMMARY, "exact: infeasibility proved over the "
               "rationals by a tree of %lld nodes",
               (long long)(T.nodes - before));
    } else if (n == NODE_STOPPED) {
        m->solve_status = T.stop;
        bound_at_stop(&T);
        m->sol_basis_ok = m->farkas_ok = m->ray_ok = false;
        const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
        m->mip_bound = T.bounded && !unbounded
                           ? sigma * round_out(&T.root, false)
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
