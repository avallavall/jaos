/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr double CUTSET_CREEP = 1e-5;
constexpr double CUTSET_SHORT = 1e-4;
constexpr double CUTSET_NEED = 1e-6;

struct jm_netcut {
    int64_t nc, nn, na;
    int64_t *row, *end[2], *col;
    double *lam, *need[2], *low;
    int64_t *at, *arc;
    int64_t *vub_at, *vub_y;
    double *vub_u, *vub_c;
    double *room;
    int64_t *way, *queue, *seen[2];
    int64_t stamp, turn;
    uint64_t *table;
    int64_t table_cap, table_n;
    int64_t *from, from_cap, *who, who_cap, n;
    double *times;
    int64_t times_cap;
    bool *loose, stock;
    double *term, *mult;
    int64_t *out, *tie;
    int64_t *pat, pat_cap, *pcol, pcol_cap, np;
    double *pval, *prhs;
    int64_t pval_cap, prhs_cap;
};

static int64_t some(int64_t n)
{
    return n > 0 ? n : 1;
}

void jm_netcut_free(jm_netcut *g)
{
    if (g == nullptr)
        return;
    free(g->row); free(g->end[0]); free(g->end[1]); free(g->col); free(g->lam);
    free(g->need[0]); free(g->need[1]); free(g->low); free(g->at); free(g->arc);
    free(g->vub_at); free(g->vub_y); free(g->vub_u); free(g->vub_c);
    free(g->room); free(g->way); free(g->queue); free(g->seen[0]);
    free(g->seen[1]); free(g->table);
    free(g->from); free(g->who); free(g->times);
    free(g->loose); free(g->term); free(g->mult); free(g->out); free(g->tie);
    free(g->pat); free(g->pcol); free(g->pval); free(g->prhs);
    free(g);
}

static double node_scale(const jaos_model *m, int64_t i)
{
    const int64_t b = m->ar_start[i], e = m->ar_start[i + 1];
    if (e == b || (!isfinite(m->row_lower[i]) && !isfinite(m->row_upper[i])) ||
        (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0))
        return 0.0;
    const double a = fabs(m->ar_value[b]);
    for (int64_t k = b; k < e; k++)
        if (m->col_integer[m->ar_index[k]] || fabs(m->ar_value[k]) != a)
            return 0.0;
    return a;
}

static bool vub_of(const jaos_model *m, const jaos_model *lp, const double *lo,
                   const double *hi, int64_t i, int t, int64_t *j, int64_t *y,
                   double *u, double *c)
{
    const int64_t b = lp->ar_start[i];
    *j = lp->ar_index[b + t];
    *y = lp->ar_index[b + 1 - t];
    const double a = lp->ar_value[b + t], v = lp->ar_value[b + 1 - t];
    if (m->col_integer[*j] || !m->col_integer[*y] || lo[*y] != 0.0 ||
        hi[*y] != 1.0 || a == 0.0)
        return false;
    const double r = a > 0.0 ? lp->row_upper[i] : lp->row_lower[i];
    *u = -v / a;
    *c = r / a;
    return isfinite(r) && *u > 0.0 && (*c == 0.0 || *c == lo[*j]);
}

void jm_vubs_free(jm_vubs *v)
{
    free(v->col); free(v->y); free(v->u); free(v->c);
    memset(v, 0, sizeof *v);
}

static bool vub_push(jm_vubs *v, int64_t j, int64_t y, double u, double c)
{
    const int64_t n = v->n + 1;
    if (!JM_GROW(v->col, v->col_cap, n) || !JM_GROW(v->y, v->y_cap, n) ||
        !JM_GROW(v->u, v->u_cap, n) || !JM_GROW(v->c, v->c_cap, n))
        return false;
    v->col[v->n] = j;
    v->y[v->n] = y;
    v->u[v->n] = u;
    v->c[v->n++] = c;
    return true;
}

