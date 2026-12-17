/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr int64_t QP_PIVOT_CAP = 100000;
constexpr int64_t QP_WORK = (int64_t)1 << 40;
constexpr double QP_NEAR = 1e-6;
constexpr int QP_REST_BITS = 20;
constexpr int QP_DRIFT_BITS = 12;
constexpr double QP_TIE = 1e-9;
constexpr double QP_LIFT = 0x1p-10;

typedef enum {
    AT_FREE = 0,
    AT_LOW,
    AT_HIGH,
    AT_REST,
} place;

typedef struct {
    jaos_model *m;
    int64_t nc, nr, nv, k;
    double sigma;
    bool decimal;
    int64_t *gstart, *gindex, *qend;
    double *gvalue;
    place *at;
    double *rest, *wide;
    bool *high_side;
    bool keep_duals;
    int64_t kept;
    int64_t *pos, *var;
    jm_dixon *D;
    jm_rational *scale, *rhs, *fixed, *val, *drift, *push;
    jm_ratvec z, w, part;
    jm_ratsum sum;
    int64_t work, pivots;
    const char *why;
} xqp;

static const char QP_NUMBER[] = "a number in the proof outgrew the limb budget";
static const char QP_MEMORY[] = "out of memory";
static const char QP_NO_POINT[] = "the model is infeasible over the rationals";
static const char QP_NO_END[] = "the model is unbounded over the rationals";

static bool gone(xqp *X, const char *why)
{
    X->why = why;
    return false;
}

static double low_of(const xqp *X, int64_t v)
{
    return v < X->nc ? X->m->col_lower[v] : X->m->row_lower[v - X->nc];
}

static double high_of(const xqp *X, int64_t v)
{
    return v < X->nc ? X->m->col_upper[v] : X->m->row_upper[v - X->nc];
}

static bool in_system(const xqp *X, int64_t v)
{
    return v < X->nc ? X->at[v] == AT_FREE : X->at[v] == AT_LOW || X->at[v] == AT_HIGH;
}

static int64_t line_of(const xqp *X, int64_t v, const int64_t **index,
                       const double **value)
{
    if (v < X->nc) {
        *index = X->gindex + X->gstart[v];
        *value = X->gvalue + X->gstart[v];
        return X->gstart[v + 1] - X->gstart[v];
    }
    const int64_t i = v - X->nc, from = X->m->ar_start[i];
    *index = X->m->ar_index + from;
    *value = X->m->ar_value + from;
    return X->m->ar_start[i + 1] - from;
}

static bool lines_build(xqp *X)
{
    const jaos_model *const m = X->m;
    const int64_t nc = X->nc;
    int64_t *const at = jm_calloc_array(nc + 1, sizeof *at);
    X->gstart = jm_calloc_array(nc + 1, sizeof *X->gstart);
    X->qend = jm_calloc_array(nc + 1, sizeof *X->qend);
    X->gindex = jm_alloc_array(nc + 2 * m->q_nz + m->num_nz + 1, sizeof *X->gindex);
    X->gvalue = jm_alloc_array(nc + 2 * m->q_nz + m->num_nz + 1, sizeof *X->gvalue);
    if (!at || !X->gstart || !X->qend || !X->gindex || !X->gvalue) {
        free(at);
        return gone(X, QP_MEMORY);
    }
    for (int64_t j = 0; j < nc; j++)
        X->gstart[j + 1] = 1 + m->a_start[j + 1] - m->a_start[j];
    for (int64_t j = 0; m->q_start != nullptr && j < nc; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
            X->gstart[j + 1]++;
            X->gstart[m->q_index[p] + 1]++;
        }
    for (int64_t j = 0; j < nc; j++) {
        X->gstart[j + 1] += X->gstart[j];
        at[j] = X->gstart[j];
        X->gindex[at[j]] = j;
        X->gvalue[at[j]++] = m->col_quad != nullptr ? X->sigma * m->col_quad[j] : 0.0;
    }
    for (int64_t j = 0; m->q_start != nullptr && j < nc; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
            const int64_t i = m->q_index[p];
            X->gindex[at[j]] = i;
            X->gvalue[at[j]++] = X->sigma * m->q_value[p];
            X->gindex[at[i]] = j;
            X->gvalue[at[i]++] = X->sigma * m->q_value[p];
        }
    for (int64_t j = 0; j < nc; j++) {
        X->qend[j] = at[j];
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            X->gindex[at[j]] = nc + m->a_index[p];
            X->gvalue[at[j]++] = -m->a_value[p];
        }
    }
    free(at);
    return true;
}

static void guess(xqp *X)
{
    const jaos_model *const m = X->m;
    for (int64_t v = 0; v < X->nv; v++) {
        const bool row = v >= X->nc;
        const int64_t i = v - X->nc;
        const double lo = low_of(X, v), hi = high_of(X, v);
        const double x = row ? m->sol_row[i] : m->sol_col[v];
        const double d = X->sigma * (row ? m->sol_dual[i] : m->sol_redcost[v]);
        const double down = isfinite(lo) ? fmax(x - lo, 0.0) : INFINITY;
        const double up = isfinite(hi) ? fmax(hi - x, 0.0) : INFINITY;
        const bool low = down <= up;
        const double gap = low ? down : up, size = 1.0 + fabs(low ? lo : hi);
        const double push = low ? d : -d;
        if (lo == hi)
            X->at[v] = AT_LOW;
        else if (gap <= QP_NEAR * size && push > 0.0 && gap <= push)
            X->at[v] = low ? AT_LOW : AT_HIGH;
        else if (gap == 0.0 && (!row || push > 0.0))
            X->at[v] = low ? AT_LOW : AT_HIGH;
        else
            X->at[v] = AT_FREE;
    }
}

