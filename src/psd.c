/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr double PSD_SHIFTS[] = {1e-5, 1e-7, 1e-9, 1e-11};
constexpr double PSD_PAIR_SHIFTS[] = {1e-14, 1e-17, 1e-20, 1e-23};
constexpr double PSD_PAIR_UNIT = 0x1p-98;
constexpr double PSD_PAIR_WORK = 0x1p34;
constexpr int64_t PSD_WORK = (int64_t)1 << 36;
constexpr int64_t PSD_EXACT_SMALL = 8;
constexpr int64_t PSD_EXACT_MOST = 160;

typedef jm_symmetric symmetric;

void jm_symmetric_free(jm_symmetric *q)
{
    free(q->start);
    free(q->index);
    free(q->value);
    *q = (symmetric){0};
}

static bool symmetric_room(symmetric *q, int64_t n, int64_t nnz)
{
    q->n = n;
    q->start = jm_calloc_array(n + 1, sizeof *q->start);
    q->index = jm_alloc_array(nnz + 1, sizeof *q->index);
    q->value = jm_alloc_array(nnz + 1, sizeof *q->value);
    return q->start != nullptr && q->index != nullptr && q->value != nullptr;
}

bool jm_symmetric_of(const jaos_model *m, double sigma, jm_symmetric *q)
{
    const int64_t nc = m->num_col;
    int64_t *const at = jm_calloc_array(nc + 1, sizeof *at);
    bool ok = at != nullptr && symmetric_room(q, nc, nc + 2 * m->q_nz);
    for (int64_t j = 0; ok && j < nc; j++)
        q->start[j + 1] = m->col_quad != nullptr && m->col_quad[j] != 0.0;
    for (int64_t j = 0; ok && m->q_start != nullptr && j < nc; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
            q->start[j + 1]++;
            q->start[m->q_index[p] + 1]++;
        }
    for (int64_t j = 0; ok && j < nc; j++) {
        q->start[j + 1] += q->start[j];
        at[j] = q->start[j];
    }
    for (int64_t j = 0; ok && j < nc; j++)
        if (m->col_quad != nullptr && m->col_quad[j] != 0.0) {
            q->index[at[j]] = j;
            q->value[at[j]++] = sigma * m->col_quad[j];
        }
    for (int64_t j = 0; ok && m->q_start != nullptr && j < nc; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
            const int64_t i = m->q_index[p];
            q->index[at[j]] = i;
            q->value[at[j]++] = sigma * m->q_value[p];
            q->index[at[i]] = j;
            q->value[at[i]++] = sigma * m->q_value[p];
        }
    free(at);
    return ok;
}

static bool part_of(const symmetric *q, const int64_t *list, int64_t n, int64_t *pos,
                    symmetric *out)
{
    int64_t nnz = 0;
    for (int64_t k = 0; k < n; k++) {
        pos[list[k]] = k;
        nnz += q->start[list[k] + 1] - q->start[list[k]];
    }
    const bool ok = symmetric_room(out, n, nnz);
    int64_t e = 0;
    for (int64_t k = 0; ok && k < n; k++) {
        for (int64_t p = q->start[list[k]]; p < q->start[list[k] + 1]; p++)
            if (pos[q->index[p]] >= 0) {
                out->index[e] = pos[q->index[p]];
                out->value[e++] = q->value[p];
            }
        out->start[k + 1] = e;
    }
    for (int64_t k = 0; k < n; k++)
        pos[list[k]] = -1;
    return ok;
}

typedef struct {
    double *x, *size, *sum;
    int64_t *count, *rstart, *rpos, *rcol;
} residual;

