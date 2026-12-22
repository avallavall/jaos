/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "jaos_sys.h"

#include <assert.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

__extension__ typedef unsigned __int128 wide;
__extension__ typedef __int128 swide;

constexpr int64_t EXACT_MIP_HEAVY = 1000000000;
constexpr double EXACT_MIP_FRACTION = 1e-6;
constexpr double EXACT_MIP_NEAR = 1e-6;
constexpr double EXACT_MIP_CLOSE = 1e-9;
constexpr double EXACT_MIP_CUTOFF = 1e-7;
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
constexpr double EXACT_MIP_CUT_DEEP = 1e-6;
constexpr double EXACT_MIP_CUT_WHOLE = 0x1p24;
constexpr int64_t EXACT_MIP_CUT_HALVES = 1048576;
constexpr int64_t EXACT_MIP_CUT_TENTHS = 1000000;
constexpr double EXACT_MIP_CUT_PARALLEL = 0.5;
constexpr double EXACT_MIP_GRID_HALVES = 0x1p53;
constexpr double EXACT_MIP_GRID_TENTHS = 1e15;
constexpr int EXACT_MIP_MIR_ROUNDS = 100;
constexpr int64_t EXACT_MIP_MIR_CUTS = 200;
constexpr double EXACT_MIP_MIR_STALL = 1e-4;
constexpr int EXACT_MIP_MIR_IDLE = 3;
constexpr double EXACT_MIP_PARITY = 100.0;
constexpr int EXACT_MIP_HULL_ROUNDS = 20;
constexpr int64_t EXACT_MIP_LOCAL_CUTS = 4;
constexpr int EXACT_MIP_LOCAL_ROUNDS = 1;
constexpr int64_t EXACT_MIP_LOCAL_TRIAL = 50;
constexpr double EXACT_MIP_LOCAL_PAYS = 0.25;
constexpr int64_t EXACT_MIP_HULL_KEEP = 10;
constexpr int64_t EXACT_MIP_RELIABLE = 4;
constexpr int64_t EXACT_MIP_PROBED = 8;
constexpr double EXACT_MIP_PRIOR = 2.0;
constexpr double EXACT_MIP_PROBE_CAP = 1.5;
constexpr int64_t EXACT_MIP_OPEN_DEPTH = 20;
constexpr int EXACT_MIP_OPEN_FORMS = 10;
constexpr int EXACT_MIP_SCOUT = 1000;
constexpr int EXACT_MIP_PRE_PASSES = 10;
constexpr double EXACT_MIP_PRE_LOWER = 1e-3;
constexpr int64_t EXACT_MIP_PRE_COST = 20;

typedef enum {
    NODE_CLOSED = 0,
    NODE_SPLIT,
    NODE_STOPPED,
    NODE_FAILED,
    NODE_OPEN,
} xnode;

typedef enum {
    CUT_COLUMN = 0,
    CUT_SEMI,
    CUT_SET,
    CUT_FORM,
} xcut;

typedef struct {
    xcut kind;
    int64_t who, mark;
    double at;
    double obj, frac;
    double *y;
    jaos_basis_status *basis;
    int64_t nr, nrow_log, y_cap, basis_cap;
    bool up_first, second, blind, based;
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
    char *text;
    int64_t *dep, ndep, id;
    bool needed, cut;
} xrecord;

typedef struct {
    bool ready;
    uint64_t d, b;
    int64_t *a, *c, *y, *side;
    double *at;
} xquick;

typedef struct {
    jaos_model *m, *lp;
    int64_t nc, nr;
    const bool *integer;

    jm_rational *cost, *a, *zero;
    bool quadratic;
    jm_symmetric q;
    jm_rational *slope, *near_x, base;
    double *short_x;
    int64_t na, *home, *col_end;
    xquick quick;
    double *implied_lo, *implied_hi;
    int64_t *ind_start, *ind_row;
    bool *whole_row;
    int64_t whole_cap, cuts;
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
    int64_t local_nodes, local_cuts, local_shut;
    double local_lift, branch_lift;
    int64_t work, iters, tree_work, tree_solves;
    bool heavy, recut;
    double t0;

    xcut kind;
    int64_t who;
    double at, frac, cutoff, closing;
    bool blind;

    jaos_solve_status stop;
    const char *why;
    char text[320];

    bool keep, logging;
    jm_text log, fix, where, ray;
    int64_t *cut_id, cut_cap, nrow_log, first_new;
    bool raw_ids, cuts_only;
    xrecord *record;
    int64_t nrecord, record_cap;
    int64_t *parity, nparity, parity_cap, hulls;
    int64_t form, nform, open_at, form_cap;
    bool *form_held;
    int reforms, scouted;
    int64_t pre_rows;
    bool ordered, scout, sought;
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
    lo = isfinite(lo) ? fmax(lo, T->implied_lo[j]) : lo;
    hi = isfinite(hi) ? fmin(hi, T->implied_hi[j]) : hi;
    return jaos_set_col_bounds(T->lp, j, lo, hi) == JAOS_OK && rows_follow(T, j);
}