static int64_t row_switch(const jaos_model *m, const jaos_model *lp,
                          const double *lo, const double *hi, int64_t i,
                          double sg, double *cy)
{
    const double b = sg > 0.0 ? lp->row_upper[i] : -lp->row_lower[i];
    int64_t y = -1;
    double least = 0.0;
    if (!isfinite(b))
        return -1;
    for (int64_t k = lp->ar_start[i]; k < lp->ar_start[i + 1]; k++) {
        const int64_t j = lp->ar_index[k];
        const double a = sg * lp->ar_value[k];
        if (m->col_integer[j] && a < 0.0 && lo[j] == 0.0 && hi[j] == 1.0) {
            if (y >= 0)
                return -1;
            y = j;
            *cy = -a;
            continue;
        }
        const double e = a > 0.0 ? lo[j] : hi[j];
        if (a != 0.0 && !isfinite(e))
            return -1;
        least += a != 0.0 ? a * e : 0.0;
    }
    return least == b ? y : -1;
}

bool jm_vubs_read(const jaos_model *m, const jaos_model *lp, const double *lo,
                  const double *hi, jm_vubs *v, int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    double *const top = jm_alloc_array(some(nc), sizeof *top);
    bool ok = top != nullptr;
    *work += m->num_nz + nc + nr;
    for (int64_t j = 0; j < nc && ok; j++)
        top[j] = hi[j];
    for (int64_t i = 0; i < nr && ok; i++) {
        if (lp->ar_start[i + 1] - lp->ar_start[i] != 2 ||
            (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0))
            continue;
        int64_t j = 0, y = 0;
        double u = 0.0, c = 0.0;
        for (int t = 0; t < 2 && ok; t++) {
            if (!vub_of(m, lp, lo, hi, i, t, &j, &y, &u, &c))
                continue;
            top[j] = fmin(top[j], u + c);
            ok = vub_push(v, j, y, u, c);
        }
    }
    v->plain = v->n;
    for (int64_t i = 0; i < nr && ok; i++) {
        if (lp->ar_start[i + 1] - lp->ar_start[i] < 3 ||
            (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0))
            continue;
        for (int side = 0; side < 2 && ok; side++) {
            const double sg = side == 0 ? 1.0 : -1.0;
            double cy = 0.0;
            const int64_t y = row_switch(m, lp, lo, hi, i, sg, &cy);
            for (int64_t k = lp->ar_start[i];
                 k < lp->ar_start[i + 1] && ok && y >= 0; k++) {
                const int64_t j = lp->ar_index[k];
                const double a = sg * lp->ar_value[k];
                if (a > 0.0 && !m->col_integer[j] && top[j] > lo[j])
                    ok = vub_push(v, j, y, fmin(cy / a, top[j] - lo[j]), lo[j]);
            }
        }
    }
    free(top);
    return ok;
}

static bool vubs_build(jm_netcut *g, const jaos_model *m, const double *lo,
                       const double *hi, int64_t *work)
{
    jm_vubs v = {0};
    const bool ok = jm_vubs_read(m, m, lo, hi, &v, work);
    const int64_t n = some(v.n);
    g->vub_at = jm_calloc_array(g->nc + 2, sizeof *g->vub_at);
    g->vub_y = jm_alloc_array(n, sizeof *g->vub_y);
    g->vub_u = jm_alloc_array(n, sizeof *g->vub_u);
    g->vub_c = jm_alloc_array(n, sizeof *g->vub_c);
    if (!ok || g->vub_at == nullptr || g->vub_y == nullptr ||
        g->vub_u == nullptr || g->vub_c == nullptr) {
        jm_vubs_free(&v);
        return false;
    }
    for (int64_t k = 0; k < v.n; k++)
        g->vub_at[v.col[k] + 2]++;
    for (int64_t j = 0; j < g->nc; j++)
        g->vub_at[j + 2] += g->vub_at[j + 1];
    for (int64_t k = 0; k < v.n; k++) {
        const int64_t q = g->vub_at[v.col[k] + 1]++;
        g->vub_y[q] = v.y[k];
        g->vub_u[q] = v.u[k];
        g->vub_c[q] = v.c[k];
    }
    jm_vubs_free(&v);
    return true;
}

