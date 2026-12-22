/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr int64_t PERIOD_STEPS = 8;
constexpr int64_t PERIOD_LONG = 60;
constexpr double PERIOD_REST = 1e-4;
constexpr double PERIOD_NEAR = 1e-6;
constexpr double PERIOD_SHORT = 1e-3;
constexpr double PERIOD_SHARE = 0.5;

struct jm_percut {
    double period;
    int64_t nt, nb, nn;
    int64_t *col, *row, *tail, *head;
    double *scale, *lo, *hi;
    int64_t *at, *who, *tat, *tof;
    double *mul, *shift, *rhs;
    int64_t who_cap, mul_cap, tof_cap;
    double *rest, *cur, *keep;
    bool *up, *pinned;
    int64_t *mark, *used, *seen, *list, *kept, *order, *boss, *deep, *link;
    int64_t stamp, turn;
    int64_t *cat, *cwho, cat_cap, cwho_cap, clo_cap, cval_cap, n;
    double *cval, *clo;
    bool potential;
};

static int64_t some(int64_t n)
{
    return n > 0 ? n : 1;
}

void jm_percut_free(jm_percut *g)
{
    if (g == nullptr)
        return;
    free(g->col); free(g->row); free(g->tail); free(g->head); free(g->scale);
    free(g->lo); free(g->hi); free(g->at); free(g->who); free(g->tat);
    free(g->tof); free(g->mul); free(g->shift); free(g->rhs);
    free(g->rest); free(g->cur); free(g->keep); free(g->up); free(g->pinned);
    free(g->mark); free(g->used); free(g->seen); free(g->list); free(g->kept);
    free(g->order); free(g->boss); free(g->deep); free(g->link);
    free(g->cat); free(g->cwho); free(g->cval); free(g->clo);
    free(g);
}

static double row_scale(const jaos_model *m, int64_t i, int64_t *nint)
{
    double a = 0.0;
    *nint = 0;
    if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
        return 0.0;
    for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
        if (m->col_integer[m->ar_index[k]]) {
            ++*nint;
            continue;
        }
        const double v = fabs(m->ar_value[k]);
        if (a != 0.0 && v != a)
            return 0.0;
        a = v;
    }
    return a;
}

static double period_vote(const jaos_model *m, int64_t *work)
{
    double t = 0.0;
    int64_t votes = 0;
    for (int64_t i = 0; i < m->num_row; i++) {
        int64_t ni = 0;
        const double a = row_scale(m, i, &ni);
        if (a == 0.0 || ni == 0)
            continue;
        double q = INFINITY;
        for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++)
            if (m->col_integer[m->ar_index[k]])
                q = fmin(q, fabs(m->ar_value[k]) / a);
        if (votes == 0)
            t = q;
        votes += q == t ? 1 : -1;
    }
    *work += 2 * m->num_nz;
    return t;
}

static int64_t row_twin(const jaos_model *m, int64_t i, const int64_t *of,
                        int64_t *work)
{
    const int64_t b = m->ar_start[i], n = m->ar_start[i + 1] - b;
    const int64_t j = m->ar_index[b];
    for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
        const int64_t o = m->a_index[p];
        if (o >= i || of[o] < 0 || m->ar_start[o + 1] - m->ar_start[o] != n)
            continue;
        const int64_t c = m->ar_start[o];
        bool same = true;
        for (int64_t k = 0; same && k < n; k++)
            same = m->ar_index[b + k] == m->ar_index[c + k] &&
                   m->ar_value[b + k] == m->ar_value[c + k];
        *work += n;
        if (same)
            return of[o];
    }
    return -1;
}

static bool row_fits(const jaos_model *m, const double *lo, const double *hi,
                     int64_t i, double t, double *scale)
{
    int64_t ni = 0;
    *scale = row_scale(m, i, &ni);
    if (*scale == 0.0)
        return false;
    for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
        const int64_t j = m->ar_index[k];
        if (m->col_integer[j]) {
            const double q = m->ar_value[k] / *scale;
            if (rint(q / t) * t != q)
                return false;
        } else if (!isfinite(lo[j]) || !isfinite(hi[j]) ||
                   (m->col_semi != nullptr && m->col_semi[j])) {
            return false;
        }
    }
    return true;
}

