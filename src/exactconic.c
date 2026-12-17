/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr int CONE_POINT_BITS = 40;
constexpr double CONE_NUDGE = 1e-3;
constexpr double CONE_STEPS[] = {1e-8, 1e-7, 1e-6, 1e-5, 1e-4};
constexpr double CONE_FIRM = 1e-5;
constexpr int CONE_ROUNDS = 5;
constexpr int CONE_LONG_ROUNDS = 80;
constexpr double CONE_LONG_END = 1e-280;
constexpr double CONE_RIDGE = 1e-12;
constexpr double CONE_GAP = 1e-3;
constexpr int64_t CONE_WORK = (int64_t)1 << 38;

typedef enum {
    CORRECT_QUICK = 0,
    CORRECT_LONG,
    CORRECT_SHORT,
} correction;

typedef struct {
    const jaos_model *m;
    bool soft;
    int64_t nc, nr;
    double sigma;
    bool decimal;
    jm_symmetric cost_q, *row_q;
    int8_t *row_sign;
    bool *member;
    int64_t *half;
    const char *why;
    int64_t bad_row, bad_col;
} xcone;

static const char CONE_NUMBER[] = "a number in the proof outgrew the limb budget";
static const char CONE_MEMORY[] = "out of memory";

static bool gone(xcone *X, const char *why)
{
    X->why = why;
    return false;
}

static bool number(const xcone *X, jm_rational *r, double v)
{
    return jm_rational_from_value(r, v, X->decimal);
}

static bool row_matrix(const jaos_model *m, int64_t i, jm_symmetric *q)
{
    const int64_t nc = m->num_col;
    const int64_t from = m->rq_start != nullptr ? m->rq_start[i] : 0;
    const int64_t to = m->rq_start != nullptr ? m->rq_start[i + 1] : 0;
    if (from == to)
        return true;
    int64_t *const at = jm_calloc_array(nc + 1, sizeof *at);
    q->n = nc;
    q->start = jm_calloc_array(nc + 1, sizeof *q->start);
    q->index = jm_alloc_array(2 * (to - from) + 1, sizeof *q->index);
    q->value = jm_alloc_array(2 * (to - from) + 1, sizeof *q->value);
    if (at == nullptr || q->start == nullptr || q->index == nullptr ||
        q->value == nullptr) {
        free(at);
        return false;
    }
    for (int64_t t = from; t < to; t++) {
        q->start[m->rq_i[t] + 1]++;
        if (m->rq_i[t] != m->rq_j[t])
            q->start[m->rq_j[t] + 1]++;
    }
    for (int64_t j = 0; j < nc; j++) {
        q->start[j + 1] += q->start[j];
        at[j] = q->start[j];
    }
    for (int64_t t = from; t < to; t++) {
        const int64_t a = m->rq_i[t], b = m->rq_j[t];
        q->index[at[a]] = b;
        q->value[at[a]++] = m->rq_v[t];
        if (a != b) {
            q->index[at[b]] = a;
            q->value[at[b]++] = m->rq_v[t];
        }
    }
    free(at);
    return true;
}

static void xcone_free(xcone *X)
{
    jm_symmetric_free(&X->cost_q);
    for (int64_t i = 0; X->row_q != nullptr && i < X->nr; i++)
        jm_symmetric_free(&X->row_q[i]);
    free(X->row_q);
    free(X->row_sign);
    free(X->member);
    free(X->half);
}

typedef struct {
    uint64_t key;
    int64_t col;
} shaped;

static int shaped_order(const void *a, const void *b)
{
    const shaped *const x = a, *const y = b;
    return x->key != y->key ? (x->key < y->key ? -1 : 1)
                            : (x->col > y->col) - (x->col < y->col);
}

static bool plain_column(const xcone *X, int64_t j)
{
    const jaos_model *const m = X->m;
    if (X->member[j] || !isfinite(m->col_lower[j]) || isfinite(m->col_upper[j]) ||
        m->a_start[j] == m->a_start[j + 1] ||
        (X->cost_q.n > 0 && X->cost_q.start[j] != X->cost_q.start[j + 1]))
        return false;
    for (int64_t i = 0; i < X->nr; i++)
        if (X->row_q[i].n > 0 && X->row_q[i].start[j] != X->row_q[i].start[j + 1])
            return false;
    return true;
}

static bool opposite(const jaos_model *m, int64_t j, int64_t k)
{
    const int64_t n = m->a_start[j + 1] - m->a_start[j];
    if (m->a_start[k + 1] - m->a_start[k] != n || m->col_cost[j] != -m->col_cost[k])
        return false;
    for (int64_t t = 0; t < n; t++)
        if (m->a_index[m->a_start[j] + t] != m->a_index[m->a_start[k] + t] ||
            m->a_value[m->a_start[j] + t] != -m->a_value[m->a_start[k] + t])
            return false;
    return true;
}

static bool find_halves(xcone *X)
{
    const jaos_model *const m = X->m;
    shaped *const at = jm_alloc_array(X->nc + 1, sizeof *at);
    X->half = jm_alloc_array(X->nc + 1, sizeof *X->half);
    if (at == nullptr || X->half == nullptr) {
        free(at);
        return false;
    }
    int64_t n = 0;
    for (int64_t j = 0; j < X->nc; j++) {
        X->half[j] = -1;
        if (!plain_column(X, j))
            continue;
        uint64_t key = 0;
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            const double v = fabs(m->a_value[p]);
            uint64_t bits = 0;
            memcpy(&bits, &v, sizeof bits);
            key += ((uint64_t)m->a_index[p] * 2 + 1) * 0x9e3779b97f4a7c15u *
                   (bits ^ bits >> 29);
        }
        at[n++] = (shaped){ .key = key, .col = j };
    }
    qsort(at, (size_t)n, sizeof *at, shaped_order);
    for (int64_t t = 0; t < n; t++)
        for (int64_t u = t + 1; X->half[at[t].col] < 0 && u < n && at[u].key == at[t].key;
             u++)
            if (X->half[at[u].col] < 0 && opposite(m, at[t].col, at[u].col)) {
                X->half[at[t].col] = at[u].col;
                X->half[at[u].col] = at[t].col;
            }
    free(at);
    return true;
}

static void flip(jm_symmetric *q)
{
    for (int64_t p = 0; p < q->start[q->n]; p++)
        q->value[p] = -q->value[p];
}

static bool xcone_start(xcone *X, jaos_model *m, bool decimal)
{
    *X = (xcone){ .m = m, .nc = m->num_col, .nr = m->num_row, .decimal = decimal,
                  .sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0, .bad_row = -1,
                  .bad_col = -1 };
    X->row_q = jm_calloc_array(X->nr + 1, sizeof *X->row_q);
    X->row_sign = jm_calloc_array(X->nr + 1, sizeof *X->row_sign);
    X->member = jm_calloc_array(X->nc + 1, sizeof *X->member);
    if (X->row_q == nullptr || X->row_sign == nullptr || X->member == nullptr ||
        !jm_symmetric_of(m, X->sigma, &X->cost_q) ||
        jm_model_ensure_rowwise(m) != JAOS_OK)
        return gone(X, CONE_MEMORY);
    for (int64_t t = 0; m->num_cone > 0 && t < m->cone_start[m->num_cone]; t++)
        X->member[m->cone_col[t]] = true;
    if (jm_symmetric_psd(&X->cost_q, decimal) != JM_PSD_YES)
        return gone(X, "the quadratic objective has no exact proof of convexity");
    for (int64_t i = 0; i < X->nr; i++) {
        jm_symmetric *const q = &X->row_q[i];
        if (!row_matrix(m, i, q))
            return gone(X, CONE_MEMORY);
        if (q->n == 0)
            continue;
        X->row_sign[i] = isfinite(m->row_upper[i]) ? 1 : -1;
        if (X->row_sign[i] < 0)
            flip(q);
        if (jm_symmetric_psd(q, decimal) != JM_PSD_YES) {
            X->bad_row = i;
            return gone(X, "a quadratic row has no exact proof of convexity");
        }
        if (X->row_sign[i] < 0)
            flip(q);
    }
    return find_halves(X) || gone(X, CONE_MEMORY);
}