static bool signs_find(jm_netcut *g, const jaos_model *m, int64_t *node)
{
    int64_t *const q = jm_alloc_array(some(g->nn), sizeof *q);
    if (q == nullptr)
        return false;
    for (int64_t s = 0; s < g->nn; s++) {
        if (g->lam[s] < 0.0)
            continue;
        int64_t n = 0;
        q[n++] = s;
        g->lam[s] = -g->lam[s];
        for (int64_t h = 0; h < n; h++) {
            const int64_t i = g->row[q[h]];
            const double mine = g->need[0][q[h]];
            for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
                const int64_t j = m->ar_index[k];
                for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
                    const int64_t o = node[m->a_index[p]];
                    if (o < 0 || g->lam[o] < 0.0)
                        continue;
                    g->lam[o] = -g->lam[o];
                    g->need[0][o] = (m->ar_value[k] > 0.0) == (m->a_value[p] > 0.0)
                                        ? -mine : mine;
                    q[n++] = o;
                }
            }
        }
    }
    for (int64_t s = 0; s < g->nn; s++)
        g->lam[s] = g->need[0][s] * -g->lam[s];
    free(q);
    return true;
}

static void needs_find(jm_netcut *g, const jaos_model *m, const double *lo)
{
    for (int64_t s = 0; s < g->nn; s++) {
        const int64_t i = g->row[s];
        const double l = g->lam[s];
        g->need[0][s] = l > 0.0 ? l * m->row_lower[i] : l * m->row_upper[i];
        g->need[1][s] = l > 0.0 ? -l * m->row_upper[i] : -l * m->row_lower[i];
    }
    for (int64_t k = 0; k < g->na; k++) {
        const double l = lo[g->col[k]];
        g->low[k] = isfinite(l) ? l : 0.0;
        g->loose[k] = !isfinite(l);
        for (int o = 0; o < 2; o++) {
            const int64_t in = g->end[1 - o][k], out = g->end[o][k];
            if (in < g->nn)
                g->need[o][in] -= g->low[k];
            if (out < g->nn)
                g->need[o][out] += g->low[k];
        }
    }
}

static bool arcs_build(jm_netcut *g, const jaos_model *m, const int64_t *node)
{
    int64_t most = 0;
    for (int64_t s = 0; s < g->nn; s++)
        most += m->ar_start[g->row[s] + 1] - m->ar_start[g->row[s]];
    g->end[0] = jm_alloc_array(some(most), sizeof *g->end[0]);
    g->end[1] = jm_alloc_array(some(most), sizeof *g->end[1]);
    g->col = jm_alloc_array(some(most), sizeof *g->col);
    g->low = jm_alloc_array(some(most), sizeof *g->low);
    g->loose = jm_calloc_array(some(most), sizeof *g->loose);
    g->term = jm_alloc_array(some(most), sizeof *g->term);
    g->mult = jm_alloc_array(some(most), sizeof *g->mult);
    g->out = jm_alloc_array(some(most), sizeof *g->out);
    g->tie = jm_alloc_array(some(most), sizeof *g->tie);
    g->at = jm_calloc_array(g->nn + 3, sizeof *g->at);
    if (g->end[0] == nullptr || g->end[1] == nullptr || g->col == nullptr ||
        g->low == nullptr || g->at == nullptr || g->loose == nullptr ||
        g->term == nullptr || g->mult == nullptr || g->out == nullptr ||
        g->tie == nullptr)
        return false;
    for (int64_t j = 0; j < m->num_col; j++) {
        int64_t who[2] = {0, 0}, n = 0;
        double sign[2] = {0.0, 0.0};
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1]; p++) {
            const int64_t s = node[m->a_index[p]];
            if (s < 0)
                continue;
            if (n < 2) {
                who[n] = s;
                sign[n] = m->a_value[p] * g->lam[s];
            }
            n++;
        }
        const bool whole = n == 2 && (sign[0] > 0.0) != (sign[1] > 0.0);
        for (int64_t p = m->a_start[j]; p < m->a_start[j + 1] && !whole; p++) {
            const int64_t s = node[m->a_index[p]];
            if (s < 0)
                continue;
            const int in = m->a_value[p] * g->lam[s] > 0.0;
            g->end[in][g->na] = s;
            g->end[1 - in][g->na] = g->nn;
            g->col[g->na++] = j;
        }
        if (whole) {
            const int in = sign[0] > 0.0;
            g->end[in][g->na] = who[0];
            g->end[1 - in][g->na] = who[1];
            g->col[g->na++] = j;
        }
    }
    for (int64_t k = 0; k < g->na; k++) {
        g->at[g->end[0][k] + 2]++;
        g->at[g->end[1][k] + 2]++;
    }
    for (int64_t s = 0; s <= g->nn; s++)
        g->at[s + 2] += g->at[s + 1];
    g->arc = jm_alloc_array(some(2 * g->na), sizeof *g->arc);
    if (g->arc == nullptr)
        return false;
    for (int64_t k = 0; k < g->na; k++) {
        g->arc[g->at[g->end[0][k] + 1]++] = k;
        g->arc[g->at[g->end[1][k] + 1]++] = k;
    }
    return true;
}

