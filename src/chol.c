/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"
#include "jaos_sys.h"

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr double CHOL_PIVOT_REL  = 1e-14;
constexpr double CHOL_PIVOT_HUGE = 1e128;
constexpr double TINY            = 1e-300;
constexpr double CHOL_DENSE      = 10.0;
constexpr int64_t CHOL_DENSE_MIN = 16;
#ifndef JAOS_CHOL_BLOCK_VALUE
#define JAOS_CHOL_BLOCK_VALUE 32
#endif
constexpr int64_t CHOL_BLOCK = JAOS_CHOL_BLOCK_VALUE;
#ifndef JAOS_CHOL_BLOCK_WORK_VALUE
#define JAOS_CHOL_BLOCK_WORK_VALUE 1000000
#endif
constexpr int64_t CHOL_BLOCK_WORK = JAOS_CHOL_BLOCK_WORK_VALUE;
constexpr int64_t CHOL_THREADS_MAX = 64;
constexpr int64_t LDLT_BLOCK = 64;
constexpr int64_t LDLT_MIN = 100000;
constexpr double LDLT_RELAX = 0.1;
constexpr int64_t LDLT_STEP = 8;
constexpr int64_t LDLT_SMALL = 128;

typedef struct {
    int64_t *idx;
    int64_t n, cap;
} ilist;

static bool ilist_push(ilist *l, int64_t v)
{
    if (!JM_GROW(l->idx, l->cap, l->n + 1))
        return false;
    l->idx[l->n++] = v;
    return true;
}

enum { MD_VAR, MD_ELT, MD_DEAD };

typedef struct {
    int64_t n, live;
    ilist *var;
    ilist *elt;
    int8_t *state;
    int64_t *deg;
    int64_t *heap, *hat, hn;
    int64_t *mark, *wstamp;
    int64_t *w;
    int64_t *lp;
    int64_t lp_n;
    int64_t *last, nlast;
    int64_t *far;
} md;

static void md_free(md *g)
{
    if (g->var != nullptr)
        for (int64_t i = 0; i < g->n; i++)
            free(g->var[i].idx);
    if (g->elt != nullptr)
        for (int64_t i = 0; i < g->n; i++)
            free(g->elt[i].idx);
    free(g->var);
    free(g->elt);
    free(g->state);
    free(g->deg);
    free(g->heap);
    free(g->hat);
    free(g->mark);
    free(g->wstamp);
    free(g->w);
    free(g->lp);
    free(g->last);
    free(g->far);
    memset(g, 0, sizeof *g);
}

static bool md_before(const md *g, int64_t a, int64_t b)
{
    return g->deg[a] != g->deg[b] ? g->deg[a] < g->deg[b] : a < b;
}

static void heap_swap(md *g, int64_t a, int64_t b)
{
    const int64_t x = g->heap[a], y = g->heap[b];
    g->heap[a] = y;
    g->hat[y] = a;
    g->heap[b] = x;
    g->hat[x] = b;
}

static void heap_up(md *g, int64_t at)
{
    while (at > 0) {
        const int64_t up = (at - 1) / 2;
        if (!md_before(g, g->heap[at], g->heap[up]))
            break;
        heap_swap(g, at, up);
        at = up;
    }
}

static void heap_down(md *g, int64_t at)
{
    for (;;) {
        int64_t best = at;
        const int64_t l = 2 * at + 1, r = l + 1;
        if (l < g->hn && md_before(g, g->heap[l], g->heap[best]))
            best = l;
        if (r < g->hn && md_before(g, g->heap[r], g->heap[best]))
            best = r;
        if (best == at)
            break;
        heap_swap(g, at, best);
        at = best;
    }
}

static void heap_insert(md *g, int64_t i, int64_t d)
{
    g->deg[i] = d;
    g->heap[g->hn] = i;
    g->hat[i] = g->hn++;
    heap_up(g, g->hat[i]);
}

static void heap_set(md *g, int64_t i, int64_t d)
{
    const int64_t old = g->deg[i];
    g->deg[i] = d;
    if (d < old)
        heap_up(g, g->hat[i]);
    else if (d > old)
        heap_down(g, g->hat[i]);
}

static int64_t heap_pop(md *g)
{
    const int64_t top = g->heap[0];
    g->hn--;
    if (g->hn > 0) {
        g->heap[0] = g->heap[g->hn];
        g->hat[g->heap[0]] = 0;
        heap_down(g, 0);
    }
    g->hat[top] = -1;
    return top;
}

static bool md_build(md *g, int64_t n, const int64_t *start,
                     const int64_t *index, int64_t dense)
{
    memset(g, 0, sizeof *g);
    g->n = n;
    g->var    = jm_calloc_array(n, sizeof *g->var);
    g->elt    = jm_calloc_array(n, sizeof *g->elt);
    g->state  = jm_calloc_array(n, sizeof *g->state);
    g->deg    = jm_alloc_array(n, sizeof *g->deg);
    g->heap   = jm_alloc_array(n, sizeof *g->heap);
    g->hat    = jm_alloc_array(n, sizeof *g->hat);
    g->mark   = jm_alloc_array(n, sizeof *g->mark);
    g->wstamp = jm_alloc_array(n, sizeof *g->wstamp);
    g->w      = jm_alloc_array(n, sizeof *g->w);
    g->lp     = jm_alloc_array(n, sizeof *g->lp);
    g->last   = jm_alloc_array(n, sizeof *g->last);
    g->far    = jm_calloc_array(n, sizeof *g->far);
    if (g->var == nullptr || g->elt == nullptr || g->state == nullptr ||
        g->deg == nullptr || g->heap == nullptr || g->hat == nullptr ||
        g->mark == nullptr || g->wstamp == nullptr || g->w == nullptr ||
        g->lp == nullptr || g->last == nullptr || g->far == nullptr)
        return false;

    for (int64_t i = 0; i < n; i++) {
        g->mark[i] = -1;
        g->wstamp[i] = -1;
    }
    for (int64_t j = 0; j < n; j++)
        for (int64_t p = start[j]; p < start[j + 1]; p++) {
            int64_t i = index[p];
            if (i == j)
                continue;
            if (!ilist_push(&g->var[j], i) || !ilist_push(&g->var[i], j))
                return false;
        }
    for (int64_t i = 0; i < n; i++) {
        ilist *l = &g->var[i];
        int64_t m = 0;
        for (int64_t k = 0; k < l->n; k++) {
            int64_t v = l->idx[k];
            if (g->mark[v] != i) {
                g->mark[v] = i;
                l->idx[m++] = v;
            }
        }
        l->n = m;
    }
    for (int64_t i = 0; i < n; i++)
        g->mark[i] = -1;
    for (int64_t i = 0; i < n; i++)
        if (g->var[i].n > dense) {
            g->state[i] = MD_DEAD;
            g->last[g->nlast++] = i;
        }
    for (int64_t i = 0; g->nlast > 0 && i < n; i++) {
        ilist *l = &g->var[i];
        int64_t m = 0;
        for (int64_t k = 0; g->state[i] != MD_DEAD && k < l->n; k++)
            if (g->state[l->idx[k]] != MD_DEAD)
                l->idx[m++] = l->idx[k];
            else
                g->far[i]++;
        l->n = m;
    }
    g->live = n - g->nlast;
    for (int64_t i = 0; i < n; i++)
        if (g->state[i] != MD_DEAD)
            heap_insert(g, i, g->var[i].n + g->far[i]);
    return true;
}