static bool row_set(xtree *T, int64_t i, double lo, double hi)
{
    if (!JM_GROW(T->undo, T->undo_cap, T->nundo + 1))
        return false;
    T->undo[T->nundo++] = (xbox){ .col = T->nc + i, .lo = T->lp->row_lower[i],
                                  .hi = T->lp->row_upper[i] };
    return jaos_set_row_bounds(T->lp, i, lo, hi) == JAOS_OK;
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
        ok = b->col >= T->nc
                 ? jaos_set_row_bounds(T->lp, b->col - T->nc, b->lo, b->hi) == JAOS_OK
                 : jaos_set_col_bounds(T->lp, b->col, b->lo, b->hi) == JAOS_OK &&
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

static void put_row(const xtree *T, jm_text *t, int64_t i)
{
    const int64_t own = T->m->num_row;
    jm_text_put(t, i >= own && T->raw_ids ? "#%" PRId64 : "%" PRId64,
                i >= own ? T->cut_id[i - own] : i);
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
        jm_text_put(t, " ");
        put_row(T, t, i);
        jm_text_put(t, ":");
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
        if (v[k] != nullptr && strcmp(v[k], "0") != 0) {
            jm_text_put(t, " ");
            if (rows)
                put_row(T, t, k);
            else
                jm_text_put(t, "%" PRId64, k);
            jm_text_put(t, ":%s%s", minus && v[k][0] != '-' ? "-" : "",
                        v[k] + (minus && v[k][0] == '-'));
        }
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

static bool small_parts(const jm_rational *v, int64_t *num, uint64_t *den)
{
    uint64_t w[2] = {0, 0};
    if (jm_nat_bits(&v->num.mag) > 62 || jm_nat_bits(&v->den) > 62)
        return false;
    (void)jm_nat_limbs64(&v->num.mag, w);
    *num = jm_rational_sign(v) < 0 ? -(int64_t)w[0] : (int64_t)w[0];
    w[0] = 0;
    (void)jm_nat_limbs64(&v->den, w);
    *den = w[0];
    return true;
}

static bool widen(uint64_t *d, uint64_t by)
{
    uint64_t a = *d, b = by;
    if (by == 0 || *d % by == 0)
        return by != 0;
    while (b != 0) {
        const uint64_t r = a % b;
        a = b;
        b = r;
    }
    const wide got = (wide)(*d / a) * by;
    *d = (uint64_t)got;
    return got < (wide)1 << 62;
}

static bool whole_over(const jm_rational *v, uint64_t d, int64_t *out)
{
    int64_t num = 0;
    uint64_t den = 1;
    if (!small_parts(v, &num, &den) || d % den != 0)
        return false;
    const swide got = (swide)num * (int64_t)(d / den);
    *out = (int64_t)got;
    return got < (swide)1 << 62 && got > -((swide)1 << 62);
}

static bool side_whole(xtree *T, double v, uint64_t *d, jm_rational *r)
{
    int64_t num = 0;
    uint64_t den = 1;
    if (!isfinite(v))
        return true;
    return xmip_value(T, r, v) && small_parts(r, &num, &den) && widen(d, den);
}

static double own_side(const xtree *T, int64_t k, bool up)
{
    const jaos_model *const lp = T->lp;
    if (k >= T->nc)
        return up ? lp->row_upper[k - T->nc] : lp->row_lower[k - T->nc];
    return up ? lp->col_upper[k] : lp->col_lower[k];
}

static bool in_forms(const xtree *T, int64_t k)
{
    return k >= T->nc + T->form && k < T->nc + T->form + T->nform;
}

static bool quick_sides(xtree *T)
{
    xquick *const Q = &T->quick;
    const int64_t n = T->nc + T->nr;
    jm_rational r = {0};
    bool fit = true;
    Q->b = 1;
    for (int64_t k = 0; fit && k < n; k++)
        for (int up = 0; fit && up < 2; up++) {
            double v = own_side(T, k, up == 1);
            if ((k < T->nc && (T->integer[k] || !isfinite(v))) || in_forms(T, k))
                continue;
            if (k >= T->nc && T->ind_start != nullptr && k - T->nc < T->m->num_row)
                v = up ? T->m->row_upper[k - T->nc] : T->m->row_lower[k - T->nc];
            fit = side_whole(T, v, &Q->b, &r);
        }
    for (int64_t k = 0; fit && k < n; k++)
        for (int up = 0; fit && up < 2; up++) {
            double v = own_side(T, k, up == 1);
            if (k >= T->nc && T->ind_start != nullptr && k - T->nc < T->m->num_row)
                v = up ? T->m->row_upper[k - T->nc] : T->m->row_lower[k - T->nc];
            Q->at[2 * k + up] = v;
            Q->side[2 * k + up] = 0;
            if (isfinite(v) && !in_forms(T, k) && (k >= T->nc || !T->integer[k]))
                fit = xmip_value(T, &r, v) &&
                      whole_over(&r, Q->b, &Q->side[2 * k + up]);
        }
    jm_rational_free(&r);
    return fit;
}

static void quick_free(xquick *Q)
{
    free(Q->a);
    free(Q->c);
    free(Q->y);
    free(Q->side);
    free(Q->at);
    *Q = (xquick){0};
}

static bool quick_build(xtree *T)
{
    xquick *const Q = &T->quick;
    quick_free(Q);
    Q->a = jm_alloc_array(T->na + 1, sizeof *Q->a);
    Q->c = jm_alloc_array(T->nc + 1, sizeof *Q->c);
    Q->y = jm_alloc_array(T->nr + 1, sizeof *Q->y);
    Q->side = jm_alloc_array(2 * (T->nc + T->nr) + 1, sizeof *Q->side);
    Q->at = jm_alloc_array(2 * (T->nc + T->nr) + 1, sizeof *Q->at);
    if (Q->a == nullptr || Q->c == nullptr || Q->y == nullptr ||
        Q->side == nullptr || Q->at == nullptr)
        return false;
    bool fit = !T->quadratic;
    Q->d = 1;
    for (int64_t k = 0; fit && k < T->na + T->nc; k++) {
        int64_t num = 0;
        uint64_t den = 1;
        fit = small_parts(k < T->na ? &T->a[k] : &T->cost[k - T->na], &num, &den) &&
              widen(&Q->d, den);
    }
    for (int64_t k = 0; fit && k < T->na; k++)
        fit = whole_over(&T->a[k], Q->d, &Q->a[k]);
    for (int64_t j = 0; fit && j < T->nc; j++)
        fit = whole_over(&T->cost[j], Q->d, &Q->c[j]);
    Q->ready = fit && quick_sides(T);
    return true;
}

static bool put_wide(jm_rational *r, swide v, int64_t twos)
{
    const wide m = v < 0 ? -(wide)v : (wide)v;
    const uint64_t w[2] = {(uint64_t)m, (uint64_t)(m >> 64)};
    jm_bigint b = {0};
    const bool ok = jm_nat_from_limbs64(&b.mag, w, 2);
    b.sign = v < 0 ? -1 : v > 0 ? 1 : 0;
    const bool got = ok && jm_rational_from_bigint(r, &b) &&
                     (v == 0 || jm_rational_scale2(r, twos));
    jm_bigint_free(&b);
    return got;
}

static bool put_over(jm_rational *r, uint64_t d)
{
    jm_rational q = {0};
    jm_rational_set_i64(&q, (int64_t)d);
    const bool ok = jm_rational_div(r, r, &q);
    jm_rational_free(&q);
    return ok;
}

static double wide_size(swide d)
{
    return ldexp((double)(int64_t)(d >> 64), 64) + (double)(uint64_t)d;
}

typedef struct {
    swide part[3];
} xsum;

static void sum_add(xsum *s, swide d, int64_t b)
{
    constexpr int64_t low = ((int64_t)1 << 42) - 1;
    s->part[0] += (swide)(int64_t)(d & low) * b;
    s->part[1] += (swide)(int64_t)((d >> 42) & low) * b;
    s->part[2] += (swide)(int64_t)(d >> 84) * b;
}

static bool sum_take(const xsum *s, jm_rational *out, jm_rational *t)
{
    jm_rational_set_zero(out);
    for (int k = 0; k < 3; k++)
        if (!put_wide(t, s->part[k], 42 * k) || !jm_rational_add(out, out, t))
            return false;
    return true;
}

static bool quick_sum(xtree *T, const double *y, double sign, int e, bool costs,
                      jm_rational *out, jm_rational *reduced, double gap,
                      bool *finite, bool *done)
{
    const jaos_model *const lp = T->lp;
    xquick *const Q = &T->quick;
    const double unit = ldexp((double)Q->d, e);
    *done = false;
    if (!Q->ready || e < 0 || e > 60)
        return true;
    swide rows = 0, forms = 0;
    xsum whole = {0}, rest = {0};
    for (int64_t i = 0; i < T->nr; i++) {
        const double v = dual_round(sign * y[i], e);
        Q->y[i] = 0;
        if (!row_counts(T, i, v))
            continue;
        const int64_t k = 2 * (T->nc + i) + (v < 0.0);
        const double own = own_side(T, T->nc + i, v < 0.0);
        const bool form = i >= T->form && i < T->form + T->nform;
        if (!form && own != Q->at[k])
            return true;
        Q->y[i] = (int64_t)scalbn(v, e);
        if (form)
            forms += (swide)Q->y[i] * (int64_t)own;
        else
            rows += (swide)Q->y[i] * Q->side[k];
    }
    *finite = true;
    bool ok = true;
    for (int64_t j = 0; ok && j < T->nc; j++) {
        swide d = costs ? (swide)Q->c[j] * ((swide)1 << e) : 0;
        for (int64_t k = lp->a_start[j]; k < lp->a_start[j + 1]; k++)
            d -= (swide)Q->a[k] * Q->y[lp->a_index[k]];
        if (d == 0)
            continue;
        const bool up = d < 0;
        const double own = own_side(T, j, up);
        if (!isfinite(own) && !side_known(T, j, up)) {
            *finite = false;
            *done = true;
            return true;
        }
        if (T->integer[j] && isfinite(own) && fabs(own) < EXACT_MIP_LARGEST)
            sum_add(&whole, d, (int64_t)own);
        else if (isfinite(own) && own == 0.0)
            continue;
        else if (isfinite(own) && own == Q->at[2 * j + up])
            sum_add(&rest, d, Q->side[2 * j + up]);
        else
            return true;
        const double lo = lp->col_lower[j], hi = lp->col_upper[j];
        if (reduced != nullptr && T->integer[j] && lo < hi &&
            gap * unit < fabs(wide_size(d)) * (hi - lo + 1.0))
            ok = put_wide(&reduced[j], d, -e) && put_over(&reduced[j], Q->d);
    }
    jm_rational t = {0}, u = {0};
    ok = ok && sum_take(&whole, out, &t) && sum_take(&rest, &u, &t) &&
         put_over(&u, Q->b) && jm_rational_add(out, out, &u) &&
         put_over(out, Q->d) && put_wide(&u, rows, 0) && put_over(&u, Q->b) &&
         jm_rational_add(out, out, &u) && put_wide(&u, forms, 0) &&
         jm_rational_add(out, out, &u) && jm_rational_scale2(out, -e);
    jm_rational_free(&t);
    jm_rational_free(&u);
    *done = ok;
    return ok;
}

static bool long_sum(xtree *T, const double *y, double sign, int e,
                     const jm_rational *cost, jm_rational *out,
                     jm_rational *reduced, bool *finite)
{
    const jaos_model *const lp = T->lp;
    jm_rational *w = calloc((size_t)(T->nr > 0 ? T->nr : 1), sizeof *w);
    jm_rational d = {0}, t = {0}, b = {0};
    bool ok = w != nullptr;
    *finite = true;
    jm_rational_set_zero(out);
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

static bool same_sums(xtree *T, const double *y, double sign, int e,
                      const jm_rational *cost, const jm_rational *quick, bool was)
{
    jm_rational slow = {0};
    bool finite = false;
    const bool same = long_sum(T, y, sign, e, cost, &slow, nullptr, &finite) &&
                      finite == was &&
                      (!was || jm_rational_cmp(&slow, quick) == 0);
    jm_rational_free(&slow);
    return same;
}

static bool dual_sum(xtree *T, const double *y, double sign, int bits,
                     const jm_rational *cost, jm_rational *out,
                     jm_rational *reduced, double gap, bool *finite)
{
    const int e = dual_step(T, y, bits);
    bool done = false;
    T->work += T->lp->num_nz + T->nc + T->nr;
    if (e != INT_MIN && (cost == T->cost || cost == T->zero) &&
        !quick_sum(T, y, sign, e, cost == T->cost, out, reduced, gap, finite, &done))
        return false;
    assert(!done || same_sums(T, y, sign, e, cost, out, *finite));
    (void)same_sums;
    return done || long_sum(T, y, sign, e, cost, out, reduced, finite);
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
    return dual_sum(T, y, sign, 0, cost, out, reduced, INFINITY, finite);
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
    T->lp->cfg.node_cutoff_set = T->lp->cfg.node_stop_duals = false;
    T->lp->cutoff_hit = false;
    if (T->cutoff < INFINITY) {
        T->lp->cfg.node_cutoff_set = T->lp->cfg.node_stop_duals = true;
        T->lp->cfg.node_cutoff = T->cutoff;
    }
    if (c->work_limit > 0)
        T->lp->cfg.work_limit = c->work_limit > T->work ? c->work_limit - T->work
                                                        : 1;
    if (c->time_limit > 0.0) {
        const double left = c->time_limit - (jm_monotonic_seconds() - T->t0);
        T->lp->cfg.time_limit = left > 1e-3 ? left : 1e-3;
    }
    T->lp->cfg.cut_resolve = T->lp->cfg.perturb_degenerate = T->heavy && T->recut;
    T->lp->cfg.node_devex = T->heavy && (T->recut || T->depth > 0);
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

static int64_t pseudo_at(const xtree *T, xcut kind, int64_t who)
{
    return kind == CUT_FORM ? T->nc + who - T->form : who;
}

static void pseudo_learn(xtree *T, double obj)
{
    if (T->depth == 0)
        return;
    const xframe *const f = &T->path[T->depth - 1];
    if ((f->kind != CUT_COLUMN && f->kind != CUT_FORM) || f->blind)
        return;
    const bool up = f->second != f->up_first;
    const double step = up ? 1.0 - f->frac : f->frac;
    const double rise = fmax(obj - f->obj, 0.0);
    if (!(step > EXACT_MIP_FRACTION) || !isfinite(rise))
        return;
    xpseudo *const p = &T->pseudo[pseudo_at(T, f->kind, f->who)];
    p->gain[up] += rise / step;
    p->seen[up]++;
}

static bool quick_close(xtree *T, const double *y, double sigma, bool *closed)
{
    jm_rational b = {0};
    bool finite = false;
    bool ok = dual_sum(T, y, sigma, EXACT_MIP_DUAL_BITS,
                       T->quadratic ? T->slope : T->cost, &b, nullptr, INFINITY,
                       &finite);
    if (ok && finite)
        ok = jm_rational_add(&b, &b, &T->base) && beats_nothing(T, &b, closed);
    if (ok && *closed)
        put_leaf(T, "bound", y, sigma, EXACT_MIP_DUAL_BITS);
    jm_rational_free(&b);
    return ok;
}

static bool fix_by_cost(xtree *T, const jm_rational *bound,
                        const jm_rational *reduced, int bits)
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
                    T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0, bits);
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

static bool may_fix(const xtree *T, double gap, double sigma)
{
    const jaos_model *const lp = T->lp;
    for (int64_t j = 0; j < T->nc; j++) {
        const double lo = lp->col_lower[j], hi = lp->col_upper[j];
        const double d = sigma * lp->sol_redcost[j];
        if (T->integer[j] && lo < hi && d != 0.0 && isfinite(d > 0.0 ? lo : hi) &&
            floor(gap / fabs(d)) < hi - lo)
            return true;
    }
    return false;
}

static bool node_fix(xtree *T)
{
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    T->ntight = 0;
    if (!T->have || T->feasibility)
        return true;
    const double grain = T->has_grain ? jm_rational_to_double(&T->grain) : 0.0;
    const double gap = jm_rational_to_double(&T->best) - grain -
                       sigma * T->lp->objective;
    T->work += T->nc;
    if (!may_fix(T, gap, sigma))
        return true;
    jm_rational b = {0};
    jm_rational *const reduced = calloc((size_t)T->nc + 1, sizeof *reduced);
    bool finite = false;
    bool ok = reduced != nullptr && slope_at(T) &&
              dual_sum(T, T->lp->sol_dual, sigma, EXACT_MIP_DUAL_BITS,
                       T->quadratic ? T->slope : T->cost, &b, reduced, gap, &finite);
    if (ok && finite)
        ok = jm_rational_add(&b, &b, &T->base) &&
             fix_by_cost(T, &b, reduced, EXACT_MIP_DUAL_BITS);
    jm_rational_free(&b);
    jm_rational_free_array(reduced, reduced != nullptr ? T->nc : 0);
    return ok;
}

static double held(double v, double lo, double hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static double col_held(const xtree *T, int64_t j)
{
    return held(T->lp->sol_col[j], T->lp->col_lower[j], T->lp->col_upper[j]);
}

static double row_held(const xtree *T, int64_t i)
{
    return held(T->lp->sol_row[i], T->lp->row_lower[i], T->lp->row_upper[i]);
}

static double pseudo_score(const xtree *T, int64_t j, double f, const double *mean)
{
    double side[2];
    for (int up = 0; up < 2; up++) {
        const xpseudo *const p = &T->pseudo[j];
        const double g = p->seen[up] > 0 ? p->gain[up] / (double)p->seen[up]
                                         : mean[up];
        side[up] = fmax(g * (up ? 1.0 - f : f), EXACT_MIP_FRACTION);
    }
    return side[0] * side[1];
}

static void pseudo_mean(const xtree *T, double *mean)
{
    for (int up = 0; up < 2; up++) {
        double sum = 0.0;
        int64_t n = 0;
        for (int64_t j = T->nform > 0 ? T->nc : 0; j < T->nc + T->nform; j++)
            if (T->pseudo[j].seen[up] > 0) {
                sum += T->pseudo[j].gain[up] / (double)T->pseudo[j].seen[up];
                n++;
            }
        mean[up] = n > 0 && sum > 0.0 ? sum / (double)n : 1.0;
    }
}

static bool open_column(const xtree *T, int64_t j)
{
    return !isfinite(T->m->col_lower[j]) || !isfinite(T->m->col_upper[j]);
}

static int64_t pseudo_pick(const xtree *T, bool closed)
{
    double mean[2], best = -1.0;
    int64_t col = -1;
    pseudo_mean(T, mean);
    for (int64_t j = 0; j < T->nc; j++) {
        const double at = col_held(T, j), f = at - floor(at);
        if (!T->integer[j] || !(fmin(f, 1.0 - f) > EXACT_MIP_FRACTION) ||
            (closed && open_column(T, j)))
            continue;
        const double score = pseudo_score(T, j, f, mean);
        if (score > best) {
            best = score;
            col = j;
        }
    }
    return col;
}

static int64_t form_pick(const xtree *T, bool held)
{
    double mean[2], best = -1.0;
    int64_t row = -1;
    pseudo_mean(T, mean);
    for (int64_t i = T->form; i < T->form + T->nform; i++) {
        const double at = row_held(T, i), f = at - floor(at);
        if (T->form_held[i - T->form] != held ||
            !(fmin(f, 1.0 - f) > EXACT_MIP_FRACTION))
            continue;
        const double score = pseudo_score(T, pseudo_at(T, CUT_FORM, i), f, mean);
        if (score > best) {
            best = score;
            row = i;
        }
    }
    return row;
}

static int64_t unsure_columns(const xtree *T, int64_t *cand)
{
    double mean[2], score[EXACT_MIP_PROBED];
    int64_t n = 0;
    pseudo_mean(T, mean);
    for (int64_t j = 0; j < T->nc; j++) {
        const double at = col_held(T, j), f = at - floor(at);
        if (!T->integer[j] || !(fmin(f, 1.0 - f) > EXACT_MIP_FRACTION) ||
            (T->pseudo[j].seen[0] >= EXACT_MIP_RELIABLE &&
             T->pseudo[j].seen[1] >= EXACT_MIP_RELIABLE))
            continue;
        const double s = pseudo_score(T, j, f, mean);
        int64_t p = n;
        while (p > 0 && score[p - 1] < s)
            p--;
        if (p == EXACT_MIP_PROBED)
            continue;
        n += n < EXACT_MIP_PROBED;
        for (int64_t k = n - 1; k > p; k--) {
            cand[k] = cand[k - 1];
            score[k] = score[k - 1];
        }
        cand[p] = j;
        score[p] = s;
    }
    return n;
}

static bool probe_columns(xtree *T, int64_t *closes)
{
    jaos_model *const lp = T->lp;
    int64_t cand[EXACT_MIP_PROBED];
    jm_probe_task task[2 * EXACT_MIP_PROBED];
    *closes = -1;
    if (lp->kept == nullptr || T->quadratic || T->feasibility)
        return true;
    const int64_t n = unsure_columns(T, cand);
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    const int64_t mean = T->tree_work / (T->tree_solves > 0 ? T->tree_solves : 1);
    const int64_t cap = (int64_t)(EXACT_MIP_PROBE_CAP * (double)mean) + 1;
    for (int64_t c = 0; c < n && !limits_gone(T); c++) {
        const int64_t j = cand[c];
        const double at = floor(col_held(T, j)), f = col_held(T, j) - at;
        xpseudo *const p = &T->pseudo[j];
        for (int up = 0; up < 2; up++) {
            if (p->seen[up] >= EXACT_MIP_RELIABLE)
                continue;
            task[0] = (jm_probe_task){ .col = j,
                                       .lo = up ? at + 1.0 : lp->col_lower[j],
                                       .hi = up ? lp->col_upper[j] : at,
                                       .cap = cap };
            if (jm_probe_many(lp, task, 1, 1, nullptr) != JAOS_OK)
                return false;
            T->work += task[0].work;
            T->iters += task[0].iters;
            const bool bound = task[0].out == JAOS_SOLVE_OPTIMAL ||
                               task[0].out == JAOS_SOLVE_WORK_LIMIT;
            if (task[0].out == JAOS_SOLVE_INFEASIBLE ||
                (bound && sigma * task[0].bound > T->closing)) {
                *closes = j;
                return true;
            }
            if (bound) {
                p->gain[up] += fmax(sigma * task[0].bound - T->obj, 0.0) /
                               (up ? 1.0 - f : f);
                p->seen[up]++;
            }
        }
    }
    return true;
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

static bool hold_structure(xtree *T, const double *at, double tol)
{
    const jaos_model *const m = T->m;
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

static void log_back(xtree *T, int64_t n)
{
    T->log.n = n;
    if (T->log.s != nullptr)
        T->log.s[n] = '\0';
}

static bool point_take(xtree *T, const double *x)
{
    const int64_t mark = T->nundo, nlog = T->log.n;
    const bool bounded = T->bounded;
    T->bounded = true;
    if (hold_structure(T, x, EXACT_MIP_FRACTION) && node_solve(T) == JAOS_OK &&
        T->lp->solve_status == JAOS_SOLVE_OPTIMAL)
        (void)node_exact(T);
    T->bounded = bounded;
    T->why = nullptr;
    log_back(T, nlog);
    return undo_to(T, mark);
}

static bool point_search(xtree *T, bool here)
{
    const jaos_model *const m = T->m;
    double *const ilo = jm_alloc_array(T->nc + 1, sizeof *ilo);
    double *const ihi = jm_alloc_array(T->nc + 1, sizeof *ihi);
    jaos_model *f = nullptr;
    bool ok = ilo != nullptr && ihi != nullptr;
    for (int64_t j = 0; ok && j < T->nc; j++) {
        ilo[j] = semi(m, j) ? 0.0 : m->col_lower[j];
        ihi[j] = T->integer[j] ? floor(m->col_upper[j]) : m->col_upper[j];
    }
    const double left = m->cfg.time_limit - (jm_monotonic_seconds() - T->t0);
    ok = ok && jm_point_search(m, here ? T->lp->col_lower : nullptr,
                               T->lp->col_upper, ilo, ihi,
                               left > 1e-3 ? left : 1e-3, here ? 0 : T->work,
                               &T->work, &f) == JAOS_OK;
    if (ok && jaos_status_of(f) == JAOS_SOLVE_OPTIMAL)
        ok = point_take(T, f->sol_col);
    free(ilo);
    free(ihi);
    jaos_model_free(f);
    return ok;
}

static xnode node_unbounded(xtree *T)
{
    if (T->quadratic)
        return node_fail(T, "a node's quadratic program is unbounded");
    if (T->feasibility || jm_exact_finish(T->lp) != JAOS_OK ||
        T->lp->solve_status != JAOS_SOLVE_UNBOUNDED)
        return node_fail(T, "a node's unbounded direction has no exact proof");
    const xnode split = ray_splits(T);
    if (split != NODE_CLOSED)
        return split;
    if (T->keep) {
        T->ray.n = 0;
        jm_text_put(&T->ray, "ray");
        put_pairs(T, &T->ray, T->lp->exact_uray, T->nc, false, false);
        jm_text_put(&T->ray, "\n");
    }
    if (!costs_set(T, true) || !point_search(T, true))
        return node_fail(T, "out of memory");
    return T->found ? NODE_CLOSED : NODE_OPEN;
}

static bool ends_keep(xtree *T)
{
    if (T->col_end == nullptr)
        T->col_end = jm_alloc_array(T->nc + 1, sizeof *T->col_end);
    if (T->col_end != nullptr && T->nc > 0)
        memcpy(T->col_end, T->lp->a_start + 1, (size_t)T->nc * sizeof *T->col_end);
    return T->col_end != nullptr;
}

static bool matrix_read(xtree *T, bool first)
{
    jaos_model *const lp = T->lp;
    if (!first)
        jm_rational_free_array(T->a, T->na);
    free(T->home);
    T->a = nullptr;
    T->home = nullptr;
    T->na = lp->num_nz;
    T->nr = lp->num_row;
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return false;
    T->a = calloc((size_t)T->na + 1, sizeof *T->a);
    T->home = jm_alloc_array(T->na + 1, sizeof *T->home);
    int64_t *const next = jm_alloc_array(T->nr + 1, sizeof *next);
    bool ok = T->a != nullptr && T->home != nullptr && next != nullptr;
    for (int64_t i = 0; ok && i < T->nr; i++)
        next[i] = lp->ar_start[i];
    for (int64_t k = 0; ok && k < T->na; k++) {
        T->home[next[lp->a_index[k]]++] = k;
        ok = xmip_value(T, &T->a[k], lp->a_value[k]);
    }
    free(next);
    return ok && ends_keep(T) && quick_build(T);
}

static bool matrix_tail(xtree *T)
{
    jaos_model *const lp = T->lp;
    if (jm_model_ensure_rowwise(lp) != JAOS_OK)
        return false;
    jm_rational *const a = calloc((size_t)lp->num_nz + 1, sizeof *a);
    int64_t *const home = jm_alloc_array(lp->num_nz + 1, sizeof *home);
    int64_t *const next = jm_alloc_array(lp->num_row + 1, sizeof *next);
    const int64_t same = T->nr < lp->num_row ? T->nr : lp->num_row;
    bool ok = a != nullptr && home != nullptr && next != nullptr;
    for (int64_t i = 0; ok && i < lp->num_row; i++)
        next[i] = lp->ar_start[i];
    int64_t was = 0;
    for (int64_t j = 0; ok && j < T->nc; j++) {
        int64_t k = lp->a_start[j];
        for (; k < lp->a_start[j + 1] && lp->a_index[k] < same; k++)
            jm_rational_swap(&a[k], &T->a[was++]);
        for (; ok && k < lp->a_start[j + 1]; k++)
            ok = xmip_value(T, &a[k], lp->a_value[k]);
        was = T->col_end[j];
    }
    for (int64_t k = 0; ok && k < lp->num_nz; k++)
        home[next[lp->a_index[k]]++] = k;
    free(next);
    jm_rational_free_array(T->a, T->na);
    free(T->home);
    T->a = a;
    T->home = home;
    T->na = a != nullptr ? lp->num_nz : 0;
    T->nr = lp->num_row;
    return ok && ends_keep(T) && quick_build(T);
}

static jm_mir_view view_of(const xtree *T)
{
    return (jm_mir_view){ .lp = T->lp, .integer = T->integer,
                          .whole_row = T->whole_row, .implied_lo = T->implied_lo,
                          .implied_hi = T->implied_hi,
                          .decimal = T->m->cfg.exact_decimal };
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
    jm_rational f0, g0, rhs, t, u, b, by, scale;
    bool *on, *ron, *high, *drop;
    int64_t *col, *row, ncol, nrow;
    double *line, *p;
    uint64_t *mark;
    int64_t part, like;
    bool whole;
} xround;

static bool round_make(const xtree *T, xround *c)
{
    const size_t nc = (size_t)T->nc + 1, nr = (size_t)T->nr + 1;
    c->w = calloc(nr, sizeof *c->w);
    c->g = calloc(nc, sizeof *c->g);
    c->pi = calloc(nc, sizeof *c->pi);
    c->on = calloc(nc, sizeof *c->on);
    c->ron = calloc(nr, sizeof *c->ron);
    c->high = calloc(nc + nr, sizeof *c->high);
    c->drop = calloc(nr, sizeof *c->drop);
    c->col = calloc(nc, sizeof *c->col);
    c->row = calloc(nr, sizeof *c->row);
    c->line = calloc(nc + nr, sizeof *c->line);
    c->p = calloc(nc, sizeof *c->p);
    c->mark = calloc((nc + nr + 63) / 64 + 1, sizeof *c->mark);
    return c->w && c->g && c->pi && c->on && c->ron && c->high && c->drop &&
           c->col && c->row && c->line && c->p && c->mark;
}

static void round_free(const xtree *T, xround *c)
{
    const int64_t nc = T->nc + 1, nr = T->nr + 1;
    jm_rational_free_array(c->w, c->w != nullptr ? nr : 0);
    jm_rational_free_array(c->g, c->g != nullptr ? nc : 0);
    jm_rational_free_array(c->pi, c->pi != nullptr ? nc : 0);
    jm_rational *const one[] = {&c->f0, &c->g0, &c->rhs, &c->t, &c->u, &c->b,
                                &c->by, &c->scale};
    for (size_t k = 0; k < sizeof one / sizeof *one; k++)
        jm_rational_free(one[k]);
    void *const all[] = {c->on, c->ron, c->high, c->drop, c->col, c->row, c->line, c->p,
                         c->mark};
    for (size_t k = 0; k < sizeof all / sizeof *all; k++)
        free(all[k]);
}

static void round_clear(xround *c)
{
    for (int64_t k = 0; k < c->ncol; k++) {
        const int64_t j = c->col[k];
        jm_rational_set_zero(&c->g[j]);
        jm_rational_set_zero(&c->pi[j]);
        c->p[j] = 0.0;
        c->on[j] = false;
    }
    for (int64_t k = 0; k < c->nrow; k++) {
        jm_rational_set_zero(&c->w[c->row[k]]);
        c->ron[c->row[k]] = false;
    }
    c->ncol = c->nrow = 0;
}

static bool round_add(xtree *T, xround *c, int64_t i, const jm_rational *by)
{
    const jaos_model *const lp = T->lp;
    if (!c->ron[i]) {
        c->ron[i] = true;
        c->row[c->nrow++] = i;
    }
    bool ok = jm_rational_add(&c->w[i], &c->w[i], by);
    T->work += lp->ar_start[i + 1] - lp->ar_start[i];
    for (int64_t k = lp->ar_start[i]; ok && k < lp->ar_start[i + 1]; k++) {
        const int64_t j = lp->ar_index[k];
        if (!c->on[j]) {
            c->on[j] = true;
            c->col[c->ncol++] = j;
        }
        ok = jm_rational_mul(&c->t, &T->a[T->home[k]], by) &&
             jm_rational_add(&c->g[j], &c->g[j], &c->t);
    }
    return ok;
}

static int64_t touched(const xtree *T, const xround *c, int64_t k)
{
    return k < c->ncol ? c->col[k] : T->nc + c->row[k - c->ncol];
}

static jm_rational *weight_of(const xtree *T, const xround *c, int64_t v)
{
    return v < T->nc ? &c->g[v] : &c->w[v - T->nc];
}

static void nearest_sides(const xtree *T, xround *c)
{
    const jm_mir_view V = view_of(T);
    for (int64_t k = 0; k < c->ncol + c->nrow; k++) {
        const int64_t v = touched(T, c, k);
        c->high[v] = jm_mir_nearer_high(&V, v);
        if (v >= T->nc)
            c->drop[v - T->nc] = jm_mir_fixed(&V, v);
    }
}

static bool take_weights(xtree *T, xround *c, const double *w)
{
    bool ok = true;
    round_clear(c);
    for (int64_t i = 0; ok && i < T->nr; i++)
        if (w[i] != 0.0)
            ok = jm_rational_from_double(&c->by, w[i]) &&
                 round_add(T, c, i, &c->by);
    nearest_sides(T, c);
    return ok;
}

static bool take_recipe(xtree *T, xround *c, const jm_mir_list *L,
                        const jm_mir_cut *q, bool *fit)
{
    const jaos_model *const lp = T->lp;
    round_clear(c);
    *fit = true;
    jm_rational_set_i64(&c->by, 1);
    bool ok = round_add(T, c, q->row, &c->by);
    for (int64_t s = q->step; ok && *fit && s < q->step + q->nstep; s++) {
        const int64_t i = L->step[s].row, j = L->step[s].col;
        int64_t at = -1;
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++)
            if (lp->ar_index[k] == j)
                at = k;
        *fit = at >= 0 && !jm_rational_is_zero(&c->g[j]);
        if (!*fit)
            break;
        ok = jm_rational_div(&c->by, &c->g[j], &T->a[T->home[at]]);
        jm_rational_neg(&c->by);
        ok = ok && round_add(T, c, i, &c->by);
    }
    *fit = *fit && ok && !jm_rational_is_zero(&c->g[q->over]);
    if (!*fit)
        return ok;
    jm_rational_set_i64(&c->u, q->halves);
    ok = jm_rational_div(&c->by, &c->g[q->over], &c->u);
    if (ok && jm_rational_sign(&c->by) < 0)
        jm_rational_neg(&c->by);
    for (int64_t k = 0; ok && k < c->ncol + c->nrow; k++) {
        jm_rational *const a = weight_of(T, c, touched(T, c, k));
        if (!jm_rational_is_zero(a))
            ok = jm_rational_div(a, a, &c->by);
    }
    nearest_sides(T, c);
    for (int64_t k = q->flip; k < q->flip + q->nflip; k++)
        c->high[L->flip[k]] = !c->high[L->flip[k]];
    for (int64_t k = 0; q->lean != 0 && k < c->nrow; k++) {
        const int64_t i = c->row[k];
        if (!c->drop[i])
            continue;
        c->drop[i] = false;
        c->high[T->nc + i] = jm_rational_sign(&c->w[i]) == q->lean;
    }
    return ok;
}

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

static bool mir_aggregate(xtree *T, xround *c, bool *fit)
{
    *fit = true;
    jm_rational_set_zero(&c->rhs);
    for (int64_t k = 0; k < c->ncol + c->nrow; k++) {
        const int64_t v = touched(T, c, k);
        const jm_rational *const g = weight_of(T, c, v);
        if (jm_rational_is_zero(g))
            continue;
        if (!term_side(T, v, c->high[v], &c->b, fit))
            return false;
        if (!*fit)
            return true;
        if (!jm_rational_mul(&c->t, g, &c->b) ||
            !(v < T->nc ? jm_rational_sub(&c->rhs, &c->rhs, &c->t)
                        : jm_rational_add(&c->rhs, &c->rhs, &c->t)))
            return false;
    }
    return true;
}

static bool mir_combine(xtree *T, xround *c)
{
    const jm_mir_view V = view_of(T);
    const jaos_model *const lp = T->lp;
    jm_rational weight = {0};
    bool known = false;
    bool ok = jm_rational_mul(&c->rhs, &c->f0, &c->g0);
    for (int64_t k = 0; ok && k < c->ncol + c->nrow; k++) {
        const int64_t v = touched(T, c, k);
        if (jm_rational_is_zero(weight_of(T, c, v)) ||
            (v < T->nc ? jm_mir_fixed(&V, v) : c->drop[v - T->nc]))
            continue;
        ok = jm_rational_copy(&c->b, weight_of(T, c, v));
        if (v >= T->nc)
            jm_rational_neg(&c->b);
        ok = ok && mir_weight(c, &weight, &c->b, c->high[v], jm_mir_whole(&V, v)) &&
             term_side(T, v, c->high[v], &c->b, &known);
        if (!ok || jm_rational_is_zero(&weight))
            continue;
        if (c->high[v])
            jm_rational_neg(&weight);
        ok = jm_rational_mul(&c->t, &weight, &c->b) &&
             jm_rational_add(&c->rhs, &c->rhs, &c->t);
        if (v < T->nc) {
            ok = ok && jm_rational_add(&c->pi[v], &c->pi[v], &weight);
            continue;
        }
        const int64_t i = v - T->nc;
        for (int64_t q = lp->ar_start[i]; ok && q < lp->ar_start[i + 1]; q++) {
            jm_rational *const to = &c->pi[lp->ar_index[q]];
            ok = jm_rational_mul(&c->t, &T->a[T->home[q]], &weight) &&
                 jm_rational_add(to, to, &c->t);
        }
    }
    jm_rational_free(&weight);
    return ok;
}

static bool drop_fixed(xtree *T, xround *c)
{
    const jm_mir_view V = view_of(T);
    for (int64_t k = 0; k < c->ncol; k++) {
        const int64_t j = c->col[k];
        if (jm_rational_is_zero(&c->pi[j]) || !jm_mir_fixed(&V, j))
            continue;
        if (!side_value(T, &c->b, j, true) ||
            !jm_rational_mul(&c->u, &c->pi[j], &c->b) ||
            !jm_rational_sub(&c->rhs, &c->rhs, &c->u))
            return false;
        jm_rational_set_zero(&c->pi[j]);
    }
    return true;
}

static bool pay_for(xtree *T, xround *c, int64_t j, bool *fit)
{
    jm_rational_set_zero(&c->b);
    if ((c->p[j] != 0.0 && !jm_rational_from_double(&c->b, c->p[j])) ||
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

static double cut_depth(const xtree *T, const xround *c, double rhs)
{
    double act = 0.0, norm = 0.0;
    for (int64_t k = 0; k < c->ncol; k++) {
        const int64_t j = c->col[k];
        act += c->p[j] * T->lp->sol_col[j];
        norm += c->p[j] * c->p[j];
    }
    return norm > 0.0 ? (rhs - act) / sqrt(norm) : -1.0;
}

static bool mir_whole(xtree *T, xround *c, double *rhs, bool *fit)
{
    *fit = false;
    jm_rational_set_zero(&c->scale);
    for (int64_t k = 0; k < c->ncol; k++)
        if (!jm_rational_gcd(&c->scale, &c->pi[c->col[k]]))
            return false;
    if (jm_rational_is_zero(&c->scale))
        return true;
    bool whole = true;
    for (int64_t k = 0; k < c->ncol; k++) {
        const int64_t j = c->col[k];
        c->p[j] = 0.0;
        if (jm_rational_is_zero(&c->pi[j]))
            continue;
        if (!jm_rational_div(&c->t, &c->pi[j], &c->scale))
            return false;
        c->p[j] = jm_rational_to_double(&c->t);
        if (!(fabs(c->p[j]) <= EXACT_MIP_CUT_WHOLE))
            return true;
        whole = whole && T->integer[j];
    }
    const int64_t grid = T->m->cfg.exact_decimal ? EXACT_MIP_CUT_TENTHS
                                                 : EXACT_MIP_CUT_HALVES;
    double at = 0.0;
    bool exact = false;
    jm_rational_set_i64(&c->b, whole ? 1 : grid);
    if (!jm_rational_div(&c->t, &c->rhs, &c->scale) ||
        !jm_rational_mul(&c->u, &c->t, &c->b) ||
        !rational_floor(&c->u, &at, &exact))
        return false;
    if (!(fabs(at) < EXACT_MIP_LARGEST))
        return true;
    c->part = whole ? 1 : 0;
    c->whole = whole;
    *rhs = whole ? (exact ? at : at + 1.0) : at / (double)grid;
    *fit = whole;
    if (whole)
        return true;
    jm_rational_swap(&c->rhs, &c->t);
    *fit = read_below(T, c, &at);
    *rhs = fmin(*rhs, at);
    return true;
}

static bool mir_near(xtree *T, xround *c, double *rhs, bool *fit)
{
    const jm_mir_view V = view_of(T);
    double most = 0.0;
    bool whole = true;
    *fit = false;
    for (int64_t k = 0; k < c->ncol; k++)
        most = fmax(most, fabs(jm_rational_to_double(&c->pi[c->col[k]])));
    if (!(most > 0.0) || !isfinite(most))
        return true;
    const int e = EXACT_MIP_CUT_BITS - ilogb(most);
    if (!jm_rational_scale2(&c->rhs, e))
        return false;
    for (int64_t k = 0; k < c->ncol; k++) {
        const int64_t j = c->col[k];
        c->p[j] = 0.0;
        if (jm_rational_is_zero(&c->pi[j]))
            continue;
        if (!jm_rational_scale2(&c->pi[j], e))
            return false;
        bool paid = false;
        const double v = jm_rational_to_double(&c->pi[j]);
        const bool high = jm_mir_nearer_high(&V, j);
        c->p[j] = high ? floor(v) : ceil(v);
        if (!pay_for(T, c, j, &paid))
            return false;
        if (!paid) {
            c->p[j] += high ? 1.0 : -1.0;
            if (!pay_for(T, c, j, &paid))
                return false;
        }
        if (!paid)
            return true;
        whole = whole && (c->p[j] == 0.0 || T->integer[j]);
    }
    double at = 0.0;
    bool exact = false;
    if ((!whole && !jm_rational_scale2(&c->rhs, EXACT_MIP_CUT_BITS)) ||
        !rational_floor(&c->rhs, &at, &exact) || !(fabs(at) < EXACT_MIP_LARGEST))
        return true;
    *rhs = whole ? (exact ? at : at + 1.0) : scalbn(at, -EXACT_MIP_CUT_BITS);
    const int64_t part = T->m->cfg.exact_decimal ? 10000 : 8192;
    c->part = whole ? part : 0;
    c->whole = whole;
    for (int64_t k = 0; k < c->ncol; k++)
        c->p[c->col[k]] /= (double)part;
    jm_rational_set_i64(&c->b, part);
    jm_rational_set_i64(&c->scale, part);
    *fit = jm_rational_scale2(&c->scale, -e) &&
           jm_rational_from_double(&c->rhs, *rhs) &&
           jm_rational_div(&c->rhs, &c->rhs, &c->b) && read_below(T, c, rhs);
    return *fit;
}

static double side_at(const xtree *T, int64_t j, bool up)
{
    const double own = up ? T->lp->col_upper[j] : T->lp->col_lower[j];
    return isfinite(own) ? own : up ? T->implied_hi[j] : T->implied_lo[j];
}

static bool mir_grid(xtree *T, xround *c, double *rhs, bool *fit)
{
    const jaos_model *const lp = T->lp;
    const int64_t i = c->like - 1;
    const bool ten = T->m->cfg.exact_decimal;
    const int64_t part = ten ? 10 : 2;
    const double most = ten ? EXACT_MIP_GRID_TENTHS : EXACT_MIP_GRID_HALVES;
    int64_t grid = ten ? EXACT_MIP_CUT_TENTHS : EXACT_MIP_CUT_HALVES;
    *fit = false;
    jm_rational_set_zero(&c->scale);
    for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
        const int64_t j = lp->ar_index[k];
        const jm_rational *const a = &T->a[T->home[k]];
        if (T->integer[j] || !c->on[j] || jm_rational_is_zero(&c->pi[j]) ||
            jm_rational_is_zero(a))
            continue;
        if (!jm_rational_div(&c->scale, &c->pi[j], a))
            return false;
        break;
    }
    if (jm_rational_is_zero(&c->scale))
        return true;
    if (jm_rational_sign(&c->scale) < 0)
        jm_rational_neg(&c->scale);
    double top = fabs(jm_rational_to_double(&c->rhs));
    for (int64_t k = 0; k < c->ncol; k++)
        top = fmax(top, fabs(jm_rational_to_double(&c->pi[c->col[k]])));
    top /= jm_rational_to_double(&c->scale);
    if (!(top >= 0.0 && top * (double)grid < most))
        return true;
    while (top * (double)(grid * part) < most && (double)(grid * part) < most)
        grid *= part;
    jm_rational_set_i64(&c->by, grid);
    if (!jm_rational_div(&c->by, &c->by, &c->scale) ||
        !jm_rational_mul(&c->rhs, &c->rhs, &c->by))
        return false;
    for (int64_t k = 0; k < c->ncol; k++) {
        const int64_t j = c->col[k];
        c->p[j] = 0.0;
        if (jm_rational_is_zero(&c->pi[j]))
            continue;
        if (!jm_rational_mul(&c->pi[j], &c->pi[j], &c->by))
            return false;
        double at = 0.0;
        bool exact = false, paid = false;
        const bool high = !(fabs(side_at(T, j, false)) <= fabs(side_at(T, j, true)));
        if (!rational_floor(&c->pi[j], &at, &exact))
            return false;
        if (!(fabs(at) < most))
            return true;
        c->p[j] = exact || high ? at : at + 1.0;
        if (!pay_for(T, c, j, &paid))
            return false;
        if (!paid) {
            c->p[j] += high ? 1.0 : -1.0;
            if (!pay_for(T, c, j, &paid))
                return false;
        }
        if (!paid)
            return true;
    }
    double at = 0.0;
    bool exact = false;
    if (!rational_floor(&c->rhs, &at, &exact))
        return false;
    if (!(fabs(at) < most))
        return true;
    *rhs = at / (double)grid;
    for (int64_t k = 0; k < c->ncol; k++)
        c->p[c->col[k]] /= (double)grid;
    c->part = 0;
    c->whole = false;
    *fit = true;
    return true;
}

static bool mir_cut(xtree *T, xround *c, double *rhs, bool *fit)
{
    T->work += c->ncol + c->nrow;
    if (!mir_aggregate(T, c, fit))
        return false;
    if (!*fit)
        return true;
    *fit = false;
    if (!rational_part(&c->rhs, &c->f0) || jm_rational_is_zero(&c->f0))
        return true;
    jm_rational_set_i64(&c->g0, 1);
    if (!jm_rational_sub(&c->g0, &c->g0, &c->f0) || !mir_combine(T, c) ||
        !drop_fixed(T, c) || !mir_whole(T, c, rhs, fit))
        return false;
    if (!*fit && c->like > T->nr)
        return true;
    if (!*fit && !(c->like > 0 ? mir_grid(T, c, rhs, fit) : mir_near(T, c, rhs, fit)))
        return false;
    *fit = *fit && (c->like > 0 || cut_depth(T, c, *rhs) > EXACT_MIP_CUT_DEEP);
    return true;
}

static double cut_guess(const xtree *T, const double *w, double *g, double *pi)
{
    const jm_mir_view V = view_of(T);
    const jaos_model *const lp = T->lp;
    double beta = 0.0;
    for (int64_t v = 0; v < T->nc + T->nr; v++) {
        g[v] = v < T->nc ? 0.0 : -w[v - T->nc];
        for (int64_t k = v < T->nc ? lp->a_start[v] : 0;
             v < T->nc && k < lp->a_start[v + 1]; k++)
            g[v] += lp->a_value[k] * w[lp->a_index[k]];
        const double b = g[v] != 0.0
                             ? jm_mir_side(&V, v, jm_mir_nearer_high(&V, v)) : 0.0;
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
        if (jm_mir_fixed(&V, v)) {
            g[v] = 0.0;
            continue;
        }
        const bool high = jm_mir_nearer_high(&V, v);
        const double t = high ? -g[v] : g[v], f = t - floor(t);
        double q = !jm_mir_whole(&V, v) ? (t >= 0.0 ? t * g0 : -t * f0)
                                        : (f <= f0 ? f * g0 : (1.0 - f) * f0);
        q = high ? -q : q;
        rhs += q * jm_mir_side(&V, v, high);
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
    double depth;
    int64_t from;
} xcutrow;

static int deeper(const void *a, const void *b)
{
    const xcutrow *p = a, *q = b;
    if (p->depth != q->depth)
        return p->depth > q->depth ? -1 : 1;
    return (p->from > q->from) - (p->from < q->from);
}

static bool tableau_weights(const xtree *T, xround *c, double *w)
{
    double most = 0.0;
    for (int64_t i = 0; i < T->nr; i++)
        most = fmax(most, fabs(c->line[T->nc + i]));
    const bool ok = most > 0.0 && isfinite(most);
    const int e = ok ? EXACT_MIP_CUT_WEIGHT - ilogb(most) : 0;
    for (int64_t i = 0; ok && i < T->nr; i++)
        w[i] = scalbn(floor(scalbn(-c->line[T->nc + i], e) + 0.5), -e);
    memset(c->line, 0, (size_t)(T->nc + T->nr) * sizeof *c->line);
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
             jm_tableau_row(tb, p, c->line, c->mark) == JAOS_OK;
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

static void put_cut(const xtree *T, jm_text *t, xround *c, double rhs)
{
    jm_text_put(t, "cut ");
    put_rational(t, &c->scale);
    jm_text_put(t, " ");
    put_value(T, t, rhs);
    jm_text_put(t, " %" PRId64, c->part);
    for (int64_t k = 0; k < c->ncol; k++)
        if (c->p[c->col[k]] != 0.0) {
            jm_text_put(t, " %" PRId64 ":", c->col[k]);
            put_value(T, t, c->p[c->col[k]]);
        }
    jm_text_put(t, " =");
    for (int64_t k = 0; k < c->ncol + c->nrow; k++) {
        const int64_t v = touched(T, c, k);
        const bool drop = v >= T->nc && c->drop[v - T->nc];
        if ((!c->high[v] && !drop) || jm_rational_is_zero(weight_of(T, c, v)))
            continue;
        jm_text_put(t, v < T->nc ? " c" : drop ? " z" : " r");
        if (v < T->nc)
            jm_text_put(t, "%" PRId64, v);
        else
            put_row(T, t, v - T->nc);
    }
    int64_t twos = 0;
    bool dyadic = true;
    for (int64_t k = 0; k < c->nrow; k++) {
        const jm_rational *const w = &c->w[c->row[k]];
        if (jm_rational_is_zero(w))
            continue;
        const int64_t b = jm_nat_bits(&w->den) - 1;
        dyadic = dyadic && jm_nat_twos(&w->den) == b;
        twos = b > twos ? b : twos;
    }
    twos = dyadic ? twos : 0;
    jm_text_put(t, " = %" PRId64, twos);
    for (int64_t k = 0; k < c->nrow; k++) {
        const int64_t i = c->row[k];
        if (jm_rational_is_zero(&c->w[i]))
            continue;
        if (!jm_rational_copy(&c->t, &c->w[i]) || !jm_rational_scale2(&c->t, twos))
            t->bad = true;
        jm_text_put(t, " ");
        put_row(T, t, i);
        jm_text_put(t, ":");
        put_rational(t, &c->t);
    }
    jm_text_put(t, "\n");
}

static bool keep_record(xtree *T, jm_text *t, const int64_t *row, int64_t nrow,
                        bool cut)
{
    if (!T->raw_ids) {
        if (T->keep)
            jm_text_put(&T->log, "%s", t->s != nullptr ? t->s : "");
        return !T->log.bad && !t->bad;
    }
    if (!JM_GROW(T->record, T->record_cap, T->nrecord + 1))
        return false;
    xrecord *const r = &T->record[T->nrecord];
    *r = (xrecord){ .text = t->s, .needed = !cut, .cut = cut, .id = -1 };
    r->dep = jm_alloc_array(nrow + 1, sizeof *r->dep);
    if (t->bad || r->dep == nullptr) {
        free(r->dep);
        return false;
    }
    for (int64_t k = 0; k < nrow; k++)
        if (row[k] >= T->m->num_row)
            r->dep[r->ndep++] = T->cut_id[row[k] - T->m->num_row];
    *t = (jm_text){0};
    T->nrecord++;
    return true;
}

static bool records_write(xtree *T)
{
    const int64_t own = T->m->num_row;
    for (int64_t i = own; i < T->lp->num_row; i++)
        T->record[T->cut_id[i - own]].needed = true;
    for (int64_t k = T->nrecord - 1; k >= 0; k--)
        for (int64_t d = 0; T->record[k].needed && d < T->record[k].ndep; d++)
            T->record[T->record[k].dep[d]].needed = true;
    int64_t next = own;
    for (int64_t k = 0; k < T->nrecord; k++) {
        xrecord *const r = &T->record[k];
        if (!r->needed)
            continue;
        r->id = r->cut ? next++ : -1;
        for (char *s = r->text; s != nullptr && *s != '\0';) {
            const size_t n = strcspn(s, "#");
            jm_text_put(&T->log, "%.*s", (int)n, s);
            s += n;
            if (*s != '#')
                break;
            const long long id = strtoll(s + 1, &s, 10);
            jm_text_put(&T->log, "%" PRId64, T->record[id].id);
        }
    }
    for (int64_t i = own; i < T->lp->num_row; i++)
        T->cut_id[i - own] = T->record[T->cut_id[i - own]].id;
    T->raw_ids = false;
    T->nrow_log = next;
    return !T->log.bad;
}

static void records_free(xtree *T)
{
    for (int64_t k = 0; k < T->nrecord; k++) {
        free(T->record[k].text);
        free(T->record[k].dep);
    }
    free(T->record);
    T->record = nullptr;
    T->nrecord = T->record_cap = 0;
}

typedef struct {
    int64_t *start, *index;
    double *value, *lo, *up;
    bool *whole;
    int64_t n, nz;
    int64_t cap_s, cap_i, cap_v, cap_l, cap_u, cap_w;
} xrows;

static void rows_free(xrows *r)
{
    free(r->start);
    free(r->index);
    free(r->value);
    free(r->lo);
    free(r->up);
    free(r->whole);
}

static bool rows_take(xtree *T, xrows *r, xround *c, double rhs, jm_text *t)
{
    if (!JM_GROW(r->start, r->cap_s, r->n + 2) ||
        !JM_GROW(r->index, r->cap_i, r->nz + c->ncol) ||
        !JM_GROW(r->value, r->cap_v, r->nz + c->ncol) ||
        !JM_GROW(r->lo, r->cap_l, r->n + 1) ||
        !JM_GROW(r->up, r->cap_u, r->n + 1) ||
        !JM_GROW(r->whole, r->cap_w, r->n + 1))
        return false;
    r->start[0] = 0;
    for (int64_t k = 0; k < c->ncol; k++)
        if (c->p[c->col[k]] != 0.0) {
            r->index[r->nz] = c->col[k];
            r->value[r->nz++] = c->p[c->col[k]];
        }
    r->lo[r->n] = rhs;
    r->up[r->n] = INFINITY;
    r->whole[r->n] = c->whole && c->part == 1;
    r->start[++r->n] = r->nz;
    const bool ok = keep_record(T, t, c->row, c->nrow, true);
    jm_text_free(t);
    return ok;
}

static bool rows_cut(xtree *T, xrows *r, xround *c, double rhs)
{
    jm_text t = {0};
    if (T->keep)
        put_cut(T, &t, c, rhs);
    return rows_take(T, r, c, rhs, &t);
}

static bool rows_add(xtree *T, xrows *r)
{
    jaos_model *const lp = T->lp;
    const int64_t own = T->m->num_row, had = lp->num_row;
    if (r->n == 0)
        return true;
    if (!JM_GROW(T->cut_id, T->cut_cap, had - own + r->n) ||
        !JM_GROW(T->whole_row, T->whole_cap, had + r->n) ||
        jaos_add_rows(lp, r->n, r->lo, r->up, r->nz, r->start, r->index,
                      r->value) != JAOS_OK)
        return false;
    for (int64_t k = 0; k < r->n; k++) {
        T->cut_id[had - own + k] = T->raw_ids ? T->first_new + k : T->nrow_log++;
        T->whole_row[had + k] = r->whole[k];
    }
    return true;
}

static bool apart_enough(const jm_mir_list *L, const jm_mir_cut *q,
                         const int64_t *took, int64_t ntook, double *dense,
                         int64_t *work)
{
    bool ok = true;
    for (int64_t k = q->term; k < q->term + q->nterm; k++)
        dense[L->index[k]] = L->value[k];
    for (int64_t s = 0; ok && s < ntook; s++) {
        const jm_mir_cut *const p = &L->cut[took[s]];
        double d = 0.0;
        for (int64_t k = p->term; k < p->term + p->nterm; k++)
            d += dense[L->index[k]] * L->value[k];
        *work += p->nterm;
        ok = d <= EXACT_MIP_CUT_PARALLEL;
    }
    for (int64_t k = q->term; k < q->term + q->nterm; k++)
        dense[L->index[k]] = 0.0;
    return ok;
}

static bool mir_rows(xtree *T, xround *c, xrows *rows, int64_t most, bool local)
{
    jm_mir_view V = view_of(T);
    V.local = local;
    jm_mir_list L = {0};
    bool ok = jm_mir_separate(&V, &L, &T->work);
    xcutrow *const pick = jm_alloc_array(L.n + 1, sizeof *pick);
    int64_t *const took = jm_alloc_array(most, sizeof *took);
    double *const dense = jm_calloc_array(T->nc + 1, sizeof *dense);
    ok = ok && pick != nullptr && took != nullptr && dense != nullptr;
    for (int64_t k = 0; ok && k < L.n; k++)
        pick[k] = (xcutrow){ .depth = L.cut[k].depth, .from = k };
    if (ok && L.n > 0)
        qsort(pick, (size_t)L.n, sizeof *pick, deeper);
    int64_t n = 0;
    for (int64_t k = 0; ok && k < L.n && n < most && !limits_gone(T); k++) {
        const jm_mir_cut *const q = &L.cut[pick[k].from];
        double rhs = 0.0;
        bool fit = false;
        if (!apart_enough(&L, q, took, n, dense, &T->work) ||
            !take_recipe(T, c, &L, q, &fit) || !fit ||
            !mir_cut(T, c, &rhs, &fit) || !fit)
            continue;
        ok = rows_cut(T, rows, c, rhs);
        took[n++] = pick[k].from;
    }
    free(pick);
    free(took);
    free(dense);
    jm_mir_list_free(&L);
    return ok;
}

static bool gomory_rows(xtree *T, xround *c, xrows *rows)
{
    xcutrow *pick = nullptr;
    double *weights = nullptr;
    int64_t n = 0, took = 0;
    bool ok = cuts_guess(T, c, &pick, &weights, &n);
    for (int64_t k = 0; ok && k < n && took < EXACT_MIP_CUTS && !limits_gone(T);
         k++) {
        double rhs = 0.0;
        bool fit = false;
        if (!take_weights(T, c, weights + pick[k].from * T->nr) ||
            !mir_cut(T, c, &rhs, &fit) || !fit)
            continue;
        ok = rows_cut(T, rows, c, rhs);
        took++;
    }
    free(pick);
    free(weights);
    return ok;
}

static bool parity_entry(double v)
{
    return v == floor(v) && fabs(v) < EXACT_MIP_LARGEST;
}

static bool parity_row(const xtree *T, int64_t i)
{
    const jaos_model *const m = T->m;
    bool even = false;
    if (m->row_lower[i] != m->row_upper[i] || !parity_entry(m->row_lower[i]) ||
        (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0))
        return false;
    for (int64_t k = T->lp->ar_start[i]; k < T->lp->ar_start[i + 1]; k++) {
        const double a = T->lp->ar_value[k];
        if (!T->integer[T->lp->ar_index[k]] || !parity_entry(a))
            return false;
        even = even || fmod(a, 2.0) == 0.0;
    }
    return even;
}

static void parity_reduce(uint64_t *bits, int64_t rows, int64_t cols,
                          int64_t words, int64_t *work)
{
    int64_t rank = 0;
    for (int64_t c = 0; c < cols && rank < rows; c++) {
        const uint64_t mask = (uint64_t)1 << (c % 64);
        int64_t p = rank;
        while (p < rows && (bits[p * words + c / 64] & mask) == 0)
            p++;
        *work += p - rank + 1;
        if (p == rows)
            continue;
        for (int64_t q = 0; p != rank && q < words; q++) {
            const uint64_t s = bits[p * words + q];
            bits[p * words + q] = bits[rank * words + q];
            bits[rank * words + q] = s;
        }
        for (int64_t r = 0; r < rows; r++) {
            if (r == rank || (bits[r * words + c / 64] & mask) == 0)
                continue;
            for (int64_t q = 0; q < words; q++)
                bits[r * words + q] ^= bits[rank * words + q];
            *work += words;
        }
        rank++;
    }
}

static int64_t bits_set(const uint64_t *bits, int64_t from, int64_t to)
{
    int64_t n = 0;
    for (int64_t c = from; c < to; c++)
        n += bits[c / 64] >> (c % 64) & 1;
    return n;
}

static bool parity_build(xtree *T)
{
    const jaos_model *const lp = T->lp;
    int64_t *const row = jm_alloc_array(T->nr + 1, sizeof *row);
    int64_t *const at = jm_alloc_array(T->nc + 1, sizeof *at);
    uint64_t *bits = nullptr;
    int64_t n = 0, cols = 0;
    bool ok = row != nullptr && at != nullptr;
    for (int64_t j = 0; ok && j < T->nc; j++)
        at[j] = -1;
    for (int64_t i = 0; ok && i < T->m->num_row; i++)
        if (parity_row(T, i))
            row[n++] = i;
    T->work += T->nc + lp->num_nz;
    for (int64_t t = 0; ok && t < n; t++)
        for (int64_t k = lp->ar_start[row[t]]; k < lp->ar_start[row[t] + 1]; k++)
            if (fmod(lp->ar_value[k], 2.0) != 0.0 && at[lp->ar_index[k]] < 0)
                at[lp->ar_index[k]] = cols++;
    const int64_t words = (cols + n + 63) / 64;
    const double cost = (double)n * (double)words * (double)(n < cols ? n : cols);
    if (ok && n > 0 && cols > 0 &&
        cost <= EXACT_MIP_PARITY * (double)(lp->num_nz + T->nc + T->nr)) {
        bits = jm_calloc_array(n * words, sizeof *bits);
        ok = bits != nullptr;
        for (int64_t t = 0; ok && t < n; t++) {
            uint64_t *const b = &bits[t * words];
            b[(cols + t) / 64] |= (uint64_t)1 << ((cols + t) % 64);
            for (int64_t k = lp->ar_start[row[t]]; k < lp->ar_start[row[t] + 1]; k++)
                if (fmod(lp->ar_value[k], 2.0) != 0.0) {
                    const int64_t c = at[lp->ar_index[k]];
                    b[c / 64] ^= (uint64_t)1 << (c % 64);
                }
        }
        if (ok)
            parity_reduce(bits, n, cols, words, &T->work);
        for (int64_t t = 0; ok && t < n; t++) {
            const uint64_t *const b = &bits[t * words];
            const int64_t odd = bits_set(b, 0, cols);
            if (odd > 1)
                continue;
            const int64_t many = bits_set(b, cols, cols + n);
            ok = JM_GROW(T->parity, T->parity_cap, T->nparity + many + 1);
            if (!ok)
                break;
            T->parity[T->nparity++] = many;
            for (int64_t r = 0; r < n; r++)
                if (b[(cols + r) / 64] >> ((cols + r) % 64) & 1)
                    T->parity[T->nparity++] = row[r];
        }
    }
    free(row);
    free(at);
    free(bits);
    return ok;
}

static bool parity_rows(xtree *T, xround *c, xrows *rows)
{
    bool ok = true;
    for (int64_t p = 0; ok && p < T->nparity; p += T->parity[p] + 1) {
        double rhs = 0.0;
        bool fit = true;
        round_clear(c);
        for (int64_t k = 1; fit && k <= T->parity[p]; k++)
            fit = jm_rational_from_double(&c->by, 0.5) &&
                  round_add(T, c, T->parity[p + k], &c->by);
        nearest_sides(T, c);
        if (fit && mir_cut(T, c, &rhs, &fit) && fit)
            ok = rows_cut(T, rows, c, rhs);
    }
    return ok;
}

static bool point_in_row(xtree *T, xround *c, int64_t i, const jm_hull_cut *h,
                         const double *v, bool *inside)
{
    const jaos_model *const lp = T->lp;
    const double side[2] = {lp->row_lower[i], lp->row_upper[i]};
    double act = 0.0;
    for (int t = 0; t < h->n; t++)
        act += h->a[t] * v[t];
    const double near = EXACT_MIP_NEAR * (1.0 + fabs(act));
    *inside = act > side[0] + near && act < side[1] - near;
    if (*inside || act < side[0] - near || act > side[1] + near)
        return true;
    jm_rational_set_zero(&c->rhs);
    for (int t = 0; t < h->n; t++)
        if (!xmip_value(T, &c->t, h->a[t]) ||
            !jm_rational_from_double(&c->u, v[t]) ||
            !jm_rational_mul(&c->t, &c->t, &c->u) ||
            !jm_rational_add(&c->rhs, &c->rhs, &c->t))
            return false;
    *inside = true;
    for (int up = 0; up < 2; up++) {
        int cmp = 0;
        if (!isfinite(side[up]))
            continue;
        if (!xmip_value(T, &c->t, side[up]) ||
            !jm_rational_cmp_checked(&c->rhs, &c->t, &cmp))
            return false;
        *inside = *inside && (up ? cmp <= 0 : cmp >= 0);
    }
    return true;
}

static bool hull_rows(xtree *T, xround *c, xrows *rows)
{
    const jm_mir_view V = view_of(T);
    const jaos_model *const m = T->m;
    bool ok = true;
    T->hulls = 0;
    for (int64_t i = 0; ok && i < m->num_row; i++) {
        jm_hull_cut h = {0};
        if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
            continue;
        if (!jm_hull_separate(&V, i, &h, &T->work))
            return false;
        if (h.n == 0)
            continue;
        double v[JM_HULL_COLS], least = INFINITY;
        memcpy(v, h.lo, sizeof v);
        for (bool more = ok; ok && more; more = jm_hull_next(h.lo, h.hi, h.n, v)) {
            double q = 0.0;
            bool inside = false;
            for (int t = 0; t < h.n; t++)
                q += h.q[t] * v[t];
            if (q < least)
                ok = point_in_row(T, c, i, &h, v, &inside);
            least = inside ? q : least;
        }
        round_clear(c);
        c->whole = true;
        c->part = 1;
        for (int t = 0; t < h.n; t++) {
            c->on[h.col[t]] = true;
            c->col[c->ncol++] = h.col[t];
            c->p[h.col[t]] = h.q[t];
        }
        if (!ok || !(fabs(least) < EXACT_MIP_LARGEST) ||
            !(cut_depth(T, c, least) > EXACT_MIP_CUT_DEPTH))
            continue;
        jm_text t = {0};
        if (T->keep) {
            jm_text_put(&t, "hull %" PRId64 " %.0f", i, least);
            for (int k = 0; k < h.n; k++)
                if (h.q[k] != 0.0)
                    jm_text_put(&t, " %" PRId64 ":%.0f", h.col[k], h.q[k]);
            jm_text_put(&t, "\n");
        }
        ok = rows_take(T, rows, c, least, &t);
        T->hulls++;
    }
    return ok;
}

static bool cut_round(xtree *T, bool gomory, xrows *rows)
{
    xround c = {0};
    T->first_new = T->nrecord;
    const bool ok = jm_model_ensure_rowwise(T->lp) == JAOS_OK &&
                    round_make(T, &c) && parity_rows(T, &c, rows) &&
                    hull_rows(T, &c, rows) &&
                    mir_rows(T, &c, rows, EXACT_MIP_MIR_CUTS, false) &&
                    (!gomory || T->quadratic || !(T->have || T->cuts_only) ||
                     gomory_rows(T, &c, rows));
    round_free(T, &c);
    return ok;
}

static bool cut_slack(const xtree *T, int64_t i)
{
    const jaos_model *const lp = T->lp;
    if (!T->quadratic)
        return lp->sol_row_status[i] == JAOS_BASIS_BASIC;
    const double lo = lp->row_lower[i], up = lp->row_upper[i], at = lp->sol_row[i];
    return (!isfinite(lo) || at - lo > EXACT_MIP_FRACTION * (1.0 + fabs(lo))) &&
           (!isfinite(up) || up - at > EXACT_MIP_FRACTION * (1.0 + fabs(up)));
}

static bool rows_shed(xtree *T, const bool *out)
{
    jaos_model *const lp = T->lp;
    const int64_t own = T->m->num_row;
    if (lp->num_row == own)
        return true;
    int64_t *const gone = jm_alloc_array(lp->num_row - own, sizeof *gone);
    if (gone == nullptr)
        return false;
    int64_t n = 0, left = own;
    for (int64_t i = own; i < lp->num_row; i++) {
        if (out[i]) {
            gone[n++] = i;
            continue;
        }
        T->cut_id[left - own] = T->cut_id[i - own];
        T->whole_row[left++] = T->whole_row[i];
    }
    const bool ok = n == 0 || jaos_delete_rows(lp, n, gone) == JAOS_OK;
    free(gone);
    return ok;
}

static bool cuts_drop(xtree *T, bool all)
{
    const int64_t from = all ? T->m->num_row : T->pre_rows;
    if (T->lp->num_row <= from)
        return true;
    bool *const out = jm_calloc_array(T->lp->num_row, sizeof *out);
    if (out == nullptr)
        return false;
    for (int64_t i = from; i < T->lp->num_row; i++)
        out[i] = all || cut_slack(T, i);
    const bool ok = rows_shed(T, out);
    free(out);
    return ok;
}

static xnode node_relax(xtree *T, bool first)
{
    jaos_model *const lp = T->lp;
    T->ntight = 0;
    T->blind = false;
    if (limits_gone(T))
        return NODE_STOPPED;
    T->nodes += first;
    if (T->scout && ++T->scouted > EXACT_MIP_SCOUT)
        return NODE_CLOSED;
    for (int64_t j = 0; j < T->nc; j++)
        if (lp->col_lower[j] > lp->col_upper[j]) {
            put_leaf(T, "empty", nullptr, 1.0, 0);
            return NODE_CLOSED;
        }
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    T->closing = INFINITY;
    if (T->have && !T->feasibility) {
        const double best = jm_rational_to_double(&T->best);
        T->closing = best + EXACT_MIP_CUTOFF * (1.0 + fabs(best)) -
                     (T->has_grain ? jm_rational_to_double(&T->grain) : 0.0);
    }
    T->cutoff = T->depth > 0 && !T->quadratic ? T->closing : INFINITY;
    const int64_t before = T->work;
    if (node_solve(T) != JAOS_OK)
        return node_fail(T, "a node's linear program could not be solved");
    T->tree_work += T->work - before;
    T->tree_solves++;
    T->cutoff = INFINITY;
    if (lp->cutoff_hit) {
        bool shut = false;
        if (first)
            pseudo_learn(T, sigma * lp->stop_bound);
        if (lp->stop_duals_ok &&
            (!slope_at(T) || !quick_close(T, lp->sol_dual, sigma, &shut)))
            return node_fail(T, XMIP_NUMBER);
        if (shut) {
            T->by_bound++;
            return NODE_CLOSED;
        }
        if (node_solve(T) != JAOS_OK)
            return node_fail(T, "a node's linear program could not be solved");
    }
    if (lp->solve_status == JAOS_SOLVE_NUMERICAL_ERROR) {
        jaos_clear_basis(lp);
        if (node_solve(T) != JAOS_OK)
            return node_fail(T, "a node's linear program could not be solved");
    }
    if (T->scout && lp->solve_status != JAOS_SOLVE_UNBOUNDED)
        return NODE_CLOSED;
    if (lp->solve_status == JAOS_SOLVE_UNBOUNDED) {
        T->obj = T->depth > 0 ? T->path[T->depth - 1].obj : -INFINITY;
        const xnode r = node_unbounded(T);
        if (r != NODE_OPEN) {
            T->blind = r != NODE_CLOSED;
            return r;
        }
        if (T->scout)
            return costs_set(T, false) ? NODE_CLOSED
                                       : node_fail(T, "out of memory");
        if (node_solve(T) != JAOS_OK)
            return node_fail(T, "a node's linear program could not be solved");
    }
    const jm_rational *const cost = T->feasibility ? T->zero
                                    : T->quadratic ? T->slope : T->cost;
    jm_rational b = {0};
    bool finite = false, closed = false;
    xnode res = NODE_FAILED;

    switch (lp->solve_status) {
    case JAOS_SOLVE_INFEASIBLE:
        if (lp->farkas_ok && lp->sol_farkas != nullptr)
            for (int turn = 0; turn < 4 && !closed; turn++) {
                if (!dual_sum(T, lp->sol_farkas, turn % 2 == 0 ? 1.0 : -1.0,
                              turn < 2 ? EXACT_MIP_DUAL_BITS : 0, T->zero, &b,
                              nullptr, INFINITY, &finite)) {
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
    if (first)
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
        if (!root && !quick_close(T, lp->sol_dual, sigma, &closed)) {
            res = node_fail(T, XMIP_NUMBER);
            goto out;
        }
        if (closed) {
            T->by_bound++;
            res = NODE_CLOSED;
            goto out;
        }
        if (!dual_bound(T, lp->sol_dual, sigma, cost, &b, nullptr,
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
        }
        if ((root && !T->bounded) || (near && here >= best - EXACT_MIP_CLOSE * (1.0 + fabs(best)))) {
            res = node_exact(T);
            goto out;
        }
    }

    res = NODE_OPEN;
out:
    jm_rational_free(&b);
    return res;
}

static xnode node_branch(xtree *T)
{
    int64_t col = -1;
    if (!node_fix(T))
        return node_fail(T, XMIP_NUMBER);
    int64_t row = form_pick(T, true);
    if (row < 0 && T->ordered) {
        col = pseudo_pick(T, true);
        const xnode res = col < 0 ? structure_near(T) : NODE_CLOSED;
        if (res != NODE_CLOSED)
            return res;
    }
    if (row < 0 && col < 0)
        row = form_pick(T, false);
    if (row >= 0) {
        const double at = row_held(T, row);
        const xnode res = split_at(T, row, floor(at), at);
        T->kind = CUT_FORM;
        return res;
    }
    if (col < 0 && !probe_columns(T, &col))
        return node_fail(T, XMIP_NUMBER);
    col = col >= 0 ? col : pseudo_pick(T, false);
    const double at = col >= 0 ? col_held(T, col) : 0.0;
    const xnode res = col >= 0 ? split_at(T, col, floor(at), at)
                               : structure_near(T);
    if (res != NODE_CLOSED)
        return res;
    T->ntight = 0;
    return node_exact(T);
}

static bool local_pays(const xtree *T)
{
    if (T->feasibility || T->depth == 0)
        return false;
    return T->local_nodes < EXACT_MIP_LOCAL_TRIAL ||
           T->local_lift >= EXACT_MIP_LOCAL_PAYS * T->branch_lift ||
           (double)T->local_shut >= EXACT_MIP_LOCAL_PAYS * (double)T->local_nodes;
}

static bool local_cuts(xtree *T, int64_t *added)
{
    xround c = {0};
    xrows rows = {0};
    const bool ok = round_make(T, &c) &&
                    mir_rows(T, &c, &rows, EXACT_MIP_LOCAL_CUTS, true) &&
                    rows_add(T, &rows);
    *added = rows.n;
    round_free(T, &c);
    rows_free(&rows);
    return ok && (*added == 0 || matrix_tail(T));
}

static xnode node_process(xtree *T)
{
    const double above = T->depth > 0 ? T->path[T->depth - 1].obj : -INFINITY;
    xnode res = node_relax(T, true);
    if (res == NODE_OPEN && isfinite(above))
        T->branch_lift += fmax(T->obj - above, 0.0);
    if (res == NODE_OPEN && local_pays(T)) {
        T->local_nodes++;
        for (int r = 0; res == NODE_OPEN && r < EXACT_MIP_LOCAL_ROUNDS; r++) {
            const double was = T->obj;
            int64_t added = 0;
            if (!local_cuts(T, &added))
                return node_fail(T, "out of memory");
            if (added == 0)
                break;
            T->local_cuts += added;
            res = node_relax(T, false);
            T->local_shut += res == NODE_CLOSED;
            T->local_lift += res == NODE_OPEN ? fmax(T->obj - was, 0.0) : 0.0;
        }
    }
    return res == NODE_OPEN ? node_branch(T) : res;
}

static bool rows_back(xtree *T, const xframe *f)
{
    const int64_t n = T->nr - f->nr;
    T->nrow_log = f->nrow_log;
    if (n == 0)
        return true;
    int64_t *const gone = jm_alloc_array(n, sizeof *gone);
    for (int64_t k = 0; gone != nullptr && k < n; k++)
        gone[k] = f->nr + k;
    const bool ok = gone != nullptr && jaos_delete_rows(T->lp, n, gone) == JAOS_OK;
    free(gone);
    return ok && matrix_tail(T);
}

static bool child_set(xtree *T, const xframe *f, bool up)
{
    if (!rows_back(T, f) || !undo_to(T, f->mark))
        return false;
    if (f->based && f->second &&
        jaos_set_basis(T->lp, f->basis, f->basis + T->nc) != JAOS_OK)
        return false;
    const jaos_model *const m = T->m;
    if (f->kind == CUT_FORM)
        return row_set(T, f->who, up ? f->at + 1.0 : T->lp->row_lower[f->who],
                       up ? T->lp->row_upper[f->who] : f->at);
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
    if (T->depth == T->held)
        T->path[T->held++] = (xframe){0};
    xframe *const f = &T->path[T->depth];
    if (!JM_GROW(f->y, f->y_cap, T->nr + 1) ||
        !JM_GROW(f->basis, f->basis_cap, T->nc + T->nr + 1))
        return nullptr;
    T->depth++;
    f->nr = T->nr;
    f->nrow_log = T->nrow_log;
    f->based = !T->blind && T->lp->sol_basis_ok && T->lp->sol_col_status != nullptr;
    if (f->based && T->nc > 0)
        memcpy(f->basis, T->lp->sol_col_status, (size_t)T->nc * sizeof *f->basis);
    if (f->based && T->nr > 0)
        memcpy(f->basis + T->nc, T->lp->sol_row_status,
               (size_t)T->nr * sizeof *f->basis);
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
    const int64_t ny = y == nullptr ? 0 : T->blind ? f[-1].nr : T->nr;
    for (int64_t i = 0; i < T->nr; i++)
        f->y[i] = i < ny ? y[i] : 0.0;
    for (int64_t k = 0; k < T->ntight; k++)
        if (!col_set(T, T->tight[k].col, T->tight[k].lo, T->tight[k].hi))
            return nullptr;
    f->mark = T->nundo;
    if (T->logging) {
        if (T->ntight > 0)
            jm_text_put(&T->log, "%s", T->fix.s);
        static const char kinds[] = {'c', 'z', 's', 'r'};
        jm_text_put(&T->log, "split %c %" PRId64 " %" PRId64 " %c\n",
                    kinds[f->kind],
                    f->kind == CUT_FORM ? T->cut_id[f->who - T->m->num_row] : f->who,
                    (int64_t)f->at, f->up_first ? 'u' : 'd');
    }
    return f;
}

static bool open_bound(xtree *T, const double *y, jm_rational *least,
                       bool *known)
{
    const double sigma = T->m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    jm_rational b = {0}, off = {0};
    bool finite = false;
    bool ok = dual_sum(T, y, sigma, EXACT_MIP_DUAL_BITS, T->cost, &b, nullptr,
                       INFINITY, &finite) &&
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
    bool known = rows_back(T, &T->path[T->depth - 1]) &&
                 dual_sum(T, T->path[T->depth - 1].y, sigma,
                          EXACT_MIP_DUAL_BITS, T->cost, &least, nullptr, INFINITY,
                          &finite) &&
                 finite &&
                 xmip_value(T, &off, sigma * T->m->obj_offset) &&
                 jm_rational_add(&least, &least, &off);
    while (known && T->depth > 0) {
        const xframe *const f = &T->path[T->depth - 1];
        if (!f->second)
            known = child_set(T, f, !f->up_first) &&
                    open_bound(T, f->y, &least, &known);
        known = known && rows_back(T, f) && undo_to(T, f->mark);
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

static bool forms_put(xtree *T, const int64_t *form, int64_t n, int64_t held)
{
    const int64_t nc = T->nc, own = T->m->num_row, had = T->lp->num_row;
    xrows rows = {0};
    bool ok = true;
    for (int64_t k = 0; ok && k < n; k++) {
        const int64_t *const u = form + k * nc;
        ok = JM_GROW(rows.start, rows.cap_s, k + 2) &&
             JM_GROW(rows.index, rows.cap_i, rows.nz + nc) &&
             JM_GROW(rows.value, rows.cap_v, rows.nz + nc) &&
             JM_GROW(rows.lo, rows.cap_l, k + 1) &&
             JM_GROW(rows.up, rows.cap_u, k + 1);
        if (!ok)
            break;
        rows.start[0] = 0;
        rows.lo[k] = -INFINITY;
        rows.up[k] = INFINITY;
        if (T->keep)
            jm_text_put(&T->log, "form");
        for (int64_t j = 0; j < nc; j++) {
            if (u[j] == 0)
                continue;
            rows.index[rows.nz] = j;
            rows.value[rows.nz++] = (double)u[j];
            if (T->keep)
                jm_text_put(&T->log, " %" PRId64 ":%" PRId64, j, u[j]);
        }
        if (T->keep)
            jm_text_put(&T->log, "\n");
        rows.start[k + 1] = rows.nz;
        rows.n++;
    }
    const int64_t first = T->nform;
    xpseudo *const p = ok ? realloc(T->pseudo, (size_t)(nc + first + rows.n + 1) *
                                                   sizeof *p)
                          : nullptr;
    T->pseudo = p != nullptr ? p : T->pseudo;
    ok = ok && p != nullptr && JM_GROW(T->form_held, T->form_cap, first + n) &&
         JM_GROW(T->cut_id, T->cut_cap, had - own + rows.n) &&
         JM_GROW(T->whole_row, T->whole_cap, had + rows.n) &&
         jaos_add_rows(T->lp, rows.n, rows.lo, rows.up, rows.nz, rows.start,
                       rows.index, rows.value) == JAOS_OK;
    for (int64_t k = 0; ok && k < rows.n; k++) {
        p[nc + first + k] = (xpseudo){0};
        T->form_held[first + k] = k < held;
        T->cut_id[had - own + k] = T->nrow_log++;
        T->whole_row[had + k] = true;
    }
    T->form = had - first;
    T->nform = ok ? first + rows.n : 0;
    rows_free(&rows);
    return ok;
}

static bool open_way(const xtree *T, const xframe *f)
{
    if (f->kind != CUT_COLUMN)
        return false;
    return f->up_first != f->second ? !isfinite(T->m->col_upper[f->who])
                                    : !isfinite(T->m->col_lower[f->who]);
}

static bool form_known(const xtree *T, const int64_t *u)
{
    const jaos_model *const lp = T->lp;
    for (int64_t i = T->form; i < T->form + T->nform; i++) {
        int64_t same = 0, terms = 0;
        for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++)
            same += lp->ar_value[k] == (double)u[lp->ar_index[k]];
        for (int64_t j = 0; j < T->nc; j++)
            terms += u[j] != 0;
        if (same == terms && lp->ar_start[i + 1] - lp->ar_start[i] == terms)
            return true;
    }
    return false;
}

static bool open_forms(xtree *T, int64_t **form, int64_t *n, int64_t *held)
{
    double *const lo = jm_alloc_array(T->nc + 1, sizeof *lo);
    double *const hi = jm_alloc_array(T->nc + 1, sizeof *hi);
    const bool ok = lo != nullptr && hi != nullptr &&
                    jm_model_ensure_rowwise(T->lp) == JAOS_OK;
    *n = *held = 0;
    for (int64_t j = 0; ok && j < T->nc; j++) {
        const bool out = T->lp->col_lower[j] == 0.0 && T->lp->col_upper[j] == 0.0;
        lo[j] = out ? 0.0 : T->m->col_lower[j];
        hi[j] = out ? 0.0 : T->m->col_upper[j];
    }
    if (ok) {
        const jm_open_view V = { .m = T->lp, .nr = T->m->num_row,
                                 .integer = T->integer, .lo = lo, .hi = hi,
                                 .costed = T->have && !T->quadratic };
        int64_t first = 0;
        const int64_t got = jm_open_forms(&V, form, &first, &T->work);
        for (int64_t k = 0; k < got; k++)
            if (!form_known(T, *form + k * T->nc)) {
                memmove(*form + *n * T->nc, *form + k * T->nc,
                        (size_t)T->nc * sizeof **form);
                *held += k < first;
                ++*n;
            }
    }
    free(lo);
    free(hi);
    return ok;
}

static bool open_dive(const xtree *T)
{
    int64_t open = 0;
    if (T->depth < T->open_at || T->reforms >= EXACT_MIP_OPEN_FORMS)
        return false;
    for (int64_t k = 0; k < T->depth; k++)
        open += open_way(T, &T->path[k]);
    return open >= EXACT_MIP_OPEN_DEPTH;
}

static bool tree_again(xtree *T, xframe *root, int64_t *nlog)
{
    int64_t *form = nullptr, n = 0, held = 0;
    bool ok = open_forms(T, &form, &n, &held);
    if (ok && (n > 0 || !T->ordered)) {
        ok = rows_back(T, root) && undo_to(T, root->mark) &&
             (!T->feasibility || costs_set(T, false));
        T->depth = 0;
        T->reforms++;
        T->ordered = true;
        log_back(T, *nlog);
        ok = ok && (n == 0 || forms_put(T, form, n, held)) && matrix_read(T, false);
        root->nr = T->nr;
        root->nrow_log = T->nrow_log;
        *nlog = T->log.n;
        if (ok && !T->have && !T->sought)
            ok = point_search(T, false);
        T->sought = true;
        jm_log(T->m, JAOS_LOG_SUMMARY, "exact: a dive down columns with no bound "
               "starts the tree again with %lld integer combinations that have "
               "one", (long long)n);
    }
    T->open_at = 2 * T->depth;
    free(form);
    return ok;
}

static xnode tree_run(xtree *T)
{
    xframe root = { .nr = T->nr, .nrow_log = T->nrow_log, .mark = T->nundo };
    int64_t nlog = T->log.n;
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
            if (open_dive(T) && !tree_again(T, &root, &nlog))
                return node_fail(T, "out of memory");
            continue;
        }
        while (T->depth > 0 && T->path[T->depth - 1].second) {
            const xframe *const f = &T->path[--T->depth];
            if (!rows_back(T, f) || !undo_to(T, f->mark))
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

static bool scout(xtree *T)
{
    const int64_t nlog = T->log.n;
    if (T->quadratic || !undo_to(T, 0))
        return true;
    T->scout = true;
    const xnode n = tree_run(T);
    T->scout = false;
    if (!T->found) {
        T->logging = false;
        log_back(T, nlog);
    }
    return n != NODE_FAILED;
}

static bool root_fix(xtree *T)
{
    T->ntight = 0;
    if (!T->have)
        return true;
    if (!node_fix(T))
        return false;
    if (T->ntight == 0 || !T->keep)
        return true;
    int64_t *const row = jm_alloc_array(T->nr + 1, sizeof *row);
    bool ok = row != nullptr;
    int64_t n = 0;
    for (int64_t i = 0; ok && i < T->nr; i++)
        if (T->lp->sol_dual[i] != 0.0)
            row[n++] = i;
    ok = ok && keep_record(T, &T->fix, row, n, false);
    free(row);
    return ok;
}

static bool root_apply(xtree *T, xrows *rows, bool drop)
{
    bool ok = (!drop || cuts_drop(T, false)) && rows_add(T, rows);
    for (int64_t k = 0; ok && k < T->ntight; k++)
        ok = col_set(T, T->tight[k].col, T->tight[k].lo, T->tight[k].hi);
    T->ntight = 0;
    return ok && matrix_read(T, false);
}

static bool forms_add(xtree *T)
{
    const jaos_model *const m = T->m;
    return m->mip_nform == 0 || !T->have || T->quadratic ||
           forms_put(T, m->mip_form, m->mip_nform, m->mip_nform);
}

static bool root_solve(xtree *T)
{
    const int64_t limit = T->m->cfg.work_limit;
    const bool capped = limit <= 0 || limit - T->work > EXACT_MIP_HEAVY;
    if (capped)
        T->m->cfg.work_limit = T->work + EXACT_MIP_HEAVY;
    bool ok = node_solve(T) == JAOS_OK;
    T->m->cfg.work_limit = limit;
    T->lp->cfg.work_limit = limit;
    if (!ok || !capped || T->lp->solve_status != JAOS_SOLVE_WORK_LIMIT)
        return ok;
    jm_log(T->m, JAOS_LOG_DETAIL, "exact: the root's linear program stopped "
           "after %lld iterations from the incumbent's basis and starts again "
           "from none", (long long)T->lp->solve_iters);
    jaos_clear_basis(T->lp);
    ok = node_solve(T) == JAOS_OK;
    T->heavy = true;
    return ok;
}

typedef struct {
    int8_t *pack;
    int64_t *seen, *count, *owner;
    bool *over;
    int64_t stamp, cost, cap, over_cap;
    int64_t sides, lowered, excluded, idle;
} xpre;

static bool free_binary(const xtree *T, int64_t j)
{
    return T->integer[j] && T->lp->col_lower[j] == 0.0 &&
           T->lp->col_upper[j] == 1.0;
}

static bool has_side(const xtree *T, int64_t j, bool up)
{
    return isfinite(up ? T->lp->col_upper[j] : T->lp->col_lower[j]);
}

static double row_at_least(const xtree *T, int64_t i, double s, int64_t *open,
                           double *size)
{
    const jaos_model *const lp = T->lp;
    double least = 0.0;
    *open = 0;
    *size = 1.0;
    for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
        const double a = s * lp->ar_value[k];
        if (a == 0.0)
            continue;
        const double at = a * side_at(T, lp->ar_index[k], a < 0.0);
        if (!isfinite(at)) {
            (*open)++;
            continue;
        }
        least += at;
        *size += fabs(at);
    }
    return least;
}

static bool side_double(const xtree *T, const jm_rational *b, bool up, double *v)
{
    jm_rational r = {0};
    int cmp = 0;
    *v = jm_rational_to_double(b);
    bool ok = isfinite(*v);
    for (int turn = 0; ok && turn < 3; turn++) {
        ok = xmip_value(T, &r, *v) && jm_rational_cmp_checked(&r, b, &cmp);
        if (!ok || (up ? cmp >= 0 : cmp <= 0))
            break;
        *v = nextafter(*v, up ? INFINITY : -INFINITY);
    }
    jm_rational_free(&r);
    return ok && (up ? cmp >= 0 : cmp <= 0);
}

static bool term_reach(const xtree *T, int64_t i, bool upper, int64_t j,
                       int64_t one, jm_rational *b, bool *up, bool *known)
{
    const jaos_model *const lp = T->lp;
    jm_rational v = {0}, t = {0};
    int64_t own = -1;
    bool ok = xmip_value(T, b, upper ? lp->row_upper[i] : lp->row_lower[i]);
    *known = true;
    for (int64_t k = lp->ar_start[i]; ok && *known && k < lp->ar_start[i + 1]; k++) {
        const int64_t c = lp->ar_index[k];
        const jm_rational *const a = &T->a[T->home[k]];
        const bool high = (jm_rational_sign(a) < 0) == upper;
        if (c == j) {
            own = k;
            continue;
        }
        if (jm_rational_is_zero(a))
            continue;
        if (c == one) {
            ok = jm_rational_sub(b, b, a);
            continue;
        }
        *known = side_known(T, c, high);
        ok = !*known || (side_value(T, &v, c, high) && jm_rational_mul(&t, a, &v) &&
                         jm_rational_sub(b, b, &t));
    }
    *known = *known && own >= 0 && !jm_rational_is_zero(&T->a[T->home[own]]);
    if (ok && *known) {
        *up = (jm_rational_sign(&T->a[T->home[own]]) > 0) == upper;
        ok = jm_rational_div(b, b, &T->a[T->home[own]]);
    }
    jm_rational_free(&v);
    jm_rational_free(&t);
    return ok;
}

static bool pre_side(xtree *T, xpre *P, int64_t i, bool upper, int64_t j, bool *moved)
{
    jm_rational b = {0};
    bool up = false, known = false;
    double v = 0.0;
    if (!term_reach(T, i, upper, j, -1, &b, &up, &known) || !known) {
        jm_rational_free(&b);
        return true;
    }
    bool ok = T->integer[j] ? implied_side(T, j, &b, up, &v)
                            : side_double(T, &b, up, &v);
    jm_rational_free(&b);
    const double was = side_at(T, j, up);
    if (!ok || !isfinite(v) || (up ? v >= was : v <= was))
        return true;
    if (isfinite(up ? T->lp->col_upper[j] : T->lp->col_lower[j]))
        ok = col_set(T, j, up ? T->lp->col_lower[j] : v, up ? v : T->lp->col_upper[j]);
    else
        *(up ? &T->implied_hi[j] : &T->implied_lo[j]) = v;
    jm_text t = {0};
    if (T->keep) {
        jm_text_put(&t, "side %" PRId64 " %c ", j, up ? 'u' : 'l');
        put_value(T, &t, v);
        jm_text_put(&t, " ");
        put_row(T, &t, i);
        jm_text_put(&t, " %c\n", upper ? 'u' : 'l');
    }
    ok = ok && keep_record(T, &t, &i, 1, false);
    jm_text_free(&t);
    P->sides++;
    *moved = true;
    return ok;
}

static bool pre_row_sides(xtree *T, xpre *P, int64_t i, bool upper, bool *moved)
{
    const jaos_model *const lp = T->lp;
    const double s = upper ? -1.0 : 1.0;
    const double r = s * (upper ? lp->row_upper[i] : lp->row_lower[i]);
    int64_t open = 0, loose = 0;
    double size = 0.0;
    const double least = row_at_least(T, i, -s, &open, &size);
    if (open > 0)
        return true;
    for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++)
        loose += lp->col_lower[lp->ar_index[k]] < lp->col_upper[lp->ar_index[k]];
    for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
        const int64_t j = lp->ar_index[k];
        const double a = s * lp->ar_value[k], lo = side_at(T, j, false);
        const double hi = side_at(T, j, true);
        if (a == 0.0 || !(lo < hi) || (!T->integer[j] && loose > 1))
            continue;
        const double own = -a * (a > 0.0 ? hi : lo);
        const double b = (r + (least - own)) / a;
        const double was = a > 0.0 ? lo : hi;
        const double near = EXACT_MIP_NEAR * fmax(1.0, size / fabs(a));
        const double to = !T->integer[j] ? b
                          : a > 0.0 ? ceil(b - near) : floor(b + near);
        if (a > 0.0 ? to <= was : to >= was)
            continue;
        if (!pre_side(T, P, i, upper, j, moved))
            return false;
        if (side_at(T, j, false) > side_at(T, j, true))
            return true;
    }
    return true;
}

static bool box_crossed(const xtree *T)
{
    for (int64_t j = 0; j < T->nc; j++)
        if (side_at(T, j, false) > side_at(T, j, true))
            return true;
    return false;
}

static int8_t pack_sign(const xtree *T, int64_t i)
{
    const jaos_model *const lp = T->lp;
    double one = 0.0;
    int64_t n = 0;
    for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
        const int64_t j = lp->ar_index[k];
        const double v = lp->ar_value[k];
        if (v == 0.0 || (lp->col_lower[j] == 0.0 && lp->col_upper[j] == 0.0))
            continue;
        if (!free_binary(T, j) || (n > 0 && v != one))
            return 0;
        one = v;
        n++;
    }
    if (n < 2)
        return 0;
    if (one > 0.0)
        return lp->row_upper[i] == one ? 1 : 0;
    return lp->row_lower[i] == one ? -1 : 0;
}

static bool over_grow(xpre *P, int64_t n)
{
    const int64_t had = P->over_cap;
    if (!JM_GROW(P->over, P->over_cap, n))
        return false;
    for (int64_t i = had; i < P->over_cap; i++)
        P->over[i] = false;
    return true;
}

static bool pre_open(xtree *T, xpre *P)
{
    const jaos_model *const lp = T->lp;
    int64_t widest = 1;
    for (int64_t i = 0; i < T->nr; i++)
        widest = lp->ar_start[i + 1] - lp->ar_start[i] > widest
                     ? lp->ar_start[i + 1] - lp->ar_start[i] : widest;
    free(P->pack);
    free(P->seen);
    free(P->count);
    free(P->owner);
    P->pack = jm_calloc_array(T->nr + 1, sizeof *P->pack);
    P->seen = jm_calloc_array(T->nr + 1, sizeof *P->seen);
    P->count = jm_calloc_array(T->nr + 1, sizeof *P->count);
    P->owner = jm_alloc_array(widest, sizeof *P->owner);
    if (P->pack == nullptr || P->seen == nullptr || P->count == nullptr ||
        P->owner == nullptr || !over_grow(P, T->nr + 1))
        return false;
    P->stamp = P->cost = 0;
    P->cap = EXACT_MIP_PRE_COST * (lp->num_nz + 1);
    return true;
}

static void pre_free(xpre *P)
{
    free(P->pack);
    free(P->seen);
    free(P->count);
    free(P->owner);
    free(P->over);
}

static void count_packs(const xtree *T, xpre *P, int64_t j, int64_t but)
{
    const jaos_model *const lp = T->lp;
    P->cost += lp->a_start[j + 1] - lp->a_start[j];
    for (int64_t q = lp->a_start[j]; q < lp->a_start[j + 1]; q++) {
        const int64_t r = lp->a_index[q];
        if (r == but || P->pack[r] == 0)
            continue;
        if (P->seen[r] != P->stamp) {
            P->seen[r] = P->stamp;
            P->count[r] = 0;
        }
        P->count[r]++;
    }
}

static int64_t widest_pack(const xtree *T, const xpre *P, int64_t j)
{
    const jaos_model *const lp = T->lp;
    int64_t best = -1;
    for (int64_t q = lp->a_start[j]; q < lp->a_start[j + 1]; q++) {
        const int64_t r = lp->a_index[q];
        if (P->pack[r] != 0 && P->seen[r] == P->stamp && P->count[r] > 1 &&
            (best < 0 || P->count[r] > P->count[best]))
            best = r;
    }
    return best;
}

static void row_owners(const xtree *T, xpre *P, int64_t i)
{
    const jaos_model *const lp = T->lp;
    const int64_t b = lp->ar_start[i], e = lp->ar_start[i + 1];
    P->stamp++;
    for (int64_t k = b; k < e; k++)
        if (free_binary(T, lp->ar_index[k]))
            count_packs(T, P, lp->ar_index[k], i);
    for (int64_t k = b; k < e; k++)
        P->owner[k - b] = free_binary(T, lp->ar_index[k])
                              ? widest_pack(T, P, lp->ar_index[k]) : -1;
}

static double pack_entry(const xtree *T, int64_t r)
{
    const jaos_model *const lp = T->lp;
    for (int64_t k = lp->ar_start[r]; k < lp->ar_start[r + 1]; k++)
        if (lp->ar_value[k] != 0.0)
            return lp->ar_value[k];
    return 1.0;
}

static bool add_pack(xtree *T, xround *c, int64_t r, jm_rational *by)
{
    jm_rational one = {0};
    jm_rational_neg(by);
    const bool ok = xmip_value(T, &one, pack_entry(T, r)) &&
                    jm_rational_div(by, by, &one) && round_add(T, c, r, by);
    jm_rational_free(&one);
    return ok;
}

static void least_sides(const xtree *T, xround *c)
{
    for (int64_t k = 0; k < c->ncol + c->nrow; k++) {
        const int64_t v = touched(T, c, k);
        c->high[v] = jm_rational_sign(weight_of(T, c, v)) < 0;
        if (v >= T->nc)
            c->drop[v - T->nc] = false;
    }
}

static bool lower_entry(xtree *T, xround *c, xrows *rows, int64_t i, double s,
                        int64_t at, int64_t pack, int64_t most)
{
    const jaos_model *const lp = T->lp;
    const int64_t j = lp->ar_index[at];
    jm_rational by = {0};
    double rhs = 0.0;
    bool fit = false;
    round_clear(c);
    jm_rational_set_i64(&by, s > 0.0 ? 1 : -1);
    bool ok = round_add(T, c, i, &by);
    if (ok && most >= 0) {
        ok = jm_rational_copy(&by, &T->a[T->home[most]]);
        if (s < 0.0)
            jm_rational_neg(&by);
        ok = ok && add_pack(T, c, pack, &by);
    }
    ok = ok && !jm_rational_is_zero(&c->g[j]) && jm_rational_copy(&by, &c->g[j]);
    if (ok && jm_rational_sign(&by) < 0)
        jm_rational_neg(&by);
    for (int64_t k = 0; ok && k < c->ncol + c->nrow; k++) {
        jm_rational *const a = weight_of(T, c, touched(T, c, k));
        if (!jm_rational_is_zero(a))
            ok = jm_rational_div(a, a, &by);
    }
    least_sides(T, c);
    for (int64_t k = lp->ar_start[most >= 0 ? pack : 0];
         most >= 0 && k < lp->ar_start[pack + 1]; k++)
        if (lp->ar_index[k] != j)
            c->high[lp->ar_index[k]] = false;
    c->like = i + 1;
    ok = ok && mir_cut(T, c, &rhs, &fit) && fit;
    c->like = 0;
    jm_rational_free(&by);
    return !ok || rows_cut(T, rows, c, rhs);
}

static bool lower_row(xtree *T, xpre *P, xround *c, xrows *rows, int64_t i,
                      double s)
{
    const jaos_model *const lp = T->lp;
    const int64_t b = lp->ar_start[i], e = lp->ar_start[i + 1];
    const double r = s * (s > 0.0 ? lp->row_lower[i] : lp->row_upper[i]);
    int64_t open = 0, bins = 0, best = -1, most = -1;
    double size = 0.0, gain = EXACT_MIP_PRE_LOWER;
    bool wide = false;
    for (int64_t k = b; k < e; k++) {
        const int64_t j = lp->ar_index[k];
        bins += free_binary(T, j);
        wide = wide || (!T->integer[j] && side_at(T, j, false) < side_at(T, j, true));
    }
    P->cost += e - b;
    if (bins == 0 || !wide)
        return true;
    const double least = row_at_least(T, i, s, &open, &size);
    if (open > 0 || least >= r - EXACT_MIP_NEAR * size)
        return true;
    row_owners(T, P, i);
    for (int64_t k = b; k < e && P->cost < P->cap; k++) {
        const double a = s * lp->ar_value[k];
        if (a == 0.0 || !free_binary(T, lp->ar_index[k]))
            continue;
        const double rest = least - fmin(a, 0.0);
        const double d = a < 0.0 ? rest - r : rest + a - r;
        if (!(d > EXACT_MIP_NEAR * size))
            continue;
        int64_t top = -1;
        if (a < 0.0 && P->owner[k - b] >= 0) {
            P->cost += e - b;
            for (int64_t q = b; q < e; q++)
                if (q != k && P->owner[q - b] == P->owner[k - b] &&
                    s * lp->ar_value[q] > (top >= 0 ? s * lp->ar_value[top] : 0.0))
                    top = q;
        }
        const double w = top >= 0 ? s * lp->ar_value[top] : 0.0;
        const double share = (d + w) / (fabs(a) + w);
        if (share > gain) {
            gain = share;
            best = k;
            most = top;
        }
    }
    if (best < 0)
        return true;
    const int64_t n = rows->n;
    if (!lower_entry(T, c, rows, i, s, best, P->owner[best - b], most))
        return false;
    P->over[i] = rows->n > n;
    P->lowered += rows->n - n;
    return true;
}

static bool one_side(const xtree *T, int64_t i, double *s)
{
    const bool lo = isfinite(T->lp->row_lower[i]), up = isfinite(T->lp->row_upper[i]);
    *s = lo ? 1.0 : -1.0;
    return lo != up;
}

typedef struct {
    int64_t col, lit, row, group;
    double v;
    bool upper, end;
} xlit;

static int lit_order(const void *pa, const void *pb)
{
    const xlit *const p = pa, *const q = pb;
    if (p->col != q->col)
        return p->col < q->col ? -1 : 1;
    if (p->upper != q->upper)
        return p->upper ? 1 : -1;
    if (p->v != q->v)
        return (p->v < q->v) == p->upper ? -1 : 1;
    if (p->lit != q->lit)
        return p->lit < q->lit ? -1 : 1;
    return (p->row > q->row) - (p->row < q->row);
}

typedef struct {
    int64_t row, pack, lit;
    double d;
    int64_t last;
    bool upper;
} xjoin;

typedef struct {
    int64_t a, b;
} xpair;

typedef struct {
    xlit *lit;
    int64_t n, cap;
    xjoin *join;
    int64_t njoin, join_cap;
    xpair *pair;
    int64_t npair, pair_cap;
    int64_t *pick, pick_cap;
    xrows rows;
} xlits;

static bool row_lits(xtree *T, xpre *P, xlits *O, int64_t i, bool upper)
{
    const jaos_model *const lp = T->lp;
    const int64_t b = lp->ar_start[i], e = lp->ar_start[i + 1];
    const double s = upper ? -1.0 : 1.0;
    const double r = s * (upper ? lp->row_upper[i] : lp->row_lower[i]);
    int64_t open = 0;
    double size = 0.0;
    const double most = -row_at_least(T, i, -s, &open, &size);
    if (open > 0)
        return true;
    P->cost += e - b;
    for (int64_t q = b; q < e; q++) {
        const int64_t y = lp->ar_index[q];
        const double d = s * lp->ar_value[q];
        const double lo = side_at(T, y, false), hi = side_at(T, y, true);
        if (d == 0.0 || T->integer[y] || !isfinite(lo) || !isfinite(hi) || !(lo < hi))
            continue;
        P->cost += e - b;
        for (int64_t t = b; t < e && P->cost < P->cap; t++) {
            const double a = s * lp->ar_value[t];
            if (a == 0.0 || !free_binary(T, lp->ar_index[t]))
                continue;
            const double rest = most - d * (d > 0.0 ? hi : lo) - fmax(a, 0.0) + a;
            const double v = (r - rest) / d;
            const bool up = d < 0.0;
            const double near = EXACT_MIP_NEAR * (hi - lo);
            if (up ? v >= hi - near : v <= lo + near)
                continue;
            if (!JM_GROW(O->lit, O->cap, O->n + 1))
                return false;
            O->lit[O->n++] = (xlit){ .col = y, .lit = lp->ar_index[t], .row = i,
                                     .group = -1, .v = v, .upper = up,
                                     .end = upper };
        }
    }
    return true;
}

static double grid_floor(const xtree *T, double v)
{
    const double s = (double)(T->m->cfg.exact_decimal ? EXACT_MIP_CUT_TENTHS
                                                      : EXACT_MIP_CUT_HALVES);
    return floor(v * s) / s;
}

static bool lit_holds(const xtree *T, const xlit *l, const jm_rational *want,
                      bool *holds)
{
    jm_rational b = {0};
    bool up = false;
    int cmp = 0;
    bool ok = term_reach(T, l->row, l->end, l->col, l->lit, &b, &up, holds);
    *holds = *holds && up == l->upper;
    if (ok && *holds) {
        ok = jm_rational_cmp_checked(&b, want, &cmp);
        *holds = l->upper ? cmp <= 0 : cmp >= 0;
    }
    jm_rational_free(&b);
    return ok;
}

static bool join_make(xtree *T, xround *c, xlits *O, const xlit *l, int64_t n,
                      int64_t *out)
{
    const xlit *const z = &l[n - 1];
    const bool up = z->upper;
    const double sg = up ? -1.0 : 1.0, own = side_at(T, z->col, up);
    const double base = sg * grid_floor(T, sg * own);
    const double d = grid_floor(T, sg * (z->v - base) -
                                       EXACT_MIP_CUT_DEEP * EXACT_MIP_CUT_DEEP *
                                           (1.0 + fabs(z->v)));
    *out = -1;
    if (!(d > 0.0) || !(fabs(base) < 1e9) || !(d < 1e9))
        return true;
    jm_rational want = {0}, r = {0};
    int cmp = 0;
    bool holds = true;
    bool ok = xmip_value(T, &want, base) && side_value(T, &r, z->col, up) &&
              jm_rational_cmp_checked(&want, &r, &cmp);
    holds = up ? cmp >= 0 : cmp <= 0;
    ok = ok && xmip_value(T, &r, sg * d) && jm_rational_add(&want, &want, &r);
    round_clear(c);
    jm_text t = {0};
    if (T->keep) {
        jm_text_put(&t, "join %" PRId64 " %c ", z->col, up ? 'u' : 'l');
        put_value(T, &t, base);
        jm_text_put(&t, " ");
        put_value(T, &t, d);
        jm_text_put(&t, " =");
    }
    c->on[z->col] = true;
    c->col[c->ncol++] = z->col;
    c->p[z->col] = sg;
    int64_t took = 0;
    for (int64_t k = 0; ok && holds && k < n; k++) {
        if (l[k].group != z->group)
            continue;
        ok = lit_holds(T, &l[k], &want, &holds);
        if (!ok || !holds)
            break;
        took++;
        c->on[l[k].lit] = true;
        c->col[c->ncol++] = l[k].lit;
        c->p[l[k].lit] = -d;
        if (!c->ron[l[k].row]) {
            c->ron[l[k].row] = true;
            c->row[c->nrow++] = l[k].row;
        }
        if (T->keep) {
            jm_text_put(&t, " %" PRId64 ":", l[k].lit);
            put_row(T, &t, l[k].row);
            jm_text_put(&t, ":%c", l[k].end ? 'u' : 'l');
        }
    }
    if (ok && holds && took > 1) {
        if (T->keep) {
            jm_text_put(&t, " = ");
            put_row(T, &t, z->group);
            jm_text_put(&t, " %c", pack_entry(T, z->group) > 0.0 ? 'u' : 'l');
        }
        if (!c->ron[z->group]) {
            c->ron[z->group] = true;
            c->row[c->nrow++] = z->group;
        }
    }
    if (T->keep)
        jm_text_put(&t, "\n");
    if (ok && holds) {
        c->whole = false;
        c->part = 0;
        *out = O->rows.n;
        ok = rows_take(T, &O->rows, c, sg * base, &t);
    }
    jm_text_free(&t);
    jm_rational_free(&want);
    jm_rational_free(&r);
    if (!ok || !holds)
        return ok;
    if (!JM_GROW(O->join, O->join_cap, O->njoin + 1))
        return false;
    O->join[O->njoin++] = (xjoin){ .row = *out, .pack = took > 1 ? z->group : -1,
                                   .lit = z->lit, .d = d, .last = z - O->lit,
                                   .upper = up };
    return true;
}

static bool join_of(xtree *T, xround *c, xlits *O, const xlit *l, int64_t n,
                    int64_t *at)
{
    for (int64_t k = O->njoin - 1; k >= 0; k--)
        if (O->join[k].last == &l[n - 1] - O->lit) {
            *at = k;
            return true;
        }
    int64_t row = -1;
    const bool ok = join_make(T, c, O, l, n, &row);
    *at = row >= 0 ? O->njoin - 1 : -1;
    return ok;
}

static bool exclude(xtree *T, xpre *P, xround *c, xlits *O, const xlit *low,
                    int64_t nlow, const xlit *up, int64_t nup)
{
    int64_t n = 0, most = 0, a = -1, b = -1;
    P->stamp++;
    if (!JM_GROW(O->pick, O->pick_cap, nlow + nup))
        return false;
    for (int side = 0; side < 2; side++) {
        const xlit *const l = side == 0 ? low : up;
        const int64_t e = side == 0 ? nlow : nup;
        for (int64_t k = 0; k < e; k++) {
            if (l[k].group != l[e - 1].group)
                continue;
            for (int64_t q = 0; side == 1 && q < n; q++)
                if (O->pick[q] == l[k].lit)
                    return true;
            O->pick[n++] = l[k].lit;
            P->cost += n;
            count_packs(T, P, l[k].lit, -1);
            const int64_t w = widest_pack(T, P, l[k].lit);
            most = w >= 0 && P->count[w] > most ? P->count[w] : most;
        }
    }
    if (most >= n || O->npair >= T->m->num_row)
        return true;
    if (!join_of(T, c, O, low, nlow, &a) || !join_of(T, c, O, up, nup, &b))
        return false;
    if (a < 0 || b < 0)
        return true;
    if (!JM_GROW(O->pair, O->pair_cap, O->npair + 1))
        return false;
    O->pair[O->npair++] = (xpair){ .a = a, .b = b };
    return true;
}

static int64_t lits_once(xlit *l, int64_t n, bool *used)
{
    int64_t w = 0;
    for (int64_t k = 0; k < n; k++)
        if (!used[l[k].lit]) {
            used[l[k].lit] = true;
            l[w++] = l[k];
        }
    for (int64_t k = 0; k < w; k++)
        used[l[k].lit] = false;
    return w;
}

static void lit_groups(const xtree *T, xpre *P, xlit *l, int64_t n)
{
    P->stamp++;
    for (int64_t k = 0; k < n; k++)
        count_packs(T, P, l[k].lit, -1);
    for (int64_t k = 0; k < n; k++) {
        const int64_t r = widest_pack(T, P, l[k].lit);
        l[k].group = r >= 0 ? r : -1 - l[k].lit;
    }
}

static bool column_lits(xtree *T, xpre *P, xround *c, xlits *O, xlit *low,
                        int64_t nlow, xlit *up, int64_t nup)
{
    lit_groups(T, P, low, nlow);
    lit_groups(T, P, up, nup);
    const double near = EXACT_MIP_NEAR * (side_at(T, low->col, true) -
                                          side_at(T, low->col, false));
    for (int64_t t = 0; t < nlow; t++) {
        int64_t next = t + 1;
        while (next < nlow && low[next].group != low[t].group)
            next++;
        for (int64_t q = 0; q < nup && up[q].v < low[t].v - near; q++) {
            int64_t first = 0, end = q;
            while (up[first].group != up[q].group)
                first++;
            P->cost += first + 1;
            if (P->cost >= P->cap)
                return true;
            if (first != q)
                continue;
            for (int64_t u = q; u < nup && up[u].v < low[t].v - near; u++)
                if (up[u].group == up[q].group)
                    end = u;
            if (next < nlow && up[end].v < low[next].v - near)
                continue;
            if (!exclude(T, P, c, O, low, t + 1, up, end + 1))
                return false;
        }
    }
    return true;
}

static bool pair_cut(xtree *T, xround *c, xrows *rows, const xjoin *a,
                     const xjoin *b, int64_t had)
{
    jm_rational scale = {0}, by = {0}, d = {0};
    const xjoin *const two[] = {a, b};
    double rhs = 0.0;
    bool fit = false;
    round_clear(c);
    jm_rational_set_i64(&scale, 3);
    bool ok = xmip_value(T, &d, fmax(a->d, b->d));
    jm_rational_set_i64(&by, 4);
    ok = ok && jm_rational_mul(&d, &d, &by) && jm_rational_div(&scale, &scale, &d);
    for (int k = 0; ok && k < 2; k++)
        ok = round_add(T, c, had + two[k]->row, &scale);
    for (int k = 0; ok && k < 2; k++) {
        if (two[k]->pack < 0)
            continue;
        jm_rational_set_i64(&by, 1);
        ok = xmip_value(T, &d, two[k]->d) && jm_rational_mul(&d, &d, &scale) &&
             jm_rational_sub(&by, &by, &d) && add_pack(T, c, two[k]->pack, &by);
    }
    least_sides(T, c);
    for (int64_t k = 0; k < c->ncol; k++)
        c->high[c->col[k]] = false;
    for (int k = 0; k < 2; k++)
        if (two[k]->pack < 0)
            c->high[two[k]->lit] = true;
    c->like = T->nr + 1;
    ok = ok && mir_cut(T, c, &rhs, &fit) && fit;
    c->like = 0;
    jm_rational_free(&scale);
    jm_rational_free(&by);
    jm_rational_free(&d);
    return !ok || rows_cut(T, rows, c, rhs);
}

static bool pre_exclude(xtree *T, xpre *P)
{
    const jaos_model *const lp = T->lp;
    xlits O = {0};
    xround c = {0};
    xrows cuts = {0};
    const int64_t had = T->nr;
    bool *const used = jm_calloc_array(T->nc + 1, sizeof *used);
    bool ok = used != nullptr && pre_open(T, P) && round_make(T, &c);
    for (int64_t i = 0; ok && i < T->nr; i++)
        P->pack[i] = pack_sign(T, i);
    for (int64_t i = 0; ok && i < T->nr && P->cost < P->cap; i++)
        if (!P->over[i])
            ok = (!isfinite(lp->row_lower[i]) || row_lits(T, P, &O, i, false)) &&
                 (!isfinite(lp->row_upper[i]) || row_lits(T, P, &O, i, true));
    if (ok && O.n > 1)
        qsort(O.lit, (size_t)O.n, sizeof *O.lit, lit_order);
    T->first_new = T->nrecord;
    for (int64_t b = 0; ok && b < O.n && P->cost < P->cap && !limits_gone(T);) {
        int64_t mid = b, e = b;
        for (; e < O.n && O.lit[e].col == O.lit[b].col; e++)
            mid += !O.lit[e].upper;
        if (mid > b && mid < e) {
            const int64_t nlow = lits_once(O.lit + b, mid - b, used);
            const int64_t nup = lits_once(O.lit + mid, e - mid, used);
            ok = column_lits(T, P, &c, &O, O.lit + b, nlow, O.lit + mid, nup);
        }
        b = e;
    }
    T->work += P->cost;
    round_free(T, &c);
    c = (xround){0};
    ok = ok && rows_add(T, &O.rows) && (O.rows.n == 0 || matrix_read(T, false)) &&
         pre_open(T, P) && round_make(T, &c);
    for (int64_t k = 0; ok && k < O.rows.n; k++)
        P->over[had + k] = true;
    T->first_new = T->nrecord;
    for (int64_t k = 0; ok && k < O.npair; k++)
        ok = pair_cut(T, &c, &cuts, &O.join[O.pair[k].a], &O.join[O.pair[k].b], had);
    P->excluded = cuts.n;
    round_free(T, &c);
    ok = ok && rows_add(T, &cuts) && (cuts.n == 0 || matrix_read(T, false));
    rows_free(&O.rows);
    rows_free(&cuts);
    free(O.lit);
    free(O.join);
    free(O.pair);
    free(O.pick);
    free(used);
    return ok;
}

static bool side_idle(const xtree *T, int64_t i, bool upper, bool *idle)
{
    const jaos_model *const lp = T->lp;
    const double end = upper ? lp->row_upper[i] : lp->row_lower[i];
    const double s = upper ? -1.0 : 1.0;
    int64_t open = 0;
    double size = 0.0;
    *idle = true;
    if (!isfinite(end))
        return true;
    const double least = row_at_least(T, i, s, &open, &size);
    *idle = open == 0 && least >= s * end - EXACT_MIP_NEAR * size;
    for (int64_t k = lp->ar_start[i]; *idle && k < lp->ar_start[i + 1]; k++)
        *idle = lp->ar_value[k] == 0.0 ||
                has_side(T, lp->ar_index[k], (lp->ar_value[k] > 0.0) == upper);
    if (!*idle)
        return true;
    jm_rational sum = {0}, v = {0}, t = {0};
    bool ok = xmip_value(T, &sum, end);
    jm_rational_neg(&sum);
    for (int64_t k = lp->ar_start[i]; ok && k < lp->ar_start[i + 1]; k++) {
        const jm_rational *const a = &T->a[T->home[k]];
        if (jm_rational_is_zero(a))
            continue;
        ok = side_value(T, &v, lp->ar_index[k], (jm_rational_sign(a) > 0) == upper) &&
             jm_rational_mul(&t, a, &v) && jm_rational_add(&sum, &sum, &t);
    }
    *idle = upper ? jm_rational_sign(&sum) <= 0 : jm_rational_sign(&sum) >= 0;
    jm_rational_free(&sum);
    jm_rational_free(&v);
    jm_rational_free(&t);
    return ok;
}

static bool pre_shed(xtree *T, xpre *P)
{
    const jaos_model *const m = T->m;
    const int64_t own = m->num_row;
    bool *const gone = jm_calloc_array(T->nr + 1, sizeof *gone);
    bool ok = gone != nullptr && over_grow(P, T->nr + 1);
    for (int64_t i = 0; ok && i < T->nr; i++) {
        bool lo = false, up = false;
        gone[i] = i >= own && P->over[i];
        if (gone[i] || (i < own && m->row_ind_col != nullptr && m->row_ind_col[i] >= 0) ||
            (!isfinite(T->lp->row_lower[i]) && !isfinite(T->lp->row_upper[i])))
            continue;
        ok = side_idle(T, i, false, &lo) && (!lo || side_idle(T, i, true, &up));
        if (!ok || !lo || !up)
            continue;
        P->idle++;
        gone[i] = i >= own;
        ok = i >= own || row_set(T, i, -INFINITY, INFINITY);
    }
    ok = ok && rows_shed(T, gone) && matrix_read(T, false);
    free(gone);
    return ok;
}

static bool pre_lower(xtree *T, xpre *P, int64_t *added)
{
    xround c = {0};
    xrows rows = {0};
    double s = 1.0;
    bool ok = pre_open(T, P) && round_make(T, &c);
    for (int64_t i = 0; ok && i < T->nr; i++)
        P->pack[i] = pack_sign(T, i);
    T->first_new = T->nrecord;
    for (int64_t i = 0; ok && i < T->nr && P->cost < P->cap && !limits_gone(T); i++)
        if (!P->over[i] && P->pack[i] == 0 && one_side(T, i, &s))
            ok = lower_row(T, P, &c, &rows, i, s);
    T->work += P->cost;
    *added = rows.n;
    round_free(T, &c);
    ok = ok && rows_add(T, &rows) && (rows.n == 0 || matrix_read(T, false));
    rows_free(&rows);
    return ok;
}

static bool pre_own(xtree *T, int64_t i)
{
    const jaos_model *const lp = T->lp;
    if (lp->ar_start[i + 1] != lp->ar_start[i] + 1)
        return true;
    const int64_t j = lp->ar_index[lp->ar_start[i]];
    double to[2] = {lp->col_lower[j], lp->col_upper[j]};
    bool any = false;
    for (int up = 0; up < 2; up++) {
        const double v = side_at(T, j, up == 1);
        if (has_side(T, j, up == 1) || !isfinite(v))
            continue;
        to[up] = T->m->cfg.exact_decimal ? nextafter(v, up ? INFINITY : -INFINITY) : v;
        any = true;
    }
    if (!any || !(to[0] <= to[1]))
        return true;
    T->implied_lo[j] = -INFINITY;
    T->implied_hi[j] = INFINITY;
    return col_set(T, j, to[0], to[1]);
}

static bool pre_undo(xtree *T, int64_t mark, int64_t nrecord, const double *implied)
{
    const int64_t own = T->m->num_row;
    bool *const gone = jm_alloc_array(T->nr + 1, sizeof *gone);
    if (gone == nullptr)
        return false;
    for (int64_t i = 0; i < T->nr; i++)
        gone[i] = i >= own;
    const bool ok = rows_shed(T, gone) && undo_to(T, mark) && matrix_read(T, false);
    free(gone);
    memcpy(T->implied_lo, implied, (size_t)T->nc * sizeof *implied);
    memcpy(T->implied_hi, implied + T->nc, (size_t)T->nc * sizeof *implied);
    while (T->nrecord > nrecord) {
        T->nrecord--;
        free(T->record[T->nrecord].text);
        free(T->record[T->nrecord].dep);
    }
    return ok;
}

static bool pre_solve(xtree *T)
{
    jaos_model *const lp = T->lp;
    const int64_t mark = T->nundo, nrecord = T->nrecord;
    double *const implied = jm_alloc_array(2 * T->nc + 1, sizeof *implied);
    xpre P = {0};
    bool ok = implied != nullptr && jm_model_ensure_rowwise(lp) == JAOS_OK;
    bool moved = true;
    if (ok) {
        memcpy(implied, T->implied_lo, (size_t)T->nc * sizeof *implied);
        memcpy(implied + T->nc, T->implied_hi, (size_t)T->nc * sizeof *implied);
    }
    for (int64_t i = 0; ok && i < T->nr; i++)
        ok = pre_own(T, i);
    for (int pass = 0; ok && moved && pass < EXACT_MIP_PRE_PASSES && !limits_gone(T);
         pass++) {
        int64_t added = 0;
        moved = false;
        ok = pre_open(T, &P);
        T->work += lp->num_nz;
        for (int64_t i = 0; ok && i < T->nr; i++)
            if (!P.over[i])
                ok = (!isfinite(lp->row_lower[i]) ||
                      pre_row_sides(T, &P, i, false, &moved)) &&
                     (!isfinite(lp->row_upper[i]) ||
                      pre_row_sides(T, &P, i, true, &moved));
        if (box_crossed(T))
            break;
        ok = ok && pre_lower(T, &P, &added);
        moved = moved || added > 0;
    }
    const bool crossed = box_crossed(T);
    if (ok && !crossed && !limits_gone(T))
        ok = pre_exclude(T, &P) && (P.lowered + P.excluded == 0 || pre_shed(T, &P));
    const bool pays = crossed || P.lowered + P.excluded > 0;
    if (ok && !pays)
        ok = pre_undo(T, mark, nrecord, implied);
    free(implied);
    T->pre_rows = lp->num_row;
    if (ok && pays)
        jm_log(T->m, JAOS_LOG_SUMMARY, "exact: presolve over the rationals: %lld "
               "sides moved, %lld coefficients lowered, %lld rows of binaries that "
               "exclude each other added and %lld rows the bounds imply dropped",
               (long long)P.sides, (long long)P.lowered, (long long)P.excluded,
               (long long)P.idle);
    pre_free(&P);
    return ok;
}

static bool root_cuts(xtree *T)
{
    jaos_model *const lp = T->lp;
    T->raw_ids = true;
    if (!pre_solve(T) || !root_solve(T))
        return false;
    const int64_t root_work = jaos_work_units(lp);
    const double before = lp->objective;
    double last = before;
    int idle = 0;
    bool ok = true;
    if (jm_model_ensure_rowwise(lp) != JAOS_OK || !parity_build(T))
        return false;
    for (int r = 0; ok && r < EXACT_MIP_MIR_ROUNDS && !limits_gone(T); r++) {
        if (lp->solve_status != JAOS_SOLVE_OPTIMAL ||
            (!lp->sol_basis_ok && !T->quadratic))
            break;
        xrows rows = {0};
        ok = cut_round(T, r < EXACT_MIP_CUT_ROUNDS, &rows) && root_fix(T);
        const bool more = rows.n > 0 || T->ntight > 0;
        const int64_t added = rows.n, fixed = T->ntight;
        T->recut = true;
        ok = ok && (!more || (root_apply(T, &rows, idle == 0) && node_solve(T) == JAOS_OK));
        T->recut = false;
        rows_free(&rows);
        if (!ok || !more || lp->solve_status != JAOS_SOLVE_OPTIMAL)
            break;
        jm_log(T->m, JAOS_LOG_DETAIL, "exact: root round %d, %lld new cuts, %lld "
               "bounds fixed, relaxation %.15g over %lld rows", r + 1,
               (long long)added, (long long)fixed, lp->objective,
               (long long)lp->num_row);
        const double step = fabs(lp->objective - last);
        idle = step < EXACT_MIP_MIR_STALL * (1.0 + fabs(last)) ? idle + 1 : 0;
        last = lp->objective;
        const bool hulls = r < EXACT_MIP_HULL_ROUNDS &&
                           T->hulls * EXACT_MIP_HULL_KEEP >= T->m->num_row;
        if (root_work > EXACT_MIP_HEAVY && jaos_work_units(lp) > root_work)
            break;
        if (idle >= EXACT_MIP_MIR_IDLE && r + 1 >= EXACT_MIP_CUT_ROUNDS && !hulls)
            break;
    }
    if (!ok || (lp->solve_status == JAOS_SOLVE_OPTIMAL && !cuts_drop(T, false)))
        return false;
    T->cuts = lp->num_row - T->m->num_row;
    jm_log(T->m, JAOS_LOG_SUMMARY, "exact: root relaxation %.15g, %.15g after "
           "%lld cuts proved over the rationals, %lld kept", before, last,
           (long long)T->nrecord, (long long)T->cuts);
    ok = records_write(T);
    records_free(T);
    return ok && forms_add(T) && matrix_read(T, false);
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
    T->pre_rows = T->nr;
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
    c->node_solve = c->node_keep = true;
    c->log_cb = nullptr;
    c->progress_cb = m->cfg.progress_cb;
    c->progress_user = m->cfg.progress_user;

    const int64_t nc = T->nc > 0 ? T->nc : 1, nr = T->nr > 0 ? T->nr : 1;
    T->cost = calloc((size_t)nc, sizeof *T->cost);
    T->zero = calloc((size_t)nc, sizeof *T->zero);
    T->whole_row = jm_alloc_array(nr, sizeof *T->whole_row);
    T->whole_cap = nr;
    T->cutoff = T->closing = INFINITY;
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
    for (int64_t j = 0; m->mip_pseudo != nullptr && j < T->nc; j++)
        for (int up = 0; up < 2; up++) {
            const double n = m->mip_pseudo[(2 + up) * T->nc + j];
            if (!(n > 0.0))
                continue;
            const double seen = fmin(n, EXACT_MIP_PRIOR);
            T->pseudo[j].gain[up] = m->mip_pseudo[up * T->nc + j] / n * seen;
            T->pseudo[j].seen[up] = (int64_t)seen;
        }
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
    for (int64_t k = 0; k < T->held; k++) {
        free(T->path[k].y);
        free(T->path[k].basis);
    }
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
    free(T->home);
    free(T->col_end);
    quick_free(&T->quick);
    free(T->parity);
    free(T->form_held);
    records_free(T);
    jm_text_free(&T->log);
    jm_text_free(&T->fix);
    jm_text_free(&T->where);
    jm_text_free(&T->ray);
    jaos_model_free(T->lp);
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
    T->nform = 0;
    if (!cuts_drop(T, true) || !matrix_read(T, false) ||
        !undo_to(T, 0) || !hold_structure(T, T->point, 0.0) || node_solve(T) != JAOS_OK ||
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
    xtree T = { .t0 = jm_monotonic_seconds(), .cuts_only = true };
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
    m->cfg.mip_keep_pseudo = true;
    jaos_status st = jm_branch_and_bound(m);
    m->cfg.mip_keep_pseudo = false;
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
        (void)(undo_to(&T, 0) && point_take(&T, m->mip_inc_x));
    if (found == JAOS_SOLVE_UNBOUNDED && !scout(&T)) {
        st = exact_mip_fail(m, T.why);
        goto out;
    }
    n = T.found                          ? NODE_CLOSED
        : undo_to(&T, 0) && root_cuts(&T) ? tree_run(&T)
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
