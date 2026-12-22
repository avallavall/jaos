/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr int64_t OPEN_COLS = 200;
constexpr int64_t OPEN_ENTRY = 1048576;
constexpr double OPEN_DELTA = 0.99;
constexpr int64_t OPEN_STEPS = 100000;

__extension__ typedef __int128 swide;

typedef struct {
    jm_open_view V;
    int64_t nc, n, nfree;
    int64_t *col;
    int64_t *row, *span, nspan;
    int64_t *pivot;
    int64_t *turn, *back, *form;
    jaos_model *cone;
    bool *loose;
    int64_t work;
} xopen;

static int64_t common(int64_t a, int64_t b)
{
    a = a < 0 ? -a : a;
    b = b < 0 ? -b : b;
    while (b != 0) {
        const int64_t r = a % b;
        a = b;
        b = r;
    }
    return a;
}

static bool keeps(swide v, int64_t *out)
{
    constexpr swide most = (swide)1 << 62;
    *out = (int64_t)v;
    return v < most && v > -most;
}

static bool open_columns(xopen *O)
{
    const jm_open_view *const V = &O->V;
    O->col = jm_alloc_array(O->nc + 1, sizeof *O->col);
    if (O->col == nullptr)
        return false;
    for (int whole = 0; whole < 2; whole++) {
        for (int64_t j = 0; j < O->nc; j++) {
            if (isfinite(V->lo[j]) && isfinite(V->hi[j]))
                continue;
            if ((V->integer != nullptr && V->integer[j]) != (whole == 1))
                continue;
            O->col[O->n++] = j;
        }
        if (whole == 0)
            O->nfree = O->n;
    }
    return true;
}

static bool row_live(const jaos_model *m, int64_t i)
{
    return (m->row_ind_col == nullptr || m->row_ind_col[i] < 0) &&
           (isfinite(m->row_lower[i]) || isfinite(m->row_upper[i]));
}

static bool cone_solve(xopen *O)
{
    const jaos_model *const m = O->V.m;
    const int64_t n = O->n, nr = O->V.nr, rows = nr + n + 1;
    const int64_t cols = n + rows;
    int64_t *const start = jm_alloc_array(cols + 1, sizeof *start);
    int64_t *const index = jm_alloc_array(m->num_nz + 2 * cols + rows, sizeof *index);
    double *const value = jm_alloc_array(m->num_nz + 2 * cols + rows, sizeof *value);
    double *const cost = jm_calloc_array(cols, sizeof *cost);
    double *const lo = jm_calloc_array(cols + rows, sizeof *lo);
    double *const up = jm_calloc_array(cols + rows, sizeof *up);
    double *const x = jm_alloc_array(cols, sizeof *x);
    O->loose = jm_calloc_array(rows, sizeof *O->loose);
    bool ok = start != nullptr && index != nullptr && value != nullptr &&
              cost != nullptr && lo != nullptr && up != nullptr && x != nullptr &&
              O->loose != nullptr;
    int64_t nz = 0;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    for (int64_t t = 0; ok && t < n; t++) {
        const int64_t j = O->col[t];
        start[t] = nz;
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            if (m->a_index[k] < nr && row_live(m, m->a_index[k]) && m->a_value[k] != 0.0) {
                index[nz] = m->a_index[k];
                value[nz++] = m->a_value[k];
            }
        index[nz] = nr + t;
        value[nz++] = 1.0;
        if (m->col_cost[j] != 0.0) {
            index[nz] = nr + n;
            value[nz++] = sigma * m->col_cost[j];
        }
        lo[t] = -INFINITY;
        up[t] = INFINITY;
    }
    for (int64_t i = 0; ok && i < rows; i++) {
        const int64_t j = i >= nr && i < nr + n ? O->col[i - nr] : -1;
        const bool low = i < nr ? row_live(m, i) && isfinite(m->row_lower[i])
                                : j >= 0 && isfinite(O->V.lo[j]);
        const bool priced = i == nr + n && O->V.costed;
        const bool high = i < nr ? row_live(m, i) && isfinite(m->row_upper[i])
                                 : priced || (j >= 0 && isfinite(O->V.hi[j]));
        const int64_t s = n + i;
        start[s] = nz;
        index[nz] = i;
        value[nz++] = low ? -1.0 : 1.0;
        up[s] = low != high ? 1.0 : 0.0;
        cost[s] = low != high ? 1.0 : 0.0;
        lo[cols + i] = low ? 0.0 : -INFINITY;
        up[cols + i] = high ? 0.0 : INFINITY;
        O->loose[i] = !low && !high;
    }
    if (ok) {
        start[cols] = nz;
        ok = jaos_model_new(&O->cone) == JAOS_OK &&
             jaos_load_lp(O->cone, cols, rows, JAOS_MAXIMIZE, 0.0, cost, lo, up,
                          lo + cols, up + cols, nz, start, index, value) == JAOS_OK;
    }
    if (ok) {
        jm_config *const c = &O->cone->cfg;
        c->log_cb = nullptr;
        c->time_limit = m->cfg.time_limit;
        c->work_limit = m->cfg.work_limit;
        ok = jaos_solve(O->cone) == JAOS_OK &&
             jaos_status_of(O->cone) == JAOS_SOLVE_OPTIMAL &&
             jaos_solution(O->cone, x, nullptr, nullptr, nullptr) == JAOS_OK;
        O->work += jaos_work_units(O->cone);
    }
    for (int64_t i = 0; ok && i < rows; i++)
        O->loose[i] = O->loose[i] || x[n + i] > 0.5;
    free(start);
    free(index);
    free(value);
    free(cost);
    free(lo);
    free(up);
    free(x);
    return ok;
}