static bool md_order(md *g, int64_t *perm, jm_work *w)
{
    int64_t n = g->live;
    int64_t touched = 0;

    for (int64_t k = 0; k < n; k++) {
        int64_t p = heap_pop(g);
        perm[k] = p;

        g->lp_n = 0;
        g->mark[p] = k;
        ilist *ap = &g->var[p];
        for (int64_t q = 0; q < ap->n; q++) {
            int64_t v = ap->idx[q];
            touched++;
            if (g->state[v] != MD_VAR || g->mark[v] == k)
                continue;
            g->mark[v] = k;
            g->lp[g->lp_n++] = v;
        }
        ilist *ep = &g->elt[p];
        for (int64_t q = 0; q < ep->n; q++) {
            int64_t e = ep->idx[q];
            touched++;
            if (g->state[e] != MD_ELT)
                continue;
            ilist *le = &g->var[e];
            for (int64_t r = 0; r < le->n; r++) {
                int64_t v = le->idx[r];
                touched++;
                if (g->state[v] != MD_VAR || g->mark[v] == k)
                    continue;
                g->mark[v] = k;
                g->lp[g->lp_n++] = v;
            }
            g->far[p] += g->far[e];
            g->state[e] = MD_DEAD;
            free(le->idx);
            le->idx = nullptr;
            le->n = le->cap = 0;
        }
        free(ep->idx);
        ep->idx = nullptr;
        ep->n = ep->cap = 0;

        if (!JM_GROW(ap->idx, ap->cap, g->lp_n))
            return false;
        if (g->lp_n > 0)
            memcpy(ap->idx, g->lp, sizeof(int64_t) * (size_t)g->lp_n);
        ap->n = g->lp_n;
        g->state[p] = MD_ELT;
        if (g->far[p] > g->nlast)
            g->far[p] = g->nlast;

        for (int64_t q = 0; q < g->lp_n; q++) {
            int64_t i = g->lp[q];
            ilist *ei = &g->elt[i];
            for (int64_t r = 0; r < ei->n; r++) {
                int64_t e = ei->idx[r];
                touched++;
                if (g->state[e] != MD_ELT)
                    continue;
                if (g->wstamp[e] != k) {
                    g->wstamp[e] = k;
                    g->w[e] = g->var[e].n;
                }
                g->w[e]--;
            }
        }

        for (int64_t q = 0; q < g->lp_n; q++) {
            int64_t i = g->lp[q];
            ilist *ei = &g->elt[i];
            int64_t m = 0;
            int64_t ext = 0, far = g->far[i] + g->far[p];
            for (int64_t r = 0; r < ei->n; r++) {
                int64_t e = ei->idx[r];
                touched++;
                if (g->state[e] != MD_ELT)
                    continue;
                if (g->w[e] == 0) {
                    g->far[p] = g->far[p] + g->far[e] < g->nlast
                                    ? g->far[p] + g->far[e] : g->nlast;
                    g->state[e] = MD_DEAD;
                    free(g->var[e].idx);
                    g->var[e].idx = nullptr;
                    g->var[e].n = g->var[e].cap = 0;
                    continue;
                }
                ext += g->w[e];
                far += g->far[e];
                ei->idx[m++] = e;
            }
            ei->n = m;
            if (!ilist_push(ei, p))
                return false;

            ilist *ai = &g->var[i];
            m = 0;
            for (int64_t r = 0; r < ai->n; r++) {
                int64_t v = ai->idx[r];
                touched++;
                if (g->state[v] != MD_VAR || g->mark[v] == k)
                    continue;
                ai->idx[m++] = v;
            }
            ai->n = m;

            if (far > g->nlast)
                far = g->nlast;
            int64_t d = ai->n + (g->lp_n - 1) + ext + far;
            int64_t bound = g->deg[i] + (g->lp_n - 1) + g->far[p];
            if (d > bound)
                d = bound;
            if (d > n - k - 1 + far)
                d = n - k - 1 + far;
            if (d < 0)
                d = 0;
            heap_set(g, i, d);
        }
    }
    for (int64_t t = 0; t < g->nlast; t++)
        perm[n + t] = g->last[t];
    jm_work_add(w, touched * JM_WORK_NONZERO);
    return true;
}

constexpr int64_t CHOL_ND_LEAF = 200;
constexpr int64_t CHOL_ND_MIN = 1000;
constexpr double CHOL_ND_TRY = 100.0;

typedef struct {
    int64_t off, cnt, pos;
} nd_part;

static bool nd_leaf(const int64_t *xadj, const int64_t *adj, const int64_t *in,
                    int64_t stamp, const int64_t *seg, int64_t cnt,
                    int64_t *loc, int64_t *perm, int64_t *touched, jm_work *w)
{
    int64_t nnz = 0;
    for (int64_t t = 0; t < cnt; t++) {
        const int64_t v = seg[t];
        loc[v] = t;
        nnz += xadj[v + 1] - xadj[v];
    }
    int64_t *ls = jm_alloc_array(cnt + 1, sizeof *ls);
    int64_t *li = jm_alloc_array(nnz > 0 ? nnz : 1, sizeof *li);
    int64_t *lp = jm_alloc_array(cnt, sizeof *lp);
    bool ok = ls != nullptr && li != nullptr && lp != nullptr;
    if (ok) {
        int64_t q = 0;
        for (int64_t t = 0; t < cnt; t++) {
            const int64_t v = seg[t];
            ls[t] = q;
            for (int64_t p = xadj[v]; p < xadj[v + 1]; p++)
                if (in[adj[p]] == stamp)
                    li[q++] = loc[adj[p]];
        }
        ls[cnt] = q;
        *touched += nnz;
        md g;
        ok = md_build(&g, cnt, ls, li, cnt) && md_order(&g, lp, w);
        md_free(&g);
        for (int64_t t = 0; ok && t < cnt; t++)
            perm[t] = seg[lp[t]];
    }
    free(ls);
    free(li);
    free(lp);
    return ok;
}

static int64_t nd_bfs(const int64_t *xadj, const int64_t *adj, const int64_t *in,
                      int64_t stamp, int64_t root, int64_t *level,
                      int64_t *queue, int64_t *touched)
{
    int64_t qh = 0, qt = 0;
    queue[qt++] = root;
    level[root] = 0;
    while (qh < qt) {
        const int64_t v = queue[qh++];
        for (int64_t p = xadj[v]; p < xadj[v + 1]; p++) {
            const int64_t u = adj[p];
            if (in[u] != stamp || level[u] >= 0)
                continue;
            level[u] = level[v] + 1;
            queue[qt++] = u;
        }
        *touched += xadj[v + 1] - xadj[v];
    }
    return qt;
}