static void list_system(xqp *X)
{
    X->k = 0;
    for (int64_t v = 0; v < X->nv; v++) {
        X->pos[v] = -1;
        if (in_system(X, v)) {
            X->pos[v] = X->k;
            X->var[X->k++] = v;
        }
    }
}

typedef struct {
    int64_t *start, *row;
    jm_bigint *v;
    const jm_bigint **at;
    int64_t n;
} matrix;

static void matrix_free(matrix *M)
{
    for (int64_t e = 0; M->v != nullptr && e < M->n; e++)
        jm_bigint_free(&M->v[e]);
    free(M->start);
    free(M->row);
    free(M->v);
    free(M->at);
    *M = (matrix){0};
}

static bool matrix_build(xqp *X, matrix *M)
{
    int64_t nnz = 0, most = 0;
    for (int64_t t = 0; t < X->k; t++) {
        const int64_t *index;
        const double *value;
        const int64_t n = line_of(X, X->var[t], &index, &value);
        nnz += n;
        most = n > most ? n : most;
    }
    M->n = nnz;
    M->start = jm_calloc_array(X->k + 1, sizeof *M->start);
    M->row = jm_alloc_array(nnz + 1, sizeof *M->row);
    M->v = jm_calloc_array(nnz + 1, sizeof *M->v);
    M->at = jm_alloc_array(nnz + 1, sizeof *M->at);
    jm_rational *const r = jm_calloc_array(most + 1, sizeof *r);
    jm_nat den = {0};
    bool ok = M->start && M->row && M->v && M->at && r;
    if (!ok)
        X->why = QP_MEMORY;
    int64_t e = 0;
    for (int64_t t = 0; ok && t < X->k; t++) {
        const int64_t *index;
        const double *value;
        const int64_t n = line_of(X, X->var[t], &index, &value), from = e;
        for (int64_t p = 0; ok && p < n; p++)
            if (value[p] != 0.0 && X->pos[index[p]] >= 0) {
                M->row[e] = X->pos[index[p]];
                ok = jm_rational_from_value(&r[e - from], value[p], X->decimal);
                e++;
            }
        ok = ok && jm_common_den(r, e - from, &den);
        for (int64_t q = from; ok && q < e; q++) {
            ok = jm_over_den(&r[q - from], &den, &M->v[q]);
            M->at[q] = &M->v[q];
        }
        if (ok) {
            jm_rational_set_i64(&X->scale[t], 1);
            ok = jm_nat_copy(&X->scale[t].num.mag, &den);
        }
        M->start[t + 1] = e;
        if (!ok)
            X->why = QP_NUMBER;
    }
    jm_rational_free_array(r, r != nullptr ? most : 0);
    jm_nat_free(&den);
    return ok;
}

static double short_rest(double x)
{
    if (x == 0.0 || !isfinite(x))
        return 0.0;
    const int e = QP_REST_BITS - ilogb(x);
    return scalbn(floor(scalbn(x, e) + 0.5), -e);
}

static bool thin_system(xqp *X, const matrix *M)
{
    bool *const keep = jm_calloc_array(X->k + 1, sizeof *keep);
    const bool ok = keep != nullptr &&
                    jm_dixon_independent(X->k, M->start, M->row, M->at, keep);
    bool any = false;
    for (int64_t t = 0; ok && t < X->k; t++) {
        const int64_t v = X->var[t];
        if (keep[t])
            continue;
        any = true;
        if (v >= X->nc) {
            const double y = X->sigma * X->m->sol_dual[v - X->nc];
            const bool high = X->at[v] == AT_HIGH, fixed = low_of(X, v) == high_of(X, v);
            X->rest[v] = short_rest(y);
            X->high_side[v] = high;
            const bool keeps = X->keep_duals && X->rest[v] != 0.0 &&
                               (fixed || (y < 0.0) == high);
            X->at[v] = keeps ? AT_REST : AT_FREE;
            X->kept += keeps;
            continue;
        }
        const double x = X->m->sol_col[v], lo = low_of(X, v), hi = high_of(X, v);
        const double r = short_rest(x);
        X->at[v] = r <= lo ? AT_LOW : r >= hi ? AT_HIGH : AT_REST;
        X->rest[v] = r;
    }
    free(keep);
    return any || gone(X, ok ? "the optimality system is singular" : QP_MEMORY);
}

