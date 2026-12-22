/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr int64_t SYM_MAX_DEPTH = 64;
constexpr int64_t SYM_LEAF_CAP = 64;
constexpr int64_t SYM_CLOCK_STRIDE = 65536;
constexpr int64_t SYM_SORT_RUN = 16;
constexpr int64_t SYM_CONJUGATES = 16;

typedef struct {
    int64_t n, nc, nr;
    int64_t *adj_start, *adj, *lab;
    int64_t *color0;
    int64_t *order, *key_start, *key, *spare;
    int64_t *cells, *inv, *perm, *uf;
    int64_t budget;
    double deadline;
    int64_t *gen;
    int64_t ngen, gcap;
    int64_t *cnt, *hot;
    int64_t stamp;
    bool stable;
} sg;

typedef struct {
    const int64_t *key, *key_start, *color;
} vx_ctx;

static int vertex_cmp(const vx_ctx *c, int64_t a, int64_t b)
{
    if (c->color[a] != c->color[b])
        return c->color[a] < c->color[b] ? -1 : 1;
    const int64_t la = c->key_start[a + 1] - c->key_start[a];
    const int64_t lb = c->key_start[b + 1] - c->key_start[b];
    if (la != lb)
        return la < lb ? -1 : 1;
    const int64_t *ka = c->key + c->key_start[a];
    const int64_t *kb = c->key + c->key_start[b];
    for (int64_t t = 0; t < la; t++)
        if (ka[t] != kb[t])
            return ka[t] < kb[t] ? -1 : 1;
    return a < b ? -1 : a > b;
}

static bool vertex_same(const vx_ctx *c, int64_t a, int64_t b)
{
    if (c->color[a] != c->color[b])
        return false;
    const int64_t la = c->key_start[a + 1] - c->key_start[a];
    const int64_t lb = c->key_start[b + 1] - c->key_start[b];
    if (la != lb)
        return false;
    return memcmp(c->key + c->key_start[a], c->key + c->key_start[b],
                  (size_t)la * sizeof(int64_t)) == 0;
}

static bool vertex_sort(int64_t *a, int64_t *tmp, int64_t n, const vx_ctx *c,
                        double deadline)
{
    for (int64_t w = 1; w < n; w *= 2) {
        if (n >= SYM_CLOCK_STRIDE && jm_past(deadline))
            return false;
        for (int64_t lo = 0; lo < n; lo += 2 * w) {
            const int64_t mid = lo + w < n ? lo + w : n;
            const int64_t hi = lo + 2 * w < n ? lo + 2 * w : n;
            int64_t i = lo, j = mid, k = lo;
            while (i < mid && j < hi)
                tmp[k++] = vertex_cmp(c, a[j], a[i]) < 0 ? a[j++] : a[i++];
            while (i < mid)
                tmp[k++] = a[i++];
            while (j < hi)
                tmp[k++] = a[j++];
        }
        memcpy(a, tmp, (size_t)n * sizeof *a);
    }
    return true;
}

static void key_sort(int64_t *a, int64_t *tmp, int64_t n)
{
    for (int64_t b = 0; b < n; b += SYM_SORT_RUN) {
        const int64_t e = b + SYM_SORT_RUN < n ? b + SYM_SORT_RUN : n;
        for (int64_t i = b + 1; i < e; i++) {
            const int64_t t = a[i];
            int64_t k = i;
            while (k > b && t < a[k - 1]) {
                a[k] = a[k - 1];
                k--;
            }
            a[k] = t;
        }
    }
    int64_t *src = a, *dst = tmp;
    for (int64_t w = SYM_SORT_RUN; w < n; w *= 2) {
        for (int64_t b = 0; b < n; b += 2 * w) {
            const int64_t mid = b + w < n ? b + w : n;
            const int64_t e = b + 2 * w < n ? b + 2 * w : n;
            int64_t i = b, j = mid, k = b;
            while (i < mid && j < e)
                dst[k++] = src[j] < src[i] ? src[j++] : src[i++];
            while (i < mid)
                dst[k++] = src[i++];
            while (j < e)
                dst[k++] = src[j++];
        }
        int64_t *const t = src;
        src = dst;
        dst = t;
    }
    if (src != a)
        memcpy(a, src, (size_t)n * sizeof *a);
}