bool jm_netcut_new(const jaos_model *m, const double *lo, const double *hi,
                   jm_netcut **out, int64_t *work)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    *out = nullptr;
    jm_netcut *const g = jm_calloc_array(1, sizeof *g);
    int64_t *const node = jm_alloc_array(some(nr), sizeof *node);
    bool ok = g != nullptr && node != nullptr, any = false;
    if (!ok)
        goto out;
    *work += 4 * m->num_nz + nc + nr;
    g->nc = nc;
    for (int64_t i = 0; i < nr; i++)
        node[i] = node_scale(m, i) > 0.0 ? g->nn++ : -1;
    g->row = jm_alloc_array(some(g->nn), sizeof *g->row);
    g->lam = jm_alloc_array(some(g->nn), sizeof *g->lam);
    g->need[0] = jm_alloc_array(some(g->nn), sizeof *g->need[0]);
    g->need[1] = jm_alloc_array(some(g->nn), sizeof *g->need[1]);
    ok = g->row != nullptr && g->lam != nullptr && g->need[0] != nullptr &&
         g->need[1] != nullptr;
    if (!ok || g->nn < 2)
        goto out;
    for (int64_t i = 0; i < nr; i++)
        if (node[i] >= 0) {
            g->row[node[i]] = i;
            g->lam[node[i]] = 1.0 / node_scale(m, i);
            g->need[0][node[i]] = 1.0;
        }
    ok = signs_find(g, m, node) && arcs_build(g, m, node) &&
         vubs_build(g, m, lo, hi, work);
    if (!ok)
        goto out;
    needs_find(g, m, lo);
    for (int64_t k = 0; k < g->na && !g->stock; k++)
        g->stock = g->end[0][k] < g->nn && g->end[1][k] < g->nn &&
                   g->vub_at[g->col[k]] == g->vub_at[g->col[k] + 1];
    for (int64_t s = 0; s < g->nn && !any; s++)
        for (int o = 0; o < 2; o++)
            any = any || (isfinite(g->need[o][s]) && g->need[o][s] > CUTSET_NEED);
    g->room = jm_alloc_array(some(2 * g->na), sizeof *g->room);
    g->way = jm_alloc_array(g->nn + 1, sizeof *g->way);
    g->queue = jm_alloc_array(g->nn + 1, sizeof *g->queue);
    g->seen[0] = jm_calloc_array(g->nn + 1, sizeof *g->seen[0]);
    g->seen[1] = jm_calloc_array(g->nn + 1, sizeof *g->seen[1]);
    ok = g->room != nullptr && g->way != nullptr && g->queue != nullptr &&
         g->seen[0] != nullptr && g->seen[1] != nullptr;
out:
    free(node);
    if (ok && any)
        *out = g;
    else
        jm_netcut_free(g);
    return ok;
}

bool jm_netcut_stock(const jm_netcut *g)
{
    return g->stock;
}

int64_t jm_netcut_nodes(const jm_netcut *g)
{
    return g->nn;
}

bool jm_netcut_vub(const jm_netcut *g, int64_t j, const double *x, double lo,
                   double d, int64_t *y, double *u, double *c)
{
    double best = INFINITY;
    for (int64_t q = g->vub_at[j]; q < g->vub_at[j + 1]; q++) {
        const double v = fmin(g->vub_u[q] + g->vub_c[q] - lo, d) * x[g->vub_y[q]];
        if (!(v < best))
            continue;
        best = v;
        *y = g->vub_y[q];
        *u = g->vub_u[q];
        *c = g->vub_c[q];
    }
    return isfinite(best);
}