static bool residual_small(const jm_chol *c, const symmetric *q, const double *scale,
                           double shift)
{
    const int64_t n = c->n, nl = c->l_start[n];
    residual r = {
        .x = jm_calloc_array(n, sizeof *r.x), .size = jm_calloc_array(n, sizeof *r.size),
        .sum = jm_calloc_array(n, sizeof *r.sum),
        .count = jm_calloc_array(n, sizeof *r.count),
        .rstart = jm_calloc_array(n + 2, sizeof *r.rstart),
        .rpos = jm_alloc_array(nl + 1, sizeof *r.rpos),
        .rcol = jm_alloc_array(nl + 1, sizeof *r.rcol) };
    int64_t *const inv = jm_alloc_array(n + 1, sizeof *inv);
    bool ok = r.x && r.size && r.sum && r.count && r.rstart && r.rpos && r.rcol && inv;
    double most = INFINITY;
    if (ok) {
        for (int64_t k = 0; k < n; k++)
            inv[c->perm[k]] = k;
        for (int64_t p = 0; p < nl; p++)
            r.rstart[c->l_index[p] + 2]++;
        for (int64_t k = 0; k < n; k++)
            r.rstart[k + 2] += r.rstart[k + 1];
        for (int64_t j = 0; j < n; j++)
            for (int64_t p = c->l_start[j]; p < c->l_start[j + 1]; p++) {
                const int64_t at = r.rstart[c->l_index[p] + 1]++;
                r.rpos[at] = p;
                r.rcol[at] = j;
            }
        most = 0.0;
    }
    for (int64_t k = 0; ok && k < n; k++) {
        for (int64_t t = r.rstart[k]; t < r.rstart[k + 1]; t++) {
            const int64_t j = r.rcol[t];
            const double f = c->l_value[r.rpos[t]] * c->d[j];
            for (int64_t p = r.rpos[t]; p < c->l_start[j + 1]; p++) {
                const int64_t i = c->l_index[p];
                const double v = f * c->l_value[p];
                r.x[i] += v;
                r.size[i] += fabs(v);
                r.count[i]++;
            }
        }
        const int64_t o = c->perm[k];
        for (int64_t p = q->start[o]; p < q->start[o + 1]; p++) {
            const int64_t i = inv[q->index[p]];
            if (i < k)
                continue;
            const double v = scale[o] * scale[q->index[p]] * q->value[p];
            r.x[i] -= v;
            r.size[i] += fabs(v);
            r.count[i] += 2;
        }
        r.x[k] += shift;
        r.size[k] += shift;
        for (int64_t t = r.rstart[k]; t < r.rstart[k + 1]; t++) {
            const int64_t j = r.rcol[t];
            for (int64_t p = r.rpos[t]; p < c->l_start[j + 1]; p++) {
                const int64_t i = c->l_index[p];
                if (r.count[i] == 0)
                    continue;
                const double e = fabs(r.x[i]) + 1.01 * (double)(r.count[i] + 8) *
                                                    (0.5 * DBL_EPSILON) * r.size[i] + 0x1p-900;
                r.sum[k] += e;
                if (i != k)
                    r.sum[i] += e;
                r.x[i] = r.size[i] = 0.0;
                r.count[i] = 0;
            }
        }
    }
    for (int64_t k = 0; ok && k < n; k++)
        most = fmax(most, r.sum[k]);
    ok = ok && most * (1.0 + 1e-6) < shift;
    free(r.x);
    free(r.size);
    free(r.sum);
    free(r.count);
    free(r.rstart);
    free(r.rpos);
    free(r.rcol);
    free(inv);
    return ok;
}

static bool unit_scale(const symmetric *q, double *scale, jm_psd *res)
{
    for (int64_t k = 0; k < q->n; k++) {
        double d = 0.0;
        for (int64_t p = q->start[k]; p < q->start[k + 1]; p++)
            if (q->index[p] == k)
                d = q->value[p];
        if (!(d > 0.0)) {
            *res = JM_PSD_NO;
            return false;
        }
        scale[k] = scalbn(1.0, -ilogb(d) / 2);
        if (!(scale[k] > 0x1p-400 && scale[k] < 0x1p400))
            return false;
    }
    return true;
}

typedef struct {
    double hi, lo;
} pair;