static bool sg_spent(const sg *g)
{
    return g->budget <= 0 || jm_past(g->deadline);
}

static int64_t sg_count_colors(const sg *g, const int64_t *color)
{
    int64_t k = 0;
    for (int64_t v = 0; v < g->n; v++)
        if (color[v] + 1 > k)
            k = color[v] + 1;
    return k;
}

static void sg_heat(sg *g, const int64_t *color, int64_t v)
{
    for (int64_t p = g->adj_start[v]; p < g->adj_start[v + 1]; p++)
        g->hot[color[g->adj[p]]] = g->stamp;
}

static void sg_heat_split(sg *g, const int64_t *color, int64_t lo, int64_t hi)
{
    int64_t big = lo, most = 0;
    for (int64_t t = lo; t < hi;) {
        int64_t e = t + 1;
        while (e < hi && color[g->order[e]] == color[g->order[t]])
            e++;
        if (e - t > most) {
            most = e - t;
            big = t;
        }
        t = e;
    }
    for (int64_t t = lo; t < hi; t++)
        if (t < big || t >= big + most)
            sg_heat(g, color, g->order[t]);
}

static bool sg_order_cell(sg *g, const vx_ctx *ctx, int64_t lo, int64_t hi,
                          int64_t stride, int64_t *seen)
{
    for (int64_t t = lo; t < hi; t++) {
        const int64_t v = g->order[t], at = g->adj_start[v];
        const int64_t d = g->adj_start[v + 1] - at;
        for (int64_t p = at; p < at + d; p++)
            g->key[p] = g->lab[p] * stride + ctx->color[g->adj[p]];
        key_sort(g->key + at, g->spare, d);
        *seen += d + 1;
        if (*seen >= SYM_CLOCK_STRIDE) {
            if (jm_past(g->deadline))
                return false;
            *seen = 0;
        }
    }
    return vertex_sort(g->order + lo, g->perm + lo, hi - lo, ctx,
                       g->deadline);
}

static bool sg_refine(sg *g, int64_t *color, int64_t alone)
{
    const int64_t n = g->n;
    int64_t ncol = sg_count_colors(g, color);
    memset(g->cnt, 0, (size_t)(ncol + 1) * sizeof *g->cnt);
    for (int64_t v = 0; v < n; v++)
        g->cnt[color[v] + 1]++;
    for (int64_t c = 0; c < ncol; c++)
        g->cnt[c + 1] += g->cnt[c];
    for (int64_t v = 0; v < n; v++)
        g->order[g->cnt[color[v]]++] = v;
    bool all = alone < 0;
    g->stamp++;
    if (!all)
        sg_heat(g, color, alone);
    for (;;) {
        if (sg_spent(g))
            return false;
        g->budget -= g->adj_start[n] + n;
        const vx_ctx ctx = {g->key, g->adj_start, color};
        int64_t *const split = g->cells;
        int64_t nsplit = 0, rank = -1, seen = 0;
        for (int64_t lo = 0; lo < n;) {
            const int64_t c = color[g->order[lo]];
            int64_t hi = lo + 1;
            while (hi < n && color[g->order[hi]] == c)
                hi++;
            g->inv[g->order[lo]] = ++rank;
            if (hi - lo > 1 && (all || g->hot[c] == g->stamp)) {
                if (!sg_order_cell(g, &ctx, lo, hi, ncol + 1, &seen))
                    return false;
                const int64_t first = rank;
                g->inv[g->order[lo]] = rank;
                for (int64_t t = lo + 1; t < hi; t++) {
                    if (!vertex_same(&ctx, g->order[t - 1], g->order[t]))
                        rank++;
                    g->inv[g->order[t]] = rank;
                }
                if (rank > first) {
                    split[nsplit++] = lo;
                    split[nsplit++] = hi;
                }
            } else {
                for (int64_t t = lo + 1; t < hi; t++)
                    g->inv[g->order[t]] = rank;
            }
            lo = hi;
        }
        memcpy(color, g->inv, (size_t)n * sizeof *color);
        g->stable = nsplit == 0;
        if (rank + 1 == ncol)
            return true;
        ncol = rank + 1;
        all = false;
        g->stamp++;
        for (int64_t k = 0; k < nsplit; k += 2)
            sg_heat_split(g, color, split[k], split[k + 1]);
    }
}