static bool tensions_build(jm_percut *g, const jaos_model *m, const double *lo,
                           const double *hi, int64_t *ofrow, int64_t *ofcol,
                           int64_t *fits, int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row, most = some(nc + nr);
    g->col = jm_alloc_array(most, sizeof *g->col);
    g->row = jm_alloc_array(most, sizeof *g->row);
    g->tail = jm_alloc_array(most, sizeof *g->tail);
    g->head = jm_alloc_array(most, sizeof *g->head);
    g->scale = jm_alloc_array(most, sizeof *g->scale);
    g->lo = jm_alloc_array(most, sizeof *g->lo);
    g->hi = jm_alloc_array(most, sizeof *g->hi);
    if (g->col == nullptr || g->row == nullptr || g->tail == nullptr ||
        g->head == nullptr || g->scale == nullptr || g->lo == nullptr ||
        g->hi == nullptr)
        return false;
    g->potential = true;
    *fits = 0;
    for (int64_t j = 0; j < nc; j++)
        ofcol[j] = -1;
    for (int64_t i = 0; i < nr; i++) {
        double a = 0.0;
        ofrow[i] = -1;
        if (!row_fits(m, lo, hi, i, g->period, &a))
            continue;
        ++*fits;
        const int64_t twin = row_twin(m, i, ofrow, work);
        const double l = m->row_lower[i] / a, u = m->row_upper[i] / a;
        if (twin >= 0) {
            g->lo[twin] = fmax(g->lo[twin], l);
            g->hi[twin] = fmin(g->hi[twin], u);
            ofrow[i] = twin;
            continue;
        }
        int64_t end[2] = {-1, -1};
        for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
            const int64_t j = m->ar_index[k];
            if (m->col_integer[j])
                continue;
            ofcol[j] = 0;
            const int in = m->ar_value[k] > 0.0;
            if (end[in] >= 0)
                g->potential = false;
            end[in] = j;
        }
        const int64_t t = g->nt++;
        g->col[t] = -1;
        g->row[t] = i;
        g->scale[t] = a;
        g->tail[t] = end[0];
        g->head[t] = end[1];
        g->lo[t] = l;
        g->hi[t] = u;
        ofrow[i] = t;
    }
    *work += 2 * m->num_nz + nc + nr;
    for (int64_t j = 0; j < nc; j++) {
        if (ofcol[j] < 0)
            continue;
        const int64_t t = g->nt++;
        ofcol[j] = g->nn++;
        g->col[t] = j;
        g->row[t] = -1;
        g->scale[t] = 1.0;
        g->tail[t] = -1;
        g->head[t] = j;
        g->lo[t] = lo[j];
        g->hi[t] = hi[j];
    }
    for (int64_t t = 0; t < g->nt; t++) {
        g->tail[t] = g->tail[t] < 0 ? g->nn : ofcol[g->tail[t]];
        g->head[t] = g->head[t] < 0 ? g->nn : ofcol[g->head[t]];
    }
    return true;
}

static bool base_push(jm_percut *g, int64_t *n, int64_t t, double v)
{
    if (!JM_GROW(g->who, g->who_cap, *n + 1) ||
        !JM_GROW(g->mul, g->mul_cap, *n + 1))
        return false;
    g->who[*n] = t;
    g->mul[(*n)++] = v;
    return true;
}

static bool base_rows(jm_percut *g, const jaos_model *m, const int64_t *ofcol)
{
    int64_t n = 0;
    const int64_t rows = g->nt - g->nn;
    for (int64_t t = 0; t < rows; t++) {
        const int64_t i = g->row[t];
        const bool equal = g->lo[t] == g->hi[t];
        if (!equal && !(g->hi[t] - g->lo[t] < g->period))
            continue;
        g->at[g->nb] = n;
        g->rhs[g->nb] = equal ? g->lo[t] : 0.0;
        for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
            const int64_t j = m->ar_index[k];
            if (!m->col_integer[j] &&
                !base_push(g, &n, rows + ofcol[j],
                           m->ar_value[k] > 0.0 ? 1.0 : -1.0))
                return false;
        }
        if (!equal && !base_push(g, &n, t, -1.0))
            return false;
        g->nb++;
    }
    g->at[g->nb] = n;
    return true;
}