static void rooms_fill(jm_netcut *g, const double *x, double d)
{
    for (int64_t k = 0; k < g->na; k++) {
        const int64_t j = g->col[k];
        const double v = x[j] - g->low[k];
        int64_t y = 0;
        double u = 0.0, c = 0.0, r = fmax(v, 0.0);
        if (jm_netcut_vub(g, j, x, g->low[k], d, &y, &u, &c))
            r = fmin(u + c - g->low[k], d) * x[y];
        g->room[2 * k] = r + CUTSET_CREEP * d;
        g->room[2 * k + 1] = fmax(-v, 0.0);
    }
}

static bool node_open(const jm_netcut *g, int o, int64_t s)
{
    return s == g->nn || !(g->need[o][s] >= 0.0);
}

static int64_t path_find(jm_netcut *g, int o, int64_t t, int64_t *work)
{
    int64_t n = 0;
    g->stamp++;
    g->queue[n++] = t;
    g->seen[0][t] = g->stamp;
    g->way[t] = -1;
    for (int64_t h = 0; h < n; h++) {
        const int64_t s = g->queue[h];
        if (node_open(g, o, s))
            return s;
        *work += g->at[s + 1] - g->at[s];
        for (int64_t p = g->at[s]; p < g->at[s + 1]; p++) {
            const int64_t k = g->arc[p];
            const bool in = g->end[1 - o][k] == s;
            const int64_t w = in ? g->end[o][k] : g->end[1 - o][k];
            if (g->seen[0][w] == g->stamp || !(g->room[2 * k + (in ? 0 : 1)] > 0.0))
                continue;
            g->seen[0][w] = g->stamp;
            g->way[w] = 2 * k + (in ? 0 : 1);
            g->queue[n++] = w;
        }
    }
    return -1;
}

static double path_push(jm_netcut *g, int o, int64_t s, int64_t t)
{
    double most = INFINITY;
    for (int64_t w = s; w != t;) {
        const int64_t e = g->way[w];
        most = fmin(most, g->room[e]);
        w = g->end[(e & 1) != 0 ? o : 1 - o][e / 2];
    }
    for (int64_t w = s; w != t;) {
        const int64_t e = g->way[w];
        g->room[e] = g->room[e] == most ? 0.0 : g->room[e] - most;
        g->room[e ^ 1] += most;
        w = g->end[(e & 1) != 0 ? o : 1 - o][e / 2];
    }
    return most;
}

static void reach_from_open(jm_netcut *g, int o, int64_t *work)
{
    int64_t n = 0;
    for (int64_t s = 0; s <= g->nn; s++)
        if (node_open(g, o, s)) {
            g->seen[1][s] = g->stamp;
            g->queue[n++] = s;
        }
    *work += g->nn;
    for (int64_t h = 0; h < n; h++) {
        const int64_t s = g->queue[h];
        *work += g->at[s + 1] - g->at[s];
        for (int64_t p = g->at[s]; p < g->at[s + 1]; p++) {
            const int64_t k = g->arc[p];
            const bool out = g->end[o][k] == s;
            const int64_t w = out ? g->end[1 - o][k] : g->end[o][k];
            if (g->seen[1][w] == g->stamp || !(g->room[2 * k + (out ? 0 : 1)] > 0.0))
                continue;
            g->seen[1][w] = g->stamp;
            g->queue[n++] = w;
        }
    }
}

static uint64_t node_key(uint64_t v)
{
    v += 0x9e3779b97f4a7c15u;
    v = (v ^ (v >> 30)) * 0xbf58476d1ce4e5b9u;
    v = (v ^ (v >> 27)) * 0x94d049bb133111ebu;
    return v ^ (v >> 31);
}