static bool form_value(const xcone *X, const jm_symmetric *q, const jm_rational *x,
                       jm_rational *out)
{
    jm_rational a = {0}, t = {0};
    bool ok = true;
    jm_rational_set_zero(out);
    for (int64_t j = 0; ok && q->n > 0 && j < X->nc; j++)
        for (int64_t p = q->start[j]; ok && p < q->start[j + 1]; p++) {
            if (jm_rational_is_zero(&x[j]) || jm_rational_is_zero(&x[q->index[p]]))
                continue;
            ok = number(X, &a, q->value[p]) && jm_rational_mul(&t, &a, &x[j]) &&
                 jm_rational_mul(&t, &t, &x[q->index[p]]) &&
                 jm_rational_add(out, out, &t);
        }
    ok = ok && jm_rational_scale2(out, -1);
    jm_rational_free(&a);
    jm_rational_free(&t);
    return ok;
}

static bool sides_hold(const xcone *X, const jm_rational *v, double lo, double hi,
                       bool *holds)
{
    jm_rational b = {0};
    int c = 0;
    bool ok = true;
    if (isfinite(lo)) {
        ok = number(X, &b, lo) && jm_rational_cmp_checked(v, &b, &c);
        *holds = *holds && c >= 0;
    }
    if (ok && isfinite(hi)) {
        ok = number(X, &b, hi) && jm_rational_cmp_checked(v, &b, &c);
        *holds = *holds && c <= 0;
    }
    jm_rational_free(&b);
    return ok;
}

static bool cone_holds(const jaos_model *m, int64_t k, const jm_rational *x,
                       bool *holds)
{
    const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
    const bool rotated = m->cone_type[k] == JAOS_CONE_ROTATED;
    const jm_rational *const h = &x[m->cone_col[b]];
    const jm_rational *const g = rotated ? &x[m->cone_col[b + 1]] : h;
    jm_rational room = {0}, t = {0};
    if (jm_rational_sign(h) < 0 || jm_rational_sign(g) < 0)
        *holds = false;
    bool ok = jm_rational_mul(&room, h, g) &&
              (!rotated || jm_rational_scale2(&room, 1));
    for (int64_t p = b + 1 + rotated; ok && p < e; p++) {
        const jm_rational *const w = &x[m->cone_col[p]];
        if (!jm_rational_is_zero(w))
            ok = jm_rational_mul(&t, w, w) && jm_rational_sub(&room, &room, &t);
    }
    *holds = *holds && jm_rational_sign(&room) >= 0;
    jm_rational_free(&room);
    jm_rational_free(&t);
    return ok;
}

static bool point_value(xcone *X, const jm_rational *x, jm_rational *out, bool *holds)
{
    const jaos_model *const m = X->m;
    jm_rational v = {0}, a = {0}, t = {0};
    bool ok = number(X, out, X->sigma * m->obj_offset);
    *holds = true;
    for (int64_t j = 0; ok && *holds && j < X->nc; j++) {
        ok = sides_hold(X, &x[j], m->col_lower[j], m->col_upper[j], holds) &&
             number(X, &a, X->sigma * m->col_cost[j]) &&
             jm_rational_mul(&t, &a, &x[j]) && jm_rational_add(out, out, &t);
        if (!*holds)
            X->bad_col = j;
    }
    for (int64_t i = 0; ok && *holds && i < X->nr; i++) {
        ok = form_value(X, &X->row_q[i], x, &v);
        for (int64_t p = m->ar_start[i]; ok && p < m->ar_start[i + 1]; p++) {
            const jm_rational *const xj = &x[m->ar_index[p]];
            if (m->ar_value[p] != 0.0 && !jm_rational_is_zero(xj))
                ok = number(X, &a, m->ar_value[p]) && jm_rational_mul(&t, &a, xj) &&
                     jm_rational_add(&v, &v, &t);
        }
        ok = ok && sides_hold(X, &v, m->row_lower[i], m->row_upper[i], holds);
        if (!*holds)
            X->bad_row = i;
    }
    for (int64_t k = 0; ok && *holds && k < m->num_cone; k++) {
        ok = cone_holds(m, k, x, holds);
        if (!*holds)
            X->bad_col = m->cone_col[m->cone_start[k]];
    }
    ok = ok && (!*holds || (form_value(X, &X->cost_q, x, &v) &&
                            jm_rational_add(out, out, &v)));
    jm_rational_free(&v);
    jm_rational_free(&a);
    jm_rational_free(&t);
    return ok || gone(X, CONE_NUMBER);
}

static bool add_slope(const xcone *X, const jm_symmetric *q, const jm_rational *at,
                      const jm_rational *weight, jm_rational *slope)
{
    jm_rational a = {0}, t = {0};
    bool ok = true;
    for (int64_t j = 0; ok && q->n > 0 && j < X->nc; j++)
        for (int64_t p = q->start[j]; ok && p < q->start[j + 1]; p++) {
            if (jm_rational_is_zero(&at[q->index[p]]))
                continue;
            ok = number(X, &a, q->value[p]) &&
                 jm_rational_mul(&t, &a, &at[q->index[p]]) &&
                 (weight == nullptr || jm_rational_mul(&t, &t, weight)) &&
                 jm_rational_add(&slope[j], &slope[j], &t);
        }
    jm_rational_free(&a);
    jm_rational_free(&t);
    return ok;
}

static bool slopes(xcone *X, const jm_rational *y, const jm_rational *at,
                   jm_rational *d, jm_rational *base, bool *holds)
{
    const jaos_model *const m = X->m;
    jm_rational a = {0}, t = {0}, w = {0};
    bool ok = number(X, base, X->sigma * m->obj_offset) &&
              form_value(X, &X->cost_q, at, &t) && jm_rational_sub(base, base, &t);
    *holds = true;
    for (int64_t j = 0; ok && j < X->nc; j++)
        ok = number(X, &d[j], X->sigma * m->col_cost[j]);
    ok = ok && add_slope(X, &X->cost_q, at, nullptr, d);
    for (int64_t i = 0; ok && *holds && i < X->nr; i++) {
        const int32_t sg = jm_rational_sign(&y[i]);
        if (sg == 0)
            continue;
        const double side = sg > 0 ? m->row_lower[i] : m->row_upper[i];
        const int8_t curve = X->row_sign[i];
        if (!isfinite(side) || (curve != 0 && (sg > 0) != (curve < 0))) {
            *holds = false;
            X->bad_row = i;
            break;
        }
        ok = number(X, &a, side) && form_value(X, &X->row_q[i], at, &t) &&
             jm_rational_add(&a, &a, &t) && jm_rational_mul(&a, &a, &y[i]) &&
             jm_rational_add(base, base, &a) && jm_rational_copy(&w, &y[i]);
        jm_rational_neg(&w);
        ok = ok && add_slope(X, &X->row_q[i], at, &w, d);
        for (int64_t p = m->ar_start[i]; ok && p < m->ar_start[i + 1]; p++)
            if (m->ar_value[p] != 0.0)
                ok = number(X, &a, m->ar_value[p]) && jm_rational_mul(&t, &a, &w) &&
                     jm_rational_add(&d[m->ar_index[p]], &d[m->ar_index[p]], &t);
    }
    jm_rational_free(&a);
    jm_rational_free(&t);
    jm_rational_free(&w);
    return ok || gone(X, CONE_NUMBER);
}