static bool row_whole(xopen *O, int64_t *w, const double *d)
{
    jm_rational *const r = calloc((size_t)O->n + 1, sizeof *r);
    jm_nat den = {0};
    bool ok = r != nullptr;
    for (int64_t t = 0; ok && t < O->n; t++)
        ok = jm_rational_from_value(&r[t], d[t], true);
    ok = ok && jm_common_den(r, O->n, &den);
    jm_rational q = {0}, v = {0};
    ok = ok && jm_rational_from_bigint(&q, &(jm_bigint){ .mag = den, .sign = 1 });
    for (int64_t t = 0; ok && t < O->n; t++) {
        uint64_t a[2] = {0, 0};
        ok = jm_rational_mul(&v, &r[t], &q) && jm_rational_reduce(&v) &&
             jm_nat_is_one(&v.den) && jm_nat_bits(&v.num.mag) <= 62;
        if (!ok)
            break;
        (void)jm_nat_limbs64(&v.num.mag, a);
        w[t] = jm_rational_sign(&v) < 0 ? -(int64_t)a[0] : (int64_t)a[0];
    }
    jm_rational_free(&q);
    jm_rational_free(&v);
    jm_nat_free(&den);
    if (r != nullptr)
        jm_rational_free_array(r, O->n);
    return ok;
}

static bool row_shorten(int64_t *w, int64_t n)
{
    int64_t g = 0;
    for (int64_t t = 0; t < n && g != 1; t++)
        g = common(g, w[t]);
    for (int64_t t = 0; g > 1 && t < n; t++)
        w[t] /= g;
    return g != 0;
}

static bool span_add(xopen *O, const double *d)
{
    const int64_t n = O->n;
    int64_t *const w = O->span + O->nspan * n;
    if (O->nspan == n)
        return true;
    if (!row_whole(O, w, d))
        return false;
    for (int64_t k = 0; k < O->nspan; k++) {
        const int64_t *const b = O->span + k * n;
        const int64_t p = O->pivot[k];
        if (w[p] == 0)
            continue;
        const int64_t g = common(w[p], b[p]), by = b[p] / g, of = w[p] / g;
        for (int64_t t = 0; t < n; t++)
            if (!keeps((swide)w[t] * by - (swide)b[t] * of, &w[t]))
                return false;
        (void)row_shorten(w, n);
        O->work += 3 * n;
    }
    if (!row_shorten(w, n))
        return true;
    int64_t p = 0;
    while (w[p] == 0)
        p++;
    O->pivot[O->nspan++] = p;
    return true;
}