static int64_t root_of(int64_t *up, int64_t v)
{
    while (up[v] != v) {
        up[v] = up[up[v]];
        v = up[v];
    }
    return v;
}

typedef struct {
    double key;
    int64_t t;
} arcrank;

static int arcrank_cmp(const void *a, const void *b)
{
    const arcrank *const p = a, *const q = b;
    if (p->key != q->key)
        return p->key < q->key ? -1 : 1;
    return p->t < q->t ? -1 : p->t > q->t;
}

static bool base_cycles(jm_percut *g, int64_t *work)
{
    const int64_t nv = g->nn + 1, rows = g->nt - g->nn;
    arcrank *const rk = jm_alloc_array(some(g->nt), sizeof *rk);
    int64_t *const start = jm_calloc_array(nv + 2, sizeof *start);
    int64_t *const adj = jm_alloc_array(some(2 * g->nt), sizeof *adj);
    int64_t *const up = g->boss, *const deep = g->deep, *const link = g->link;
    bool ok = rk != nullptr && start != nullptr && adj != nullptr;
    if (!ok)
        goto out;
    int64_t na = 0, n = 0;
    for (int64_t t = 0; t < g->nt; t++)
        if (g->hi[t] - g->lo[t] < g->period)
            rk[na++] = (arcrank){
                g->rest[t] + (t >= rows ? 0.5 * g->period : 0.0), t};
    qsort(rk, (size_t)na, sizeof *rk, arcrank_cmp);
    for (int64_t v = 0; v < nv; v++)
        up[v] = v;
    int64_t left = 0;
    for (int64_t q = 0; q < na; q++) {
        const int64_t t = rk[q].t;
        const int64_t a = root_of(up, g->tail[t]), b = root_of(up, g->head[t]);
        if (a == b) {
            rk[left++] = rk[q];
            continue;
        }
        up[a] = b;
        g->order[q - left] = t;
        start[g->tail[t] + 2]++;
        start[g->head[t] + 2]++;
    }
    const int64_t nt = na - left;
    for (int64_t v = 0; v < nv; v++)
        start[v + 2] += start[v + 1];
    for (int64_t q = 0; q < nt; q++) {
        const int64_t t = g->order[q];
        adj[start[g->tail[t] + 1]++] = t;
        adj[start[g->head[t] + 1]++] = t;
    }
    for (int64_t v = 0; v < nv; v++)
        deep[v] = -1;
    int64_t *const queue = g->order;
    for (int64_t s = nv - 1; s >= 0; s--) {
        if (deep[s] >= 0)
            continue;
        int64_t tail = 0;
        queue[tail++] = s;
        deep[s] = 0;
        link[s] = -1;
        for (int64_t h = 0; h < tail; h++) {
            const int64_t v = queue[h];
            for (int64_t p = start[v]; p < start[v + 1]; p++) {
                const int64_t t = adj[p];
                const int64_t w = g->tail[t] == v ? g->head[t] : g->tail[t];
                if (deep[w] >= 0)
                    continue;
                deep[w] = deep[v] + 1;
                link[w] = t;
                queue[tail++] = w;
            }
        }
    }
    *work += 8 * na + 4 * nv;
    g->nb = 0;
    for (int64_t q = 0; q < left && ok; q++) {
        const int64_t t = rk[q].t;
        const int64_t from = n;
        int64_t v[2] = {g->head[t], g->tail[t]};
        g->at[g->nb] = n;
        g->rhs[g->nb] = 0.0;
        ok = base_push(g, &n, t, 1.0);
        while (ok && v[0] != v[1] && n - from <= PERIOD_LONG) {
            const int s = deep[v[0]] >= deep[v[1]] ? 0 : 1;
            const int64_t a = link[v[s]];
            const bool in = g->head[a] == v[s];
            ok = base_push(g, &n, a, in == (s == 0) ? -1.0 : 1.0);
            v[s] = in ? g->tail[a] : g->head[a];
        }
        *work += n - from;
        if (v[0] == v[1])
            g->nb++;
        else
            n = from;
    }
    g->at[g->nb] = n;
out:
    free(rk);
    free(start);
    free(adj);
    return ok;
}