static pair pair_tidy(double a, double b)
{
    const double s = a + b;
    return (pair){ .hi = s, .lo = b - (s - a) };
}

static pair pair_exact_sum(double a, double b)
{
    const double s = a + b, v = s - a;
    return (pair){ .hi = s, .lo = (a - (s - v)) + (b - v) };
}

static pair pair_sum(pair a, pair b)
{
    const pair s = pair_exact_sum(a.hi, b.hi), t = pair_exact_sum(a.lo, b.lo);
    const pair v = pair_tidy(s.hi, s.lo + t.hi);
    return pair_tidy(v.hi, v.lo + t.lo);
}

static pair pair_product(pair a, pair b)
{
    const double p = a.hi * b.hi;
    return pair_tidy(p, jm_two_product_residue(a.hi, b.hi, p) +
                            (a.hi * b.lo + a.lo * b.hi));
}

static pair pair_less(pair a)
{
    return (pair){ .hi = -a.hi, .lo = -a.lo };
}

static pair pair_quotient(pair a, pair b)
{
    const double q1 = a.hi / b.hi;
    pair r = pair_sum(a, pair_less(pair_product(b, (pair){ .hi = q1 })));
    const double q2 = r.hi / b.hi;
    r = pair_sum(r, pair_less(pair_product(b, (pair){ .hi = q2 })));
    const pair q = pair_tidy(q1, q2);
    return pair_sum(q, (pair){ .hi = r.hi / b.hi });
}

typedef struct {
    const symmetric *q;
    const jm_chol *c;
    const double *scale, *slack;
    int64_t *inv, *rstart, *rpos, *rcol, *count;
    pair *l, *d, *x;
    double *size, *sum;
} pairs;

static bool pairs_start(pairs *P)
{
    const jm_chol *const c = P->c;
    const int64_t n = c->n, nl = c->l_start[n];
    P->inv = jm_alloc_array(n + 1, sizeof *P->inv);
    P->rstart = jm_calloc_array(n + 2, sizeof *P->rstart);
    P->rpos = jm_alloc_array(nl + 1, sizeof *P->rpos);
    P->rcol = jm_alloc_array(nl + 1, sizeof *P->rcol);
    P->count = jm_calloc_array(n + 1, sizeof *P->count);
    P->l = jm_alloc_array(nl + 1, sizeof *P->l);
    P->d = jm_alloc_array(n + 1, sizeof *P->d);
    P->x = jm_calloc_array(n + 1, sizeof *P->x);
    P->size = jm_calloc_array(n + 1, sizeof *P->size);
    P->sum = jm_alloc_array(n + 1, sizeof *P->sum);
    if (!P->inv || !P->rstart || !P->rpos || !P->rcol || !P->count || !P->l ||
        !P->d || !P->x || !P->size || !P->sum)
        return false;
    for (int64_t k = 0; k < n; k++)
        P->inv[c->perm[k]] = k;
    for (int64_t p = 0; p < nl; p++)
        P->rstart[c->l_index[p] + 2]++;
    for (int64_t k = 0; k < n; k++)
        P->rstart[k + 2] += P->rstart[k + 1];
    for (int64_t j = 0; j < n; j++)
        for (int64_t p = c->l_start[j]; p < c->l_start[j + 1]; p++) {
            const int64_t at = P->rstart[c->l_index[p] + 1]++;
            P->rpos[at] = p;
            P->rcol[at] = j;
        }
    return true;
}

static void pairs_free(pairs *P)
{
    void *const all[] = {P->inv, P->rstart, P->rpos, P->rcol, P->count,
                         P->l, P->d, P->x, P->size, P->sum};
    for (size_t k = 0; k < sizeof all / sizeof *all; k++)
        free(all[k]);
}