static int64_t sg_first_cell(sg *g, const int64_t *color, int64_t *members)
{
    const int64_t n = g->n;
    for (int64_t v = 0; v < n; v++)
        g->cells[v] = 0;
    for (int64_t v = 0; v < n; v++)
        g->cells[color[v]]++;
    int64_t c = -1;
    for (int64_t k = 0; k < n; k++)
        if (g->cells[k] > 1) {
            c = k;
            break;
        }
    if (c < 0)
        return 0;
    int64_t m = 0;
    for (int64_t v = 0; v < n; v++)
        if (color[v] == c)
            members[m++] = v;
    return m;
}

static void sg_individualize(const sg *g, int64_t *color, int64_t v)
{
    const int64_t cv = color[v];
    for (int64_t u = 0; u < g->n; u++)
        color[u] = 2 * color[u] + (color[u] == cv && u != v ? 1 : 0);
}

static bool sg_is_automorphism(sg *g, const int64_t *perm);
static int64_t uf_find(int64_t *uf, int64_t v);

static int sg_find_under(sg *g, int64_t *color, int64_t alone,
                         const int64_t *inv1, int64_t *leaves_left)
{
    const int64_t n = g->n;
    if (!sg_refine(g, color, alone))
        return -1;
    const bool stable = g->stable;
    int64_t *mem = jm_alloc_array(n, sizeof *mem);
    if (mem == nullptr)
        return -1;
    const int64_t m = sg_first_cell(g, color, mem);
    if (m == 0) {
        free(mem);
        for (int64_t v = 0; v < n; v++)
            g->perm[v] = inv1[color[v]];
        (*leaves_left)--;
        if (sg_is_automorphism(g, g->perm))
            return 1;
        return *leaves_left > 0 ? 0 : -1;
    }
    int64_t *save = jm_alloc_array(n, sizeof *save);
    if (save == nullptr) {
        free(mem);
        return -1;
    }
    memcpy(save, color, (size_t)n * sizeof *save);
    int r = 0;
    for (int64_t t = 0; t < m && r == 0; t++) {
        const int64_t u = mem[t];
        bool seen = false;
        for (int64_t q = 0; q < t && !seen; q++)
            seen = uf_find(g->uf, mem[q]) == uf_find(g->uf, u);
        if (seen)
            continue;
        memcpy(color, save, (size_t)n * sizeof *color);
        sg_individualize(g, color, u);
        r = sg_find_under(g, color, stable ? u : -1, inv1, leaves_left);
    }
    free(save);
    free(mem);
    return r;
}