static bool multiplier_value(xcone *X, const jm_rational *y, const jm_rational *at,
                             const jm_rational *own, jm_rational *d,
                             jm_rational *out, bool *holds)
{
    const jaos_model *const m = X->m;
    jm_rational a = {0};
    bool ok = slopes(X, y, at, d, out, holds);
    for (int64_t j = 0; ok && *holds && j < X->nc; j++)
        if (X->member[j] && !jm_rational_is_zero(&own[j]))
            ok = jm_rational_sub(&d[j], &d[j], &own[j]);
    for (int64_t k = 0; ok && *holds && k < m->num_cone; k++) {
        ok = cone_holds(m, k, d, holds);
        if (!*holds)
            X->bad_col = m->cone_col[m->cone_start[k]];
    }
    for (int64_t j = 0; ok && *holds && j < X->nc; j++) {
        const jm_rational *const left = X->member[j] ? &own[j] : &d[j];
        const int32_t sg = jm_rational_sign(left);
        if (sg == 0)
            continue;
        const double b = sg > 0 ? m->col_lower[j] : m->col_upper[j];
        if (!isfinite(b)) {
            *holds = false;
            X->bad_col = j;
            break;
        }
        ok = number(X, &a, b) && jm_rational_mul(&a, &a, left) &&
             jm_rational_add(out, out, &a);
    }
    jm_rational_free(&a);
    return ok || gone(X, CONE_NUMBER);
}

typedef struct {
    int64_t row, col;
} place;

typedef struct {
    int64_t n, cap_e, cap_v;
    place *e;
    jm_rational *v;
} entries;

static void entries_free(entries *E)
{
    for (int64_t k = 0; k < E->cap_v; k++)
        jm_rational_free(&E->v[k]);
    free(E->e);
    free(E->v);
    *E = (entries){0};
}

static jm_rational *entry_add(entries *E, int64_t row, int64_t col)
{
    if (!JM_GROW(E->e, E->cap_e, E->n + 1))
        return nullptr;
    if (E->n + 1 > E->cap_v) {
        const int64_t cap = 2 * E->cap_v + 64;
        jm_rational *const v = realloc(E->v, (size_t)cap * sizeof *v);
        if (v == nullptr)
            return nullptr;
        memset(v + E->cap_v, 0, (size_t)(cap - E->cap_v) * sizeof *v);
        E->v = v;
        E->cap_v = cap;
    }
    E->e[E->n] = (place){row, col};
    return &E->v[E->n++];
}

typedef struct {
    int64_t *start, *row;
    jm_bigint *v;
    const jm_bigint **at;
    int64_t nnz;
} packed;

static void packed_free(packed *P)
{
    for (int64_t k = 0; P->v != nullptr && k < P->nnz; k++)
        jm_bigint_free(&P->v[k]);
    free(P->start);
    free(P->row);
    free(P->v);
    free(P->at);
    *P = (packed){0};
}

static bool pack(const entries *E, int64_t n, const int64_t *major, bool by_row,
                 const int64_t *minor, jm_rational *scale, packed *P)
{
    int64_t *const fill = jm_calloc_array(n + 1, sizeof *fill);
    const jm_rational **const from = jm_alloc_array(E->n + 1, sizeof *from);
    jm_rational *const line = jm_calloc_array(n + 1, sizeof *line);
    jm_nat den = {0};
    P->start = jm_calloc_array(n + 1, sizeof *P->start);
    P->row = jm_alloc_array(E->n + 1, sizeof *P->row);
    P->v = jm_calloc_array(E->n + 1, sizeof *P->v);
    P->at = jm_alloc_array(E->n + 1, sizeof *P->at);
    P->nnz = E->n;
    bool ok = fill && from && line && P->start && P->row && P->v && P->at;
    for (int turn = 0; ok && turn < 2; turn++) {
        for (int64_t k = 0; k < E->n; k++) {
            const int64_t a = major[by_row ? E->e[k].row : E->e[k].col];
            const int64_t b = minor[by_row ? E->e[k].col : E->e[k].row];
            if (a < 0 || b < 0)
                continue;
            if (turn == 0) {
                P->start[a + 1]++;
                continue;
            }
            P->row[fill[a]] = b;
            from[fill[a]++] = &E->v[k];
        }
        for (int64_t a = 0; turn == 0 && a < n; a++) {
            P->start[a + 1] += P->start[a];
            fill[a] = P->start[a];
        }
    }
    for (int64_t a = 0; ok && a < n; a++) {
        const int64_t s = P->start[a], len = P->start[a + 1] - s;
        for (int64_t t = 0; ok && t < len; t++)
            ok = jm_rational_copy(&line[t], from[s + t]);
        ok = ok && jm_common_den(line, len, &den);
        for (int64_t t = 0; ok && t < len; t++) {
            ok = jm_over_den(&line[t], &den, &P->v[s + t]);
            P->at[s + t] = &P->v[s + t];
        }
        if (ok && scale != nullptr) {
            jm_rational_set_i64(&scale[a], 1);
            ok = jm_nat_copy(&scale[a].num.mag, &den);
        }
    }
    jm_rational_free_array(line, line != nullptr ? n : 0);
    jm_nat_free(&den);
    free(fill);
    free(from);
    return ok;
}

static bool choose(const entries *E, int64_t n, int64_t *major, bool by_row,
                   const int64_t *minor, int64_t count, int64_t *chosen)
{
    packed P = {0};
    bool *const keep = jm_calloc_array(n + 1, sizeof *keep);
    const bool ok = keep != nullptr &&
                    pack(E, n, major, by_row, minor, nullptr, &P) &&
                    jm_dixon_independent(n, P.start, P.row, P.at, keep);
    int64_t k = 0;
    for (int64_t i = 0; ok && i < count; i++)
        if (major[i] >= 0)
            major[i] = keep[major[i]] ? k++ : -1;
    *chosen = k;
    packed_free(&P);
    free(keep);
    return ok;
}