static bool pairs_factor(pairs *P, double shift)
{
    const jm_chol *const c = P->c;
    for (int64_t k = 0; k < c->n; k++) {
        const int64_t o = c->perm[k], from = c->l_start[k], to = c->l_start[k + 1];
        for (int64_t p = P->q->start[o]; p < P->q->start[o + 1]; p++) {
            const int64_t i = P->inv[P->q->index[p]];
            if (i >= k)
                P->x[i].hi = P->scale[o] * P->scale[P->q->index[p]] * P->q->value[p];
        }
        P->x[k] = pair_sum(P->x[k], (pair){ .hi = -shift });
        for (int64_t t = P->rstart[k]; t < P->rstart[k + 1]; t++) {
            const int64_t j = P->rcol[t];
            if (j == k)
                continue;
            const pair g = pair_less(pair_product(P->l[P->rpos[t]], P->d[j]));
            for (int64_t p = P->rpos[t]; p < c->l_start[j + 1]; p++) {
                pair *const x = &P->x[c->l_index[p]];
                *x = pair_sum(*x, pair_product(g, P->l[p]));
            }
        }
        const pair d = P->x[k];
        P->d[k] = d;
        const bool good = d.hi > 0.0 && isfinite(d.hi);
        for (int64_t p = from; p < to; p++) {
            const int64_t i = c->l_index[p];
            P->l[p] = i == k || !good ? (pair){ .hi = 1.0 } : pair_quotient(P->x[i], d);
            P->x[i] = (pair){0};
        }
        if (!good)
            return false;
    }
    return true;
}

static bool pairs_residual_small(pairs *P, double shift)
{
    const jm_chol *const c = P->c;
    const int64_t n = c->n;
    for (int64_t k = 0; k < n; k++)
        P->sum[k] = 0.0;
    for (int64_t k = 0; k < n; k++) {
        for (int64_t t = P->rstart[k]; t < P->rstart[k + 1]; t++) {
            const int64_t j = P->rcol[t];
            const pair g = pair_product(P->l[P->rpos[t]], P->d[j]);
            for (int64_t p = P->rpos[t]; p < c->l_start[j + 1]; p++) {
                const int64_t i = c->l_index[p];
                const pair v = pair_product(g, P->l[p]);
                P->x[i] = pair_sum(P->x[i], v);
                P->size[i] += fabs(v.hi);
                P->count[i]++;
            }
        }
        const int64_t o = c->perm[k];
        for (int64_t p = P->q->start[o]; p < P->q->start[o + 1]; p++) {
            const int64_t i = P->inv[P->q->index[p]];
            if (i < k)
                continue;
            const double by = P->scale[o] * P->scale[P->q->index[p]];
            P->x[i] = pair_sum(P->x[i], (pair){ .hi = -by * P->q->value[p] });
            P->size[i] += fabs(by * P->q->value[p]);
            P->count[i] += 2;
            const double off = by * P->slack[p];
            P->sum[k] += off;
            if (i != k)
                P->sum[i] += off;
        }
        P->x[k] = pair_sum(P->x[k], (pair){ .hi = shift });
        P->size[k] += shift;
        for (int64_t t = P->rstart[k]; t < P->rstart[k + 1]; t++)
            for (int64_t p = P->rpos[t]; p < c->l_start[P->rcol[t] + 1]; p++) {
                const int64_t i = c->l_index[p];
                if (P->count[i] == 0)
                    continue;
                const double e = fabs(P->x[i].hi) * (1.0 + 0x1p-50) +
                                 1.01 * (double)(P->count[i] + 8) * PSD_PAIR_UNIT *
                                     P->size[i] + 0x1p-900;
                P->sum[k] += e;
                if (i != k)
                    P->sum[i] += e;
                P->x[i] = (pair){0};
                P->size[i] = 0.0;
                P->count[i] = 0;
            }
    }
    double most = 0.0;
    for (int64_t k = 0; k < n; k++)
        most = fmax(most, P->sum[k]);
    return most * (1.0 + 1e-6) < shift;
}