static bool sg_has_edge(const sg *g, int64_t u, int64_t v, int64_t lab)
{
    int64_t lo = g->adj_start[u], hi = g->adj_start[u + 1];
    while (lo < hi) {
        const int64_t mid = lo + (hi - lo) / 2;
        if (g->adj[mid] < v || (g->adj[mid] == v && g->lab[mid] < lab))
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < g->adj_start[u + 1] && g->adj[lo] == v && g->lab[lo] == lab;
}

static bool sg_is_automorphism(sg *g, const int64_t *perm)
{
    const int64_t n = g->n;
    bool identity = true;
    for (int64_t v = 0; v < n; v++) {
        if (perm[v] != v)
            identity = false;
        if (g->color0[perm[v]] != g->color0[v])
            return false;
        if ((v < g->nc) != (perm[v] < g->nc))
            return false;
    }
    if (identity)
        return false;
    for (int64_t v = 0; v < n; v++)
        for (int64_t p = g->adj_start[v]; p < g->adj_start[v + 1]; p++)
            if (!sg_has_edge(g, perm[v], perm[g->adj[p]], g->lab[p]))
                return false;
    g->budget -= g->adj_start[n];
    return true;
}

static int64_t uf_find_impl(int64_t *uf, int64_t v)
{
    while (uf[v] != v) {
        uf[v] = uf[uf[v]];
        v = uf[v];
    }
    return v;
}

static int64_t uf_find(int64_t *uf, int64_t v)
{
    return uf_find_impl(uf, v);
}

static void uf_union(int64_t *uf, int64_t a, int64_t b)
{
    a = uf_find(uf, a);
    b = uf_find(uf, b);
    if (a == b)
        return;
    if (a < b)
        uf[b] = a;
    else
        uf[a] = b;
}

static bool sg_add_generator(sg *g, const int64_t *perm)
{
    if (!JM_GROW(g->gen, g->gcap, (g->ngen + 1) * g->n))
        return false;
    memcpy(g->gen + g->ngen * g->n, perm, (size_t)g->n * sizeof *perm);
    g->ngen++;
    for (int64_t v = 0; v < g->n; v++)
        uf_union(g->uf, v, perm[v]);
    return true;
}

static int dbl_cmp(const void *pa, const void *pb)
{
    const double a = *(const double *)pa, b = *(const double *)pb;
    return a < b ? -1 : a > b;
}

static int64_t rank_of(const double *sorted, int64_t n, double v)
{
    int64_t lo = 0, hi = n;
    while (lo < hi) {
        const int64_t mid = lo + (hi - lo) / 2;
        if (sorted[mid] < v)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

typedef struct {
    double a, b, c, e;
    int64_t d;
    int64_t who;
} ckey;

static int ckey_cmp(const void *pa, const void *pb)
{
    const ckey *p = pa, *q = pb;
    if (p->a != q->a) return p->a < q->a ? -1 : 1;
    if (p->b != q->b) return p->b < q->b ? -1 : 1;
    if (p->c != q->c) return p->c < q->c ? -1 : 1;
    if (p->e != q->e) return p->e < q->e ? -1 : 1;
    if (p->d != q->d) return p->d < q->d ? -1 : 1;
    return p->who < q->who ? -1 : p->who > q->who;
}

static bool ckey_same(const ckey *p, const ckey *q)
{
    return p->a == q->a && p->b == q->b && p->c == q->c && p->e == q->e &&
           p->d == q->d;
}

static double sg_row_sign(const jaos_model *m, int64_t i, const double *sum,
                          const double *first)
{
    const double lo = m->row_lower[i], up = m->row_upper[i];
    if (isfinite(lo) != isfinite(up))
        return isfinite(up) ? 1.0 : -1.0;
    if (fabs(lo) != fabs(up))
        return fabs(up) > fabs(lo) ? 1.0 : -1.0;
    if (lo == up && up != 0.0)
        return up > 0.0 ? 1.0 : -1.0;
    if (sum[i] != 0.0)
        return sum[i] > 0.0 ? 1.0 : -1.0;
    return first[i] < 0.0 ? -1.0 : 1.0;
}

static jaos_status sg_build(sg *g, const jaos_model *m)
{
    const int64_t nc = m->num_col, nr = m->num_row, nz = m->num_nz;
    const int64_t qz = m->q_start != nullptr ? m->q_nz : 0;
    const int64_t ez = 2 * (nz + qz);
    const int64_t n = nc + nr;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    g->n = n;
    g->nc = nc;
    g->nr = nr;
    g->adj_start = jm_calloc_array(n + 1, sizeof *g->adj_start);
    g->adj = jm_alloc_array(ez > 0 ? ez : 1, sizeof *g->adj);
    g->lab = jm_alloc_array(ez > 0 ? ez : 1, sizeof *g->lab);
    g->color0 = jm_alloc_array(n > 0 ? n : 1, sizeof *g->color0);
    g->order = jm_alloc_array(n > 0 ? n : 1, sizeof *g->order);
    g->key = jm_alloc_array(ez > 0 ? ez : 1, sizeof *g->key);
    g->spare = jm_alloc_array(ez > 0 ? ez : 1, sizeof *g->spare);
    g->cells = jm_alloc_array(n > 0 ? n : 1, sizeof *g->cells);
    g->inv = jm_alloc_array(n > 0 ? n : 1, sizeof *g->inv);
    g->perm = jm_alloc_array(n > 0 ? n : 1, sizeof *g->perm);
    g->uf = jm_alloc_array(n > 0 ? n : 1, sizeof *g->uf);
    g->cnt = jm_alloc_array(2 * n + 2, sizeof *g->cnt);
    g->hot = jm_calloc_array(2 * n + 2, sizeof *g->hot);
    double *vals = jm_alloc_array(nz + qz > 0 ? nz + qz : 1, sizeof *vals);
    ckey *keys = jm_alloc_array(n > 0 ? n : 1, sizeof *keys);
    int64_t *indmark = jm_calloc_array(nc > 0 ? nc : 1, sizeof *indmark);
    double *rsign = jm_calloc_array(3 * (nr > 0 ? nr : 1), sizeof *rsign);
    if (g->adj_start == nullptr || g->adj == nullptr || g->lab == nullptr ||
        g->color0 == nullptr || g->order == nullptr || g->key == nullptr ||
        g->spare == nullptr ||
        g->cells == nullptr || g->inv == nullptr || g->perm == nullptr ||
        g->uf == nullptr || g->cnt == nullptr || g->hot == nullptr ||
        vals == nullptr || keys == nullptr ||
        indmark == nullptr || rsign == nullptr) {
        free(vals);
        free(keys);
        free(indmark);
        free(rsign);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    if (m->row_ind_col != nullptr)
        for (int64_t i = 0; i < nr; i++)
            if (m->row_ind_col[i] >= 0)
                indmark[m->row_ind_col[i]] = m->row_ind_col[i] + 1;
    double *rsum = rsign + (nr > 0 ? nr : 1), *rfirst = rsum + (nr > 0 ? nr : 1);
    for (int64_t j = 0; j < nc; j++)
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            const int64_t i = m->a_index[p];
            rsum[i] += m->a_value[p];
            if (rfirst[i] == 0.0)
                rfirst[i] = m->a_value[p];
        }
    for (int64_t i = 0; i < nr; i++)
        rsign[i] = sg_row_sign(m, i, rsum, rfirst);
    for (int64_t j = 0; j < nc; j++)
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++)
            vals[p] = rsign[m->a_index[p]] * m->a_value[p];
    qsort(vals, (size_t)nz, sizeof *vals, dbl_cmp);
    int64_t nv = 0;
    for (int64_t k = 0; k < nz; k++)
        if (nv == 0 || vals[k] != vals[nv - 1])
            vals[nv++] = vals[k];
    double *qvals = vals + nv;
    for (int64_t k = 0; k < qz; k++)
        qvals[k] = sigma * m->q_value[k];
    qsort(qvals, (size_t)qz, sizeof *qvals, dbl_cmp);
    int64_t nq = 0;
    for (int64_t k = 0; k < qz; k++)
        if (nq == 0 || qvals[k] != qvals[nq - 1])
            qvals[nq++] = qvals[k];
    for (int64_t j = 0; j < nc; j++)
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            g->adj_start[j + 1]++;
            g->adj_start[nc + m->a_index[p] + 1]++;
        }
    for (int64_t j = 0; j < nc && qz > 0; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
            g->adj_start[j + 1]++;
            g->adj_start[m->q_index[p] + 1]++;
        }
    for (int64_t v = 0; v < n; v++)
        g->adj_start[v + 1] += g->adj_start[v];
    for (int64_t v = 0; v < n; v++)
        g->cells[v] = g->adj_start[v];
    for (int64_t j = 0; j < nc; j++)
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            const int64_t i = nc + m->a_index[p];
            const int64_t l = rank_of(vals, nv,
                                      rsign[m->a_index[p]] * m->a_value[p]);
            g->adj[g->cells[j]] = i;
            g->lab[g->cells[j]] = l;
            g->cells[j]++;
            g->adj[g->cells[i]] = j;
            g->lab[g->cells[i]] = l;
            g->cells[i]++;
        }
    for (int64_t j = 0; j < nc && qz > 0; j++)
        for (int64_t p = m->q_start[j]; p < m->q_start[j + 1]; p++) {
            const int64_t i = m->q_index[p];
            const int64_t l = nv + rank_of(qvals, nq, sigma * m->q_value[p]);
            g->adj[g->cells[j]] = i;
            g->lab[g->cells[j]] = l;
            g->cells[j]++;
            g->adj[g->cells[i]] = j;
            g->lab[g->cells[i]] = l;
            g->cells[i]++;
        }
    for (int64_t j = 0; j < nc; j++) {
        keys[j] = (ckey){ .a = sigma * m->col_cost[j], .b = m->col_lower[j],
                          .c = m->col_upper[j],
                          .e = m->col_quad != nullptr ? sigma * m->col_quad[j]
                                                      : 0.0,
                          .d = (m->col_integer != nullptr && m->col_integer[j])
                               + 2 * (m->col_semi != nullptr && m->col_semi[j])
                               + 4 * indmark[j],
                          .who = j };
    }
    qsort(keys, (size_t)nc, sizeof *keys, ckey_cmp);
    int64_t rank = 0;
    for (int64_t t = 0; t < nc; t++) {
        if (t > 0 && !ckey_same(&keys[t - 1], &keys[t]))
            rank++;
        g->color0[keys[t].who] = rank;
    }
    const int64_t col_colors = nc > 0 ? rank + 1 : 0;
    for (int64_t i = 0; i < nr; i++)
        keys[i] = (ckey){ .a = rsign[i] > 0.0 ? m->row_lower[i]
                                              : 0.0 - m->row_upper[i],
                          .b = rsign[i] > 0.0 ? m->row_upper[i]
                                              : 0.0 - m->row_lower[i],
                          .c = 0.0,
                          .e = 0.0,
                          .d = m->row_ind_col != nullptr ? m->row_ind_col[i] : -1,
                          .who = i };
    qsort(keys, (size_t)nr, sizeof *keys, ckey_cmp);
    rank = 0;
    for (int64_t t = 0; t < nr; t++) {
        if (t > 0 && !ckey_same(&keys[t - 1], &keys[t]))
            rank++;
        g->color0[nc + keys[t].who] = col_colors + rank;
    }
    for (int64_t v = 0; v < n; v++) {
        const int64_t d = g->adj_start[v + 1] - g->adj_start[v];
        int64_t *a = g->adj + g->adj_start[v], *l = g->lab + g->adj_start[v];
        for (int64_t x = 1; x < d; x++) {
            const int64_t av = a[x], lv = l[x];
            int64_t y = x;
            while (y > 0 && (a[y - 1] > av || (a[y - 1] == av && l[y - 1] > lv))) {
                a[y] = a[y - 1];
                l[y] = l[y - 1];
                y--;
            }
            a[y] = av;
            l[y] = lv;
        }
        g->uf[v] = v;
    }
    free(vals);
    free(keys);
    free(indmark);
    free(rsign);
    return JAOS_OK;
}