static bool span_build(xopen *O)
{
    const jaos_model *const m = O->V.m;
    const int64_t n = O->n, nr = O->V.nr;
    double *const d = jm_calloc_array((nr + 1) * n, sizeof *d);
    O->span = jm_calloc_array((n + 1) * n, sizeof *O->span);
    O->pivot = jm_alloc_array(n + 1, sizeof *O->pivot);
    bool ok = d != nullptr && O->span != nullptr && O->pivot != nullptr;
    for (int64_t t = 0; ok && t < n; t++) {
        const int64_t j = O->col[t];
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++)
            if (m->a_index[k] < nr)
                d[m->a_index[k] * n + t] = m->a_value[k];
        d[nr * n + t] = m->col_cost[j];
    }
    for (int64_t t = 0; ok && t < n; t++) {
        if (O->loose[nr + t])
            continue;
        int64_t *const w = O->span + O->nspan * n;
        memset(w, 0, (size_t)n * sizeof *w);
        w[t] = 1;
        O->pivot[O->nspan++] = t;
    }
    for (int64_t i = 0; ok && i <= nr; i++)
        if (!O->loose[i < nr ? i : nr + n])
            ok = span_add(O, d + i * n);
    O->work += (nr + 1) * n;
    free(d);
    return ok;
}

static bool add_times(xopen *O, int64_t *to, const int64_t *of, int64_t q)
{
    const int64_t u = O->n - O->nfree;
    O->work += 2 * u;
    for (int64_t t = 0; t < u; t++)
        if (!keeps((swide)to[t] + (swide)q * of[t], &to[t]))
            return false;
    return true;
}

static void swap_rows(int64_t *a, int64_t *b, int64_t u)
{
    for (int64_t t = 0; a != b && t < u; t++) {
        const int64_t v = a[t];
        a[t] = b[t];
        b[t] = v;
    }
}

static bool whole_basis(xopen *O, int64_t *rank)
{
    const int64_t n = O->n, u = n - O->nfree;
    int64_t *const w = jm_calloc_array(u * u + 1, sizeof *w);
    O->turn = jm_calloc_array(u * u, sizeof *O->turn);
    O->back = jm_calloc_array(u * u, sizeof *O->back);
    int64_t rows = 0;
    bool ok = w != nullptr && O->turn != nullptr && O->back != nullptr;
    for (int64_t k = 0; ok && k < O->nspan; k++) {
        if (O->pivot[k] < O->nfree)
            continue;
        for (int64_t t = 0; t < u; t++)
            w[t * u + rows] = O->span[k * n + O->nfree + t];
        rows++;
    }
    for (int64_t t = 0; ok && t < u; t++)
        O->turn[t * u + t] = O->back[t * u + t] = 1;
    for (int64_t i = 0; ok && i < rows; i++)
        for (;;) {
            int64_t a = -1, left = 0;
            for (int64_t t = i; t < u; t++) {
                const int64_t v = w[t * u + i];
                if (v == 0)
                    continue;
                left++;
                if (a < 0 || llabs(v) < llabs(w[a * u + i]))
                    a = t;
            }
            ok = a >= 0;
            for (int64_t t = i; ok && t < u; t++) {
                const int64_t q = w[t * u + i] / w[a * u + i];
                if (t != a && q != 0)
                    ok = add_times(O, w + t * u, w + a * u, -q) &&
                         add_times(O, O->back + t * u, O->back + a * u, -q) &&
                         add_times(O, O->turn + a * u, O->turn + t * u, q);
            }
            if (!ok)
                break;
            if (left > 1)
                continue;
            swap_rows(w + i * u, w + a * u, u);
            swap_rows(O->back + i * u, O->back + a * u, u);
            swap_rows(O->turn + i * u, O->turn + a * u, u);
            break;
        }
    *rank = rows;
    free(w);
    return ok;
}

static double project(const int64_t *b, const double *star, int64_t u)
{
    double dot = 0.0, own = 0.0;
    for (int64_t t = 0; t < u; t++) {
        dot += (double)b[t] * star[t];
        own += star[t] * star[t];
    }
    return own > 0.0 ? dot / own : 0.0;
}

static bool less_nearest(xopen *O, int64_t *b, const int64_t *of,
                         const double *star, int64_t *mate, int64_t *mate_of)
{
    const double q = jm_round(project(b, star, O->n - O->nfree));
    if (!(fabs(q) < 0x1p52))
        return false;
    const int64_t by = (int64_t)q;
    return by == 0 ||
           (add_times(O, b, of, -by) &&
            (mate == nullptr || add_times(O, mate_of, mate, by)));
}