static bool entry_slack(const symmetric *q, bool decimal, double *slack)
{
    jm_rational a = {0}, b = {0};
    bool ok = true;
    for (int64_t p = 0; ok && p < q->start[q->n]; p++) {
        int c = 0;
        slack[p] = 0.0;
        if (!decimal || (fabs(q->value[p]) < 0x1p53 && q->value[p] == floor(q->value[p])))
            continue;
        ok = jm_rational_from_double(&a, q->value[p]) &&
             jm_rational_from_double_decimal(&b, q->value[p]) &&
             jm_rational_cmp_checked(&a, &b, &c);
        if (c != 0)
            slack[p] = DBL_EPSILON * fabs(q->value[p]);
    }
    jm_rational_free(&a);
    jm_rational_free(&b);
    return ok;
}

static jm_psd pair_proof(const symmetric *q, bool decimal)
{
    const int64_t n = q->n;
    double *const scale = jm_alloc_array(n, sizeof *scale);
    double *const value = jm_alloc_array(q->start[n] + 1, sizeof *value);
    double *const slack = jm_alloc_array(q->start[n] + 1, sizeof *slack);
    jm_chol c;
    jm_work w = {0};
    jm_psd res = JM_PSD_UNKNOWN;
    jm_chol_init(&c);
    bool ok = scale != nullptr && value != nullptr && slack != nullptr &&
              unit_scale(q, scale, &res) && entry_slack(q, decimal, slack) &&
              jm_chol_symbolic(&c, n, q->start, q->index, &w) == JAOS_OK;
    double flops = 0.0;
    for (int64_t k = 0; ok && k < n; k++) {
        const double r = (double)(c.l_start[k + 1] - c.l_start[k]);
        flops += r * r;
        for (int64_t p = q->start[k]; p < q->start[k + 1]; p++)
            value[p] = scale[k] * scale[q->index[p]] * q->value[p] +
                       (q->index[p] == k ? 1.0 : 0.0);
    }
    ok = ok && flops < PSD_PAIR_WORK &&
         jm_ldlt_numeric(&c, value, nullptr, 1e-3, &w) == JAOS_OK;
    if (ok) {
        pairs P = { .q = q, .c = &c, .scale = scale, .slack = slack };
        ok = pairs_start(&P);
        for (size_t t = 0; ok && res == JM_PSD_UNKNOWN &&
                           t < sizeof PSD_PAIR_SHIFTS / sizeof *PSD_PAIR_SHIFTS; t++)
            if (pairs_factor(&P, PSD_PAIR_SHIFTS[t]) &&
                pairs_residual_small(&P, PSD_PAIR_SHIFTS[t]))
                res = JM_PSD_YES;
        pairs_free(&P);
    }
    jm_chol_free(&c);
    free(scale);
    free(value);
    free(slack);
    return res;
}

static jm_psd float_proof(const symmetric *q)
{
    const int64_t n = q->n;
    double *const scale = jm_alloc_array(n, sizeof *scale);
    double *const value = jm_alloc_array(q->start[n] + 1, sizeof *value);
    jm_chol c;
    jm_work w = {0};
    jm_psd res = JM_PSD_UNKNOWN;
    jm_chol_init(&c);
    bool ok = scale != nullptr && value != nullptr && unit_scale(q, scale, &res);
    ok = ok && jm_chol_symbolic(&c, n, q->start, q->index, &w) == JAOS_OK;
    for (size_t t = 0; ok && res == JM_PSD_UNKNOWN &&
                       t < sizeof PSD_SHIFTS / sizeof *PSD_SHIFTS; t++) {
        const double shift = PSD_SHIFTS[t];
        for (int64_t k = 0; k < n; k++)
            for (int64_t p = q->start[k]; p < q->start[k + 1]; p++)
                value[p] = scale[k] * scale[q->index[p]] * q->value[p] -
                           (q->index[p] == k ? shift : 0.0);
        if (jm_ldlt_numeric(&c, value, nullptr, 1e-3 * shift, &w) == JAOS_OK &&
            c.replaced == 0 && residual_small(&c, q, scale, shift))
            res = JM_PSD_YES;
    }
    jm_chol_free(&c);
    free(scale);
    free(value);
    return res;
}