static void sg_free(sg *g)
{
    free(g->adj_start); free(g->adj); free(g->lab); free(g->color0);
    free(g->order); free(g->key); free(g->spare); free(g->cells); free(g->inv);
    free(g->perm); free(g->uf); free(g->gen); free(g->cnt);
    free(g->hot);
    memset(g, 0, sizeof *g);
}

void jm_symmetry_free(jm_symmetry *s)
{
    free(s->gen);
    free(s->orbit);
    memset(s, 0, sizeof *s);
}

jaos_status jm_symmetry_find(const jaos_model *m, int64_t work_cap,
                             double deadline, jm_symmetry *out, int64_t *work)
{
    memset(out, 0, sizeof *out);
    out->nc = m->num_col;
    if (m->num_col == 0 || m->num_sos > 0)
        return JAOS_OK;
    sg g = {0};
    jaos_status st = sg_build(&g, m);
    if (st != JAOS_OK) {
        sg_free(&g);
        return st;
    }
    const int64_t n = g.n;
    g.budget = work_cap;
    g.deadline = deadline;
    int64_t *color = jm_alloc_array(n, sizeof *color);
    int64_t *members = jm_alloc_array(n, sizeof *members);
    int64_t *leaf1 = jm_alloc_array(n, sizeof *leaf1);
    int64_t *inv1 = jm_alloc_array(n, sizeof *inv1);
    int64_t *saved = nullptr, *cellv = nullptr, *cellstart = nullptr;
    int64_t *chosen = nullptr;
    st = JAOS_ERR_OUT_OF_MEMORY;
    if (color == nullptr || members == nullptr || leaf1 == nullptr ||
        inv1 == nullptr)
        goto out;
    memcpy(color, g.color0, (size_t)n * sizeof *color);
    if (!sg_refine(&g, color, -1)) {
        st = JAOS_OK;
        goto out;
    }
    saved = jm_alloc_array(SYM_MAX_DEPTH * n, sizeof *saved);
    cellv = jm_alloc_array(SYM_MAX_DEPTH * n, sizeof *cellv);
    cellstart = jm_calloc_array(SYM_MAX_DEPTH + 1, sizeof *cellstart);
    chosen = jm_alloc_array(SYM_MAX_DEPTH, sizeof *chosen);
    if (saved == nullptr || cellv == nullptr || cellstart == nullptr ||
        chosen == nullptr)
        goto out;
    int64_t depth = 0;
    bool stored = true, stable[SYM_MAX_DEPTH];
    for (;;) {
        const int64_t mcount = sg_first_cell(&g, color, members);
        if (mcount == 0)
            break;
        if (depth < SYM_MAX_DEPTH && stored) {
            memcpy(saved + depth * n, color, (size_t)n * sizeof *color);
            memcpy(cellv + cellstart[depth], members,
                   (size_t)mcount * sizeof *members);
            cellstart[depth + 1] = cellstart[depth] + mcount;
            chosen[depth] = members[0];
            stable[depth] = g.stable;
            depth++;
        } else {
            stored = false;
        }
        sg_individualize(&g, color, members[0]);
        if (!sg_refine(&g, color, g.stable ? members[0] : -1)) {
            st = JAOS_OK;
            goto out;
        }
    }
    for (int64_t v = 0; v < n; v++) {
        leaf1[v] = color[v];
        inv1[color[v]] = v;
    }
    for (int64_t lev = depth - 1; lev >= 0 && !sg_spent(&g); lev--) {
        const int64_t m0 = cellstart[lev], m1 = cellstart[lev + 1];
        for (int64_t t = m0; t < m1 && !sg_spent(&g); t++) {
            const int64_t w = cellv[t];
            if (w == chosen[lev])
                continue;
            bool seen = false;
            for (int64_t u = m0; u < t && !seen; u++)
                seen = uf_find(g.uf, cellv[u]) == uf_find(g.uf, w);
            if (seen)
                continue;
            memcpy(color, saved + lev * n, (size_t)n * sizeof *color);
            sg_individualize(&g, color, w);
            int64_t leaves_left = SYM_LEAF_CAP;
            const int r = sg_find_under(&g, color, stable[lev] ? w : -1, inv1,
                                        &leaves_left);
            if (r == 1 && !sg_add_generator(&g, g.perm))
                goto out;
            if (sg_spent(&g))
                break;
        }
    }
    st = JAOS_OK;
    if (g.ngen > 0) {
        const int64_t nc = g.nc;
        out->gen = jm_alloc_array(g.ngen * nc, sizeof *out->gen);
        out->orbit = jm_alloc_array(nc, sizeof *out->orbit);
        if (out->gen == nullptr || out->orbit == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto out;
        }
        for (int64_t k = 0; k < g.ngen; k++)
            memcpy(out->gen + k * nc, g.gen + k * n, (size_t)nc * sizeof *out->gen);
        out->ngen = out->found = g.ngen;
        for (int64_t j = 0; j < nc; j++)
            g.cells[j] = 0;
        for (int64_t j = 0; j < nc; j++) {
            out->orbit[j] = uf_find(g.uf, j);
            g.cells[out->orbit[j]]++;
        }
        for (int64_t j = 0; j < nc; j++) {
            if (g.cells[j] > 1)
                out->norbit++;
            if (g.cells[j] > out->largest)
                out->largest = g.cells[j];
        }
    }
out:
    *work += work_cap - (g.budget > 0 ? g.budget : 0);
    free(color); free(members); free(leaf1); free(inv1);
    free(saved); free(cellv); free(cellstart); free(chosen);
    sg_free(&g);
    if (st != JAOS_OK)
        jm_symmetry_free(out);
    return st;
}