static int64_t short_basis(const jaos_model *like, const entries *E, int64_t nrow,
                        int64_t ncol, const double *weight, const jm_rational *rhs,
                        double nudge, int64_t *r, int64_t *c)
{
    const int64_t n2 = 2 * ncol;
    int64_t *const start = jm_calloc_array(n2 + 3, sizeof *start);
    int64_t *const index = jm_alloc_array(2 * E->n + 1, sizeof *index);
    double *const value = jm_alloc_array(2 * E->n + 1, sizeof *value);
    double *const cost = jm_alloc_array(n2 + 1, sizeof *cost);
    double *const lo = jm_calloc_array(n2 + 1, sizeof *lo);
    double *const hi = jm_alloc_array(n2 + 1, sizeof *hi);
    double *const side = jm_alloc_array(nrow + 1, sizeof *side);
    jaos_basis_status *const cs = jm_alloc_array(n2 + 1, sizeof *cs);
    jaos_basis_status *const rs = jm_alloc_array(nrow + 1, sizeof *rs);
    jaos_model *f = nullptr;
    bool ok = start && index && value && cost && lo && hi && side && cs && rs &&
              jaos_model_new(&f) == JAOS_OK;
    double most = 0.0;
    for (int64_t i = 0; ok && i < nrow; i++) {
        side[i] = jm_rational_to_double(&rhs[i]);
        most = fmax(most, fabs(side[i]));
    }
    for (int64_t i = 0; ok && i < nrow; i++)
        side[i] = (most > 0.0 ? scalbn(side[i], -ilogb(most)) : 0.0) +
                  nudge * (1.0 + (double)(i * 7919 % 1009) / 1009.0);
    for (int64_t k = 0; ok && k < E->n; k++) {
        start[2 * E->e[k].col + 2]++;
        start[2 * E->e[k].col + 3]++;
    }
    for (int64_t j = 0; ok && j < n2; j++) {
        hi[j] = INFINITY;
        cost[j] = 1.0 / sqrt(weight[j / 2]);
    }
    for (int64_t j = 0; ok && j <= n2; j++)
        start[j + 1] += start[j];
    for (int64_t k = 0; ok && k < E->n; k++)
        for (int half = 0; half < 2; half++) {
            const int64_t at = start[2 * E->e[k].col + half + 1]++;
            const double v = jm_rational_to_double(&E->v[k]);
            index[at] = E->e[k].row;
            value[at] = half == 0 ? v : -v;
        }
    if (ok) {
        f->cfg.threads = like->cfg.threads;
        ok = jaos_load_lp(f, n2, nrow, JAOS_MINIMIZE, 0.0, cost, lo, hi, side, side,
                          2 * E->n, start, index, value) == JAOS_OK &&
             jaos_solve(f) == JAOS_OK && f->solve_status == JAOS_SOLVE_OPTIMAL &&
             jaos_basis(f, cs, rs) == JAOS_OK;
    }
    int64_t kr = 0, kc = 0;
    for (int64_t i = 0; ok && i < nrow; i++)
        r[i] = rs[i] == JAOS_BASIS_BASIC ? -1 : kr++;
    for (int64_t j = 0; ok && j < ncol; j++)
        c[j] = cs[2 * j] == JAOS_BASIS_BASIC || cs[2 * j + 1] == JAOS_BASIS_BASIC
                   ? kc++ : -1;
    void *const all[] = {start, index, value, cost, lo, hi, side, cs, rs};
    for (size_t k = 0; k < sizeof all / sizeof *all; k++)
        free(all[k]);
    jaos_model_free(f);
    return ok && kr == kc ? kr : 0;
}

static bool least_change(xcone *X, const entries *E, int64_t nrow, int64_t ncol,
                         const double *weight, bool short_one,
                         const jm_rational *rhs, jm_rational *out)
{
    const int64_t big = nrow > ncol ? nrow : ncol;
    int64_t *const r = jm_alloc_array(nrow + 1, sizeof *r);
    int64_t *const c = jm_alloc_array(ncol + 1, sizeof *c);
    int64_t *const r2 = jm_alloc_array(nrow + 1, sizeof *r2);
    int64_t *const c2 = jm_alloc_array(ncol + 1, sizeof *c2);
    jm_rational *const scale = jm_calloc_array(big + 1, sizeof *scale);
    jm_rational *const b = jm_calloc_array(big + 1, sizeof *b);
    packed P = {0};
    jm_dixon *D = nullptr;
    jm_ratvec u = {0};
    int64_t kr = 0, kc = 0, work = 0;
    bool ok = r && c && r2 && c2 && scale && b;
    if (ok && short_one) {
        kr = short_basis(X->m, E, nrow, ncol, weight, rhs, 0.0, r, c);
        if (kr < nrow &&
            short_basis(X->m, E, nrow, ncol, weight, rhs, CONE_NUDGE, r2, c2) == nrow) {
            memcpy(r, r2, (size_t)nrow * sizeof *r);
            memcpy(c, c2, (size_t)ncol * sizeof *c);
            kr = nrow;
        }
    }
    if (ok && kr == 0) {
        for (int64_t i = 0; i < nrow; i++)
            r[i] = i;
        for (int64_t j = 0; j < ncol; j++)
            c[j] = j;
        ok = choose(E, big, r, true, c, nrow, &kr) &&
             choose(E, big, c, false, r, ncol, &kc) && kr == kc;
    }
    for (int64_t j = 0; ok && j < ncol; j++)
        jm_rational_set_zero(&out[j]);
    if (ok && kr > 0) {
        ok = pack(E, kr, r, true, c, scale, &P);
        if (ok)
            D = jm_dixon_new(kr, P.start, P.row, P.at);
        ok = D != nullptr;
        for (int64_t i = 0; ok && i < nrow; i++)
            if (r[i] >= 0)
                ok = jm_rational_mul(&b[r[i]], &rhs[i], &scale[r[i]]);
        ok = ok && jm_dixon_over(D, true, b, jm_exact_work(CONE_WORK),
                                 jm_exact_bytes(), &u, &work) == JM_DIXON_DONE;
        for (int64_t j = 0; ok && j < ncol; j++)
            if (c[j] >= 0 && !jm_bigint_is_zero(&u.v[c[j]]))
                ok = jm_rational_from_bigint(&out[j], &u.v[c[j]]) &&
                     jm_nat_copy(&out[j].den, &u.den) && jm_rational_reduce(&out[j]);
    }
    jm_dixon_free(D);
    jm_ratvec_free(&u);
    packed_free(&P);
    jm_rational_free_array(scale, scale != nullptr ? big : 0);
    jm_rational_free_array(b, b != nullptr ? big : 0);
    free(r);
    free(c);
    free(r2);
    free(c2);
    return ok || gone(X, "no exact correction of the floating-point answer came");
}

static bool short_value(jm_rational *r, double v);

typedef struct {
    int64_t *rstart, *rpos, *cstart, *cpos;
    double *v;
} crossed;

static void crossed_free(crossed *C)
{
    free(C->rstart);
    free(C->rpos);
    free(C->cstart);
    free(C->cpos);
    free(C->v);
}