static bool nd_order(int64_t n, const int64_t *start, const int64_t *index,
                     int64_t dense, int64_t *perm, jm_work *w)
{
    int64_t *deg = jm_calloc_array(n + 1, sizeof *deg);
    int64_t *xadj = jm_alloc_array(n + 1, sizeof *xadj);
    int64_t *mark = jm_alloc_array(n > 0 ? n : 1, sizeof *mark);
    int64_t *in = jm_alloc_array(n > 0 ? n : 1, sizeof *in);
    int64_t *level = jm_alloc_array(n > 0 ? n : 1, sizeof *level);
    int64_t *queue = jm_alloc_array(n > 0 ? n : 1, sizeof *queue);
    int64_t *seg = jm_alloc_array(n > 0 ? n : 1, sizeof *seg);
    int64_t *tmp = jm_alloc_array(n > 0 ? n : 1, sizeof *tmp);
    nd_part *stack = jm_alloc_array(n > 0 ? 2 * n : 1, sizeof *stack);
    int64_t *adj = nullptr;
    bool ok = false;
    int64_t touched = 0;
    if (deg == nullptr || xadj == nullptr || mark == nullptr || in == nullptr ||
        level == nullptr || queue == nullptr || seg == nullptr ||
        tmp == nullptr || stack == nullptr)
        goto out;
    for (int64_t j = 0; j < n; j++)
        for (int64_t p = start[j]; p < start[j + 1]; p++)
            if (index[p] != j) {
                deg[j]++;
                deg[index[p]]++;
            }
    xadj[0] = 0;
    for (int64_t v = 0; v < n; v++)
        xadj[v + 1] = xadj[v] + deg[v];
    adj = jm_alloc_array(xadj[n] > 0 ? xadj[n] : 1, sizeof *adj);
    if (adj == nullptr)
        goto out;
    for (int64_t v = 0; v < n; v++)
        deg[v] = xadj[v];
    for (int64_t j = 0; j < n; j++)
        for (int64_t p = start[j]; p < start[j + 1]; p++) {
            const int64_t i = index[p];
            if (i == j)
                continue;
            adj[deg[j]++] = i;
            adj[deg[i]++] = j;
        }
    for (int64_t v = 0; v < n; v++)
        mark[v] = -1;
    {
        int64_t q = 0;
        for (int64_t v = 0; v < n; v++) {
            const int64_t b = xadj[v], e = deg[v];
            xadj[v] = q;
            for (int64_t p = b; p < e; p++) {
                const int64_t u = adj[p];
                if (mark[u] == v)
                    continue;
                mark[u] = v;
                adj[q++] = u;
            }
        }
        xadj[n] = q;
    }
    touched += 2 * start[n] + xadj[n];
    int64_t live = 0;
    for (int64_t v = 0; v < n; v++) {
        in[v] = 0;
        level[v] = -1;
        if (xadj[v + 1] - xadj[v] > dense)
            in[v] = -1;
        else
            seg[live++] = v;
    }
    {
        int64_t at = live;
        for (int64_t v = 0; v < n; v++)
            if (in[v] == -1)
                perm[at++] = v;
    }
    int64_t sp = 0, stamp = 0;
    stack[sp++] = (nd_part){0, live, 0};
    while (sp > 0) {
        const nd_part pt = stack[--sp];
        int64_t *const s = seg + pt.off;
        const int64_t cnt = pt.cnt;
        if (cnt == 0)
            continue;
        stamp++;
        for (int64_t t = 0; t < cnt; t++)
            in[s[t]] = stamp;
        if (cnt <= CHOL_ND_LEAF) {
            if (!nd_leaf(xadj, adj, in, stamp, s, cnt, mark, perm + pt.pos,
                         &touched, w))
                goto out;
            continue;
        }
        int64_t root = s[0];
        int64_t reach = 0, height = -1;
        for (int it = 0; it < 8; it++) {
            for (int64_t t = 0; t < cnt; t++)
                level[s[t]] = -1;
            reach = nd_bfs(xadj, adj, in, stamp, root, level, queue, &touched);
            const int64_t h = level[queue[reach - 1]];
            if (h <= height)
                break;
            height = h;
            int64_t best = -1;
            for (int64_t q = reach - 1; q >= 0 && level[queue[q]] == h; q--) {
                const int64_t u = queue[q];
                const int64_t du = xadj[u + 1] - xadj[u];
                if (best < 0 || du < xadj[best + 1] - xadj[best] ||
                    (du == xadj[best + 1] - xadj[best] && u < best))
                    best = u;
            }
            root = best;
        }
        for (int64_t t = 0; t < cnt; t++)
            level[s[t]] = -1;
        reach = nd_bfs(xadj, adj, in, stamp, root, level, queue, &touched);
        if (reach < cnt) {
            int64_t a = 0, b = 0;
            for (int64_t t = 0; t < cnt; t++)
                if (level[s[t]] >= 0)
                    s[a++] = s[t];
                else
                    tmp[b++] = s[t];
            memcpy(s + a, tmp, (size_t)b * sizeof *s);
            stack[sp++] = (nd_part){pt.off + a, b, pt.pos + a};
            stack[sp++] = (nd_part){pt.off, a, pt.pos};
            continue;
        }
        height = level[queue[reach - 1]];
        if (height < 2) {
            if (!nd_leaf(xadj, adj, in, stamp, s, cnt, mark, perm + pt.pos,
                         &touched, w))
                goto out;
            continue;
        }
        int64_t j = 0;
        for (int64_t q = 0; q < reach; q++) {
            if (2 * (q + 1) >= cnt) {
                j = level[queue[q]];
                break;
            }
        }
        if (j < 1)
            j = 1;
        if (j > height - 1)
            j = height - 1;
        int64_t na = 0, nb = 0;
        for (int64_t t = 0; t < cnt; t++) {
            const int64_t v = s[t];
            const int64_t lv = level[v];
            int64_t side;
            if (lv < j) {
                side = 0;
            } else if (lv > j) {
                side = 1;
            } else {
                side = 0;
                for (int64_t p = xadj[v]; p < xadj[v + 1]; p++)
                    if (in[adj[p]] == stamp && level[adj[p]] == j + 1) {
                        side = 2;
                        break;
                    }
            }
            mark[v] = side;
            na += side == 0;
            nb += side == 1;
        }
        touched += cnt;
        {
            int64_t a = 0, b = na, c = na + nb;
            for (int64_t t = 0; t < cnt; t++) {
                const int64_t v = s[t];
                if (mark[v] == 0)
                    tmp[a++] = v;
                else if (mark[v] == 1)
                    tmp[b++] = v;
                else
                    tmp[c++] = v;
            }
            memcpy(s, tmp, (size_t)cnt * sizeof *s);
        }
        for (int64_t t = na + nb; t < cnt; t++)
            perm[pt.pos + t] = s[t];
        stack[sp++] = (nd_part){pt.off + na, nb, pt.pos + na};
        stack[sp++] = (nd_part){pt.off, na, pt.pos};
    }
    ok = true;
out:
    jm_work_add(w, touched * JM_WORK_NONZERO);
    free(deg); free(xadj); free(mark); free(in); free(level); free(queue);
    free(seg); free(tmp); free(stack); free(adj);
    return ok;
}

void jm_chol_init(jm_chol *c) { memset(c, 0, sizeof *c); }

void jm_chol_free(jm_chol *c)
{
    free(c->perm);
    free(c->inv);
    free(c->parent);
    free(c->a_start);
    free(c->a_index);
    free(c->a_src);
    free(c->l_start);
    free(c->l_index);
    free(c->l_value);
    free(c->d);
    free(c->fill);
    free(c->sup);
    free(c->sup_of);
    free(c->a_to);
    free(c->sup_head);
    free(c->sup_next);
    free(c->sup_pos);
    free(c->run);
    free(c->panel);
    free(c->x);
    free(c->s);
    free(c->path);
    free(c->mark);
    free(c->row_work);
    memset(c, 0, sizeof *c);
}

static int64_t ereach(const jm_chol *c, int64_t k)
{
    int64_t n = c->n;
    int64_t top = n;
    c->mark[k] = k;
    for (int64_t p = c->a_start[k]; p < c->a_start[k + 1]; p++) {
        int64_t i = c->a_index[p];
        int64_t len = 0;
        for (; c->mark[i] != k; i = c->parent[i]) {
            c->path[len++] = i;
            c->mark[i] = k;
        }
        while (len > 0)
            c->s[--top] = c->path[--len];
    }
    return top;
}

int64_t jm_chol_dense_limit(int64_t n)
{
    const double limit = CHOL_DENSE * sqrt((double)n);
    return limit > (double)CHOL_DENSE_MIN ? (int64_t)limit : CHOL_DENSE_MIN;
}

static bool chol_analyse(jm_chol *c, const int64_t *start,
                         const int64_t *index, double cap, double *ops,
                         jm_work *w);

jaos_status jm_chol_symbolic(jm_chol *c, int64_t n, const int64_t *start,
                             const int64_t *index, jm_work *w)
{
    return jm_chol_symbolic_dense(c, n, start, index, n, w);
}