static bool base_turn(jm_percut *g)
{
    const int64_t n = g->at[g->nb];
    if (!JM_GROW(g->tof, g->tof_cap, n + 1))
        return false;
    memset(g->tat, 0, (size_t)(g->nt + 2) * sizeof *g->tat);
    for (int64_t k = 0; k < n; k++)
        g->tat[g->who[k] + 2]++;
    for (int64_t t = 0; t < g->nt; t++)
        g->tat[t + 2] += g->tat[t + 1];
    for (int64_t b = 0; b < g->nb; b++)
        for (int64_t k = g->at[b]; k < g->at[b + 1]; k++)
            g->tof[g->tat[g->who[k] + 1]++] = b;
    return true;
}

bool jm_percut_new(const jaos_model *m, const double *lo, const double *hi,
                   jm_percut **out, int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    *out = nullptr;
    int64_t real = 0, spent = 0;
    for (int64_t j = 0; j < nc; j++)
        real += !m->col_integer[j];
    if (real == 0)
        return true;
    jm_percut *const g = jm_calloc_array(1, sizeof *g);
    int64_t *const ofrow = jm_alloc_array(some(nr), sizeof *ofrow);
    int64_t *const ofcol = jm_alloc_array(some(nc), sizeof *ofcol);
    bool ok = g != nullptr && ofrow != nullptr && ofcol != nullptr;
    bool any = false;
    int64_t fits = 0;
    if (!ok)
        goto out;
    g->period = period_vote(m, &spent);
    if (!(g->period > 1.0))
        goto out;
    ok = tensions_build(g, m, lo, hi, ofrow, ofcol, &fits, &spent);
    if (!ok || (double)fits < PERIOD_SHARE * (double)nr || g->nn == 0)
        goto out;
    int64_t tight = 0;
    for (int64_t t = 0; t < g->nt; t++)
        tight += g->hi[t] - g->lo[t] < g->period;
    if (2 * tight < g->nt)
        goto out;
    const int64_t nt = g->nt, big = nt + g->nn + 2;
    g->at = jm_alloc_array(nt + 1, sizeof *g->at);
    g->rhs = jm_alloc_array(nt + 1, sizeof *g->rhs);
    g->tat = jm_alloc_array(nt + 2, sizeof *g->tat);
    g->shift = jm_alloc_array(nt + 1, sizeof *g->shift);
    g->rest = jm_alloc_array(nt + 1, sizeof *g->rest);
    g->cur = jm_calloc_array(nt + 1, sizeof *g->cur);
    g->keep = jm_alloc_array(nt + 1, sizeof *g->keep);
    g->up = jm_calloc_array(nt + 1, sizeof *g->up);
    g->pinned = jm_calloc_array(nt + 1, sizeof *g->pinned);
    g->mark = jm_calloc_array(big, sizeof *g->mark);
    g->used = jm_calloc_array(big, sizeof *g->used);
    g->seen = jm_calloc_array(big, sizeof *g->seen);
    g->list = jm_alloc_array(big, sizeof *g->list);
    g->kept = jm_alloc_array(big, sizeof *g->kept);
    g->order = jm_alloc_array(big, sizeof *g->order);
    g->boss = jm_alloc_array(big, sizeof *g->boss);
    g->deep = jm_alloc_array(big, sizeof *g->deep);
    g->link = jm_alloc_array(big, sizeof *g->link);
    ok = g->at != nullptr && g->rhs != nullptr && g->tat != nullptr &&
         g->shift != nullptr && g->rest != nullptr && g->cur != nullptr &&
         g->keep != nullptr && g->up != nullptr && g->pinned != nullptr &&
         g->mark != nullptr && g->used != nullptr && g->seen != nullptr &&
         g->list != nullptr && g->kept != nullptr && g->order != nullptr &&
         g->boss != nullptr && g->deep != nullptr && g->link != nullptr;
    if (!ok)
        goto out;
    if (!g->potential)
        ok = base_rows(g, m, ofcol) && base_turn(g);
    any = ok && (g->potential || g->nb > 0);
out:
    free(ofrow);
    free(ofcol);
    if (ok && any) {
        *out = g;
        *work += spent;
    } else {
        jm_percut_free(g);
    }
    return ok;
}