static bool factor_system(xqp *X, bool thin)
{
    jm_dixon_free(X->D);
    X->D = nullptr;
    for (int turn = 0; turn < 3; turn++) {
        list_system(X);
        if (X->k == 0)
            return true;
        matrix M = {0};
        bool ok = matrix_build(X, &M);
        if (ok)
            X->D = jm_dixon_new(X->k, M.start, M.row, M.at);
        if (ok && X->D == nullptr)
            ok = thin ? thin_system(X, &M)
                      : gone(X, "the optimality system turned singular");
        matrix_free(&M);
        if (!ok || X->D != nullptr)
            return ok;
    }
    return gone(X, "the optimality system is singular");
}

static bool join(xqp *X)
{
    jm_bigint t = {0};
    const bool alone = jm_nat_is_one(&X->w.den);
    bool ok = jm_nat_mul(&X->z.den, &X->part.den, &X->w.den);
    for (int64_t v = 0; ok && v < X->nv; v++) {
        const int64_t p = X->pos[v];
        if (p >= 0 && alone) {
            jm_bigint_swap(&X->z.v[v], &X->part.v[p]);
            continue;
        }
        const jm_bigint *const from = p >= 0 ? &X->part.v[p] : &X->w.v[v];
        t.sign = 1;
        ok = jm_bigint_is_zero(from) ||
             jm_nat_copy(&t.mag, p >= 0 ? &X->w.den : &X->part.den);
        if (ok && jm_bigint_is_zero(from))
            jm_bigint_set_zero(&X->z.v[v]);
        else
            ok = ok && jm_bigint_mul(&X->z.v[v], from, &t);
        if (p >= 0)
            jm_bigint_free(&X->part.v[p]);
    }
    jm_bigint_free(&t);
    jm_ratvec_free(&X->part);
    return ok || gone(X, QP_NUMBER);
}

typedef enum {
    DATA_TRUE = 0,
    DATA_DRIFT,
    DATA_UNIT,
} data;

static bool side_of(const xqp *X, int64_t v, data which, int64_t unit,
                    jm_rational *out)
{
    const bool col = v < X->nc;
    if (which == DATA_UNIT) {
        jm_rational_set_i64(out, v == unit);
        return true;
    }
    if (which == DATA_TRUE)
        return jm_rational_from_value(
            out, col ? -X->sigma * X->m->col_cost[v]
                     : X->at[v] == AT_HIGH ? high_of(X, v) : low_of(X, v), X->decimal);
    if (!col)
        return jm_rational_from_double(out, X->at[v] == AT_HIGH ? X->wide[v]
                                                                : -X->wide[v]);
    if (!jm_rational_copy(out, &X->push[v]))
        return false;
    jm_rational_neg(out);
    return true;
}

static bool solve_with(xqp *X, data which, int64_t unit)
{
    if (!jm_ratvec_set(&X->w, X->fixed, X->nv))
        return gone(X, QP_NUMBER);
    jm_ratvec_free(&X->z);
    X->z.n = X->nv;
    X->z.v = jm_calloc_array(X->nv + 1, sizeof *X->z.v);
    if (X->z.v == nullptr)
        return gone(X, QP_MEMORY);
    jm_ratvec_free(&X->part);
    jm_nat_set_u64(&X->part.den, 1);
    jm_rational plus = {0};
    bool ok = true;
    for (int64_t t = 0; ok && t < X->k; t++) {
        const int64_t v = X->var[t], *index;
        const double *value;
        const int64_t n = line_of(X, v, &index, &value);
        ok = side_of(X, v, which, unit, &plus) &&
             jm_ratvec_dot(&X->w, n, index, value, X->decimal, &plus, true, &X->sum,
                           &X->rhs[t]) &&
             jm_rational_reduce(&X->rhs[t]) &&
             jm_rational_mul(&X->rhs[t], &X->rhs[t], &X->scale[t]);
    }
    jm_rational_free(&plus);
    if (!ok)
        return gone(X, QP_NUMBER);
    if (X->k > 0) {
        const jm_dixon_end end = jm_dixon_over(X->D, true, X->rhs,
                                               jm_exact_work(QP_WORK), jm_exact_bytes(),
                                               &X->part, &X->work);
        if (end != JM_DIXON_DONE)
            return gone(X, end == JM_DIXON_WORK
                               ? "the optimality system reached its work budget; raise exact_memory"
                           : end == JM_DIXON_BYTES
                               ? "the optimality system outgrew its memory budget; raise exact_memory"
                               : QP_NUMBER);
    }
    return join(X);
}

static bool reading(xqp *X, int64_t v, const jm_rational *plus, jm_rational *out)
{
    const int64_t *index;
    const double *value;
    if (X->pos[v] >= 0) {
        if (!jm_rational_from_bigint(out, &X->z.v[v]) ||
            !jm_nat_copy(&out->den, &X->z.den))
            return gone(X, QP_NUMBER);
        if (jm_rational_is_zero(out))
            jm_rational_set_zero(out);
        return true;
    }
    const int64_t n = line_of(X, v, &index, &value);
    return jm_ratvec_dot(&X->z, n, index, value, X->decimal, plus, false, &X->sum,
                         out) || gone(X, QP_NUMBER);
}