static bool cross(const entries *E, int64_t nrow, int64_t ncol, crossed *C)
{
    C->rstart = jm_calloc_array(nrow + 2, sizeof *C->rstart);
    C->cstart = jm_calloc_array(ncol + 2, sizeof *C->cstart);
    C->rpos = jm_alloc_array(E->n + 1, sizeof *C->rpos);
    C->cpos = jm_alloc_array(E->n + 1, sizeof *C->cpos);
    C->v = jm_alloc_array(E->n + 1, sizeof *C->v);
    if (!C->rstart || !C->cstart || !C->rpos || !C->cpos || !C->v)
        return false;
    for (int64_t k = 0; k < E->n; k++) {
        C->rstart[E->e[k].row + 2]++;
        C->cstart[E->e[k].col + 2]++;
        C->v[k] = jm_rational_to_double(&E->v[k]);
    }
    for (int64_t i = 0; i < nrow; i++)
        C->rstart[i + 2] += C->rstart[i + 1];
    for (int64_t j = 0; j < ncol; j++)
        C->cstart[j + 2] += C->cstart[j + 1];
    for (int64_t k = 0; k < E->n; k++) {
        C->rpos[C->rstart[E->e[k].row + 1]++] = k;
        C->cpos[C->cstart[E->e[k].col + 1]++] = k;
    }
    return true;
}

static bool normal_factor(const entries *E, const crossed *C, int64_t nrow,
                          const double *weight, double *even, jm_chol *L)
{
    int64_t *const start = jm_calloc_array(nrow + 1, sizeof *start);
    int64_t *const seen = jm_alloc_array(nrow + 1, sizeof *seen);
    double *const sum = jm_calloc_array(nrow + 1, sizeof *sum);
    int64_t *index = nullptr, cap_i = 0, cap_v = 0, n = 0;
    double *value = nullptr;
    bool ok = start != nullptr && seen != nullptr && sum != nullptr;
    for (int64_t i = 0; ok && i < nrow; i++)
        seen[i] = -1;
    for (int64_t i = 0; ok && i < nrow; i++) {
        const int64_t from = n;
        ok = JM_GROW(index, cap_i, n + 1) && JM_GROW(value, cap_v, n + 1);
        if (!ok)
            break;
        index[n++] = i;
        seen[i] = i;
        for (int64_t p = C->rstart[i]; ok && p < C->rstart[i + 1]; p++) {
            const int64_t k = C->rpos[p], c = E->e[k].col;
            const double f = C->v[k] * weight[c];
            for (int64_t q = C->cstart[c]; ok && q < C->cstart[c + 1]; q++) {
                const int64_t r = E->e[C->cpos[q]].row;
                if (seen[r] != i) {
                    ok = JM_GROW(index, cap_i, n + 1) && JM_GROW(value, cap_v, n + 1);
                    if (!ok)
                        break;
                    index[n++] = r;
                    seen[r] = i;
                }
                sum[r] += f * C->v[C->cpos[q]];
            }
        }
        for (int64_t t = from; ok && t < n; t++) {
            value[t] = sum[index[t]];
            sum[index[t]] = 0.0;
        }
        if (ok)
            even[i] = value[from] > 0.0 ? scalbn(1.0, -ilogb(value[from]) / 2) : 0.0;
        start[i + 1] = n;
    }
    jm_work w = {0};
    for (int64_t i = 0; ok && i < nrow; i++) {
        for (int64_t p = start[i]; p < start[i + 1]; p++)
            value[p] *= even[i] * even[index[p]];
        value[start[i]] += even[i] > 0.0 ? CONE_RIDGE : 1.0;
    }
    ok = ok && jm_chol_symbolic(L, nrow, start, index, &w) == JAOS_OK &&
         jm_ldlt_numeric(L, value, nullptr, 1e-3 * CONE_RIDGE, &w) == JAOS_OK;
    free(start);
    free(seen);
    free(sum);
    free(index);
    free(value);
    return ok;
}

static double largest(const jm_rational *r, int64_t n, double *b)
{
    double most = 0.0;
    for (int64_t i = 0; i < n; i++) {
        b[i] = jm_rational_to_double(&r[i]);
        most = fmax(most, fabs(b[i]));
    }
    return most;
}

static bool apply_step(const entries *E, const crossed *C, int64_t ncol,
                       const double *step, bool back, jm_rational *rhs,
                       jm_rational *out)
{
    jm_rational v = {0}, t = {0};
    bool ok = true;
    for (int64_t c = 0; ok && c < ncol; c++) {
        if (step[c] == 0.0)
            continue;
        ok = short_value(&v, back ? -step[c] : step[c]) &&
             jm_rational_add(&out[c], &out[c], &v);
        for (int64_t p = C->cstart[c]; ok && p < C->cstart[c + 1]; p++) {
            const int64_t k = C->cpos[p], i = E->e[k].row;
            ok = jm_rational_mul(&t, &E->v[k], &v) && jm_rational_sub(&rhs[i], &rhs[i], &t);
        }
    }
    jm_rational_free(&v);
    jm_rational_free(&t);
    return ok;
}

static bool spread_change(xcone *X, const entries *E, int64_t nrow, int64_t ncol,
                          const double *weight, correction way, jm_rational *rhs,
                          jm_rational *out)
{
    const int rounds = way == CORRECT_LONG ? CONE_LONG_ROUNDS : CONE_ROUNDS;
    const double end = way == CORRECT_LONG ? CONE_LONG_END : 0.0;
    crossed C = {0};
    jm_chol L;
    jm_work w = {0};
    jm_rational *const last = jm_calloc_array(ncol + 1, sizeof *last);
    double *const b = jm_alloc_array(nrow + 1, sizeof *b);
    double *const even = jm_alloc_array(nrow + 1, sizeof *even);
    double *const step = jm_alloc_array(ncol + 1, sizeof *step);
    jm_chol_init(&L);
    bool ok = last && b && even && step && cross(E, nrow, ncol, &C);
    for (int64_t j = 0; ok && j < ncol; j++)
        jm_rational_set_zero(&out[j]);
    bool soft = ok && normal_factor(E, &C, nrow, weight, even, &L);
    double most = soft ? largest(rhs, nrow, b) : 0.0;
    for (int round = 0; soft && ok && most > end && round < rounds; round++) {
        for (int64_t i = 0; i < nrow; i++)
            b[i] *= even[i];
        jm_ldlt_solve(&L, b, &w);
        for (int64_t c = 0; c < ncol; c++) {
            double v = 0.0;
            for (int64_t p = C.cstart[c]; p < C.cstart[c + 1]; p++) {
                const int64_t i = E->e[C.cpos[p]].row;
                v += C.v[C.cpos[p]] * even[i] * b[i];
            }
            step[c] = isfinite(v * weight[c]) ? v * weight[c] : 0.0;
        }
        ok = apply_step(E, &C, ncol, step, false, rhs, out);
        const double now = ok ? largest(rhs, nrow, b) : INFINITY;
        if (ok && !(now < 0.5 * most)) {
            soft = false;
            if (!(now < most))
                ok = apply_step(E, &C, ncol, step, true, rhs, out);
        }
        most = now;
    }
    X->soft = soft;
    ok = ok ? least_change(X, E, nrow, ncol, weight, way == CORRECT_SHORT, rhs, last)
            : gone(X, CONE_NUMBER);
    for (int64_t j = 0; ok && j < ncol; j++)
        if (!jm_rational_is_zero(&last[j]))
            ok = jm_rational_add(&out[j], &out[j], &last[j]) || gone(X, CONE_NUMBER);
    crossed_free(&C);
    jm_chol_free(&L);
    jm_rational_free_array(last, last != nullptr ? ncol : 0);
    free(b);
    free(even);
    free(step);
    return ok;
}