static bool set_new(jm_netcut *g, uint64_t key, bool *fresh)
{
    key = key == 0 ? 1 : key;
    if (2 * (g->table_n + 1) > g->table_cap) {
        const int64_t cap = g->table_cap > 0 ? 2 * g->table_cap : 256;
        uint64_t *const t = jm_calloc_array(cap, sizeof *t);
        if (t == nullptr)
            return false;
        for (int64_t k = 0; k < g->table_cap; k++) {
            if (g->table[k] == 0)
                continue;
            uint64_t at = g->table[k] & (uint64_t)(cap - 1);
            while (t[at] != 0)
                at = (at + 1) & (uint64_t)(cap - 1);
            t[at] = g->table[k];
        }
        free(g->table);
        g->table = t;
        g->table_cap = cap;
    }
    uint64_t at = key & (uint64_t)(g->table_cap - 1);
    while (g->table[at] != 0 && g->table[at] != key)
        at = (at + 1) & (uint64_t)(g->table_cap - 1);
    *fresh = g->table[at] == 0;
    g->table_n += *fresh;
    g->table[at] = key;
    return true;
}

static bool in_set(const jm_netcut *g, int side, int64_t s)
{
    return s < g->nn && (g->seen[side][s] == g->stamp) == (side == 0);
}

static bool set_keep(jm_netcut *g, int o, int side)
{
    uint64_t key = (uint64_t)o;
    int64_t n = 0;
    bool fresh = false;
    for (int64_t s = 0; s < g->nn; s++)
        if (in_set(g, side, s)) {
            key += node_key(2 * (uint64_t)s + (uint64_t)o);
            n++;
        }
    if (!set_new(g, key, &fresh))
        return false;
    if (!fresh || n == 0)
        return true;
    const int64_t at = g->from[g->n];
    if (!JM_GROW(g->from, g->from_cap, g->n + 2) ||
        !JM_GROW(g->who, g->who_cap, at + n) ||
        !JM_GROW(g->times, g->times_cap, at + n))
        return false;
    n = at;
    for (int64_t s = 0; s < g->nn; s++)
        if (in_set(g, side, s)) {
            g->who[n] = g->row[s];
            g->times[n++] = o == 0 ? g->lam[s] : -g->lam[s];
        }
    g->from[++g->n] = n;
    return true;
}

bool jm_netcut_round(jm_netcut *g, const double *x, int64_t cap, int64_t *work)
{
    const int64_t start = *work, first = g->turn;
    g->n = 0;
    g->table_n = 0;
    if (g->table_cap > 0)
        memset(g->table, 0, (size_t)g->table_cap * sizeof *g->table);
    if (!JM_GROW(g->from, g->from_cap, 2))
        return false;
    g->from[0] = 0;
    for (int64_t q = 0; q < 2 * g->nn && *work - start < cap; q++) {
        const int64_t v = (first + q) % (2 * g->nn), t = v % g->nn;
        const int o = v >= g->nn;
        const double d = g->need[o][t];
        g->turn = (v + 1) % (2 * g->nn);
        if (!isfinite(d) || !(d > CUTSET_NEED))
            continue;
        rooms_fill(g, x, d);
        *work += g->na;
        double got = 0.0;
        int64_t s = -1;
        while (got < d * (1.0 - CUTSET_SHORT) &&
               (s = path_find(g, o, t, work)) >= 0)
            got += path_push(g, o, s, t);
        if (!(got < d * (1.0 - CUTSET_SHORT)))
            continue;
        reach_from_open(g, o, work);
        if (!set_keep(g, o, 0) || !set_keep(g, o, 1))
            return false;
        *work += 2 * g->nn;
    }
    return true;
}

static bool path_keep(jm_netcut *g, int o, int64_t best, double need)
{
    int64_t n = g->pat[g->np];
    double rhs = need;
    for (int64_t q = 0; q <= best; q++) {
        const int64_t t = g->queue[q];
        for (int64_t p = g->at[t]; p < g->at[t + 1]; p++) {
            const int64_t k = g->arc[p];
            if (g->end[1 - o][k] != t || g->out[k] <= best || g->mult[k] == 0.0)
                continue;
            if (!JM_GROW(g->pcol, g->pcol_cap, n + 1) ||
                !JM_GROW(g->pval, g->pval_cap, n + 1))
                return false;
            g->pcol[n] = g->tie[k] >= 0 ? g->tie[k] : g->col[k];
            g->pval[n++] = g->mult[k];
            if (g->tie[k] < 0)
                rhs += g->low[k];
        }
    }
    if (!JM_GROW(g->pat, g->pat_cap, g->np + 2) ||
        !JM_GROW(g->prhs, g->prhs_cap, g->np + 1))
        return false;
    g->prhs[g->np] = rhs;
    g->pat[++g->np] = n;
    return true;
}