static bool set_fixed(xqp *X, data which)
{
    for (int64_t v = 0; v < X->nv; v++) {
        jm_rational *const to = &X->fixed[v];
        jm_rational_set_zero(to);
        if (v >= X->nc) {
            if (which == DATA_DRIFT && X->at[v] == AT_FREE) {
                if (!jm_rational_copy(to, &X->push[v]))
                    return gone(X, QP_NUMBER);
                jm_rational_neg(to);
            } else if (which == DATA_TRUE && X->at[v] == AT_REST) {
                if (!jm_rational_from_double(to, X->rest[v]))
                    return gone(X, QP_NUMBER);
            }
            continue;
        }
        if (X->at[v] == AT_FREE || (which == DATA_DRIFT && X->at[v] == AT_REST))
            continue;
        const double x = which == DATA_DRIFT
                             ? (X->at[v] == AT_HIGH ? X->wide[v] : -X->wide[v])
                         : X->at[v] == AT_LOW  ? low_of(X, v)
                         : X->at[v] == AT_HIGH ? high_of(X, v) : X->rest[v];
        if (!isfinite(x))
            return gone(X, "a column rests on an infinite bound");
        if (!jm_rational_from_value(to, x, X->decimal && which == DATA_TRUE &&
                                               X->at[v] != AT_REST))
            return gone(X, QP_NUMBER);
    }
    return true;
}

static bool true_value(xqp *X, int64_t v, jm_rational *c, jm_rational *out)
{
    const bool cost = v < X->nc && X->pos[v] < 0;
    if (cost && !jm_rational_from_value(c, X->sigma * X->m->col_cost[v], X->decimal))
        return gone(X, QP_NUMBER);
    return reading(X, v, cost ? c : nullptr, out);
}

static bool read_values(xqp *X, data which, jm_rational *out)
{
    jm_rational c = {0}, t = {0};
    bool ok = true;
    for (int64_t v = 0; ok && v < X->nv; v++) {
        const bool cost = v < X->nc && X->pos[v] < 0;
        if (cost)
            ok = which == DATA_TRUE
                     ? jm_rational_from_value(&c, X->sigma * X->m->col_cost[v],
                                              X->decimal)
                     : jm_rational_copy(&c, &X->push[v]);
        ok = ok && reading(X, v, cost ? &c : nullptr, &out[v]);
        if (ok && which == DATA_DRIFT && v >= X->nc && X->at[v] != AT_FREE &&
            !jm_rational_is_zero(&X->push[v])) {
            ok = jm_rational_add(&t, &out[v], &X->push[v]);
            jm_rational_swap(&t, &out[v]);
        }
    }
    jm_rational_free(&c);
    jm_rational_free(&t);
    return ok || (X->why != nullptr ? false : gone(X, QP_NUMBER));
}

static bool point(xqp *X, data which, jm_rational *out)
{
    return set_fixed(X, which) && solve_with(X, which, -1) && read_values(X, which, out);
}

static bool slack(xqp *X, int64_t v, bool high, jm_rational *s0, jm_rational *s1)
{
    jm_rational b = {0};
    bool ok = true;
    if (X->at[v] == AT_REST && v >= X->nc) {
        jm_rational_set_zero(s1);
        ok = jm_rational_from_value(&b, X->high_side[v] ? high_of(X, v) : low_of(X, v),
                                    X->decimal) &&
             jm_rational_sub(s0, &X->val[v], &b);
    } else if (X->at[v] != AT_FREE) {
        ok = jm_rational_copy(s0, &X->val[v]) && jm_rational_copy(s1, &X->drift[v]);
    } else {
        ok = jm_rational_from_value(&b, high ? high_of(X, v) : low_of(X, v),
                                    X->decimal) &&
             jm_rational_sub(s0, &X->val[v], &b) &&
             jm_rational_from_double(&b, high ? -X->wide[v] : X->wide[v]) &&
             jm_rational_add(s1, &X->drift[v], &b);
    }
    if (high) {
        jm_rational_neg(s0);
        jm_rational_neg(s1);
    }
    jm_rational_free(&b);
    return ok || gone(X, QP_NUMBER);
}

static bool has_slack(const xqp *X, int64_t v, bool high)
{
    if (X->at[v] == AT_FREE)
        return isfinite(high ? high_of(X, v) : low_of(X, v));
    if (X->at[v] == AT_REST)
        return true;
    if (low_of(X, v) == high_of(X, v))
        return false;
    return (X->at[v] == AT_HIGH) == high;
}

static double short_above(double x)
{
    const int e = QP_DRIFT_BITS - ilogb(x);
    return scalbn(ceil(scalbn(x, e)), -e);
}

static double spread(int64_t v)
{
    uint64_t h = (uint64_t)v * 0x9e3779b97f4a7c15u;
    h ^= h >> 29;
    h *= 0xbf58476d1ce4e5b9u;
    return 1.0 + (double)(h >> 54) / 1024.0;
}