typedef struct {
    double plus, minus, s;
    int64_t n;
} state;

static double rate(const jm_percut *g, const state *z)
{
    const double t = g->period;
    const double r = z->s - t * floor(z->s / t);
    if (r < PERIOD_REST * t || r > (1.0 - PERIOD_REST) * t)
        return -INFINITY;
    return 1.0 - z->plus / r - z->minus / (t - r);
}

static void state_move(const jm_percut *g, state *z, int64_t t, double was,
                       double now)
{
    const double d = g->rest[t];
    if (was > 0.0)
        z->plus -= was * d;
    else
        z->minus += was * d;
    if (now > 0.0)
        z->plus += now * d;
    else
        z->minus -= now * d;
    z->n += (now != 0.0) - (was != 0.0);
}

static void state_try(const jm_percut *g, const state *z, int64_t b,
                      state out[2])
{
    out[0] = out[1] = *z;
    out[0].s += g->shift[b];
    out[1].s -= g->shift[b];
    for (int64_t k = g->at[b]; k < g->at[b + 1]; k++) {
        const int64_t t = g->who[k];
        const double v = g->up[t] ? -g->mul[k] : g->mul[k], c = g->cur[t];
        state_move(g, &out[0], t, c, c + v);
        state_move(g, &out[1], t, c, c - v);
    }
}

static int64_t state_take(jm_percut *g, int64_t b, double sign, int64_t n)
{
    for (int64_t k = g->at[b]; k < g->at[b + 1]; k++) {
        const int64_t t = g->who[k];
        const double v = g->up[t] ? -g->mul[k] : g->mul[k];
        g->cur[t] += sign * v;
        if (g->mark[t] != g->stamp) {
            g->mark[t] = g->stamp;
            g->list[n++] = t;
        }
    }
    return n;
}

static bool cut_store(jm_percut *g, state *z, int64_t n)
{
    double best = rate(g, z);
    for (int64_t q = 0; q < n; q++) {
        const int64_t t = g->kept[q];
        const double c = g->keep[q], w = g->hi[t] - g->lo[t];
        g->pinned[q] = g->up[t];
        if (c == 0.0 || !isfinite(w))
            continue;
        state f = *z;
        const double d = g->rest[t];
        if (c > 0.0) {
            f.plus -= c * d;
            f.minus += c * (w - d);
        } else {
            f.minus += c * d;
            f.plus -= c * (w - d);
        }
        f.s -= c * w;
        const double v = rate(g, &f);
        if (v > best + PERIOD_NEAR) {
            best = v;
            *z = f;
            g->keep[q] = -c;
            g->pinned[q] = !g->up[t];
        }
    }
    const double p = g->period, r = z->s - p * floor(z->s / p);
    if (!(best > PERIOD_SHORT))
        return true;
    const int64_t at = g->n == 0 ? 0 : g->cat[g->n];
    if (!JM_GROW(g->cat, g->cat_cap, g->n + 2) ||
        !JM_GROW(g->clo, g->clo_cap, g->n + 1) ||
        !JM_GROW(g->cwho, g->cwho_cap, at + n) ||
        !JM_GROW(g->cval, g->cval_cap, at + n))
        return false;
    int64_t k = at;
    double need = r * (p - r) / p;
    for (int64_t q = 0; q < n; q++) {
        const int64_t t = g->kept[q];
        const double c = g->keep[q];
        if (c == 0.0)
            continue;
        const double v = c > 0.0 ? c * (p - r) / p : -c * r / p;
        g->cwho[k] = t;
        g->cval[k++] = g->pinned[q] ? -v : v;
        need += g->pinned[q] ? -v * g->hi[t] : v * g->lo[t];
    }
    g->cat[g->n] = at;
    g->clo[g->n++] = need;
    g->cat[g->n] = k;
    return true;
}