static bool path_walk(jm_netcut *g, int o, int64_t l, const double *x,
                      int64_t *work)
{
    double need = 0.0, held = 0.0, nrm = 0.0, gain = 0.0, best_need = 0.0;
    int64_t len = 0, best = -1;
    g->stamp++;
    for (int64_t t = l; t >= 0; len++) {
        bool ok = isfinite(g->need[o][t]);
        for (int64_t p = g->at[t]; p < g->at[t + 1] && ok; p++)
            ok = !g->loose[g->arc[p]];
        if (!ok)
            break;
        *work += g->at[t + 1] - g->at[t];
        need += g->need[o][t];
        g->seen[0][t] = g->stamp;
        g->queue[len] = t;
        int64_t next = -1;
        double most = CUTSET_NEED;
        for (int64_t p = g->at[t]; p < g->at[t + 1]; p++) {
            const int64_t k = g->arc[p];
            const int64_t to = g->end[1 - o][k], by = g->end[o][k];
            if (by == t) {
                if (to < g->nn && g->seen[0][to] == g->stamp) {
                    held -= g->term[k];
                    nrm -= g->mult[k] * g->mult[k];
                    g->out[k] = len;
                }
                continue;
            }
            const double v = fmax(x[g->col[k]] - g->low[k], 0.0);
            int64_t y = 0;
            double u = 0.0, c = 0.0;
            g->term[k] = v;
            g->mult[k] = 1.0;
            g->tie[k] = -1;
            g->out[k] = INT64_MAX;
            if (!(need > 0.0)) {
                g->term[k] = g->mult[k] = 0.0;
            } else if (jm_netcut_vub(g, g->col[k], x, g->low[k], need, &y, &u,
                                     &c)) {
                const double r = fmin(u + c - g->low[k], need);
                if (r * x[y] < v) {
                    g->term[k] = r * x[y];
                    g->mult[k] = r;
                    g->tie[k] = y;
                }
            }
            held += g->term[k];
            nrm += g->mult[k] * g->mult[k];
            if (by < g->nn && g->seen[0][by] != g->stamp && v > most) {
                most = v;
                next = by;
            }
        }
        const double over = need - held;
        if (over > CUTSET_SHORT * (1.0 + fabs(need)) && nrm > 0.0 &&
            over / sqrt(nrm) > gain) {
            gain = over / sqrt(nrm);
            best = len;
            best_need = need;
        }
        t = next;
    }
    return best < 0 || path_keep(g, o, best, best_need);
}

bool jm_netcut_paths(jm_netcut *g, const double *x, int64_t cap, int64_t *work)
{
    const int64_t start = *work;
    g->np = 0;
    if (!JM_GROW(g->pat, g->pat_cap, 2))
        return false;
    g->pat[0] = 0;
    for (int64_t v = 0; v < 2 * g->nn && *work - start < cap; v++) {
        const int64_t t = v % g->nn;
        const int o = v >= g->nn;
        if (isfinite(g->need[o][t]) && g->need[o][t] > CUTSET_NEED &&
            !path_walk(g, o, t, x, work))
            return false;
    }
    return true;
}

int64_t jm_netcut_path_count(const jm_netcut *g)
{
    return g->np;
}

int64_t jm_netcut_path(const jm_netcut *g, int64_t k, const int64_t **col,
                       const double **val, double *rhs)
{
    *col = g->pcol + g->pat[k];
    *val = g->pval + g->pat[k];
    *rhs = g->prhs[k];
    return g->pat[k + 1] - g->pat[k];
}

int64_t jm_netcut_sets(const jm_netcut *g)
{
    return g->n;
}

int64_t jm_netcut_set(const jm_netcut *g, int64_t k, const int64_t **row,
                      const double **times)
{
    *row = g->who + g->from[k];
    *times = g->times + g->from[k];
    return g->from[k + 1] - g->from[k];
}