static bool set_drift(xqp *X)
{
    jm_rational s0 = {0}, s1 = {0};
    bool ok = true;
    for (int64_t v = 0; ok && v < X->nv; v++)
        for (int high = 0; ok && high < 2; high++) {
            if (!has_slack(X, v, high == 1))
                continue;
            ok = slack(X, v, high == 1, &s0, &s1);
            const double x = jm_rational_to_double(&s0);
            if (X->at[v] == AT_REST) {
                ok = ok && jm_rational_reduce(&s0) && jm_rational_copy(&X->push[v], &s0);
                if (high == 0)
                    jm_rational_neg(&X->push[v]);
                continue;
            }
            if (x > QP_TIE)
                continue;
            const double by = short_above((2.0 * fabs(x) + QP_LIFT) * spread(v));
            if (X->at[v] == AT_FREE)
                X->wide[v] = fmax(X->wide[v], by);
            else
                ok = ok && jm_rational_from_double(&X->push[v], high == 1 ? -by : by);
        }
    jm_rational_free(&s0);
    jm_rational_free(&s1);
    return ok || gone(X, QP_NUMBER);
}

static bool next_break(xqp *X, int64_t *who, bool *at_high, double *when)
{
    jm_rational s0 = {0}, s1 = {0}, n0 = {0}, n1 = {0}, a = {0}, b = {0};
    bool ok = true;
    *who = -1;
    *when = -1.0;
    for (int64_t v = 0; ok && v < X->nv; v++)
        for (int high = 0; ok && high < 2; high++) {
            if (!has_slack(X, v, high == 1))
                continue;
            ok = slack(X, v, high == 1, &s0, &s1);
            if (!ok || jm_rational_sign(&s0) >= 0)
                continue;
            const double d1 = jm_rational_to_double(&s1);
            const double t = d1 > 0.0 ? -jm_rational_to_double(&s0) / d1 : INFINITY;
            if (*who >= 0 && t < *when * (1.0 - QP_TIE))
                continue;
            bool later = *who < 0 || t > *when * (1.0 + QP_TIE);
            if (!later && jm_rational_sign(&s1) > 0 && jm_rational_sign(&n1) > 0) {
                int c = 0;
                ok = jm_rational_mul(&a, &s0, &n1) && jm_rational_mul(&b, &n0, &s1) &&
                     jm_rational_cmp_checked(&a, &b, &c);
                later = c < 0;
            }
            if (!later)
                continue;
            *who = v;
            *at_high = high == 1;
            *when = t;
            jm_rational_swap(&s0, &n0);
            jm_rational_swap(&s1, &n1);
        }
    jm_rational *const all[] = {&s0, &s1, &n0, &n1, &a, &b};
    for (size_t k = 0; k < sizeof all / sizeof *all; k++)
        jm_rational_free(all[k]);
    return ok || (X->why != nullptr ? false : gone(X, QP_NUMBER));
}

static double at_time(const xqp *X, int64_t u, double when)
{
    return jm_rational_to_double(&X->val[u]) +
           when * jm_rational_to_double(&X->drift[u]);
}

static double room_of(const xqp *X, int64_t u, int32_t move, double when)
{
    const double x = at_time(X, u, when);
    if (X->at[u] != AT_FREE)
        return X->at[u] == AT_LOW ? x : X->at[u] == AT_HIGH ? -x : 0.0;
    return move > 0 ? high_of(X, u) + when * X->wide[u] - x
                    : x - low_of(X, u) + when * X->wide[u];
}

static bool partner(xqp *X, int64_t v, int side, double when, int64_t *who,
                    int32_t *way)
{
    const bool basic = X->at[v] == AT_FREE;
    jm_rational r = {0};
    double least = INFINITY, pivot = 0.0;
    bool ok = true;
    *who = -1;
    for (int64_t u = 0; ok && u < X->nv; u++) {
        const bool free_u = X->at[u] == AT_FREE;
        if (u == v || free_u == basic || (!free_u && low_of(X, u) == high_of(X, u)))
            continue;
        ok = reading(X, u, nullptr, &r);
        const int32_t move = side * jm_rational_sign(&r);
        if (!ok || move == 0 ||
            (basic ? (X->at[u] == AT_LOW && move > 0) ||
                         (X->at[u] == AT_HIGH && move < 0)
                   : !isfinite(move > 0 ? high_of(X, u) : low_of(X, u))))
            continue;
        const double p = fabs(jm_rational_to_double(&r));
        const double t = fmax(room_of(X, u, move, when), 0.0) / p;
        if (*who >= 0 && !(t < least * (1.0 - QP_TIE) ||
                           (t <= least * (1.0 + QP_TIE) && p > pivot)))
            continue;
        *who = u;
        *way = move;
        least = t;
        pivot = p;
    }
    jm_rational_free(&r);
    return ok;
}

static bool pivot_on(xqp *X, int64_t v, bool high, double when)
{
    const bool basic = X->at[v] == AT_FREE;
    const int side = high ? -1 : 1;
    int64_t u = -1;
    int32_t move = 0;
    for (int64_t w = 0; w < X->nv; w++)
        jm_rational_set_zero(&X->fixed[w]);
    if (X->pos[v] < 0)
        jm_rational_set_i64(&X->fixed[v], 1);
    jm_rational r = {0};
    const bool ok = solve_with(X, DATA_UNIT, X->pos[v] >= 0 ? v : X->nv) &&
                    reading(X, v, nullptr, &r);
    const int32_t own = jm_rational_sign(&r);
    jm_rational_free(&r);
    if (!ok)
        return false;
    if (own < 0)
        return gone(X, "the quadratic objective is not convex over the rationals");
    if (own == 0) {
        if (!partner(X, v, side, when, &u, &move))
            return false;
        if (u < 0)
            return gone(X, basic ? QP_NO_POINT : QP_NO_END);
        X->at[u] = basic ? AT_FREE : move > 0 ? AT_HIGH : AT_LOW;
    }
    X->at[v] = !basic ? AT_FREE : high ? AT_HIGH : AT_LOW;
    return true;
}