static jm_psd exact_proof(const symmetric *q, bool decimal)
{
    const int64_t n = q->n;
    jm_rational *const a = jm_calloc_array(n * n, sizeof *a);
    jm_rational f = {0}, t = {0};
    jm_psd res = a == nullptr ? JM_PSD_UNKNOWN : JM_PSD_YES;
    for (int64_t k = 0; res == JM_PSD_YES && k < n; k++)
        for (int64_t p = q->start[k]; p < q->start[k + 1]; p++)
            if (!jm_rational_from_value(&a[k * n + q->index[p]], q->value[p], decimal))
                res = JM_PSD_UNKNOWN;
    for (int64_t k = 0; res == JM_PSD_YES && k < n; k++) {
        const jm_rational *const d = &a[k * n + k];
        const int32_t sg = jm_rational_sign(d);
        if (sg < 0)
            res = JM_PSD_NO;
        for (int64_t j = k + 1; res == JM_PSD_YES && sg == 0 && j < n; j++)
            if (!jm_rational_is_zero(&a[k * n + j]))
                res = JM_PSD_NO;
        for (int64_t i = k + 1; res == JM_PSD_YES && sg > 0 && i < n; i++) {
            if (jm_rational_is_zero(&a[k * n + i]))
                continue;
            if (!jm_rational_div(&f, &a[k * n + i], d))
                res = JM_PSD_UNKNOWN;
            for (int64_t j = i; res == JM_PSD_YES && j < n; j++)
                if (!jm_rational_is_zero(&a[k * n + j]) &&
                    (!jm_rational_mul(&t, &f, &a[k * n + j]) ||
                     !jm_rational_sub(&a[i * n + j], &a[i * n + j], &t)))
                    res = JM_PSD_UNKNOWN;
        }
    }
    jm_rational_free_array(a, a != nullptr ? n * n : 0);
    jm_rational_free(&f);
    jm_rational_free(&t);
    return res;
}

static jm_dixon *whole_matrix(const symmetric *q, bool decimal, bool *keep,
                              jm_rational *scale)
{
    const int64_t n = q->n, nnz = q->start[n];
    jm_bigint *const v = jm_calloc_array(nnz + 1, sizeof *v);
    const jm_bigint **const at = jm_alloc_array(nnz + 1, sizeof *at);
    jm_rational *const r = jm_calloc_array(nnz + 1, sizeof *r);
    jm_nat den = {0};
    jm_dixon *D = nullptr;
    bool ok = v != nullptr && at != nullptr && r != nullptr;
    for (int64_t k = 0; ok && k < n; k++) {
        const int64_t from = q->start[k], m = q->start[k + 1] - from;
        for (int64_t p = from; ok && p < from + m; p++) {
            at[p] = &v[p];
            ok = jm_rational_from_value(&r[p], q->value[p], decimal);
        }
        ok = ok && jm_common_den(r + from, m, &den);
        for (int64_t p = from; ok && p < from + m; p++)
            ok = jm_over_den(&r[p], &den, &v[p]);
        if (ok && scale != nullptr) {
            jm_rational_set_i64(&scale[k], 1);
            ok = jm_nat_copy(&scale[k].num.mag, &den);
        }
    }
    if (ok && keep != nullptr)
        ok = jm_dixon_independent(n, q->start, q->index, at, keep);
    else if (ok)
        D = jm_dixon_new(n, q->start, q->index, at);
    for (int64_t p = 0; v != nullptr && p < nnz; p++)
        jm_bigint_free(&v[p]);
    jm_rational_free_array(r, r != nullptr ? nnz : 0);
    free(v);
    free(at);
    jm_nat_free(&den);
    return D;
}