static uint64_t perm_hash(const int64_t *p, int64_t nc)
{
    uint64_t h = 14695981039346656037u;
    for (int64_t j = 0; j < nc; j++)
        if (p[j] != j)
            h = (h ^ ((uint64_t)p[j] * 2654435761u + (uint64_t)j)) *
                1099511628211u;
    return h;
}

bool jm_symmetry_close(jm_symmetry *s, int64_t room, int64_t *work)
{
    const int64_t nc = s->nc, most = SYM_CONJUGATES * s->found;
    if (s->ngen < 2 || s->ngen >= most)
        return true;
    int64_t cap = s->ngen * nc;
    int64_t *const q = jm_alloc_array(nc, sizeof *q);
    uint64_t *const mark = jm_alloc_array(most, sizeof *mark);
    bool ok = q != nullptr && mark != nullptr;
    for (int64_t k = 0; ok && k < s->ngen; k++)
        mark[k] = perm_hash(s->gen + k * nc, nc);
    for (int64_t b = 1; ok && b < s->ngen; b++)
        for (int64_t t = 0; ok && t < 2 * b && s->ngen < most; t++) {
            const int64_t cost = 2 * nc + s->ngen;
            if (room < cost)
                goto out;
            room -= cost;
            *work += cost;
            const int64_t *const p = s->gen + (t % 2 == 0 ? t / 2 : b) * nc;
            const int64_t *const r = s->gen + (t % 2 == 0 ? b : t / 2) * nc;
            for (int64_t j = 0; j < nc; j++)
                q[p[j]] = p[r[j]];
            const uint64_t h = perm_hash(q, nc);
            bool known = false;
            for (int64_t k = 0; !known && k < s->ngen; k++)
                known = mark[k] == h &&
                        memcmp(s->gen + k * nc, q,
                               (size_t)nc * sizeof *q) == 0;
            if (known)
                continue;
            ok = JM_GROW(s->gen, cap, (s->ngen + 1) * nc);
            if (!ok)
                break;
            memcpy(s->gen + s->ngen * nc, q, (size_t)nc * sizeof *q);
            mark[s->ngen++] = h;
        }
out:
    free(q);
    free(mark);
    return ok;
}