static bool side_kept(xqp *X, int64_t v, const jm_rational *at, bool *holds)
{
    jm_rational b = {0};
    const double lo = low_of(X, v), hi = high_of(X, v);
    const place where = X->at[v];
    bool ok = true;
    int c = 0;
    if (where == AT_FREE) {
        if (isfinite(lo)) {
            ok = jm_rational_from_value(&b, lo, X->decimal) &&
                 jm_rational_cmp_checked(at, &b, &c);
            *holds = c >= 0;
        }
        if (ok && *holds && isfinite(hi)) {
            ok = jm_rational_from_value(&b, hi, X->decimal) &&
                 jm_rational_cmp_checked(at, &b, &c);
            *holds = c <= 0;
        }
    } else if (where == AT_REST && v >= X->nc) {
        ok = jm_rational_from_value(&b, X->high_side[v] ? hi : lo, X->decimal) &&
             jm_rational_cmp_checked(at, &b, &c);
        *holds = c == 0;
    } else if (where == AT_REST) {
        *holds = jm_rational_is_zero(at);
    } else if (lo != hi) {
        *holds = where == AT_HIGH ? jm_rational_sign(at) <= 0 : jm_rational_sign(at) >= 0;
    }
    jm_rational_free(&b);
    return ok || gone(X, QP_NUMBER);
}

static bool guess_holds(xqp *X, bool *holds)
{
    jm_rational c = {0}, at = {0};
    bool ok = set_fixed(X, DATA_TRUE) && solve_with(X, DATA_TRUE, -1);
    *holds = ok;
    for (int64_t v = 0; ok && *holds && v < X->nv; v++)
        ok = true_value(X, v, &c, &at) && side_kept(X, v, &at, holds);
    jm_rational_free(&c);
    jm_rational_free(&at);
    return ok;
}

static bool start_point(xqp *X, bool *done)
{
    place *const was = jm_alloc_array(X->nv + 1, sizeof *was);
    if (was == nullptr)
        return gone(X, QP_MEMORY);
    memcpy(was, X->at, (size_t)X->nv * sizeof *was);
    X->keep_duals = true;
    X->kept = 0;
    bool ok = factor_system(X, true) && guess_holds(X, done);
    X->keep_duals = false;
    if (X->kept > 0 && !(ok && *done)) {
        X->why = nullptr;
        *done = false;
        memcpy(X->at, was, (size_t)X->nv * sizeof *was);
        ok = factor_system(X, true) && guess_holds(X, done);
    }
    free(was);
    return ok && (*done || read_values(X, DATA_TRUE, X->val));
}

static bool walk(xqp *X)
{
    bool done = false;
    if (!start_point(X, &done))
        return false;
    if (done)
        return true;
    if (!set_drift(X))
        return false;
    for (;;) {
        int64_t v = -1;
        bool high = false;
        double when = 0.0;
        if (!point(X, DATA_DRIFT, X->drift) || !next_break(X, &v, &high, &when))
            return false;
        if (v < 0)
            break;
        if (++X->pivots > QP_PIVOT_CAP)
            return gone(X, "the exact pivots reached their cap");
        if (!pivot_on(X, v, high, isfinite(when) ? when : 1.0) ||
            !factor_system(X, false) || !point(X, DATA_TRUE, X->val))
            return false;
    }
    return point(X, DATA_TRUE, X->val);
}

static bool value_of_objective(xqp *X, jm_rational *out)
{
    jm_symmetric q = {0};
    const bool ok = jm_symmetric_of(X->m, X->sigma, &q) &&
                    jm_quadratic_value(X->m, &q, X->sigma, X->decimal, &X->z, out);
    jm_symmetric_free(&q);
    if (ok && X->sigma < 0.0)
        jm_rational_neg(out);
    return ok;
}