static bool short_value(jm_rational *r, double v)
{
    if (!isfinite(v) || v == 0.0) {
        jm_rational_set_zero(r);
        return true;
    }
    const int e = CONE_POINT_BITS - ilogb(v);
    return jm_rational_from_double(r, scalbn(floor(scalbn(v, e) + 0.5), -e));
}

static jaos_model *quiet_copy(const jaos_model *m)
{
    jaos_model *f = nullptr;
    if (jaos_model_copy(m, &f) != JAOS_OK)
        return nullptr;
    f->cfg.exact = false;
    f->cfg.log_cb = nullptr;
    f->cfg.progress_cb = nullptr;
    return f;
}

static double inset(double lo, double hi, double step)
{
    if (lo == hi || (!isfinite(lo) && !isfinite(hi)))
        return 0.0;
    const double s = step * (1.0 + fmin(fabs(lo), fabs(hi)));
    return hi - lo > 4.0 * s ? s : 0.0;
}

static jaos_status raise_heads(jaos_model *f, int64_t n, const int64_t *head, double step)
{
    const int64_t col = jaos_num_col(f);
    double *const zero = jm_calloc_array(n + 1, sizeof *zero);
    double *const top = jm_alloc_array(n + 1, sizeof *top);
    double *const side = jm_alloc_array(n + 1, sizeof *side);
    double *const value = jm_alloc_array(2 * n + 1, sizeof *value);
    int64_t *const none = jm_calloc_array(n + 1, sizeof *none);
    int64_t *const start = jm_alloc_array(n + 1, sizeof *start);
    int64_t *const index = jm_alloc_array(2 * n + 1, sizeof *index);
    jaos_status st = zero && top && side && value && none && start && index
                         ? JAOS_OK : JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t k = 0; st == JAOS_OK && k < n; k++) {
        top[k] = INFINITY;
        side[k] = step;
        start[k] = 2 * k;
        index[2 * k] = head[k];
        index[2 * k + 1] = col + k;
        value[2 * k] = 1.0;
        value[2 * k + 1] = -1.0;
    }
    if (st == JAOS_OK) {
        start[n] = 2 * n;
        st = jaos_add_cols(f, n, zero, zero, top, 0, none, nullptr, nullptr);
    }
    if (st == JAOS_OK)
        st = jaos_add_rows(f, n, side, side, 2 * n, start, index, value);
    free(zero);
    free(top);
    free(side);
    free(value);
    free(none);
    free(start);
    free(index);
    return st;
}

static jaos_status raise_cones(jaos_model *f, const jaos_model *m, double step)
{
    const int64_t nk = m->num_cone, members = nk > 0 ? m->cone_start[nk] : 0;
    int64_t *const which = jm_alloc_array(nk + 1, sizeof *which);
    int64_t *const head = jm_alloc_array(2 * nk + 1, sizeof *head);
    int64_t *const cols = jm_alloc_array(members + 1, sizeof *cols);
    jaos_status st = which && head && cols ? JAOS_OK : JAOS_ERR_OUT_OF_MEMORY;
    int64_t n = 0;
    for (int64_t k = 0; st == JAOS_OK && k < nk; k++) {
        which[k] = k;
        head[n++] = m->cone_col[m->cone_start[k]];
        if (m->cone_type[k] == JAOS_CONE_ROTATED)
            head[n++] = m->cone_col[m->cone_start[k] + 1];
    }
    int64_t col = jaos_num_col(f);
    if (st == JAOS_OK && nk > 0)
        st = jaos_delete_cones(f, nk, which);
    if (st == JAOS_OK && nk > 0)
        st = raise_heads(f, n, head, step);
    for (int64_t k = 0; st == JAOS_OK && k < nk; k++) {
        const int64_t b = m->cone_start[k], size = m->cone_start[k + 1] - b;
        memcpy(cols, m->cone_col + b, (size_t)size * sizeof *cols);
        cols[0] = col++;
        if (m->cone_type[k] == JAOS_CONE_ROTATED)
            cols[1] = col++;
        st = jaos_add_cone(f, (jaos_cone_type)m->cone_type[k], size, cols);
    }
    free(which);
    free(head);
    free(cols);
    return st;
}

static jaos_model *inner_problem(const jaos_model *m, double step)
{
    jaos_model *const f = quiet_copy(m);
    jaos_status st = f != nullptr ? JAOS_OK : JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t j = 0; st == JAOS_OK && j < m->num_col; j++) {
        const double s = inset(m->col_lower[j], m->col_upper[j], step);
        if (s > 0.0)
            st = jaos_set_col_bounds(f, j, m->col_lower[j] + s, m->col_upper[j] - s);
    }
    for (int64_t i = 0; st == JAOS_OK && i < m->num_row; i++) {
        const double s = inset(m->row_lower[i], m->row_upper[i], step);
        if (s > 0.0)
            st = jaos_set_row_bounds(f, i, m->row_lower[i] + s, m->row_upper[i] - s);
    }
    if (st == JAOS_OK)
        st = raise_cones(f, m, step);
    if (st == JAOS_OK)
        st = jaos_solve(f);
    if (st == JAOS_OK && f->solve_status == JAOS_SOLVE_OPTIMAL)
        return f;
    jaos_model_free(f);
    return nullptr;
}

static bool equality_gaps(xcone *X, const jm_rational *x, entries *E,
                          jm_rational *rhs, int64_t *count)
{
    const jaos_model *const m = X->m;
    jm_rational v = {0}, a = {0}, t = {0};
    bool ok = true;
    int64_t n = 0;
    for (int64_t i = 0; ok && i < X->nr; i++) {
        if (m->row_lower[i] != m->row_upper[i])
            continue;
        ok = number(X, &v, m->row_lower[i]);
        for (int64_t p = m->ar_start[i]; ok && p < m->ar_start[i + 1]; p++) {
            const int64_t j = m->ar_index[p];
            if (m->ar_value[p] == 0.0)
                continue;
            ok = number(X, &a, m->ar_value[p]) && jm_rational_mul(&t, &a, &x[j]) &&
                 jm_rational_sub(&v, &v, &t);
            if (ok && m->col_lower[j] != m->col_upper[j]) {
                jm_rational *const to = entry_add(E, n, j);
                ok = to != nullptr && jm_rational_copy(to, &a);
            }
        }
        jm_rational_swap(&rhs[n++], &v);
    }
    *count = n;
    jm_rational_free(&v);
    jm_rational_free(&a);
    jm_rational_free(&t);
    return ok || gone(X, CONE_NUMBER);
}

static double square_power(double v)
{
    return scalbn(1.0, 2 * ilogb(v));
}

static void point_weights(const xcone *X, const jaos_model *f, double step, double *w)
{
    const jaos_model *const m = X->m;
    for (int64_t j = 0; j < X->nc; j++) {
        const double x = f->sol_col[j], lo = m->col_lower[j], hi = m->col_upper[j];
        double room = X->member[j] ? step : 1.0 + fabs(x);
        if (lo != hi)
            room = fmin(room, fmin(x - lo, hi - x));
        w[j] = square_power(fmax(room, 0x1p-40 * (1.0 + fabs(x))));
    }
}