static jm_psd rest_follows(const symmetric *q, const symmetric *base,
                           const int64_t *pos, const bool *keep, bool decimal)
{
    const int64_t n = q->n, k = base->n;
    jm_rational *const scale = jm_calloc_array(k, sizeof *scale);
    jm_rational *const rhs = jm_calloc_array(k, sizeof *rhs);
    int64_t *const index = jm_alloc_array(n, sizeof *index);
    double *const value = jm_alloc_array(n, sizeof *value);
    jm_dixon *const D = scale != nullptr && rhs != nullptr && index != nullptr &&
                                value != nullptr
                            ? whole_matrix(base, decimal, nullptr, scale) : nullptr;
    jm_psd res = D != nullptr ? JM_PSD_YES : JM_PSD_UNKNOWN;
    jm_ratvec w = {0};
    jm_ratsum sum = {0};
    jm_rational a = {0}, got = {0};
    int64_t work = 0;
    for (int64_t j = 0; res == JM_PSD_YES && j < n; j++) {
        if (keep[j])
            continue;
        for (int64_t i = 0; i < k; i++)
            jm_rational_set_zero(&rhs[i]);
        bool ok = true;
        for (int64_t p = q->start[j]; ok && p < q->start[j + 1]; p++) {
            const int64_t i = pos[q->index[p]];
            if (i >= 0)
                ok = jm_rational_from_value(&rhs[i], q->value[p], decimal) &&
                     jm_rational_mul(&rhs[i], &rhs[i], &scale[i]);
        }
        if (!ok || jm_dixon_over(D, true, rhs, jm_exact_work(PSD_WORK),
                                 jm_exact_bytes(), &w, &work) != JM_DIXON_DONE)
            res = JM_PSD_UNKNOWN;
        for (int64_t i = 0; res == JM_PSD_YES && i < n; i++) {
            if (keep[i])
                continue;
            int64_t m = 0;
            double want = 0.0;
            for (int64_t p = q->start[i]; p < q->start[i + 1]; p++) {
                if (pos[q->index[p]] >= 0) {
                    index[m] = pos[q->index[p]];
                    value[m++] = q->value[p];
                } else if (q->index[p] == j) {
                    want = q->value[p];
                }
            }
            int cmp = 1;
            if (!jm_ratvec_dot(&w, m, index, value, decimal, nullptr, false, &sum,
                               &got) ||
                !jm_rational_from_value(&a, want, decimal) ||
                !jm_rational_cmp_checked(&a, &got, &cmp) || cmp != 0)
                res = JM_PSD_UNKNOWN;
        }
    }
    jm_dixon_free(D);
    jm_rational_free_array(scale, scale != nullptr ? k : 0);
    jm_rational_free_array(rhs, rhs != nullptr ? k : 0);
    free(index);
    free(value);
    jm_ratvec_free(&w);
    jm_ratsum_free(&sum);
    jm_rational_free(&a);
    jm_rational_free(&got);
    return res;
}

static jm_psd low_rank_proof(const symmetric *q, bool decimal)
{
    const int64_t n = q->n;
    bool *const keep = jm_calloc_array(n, sizeof *keep);
    int64_t *const list = jm_alloc_array(n, sizeof *list);
    int64_t *const pos = jm_alloc_array(n, sizeof *pos);
    symmetric base = {0};
    jm_psd res = JM_PSD_UNKNOWN;
    int64_t k = 0;
    if (keep != nullptr && list != nullptr && pos != nullptr) {
        (void)whole_matrix(q, decimal, keep, nullptr);
        for (int64_t i = 0; i < n; i++) {
            pos[i] = -1;
            if (keep[i])
                list[k++] = i;
        }
        if (k == n)
            res = pair_proof(q, decimal);
        else if (k > 0 && part_of(q, list, k, pos, &base) &&
                 (float_proof(&base) == JM_PSD_YES ||
                  pair_proof(&base, decimal) == JM_PSD_YES)) {
            for (int64_t i = 0; i < k; i++)
                pos[list[i]] = i;
            res = rest_follows(q, &base, pos, keep, decimal);
        }
    }
    jm_symmetric_free(&base);
    free(keep);
    free(list);
    free(pos);
    return res;
}