static bool publish(xqp *X)
{
    static const jaos_basis_status word[] = {
        [AT_FREE] = JAOS_BASIS_BASIC, [AT_LOW] = JAOS_BASIS_AT_LOWER,
        [AT_HIGH] = JAOS_BASIS_AT_UPPER, [AT_REST] = JAOS_BASIS_FREE };
    jaos_model *const m = X->m;
    jm_rational r = {0}, c = {0}, o = {0};
    jm_model_drop_exact(m);
    bool ok = true;
    for (int64_t v = 0; ok && v < X->nv; v++) {
        const bool row = v >= X->nc, free_v = X->at[v] == AT_FREE;
        const bool rest_high = X->at[v] == AT_REST && X->high_side[v];
        const int64_t i = v - X->nc;
        ok = jm_rational_from_bigint(&r, &X->z.v[v]) &&
             (jm_rational_is_zero(&r) || jm_nat_copy(&r.den, &X->z.den)) &&
             true_value(X, v, &c, &o);
        if (!ok)
            break;
        if (row && X->sigma < 0.0)
            jm_rational_neg(&r);
        const double at = jm_rational_to_double(&r);
        const double other = jm_rational_to_double(&o);
        if (row) {
            m->sol_dual[i] = at;
            m->sol_row[i] = free_v ? other
                            : X->at[v] == AT_HIGH || rest_high ? high_of(X, v)
                                                               : low_of(X, v);
            m->sol_row_status[i] = word[X->at[v] != AT_REST ? X->at[v]
                                        : rest_high ? AT_HIGH : AT_LOW];
        } else {
            m->sol_col[v] = at;
            m->sol_redcost[v] = free_v ? 0.0 : X->sigma * other;
            m->sol_col_status[v] = word[X->at[v]];
        }
    }
    ok = ok && value_of_objective(X, &r);
    if (ok) {
        m->objective = jm_rational_to_double(&r);
        m->exact_obj = jm_rational_decimal(&r);
        ok = m->exact_obj != nullptr && jm_exact_keep(m, &X->z, X->sigma < 0.0);
    }
    jm_rational_free(&r);
    jm_rational_free(&c);
    jm_rational_free(&o);
    m->sol_basis_ok = jm_model_basis_count_ok(m);
    return ok || gone(X, QP_NUMBER);
}

static void xqp_free(xqp *X)
{
    free(X->gstart);
    free(X->gindex);
    free(X->gvalue);
    free(X->qend);
    free(X->at);
    free(X->rest);
    free(X->pos);
    free(X->var);
    jm_dixon_free(X->D);
    free(X->wide);
    free(X->high_side);
    jm_rational *const all[] = {X->scale, X->rhs, X->fixed, X->val, X->drift, X->push};
    for (size_t k = 0; k < sizeof all / sizeof *all; k++)
        jm_rational_free_array(all[k], all[k] != nullptr ? X->nv : 0);
    jm_ratvec_free(&X->z);
    jm_ratvec_free(&X->w);
    jm_ratvec_free(&X->part);
    jm_ratsum_free(&X->sum);
}

static bool optimum(xqp *X)
{
    const int64_t n = X->nv + 1;
    X->at = jm_calloc_array(n, sizeof *X->at);
    X->rest = jm_calloc_array(n, sizeof *X->rest);
    X->pos = jm_alloc_array(n, sizeof *X->pos);
    X->var = jm_alloc_array(n, sizeof *X->var);
    X->scale = jm_calloc_array(n, sizeof *X->scale);
    X->rhs = jm_calloc_array(n, sizeof *X->rhs);
    X->fixed = jm_calloc_array(n, sizeof *X->fixed);
    X->val = jm_calloc_array(n, sizeof *X->val);
    X->drift = jm_calloc_array(n, sizeof *X->drift);
    X->push = jm_calloc_array(n, sizeof *X->push);
    X->wide = jm_calloc_array(n, sizeof *X->wide);
    X->high_side = jm_calloc_array(n, sizeof *X->high_side);
    if (!X->at || !X->rest || !X->pos || !X->var || !X->scale || !X->rhs ||
        !X->fixed || !X->val || !X->drift || !X->push || !X->wide || !X->high_side ||
        jm_model_ensure_rowwise(X->m) != JAOS_OK)
        return gone(X, QP_MEMORY);
    for (int64_t v = 0; v < X->nv; v++) {
        jm_rational_set_zero(&X->drift[v]);
        jm_rational_set_zero(&X->push[v]);
    }
    if (!lines_build(X))
        return false;
    const jm_psd convex = X->m->cfg.exact_convex ? JM_PSD_YES
                                                 : jm_quadratic_psd(X->m, X->decimal);
    if (convex != JM_PSD_YES)
        return gone(X, convex == JM_PSD_NO
                           ? "the quadratic objective is not convex over the rationals"
                           : "the quadratic objective has no exact proof of convexity");
    guess(X);
    return walk(X) && publish(X);
}

static jaos_status fail(jaos_model *m, const char *why)
{
    jm_model_drop_exact(m);
    m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
    jm_set_err(m, "exact solving: %s", why);
    return JAOS_OK;
}

static jaos_status linear_twin(const jaos_model *m, jaos_model **out)
{
    jaos_model *f = nullptr;
    jaos_status st = jaos_model_copy(m, &f);
    if (st != JAOS_OK)
        return st;
    f->cfg.log_cb = nullptr;
    f->cfg.progress_cb = nullptr;
    f->cfg.exact = true;
    f->cfg.barrier = f->cfg.force_primal = f->cfg.pdlp = f->cfg.concurrent = false;
    st = jaos_set_quadratic(f, 0, nullptr, nullptr, nullptr);
    for (int64_t j = 0; st == JAOS_OK && j < m->num_col; j++)
        st = jaos_set_col_quadratic(f, j, 0.0);
    for (int64_t j = 0; st == JAOS_OK && j < m->num_col; j++)
        st = jaos_set_col_cost(f, j, 0.0);
    if (st == JAOS_OK)
        st = jaos_set_objective_offset(f, 0.0);
    if (st != JAOS_OK) {
        jaos_model_free(f);
        return st;
    }
    *out = f;
    return JAOS_OK;
}