static bool find_point(xcone *X, const jaos_model *f, double step, correction way,
                       jm_rational *x, jm_rational *value, bool *found)
{
    const jaos_model *const m = X->m;
    entries E = {0};
    jm_rational *const rhs = jm_calloc_array(X->nr + 1, sizeof *rhs);
    jm_rational *const move = jm_calloc_array(X->nc + 1, sizeof *move);
    double *const weight = jm_alloc_array(X->nc + 1, sizeof *weight);
    int64_t n = 0;
    *found = false;
    bool ok = rhs != nullptr && move != nullptr && weight != nullptr;
    if (ok)
        point_weights(X, f, step, weight);
    for (int64_t j = 0; ok && j < X->nc; j++)
        ok = m->col_lower[j] == m->col_upper[j] ? number(X, &x[j], m->col_lower[j])
                                                : short_value(&x[j], f->sol_col[j]);
    ok = ok && equality_gaps(X, x, &E, rhs, &n) &&
         (n == 0 || spread_change(X, &E, n, X->nc, weight, way, rhs, move));
    for (int64_t j = 0; ok && n > 0 && j < X->nc; j++)
        if (!jm_rational_is_zero(&move[j]))
            ok = jm_rational_add(&x[j], &x[j], &move[j]);
    ok = ok && point_value(X, x, value, found);
    entries_free(&E);
    jm_rational_free_array(rhs, rhs != nullptr ? X->nr : 0);
    jm_rational_free_array(move, move != nullptr ? X->nc : 0);
    free(weight);
    return ok;
}

static jaos_model *outer_problem(const xcone *X, double step)
{
    const jaos_model *const m = X->m;
    jaos_model *const f = quiet_copy(m);
    double size = 1.0;
    for (int64_t j = 0; j < X->nc; j++)
        size = fmax(size, fabs(m->col_cost[j]));
    const double s = X->sigma * step * size;
    jaos_status st = f != nullptr ? JAOS_OK : JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t j = 0; st == JAOS_OK && j < X->nc; j++) {
        const bool lo = isfinite(m->col_lower[j]), hi = isfinite(m->col_upper[j]);
        if (!X->member[j] && lo != hi && X->half[j] < 0)
            st = jaos_set_col_cost(f, j, m->col_cost[j] + (lo ? -s : s));
    }
    for (int64_t k = 0; st == JAOS_OK && k < m->num_cone; k++) {
        const int64_t b = m->cone_start[k];
        const int64_t heads = m->cone_type[k] == JAOS_CONE_ROTATED ? 2 : 1;
        for (int64_t h = 0; st == JAOS_OK && h < heads; h++) {
            const int64_t j = m->cone_col[b + h];
            st = jaos_set_col_cost(f, j, m->col_cost[j] - s);
        }
    }
    if (st == JAOS_OK)
        st = jaos_solve(f);
    if (st == JAOS_OK && f->solve_status == JAOS_SOLVE_OPTIMAL && jaos_has_duals(f))
        return f;
    jaos_model_free(f);
    return nullptr;
}

static bool firm_rows(xcone *X, const jm_rational *y, const jm_rational *at,
                      const int64_t *eq, entries *E)
{
    const jaos_model *const m = X->m;
    jm_rational *const line = jm_calloc_array(X->nc + 1, sizeof *line);
    double most = 0.0;
    bool ok = line != nullptr;
    for (int64_t i = 0; i < X->nr; i++)
        most = fmax(most, fabs(jm_rational_to_double(&y[i])));
    for (int64_t i = 0; ok && i < X->nr; i++) {
        if (m->row_lower[i] != m->row_upper[i] &&
            !(fabs(jm_rational_to_double(&y[i])) > CONE_FIRM * most))
            continue;
        const bool curved = X->row_q[i].n > 0;
        ok = !curved || add_slope(X, &X->row_q[i], at, nullptr, line);
        for (int64_t p = m->ar_start[i]; ok && p < m->ar_start[i + 1]; p++) {
            const int64_t j = m->ar_index[p];
            if (eq[j] < 0 || m->ar_value[p] == 0.0)
                continue;
            jm_rational *const to = entry_add(E, eq[j], i);
            ok = to != nullptr && number(X, to, m->ar_value[p]);
            if (ok && curved) {
                ok = jm_rational_add(to, to, &line[j]);
                jm_rational_set_zero(&line[j]);
            }
        }
        for (int64_t j = 0; ok && curved && j < X->nc; j++) {
            if (eq[j] >= 0 && !jm_rational_is_zero(&line[j])) {
                jm_rational *const to = entry_add(E, eq[j], i);
                ok = to != nullptr && jm_rational_copy(to, &line[j]);
            }
            jm_rational_set_zero(&line[j]);
        }
    }
    jm_rational_free_array(line, line != nullptr ? X->nc : 0);
    return ok || gone(X, CONE_NUMBER);
}

static bool find_multipliers(xcone *X, const jaos_model *f, correction way,
                             jm_rational *y, jm_rational *at, jm_rational *own,
                             jm_rational *value, bool *found)
{
    const jaos_model *const m = X->m;
    entries E = {0};
    jm_rational *const d = jm_calloc_array(X->nc + 1, sizeof *d);
    jm_rational *const rhs = jm_calloc_array(X->nc + 1, sizeof *rhs);
    jm_rational *const move = jm_calloc_array(X->nr + 1, sizeof *move);
    int64_t *const eq = jm_alloc_array(X->nc + 1, sizeof *eq);
    double *const weight = jm_alloc_array(X->nr + 1, sizeof *weight);
    jm_rational base = {0};
    int64_t n = 0;
    bool legal = true;
    *found = false;
    bool ok = d != nullptr && rhs != nullptr && move != nullptr &&
              eq != nullptr && weight != nullptr;
    for (int64_t i = 0; ok && i < X->nr; i++) {
        const double v = X->sigma * f->sol_dual[i];
        weight[i] = square_power(m->row_lower[i] == m->row_upper[i]
                                     ? 1.0 + fabs(v) : fmax(fabs(v), 0x1p-40));
        const bool right = isfinite(v > 0.0 ? m->row_lower[i] : m->row_upper[i]) &&
                           (X->row_sign[i] == 0 || (v > 0.0) == (X->row_sign[i] < 0));
        ok = short_value(&y[i], right ? v : 0.0);
    }
    for (int64_t j = 0; ok && j < X->nc; j++) {
        const double v = X->sigma * f->sol_redcost[j];
        const bool held = X->member[j] &&
                          isfinite(v > 0.0 ? m->col_lower[j] : m->col_upper[j]);
        ok = short_value(&at[j], f->sol_col[j]) && short_value(&own[j], held ? v : 0.0);
    }
    ok = ok && slopes(X, y, at, d, &base, &legal) && legal;
    for (int64_t j = 0; ok && j < X->nc; j++) {
        eq[j] = -1;
        const bool lo = isfinite(m->col_lower[j]), hi = isfinite(m->col_upper[j]);
        const double v = jm_rational_to_double(&d[j]);
        if (X->half[j] >= 0 ? X->half[j] < j
                            : X->member[j] || (lo && hi) || (v >= 0.0 && lo) ||
                                  (v <= 0.0 && hi))
            continue;
        eq[j] = n;
        ok = jm_rational_copy(&rhs[n++], &d[j]);
    }
    ok = ok && (n == 0 || (firm_rows(X, y, at, eq, &E) &&
                           spread_change(X, &E, n, X->nr, weight, way, rhs,
                                         move)));
    for (int64_t i = 0; ok && n > 0 && i < X->nr; i++)
        if (!jm_rational_is_zero(&move[i]))
            ok = jm_rational_add(&y[i], &y[i], &move[i]);
    ok = ok && multiplier_value(X, y, at, own, d, value, found);
    entries_free(&E);
    jm_rational_free_array(d, d != nullptr ? X->nc : 0);
    jm_rational_free_array(rhs, rhs != nullptr ? X->nc : 0);
    jm_rational_free_array(move, move != nullptr ? X->nr : 0);
    jm_rational_free(&base);
    free(eq);
    free(weight);
    return ok;
}