static jm_psd one_proof(const symmetric *q, bool decimal)
{
    if (q->n <= PSD_EXACT_SMALL)
        return exact_proof(q, decimal);
    jm_psd res = float_proof(q);
    if (res == JM_PSD_UNKNOWN)
        res = low_rank_proof(q, decimal);
    if (res == JM_PSD_UNKNOWN && q->n <= PSD_EXACT_MOST)
        res = exact_proof(q, decimal);
    return res;
}

bool jm_quadratic_value(const jaos_model *m, const jm_symmetric *q, double sigma,
                        bool decimal, const jm_ratvec *x, jm_rational *out)
{
    jm_rational g = {0}, two = {0};
    jm_ratsum s = {0}, t = {0};
    jm_bigint minus = {0};
    bool ok = jm_rational_from_value(&g, sigma * m->obj_offset, decimal) &&
              jm_ratsum_start(&s, &g);
    jm_rational_set_i64(&two, 2);
    for (int64_t j = 0; ok && j < m->num_col; j++) {
        if (jm_bigint_is_zero(&x->v[j]))
            continue;
        const int64_t from = q->start[j];
        jm_rational half = {0};
        ok = jm_rational_from_value(&g, sigma * m->col_cost[j], decimal) &&
             jm_rational_mul(&g, &g, &two) &&
             jm_ratvec_dot(x, q->start[j + 1] - from, q->index + from,
                           q->value + from, decimal, &g, false, &t, &half);
        if (ok && !jm_rational_is_zero(&half)) {
            ok = jm_bigint_copy(&minus, &x->v[j]) &&
                 jm_nat_mul(&half.den, &half.den, &x->den) &&
                 jm_nat_shl(&half.den, &half.den, 1);
            jm_bigint_neg(&minus);
            ok = ok && jm_ratsum_sub(&s, &minus, &half);
        }
        jm_rational_free(&half);
    }
    ok = ok && jm_ratsum_take(&s, out, true);
    jm_rational_free(&g);
    jm_rational_free(&two);
    jm_ratsum_free(&s);
    jm_ratsum_free(&t);
    jm_bigint_free(&minus);
    return ok;
}

jm_psd jm_symmetric_psd(const jm_symmetric *q, bool decimal)
{
    const int64_t nc = q->n;
    int64_t *const list = jm_alloc_array(nc + 1, sizeof *list);
    int64_t *const pos = jm_alloc_array(nc + 1, sizeof *pos);
    bool *const seen = jm_calloc_array(nc + 1, sizeof *seen);
    jm_psd res = list != nullptr && pos != nullptr && seen != nullptr
                     ? JM_PSD_YES : JM_PSD_UNKNOWN;
    for (int64_t j = 0; pos != nullptr && j < nc; j++)
        pos[j] = -1;
    for (int64_t j = 0; res == JM_PSD_YES && j < nc; j++) {
        if (seen[j])
            continue;
        int64_t n = 0;
        list[n++] = j;
        seen[j] = true;
        for (int64_t k = 0; k < n; k++)
            for (int64_t p = q->start[list[k]]; p < q->start[list[k] + 1]; p++)
                if (!seen[q->index[p]]) {
                    seen[q->index[p]] = true;
                    list[n++] = q->index[p];
                }
        if (n == 1) {
            if (q->start[j + 1] > q->start[j] && q->value[q->start[j]] < 0.0)
                res = JM_PSD_NO;
            continue;
        }
        symmetric part = {0};
        res = part_of(q, list, n, pos, &part) ? one_proof(&part, decimal)
                                              : JM_PSD_UNKNOWN;
        jm_symmetric_free(&part);
    }
    free(list);
    free(pos);
    free(seen);
    return res;
}

jm_psd jm_quadratic_psd(const jaos_model *m, bool decimal)
{
    symmetric q = {0};
    const jm_psd res = jm_symmetric_of(m, m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0, &q)
                           ? jm_symmetric_psd(&q, decimal) : JM_PSD_UNKNOWN;
    jm_symmetric_free(&q);
    return res;
}