static jaos_status no_point(jaos_model *m)
{
    jaos_model *f = nullptr;
    jaos_status st = linear_twin(m, &f);
    if (st == JAOS_OK)
        st = jaos_solve(f);
    if (st == JAOS_OK && f->solve_status == JAOS_SOLVE_INFEASIBLE &&
        f->exact_farkas != nullptr) {
        jm_model_drop_exact(m);
        m->exact_farkas = f->exact_farkas;
        f->exact_farkas = nullptr;
        memcpy(m->sol_farkas, f->sol_farkas, (size_t)m->num_row * sizeof(double));
        m->farkas_ok = true;
        jm_log(m, JAOS_LOG_SUMMARY, "exact: infeasibility proved over the rationals");
    } else if (st == JAOS_OK) {
        st = fail(m, "the rows alone have no exact certificate of infeasibility");
    }
    jaos_model_free(f);
    return st;
}

static jaos_status falls_forever(jaos_model *m)
{
    jaos_model *f = nullptr;
    const int64_t nc = m->num_col, nr = m->num_row;
    jaos_status st = linear_twin(m, &f);
    if (st == JAOS_OK)
        st = jaos_solve(f);
    if (st == JAOS_OK && f->solve_status != JAOS_SOLVE_OPTIMAL) {
        jaos_model_free(f);
        return fail(m, "no exact feasible point came for the unbounded answer");
    }
    for (int64_t j = 0; st == JAOS_OK && j < nc; j++)
        st = jaos_set_col_cost(f, j, m->col_cost[j]);
    for (int64_t j = 0; st == JAOS_OK && j < nc; j++)
        st = jaos_set_col_bounds(f, j, isfinite(m->col_lower[j]) ? 0.0 : -1.0,
                                 isfinite(m->col_upper[j]) ? 0.0 : 1.0);
    for (int64_t i = 0; st == JAOS_OK && i < nr; i++)
        st = jaos_set_row_bounds(f, i, isfinite(m->row_lower[i]) ? 0.0 : -INFINITY,
                                 isfinite(m->row_upper[i]) ? 0.0 : INFINITY);
    xqp X = { .m = m, .nc = nc, .nr = nr, .nv = nc + nr, .sigma = 1.0 };
    if (st == JAOS_OK && !lines_build(&X))
        st = JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t j = 0; st == JAOS_OK && j < nc; j++) {
        const int64_t from = X.gstart[j], start[] = {0, X.qend[j] - from};
        const double zero = 0.0;
        if (start[1] > 1 || X.gvalue[from] != 0.0)
            st = jaos_add_rows(f, 1, &zero, &zero, start[1], start, X.gindex + from,
                               X.gvalue + from);
    }
    if (st == JAOS_OK)
        st = jaos_solve(f);
    double v = 0.0;
    if (st == JAOS_OK && f->solve_status == JAOS_SOLVE_OPTIMAL &&
        f->exact_col != nullptr)
        v = m->sense == JAOS_MAXIMIZE ? -f->objective : f->objective;
    if (st == JAOS_OK && v < 0.0) {
        jm_model_drop_exact(m);
        m->exact_uray = f->exact_col;
        f->exact_col = nullptr;
        for (int64_t j = 0; j < nc; j++)
            m->sol_ray[j] = f->sol_col[j];
        m->ray_ok = true;
        jm_log(m, JAOS_LOG_SUMMARY, "exact: unboundedness proved over the rationals");
    } else if (st == JAOS_OK) {
        st = fail(m, "no exact direction came for the unbounded answer");
    }
    xqp_free(&X);
    jaos_model_free(f);
    return st;
}

jaos_status jm_exact_qp(jaos_model *m)
{
    if (m->solve_status == JAOS_SOLVE_INFEASIBLE)
        return no_point(m);
    if (m->solve_status == JAOS_SOLVE_UNBOUNDED)
        return falls_forever(m);
    if (m->solve_status != JAOS_SOLVE_OPTIMAL)
        return JAOS_OK;
    xqp X = { .m = m, .nc = m->num_col, .nr = m->num_row,
              .nv = m->num_col + m->num_row,
              .sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0,
              .decimal = m->cfg.exact_decimal };
    const bool ok = optimum(&X);
    if (ok)
        jm_log(m, JAOS_LOG_SUMMARY, "exact: optimum of the quadratic program proved "
               "over the rationals after %lld exact pivots, a system of %lld rows",
               (long long)X.pivots, (long long)X.k);
    const char *const why = X.why;
    xqp_free(&X);
    if (why == QP_NO_POINT || why == QP_NO_END) {
        m->solve_status = why == QP_NO_POINT ? JAOS_SOLVE_INFEASIBLE
                                             : JAOS_SOLVE_UNBOUNDED;
        m->farkas_ok = m->ray_ok = false;
        return why == QP_NO_POINT ? no_point(m) : falls_forever(m);
    }
    return ok ? JAOS_OK : fail(m, why != nullptr ? why : QP_NUMBER);
}