static char **spell_all(jm_rational *r, int64_t n, bool minus)
{
    char **const s = jm_calloc_array(n + 1, sizeof *s);
    for (int64_t k = 0; s != nullptr && k < n; k++) {
        if (minus)
            jm_rational_neg(&r[k]);
        s[k] = jm_rational_decimal(&r[k]);
        if (minus)
            jm_rational_neg(&r[k]);
    }
    return s;
}

static jaos_status fail(jaos_model *m, const char *why)
{
    jm_model_drop_exact(m);
    m->solve_status = JAOS_SOLVE_NUMERICAL_ERROR;
    jm_set_err(m, "exact solving: %s", why);
    return JAOS_OK;
}

static bool publish(const xcone *X, jaos_model *m, jm_rational *x, jm_rational *y,
                    jm_rational *at, jm_rational *own, jm_rational *lower,
                    jm_rational *upper)
{
    const bool minus = X->sigma < 0.0;
    jm_model_drop_exact(m);
    m->exact_col = spell_all(x, X->nc, false);
    m->exact_dual = spell_all(y, X->nr, minus);
    m->exact_at = spell_all(at, X->nc, false);
    m->exact_own = spell_all(own, X->nc, minus);
    if (minus) {
        jm_rational_neg(lower);
        jm_rational_neg(upper);
        jm_rational_swap(lower, upper);
    }
    m->exact_lower = jm_rational_decimal(lower);
    m->exact_upper = jm_rational_decimal(upper);
    bool ok = m->exact_col && m->exact_dual && m->exact_at && m->exact_own &&
              m->exact_lower && m->exact_upper;
    for (int64_t j = 0; ok && j < X->nc; j++) {
        m->sol_col[j] = jm_rational_to_double(&x[j]);
        ok = m->exact_col[j] != nullptr && m->exact_at[j] != nullptr &&
             m->exact_own[j] != nullptr;
    }
    for (int64_t i = 0; ok && i < X->nr; i++)
        ok = m->exact_dual[i] != nullptr;
    m->objective = jm_rational_to_double(minus ? lower : upper);
    return ok;
}

jaos_status jm_exact_conic(jaos_model *m)
{
    if (m->solve_status == JAOS_SOLVE_INFEASIBLE ||
        m->solve_status == JAOS_SOLVE_UNBOUNDED)
        return fail(m, "a model with cones or quadratic rows and no optimum has no "
                       "exact certificate");
    if (m->solve_status != JAOS_SOLVE_OPTIMAL)
        return JAOS_OK;
    xcone X;
    const int64_t nc = m->num_col + 1, nr = m->num_row + 1;
    jm_rational *const x = calloc((size_t)nc, sizeof *x);
    jm_rational *const y = calloc((size_t)nr, sizeof *y);
    jm_rational *const at = calloc((size_t)nc, sizeof *at);
    jm_rational *const own = calloc((size_t)nc, sizeof *own);
    jm_rational lower = {0}, upper = {0};
    bool above = false, below = false;
    const size_t steps = sizeof CONE_STEPS / sizeof *CONE_STEPS;
    const bool ok = xcone_start(&X, m, m->cfg.exact_decimal) && x && y && at && own;
    for (size_t t = 0; ok && !above && t < steps; t++) {
        jaos_model *const f = inner_problem(m, CONE_STEPS[t]);
        X.soft = false;
        for (correction way = CORRECT_QUICK; f != nullptr && !above && way <= CORRECT_SHORT;
             way++)
            if (way != CORRECT_LONG || X.soft)
                (void)find_point(&X, f, CONE_STEPS[t], way, x, &upper, &above);
        jm_log(m, JAOS_LOG_DETAIL, "exact: a point %.0e inside every side: %s, row "
               "%lld, column %lld", CONE_STEPS[t],
               above ? "holds" : f == nullptr ? "none" : "does not hold",
               (long long)X.bad_row, (long long)X.bad_col);
        jaos_model_free(f);
    }
    for (size_t t = 0; ok && above && !below && t < steps; t++) {
        jaos_model *const f = outer_problem(&X, CONE_STEPS[t]);
        X.soft = false;
        for (correction way = CORRECT_QUICK; f != nullptr && !below && way <= CORRECT_SHORT;
             way++)
            if (way != CORRECT_LONG || X.soft)
                (void)find_multipliers(&X, f, way, y, at, own, &lower, &below);
        jm_log(m, JAOS_LOG_DETAIL, "exact: multipliers %.0e inside every cone: %s, "
               "row %lld, column %lld", CONE_STEPS[t],
               below ? "hold" : f == nullptr ? "none" : "do not hold",
               (long long)X.bad_row, (long long)X.bad_col);
        jaos_model_free(f);
    }
    const char *why = nullptr;
    if (!ok)
        why = X.why != nullptr ? X.why : CONE_MEMORY;
    else if (!above)
        why = "no exact point came from the floating-point answer";
    else if (!below)
        why = "no exact multipliers came from the floating-point answer";
    if (why == nullptr) {
        const double lo = jm_rational_to_double(&lower);
        const double hi = jm_rational_to_double(&upper);
        if (!(hi - lo <= CONE_GAP * (1.0 + fabs(hi))))
            why = "the exact bounds on the optimum are too far apart";
        else if (!publish(&X, m, x, y, at, own, &lower, &upper))
            why = CONE_MEMORY;
        else
            jm_log(m, JAOS_LOG_SUMMARY, "exact: the optimum lies between two "
                   "rationals %.3g apart, an exact point on one side and exact "
                   "multipliers on the other", hi - lo);
    }
    xcone_free(&X);
    jm_rational_free_array(x, x != nullptr ? nc : 0);
    jm_rational_free_array(y, y != nullptr ? nr : 0);
    jm_rational_free_array(at, at != nullptr ? nc : 0);
    jm_rational_free_array(own, own != nullptr ? nc : 0);
    jm_rational_free(&lower);
    jm_rational_free(&upper);
    return why != nullptr ? fail(m, why) : JAOS_OK;
}

bool jm_conic_interval(jaos_model *m, bool decimal, const jm_rational *x,
                       const jm_rational *y, const jm_rational *at,
                       const jm_rational *own, jm_conic_verdict *out)
{
    xcone X;
    jm_rational *const d = calloc((size_t)m->num_col + 1, sizeof *d);
    const bool ok = xcone_start(&X, m, decimal) && d != nullptr &&
                    point_value(&X, x, &out->upper, &out->above) &&
                    multiplier_value(&X, y, at, own, d, &out->lower, &out->below);
    out->bad_row = X.bad_row;
    out->bad_col = X.bad_col;
    out->why = X.why;
    xcone_free(&X);
    jm_rational_free_array(d, d != nullptr ? m->num_col + 1 : 0);
    return ok;
}