static bool grow_from(jm_percut *g, int64_t b, int64_t *work)
{
    g->stamp++;
    state z = {0};
    z.s = g->shift[b];
    for (int64_t k = g->at[b]; k < g->at[b + 1]; k++) {
        const int64_t t = g->who[k];
        state_move(g, &z, t, 0.0, g->up[t] ? -g->mul[k] : g->mul[k]);
    }
    int64_t n = state_take(g, b, 1.0, 0), nk = 0, spent = g->at[b + 1] - g->at[b];
    g->used[b] = g->stamp;
    double best = -INFINITY;
    state keep = z;
    for (int64_t step = 0;; step++) {
        const double now = rate(g, &z);
        if (step == 0 || now > best + 1e-9) {
            best = now;
            keep = z;
            nk = n;
            for (int64_t q = 0; q < n; q++) {
                g->kept[q] = g->list[q];
                g->keep[q] = g->cur[g->list[q]];
            }
            spent += n;
        }
        if (step == PERIOD_STEPS)
            break;
        int64_t pick = -1;
        double top = -INFINITY, sign = 1.0;
        state go = z;
        const int64_t look = g->stamp * (PERIOD_STEPS + 1) + step;
        for (int64_t q = 0; q < n; q++) {
            const int64_t t = g->list[q];
            if (g->cur[t] == 0.0 || !(g->rest[t] > PERIOD_NEAR))
                continue;
            for (int64_t p = g->tat[t]; p < g->tat[t + 1]; p++) {
                const int64_t o = g->tof[p];
                if (g->used[o] == g->stamp || g->seen[o] == look)
                    continue;
                g->seen[o] = look;
                state two[2];
                state_try(g, &z, o, two);
                spent += 2 * (g->at[o + 1] - g->at[o]);
                for (int s = 0; s < 2; s++) {
                    if (two[s].n > PERIOD_LONG)
                        continue;
                    const double v = rate(g, &two[s]);
                    if (v > top + 1e-9) {
                        top = v;
                        pick = o;
                        sign = s == 0 ? 1.0 : -1.0;
                        go = two[s];
                    }
                }
            }
        }
        if (pick < 0)
            break;
        z = go;
        n = state_take(g, pick, sign, n);
        g->used[pick] = g->stamp;
    }
    for (int64_t q = 0; q < n; q++)
        g->cur[g->list[q]] = 0.0;
    *work += spent;
    return !(best > PERIOD_SHORT) || cut_store(g, &keep, nk);
}

int64_t jm_percut_round(jm_percut *g, const jaos_model *m, const double *x,
                        int64_t cap, int64_t *work)
{
    for (int64_t t = 0; t < g->nt; t++) {
        double y = 0.0;
        if (g->row[t] < 0) {
            y = x[g->col[t]];
        } else {
            const int64_t i = g->row[t];
            for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++)
                y += m->ar_value[k] * x[m->ar_index[k]];
            y /= g->scale[t];
        }
        g->up[t] = g->hi[t] - y < y - g->lo[t];
        g->rest[t] = fmax(g->up[t] ? g->hi[t] - y : y - g->lo[t], 0.0);
    }
    const int64_t before = *work;
    *work += m->num_nz + g->nt;
    if (g->potential && (!base_cycles(g, work) || !base_turn(g)))
        return -1;
    for (int64_t b = 0; b < g->nb; b++) {
        double s = g->rhs[b];
        for (int64_t k = g->at[b]; k < g->at[b + 1]; k++)
            s -= g->mul[k] * (g->up[g->who[k]] ? g->hi[g->who[k]]
                                               : g->lo[g->who[k]]);
        g->shift[b] = s;
    }
    *work += 2 * g->at[g->nb];
    g->n = 0;
    if (g->nb == 0)
        return 0;
    const int64_t from = g->potential ? 0 : g->turn % g->nb;
    int64_t done = 0;
    for (; done < g->nb && *work - before < cap; done++)
        if (!grow_from(g, (from + done) % g->nb, work))
            return -1;
    g->turn = from + done;
    return g->n;
}

double jm_percut_get(const jm_percut *g, const jaos_model *m, int64_t k,
                     double *cut)
{
    for (int64_t p = g->cat[k]; p < g->cat[k + 1]; p++) {
        const int64_t t = g->cwho[p], i = g->row[t];
        const double v = g->cval[p];
        if (i < 0) {
            cut[g->col[t]] += v;
            continue;
        }
        for (int64_t q = m->ar_start[i]; q < m->ar_start[i + 1]; q++)
            cut[m->ar_index[q]] += v * (m->ar_value[q] / g->scale[t]);
    }
    return g->clo[k];
}