jaos_status jm_chol_symbolic_dense(jm_chol *c, int64_t n,
                                   const int64_t *start, const int64_t *index,
                                   int64_t dense, jm_work *w)
{
    if (n < 0 || (n > 0 && (start == nullptr || index == nullptr)))
        return JAOS_ERR_INVALID_INPUT;
    for (int64_t j = 0; j < n; j++) {
        if (start[j] > start[j + 1])
            return JAOS_ERR_INVALID_INPUT;
        for (int64_t p = start[j]; p < start[j + 1]; p++)
            if (index[p] < 0 || index[p] >= n)
                return JAOS_ERR_INVALID_INPUT;
    }

    jm_chol_free(c);
    c->n = n;
    c->perm   = jm_alloc_array(n, sizeof *c->perm);
    c->inv    = jm_alloc_array(n, sizeof *c->inv);
    c->parent = jm_alloc_array(n, sizeof *c->parent);
    c->l_start = jm_alloc_array(n + 1, sizeof *c->l_start);
    c->a_start = jm_alloc_array(n + 1, sizeof *c->a_start);
    c->fill = jm_alloc_array(n, sizeof *c->fill);
    c->x    = jm_alloc_array(n, sizeof *c->x);
    c->s    = jm_alloc_array(n, sizeof *c->s);
    c->path = jm_alloc_array(n, sizeof *c->path);
    c->mark = jm_alloc_array(n, sizeof *c->mark);
    c->row_work = jm_alloc_array(n, sizeof *c->row_work);
    if (c->perm == nullptr || c->inv == nullptr || c->parent == nullptr ||
        c->l_start == nullptr || c->a_start == nullptr || c->fill == nullptr ||
        c->x == nullptr || c->s == nullptr || c->path == nullptr ||
        c->mark == nullptr || c->row_work == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;

    const int64_t nnz = start[n];
    c->a_index = jm_alloc_array(nnz > 0 ? nnz : 1, sizeof *c->a_index);
    c->a_src   = jm_alloc_array(nnz > 0 ? nnz : 1, sizeof *c->a_src);
    if (c->a_index == nullptr || c->a_src == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;

    md g;
    bool ok = md_build(&g, n, start, index, dense) && md_order(&g, c->perm, w);
    md_free(&g);
    if (!ok)
        return JAOS_ERR_OUT_OF_MEMORY;
    const double trigger = CHOL_ND_TRY * (double)(nnz > 0 ? nnz : 1);
    double ops_md = 0.0, ops_nd = INFINITY;
    bool md_kept = true;
    if (n < CHOL_ND_MIN) {
        chol_analyse(c, start, index, INFINITY, &ops_md, w);
    } else if (!chol_analyse(c, start, index, trigger, &ops_md, w)) {
        const size_t sz = (size_t)n * sizeof *c->perm;
        int64_t *pmd = jm_alloc_array(n, sizeof *pmd);
        int64_t *pnd = jm_alloc_array(n, sizeof *pnd);
        if (pmd == nullptr || pnd == nullptr ||
            !nd_order(n, start, index, dense, pnd, w)) {
            free(pmd);
            free(pnd);
            return JAOS_ERR_OUT_OF_MEMORY;
        }
        memcpy(pmd, c->perm, sz);
        bool in_place = false;
        for (double cap = 2.0 * trigger;; cap *= 4.0) {
            memcpy(c->perm, pmd, sz);
            if (chol_analyse(c, start, index, cap, &ops_md, w)) {
                memcpy(c->perm, pnd, sz);
                const bool nd_done =
                    chol_analyse(c, start, index, ops_md, &ops_nd, w);
                md_kept = !nd_done || !(ops_nd < ops_md);
                in_place = !md_kept;
                break;
            }
            memcpy(c->perm, pnd, sz);
            if (chol_analyse(c, start, index, cap, &ops_nd, w)) {
                memcpy(c->perm, pmd, sz);
                md_kept = chol_analyse(c, start, index, ops_nd, &ops_md, w);
                in_place = md_kept;
                break;
            }
        }
        if (!in_place) {
            memcpy(c->perm, md_kept ? pmd : pnd, sz);
            chol_analyse(c, start, index, INFINITY,
                         md_kept ? &ops_md : &ops_nd, w);
        }
        free(pmd);
        free(pnd);
    }
    c->l_start[0] = 0;
    for (int64_t k = 0; k < n; k++)
        c->l_start[k + 1] = c->l_start[k] + c->fill[k];
    c->nnz = c->l_start[n];
    c->l_index = jm_alloc_array(c->nnz, sizeof *c->l_index);
    c->l_value = jm_alloc_array(c->nnz, sizeof *c->l_value);
    c->d       = jm_alloc_array(n, sizeof *c->d);
    if (c->l_index == nullptr || c->l_value == nullptr || c->d == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t k = 0; k < n; k++)
        c->l_index[c->l_start[k]] = k;
    c->symbolic = true;
    return JAOS_OK;
}

static bool chol_analyse(jm_chol *c, const int64_t *start,
                         const int64_t *index, double cap, double *ops,
                         jm_work *w)
{
    const int64_t n = c->n;
    for (int64_t k = 0; k < n; k++)
        c->inv[c->perm[k]] = k;
    for (int64_t k = 0; k <= n; k++)
        c->a_start[k] = 0;
    for (int64_t j = 0; j < n; j++)
        for (int64_t p = start[j]; p < start[j + 1]; p++)
            if (c->inv[index[p]] <= c->inv[j])
                c->a_start[c->inv[j] + 1]++;
    for (int64_t k = 0; k < n; k++)
        c->a_start[k + 1] += c->a_start[k];
    for (int64_t k = 0; k < n; k++)
        c->fill[k] = c->a_start[k];
    for (int64_t j = 0; j < n; j++)
        for (int64_t p = start[j]; p < start[j + 1]; p++) {
            int64_t pi = c->inv[index[p]], pj = c->inv[j];
            if (pi > pj)
                continue;
            c->a_index[c->fill[pj]] = pi;
            c->a_src[c->fill[pj]] = p;
            c->fill[pj]++;
        }

    for (int64_t k = 0; k < n; k++) {
        c->parent[k] = -1;
        c->mark[k] = -1;
    }
    for (int64_t k = 0; k < n; k++)
        for (int64_t p = c->a_start[k]; p < c->a_start[k + 1]; p++) {
            int64_t i = c->a_index[p];
            while (i != -1 && i < k) {
                int64_t up = c->mark[i];
                c->mark[i] = k;
                if (up == -1)
                    c->parent[i] = k;
                i = up;
            }
        }

    for (int64_t k = 0; k < n; k++) {
        c->fill[k] = 1;
        c->mark[k] = -1;
    }
    int64_t reach = 0;
    double total = 0.0;
    bool done = true;
    for (int64_t k = 0; k < n; k++) {
        int64_t top = ereach(c, k);
        reach += n - top;
        int64_t row = 0;
        for (int64_t q = top; q < n; q++)
            row += c->fill[c->s[q]]++ - 1;
        c->row_work[k] = row;
        total += (double)row;
        if (total > cap) {
            done = false;
            break;
        }
    }
    jm_work_add(w, (reach + c->a_start[n]) * JM_WORK_NONZERO);
    *ops = done ? total : INFINITY;
    return done;
}

static void chol_pivot(jm_chol *c, int64_t k, double diag, double d)
{
    double low = fabs(diag) * CHOL_PIVOT_REL;
    if (low < TINY)
        low = TINY;
    if (!(d > low)) {
        d = CHOL_PIVOT_HUGE;
        c->replaced++;
    }
    c->l_value[c->l_start[k]] = sqrt(d);
}

static void chol_row(jm_chol *c, const double *value, int64_t k,
                     int64_t *gathered, int64_t *eliminated)
{
    const int64_t n = c->n;
    const int64_t top = ereach(c, k);
    double diag = 0.0;
    for (int64_t p = c->a_start[k]; p < c->a_start[k + 1]; p++) {
        const int64_t i = c->a_index[p];
        const double v = value[c->a_src[p]];
        if (i == k)
            diag += v;
        else
            c->x[i] += v;
    }
    *gathered += c->a_start[k + 1] - c->a_start[k] + n - top;
    double d = diag;
    for (int64_t q = top; q < n; q++) {
        const int64_t i = c->s[q];
        const double lki = c->x[i] / c->l_value[c->l_start[i]];
        c->x[i] = 0.0;
        const int64_t p0 = c->l_start[i] + 1, p1 = c->fill[i];
        for (int64_t p = p0; p < p1; p++)
            c->x[c->l_index[p]] -= c->l_value[p] * lki;
        *eliminated += p1 - p0;
        d -= lki * lki;
        c->l_index[p1] = k;
        c->l_value[p1] = lki;
        c->fill[i] = p1 + 1;
    }
    chol_pivot(c, k, diag, d);
}

typedef struct {
    int64_t k0, k1;
    int64_t off[CHOL_BLOCK], len[CHOL_BLOCK], who[CHOL_BLOCK];
    double diag[CHOL_BLOCK];
    double xb[CHOL_BLOCK * CHOL_BLOCK];
} chol_block;

typedef struct {
    jm_chol *c;
    const double *value;
    chol_block *b;
    int64_t id, lanes;
    int64_t *mark, *s, *path;
    double *x;
    int64_t *rs, *rp;
    double *rl;
    int64_t cap_s, cap_p, cap_l, used;
    int64_t gathered, eliminated;
    bool failed;
} chol_lane;

static bool chol_front(chol_lane *t, int64_t k)
{
    jm_chol *c = t->c;
    chol_block *b = t->b;
    const int64_t n = c->n, k0 = b->k0, at = k - k0;
    int64_t top = n;
    t->mark[k] = k;
    for (int64_t p = c->a_start[k]; p < c->a_start[k + 1]; p++) {
        int64_t i = c->a_index[p];
        int64_t len = 0;
        for (; t->mark[i] != k; i = c->parent[i]) {
            t->path[len++] = i;
            t->mark[i] = k;
        }
        while (len > 0)
            t->s[--top] = t->path[--len];
    }
    const int64_t r = n - top;
    if (!JM_GROW(t->rs, t->cap_s, t->used + r) ||
        !JM_GROW(t->rp, t->cap_p, t->used + r) ||
        !JM_GROW(t->rl, t->cap_l, t->used + r))
        return false;
    int64_t *rs = t->rs + t->used, *rp = t->rp + t->used;
    double *rl = t->rl + t->used;
    double diag = 0.0;
    for (int64_t p = c->a_start[k]; p < c->a_start[k + 1]; p++) {
        const int64_t i = c->a_index[p];
        const double v = t->value[c->a_src[p]];
        if (i == k)
            diag += v;
        else
            t->x[i] += v;
    }
    t->gathered += c->a_start[k + 1] - c->a_start[k] + r;
    for (int64_t q = 0; q < r; q++) {
        const int64_t i = t->s[top + q];
        rs[q] = i;
        rp[q] = 0;
        rl[q] = 0.0;
        if (i >= k0)
            continue;
        const double lki = t->x[i] / c->l_value[c->l_start[i]];
        t->x[i] = 0.0;
        const int64_t p0 = c->l_start[i] + 1, p1 = c->fill[i];
        for (int64_t p = p0; p < p1; p++)
            t->x[c->l_index[p]] -= c->l_value[p] * lki;
        t->eliminated += p1 - p0;
        rl[q] = lki;
        rp[q] = p1;
    }
    for (int64_t j = k0; j < k; j++) {
        b->xb[at * CHOL_BLOCK + (j - k0)] = t->x[j];
        t->x[j] = 0.0;
    }
    b->off[at] = t->used;
    b->len[at] = r;
    b->who[at] = t->id;
    b->diag[at] = diag;
    t->used += r;
    return true;
}

static void chol_lane_run(void *arg)
{
    chol_lane *t = arg;
    for (int64_t k = t->b->k0 + t->id; k < t->b->k1 && !t->failed;
         k += t->lanes)
        t->failed = !chol_front(t, k);
}

static void chol_back(jm_chol *c, const chol_block *b, const chol_lane *lane,
                      int64_t k, int64_t *eliminated)
{
    const int64_t k0 = b->k0, at = k - k0;
    const chol_lane *t = &lane[b->who[at]];
    const int64_t *rs = t->rs + b->off[at], *rp = t->rp + b->off[at];
    const double *rl = t->rl + b->off[at];
    for (int64_t j = k0; j < k; j++)
        c->x[j] = b->xb[at * CHOL_BLOCK + (j - k0)];
    double d = b->diag[at];
    for (int64_t q = 0; q < b->len[at]; q++) {
        const int64_t i = rs[q];
        const int64_t p1 = c->fill[i];
        double lki;
        int64_t p0;
        if (i < k0) {
            lki = rl[q];
            p0 = rp[q];
        } else {
            lki = c->x[i] / c->l_value[c->l_start[i]];
            c->x[i] = 0.0;
            p0 = c->l_start[i] + 1;
        }
        for (int64_t p = p0; p < p1; p++)
            c->x[c->l_index[p]] -= c->l_value[p] * lki;
        *eliminated += p1 - p0;
        d -= lki * lki;
        c->l_index[p1] = k;
        c->l_value[p1] = lki;
        c->fill[i] = p1 + 1;
    }
    chol_pivot(c, k, b->diag[at], d);
}

jaos_status jm_chol_numeric(jm_chol *c, const double *value, jm_work *w)
{
    if (!c->symbolic || (c->n > 0 && value == nullptr))
        return JAOS_ERR_INVALID_INPUT;
    const int64_t n = c->n;
    int64_t gathered = 0, eliminated = 0;

    jm_work_add(w, JM_WORK_FACTOR);
    c->replaced = 0;
    for (int64_t k = 0; k < n; k++) {
        c->fill[k] = c->l_start[k] + 1;
        c->mark[k] = -1;
        c->x[k] = 0.0;
    }

    const int64_t lanes = c->threads > CHOL_THREADS_MAX ? CHOL_THREADS_MAX
                          : c->threads > 1 ? c->threads : 1;
    chol_lane lane[CHOL_THREADS_MAX] = {};
    chol_block *b = nullptr;
    int64_t *lmark = nullptr, *lsp = nullptr;
    double *lx = nullptr;
    jaos_status st = JAOS_OK;
    if (lanes > 1) {
        b = jm_calloc_array(1, sizeof *b);
        lmark = jm_alloc_array(lanes * n, sizeof *lmark);
        lsp = jm_alloc_array(2 * lanes * n, sizeof *lsp);
        lx = jm_calloc_array(lanes * n, sizeof *lx);
        if (b == nullptr || lmark == nullptr || lsp == nullptr ||
            lx == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto out;
        }
        for (int64_t i = 0; i < lanes * n; i++)
            lmark[i] = -1;
        for (int64_t t = 0; t < lanes; t++)
            lane[t] = (chol_lane){ .c = c, .value = value, .b = b, .id = t,
                                   .lanes = lanes, .mark = lmark + t * n,
                                   .s = lsp + 2 * t * n,
                                   .path = lsp + (2 * t + 1) * n,
                                   .x = lx + t * n };
    }
    for (int64_t k0 = 0; k0 < n;) {
        const int64_t k1 = n - k0 > CHOL_BLOCK ? k0 + CHOL_BLOCK : n;
        int64_t work = 0;
        for (int64_t k = k0; lanes > 1 && k < k1; k++)
            work += c->row_work[k];
        if (lanes == 1 || work < CHOL_BLOCK_WORK) {
            for (int64_t k = k0; k < k1; k++)
                chol_row(c, value, k, &gathered, &eliminated);
            k0 = k1;
            continue;
        }
        b->k0 = k0;
        b->k1 = k1;
        for (int64_t t = 0; t < lanes; t++)
            lane[t].used = 0;
        jm_thread th[CHOL_THREADS_MAX];
        bool started[CHOL_THREADS_MAX] = {};
        for (int64_t t = 1; t < lanes; t++)
            started[t] = jm_thread_start(&th[t], chol_lane_run, &lane[t]);
        chol_lane_run(&lane[0]);
        for (int64_t t = 1; t < lanes; t++) {
            if (started[t])
                jm_thread_join(&th[t]);
            else
                chol_lane_run(&lane[t]);
        }
        for (int64_t t = 0; t < lanes; t++)
            if (lane[t].failed) {
                st = JAOS_ERR_OUT_OF_MEMORY;
                goto out;
            }
        for (int64_t k = k0; k < k1; k++)
            chol_back(c, b, lane, k, &eliminated);
        k0 = k1;
    }
    for (int64_t t = 0; t < lanes; t++) {
        gathered += lane[t].gathered;
        eliminated += lane[t].eliminated;
    }
out:
    for (int64_t t = 0; t < lanes; t++) {
        free(lane[t].rs);
        free(lane[t].rp);
        free(lane[t].rl);
    }
    free(b);
    free(lmark);
    free(lsp);
    free(lx);
    if (st != JAOS_OK)
        return st;
    for (int64_t k = 0; k < n; k++)
        assert(c->fill[k] == c->l_start[k + 1]);
    jm_work_add(w, gathered * JM_WORK_NONZERO + eliminated * JM_WORK_ELIMINATED);
    return JAOS_OK;
}

static bool ldlt_postorder(jm_chol *c)
{
    const int64_t n = c->n;
    int64_t *const head = c->path, *const next = c->s, *const post = c->mark;
    int64_t *was = jm_alloc_array(n, sizeof *was);
    int64_t *stack = jm_alloc_array(n, sizeof *stack);
    if (was == nullptr || stack == nullptr) {
        free(was);
        free(stack);
        return false;
    }
    for (int64_t j = 0; j < n; j++)
        head[j] = -1;
    for (int64_t j = 0; j < n; j++) {
        const int64_t up = c->parent[j];
        if (up < 0)
            continue;
        const int64_t first = head[up];
        if (first >= 0 && c->fill[j] < c->fill[first]) {
            next[j] = next[first];
            next[first] = j;
        } else {
            next[j] = first;
            head[up] = j;
        }
    }
    int64_t m = 0;
    for (int64_t root = 0; root < n; root++) {
        if (c->parent[root] >= 0)
            continue;
        const int64_t from = m;
        int64_t depth = 0;
        stack[depth++] = root;
        while (depth > 0) {
            const int64_t v = stack[--depth];
            post[m++] = v;
            if (head[v] < 0)
                continue;
            for (int64_t j = next[head[v]]; j >= 0; j = next[j])
                stack[depth++] = j;
            stack[depth++] = head[v];
        }
        for (int64_t a = from, b = m - 1; a < b; a++, b--) {
            const int64_t t = post[a];
            post[a] = post[b];
            post[b] = t;
        }
    }
    memcpy(was, c->perm, (size_t)n * sizeof *was);
    for (int64_t k = 0; k < n; k++)
        c->perm[k] = was[post[k]];
    free(was);
    free(stack);
    return true;
}

static void ldlt_rows(jm_chol *c)
{
    const int64_t n = c->n;
    for (int64_t k = 0; k < n; k++) {
        c->fill[k] = c->l_start[k] + 1;
        c->mark[k] = -1;
        c->l_index[c->l_start[k]] = k;
    }
    for (int64_t k = 0; k < n; k++)
        for (int64_t q = ereach(c, k); q < n; q++)
            c->l_index[c->fill[c->s[q]]++] = k;
}

static void ldlt_groups(jm_chol *c)
{
    const int64_t n = c->n;
    ldlt_rows(c);
    int64_t *const in = c->mark, *const below = c->sup_pos;
    for (int64_t k = 0; k < n; k++)
        in[k] = -1;

    int64_t g = -1, width = 0, rows = 0, low = n;
    double held = 0.0;
    for (int64_t a = 0; a < n;) {
        int64_t b = a + 1;
        const int64_t len = c->l_start[a + 1] - c->l_start[a];
        while (b < n && b - a < LDLT_BLOCK && c->parent[b - 1] == b &&
               c->l_start[b + 1] - c->l_start[b] == len - (b - a))
            b++;
        const int64_t w = b - a, own = len - w;
        const int64_t *const row = c->l_index + c->l_start[a] + w;
        const double mine = (double)(w * (w + 1) / 2 + w * own);
        const int64_t first = own > 0 ? row[0] : n;
        bool join = g >= 0 && width + w <= LDLT_BLOCK && low < n &&
                    (low < b || low == first);
        int64_t both = own;
        if (join) {
            if (low >= b) {
                both = rows;
                for (int64_t r = 0; r < own; r++)
                    both += in[row[r]] != g;
            }
            const double wide = (double)(width + w);
            const double all = wide * (wide + 1.0) / 2.0 + wide * (double)both;
            join = all - (held + mine) <= LDLT_RELAX * (held + mine);
        }
        if (!join) {
            c->sup[++g] = a;
            width = 0;
            held = 0.0;
            both = own;
        }
        for (int64_t r = 0; r < own; r++)
            in[row[r]] = g;
        width += w;
        held += mine;
        rows = both;
        low = first;
        below[g] = both;
        for (int64_t j = a; j < b; j++)
            c->sup_of[j] = g;
        a = b;
    }
    c->nsup = g + 1;
    c->sup[c->nsup] = n;
}

static bool ldlt_arrange(jm_chol *c, const int64_t *place)
{
    const int64_t n = c->n, ns = c->nsup;
    int64_t *const below = c->sup_pos, *const slot = c->path;
    int64_t *const at = c->sup_head, *const rows = c->sup_next;
    int64_t *const was = jm_alloc_array(n, sizeof *was);
    if (was == nullptr)
        return false;
    memcpy(was, c->perm, (size_t)n * sizeof *was);
    for (int64_t k = 0; k < n; k++)
        slot[k] = -1;
    for (int64_t s = 0; s < ns; s++) {
        int64_t last = 0;
        for (int64_t j = c->sup[s]; j < c->sup[s + 1]; j++)
            if (place[was[j]] > last)
                last = place[was[j]];
        slot[last] = s;
    }
    int64_t to = 0, t = 0;
    for (int64_t k = 0; k < n; k++) {
        const int64_t s = slot[k];
        if (s < 0)
            continue;
        at[t] = to;
        rows[t++] = below[s];
        for (int64_t j = c->sup[s]; j < c->sup[s + 1]; j++)
            c->perm[to++] = was[j];
    }
    for (int64_t s = 0; s < ns; s++) {
        c->sup[s] = at[s];
        below[s] = rows[s];
    }
    for (int64_t s = 0; s < ns; s++)
        for (int64_t j = c->sup[s]; j < c->sup[s + 1]; j++)
            c->sup_of[j] = s;
    free(was);
    return true;
}

static bool ldlt_plain(const jm_chol *c, int64_t s)
{
    const int64_t a = c->sup[s], width = c->sup[s + 1] - a;
    return width == 1 ||
           width * (c->l_start[a + 1] - c->l_start[a]) < LDLT_SMALL;
}

static bool ldlt_layout(jm_chol *c)
{
    const int64_t n = c->n;
    const int64_t *const below = c->sup_pos;
    int64_t most = 1;
    for (int64_t s = 0; s < c->nsup; s++)
        for (int64_t j = c->sup[s]; j < c->sup[s + 1]; j++) {
            const int64_t len = c->sup[s + 1] - j + below[s];
            c->l_start[j + 1] = c->l_start[j] + len;
            if (len > most)
                most = len;
        }
    c->nnz = c->l_start[n];
    free(c->l_index);
    free(c->l_value);
    c->l_index = jm_alloc_array(c->nnz, sizeof *c->l_index);
    c->l_value = jm_alloc_array(c->nnz, sizeof *c->l_value);
    c->panel = jm_alloc_array(4 * most, sizeof *c->panel);
    if (c->l_index == nullptr || c->l_value == nullptr || c->panel == nullptr)
        return false;

    int64_t *const seen = c->sup_head, *const put = c->sup_next;
    for (int64_t s = 0; s < c->nsup; s++) {
        seen[s] = -1;
        put[s] = c->sup[s + 1] - c->sup[s];
        for (int64_t j = c->sup[s]; j < c->sup[s + 1]; j++)
            c->l_index[c->l_start[c->sup[s]] + j - c->sup[s]] = j;
    }
    for (int64_t k = 0; k < n; k++)
        c->mark[k] = -1;
    for (int64_t k = 0; k < n; k++) {
        for (int64_t q = ereach(c, k); q < n; q++) {
            const int64_t s = c->sup_of[c->s[q]];
            if (seen[s] == k || k < c->sup[s + 1])
                continue;
            seen[s] = k;
            c->l_index[c->l_start[c->sup[s]] + put[s]++] = k;
        }
        for (int64_t p = c->a_start[k]; p < c->a_start[k + 1]; p++) {
            const int64_t i = c->a_index[p], s = c->sup_of[i];
            const int64_t at = k < c->sup[s + 1] ? k - c->sup[s] : put[s] - 1;
            c->a_to[p] = c->l_start[i] + at - (i - c->sup[s]);
        }
    }
    for (int64_t s = 0; s < c->nsup; s++) {
        const int64_t a = c->sup[s];
        assert(put[s] == c->l_start[a + 1] - c->l_start[a]);
        for (int64_t j = a + 1; j < c->sup[s + 1]; j++)
            memcpy(c->l_index + c->l_start[j],
                   c->l_index + c->l_start[a] + (j - a),
                   (size_t)(c->l_start[j + 1] - c->l_start[j]) *
                       sizeof *c->l_index);
    }
    c->run = jm_alloc_array(c->nsup + 1, sizeof *c->run);
    if (c->run == nullptr)
        return false;
    c->nrun = 0;
    for (int64_t s = 0; s < c->nsup; s++)
        if (s == 0 || !ldlt_plain(c, s) || !ldlt_plain(c, s - 1))
            c->run[c->nrun++] = s;
    c->run[c->nrun] = c->nsup;
    return true;
}

jaos_status jm_ldlt_symbolic(jm_chol *c, int64_t n, const int64_t *start,
                             const int64_t *index, int64_t dense, jm_work *w)
{
    const jaos_status st = jm_chol_symbolic_dense(c, n, start, index, dense, w);
    if (st != JAOS_OK || c->nnz < LDLT_MIN)
        return st;
    c->symbolic = false;
    double ops = 0.0;
    int64_t *place = jm_alloc_array(n, sizeof *place);
    if (place == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    memcpy(place, c->inv, (size_t)n * sizeof *place);
    if (!ldlt_postorder(c)) {
        free(place);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    chol_analyse(c, start, index, INFINITY, &ops, w);
    for (int64_t k = 0; k < n; k++)
        c->l_start[k + 1] = c->l_start[k] + c->fill[k];
    assert(c->l_start[n] == c->nnz);

    c->sup = jm_alloc_array(n + 1, sizeof *c->sup);
    c->sup_of = jm_alloc_array(n, sizeof *c->sup_of);
    c->sup_head = jm_alloc_array(n, sizeof *c->sup_head);
    c->sup_next = jm_alloc_array(n, sizeof *c->sup_next);
    c->sup_pos = jm_alloc_array(n, sizeof *c->sup_pos);
    c->a_to = jm_alloc_array(c->a_start[n] > 0 ? c->a_start[n] : 1,
                             sizeof *c->a_to);
    if (c->sup == nullptr || c->sup_of == nullptr || c->sup_head == nullptr ||
        c->sup_next == nullptr || c->sup_pos == nullptr || c->a_to == nullptr) {
        free(place);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    ldlt_groups(c);
    const bool placed = ldlt_arrange(c, place);
    free(place);
    if (!placed)
        return JAOS_ERR_OUT_OF_MEMORY;
    chol_analyse(c, start, index, INFINITY, &ops, w);
    if (!ldlt_layout(c))
        return JAOS_ERR_OUT_OF_MEMORY;
    c->symbolic = true;
    return JAOS_OK;
}

static void ldlt_columns(const jm_chol *c, int64_t a, int64_t k, int64_t row,
                         const double **col)
{
    for (int64_t i = 0; i < k; i++)
        col[i] = c->l_value + c->l_start[a + i] - i + row;
}

static void ldlt_less(double *restrict to, const double *restrict from,
                      const int64_t *restrict at, int64_t n)
{
    if (n > 0 && at[n - 1] - at[0] == n - 1) {
        double *restrict const x = to + at[0];
        for (int64_t r = 0; r < n; r++)
            x[r] -= from[r];
        return;
    }
    for (int64_t r = 0; r < n; r++)
        to[at[r]] -= from[r];
}

static void ldlt_apply(jm_chol *c, int64_t from, int64_t to, int64_t q)
{
    const int64_t a = c->sup[from], k = c->sup[from + 1] - a;
    const int64_t at = c->sup_pos[from], base = c->sup[to];
    const int64_t *const row = c->l_index + c->l_start[a] + at;
    const int64_t n = c->l_start[a + 1] - c->l_start[a] - at;
    const double *const d = c->d + a;
    int64_t *const rel = c->path;
    const double *col[LDLT_BLOCK];
    double by[4 * LDLT_BLOCK];
    for (int64_t r = 0; r < n; r++)
        rel[r] = c->mark[row[r]];

    for (int64_t t = 0; t < q;) {
        ldlt_columns(c, a, k, at + t, col);
        const int64_t left = n - t;
        const bool four = q - t >= 4;
        if (four) {
            for (int64_t i = 0; i < k; i++)
                for (int64_t s = 0; s < 4; s++)
                    by[4 * i + s] = col[i][s] * d[i];
            jm_vec_four(left, k, col, by, c->panel);
        } else if (k == 1 || k * left < LDLT_SMALL) {
            double *const x = c->l_value + c->l_start[row[t]] - (row[t] - base);
            for (int64_t i = 0; i < k; i++) {
                const double u = col[i][0] * d[i];
                for (int64_t r = 0; r < left; r++)
                    x[rel[t + r]] -= col[i][r] * u;
            }
            t++;
            continue;
        } else {
            for (int64_t i = 0; i < k; i++)
                by[i] = col[i][0] * d[i];
            jm_vec_sum(left, k, col, by, c->panel);
        }
        for (int64_t s = 0; s < (four ? 4 : 1); s++) {
            const int64_t j = row[t + s];
            ldlt_less(c->l_value + c->l_start[j] - (j - base),
                      c->panel + s * left + s, rel + t + s, left - s);
        }
        t += four ? 4 : 1;
    }
}

static void ldlt_panel(jm_chol *c, int64_t s, const int8_t *sign, double floor)
{
    const int64_t a = c->sup[s], width = c->sup[s + 1] - a;
    const int64_t n = c->l_start[a + 1] - c->l_start[a];
    const double *col[LDLT_BLOCK];
    double by[4 * LDLT_BLOCK];
    for (int64_t f = 0; f < width; f += 4) {
        const int64_t e = f + 4 < width ? f + 4 : width;
        if (f > 0) {
            const int64_t left = n - f;
            ldlt_columns(c, a, f, f, col);
            for (int64_t i = 0; i < f; i++)
                for (int64_t t = 0; t < 4; t++)
                    by[4 * i + t] = f + t < e ? col[i][t] * c->d[a + i] : 0.0;
            jm_vec_four(left, f, col, by, c->panel);
            for (int64_t t = 0; f + t < e; t++) {
                double *restrict const x = c->l_value + c->l_start[a + f + t];
                const double *restrict const y = c->panel + t * left + t;
                for (int64_t r = 0; r < left - t; r++)
                    x[r] -= y[r];
            }
        }
        for (int64_t j = f; j < e; j++) {
            double *restrict const x = c->l_value + c->l_start[a + j];
            for (int64_t i = f; i < j; i++) {
                const double *restrict const y =
                    c->l_value + c->l_start[a + i] + (j - i);
                const double u = y[0] * c->d[a + i];
                for (int64_t r = 0; r < n - j; r++)
                    x[r] -= y[r] * u;
            }
            const double want = sign == nullptr
                                    ? 1.0
                                    : (double)sign[c->perm[a + j]];
            double d = x[0];
            if (!(d * want >= floor)) {
                d = want * floor;
                c->replaced++;
            }
            c->d[a + j] = d;
            x[0] = 1.0;
            for (int64_t r = 1; r < n - j; r++)
                x[r] /= d;
        }
    }
}

static void ldlt_by_rows(jm_chol *c, const double *value, const int8_t *sign,
                         double floor, jm_work *w)
{
    const int64_t n = c->n;
    int64_t gathered = 0, eliminated = 0;
    for (int64_t k = 0; k < n; k++) {
        c->fill[k] = c->l_start[k] + 1;
        c->mark[k] = -1;
        c->x[k] = 0.0;
        c->l_value[c->l_start[k]] = 1.0;
    }
    for (int64_t k = 0; k < n; k++) {
        const int64_t top = ereach(c, k);
        double d = 0.0;
        for (int64_t p = c->a_start[k]; p < c->a_start[k + 1]; p++) {
            const int64_t i = c->a_index[p];
            const double v = value[c->a_src[p]];
            if (i == k)
                d += v;
            else
                c->x[i] += v;
        }
        gathered += c->a_start[k + 1] - c->a_start[k] + n - top;
        for (int64_t q = top; q < n; q++) {
            const int64_t i = c->s[q];
            const double xi = c->x[i];
            const double lki = xi / c->d[i];
            c->x[i] = 0.0;
            const int64_t p0 = c->l_start[i] + 1, p1 = c->fill[i];
            for (int64_t p = p0; p < p1; p++)
                c->x[c->l_index[p]] -= c->l_value[p] * xi;
            eliminated += p1 - p0;
            d -= lki * xi;
            c->l_index[p1] = k;
            c->l_value[p1] = lki;
            c->fill[i] = p1 + 1;
        }
        const double want = sign == nullptr ? 1.0
                                            : (double)sign[c->perm[k]];
        if (!(d * want >= floor)) {
            d = want * floor;
            c->replaced++;
        }
        c->d[k] = d;
    }
    jm_work_add(w, gathered * JM_WORK_NONZERO +
                       eliminated * JM_WORK_ELIMINATED);
}

jaos_status jm_ldlt_numeric(jm_chol *c, const double *value,
                            const int8_t *sign, double floor, jm_work *w)
{
    if (!c->symbolic || (c->n > 0 && value == nullptr))
        return JAOS_ERR_INVALID_INPUT;
    if (!(floor > 0.0))
        return JAOS_ERR_INVALID_INPUT;
    const int64_t n = c->n;
    int64_t eliminated = 0;

    jm_work_add(w, JM_WORK_FACTOR);
    c->replaced = 0;
    if (c->sup == nullptr) {
        ldlt_by_rows(c, value, sign, floor, w);
        return JAOS_OK;
    }
    for (int64_t p = 0; p < c->nnz; p++)
        c->l_value[p] = 0.0;
    for (int64_t p = 0; p < c->a_start[n]; p++)
        c->l_value[c->a_to[p]] += value[c->a_src[p]];
    for (int64_t s = 0; s < c->nsup; s++)
        c->sup_head[s] = -1;

    for (int64_t s = 0; s < c->nsup; s++) {
        const int64_t a = c->sup[s], b = c->sup[s + 1];
        const int64_t *const row = c->l_index + c->l_start[a];
        const int64_t len = c->l_start[a + 1] - c->l_start[a];
        for (int64_t r = 0; r < len; r++)
            c->mark[row[r]] = r;
        for (int64_t f = c->sup_head[s], then; f >= 0; f = then) {
            then = c->sup_next[f];
            const int64_t *const own = c->l_index + c->l_start[c->sup[f]];
            const int64_t end = c->l_start[c->sup[f] + 1] -
                                c->l_start[c->sup[f]];
            int64_t upto = c->sup_pos[f];
            while (upto < end && own[upto] < b)
                upto++;
            ldlt_apply(c, f, s, upto - c->sup_pos[f]);
            c->sup_pos[f] = upto;
            if (upto < end) {
                const int64_t to = c->sup_of[own[upto]];
                c->sup_next[f] = c->sup_head[to];
                c->sup_head[to] = f;
            }
        }
        ldlt_panel(c, s, sign, floor);
        c->sup_pos[s] = b - a;
        if (b - a < len) {
            const int64_t to = c->sup_of[row[b - a]];
            c->sup_next[s] = c->sup_head[to];
            c->sup_head[to] = s;
        }
        for (int64_t j = 0; j < b - a; j++)
            eliminated += (len - j - 1) * (len - j - 2) / 2;
    }
    jm_work_add(w, (c->a_start[n] + c->nnz - n) * JM_WORK_NONZERO +
                       eliminated * JM_WORK_ELIMINATED);
    return JAOS_OK;
}

static void ldlt_down(const jm_chol *c, int64_t from, int64_t to, double *y)
{
    const int64_t *const start = c->l_start, *const at = c->l_index;
    const double *const v = c->l_value;
    for (int64_t j = from; j < to; j++) {
        const double u = y[j];
        for (int64_t p = start[j] + 1; p < start[j + 1]; p++)
            y[at[p]] -= v[p] * u;
    }
}

static void ldlt_up(const jm_chol *c, int64_t from, int64_t to, double *y)
{
    const int64_t *const start = c->l_start, *const at = c->l_index;
    const double *const v = c->l_value;
    for (int64_t j = to - 1; j >= from; j--) {
        double u = y[j];
        for (int64_t p = start[j] + 1; p < start[j + 1]; p++)
            u -= v[p] * y[at[p]];
        y[j] = u;
    }
}

static void ldlt_down_block(const jm_chol *c, int64_t a, int64_t width,
                            double *y)
{
    const double *col[LDLT_STEP];
    const int64_t *const row = c->l_index + c->l_start[a];
    const int64_t len = c->l_start[a + 1] - c->l_start[a];
    double *const t = c->panel, *const less = c->panel + len;
    for (int64_t j = 0; j < width; j++)
        t[j] = y[a + j];
    for (int64_t r = width; r < len; r++)
        t[r] = y[row[r]];
    for (int64_t f = 0; f < width; f += LDLT_STEP) {
        const int64_t e = f + LDLT_STEP < width ? f + LDLT_STEP : width;
        for (int64_t j = f; j < e; j++) {
            const double *const v = c->l_value + c->l_start[a + j];
            const double u = t[j];
            for (int64_t r = 1; r < e - j; r++)
                t[j + r] -= v[r] * u;
        }
        if (e == len)
            break;
        ldlt_columns(c, a + f, e - f, e - f, col);
        jm_vec_sum(len - e, e - f, col, t + f, less);
        for (int64_t r = e; r < len; r++)
            t[r] -= less[r - e];
    }
    for (int64_t j = 0; j < width; j++)
        y[a + j] = t[j];
    for (int64_t r = width; r < len; r++)
        y[row[r]] = t[r];
}

static void ldlt_up_block(const jm_chol *c, int64_t a, int64_t width,
                          double *y)
{
    const double *col[LDLT_STEP];
    double sum[LDLT_STEP];
    double *const t = c->panel;
    const int64_t *const row = c->l_index + c->l_start[a];
    const int64_t len = c->l_start[a + 1] - c->l_start[a];
    for (int64_t j = 0; j < width; j++)
        t[j] = y[a + j];
    for (int64_t r = width; r < len; r++)
        t[r] = y[row[r]];
    for (int64_t e = width; e > 0;) {
        const int64_t f = (e - 1) / LDLT_STEP * LDLT_STEP;
        if (len > e) {
            ldlt_columns(c, a + f, e - f, e - f, col);
            jm_vec_dots(len - e, e - f, col, t + e, sum);
            for (int64_t i = 0; i < e - f; i++)
                t[f + i] -= sum[i];
        }
        for (int64_t j = e - 1; j >= f; j--) {
            const double *const v = c->l_value + c->l_start[a + j];
            double u = t[j];
            for (int64_t r = 1; r < e - j; r++)
                u -= v[r] * t[j + r];
            t[j] = u;
        }
        e = f;
    }
    for (int64_t j = 0; j < width; j++)
        y[a + j] = t[j];
}

void jm_ldlt_solve(const jm_chol *c, double *b, jm_work *w)
{
    const int64_t n = c->n;
    double *const y = c->x;
    for (int64_t k = 0; k < n; k++)
        y[k] = b[c->perm[k]];
    if (c->sup == nullptr)
        ldlt_down(c, 0, n, y);
    for (int64_t t = 0; t < c->nrun; t++) {
        const int64_t s = c->run[t], a = c->sup[s];
        if (ldlt_plain(c, s))
            ldlt_down(c, a, c->sup[c->run[t + 1]], y);
        else
            ldlt_down_block(c, a, c->sup[s + 1] - a, y);
    }
    for (int64_t k = 0; k < n; k++)
        y[k] /= c->d[k];
    if (c->sup == nullptr)
        ldlt_up(c, 0, n, y);
    for (int64_t t = c->nrun - 1; t >= 0; t--) {
        const int64_t s = c->run[t], a = c->sup[s];
        if (ldlt_plain(c, s))
            ldlt_up(c, a, c->sup[c->run[t + 1]], y);
        else
            ldlt_up_block(c, a, c->sup[s + 1] - a, y);
    }
    for (int64_t k = 0; k < n; k++)
        b[c->perm[k]] = y[k];
    jm_work_add(w, (2 * c->nnz + 3 * n) * JM_WORK_NONZERO);
}

void jm_chol_solve(const jm_chol *c, double *b, jm_work *w)
{
    int64_t n = c->n;
    double *y = c->x;
    for (int64_t k = 0; k < n; k++)
        y[k] = b[c->perm[k]];
    for (int64_t k = 0; k < n; k++) {
        int64_t p0 = c->l_start[k], p1 = c->l_start[k + 1];
        double yk = y[k] / c->l_value[p0];
        y[k] = yk;
        for (int64_t p = p0 + 1; p < p1; p++)
            y[c->l_index[p]] -= c->l_value[p] * yk;
    }
    for (int64_t k = n - 1; k >= 0; k--) {
        int64_t p0 = c->l_start[k], p1 = c->l_start[k + 1];
        double s = y[k];
        for (int64_t p = p0 + 1; p < p1; p++)
            s -= c->l_value[p] * y[c->l_index[p]];
        y[k] = s / c->l_value[p0];
    }
    for (int64_t k = 0; k < n; k++)
        b[c->perm[k]] = y[k];
    jm_work_add(w, (2 * c->nnz + 2 * n) * JM_WORK_NONZERO);
}