static bool shorten_basis(xopen *O, int64_t *b, int64_t rank, int64_t *mate,
                          double *star)
{
    const int64_t u = O->n - O->nfree;
    double *const size = jm_calloc_array(rank + 1, sizeof *size);
    bool ok = size != nullptr;
    int64_t steps = 0;
    for (int64_t k = 0; ok && k < rank;) {
        ok = ++steps <= OPEN_STEPS;
        double own = 0.0, back = 0.0;
        for (int64_t l = k - 1; ok && l >= 0; l--)
            ok = less_nearest(O, b + k * u, b + l * u, star + l * u,
                              mate != nullptr ? mate + k * u : nullptr,
                              mate != nullptr ? mate + l * u : nullptr);
        for (int64_t t = 0; ok && t < u; t++)
            star[k * u + t] = (double)b[k * u + t];
        for (int64_t l = 0; ok && l < k; l++) {
            const double mu = project(b + k * u, star + l * u, u);
            back = mu * mu * size[l];
            for (int64_t t = 0; t < u; t++)
                star[k * u + t] -= mu * star[l * u + t];
        }
        for (int64_t t = 0; ok && t < u; t++)
            own += star[k * u + t] * star[k * u + t];
        size[k] = own;
        O->work += 6 * (k + 1) * u;
        if (!ok || k == 0 || own + back >= OPEN_DELTA * size[k - 1]) {
            k++;
            continue;
        }
        swap_rows(b + k * u, b + (k - 1) * u, u);
        if (mate != nullptr)
            swap_rows(mate + k * u, mate + (k - 1) * u, u);
        k--;
    }
    free(size);
    return ok;
}

static bool shorten(xopen *O, int64_t rank)
{
    const int64_t u = O->n - O->nfree;
    double *const star = jm_calloc_array(u * u + 1, sizeof *star);
    bool ok = star != nullptr &&
              shorten_basis(O, O->back + rank * u, u - rank, O->turn + rank * u,
                            star) &&
              shorten_basis(O, O->turn, rank, nullptr, star);
    for (int64_t k = rank; ok && k < u; k++)
        for (int64_t l = rank - 1; ok && l >= 0; l--)
            ok = less_nearest(O, O->turn + k * u, O->turn + l * u, star + l * u,
                              nullptr, nullptr);
    free(star);
    return ok;
}

static int64_t forms_take(xopen *O, int64_t from, int64_t to, int64_t n)
{
    const int64_t u = O->n - O->nfree;
    for (int64_t k = from; k < to; k++) {
        const int64_t *const b = O->turn + k * u;
        int64_t terms = 0, sign = 0, most = 0;
        for (int64_t t = 0; t < u; t++) {
            terms += b[t] != 0;
            sign = sign == 0 ? (b[t] > 0) - (b[t] < 0) : sign;
            most = llabs(b[t]) > most ? llabs(b[t]) : most;
        }
        if (terms < 2 || most > OPEN_ENTRY)
            continue;
        for (int64_t t = 0; t < u; t++)
            O->form[n * O->nc + O->col[O->nfree + t]] = sign * b[t];
        n++;
    }
    return n;
}

int64_t jm_open_forms(const jm_open_view *V, int64_t **form, int64_t *held,
                      int64_t *work)
{
    xopen O = { .V = *V, .nc = V->m->num_col };
    int64_t rank = 0, n = 0;
    *form = nullptr;
    *held = 0;
    if (open_columns(&O) && O.n - O.nfree >= 2 && O.n <= OPEN_COLS &&
        cone_solve(&O) && span_build(&O) && whole_basis(&O, &rank) && rank > 0 &&
        shorten(&O, rank))
        O.form = jm_calloc_array((O.n - O.nfree) * O.nc, sizeof *O.form);
    if (O.form != nullptr)
        *held = forms_take(&O, 0, rank, 0);
    if (*held > 0) {
        n = forms_take(&O, rank, O.n - O.nfree, *held);
        *form = O.form;
        O.form = nullptr;
    }
    *work += O.work;
    free(O.col);
    free(O.span);
    free(O.pivot);
    free(O.turn);
    free(O.back);
    free(O.form);
    free(O.loose);
    jaos_model_free(O.cone);
    return n;
}
