/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"
#include "jaos_sys.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr double CT_INT_TOL = 1e-6;
constexpr double CT_PC_EPS = 1e-6;

typedef struct {
    double key;
    int64_t id, depth, nfix;
    int64_t *col;
    double *lo, *hi;
    int64_t bcol;
    int bdir;
    double bfrac;
} ct_node;

typedef struct {
    ct_node **v;
    int64_t n, cap;
} ct_heap;

static bool ct_before(const ct_node *a, const ct_node *b)
{
    return a->key != b->key ? a->key < b->key : a->id < b->id;
}

static void ct_node_free(ct_node *n)
{
    if (n == nullptr)
        return;
    free(n->col);
    free(n->lo);
    free(n->hi);
    free(n);
}

static bool ct_push(ct_heap *h, ct_node *x)
{
    if (!JM_GROW(h->v, h->cap, h->n + 1))
        return false;
    int64_t at = h->n++;
    h->v[at] = x;
    while (at > 0) {
        const int64_t up = (at - 1) / 2;
        if (!ct_before(h->v[at], h->v[up]))
            break;
        ct_node *t = h->v[at];
        h->v[at] = h->v[up];
        h->v[up] = t;
        at = up;
    }
    return true;
}

static ct_node *ct_pop(ct_heap *h)
{
    if (h->n == 0)
        return nullptr;
    ct_node *top = h->v[0];
    h->v[0] = h->v[--h->n];
    int64_t at = 0;
    for (;;) {
        int64_t best = at;
        const int64_t l = 2 * at + 1, r = l + 1;
        if (l < h->n && ct_before(h->v[l], h->v[best]))
            best = l;
        if (r < h->n && ct_before(h->v[r], h->v[best]))
            best = r;
        if (best == at)
            break;
        ct_node *t = h->v[at];
        h->v[at] = h->v[best];
        h->v[best] = t;
        at = best;
    }
    return top;
}

typedef struct {
    int64_t col, at;
} ct_fix_at;

static int ct_fix_order(const void *a, const void *b)
{
    const ct_fix_at *x = a, *y = b;
    if (x->col != y->col)
        return x->col < y->col ? -1 : 1;
    return x->at < y->at ? -1 : x->at > y->at;
}

static ct_node *ct_child(const ct_node *p, int64_t id, int64_t n,
                         const int64_t *col, const double *lo,
                         const double *hi, double key)
{
    ct_node *c = calloc(1, sizeof *c);
    ct_fix_at *ord = jm_alloc_array(n, sizeof *ord);
    if (c == nullptr || ord == nullptr) {
        free(ord);
        ct_node_free(c);
        return nullptr;
    }
    const int64_t k = p->nfix;
    c->col = jm_alloc_array(k + n, sizeof *c->col);
    c->lo = jm_alloc_array(k + n, sizeof *c->lo);
    c->hi = jm_alloc_array(k + n, sizeof *c->hi);
    if (c->col == nullptr || c->lo == nullptr || c->hi == nullptr) {
        free(ord);
        ct_node_free(c);
        return nullptr;
    }
    for (int64_t t = 0; t < n; t++)
        ord[t] = (ct_fix_at){.col = col[t], .at = t};
    if (n > 1)
        qsort(ord, (size_t)n, sizeof *ord, ct_fix_order);
    int64_t a = 0, b = 0, out = 0;
    while (a < k || b < n) {
        if (b + 1 < n && ord[b + 1].col == ord[b].col) {
            b++;
            continue;
        }
        if (b == n || (a < k && p->col[a] < ord[b].col)) {
            c->col[out] = p->col[a];
            c->lo[out] = p->lo[a];
            c->hi[out] = p->hi[a];
            a++;
        } else {
            const int64_t t = ord[b].at;
            if (a < k && p->col[a] == ord[b].col)
                a++;
            c->col[out] = col[t];
            c->lo[out] = lo[t];
            c->hi[out] = hi[t];
            b++;
        }
        out++;
    }
    free(ord);
    c->nfix = out;
    c->key = key;
    c->id = id;
    c->depth = p->depth + 1;
    c->bcol = -1;
    return c;
}

static bool ct_semi(const jaos_model *m, int64_t j)
{
    return m->col_semi != nullptr && m->col_semi[j] && m->col_lower[j] > 0.0;
}

static bool ct_semi_broken(const jaos_model *m, int64_t j, double x)
{
    return ct_semi(m, j) && x > CT_INT_TOL && x < m->col_lower[j] - CT_INT_TOL;
}

static bool ct_disc(const jaos_model *m, int64_t j)
{
    return m->col_integer[j] || ct_semi(m, j);
}

static int64_t ct_sos_broken(const jaos_model *m, const double *x,
                             int64_t *first, int64_t *last)
{
    for (int64_t k = 0; k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k], e = m->sos_start[k + 1];
        int64_t cnt = 0, lo = -1, hi = -1;
        for (int64_t t = b; t < e; t++) {
            if (fabs(x[m->sos_col[t]]) <= CT_INT_TOL)
                continue;
            if (cnt == 0)
                lo = t - b;
            hi = t - b;
            cnt++;
        }
        const bool bad = m->sos_type[k] == 1 ? cnt > 1
                                             : cnt > 2 || (cnt == 2 && hi - lo > 1);
        if (!bad)
            continue;
        if (first != nullptr)
            *first = lo;
        if (last != nullptr)
            *last = hi;
        return k;
    }
    return -1;
}

static double ct_row_value(const jaos_model *m, const double *x, int64_t i)
{
    double act = 0.0, comp = 0.0;
    for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++)
        jm_obj_add(&act, &comp, m->ar_value[p] * x[m->ar_index[p]]);
    for (int64_t p = m->rq_start != nullptr ? m->rq_start[i] : 0;
         m->rq_start != nullptr && p < m->rq_start[i + 1]; p++) {
        const double v = m->rq_v[p] * x[m->rq_i[p]] * x[m->rq_j[p]];
        jm_obj_add(&act, &comp, m->rq_i[p] == m->rq_j[p] ? 0.5 * v : v);
    }
    const double a = act + comp;
    return a == 0.0 ? 0.0 : a;
}

static int64_t ct_ind_broken(const jaos_model *m, const jaos_model *rel,
                             const double *x)
{
    if (m->row_ind_col == nullptr)
        return -1;
    const double tol = jm_primal_tolerance(m);
    for (int64_t i = 0; i < m->num_row; i++) {
        const int64_t z = m->row_ind_col[i];
        if (z < 0 || rel->col_lower[z] == rel->col_upper[z] ||
            fabs(x[z] - (double)m->row_ind_val[i]) > 0.5)
            continue;
        const double act = ct_row_value(m, x, i);
        if (act < m->row_lower[i] - tol || act > m->row_upper[i] + tol)
            return i;
    }
    return -1;
}

static jaos_status ct_indicators(jaos_model *rel, const jaos_model *m)
{
    if (m->row_ind_col == nullptr)
        return JAOS_OK;
    for (int64_t i = 0; i < m->num_row; i++) {
        const int64_t z = m->row_ind_col[i];
        if (z < 0)
            continue;
        const bool on = rel->col_lower[z] == rel->col_upper[z] &&
                        rel->col_lower[z] == (double)m->row_ind_val[i];
        const double lo = on ? m->row_lower[i] : -INFINITY;
        const double hi = on ? m->row_upper[i] : INFINITY;
        if (rel->row_lower[i] == lo && rel->row_upper[i] == hi)
            continue;
        const jaos_status st = jaos_set_row_bounds(rel, i, lo, hi);
        if (st != JAOS_OK)
            return st;
    }
    return JAOS_OK;
}

static jaos_status ct_apply(jaos_model *rel, const jaos_model *m,
                            const double *ilo, const double *ihi,
                            const ct_node *n)
{
    for (int64_t k = 0; k < m->num_sos; k++)
        for (int64_t t = m->sos_start[k]; t < m->sos_start[k + 1]; t++) {
            const int64_t j = m->sos_col[t];
            if (ct_disc(m, j) || (rel->col_lower[j] == m->col_lower[j] &&
                                  rel->col_upper[j] == m->col_upper[j]))
                continue;
            const jaos_status st =
                jaos_set_col_bounds(rel, j, m->col_lower[j], m->col_upper[j]);
            if (st != JAOS_OK)
                return st;
        }
    for (int64_t j = 0; j < m->num_col; j++)
        if (ct_disc(m, j) &&
            (rel->col_lower[j] != ilo[j] || rel->col_upper[j] != ihi[j])) {
            const jaos_status st = jaos_set_col_bounds(rel, j, ilo[j], ihi[j]);
            if (st != JAOS_OK)
                return st;
        }
    for (int64_t k = 0; k < n->nfix; k++) {
        const jaos_status st =
            jaos_set_col_bounds(rel, n->col[k], n->lo[k], n->hi[k]);
        if (st != JAOS_OK)
            return st;
    }
    return ct_indicators(rel, m);
}

static int64_t ct_semi_open(const jaos_model *m, const jaos_model *rel)
{
    for (int64_t j = 0; j < m->num_col; j++)
        if (ct_semi(m, j) && rel->col_upper[j] > 0.0 &&
            rel->col_lower[j] < m->col_lower[j])
            return j;
    return -1;
}

static int64_t ct_sos_open(const jaos_model *m, const jaos_model *rel,
                           int64_t *first, int64_t *last)
{
    for (int64_t k = 0; k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k], e = m->sos_start[k + 1];
        int64_t f = -1, l = -1;
        for (int64_t t = b; t < e; t++) {
            const int64_t c = m->sos_col[t];
            if (rel->col_lower[c] < 0.0 || rel->col_upper[c] > 0.0) {
                if (f < 0)
                    f = t - b;
                l = t - b;
            }
        }
        if (f >= 0 && (m->sos_type[k] == 1 ? l > f : l > f + 1)) {
            *first = f;
            *last = l;
            return k;
        }
    }
    return -1;
}

static int ct_push_pair(ct_heap *h, const ct_node *cur, int64_t *next_id,
                        int64_t nd, const int64_t *dc, const double *dl,
                        const double *dh, int64_t nu, const int64_t *uc,
                        const double *ul, const double *uh)
{
    bool down_ok = true, up_ok = true;
    for (int64_t k = 0; k < nd; k++)
        down_ok = down_ok && dl[k] <= dh[k];
    for (int64_t k = 0; k < nu; k++)
        up_ok = up_ok && ul[k] <= uh[k];
    ct_node *down = down_ok ? ct_child(cur, (*next_id)++, nd, dc, dl, dh,
                                       cur->key)
                            : nullptr;
    ct_node *up = up_ok ? ct_child(cur, (*next_id)++, nu, uc, ul, uh, cur->key)
                        : nullptr;
    if ((down_ok && down == nullptr) || (up_ok && up == nullptr) ||
        (down != nullptr && !ct_push(h, down))) {
        ct_node_free(down);
        ct_node_free(up);
        return -1;
    }
    if (up != nullptr && !ct_push(h, up)) {
        ct_node_free(up);
        return -1;
    }
    return 1;
}

static int ct_split_pieces(ct_heap *h, const ct_node *cur, const jaos_model *rel,
                           const jaos_model *m, int64_t *next_id)
{
    const int64_t j = ct_semi_open(m, rel);
    if (j >= 0) {
        const double lo = rel->col_lower[j], hi = rel->col_upper[j];
        const double zero = 0.0;
        const double up_lo = fmax(lo, m->col_integer[j] ? ceil(m->col_lower[j])
                                                        : m->col_lower[j]);
        return ct_push_pair(h, cur, next_id, 1, &j, &lo, &zero, 1, &j, &up_lo,
                            &hi);
    }
    int64_t f = 0, l = 0;
    const int64_t k = ct_sos_open(m, rel, &f, &l);
    if (k < 0)
        return 0;
    const int64_t b = m->sos_start[k], n = m->sos_start[k + 1] - b;
    const bool one = m->sos_type[k] == 1;
    const int64_t r = one ? f + (l - f - 1) / 2 : f + (l - f) / 2;
    int64_t *col = jm_alloc_array(2 * n, sizeof *col);
    double *lo = jm_alloc_array(2 * n, sizeof *lo);
    double *hi = jm_alloc_array(2 * n, sizeof *hi);
    if (col == nullptr || lo == nullptr || hi == nullptr) {
        free(col);
        free(lo);
        free(hi);
        return -1;
    }
    int64_t nd = 0, nu = 0;
    for (int64_t t = 0; t < n; t++) {
        const int64_t c = m->sos_col[b + t];
        const double zlo = fmax(0.0, rel->col_lower[c]);
        const double zhi = fmin(0.0, rel->col_upper[c]);
        if (t > r) {
            col[nd] = c;
            lo[nd] = zlo;
            hi[nd++] = zhi;
        }
        if (one ? t <= r : t < r) {
            col[n + nu] = c;
            lo[n + nu] = zlo;
            hi[n + nu++] = zhi;
        }
    }
    const int rc = ct_push_pair(h, cur, next_id, nd, col, lo, hi, nu, col + n,
                                lo + n, hi + n);
    free(col);
    free(lo);
    free(hi);
    return rc;
}

static int ct_split(ct_heap *h, const ct_node *cur, const jaos_model *rel,
                    const jaos_model *m, int64_t *next_id)
{
    int64_t best = -1;
    double width = 0.0;
    for (int64_t j = 0; j < m->num_col; j++) {
        if (!m->col_integer[j])
            continue;
        const double w = rel->col_upper[j] - rel->col_lower[j];
        if (w > width) {
            width = w;
            best = j;
        }
    }
    if (best < 0)
        return ct_split_pieces(h, cur, rel, m, next_id);
    const double lo = rel->col_lower[best], hi = rel->col_upper[best];
    const double mid = isfinite(lo) && isfinite(hi) ? floor(0.5 * (lo + hi))
                     : isfinite(lo)                 ? lo
                     : isfinite(hi)                 ? hi - 1.0
                                                    : 0.0;
    const double up_lo = mid + 1.0;
    ct_node *down = ct_child(cur, (*next_id)++, 1, &best, &lo, &mid, cur->key);
    ct_node *up = ct_child(cur, (*next_id)++, 1, &best, &up_lo, &hi, cur->key);
    if (down == nullptr || up == nullptr || !ct_push(h, down)) {
        ct_node_free(down);
        ct_node_free(up);
        return -1;
    }
    if (!ct_push(h, up)) {
        ct_node_free(up);
        return -1;
    }
    return 1;
}

static bool ct_settled(const jaos_model *m, const jaos_model *rel)
{
    for (int64_t j = 0; j < m->num_col; j++)
        if (m->col_integer[j] && rel->col_upper[j] > rel->col_lower[j])
            return false;
    int64_t f = 0, l = 0;
    return ct_semi_open(m, rel) < 0 && ct_sos_open(m, rel, &f, &l) < 0;
}

static jaos_model *ct_relaxation(const jaos_model *m)
{
    jaos_model *rel = nullptr;
    if (jaos_model_copy(m, &rel) != JAOS_OK)
        return nullptr;
    free(rel->col_integer);
    rel->col_integer = nullptr;
    free(rel->col_semi);
    rel->col_semi = nullptr;
    rel->num_sos = 0;
    free(rel->row_ind_col);
    rel->row_ind_col = nullptr;
    free(rel->row_ind_val);
    rel->row_ind_val = nullptr;
    rel->cfg.log_cb = nullptr;
    rel->cfg.progress_cb = nullptr;
    rel->cfg.incumbent_cb = nullptr;
    return rel;
}

static void ct_budget_share(jaos_model *sub, const jaos_model *m, int64_t work,
                            int64_t share)
{
    if (m->cfg.work_limit <= 0)
        return;
    const int64_t left = (m->cfg.work_limit - work) / share;
    sub->cfg.work_limit = left > 0 ? left : 1;
}

static void ct_budget(jaos_model *sub, const jaos_model *m, int64_t work)
{
    ct_budget_share(sub, m, work, 1);
}

typedef struct {
    double *sum;
    int64_t *cnt;
} ct_pcost;

static int64_t ct_branch_col(const jaos_model *m, const double *x,
                             const ct_pcost *pc)
{
    const int64_t nc = m->num_col;
    double avg[2] = {1.0, 1.0};
    for (int d = 0; d < 2; d++) {
        double s = 0.0;
        int64_t n = 0;
        for (int64_t j = 0; j < nc; j++)
            if (pc->cnt[d * nc + j] > 0) {
                s += pc->sum[d * nc + j] / (double)pc->cnt[d * nc + j];
                n++;
            }
        if (n > 0 && s > 0.0)
            avg[d] = s / (double)n;
    }
    const bool pcost = m->cfg.mip_branching != JAOS_BRANCH_MOST_FRACTIONAL;
    int64_t best = -1;
    double score = -1.0;
    for (int64_t j = 0; j < nc; j++) {
        double f = m->col_integer[j] ? x[j] - floor(x[j]) : 0.0;
        if (f <= CT_INT_TOL || f >= 1.0 - CT_INT_TOL) {
            if (!ct_semi_broken(m, j, x[j]))
                continue;
            f = x[j] / m->col_lower[j];
        }
        double s = f < 1.0 - f ? f : 1.0 - f;
        if (pcost) {
            double est[2];
            for (int d = 0; d < 2; d++)
                est[d] = pc->cnt[d * nc + j] > 0
                             ? pc->sum[d * nc + j] /
                                   (double)pc->cnt[d * nc + j]
                             : avg[d];
            s = fmax(f * est[0], CT_PC_EPS) *
                fmax((1.0 - f) * est[1], CT_PC_EPS);
        }
        if (s > score) {
            score = s;
            best = j;
        }
    }
    return best;
}

static void ct_learn(ct_pcost *pc, int64_t nc, const ct_node *n, double key)
{
    if (n->bcol < 0 || !(n->bfrac > 0.0) || !isfinite(key) ||
        !isfinite(n->key))
        return;
    const double gain = (key - n->key) / n->bfrac;
    const int64_t k = (int64_t)n->bdir * nc + n->bcol;
    pc->sum[k] += gain > 0.0 ? gain : 0.0;
    pc->cnt[k]++;
}

static double ct_piece_min(double d, double h, double lo, double hi)
{
    if (h > 0.0) {
        double x = -d / h;
        if (x < lo)
            x = lo;
        if (x > hi)
            x = hi;
        return d * x + 0.5 * h * x * x;
    }
    if (!isfinite(lo) || !isfinite(hi))
        return -INFINITY;
    const double a = d * lo + 0.5 * h * lo * lo, b = d * hi + 0.5 * h * hi * hi;
    return a < b ? a : b;
}

static void ct_cone_bounds(const jaos_model *rel, double *lo, double *hi)
{
    for (int64_t k = 0; k < rel->num_cone; k++) {
        const int64_t b = rel->cone_start[k], e = rel->cone_start[k + 1];
        const int64_t heads =
            rel->cone_type[k] == JAOS_CONE_ROTATED && b + 1 < e ? 2 : 1;
        for (int64_t t = b; t < b + heads; t++)
            lo[rel->cone_col[t]] = fmax(lo[rel->cone_col[t]], 0.0);
        double r = hi[rel->cone_col[b]];
        if (heads == 2) {
            const double s = hi[rel->cone_col[b + 1]];
            r = r <= 0.0 || s <= 0.0 ? 0.0 : sqrt(2.0 * r * s);
        }
        if (!isfinite(r))
            continue;
        r = nextafter(nextafter(r, INFINITY), INFINITY);
        for (int64_t t = b + heads; t < e; t++) {
            lo[rel->cone_col[t]] = fmax(lo[rel->cone_col[t]], -r);
            hi[rel->cone_col[t]] = fmin(hi[rel->cone_col[t]], r);
        }
    }
}

static jaos_status ct_cone_empty(const jaos_model *rel, bool *empty)
{
    *empty = false;
    const int64_t nc = rel->num_col;
    double *lo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *lo);
    double *hi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *hi);
    if (lo == nullptr || hi == nullptr) {
        free(lo);
        free(hi);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    for (int64_t j = 0; j < nc; j++) {
        lo[j] = rel->col_lower[j];
        hi[j] = rel->col_upper[j];
    }
    ct_cone_bounds(rel, lo, hi);
    for (int64_t j = 0; j < nc && !*empty; j++)
        *empty = lo[j] > hi[j];
    free(lo);
    free(hi);
    return JAOS_OK;
}

static jaos_status ct_dual_bound(const jaos_model *rel, double sigma,
                                 double *bound)
{
    *bound = -INFINITY;
    const int64_t nc = rel->num_col, nr = rel->num_row;
    const int64_t members =
        rel->num_cone > 0 ? rel->cone_start[rel->num_cone] : 0;
    if (rel->q_nz > 0 || (nr > 0 && rel->sol_dual == nullptr) ||
        (members > 0 && rel->sol_cone == nullptr))
        return JAOS_OK;
    double *w = jm_alloc_array(members > 0 ? members : 1, sizeof *w);
    double *y = jm_alloc_array(nr > 0 ? nr : 1, sizeof *y);
    double *d = jm_alloc_array(nc > 0 ? nc : 1, sizeof *d);
    double *dc = jm_calloc_array(nc > 0 ? nc : 1, sizeof *dc);
    double *h = jm_calloc_array(nc > 0 ? nc : 1, sizeof *h);
    double *lo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *lo);
    double *hi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *hi);
    jaos_status st = JAOS_OK;
    if (w == nullptr || y == nullptr || d == nullptr || dc == nullptr ||
        h == nullptr || lo == nullptr || hi == nullptr) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto out;
    }
    for (int64_t j = 0; j < nc; j++) {
        lo[j] = rel->col_lower[j];
        hi[j] = rel->col_upper[j];
    }
    if (rel->rq_nz == 0 && rel->row_ind_col == nullptr) {
        st = jm_implied_bounds(rel, lo, hi);
        if (st != JAOS_OK)
            goto out;
    }
    ct_cone_bounds(rel, lo, hi);
    double sum = sigma * rel->obj_offset, sumc = 0.0;
    for (int64_t i = 0; i < nr; i++) {
        const double v = sigma * rel->sol_dual[i];
        const double side = v > 0.0 ? rel->row_lower[i] : rel->row_upper[i];
        y[i] = v != 0.0 && isfinite(side) ? v : 0.0;
        if (y[i] == 0.0)
            continue;
        const double p = y[i] * side;
        jm_obj_add(&sum, &sumc, p);
        const double e = jm_two_product_residue(y[i], side, p);
        if (e != 0.0)
            jm_obj_add(&sum, &sumc, e);
    }
    for (int64_t t = 0; t < members; t++)
        w[t] = sigma * rel->sol_cone[t];
    jm_cone_project(rel, w);
    for (int64_t j = 0; j < nc; j++)
        d[j] = sigma * rel->col_cost[j];
    for (int64_t t = 0; t < members; t++)
        jm_obj_add(&d[rel->cone_col[t]], &dc[rel->cone_col[t]], -w[t]);
    bool bounded = true;
    for (int64_t i = 0; bounded && rel->rq_start != nullptr && i < nr; i++)
        for (int64_t p = rel->rq_start[i];
             y[i] != 0.0 && p < rel->rq_start[i + 1]; p++) {
            if (rel->rq_i[p] != rel->rq_j[p]) {
                bounded = false;
                break;
            }
            h[rel->rq_i[p]] -= y[i] * rel->rq_v[p];
        }
    for (int64_t j = 0; rel->col_quad != nullptr && j < nc; j++)
        h[j] += sigma * rel->col_quad[j];
    for (int64_t j = 0; bounded && j < nc; j++) {
        for (int64_t k = rel->a_start[j]; k < rel->a_start[j + 1]; k++) {
            const double v = y[rel->a_index[k]];
            if (v == 0.0)
                continue;
            const double p = rel->a_value[k] * v;
            jm_obj_add(&d[j], &dc[j], -p);
            const double e = jm_two_product_residue(rel->a_value[k], v, p);
            if (e != 0.0)
                jm_obj_add(&d[j], &dc[j], -e);
        }
        const double r = d[j] + dc[j];
        if (h[j] != 0.0) {
            const double piece = ct_piece_min(r, h[j], lo[j], hi[j]);
            if (isfinite(piece))
                jm_obj_add(&sum, &sumc, piece);
            else
                bounded = false;
            continue;
        }
        if (r == 0.0)
            continue;
        const double at = r > 0.0 ? lo[j] : hi[j];
        if (!isfinite(at)) {
            bounded = false;
            continue;
        }
        const double p = r * at;
        jm_obj_add(&sum, &sumc, p);
        const double e = jm_two_product_residue(r, at, p);
        if (e != 0.0)
            jm_obj_add(&sum, &sumc, e);
    }
    if (bounded && isfinite(sum + sumc))
        *bound = sum + sumc;
out:
    free(w);
    free(y);
    free(d);
    free(dc);
    free(h);
    free(lo);
    free(hi);
    return st;
}

static jaos_status ct_node_full(const jaos_model *rel, const jaos_model *m,
                                int64_t work, jaos_model **out)
{
    *out = nullptr;
    jaos_model *f = nullptr;
    if (jaos_model_copy(rel, &f) != JAOS_OK)
        return JAOS_ERR_OUT_OF_MEMORY;
    f->cfg.node_solve = false;
    f->cfg.no_cert_solve = m->rq_nz > 0;
    ct_budget(f, m, work);
    const jaos_status st = jaos_solve(f);
    if (st != JAOS_OK) {
        jaos_model_free(f);
        return st;
    }
    *out = f;
    return JAOS_OK;
}

static jaos_status ct_fixed(const jaos_model *m, const double *x, int64_t work,
                            jaos_model **out)
{
    *out = nullptr;
    jaos_model *fin = ct_relaxation(m);
    if (fin == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    fin->cfg.no_cert_solve = m->rq_nz > 0;
    jaos_status st = JAOS_OK;
    for (int64_t k = 0; st == JAOS_OK && k < m->num_sos; k++)
        for (int64_t t = m->sos_start[k];
             st == JAOS_OK && t < m->sos_start[k + 1]; t++)
            if (fabs(x[m->sos_col[t]]) <= CT_INT_TOL)
                st = jaos_set_col_bounds(fin, m->sos_col[t], 0.0, 0.0);
    for (int64_t j = 0; st == JAOS_OK && j < m->num_col; j++) {
        if (ct_semi(m, j) && x[j] < 0.5 * m->col_lower[j]) {
            st = jaos_set_col_bounds(fin, j, 0.0, 0.0);
            continue;
        }
        if (!m->col_integer[j])
            continue;
        double v = jm_round(x[j]);
        if (v < m->col_lower[j])
            v = ceil(m->col_lower[j]);
        if (v > m->col_upper[j])
            v = floor(m->col_upper[j]);
        st = jaos_set_col_bounds(fin, j, v, v);
    }
    if (st == JAOS_OK)
        st = ct_indicators(fin, m);
    if (st != JAOS_OK) {
        jaos_model_free(fin);
        return st;
    }
    ct_budget(fin, m, work);
    st = jaos_solve(fin);
    if (st != JAOS_OK) {
        jaos_model_free(fin);
        return st;
    }
    *out = fin;
    return JAOS_OK;
}

static bool ct_answer(const jaos_model *m, jaos_model *fin, double *obj)
{
    if (fin == nullptr)
        return false;
    if (jaos_status_of(fin) == JAOS_SOLVE_OPTIMAL)
        return jaos_objective(fin, obj) == JAOS_OK &&
               ct_sos_broken(m, fin->sol_col, nullptr, nullptr) < 0;
    const int64_t nc = fin->num_col, nr = fin->num_row;
    const int64_t members =
        fin->num_cone > 0 ? fin->cone_start[fin->num_cone] : 0;
    jaos_check_report ck;
    if (jaos_status_of(fin) != JAOS_SOLVE_NUMERICAL_ERROR ||
        (nc > 0 && (fin->sol_col == nullptr || fin->sol_redcost == nullptr ||
                    fin->sol_col_status == nullptr)) ||
        (nr > 0 && (fin->sol_dual == nullptr ||
                    fin->sol_row_status == nullptr)) ||
        (members > 0 && fin->sol_cone == nullptr) ||
        jaos_check_solution(m, fin->sol_col, nullptr, jm_primal_tolerance(m),
                            &ck) != JAOS_OK ||
        !ck.primal_feasible ||
        ct_sos_broken(m, fin->sol_col, nullptr, nullptr) >= 0)
        return false;
    *obj = jm_model_objective_at(m, fin->sol_col);
    return isfinite(*obj);
}

typedef struct {
    double dist;
    int64_t col;
} ct_frac;

static int ct_frac_cmp(const void *a, const void *b)
{
    const ct_frac *p = a, *q = b;
    if (p->dist != q->dist)
        return p->dist < q->dist ? -1 : 1;
    return p->col < q->col ? -1 : p->col > q->col;
}

static jaos_status ct_dive(jaos_model *m, const double *ilo, const double *ihi,
                           int64_t steps, int64_t *work, int64_t *iters,
                           int64_t *solves, double *x, bool *found)
{
    *found = false;
    const int64_t nc = m->num_col;
    jaos_model *d = ct_relaxation(m);
    ct_frac *fr = jm_alloc_array(nc > 0 ? nc : 1, sizeof *fr);
    jaos_status st = d != nullptr && fr != nullptr ? JAOS_OK
                                                   : JAOS_ERR_OUT_OF_MEMORY;
    for (int64_t j = 0; st == JAOS_OK && j < nc; j++)
        if (ct_disc(m, j))
            st = jaos_set_col_bounds(d, j, ilo[j], ihi[j]);
    if (st == JAOS_OK)
        d->cfg.node_solve = true;
    int64_t done = 0, fixed = 0;
    jaos_solve_status last = JAOS_SOLVE_OPTIMAL;
    for (int64_t step = 0; st == JAOS_OK; step++) {
        int64_t nf = 0;
        for (int64_t j = 0; j < nc; j++) {
            if (!m->col_integer[j] || d->col_lower[j] == d->col_upper[j])
                continue;
            const double f = x[j] - floor(x[j]);
            const double dist = f < 1.0 - f ? f : 1.0 - f;
            if (dist > CT_INT_TOL)
                fr[nf++] = (ct_frac){dist, j};
        }
        if (nf == 0 || step == steps) {
            *found = true;
            break;
        }
        qsort(fr, (size_t)nf, sizeof *fr, ct_frac_cmp);
        for (int64_t k = 0; k < (nf + 1) / 2 && st == JAOS_OK; k++) {
            const int64_t j = fr[k].col;
            double v = jm_round(x[j]);
            if (v < d->col_lower[j])
                v = ceil(d->col_lower[j]);
            if (v > d->col_upper[j])
                v = floor(d->col_upper[j]);
            st = jaos_set_col_bounds(d, j, v, v);
            fixed++;
        }
        if (st == JAOS_OK)
            st = ct_indicators(d, m);
        ct_budget(d, m, *work);
        if (st == JAOS_OK)
            st = jaos_solve(d);
        if (st != JAOS_OK)
            break;
        done++;
        (*solves)++;
        *work += jaos_work_units(d);
        *iters += jaos_iterations(d);
        last = jaos_status_of(d);
        if (last != JAOS_SOLVE_OPTIMAL)
            break;
        st = jaos_solution(d, x, nullptr, nullptr, nullptr);
    }
    if (st == JAOS_OK && *found)
        jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: the dive fixed "
               "%lld integer columns in %lld solves and rounds its last "
               "point", (long long)fixed, (long long)done);
    else if (st == JAOS_OK)
        jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: the dive fixed "
               "%lld integer columns in %lld solves, the last of which ends "
               "%s", (long long)fixed, (long long)done,
               jaos_solve_status_str(last));
    free(fr);
    jaos_model_free(d);
    return st;
}

typedef struct {
    jaos_model *model;
    double key, obj, sigma;
    int64_t first, heur;
} ct_best;

static bool ct_closed(const ct_best *b, double key, double gap,
                      double shift)
{
    return b->key < INFINITY && b->key - key <= gap * (shift + fabs(b->key));
}

static int ct_offer(jaos_model *m, ct_best *b, jaos_model *fin, double fobj,
                    int64_t node, double bound, bool heuristic,
                    ct_node **sv, int64_t *sn, ct_heap *heap, double *xc)
{
    if (b->sigma * fobj >= b->key) {
        jaos_model_free(fin);
        return 0;
    }
    jaos_model_free(b->model);
    b->model = fin;
    b->key = b->sigma * fobj;
    b->obj = fobj;
    if (b->first == 0)
        b->first = node;
    b->heur += heuristic;
    while (*sn > 0) {
        ct_node *held = sv[--*sn];
        if (!ct_push(heap, held)) {
            ct_node_free(held);
            return -1;
        }
    }
    jm_log(m, JAOS_LOG_PROGRESS, "node %lld: %s at %.12g", (long long)node,
           heuristic ? "a rounding is an incumbent" : "an incumbent", fobj);
    if (m->cfg.incumbent_cb == nullptr)
        return 0;
    const int64_t nc = m->num_col;
    for (int64_t t = 0; t < nc; t++)
        xc[t] = m->col_integer[t] ? jm_round(fin->sol_col[t]) : fin->sol_col[t];
    const jaos_incumbent ev = {
        .node = node,
        .objective = fobj,
        .bound = bound,
        .col_value = xc,
        .num_col = nc,
        .by_rounding = heuristic,
    };
    return m->cfg.incumbent_cb(&ev, m->cfg.incumbent_user) ==
                   JAOS_CALLBACK_STOP ? 1 : 0;
}

static jaos_status ct_feasible(const jaos_model *m, const jaos_model *at,
                               const double *ilo, const double *ihi,
                               int64_t work, jaos_model **out)
{
    *out = nullptr;
    jaos_model *f = nullptr;
    if (jaos_model_copy(m, &f) != JAOS_OK)
        return JAOS_ERR_OUT_OF_MEMORY;
    f->cfg.log_cb = nullptr;
    f->cfg.progress_cb = nullptr;
    f->cfg.incumbent_cb = nullptr;
    f->cfg.no_cert_solve = m->rq_nz > 0;
    jaos_status st = jaos_set_quadratic(f, 0, nullptr, nullptr, nullptr);
    for (int64_t j = 0; j < m->num_col && st == JAOS_OK; j++) {
        st = jaos_set_col_cost(f, j, 0.0);
        if (st == JAOS_OK)
            st = jaos_set_col_quadratic(f, j, 0.0);
    }
    if (st == JAOS_OK)
        st = jaos_set_objective_offset(f, 0.0);
    if (st == JAOS_OK && at != nullptr)
        st = jm_piece_bounds(f, m, at->col_lower, at->col_upper, ilo, ihi);
    ct_budget(f, m, work);
    if (st == JAOS_OK)
        st = jaos_solve(f);
    if (st != JAOS_OK) {
        jaos_model_free(f);
        return st;
    }
    *out = f;
    return JAOS_OK;
}

static void ct_activities(jaos_model *m)
{
    for (int64_t i = 0; i < m->num_row; i++)
        m->sol_row[i] = ct_row_value(m, m->sol_col, i);
}

static jaos_status ct_publish(jaos_model *m, const jaos_model *best)
{
    jaos_status st = jm_model_ensure_solution_arrays(m);
    if (st != JAOS_OK)
        return st;
    const int64_t nc = m->num_col, nr = m->num_row;
    const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
    if (members > 0 && m->sol_cone == nullptr) {
        m->sol_cone = jm_calloc_array(members, sizeof *m->sol_cone);
        if (m->sol_cone == nullptr)
            return JAOS_ERR_OUT_OF_MEMORY;
    }
    if (nc > 0) {
        memcpy(m->sol_col, best->sol_col, (size_t)nc * sizeof *m->sol_col);
        memcpy(m->sol_redcost, best->sol_redcost,
               (size_t)nc * sizeof *m->sol_redcost);
        memcpy(m->sol_col_status, best->sol_col_status,
               (size_t)nc * sizeof *m->sol_col_status);
    }
    if (nr > 0) {
        memcpy(m->sol_dual, best->sol_dual, (size_t)nr * sizeof *m->sol_dual);
        memcpy(m->sol_row_status, best->sol_row_status,
               (size_t)nr * sizeof *m->sol_row_status);
    }
    if (members > 0)
        memcpy(m->sol_cone, best->sol_cone, (size_t)members * sizeof *m->sol_cone);
    for (int64_t j = 0; j < nc; j++)
        if (m->col_integer[j])
            m->sol_col[j] = jm_round(m->sol_col[j]);
    st = jm_model_ensure_rowwise(m);
    if (st != JAOS_OK)
        return st;
    ct_activities(m);
    m->cone_ok = members > 0 && best->cone_ok;
    m->sol_basis_ok = false;
    jm_model_publish_objective(m);
    return JAOS_OK;
}

constexpr int64_t CT_BATCH_MAX = 64;

typedef struct {
    jaos_model **rels;
    jaos_status *st;
    int64_t nb, stride, first;
} ct_crew;

static void ct_crew_run(void *arg)
{
    const ct_crew *c = arg;
    for (int64_t b = c->first; b < c->nb; b += c->stride)
        c->st[b] = jaos_solve(c->rels[b]);
}

static void ct_solve_batch(jaos_model **rels, jaos_status *st, int64_t nb,
                           int64_t threads)
{
    const int64_t w = threads < nb ? threads : nb;
    ct_crew crew[CT_BATCH_MAX];
    jm_thread th[CT_BATCH_MAX];
    for (int64_t k = 0; k < w; k++)
        crew[k] = (ct_crew){rels, st, nb, w, k};
    for (int64_t k = 1; k < w; k++)
        if (!jm_thread_start(&th[k], ct_crew_run, &crew[k]))
            ct_crew_run(&crew[k]);
    ct_crew_run(&crew[0]);
    for (int64_t k = 1; k < w; k++)
        jm_thread_join(&th[k]);
}

static jaos_status ct_conclude(jaos_model *m, const ct_best *inc,
                               jaos_solve_status outcome)
{
    const int64_t nc = m->num_col;
    if (inc->model != nullptr) {
        m->mip_has_incumbent = true;
        m->mip_inc_x = jm_calloc_array(nc > 0 ? nc : 1, sizeof *m->mip_inc_x);
        m->mip_pool_x = jm_alloc_array(nc > 0 ? nc : 1, sizeof *m->mip_pool_x);
        m->mip_pool_obj = jm_alloc_array(1, sizeof *m->mip_pool_obj);
        if (m->mip_inc_x == nullptr || m->mip_pool_x == nullptr ||
            m->mip_pool_obj == nullptr)
            return JAOS_ERR_OUT_OF_MEMORY;
        for (int64_t j = 0; j < nc; j++)
            m->mip_inc_x[j] = m->col_integer[j]
                                  ? jm_round(inc->model->sol_col[j])
                                  : inc->model->sol_col[j];
        m->mip_inc_obj = jm_model_objective_at(m, m->mip_inc_x);
        if (nc > 0)
            memcpy(m->mip_pool_x, m->mip_inc_x,
                   (size_t)nc * sizeof *m->mip_pool_x);
        m->mip_pool_obj[0] = m->mip_inc_obj;
        m->mip_pool_n = 1;
        if (outcome == JAOS_SOLVE_OPTIMAL ||
            inc->sigma * m->mip_bound > inc->sigma * m->mip_inc_obj)
            m->mip_bound = m->mip_inc_obj;
    }
    if (outcome == JAOS_SOLVE_OPTIMAL) {
        const jaos_status st = ct_publish(m, inc->model);
        if (st != JAOS_OK) {
            m->solve_status = JAOS_SOLVE_NOT_RUN;
            return st;
        }
        jm_mip_take_published(m);
    }
    return JAOS_OK;
}

constexpr double CT_TANGENT_TOL = 1e-7;
constexpr double CT_TANGENT_NODE = 1e-3;
constexpr int64_t CT_TANGENT_ROOT = 30;
constexpr double CT_TANGENT_NEAR = 1e-2;
constexpr int64_t CT_TANGENT_CLOSE = 10;
constexpr int64_t CT_SPLIT_FROM = 3;
constexpr int64_t CT_OUTER_AFTER = 5;
constexpr int64_t CT_OUTER_TRY = 20;
constexpr int64_t CT_OUTER_LEAST = 10000000;
constexpr double CT_OUTER_GAIN = 0.1;

typedef struct {
    double t0, bound;
    int64_t work, iters, solves, nodes, cuts, limit;
    bool stopped;
} ct_tally;

typedef struct {
    int64_t *idx;
    double *val;
    int64_t n;
    double lo;
    double over;
} ct_tangent;

typedef struct {
    jaos_model *m;
    ct_best inc;
    ct_tangent t;
    double *grad, *point;
    int64_t *at;
    uint64_t *seen;
    int64_t nseen, cap_seen;
    int64_t *part, *rpart, nparts, spent;
    int64_t work, solves, iters, rows, node, rounds;
    bool binary, gone;
    jaos_status st;
} ct_outer;

static bool ct_cone_tangent(const jaos_model *m, int64_t k, const double *x,
                            ct_tangent *t)
{
    const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
    const int64_t *const c = m->cone_col;
    const bool rotated = m->cone_type[k] == JAOS_CONE_ROTATED;
    double big = 0.0, sum = 0.0;
    const int64_t first = rotated ? b + 2 : b + 1;
    const double apart = rotated ? x[c[b]] - x[c[b + 1]] : 0.0;
    const double head = rotated ? x[c[b]] + x[c[b + 1]] : x[c[b]];
    for (int64_t p = first; p < e; p++)
        big = fmax(big, fabs(x[c[p]]));
    big = fmax(big, fabs(apart));
    if (big > 0.0) {
        for (int64_t p = first; p < e; p++)
            sum += (rotated ? 2.0 : 1.0) * (x[c[p]] / big) * (x[c[p]] / big);
        sum += (apart / big) * (apart / big);
    }
    const double norm = big * sqrt(sum);
    t->n = 0;
    t->lo = 0.0;
    t->over = (norm - head) / fmax(1.0, norm);
    if (norm == 0.0)
        return false;
    t->idx[t->n] = c[b];
    t->val[t->n++] = 1.0 - (rotated ? apart / norm : 0.0);
    if (rotated) {
        t->idx[t->n] = c[b + 1];
        t->val[t->n++] = 1.0 + apart / norm;
    }
    for (int64_t p = first; p < e; p++)
        if (x[c[p]] != 0.0) {
            t->idx[t->n] = c[p];
            t->val[t->n++] = 0.0 - (rotated ? 2.0 : 1.0) * x[c[p]] / norm;
        }
    return true;
}

static bool ct_row_tangent(ct_outer *o, int64_t i, const double *x)
{
    const jaos_model *const m = o->m;
    const bool up = isfinite(m->row_upper[i]);
    const double s = up ? -1.0 : 1.0;
    double lin = 0.0, quad = 0.0, size = 0.0;
    int64_t n = 0;
    for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
        const int64_t j = m->ar_index[p];
        if (o->at[j] < 0) {
            o->at[j] = n;
            o->t.idx[n++] = j;
            o->grad[j] = 0.0;
        }
        o->grad[j] += m->ar_value[p];
        lin += m->ar_value[p] * x[j];
        size += fabs(m->ar_value[p] * x[j]);
    }
    for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
        const int64_t a = m->rq_i[p], b = m->rq_j[p];
        const double v = m->rq_v[p];
        for (int w = 0; w < (a == b ? 1 : 2); w++) {
            const int64_t j = w == 0 ? a : b, k = w == 0 ? b : a;
            if (o->at[j] < 0) {
                o->at[j] = n;
                o->t.idx[n++] = j;
                o->grad[j] = 0.0;
            }
            o->grad[j] += v * x[k];
            quad += 0.5 * v * x[j] * x[k];
            size += fabs(0.5 * v * x[j] * x[k]);
        }
    }
    const double side = up ? m->row_upper[i] : m->row_lower[i];
    o->t.over = (s * side - s * (lin + quad)) / fmax(1.0, size + fabs(side));
    o->t.lo = s * (side + quad);
    o->t.n = n;
    double top = 0.0;
    for (int64_t t = 0; t < n; t++) {
        o->t.val[t] = s * o->grad[o->t.idx[t]];
        top = fmax(top, fabs(o->t.val[t]));
        o->at[o->t.idx[t]] = -1;
    }
    if (!(top > 0.0) || !isfinite(top))
        return false;
    const int by = -ilogb(top);
    for (int64_t t = 0; t < n; t++)
        o->t.val[t] = ldexp(o->t.val[t], by);
    o->t.lo = ldexp(o->t.lo, by);
    return true;
}

static bool ct_emit(ct_outer *o, jaos_model *lin, jaos_node *ev)
{
    if (ev != nullptr) {
        o->st = jaos_node_add_row(ev, o->t.n, o->t.idx, o->t.val, o->t.lo,
                                  INFINITY);
    } else {
        const int64_t start[2] = {0, o->t.n};
        const double lo = o->t.lo, hi = INFINITY;
        o->st = jaos_add_rows(lin, 1, &lo, &hi, o->t.n, start, o->t.idx,
                              o->t.val);
    }
    o->rows += o->st == JAOS_OK;
    return o->st == JAOS_OK;
}

static int64_t ct_cone_parts(ct_outer *o, int64_t k, const double *x,
                             const double *y, double tol, jaos_model *lin,
                             jaos_node *ev)
{
    const jaos_model *const m = o->m;
    const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
    const bool rotated = m->cone_type[k] == JAOS_CONE_ROTATED;
    const int64_t first = rotated ? b + 2 : b + 1;
    const int64_t head = m->cone_col[rotated ? b + 1 : b];
    const double h = x[head];
    int64_t added = 0;
    for (int64_t p = first; p < e; p++) {
        const int64_t j = m->cone_col[p], part = o->part[k] + p - first;
        const double r = x[j] / h;
        if (y != nullptr && !(r * x[j] - y[part] > tol * fmax(1.0, fabs(h))))
            continue;
        o->t.n = 0;
        o->t.idx[o->t.n] = part;
        o->t.val[o->t.n++] = 1.0;
        if (r != 0.0) {
            o->t.idx[o->t.n] = j;
            o->t.val[o->t.n++] = -2.0 * r;
            o->t.idx[o->t.n] = head;
            o->t.val[o->t.n++] = r * r;
        }
        o->t.lo = 0.0;
        if (!ct_emit(o, lin, ev))
            return -1;
        added++;
    }
    return added;
}

static int64_t ct_row_parts(ct_outer *o, int64_t i, const double *x,
                            const double *y, double tol, jaos_model *lin,
                            jaos_node *ev)
{
    const jaos_model *const m = o->m;
    const double s = isfinite(m->row_upper[i]) ? 1.0 : -1.0;
    int64_t added = 0;
    for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++) {
        const int64_t j = m->rq_i[p], part = o->rpart[i] + p - m->rq_start[i];
        const double q = s * m->rq_v[p], half = 0.5 * q * x[j] * x[j];
        if (y != nullptr && !(half - y[part] > tol * fmax(1.0, half)))
            continue;
        o->t.n = 0;
        o->t.idx[o->t.n] = part;
        o->t.val[o->t.n++] = 1.0;
        if (x[j] != 0.0) {
            o->t.idx[o->t.n] = j;
            o->t.val[o->t.n++] = 0.0 - q * x[j];
        }
        o->t.lo = 0.0 - half;
        if (!ct_emit(o, lin, ev))
            return -1;
        added++;
    }
    return added;
}

static int64_t ct_add_tangents(ct_outer *o, const double *x, const double *y,
                               double tol, jaos_model *lin, jaos_node *ev)
{
    const jaos_model *const m = o->m;
    int64_t added = 0;
    for (int64_t k = 0; k < m->num_cone + m->num_row; k++) {
        const int64_t i = k - m->num_cone;
        if (i >= 0 && (m->rq_start == nullptr ||
                       m->rq_start[i] == m->rq_start[i + 1]))
            continue;
        const bool some = i < 0 ? ct_cone_tangent(m, k, x, &o->t)
                                : ct_row_tangent(o, i, x);
        o->work += o->t.n + 1;
        if (!some || !(o->t.over > tol) || !isfinite(o->t.lo))
            continue;
        if (i < 0 && o->part[k] >= 0) {
            const int64_t b = m->cone_start[k];
            const double h = x[m->cone_col[m->cone_type[k] == JAOS_CONE_ROTATED
                                               ? b + 1 : b]];
            const int64_t got = h > CT_TANGENT_TOL
                                    ? ct_cone_parts(o, k, x, y, 0.0, lin, ev)
                                    : 0;
            if (got < 0)
                return -1;
            added += got;
            if (got > 0)
                continue;
            (void)ct_cone_tangent(m, k, x, &o->t);
        }
        if (i >= 0 && o->rpart[i] >= 0) {
            const int64_t got = ct_row_parts(o, i, x, y, 0.0, lin, ev);
            if (got < 0)
                return -1;
            added += got;
            if (got > 0)
                continue;
            (void)ct_row_tangent(o, i, x);
        }
        if (!ct_emit(o, lin, ev))
            return -1;
        added++;
    }
    return added;
}

static uint64_t ct_assignment(const jaos_model *m, const double *x)
{
    uint64_t h = 1469598103934665603ULL;
    for (int64_t j = 0; j < m->num_col; j++)
        if (m->col_integer[j]) {
            h ^= (uint64_t)(int64_t)jm_round(x[j]);
            h *= 1099511628211ULL;
            h ^= h >> 29;
        }
    return h;
}

static bool ct_first_time(ct_outer *o, uint64_t h)
{
    for (int64_t k = 0; k < o->nseen; k++)
        if (o->seen[k] == h)
            return false;
    if (!JM_GROW(o->seen, o->cap_seen, o->nseen + 1)) {
        o->st = JAOS_ERR_OUT_OF_MEMORY;
        return false;
    }
    o->seen[o->nseen++] = h;
    return true;
}

static void ct_fill_parts(const ct_outer *o, double *x)
{
    const jaos_model *const m = o->m;
    for (int64_t k = 0; k < m->num_cone; k++) {
        if (o->part[k] < 0)
            continue;
        const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
        const bool rotated = m->cone_type[k] == JAOS_CONE_ROTATED;
        const int64_t first = rotated ? b + 2 : b + 1;
        const double h = x[m->cone_col[rotated ? b + 1 : b]];
        for (int64_t p = first; p < e; p++) {
            const double v = x[m->cone_col[p]];
            x[o->part[k] + p - first] = h > 0.0 ? v * v / h : 0.0;
        }
    }
    for (int64_t i = 0; m->rq_start != nullptr && i < m->num_row; i++)
        for (int64_t p = m->rq_start[i];
             o->rpart[i] >= 0 && p < m->rq_start[i + 1]; p++) {
            const double v = x[m->rq_i[p]];
            x[o->rpart[i] + p - m->rq_start[i]] =
                0.5 * fabs(m->rq_v[p]) * v * v;
        }
}

static bool ct_separable(const jaos_model *m, int64_t i)
{
    const double s = isfinite(m->row_upper[i]) ? 1.0 : -1.0;
    for (int64_t p = m->rq_start[i]; p < m->rq_start[i + 1]; p++)
        if (m->rq_i[p] != m->rq_j[p] || !(s * m->rq_v[p] > 0.0))
            return false;
    return m->rq_start[i + 1] - m->rq_start[i] >= CT_SPLIT_FROM;
}

static int ct_outer_point(ct_outer *o, const double *x, jaos_node *ev)
{
    jaos_model *const m = o->m;
    if (!ct_first_time(o, ct_assignment(m, x)))
        return o->st == JAOS_OK ? 0 : -1;
    jaos_model *fin = nullptr;
    o->st = ct_fixed(m, x, o->work, &fin);
    if (o->st != JAOS_OK)
        return -1;
    o->solves++;
    o->work += jaos_work_units(fin);
    o->iters += jaos_iterations(fin);
    double obj = 0.0;
    if (ct_answer(m, fin, &obj)) {
        for (int64_t j = 0; j < m->num_col; j++)
            o->point[j] = m->col_integer[j] ? jm_round(fin->sol_col[j])
                                            : fin->sol_col[j];
        if (ct_add_tangents(o, o->point, nullptr, -CT_TANGENT_TOL, nullptr,
                            ev) < 0) {
            jaos_model_free(fin);
            return -1;
        }
        if (o->inc.sigma * obj < o->inc.key) {
            jaos_model_free(o->inc.model);
            o->inc.model = fin;
            o->inc.key = o->inc.sigma * obj;
            o->inc.obj = obj;
            o->inc.first = o->inc.first == 0 ? ev->node : o->inc.first;
            fin = nullptr;
            ct_fill_parts(o, o->point);
            o->st = jaos_node_add_solution(ev, m->num_col + o->nparts, o->point);
        }
        jaos_model_free(fin);
        return o->st == JAOS_OK ? 1 : -1;
    }
    const bool empty = jaos_status_of(fin) == JAOS_SOLVE_INFEASIBLE;
    jaos_model_free(fin);
    if (empty && o->binary) {
        int64_t n = 0;
        double lo = 1.0;
        for (int64_t j = 0; j < m->num_col; j++)
            if (m->col_integer[j]) {
                const bool one = jm_round(x[j]) > 0.5;
                o->t.idx[n] = j;
                o->t.val[n++] = one ? -1.0 : 1.0;
                lo -= one ? 1.0 : 0.0;
            }
        o->st = jaos_node_add_row(ev, n, o->t.idx, o->t.val, lo, INFINITY);
        o->rows++;
        return o->st == JAOS_OK ? 1 : -1;
    }
    return 0;
}

static jaos_callback_action ct_outer_node(jaos_node *ev, void *user)
{
    ct_outer *const o = user;
    if (ev->node != o->node) {
        o->node = ev->node;
        o->rounds = 0;
    }
    o->rounds++;
    if (ev->integral && ct_outer_point(o, ev->col_value, ev) < 0)
        return JAOS_CALLBACK_STOP;
    const bool root = ev->node <= 1;
    const bool near = o->inc.key < INFINITY &&
                      o->inc.key - o->inc.sigma * ev->objective <=
                          CT_TANGENT_NEAR * (1.0 + fabs(o->inc.key));
    if (!ev->integral &&
        o->rounds > (root ? CT_TANGENT_ROOT : near ? CT_TANGENT_CLOSE : 1))
        return JAOS_CALLBACK_CONTINUE;
    if (ct_add_tangents(o, ev->col_value, ev->col_value,
                        ev->integral ? CT_TANGENT_TOL
                        : near ? 10.0 * CT_TANGENT_TOL : CT_TANGENT_NODE,
                        nullptr, ev) < 0)
        return JAOS_CALLBACK_STOP;
    jm_node_spend(ev, o->work - o->spent);
    o->spent = o->work;
    return JAOS_CALLBACK_CONTINUE;
}

static bool ct_outer_fits(const jaos_model *m)
{
    return m->cfg.incumbent_cb == nullptr && m->cfg.node_cb == nullptr &&
           !jm_model_has_quadratic(m) && m->num_sos == 0 &&
           m->col_semi == nullptr && m->row_ind_col == nullptr;
}

static jaos_model *ct_outer_model(ct_outer *o, const double *x)
{
    jaos_model *const m = o->m;
    jaos_model *lin = nullptr;
    if (jaos_model_copy(m, &lin) != JAOS_OK)
        return nullptr;
    lin->num_cone = 0;
    lin->rq_nz = 0;
    free(lin->rq_start);
    lin->rq_start = nullptr;
    bool ok = true;
    for (int64_t i = 0; ok && m->rq_start != nullptr && i < m->num_row; i++)
        if (m->rq_start[i] < m->rq_start[i + 1])
            ok = jaos_set_row_bounds(lin, i, -INFINITY, INFINITY) == JAOS_OK;
    for (int64_t k = 0; ok && k < m->num_cone; k++)
        for (int64_t p = 0; ok && p < (m->cone_type[k] == JAOS_CONE_ROTATED ? 2 : 1);
             p++) {
            const int64_t j = m->cone_col[m->cone_start[k] + p];
            if (lin->col_lower[j] < 0.0)
                ok = jaos_set_col_bounds(lin, j, 0.0, lin->col_upper[j]) == JAOS_OK;
        }
    for (int64_t k = 0; ok && k < m->num_cone; k++) {
        const int64_t b = m->cone_start[k], e = m->cone_start[k + 1];
        const bool rotated = m->cone_type[k] == JAOS_CONE_ROTATED;
        const int64_t tail = e - b - (rotated ? 2 : 1);
        o->part[k] = -1;
        if (tail < CT_SPLIT_FROM)
            continue;
        o->part[k] = lin->num_col;
        o->nparts += tail;
        o->t.n = 0;
        o->t.idx[o->t.n] = m->cone_col[b];
        o->t.val[o->t.n++] = rotated ? 2.0 : 1.0;
        for (int64_t t = 0; ok && t < tail; t++) {
            const double cost = 0.0, lo = 0.0, hi = INFINITY;
            const int64_t none[2] = {0, 0};
            ok = jaos_add_cols(lin, 1, &cost, &lo, &hi, 0, none, nullptr,
                               nullptr) == JAOS_OK;
            o->t.idx[o->t.n] = o->part[k] + t;
            o->t.val[o->t.n++] = -1.0;
        }
        o->t.lo = 0.0;
        ok = ok && ct_emit(o, lin, nullptr);
    }
    for (int64_t i = 0; m->rq_start != nullptr && i < m->num_row; i++) {
        o->rpart[i] = -1;
        if (!ok || m->rq_start[i] == m->rq_start[i + 1] || !ct_separable(m, i))
            continue;
        const double s = isfinite(m->row_upper[i]) ? 1.0 : -1.0;
        const double lo = s > 0.0 ? -INFINITY : m->row_lower[i];
        const double hi = s > 0.0 ? m->row_upper[i] : INFINITY;
        ok = jaos_set_row_bounds(lin, i, lo, hi) == JAOS_OK;
        o->rpart[i] = lin->num_col;
        o->nparts += m->rq_start[i + 1] - m->rq_start[i];
        for (int64_t p = m->rq_start[i]; ok && p < m->rq_start[i + 1]; p++) {
            const double cost = 0.0, zero = 0.0, inf = INFINITY;
            const int64_t span[2] = {0, 1};
            ok = jaos_add_cols(lin, 1, &cost, &zero, &inf, 1, span, &i, &s) ==
                 JAOS_OK;
        }
    }
    ok = ok && ct_add_tangents(o, x, nullptr, -INFINITY, lin, nullptr) >= 0;
    if (!ok) {
        jaos_model_free(lin);
        return nullptr;
    }
    return lin;
}

static jaos_status ct_outer_run(jaos_model *m, const double *root, ct_tally *y,
                                ct_best *inc, jaos_solve_status *outcome)
{
    const int64_t nc = m->num_col;
    const int64_t parts =
        (m->num_cone > 0 ? m->cone_start[m->num_cone] : 0) + m->rq_nz;
    if (jm_model_ensure_rowwise(m) != JAOS_OK)
        return JAOS_ERR_OUT_OF_MEMORY;
    ct_outer o = { .m = m, .binary = true, .node = -1, .inc = *inc,
                   .work = y->work, .spent = y->work };
    *inc = (ct_best){ .sigma = o.inc.sigma, .key = o.inc.key };
    o.t.idx = jm_calloc_array(nc + parts + 2, sizeof *o.t.idx);
    o.t.val = jm_calloc_array(nc + parts + 2, sizeof *o.t.val);
    o.grad = jm_calloc_array(nc, sizeof *o.grad);
    o.part = jm_calloc_array(m->num_cone, sizeof *o.part);
    o.rpart = jm_calloc_array(m->num_row, sizeof *o.rpart);
    o.point = jm_alloc_array(nc + parts, sizeof *o.point);
    o.at = jm_alloc_array(nc, sizeof *o.at);
    jaos_model *lin = nullptr;
    jaos_status rc = JAOS_ERR_OUT_OF_MEMORY;
    if (!o.t.idx || !o.t.val || !o.grad || !o.point || !o.at || !o.part || !o.rpart)
        goto out;
    for (int64_t j = 0; j < nc; j++) {
        o.at[j] = -1;
        if (m->col_integer[j] && (m->col_lower[j] < 0.0 || m->col_upper[j] > 1.0))
            o.binary = false;
    }
    lin = ct_outer_model(&o, root);
    if (lin == nullptr)
        goto out;
    free(lin->mip_start);
    lin->mip_start = nullptr;
    if (o.inc.model != nullptr) {
        for (int64_t j = 0; j < nc; j++)
            o.point[j] = m->col_integer[j] ? jm_round(o.inc.model->sol_col[j])
                                           : o.inc.model->sol_col[j];
        (void)ct_first_time(&o, ct_assignment(m, o.point));
        ct_fill_parts(&o, o.point);
        if (o.st != JAOS_OK ||
            ct_add_tangents(&o, o.point, nullptr, -CT_TANGENT_TOL, lin, nullptr) < 0 ||
            jaos_set_mip_start(lin, o.point) != JAOS_OK)
            goto out;
    }
    lin->cfg.node_cb = ct_outer_node;
    lin->cfg.node_user = &o;
    ct_budget(lin, m, o.work);
    const bool tried = y->limit > 0 && (lin->cfg.work_limit <= 0 ||
                                        lin->cfg.work_limit > y->limit);
    if (tried)
        lin->cfg.work_limit = y->limit;
    if (m->cfg.mip_node_limit > 0)
        lin->cfg.mip_node_limit = m->cfg.mip_node_limit > y->nodes
                                      ? m->cfg.mip_node_limit - y->nodes : 1;
    if (m->cfg.time_limit > 0.0)
        lin->cfg.time_limit = fmax(1e-3, m->cfg.time_limit -
                                             (jm_monotonic_seconds() - y->t0));
    jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: after %lld nodes the "
           "cones and quadratic rows stand as %lld tangent rows, %lld columns "
           "split the wide cones, and the linear tree goes on, adding tangents "
           "where its points leave the model",
           (long long)y->nodes, (long long)o.rows, (long long)o.nparts);
    rc = jaos_solve(lin);
    if (rc != JAOS_OK || o.st != JAOS_OK) {
        rc = rc == JAOS_OK || rc == JAOS_ERR_NUMERICAL ? o.st : rc;
        goto out;
    }
    jaos_solve_status end = lin->solve_status;
    if (end == JAOS_SOLVE_INFEASIBLE && o.inc.model != nullptr)
        end = JAOS_SOLVE_OPTIMAL;
    if (end == JAOS_SOLVE_OPTIMAL && o.inc.model == nullptr)
        end = JAOS_SOLVE_NUMERICAL_ERROR;
    y->work = o.work - o.spent + y->work + lin->solve_work;
    y->iters += o.iters + lin->solve_iters;
    y->solves += o.solves + lin->mip_solves;
    y->nodes += lin->mip_nodes;
    y->cuts = o.rows + lin->mip_cuts;
    jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: the linear tree ends "
           "%s after %lld nodes, %lld tangent rows and %lld conic solves",
           jaos_solve_status_str(end), (long long)lin->mip_nodes,
           (long long)o.rows, (long long)o.solves);
    if (end != JAOS_SOLVE_NUMERICAL_ERROR && end != JAOS_SOLVE_UNBOUNDED) {
        y->bound = lin->mip_bound;
        y->stopped = tried && end == JAOS_SOLVE_WORK_LIMIT;
        if (!y->stopped)
            *outcome = end;
    }
out:
    *inc = o.inc;
    free(o.t.idx);
    free(o.t.val);
    free(o.grad);
    free(o.point);
    free(o.part);
    free(o.rpart);
    free(o.at);
    free(o.seen);
    jaos_model_free(lin);
    return rc;
}

static jaos_status ct_run(jaos_model *m)
{
    const double t0 = jm_monotonic_seconds();
    m->mip_started = t0;
    const int64_t nc = m->num_col;
    const double sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    const double gap = m->cfg.mip_gap_set ? m->cfg.mip_gap
                                          : jm_mip_default(JM_DEF_GAP);
    const double gap_shift = m->cfg.mip_gap_rule == JAOS_GAP_RELATIVE ? 0.0
                                                                      : 1.0;
    const int64_t dive = m->cfg.mip_dive_heuristic_set
                             ? m->cfg.mip_dive_heuristic
                             : (int64_t)jm_mip_default(JM_DEF_DIVE_HEURISTIC);

    if (m->cfg.node_cb != nullptr) {
        jm_set_err(m, "a node callback runs in the tree of linear and "
                      "quadratic models; a model with cones or quadratic rows "
                      "is solved by its own tree, which does not call it");
        return JAOS_ERR_INVALID_INPUT;
    }
    if (m->col_integer == nullptr) {
        m->col_integer = jm_calloc_array(nc > 0 ? nc : 1, sizeof(bool));
        if (m->col_integer == nullptr)
            return JAOS_ERR_OUT_OF_MEMORY;
    }
    if (m->row_ind_col != nullptr && jm_model_ensure_rowwise(m) != JAOS_OK)
        return JAOS_ERR_OUT_OF_MEMORY;

    free(m->mip_inc_x);
    m->mip_inc_x = nullptr;
    free(m->mip_pool_x);
    m->mip_pool_x = nullptr;
    free(m->mip_pool_obj);
    m->mip_pool_obj = nullptr;
    m->mip_pool_n = 0;
    m->mip_has_incumbent = false;
    m->mip_start_taken = false;
    m->sol_basis_ok = false;
    m->farkas_ok = false;
    m->ray_ok = false;
    m->cone_ok = false;

    jaos_status rc = JAOS_ERR_OUT_OF_MEMORY;
    const int64_t per_round = m->cfg.mip_tree_batch < 1 ? 1
                        : m->cfg.mip_tree_batch > CT_BATCH_MAX
                              ? CT_BATCH_MAX : m->cfg.mip_tree_batch;
    jaos_model *rels[CT_BATCH_MAX] = {0};
    ct_node *batch[CT_BATCH_MAX] = {0};
    jaos_status bst[CT_BATCH_MAX] = {0};
    rels[0] = ct_relaxation(m);
    double *ilo = jm_alloc_array(nc > 0 ? nc : 1, sizeof *ilo);
    double *ihi = jm_alloc_array(nc > 0 ? nc : 1, sizeof *ihi);
    double *x = jm_alloc_array(nc > 0 ? nc : 1, sizeof *x);
    double *xc = jm_alloc_array(nc > 0 ? nc : 1, sizeof *xc);
    double *xd = jm_alloc_array(nc > 0 ? nc : 1, sizeof *xd);
    int64_t *fcol = jm_alloc_array(2 * nc + 2, sizeof *fcol);
    double *flo = jm_alloc_array(2 * nc + 2, sizeof *flo);
    double *fhi = jm_alloc_array(2 * nc + 2, sizeof *fhi);
    ct_pcost pc = {jm_calloc_array(2 * nc + 1, sizeof *pc.sum),
                   jm_calloc_array(2 * nc + 1, sizeof *pc.cnt)};
    ct_heap heap = {0};
    ct_node *cur = calloc(1, sizeof *cur), *next = nullptr, **sv = nullptr;
    int64_t sn = 0, scap = 0;
    jaos_solve_status outcome = JAOS_SOLVE_NOT_RUN;
    int64_t work = 0, iters = 0, nodes = 0, solves = 0, next_id = 1;
    int64_t roughs = 0, lifted = 0, splits = 0, parked = 0, settled = 0;
    int64_t emptied = 0;
    int64_t open_splits = 0;
    double parked_key = INFINITY, stopped_key = INFINITY;
    double *rootx = nullptr, outer_bound = NAN;
    bool outer_tried = false;
    int64_t cuts = 0;
    char why[sizeof m->err] = "";
    ct_best inc = {
        .key = m->cfg.mip_cutoff_set ? sigma * m->cfg.mip_cutoff : INFINITY,
        .sigma = sigma,
    };
    double best_bound = -INFINITY;
    if (rels[0] == nullptr || ilo == nullptr || ihi == nullptr ||
        x == nullptr || xc == nullptr || xd == nullptr || cur == nullptr ||
        fcol == nullptr || flo == nullptr || fhi == nullptr ||
        pc.sum == nullptr || pc.cnt == nullptr)
        goto done;
    rels[0]->cfg.node_solve = true;
    cur->key = -INFINITY;
    cur->bcol = -1;

    int64_t nint = 0, nsemi = 0, nind = 0;
    for (int64_t j = 0; j < nc; j++) {
        ilo[j] = m->col_lower[j];
        ihi[j] = m->col_upper[j];
        if (m->col_integer[j]) {
            nint++;
            ilo[j] = ceil(m->col_lower[j] - CT_INT_TOL);
            ihi[j] = floor(m->col_upper[j] + CT_INT_TOL);
        }
        if (ct_semi(m, j)) {
            nsemi++;
            ilo[j] = 0.0;
        } else if (m->col_integer[j] && ilo[j] > ihi[j]) {
            outcome = JAOS_SOLVE_INFEASIBLE;
        }
    }
    for (int64_t i = 0; m->row_ind_col != nullptr && i < m->num_row; i++)
        nind += m->row_ind_col[i] >= 0;
    jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: %lld integer "
           "columns of %lld, depth first until an incumbent and best bound "
           "first with a plunge after it, the most fractional column "
           "branched, %lld open nodes to a round on up to %lld threads; at "
           "the root, %s and a dive of up to %lld solves while no incumbent "
           "is known",
           (long long)nint, (long long)nc, (long long)per_round,
           (long long)jaos_threads_of(m),
           m->cfg.mip_no_heuristics ? "no rounding" : "the relaxation rounded",
           (long long)dive);
    if (nsemi > 0 || m->num_sos > 0 || nind > 0)
        jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: %lld "
               "semi-continuous columns branched on beside the integer "
               "columns, and %lld SOS sets and %lld indicator rows branched on "
               "once those hold",
               (long long)nsemi, (long long)m->num_sos, (long long)nind);

    if (m->mip_start != nullptr && outcome == JAOS_SOLVE_NOT_RUN) {
        bool open_int = false;
        for (int64_t j = 0; j < nc; j++)
            open_int = open_int ||
                       (m->col_integer[j] && isnan(m->mip_start[j]));
        double *filled = nullptr;
        int got = 1;
        if (open_int) {
            filled = jm_alloc_array(nc > 0 ? nc : 1, sizeof *filled);
            if (filled == nullptr)
                goto done;
            int64_t spent = 0;
            got = jm_mip_start_complete(m, work, filled, &spent);
            work += spent;
            if (got < 0) {
                free(filled);
                goto done;
            }
            jm_log(m, JAOS_LOG_SUMMARY, "the caller's partial start %s",
                   got == 1 ? "was completed by a tree over the columns it "
                              "leaves open"
                            : "could not be completed");
        }
        jaos_model *fin = nullptr;
        if (got == 1) {
            rc = ct_fixed(m, filled != nullptr ? filled : m->mip_start, work,
                          &fin);
            free(filled);
            if (rc != JAOS_OK)
                goto done;
            rc = JAOS_ERR_OUT_OF_MEMORY;
            solves++;
            work += jaos_work_units(fin);
            iters += jaos_iterations(fin);
        } else {
            free(filled);
        }
        double obj = 0.0;
        if (ct_answer(m, fin, &obj) && sigma * obj < inc.key) {
            jaos_model_free(inc.model);
            inc.model = fin;
            fin = nullptr;
            inc.key = sigma * obj;
            inc.obj = obj;
            m->mip_start_taken = true;
            jm_log(m, JAOS_LOG_PROGRESS, "the start is an incumbent at %.12g",
                   obj);
        }
        jaos_model_free(fin);
    }

    while (outcome == JAOS_SOLVE_NOT_RUN) {
        double left = INFINITY;
        if (nodes >= (m->cfg.conic_outer_after > 0 ? m->cfg.conic_outer_after
                                                   : CT_OUTER_AFTER) &&
            rootx != nullptr && !outer_tried) {
            left = next != nullptr ? next->key : INFINITY;
            for (int64_t k = 0; k < sn; k++)
                left = fmin(left, sv[k]->key);
            for (int64_t k = 0; k < heap.n; k++)
                left = fmin(left, heap.v[k]->key);
            left = fmin(left, parked_key);
        }
        if (left < INFINITY && !ct_closed(&inc, left, gap, gap_shift)) {
            outer_tried = true;
            const double held = inc.key;
            ct_tally y = { .t0 = t0, .work = work, .iters = iters,
                           .solves = solves, .nodes = nodes,
                           .limit = CT_OUTER_TRY * work };
            if (y.limit < CT_OUTER_LEAST)
                y.limit = CT_OUTER_LEAST;
            jaos_status st = ct_outer_run(m, rootx, &y, &inc, &outcome);
            if (st == JAOS_OK && y.stopped) {
                const double gain = sigma * y.bound - left;
                const bool pays = held < INFINITY
                                      ? gain > CT_OUTER_GAIN * (held - left)
                                      : inc.key < INFINITY ||
                                            gain > CT_OUTER_GAIN *
                                                       fmax(1.0, fabs(left)) * 1e-2;
                if (pays) {
                    y.limit = 0;
                    st = ct_outer_run(m, rootx, &y, &inc, &outcome);
                }
            }
            work = y.work;
            iters = y.iters;
            solves = y.solves;
            nodes = y.nodes;
            cuts = y.cuts;
            if (st != JAOS_OK) {
                rc = st;
                goto done;
            }
            if (outcome != JAOS_SOLVE_NOT_RUN) {
                outer_bound = fmax(left, sigma * y.bound);
                if (inc.model != nullptr &&
                    (outcome == JAOS_SOLVE_WORK_LIMIT ||
                     outcome == JAOS_SOLVE_TIME_LIMIT ||
                     outcome == JAOS_SOLVE_NODE_LIMIT) &&
                    ct_closed(&inc, outer_bound, gap, gap_shift))
                    outcome = JAOS_SOLVE_OPTIMAL;
                break;
            }
        }
        if (nodes > 0) {
            cur = next;
            next = nullptr;
            if (cur != nullptr && ct_closed(&inc, cur->key, gap, gap_shift)) {
                ct_node_free(cur);
                cur = nullptr;
            }
            while (cur == nullptr && sn > 0) {
                cur = sv[--sn];
                if (ct_closed(&inc, cur->key, gap, gap_shift)) {
                    ct_node_free(cur);
                    cur = nullptr;
                }
            }
            if (cur == nullptr) {
                while ((cur = ct_pop(&heap)) != nullptr) {
                    if (!ct_closed(&inc, cur->key, gap, gap_shift))
                        break;
                    ct_node_free(cur);
                }
                if (cur == nullptr) {
                    outcome = inc.model != nullptr ? JAOS_SOLVE_OPTIMAL
                                                   : JAOS_SOLVE_INFEASIBLE;
                    break;
                }
                best_bound = cur->key;
            }
        }
        if (m->cfg.work_limit > 0 && work >= m->cfg.work_limit) {
            outcome = JAOS_SOLVE_WORK_LIMIT;
            break;
        }
        if (m->cfg.time_limit > 0.0 &&
            jm_monotonic_seconds() - t0 >= m->cfg.time_limit) {
            outcome = JAOS_SOLVE_TIME_LIMIT;
            break;
        }
        if (m->cfg.mip_node_limit > 0 && nodes >= m->cfg.mip_node_limit) {
            outcome = JAOS_SOLVE_NODE_LIMIT;
            break;
        }

        int64_t nb = 0;
        batch[nb++] = cur;
        cur = nullptr;
        while (nb < per_round && (m->cfg.mip_node_limit <= 0 ||
                                 nodes + nb < m->cfg.mip_node_limit)) {
            ct_node *c = nullptr;
            while (c == nullptr && sn > 0) {
                c = sv[--sn];
                if (ct_closed(&inc, c->key, gap, gap_shift)) {
                    ct_node_free(c);
                    c = nullptr;
                }
            }
            while (c == nullptr && (c = ct_pop(&heap)) != nullptr)
                if (ct_closed(&inc, c->key, gap, gap_shift)) {
                    ct_node_free(c);
                    c = nullptr;
                }
            if (c == nullptr)
                break;
            batch[nb++] = c;
        }
        for (int64_t b = 0; b < nb; b++) {
            if (rels[b] == nullptr) {
                rels[b] = ct_relaxation(m);
                if (rels[b] == nullptr)
                    goto done;
                rels[b]->cfg.node_solve = true;
            }
            const jaos_status st = ct_apply(rels[b], m, ilo, ihi, batch[b]);
            if (st != JAOS_OK) {
                rc = st;
                goto done;
            }
            ct_budget_share(rels[b], m, work, nb);
        }
        ct_solve_batch(rels, bst, nb, jaos_threads_of(m));
        for (int64_t b = 0; b < nb; b++) {
            solves++;
            work += jaos_work_units(rels[b]);
            iters += jaos_iterations(rels[b]);
        }

        int64_t at = 0;
        for (; at < nb && outcome == JAOS_SOLVE_NOT_RUN; at++) {
            const int64_t b = at;
            cur = batch[b];
            jaos_model *rel = rels[b];
            nodes++;
            jaos_status st = bst[b];
            if (st != JAOS_OK) {
                jm_set_err(m, "node %lld: %s", (long long)nodes,
                           jaos_model_error(rel));
                rc = st;
                goto done;
            }
            const jaos_solve_status ns = jaos_status_of(rel);
            if (nodes == 1 && ns == JAOS_SOLVE_OPTIMAL && ct_outer_fits(m)) {
                rootx = jm_alloc_array(nc, sizeof *rootx);
                if (rootx == nullptr)
                    goto done;
                if (nc > 0)
                    memcpy(rootx, rel->sol_col, (size_t)nc * sizeof *rootx);
            }
            if (ns == JAOS_SOLVE_INFEASIBLE) {
                if (nodes == 1 && rel->farkas_ok) {
                    st = jm_model_ensure_solution_arrays(m);
                    if (st != JAOS_OK) {
                        rc = st;
                        goto done;
                    }
                    const int64_t members =
                        m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
                    if (members > 0 && m->sol_cone == nullptr &&
                        (m->sol_cone = jm_calloc_array(members,
                                                       sizeof *m->sol_cone)) ==
                            nullptr)
                        goto done;
                    memcpy(m->sol_farkas, rel->sol_farkas,
                           (size_t)m->num_row * sizeof *m->sol_farkas);
                    if (members > 0)
                        memcpy(m->sol_cone, rel->sol_cone,
                               (size_t)members * sizeof *m->sol_cone);
                    m->farkas_ok = true;
                    m->cone_ok = members > 0 && rel->cone_ok;
                }
                continue;
            }
            if (ns == JAOS_SOLVE_UNBOUNDED) {
                const bool pieces = m->num_sos > 0 || nind > 0;
                int64_t nd = 0, nu = 0;
                if (pieces &&
                    jm_open_piece(m, rel->col_lower, rel->col_upper, fcol, flo,
                                  fhi, &nd, fcol + nc + 1, flo + nc + 1,
                                  fhi + nc + 1, &nu)) {
                    for (int side = 0; side < 2; side++) {
                        const int64_t n = side == 0 ? nd : nu;
                        const int64_t *col = fcol + (side == 0 ? 0 : nc + 1);
                        const double *lo = flo + (side == 0 ? 0 : nc + 1);
                        const double *hi = fhi + (side == 0 ? 0 : nc + 1);
                        bool crossed = false;
                        for (int64_t k = 0; k < n; k++)
                            crossed = crossed || lo[k] > hi[k];
                        if (crossed)
                            continue;
                        ct_node *c = ct_child(cur, next_id++, n, col, lo, hi,
                                              cur->key);
                        if (c == nullptr || !ct_push(&heap, c)) {
                            ct_node_free(c);
                            goto done;
                        }
                    }
                    open_splits++;
                    continue;
                }
                jaos_model *f = nullptr;
                st = ct_feasible(m, pieces ? rel : nullptr, ilo, ihi, work, &f);
                if (st != JAOS_OK) {
                    rc = st;
                    goto done;
                }
                work += jaos_work_units(f);
                iters += jaos_iterations(f);
                solves += f->mip_solves;
                const jaos_solve_status fs = jaos_status_of(f);
                jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: the "
                       "relaxation is unbounded, and the search for an integer "
                       "point%s ends %s",
                       pieces ? " in the node's box, where every SOS set and "
                                "indicator row is settled," : "",
                       jaos_solve_status_str(fs));
                if (pieces && fs == JAOS_SOLVE_INFEASIBLE) {
                    jaos_model_free(f);
                    continue;
                }
                outcome = fs == JAOS_SOLVE_OPTIMAL ? JAOS_SOLVE_UNBOUNDED : fs;
                if (fs == JAOS_SOLVE_NUMERICAL_ERROR)
                    jm_set_err(m, "the relaxation is unbounded, and the search "
                                  "for an integer point ends as a numerical "
                                  "error: %s", jaos_model_error(f));
                jaos_model_free(f);
                break;
            }
            if (ns == JAOS_SOLVE_NUMERICAL_ERROR) {
                bool empty = false;
                st = ct_cone_empty(rel, &empty);
                if (st != JAOS_OK) {
                    rc = st;
                    goto done;
                }
                if (empty) {
                    emptied++;
                    continue;
                }
                const int split = ct_split(&heap, cur, rel, m, &next_id);
                if (split < 0)
                    goto done;
                if (split > 0) {
                    splits++;
                    continue;
                }
                if (parked++ == 0)
                    snprintf(why, sizeof why, "node %lld: %s", (long long)nodes,
                             jaos_model_error(rel));
                if (cur->key < parked_key)
                    parked_key = cur->key;
                continue;
            }
            if (ns != JAOS_SOLVE_OPTIMAL) {
                outcome = ns;
                break;
            }

            double obj = 0.0;
            if (jaos_objective(rel, &obj) != JAOS_OK ||
                jaos_solution(rel, x, nullptr, nullptr, nullptr) != JAOS_OK)
                goto done;
            for (int64_t t = 0; t < nc; t++)
                x[t] = fmin(fmax(x[t], rel->col_lower[t]), rel->col_upper[t]);
            roughs += rel->conic_rough;
            double key = sigma * obj;
            if (rel->conic_rough) {
                double lb = -INFINITY;
                st = ct_dual_bound(rel, sigma, &lb);
                if (st != JAOS_OK) {
                    rc = st;
                    goto done;
                }
                lifted += lb > cur->key;
                key = lb > cur->key ? lb : cur->key;
            }
            if (!rel->conic_rough)
                ct_learn(&pc, nc, cur, key);
            if (nodes == 1)
                best_bound = key;
            if (m->cfg.progress_cb != nullptr) {
                const double lb = inc.model != nullptr && inc.key < best_bound
                                      ? inc.key : best_bound;
                const jaos_progress ev = {
                    .iterations = iters,
                    .work_units = work,
                    .nodes = nodes,
                    .bound = sigma * lb,
                    .has_incumbent = inc.model != nullptr,
                    .incumbent = inc.model != nullptr ? inc.obj : 0.0,
                };
                if (m->cfg.progress_cb(&ev, m->cfg.progress_user) ==
                    JAOS_CALLBACK_STOP) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
            }
            if (ct_closed(&inc, key, gap, gap_shift))
                continue;

            const int64_t j = ct_branch_col(m, x, &pc);
            int64_t sfirst = -1, slast = -1;
            const int64_t sos =
                j < 0 ? ct_sos_broken(m, x, &sfirst, &slast) : -1;
            const int64_t indrow =
                j < 0 && sos < 0 ? ct_ind_broken(m, rel, x) : -1;
            const bool leaf = j < 0 && sos < 0 && indrow < 0;
            const bool rounding = !leaf && nodes == 1 &&
                                  !m->cfg.mip_no_heuristics;
            if (leaf || rounding) {
                const bool pieces = nsemi > 0 || m->num_sos > 0 || nind > 0;
                const bool boxed = leaf && ct_settled(m, rel);
                const bool own = boxed && pieces && rel->conic_rough;
                const bool whole = boxed && (!pieces || own);
                jaos_model *fin = nullptr;
                st = own ? ct_node_full(rel, m, work, &fin)
                         : ct_fixed(m, x, work, &fin);
                if (st != JAOS_OK) {
                    rc = st;
                    goto done;
                }
                solves++;
                work += jaos_work_units(fin);
                iters += jaos_iterations(fin);
                double fobj = 0.0;
                const bool solved = ct_answer(m, fin, &fobj);
                const jaos_solve_status fs = jaos_status_of(fin);
                bool closed = leaf && fs == JAOS_SOLVE_OPTIMAL &&
                              (!rel->conic_rough || whole);
                if (whole && fs == JAOS_SOLVE_INFEASIBLE)
                    closed = true;
                if (whole && !closed) {
                    st = ct_cone_empty(rel, &closed);
                    if (st != JAOS_OK) {
                        jaos_model_free(fin);
                        rc = st;
                        goto done;
                    }
                    emptied += closed;
                }
                if (whole && !closed) {
                    double lb = -INFINITY;
                    st = ct_dual_bound(fin, sigma, &lb);
                    if (st != JAOS_OK) {
                        jaos_model_free(fin);
                        rc = st;
                        goto done;
                    }
                    if (lb > key)
                        key = lb;
                }
                if (leaf && !closed && parked == 0) {
                    const char *fe = jaos_model_error(fin);
                    snprintf(why, sizeof why, "node %lld: the relaxation%s is "
                             "integral, and with its integer columns fixed the "
                             "model ends %s%s%s", (long long)nodes,
                             rel->conic_rough ? ", which stopped short of its "
                                                "tolerances," : "",
                             jaos_solve_status_str(fs),
                             fe[0] != '\0' ? ": " : "", fe);
                }
                int r = 0;
                if (solved)
                    r = ct_offer(m, &inc, fin, fobj, nodes, sigma * best_bound,
                                 rounding, sv, &sn, &heap, xc);
                else
                    jaos_model_free(fin);
                if (r < 0)
                    goto done;
                if (r > 0) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
                if (leaf && !closed && ct_closed(&inc, key, gap, gap_shift)) {
                    settled++;
                    closed = true;
                }
                if (leaf && !closed) {
                    const int split = ct_split(&heap, cur, rel, m, &next_id);
                    if (split < 0)
                        goto done;
                    if (split > 0) {
                        splits++;
                        continue;
                    }
                    parked++;
                    if (key < parked_key)
                        parked_key = key;
                    continue;
                }
                if (leaf)
                    continue;
            }
            if (nodes == 1 && inc.model == nullptr && dive > 0) {
                memcpy(xd, x, (size_t)nc * sizeof *xd);
                bool found = false;
                st = ct_dive(m, ilo, ihi, dive, &work, &iters, &solves, xd,
                             &found);
                if (st != JAOS_OK) {
                    rc = st;
                    goto done;
                }
                jaos_model *fin = nullptr;
                if (found) {
                    st = ct_fixed(m, xd, work, &fin);
                    if (st != JAOS_OK) {
                        rc = st;
                        goto done;
                    }
                    solves++;
                    work += jaos_work_units(fin);
                    iters += jaos_iterations(fin);
                }
                double fobj = 0.0;
                int r = 0;
                if (ct_answer(m, fin, &fobj))
                    r = ct_offer(m, &inc, fin, fobj, nodes, sigma * best_bound,
                                 true, sv, &sn, &heap, xc);
                else
                    jaos_model_free(fin);
                if (r < 0)
                    goto done;
                if (r > 0) {
                    outcome = JAOS_SOLVE_INTERRUPTED;
                    break;
                }
            }
            if (ct_closed(&inc, key, gap, gap_shift))
                continue;

            int64_t *const ucol = fcol + nc + 1;
            double *const ulo = flo + nc + 1, *const uhi = fhi + nc + 1;
            int64_t nd = 1, nu = 1;
            double f = 0.5, fu = 0.5;
            if (j >= 0) {
                const double v = x[j];
                const double g = v - floor(v);
                const bool sc = ct_semi_broken(m, j, v) &&
                                !(m->col_integer[j] && g > CT_INT_TOL &&
                                  g < 1.0 - CT_INT_TOL);
                f = sc ? v / m->col_lower[j] : g;
                fu = sc ? 1.0 - f : ceil(v) - v;
                fcol[0] = ucol[0] = j;
                flo[0] = rel->col_lower[j];
                fhi[0] = sc ? 0.0 : floor(v);
                ulo[0] = !sc ? ceil(v)
                       : m->col_integer[j] ? ceil(m->col_lower[j])
                                           : m->col_lower[j];
                uhi[0] = rel->col_upper[j];
            } else if (indrow >= 0) {
                const int64_t z = m->row_ind_col[indrow];
                const double val = (double)m->row_ind_val[indrow];
                const double cut = rel->col_lower[z] < val ? val - 1.0 : val;
                fcol[0] = ucol[0] = z;
                flo[0] = rel->col_lower[z];
                fhi[0] = cut;
                ulo[0] = cut + 1.0;
                uhi[0] = rel->col_upper[z];
            } else {
                const int64_t b = m->sos_start[sos];
                const int64_t n = m->sos_start[sos + 1] - b;
                double wsum = 0.0, wpos = 0.0;
                for (int64_t t = 0; t < n; t++) {
                    const double a = fabs(x[m->sos_col[b + t]]);
                    wsum += a;
                    wpos += a * (double)t;
                }
                int64_t r = (int64_t)floor(wpos / wsum);
                const int64_t rlo = m->sos_type[sos] == 1 ? sfirst : sfirst + 1;
                if (r < rlo)
                    r = rlo;
                if (r > slast - 1)
                    r = slast - 1;
                nd = nu = 0;
                for (int64_t t = 0; t < n; t++) {
                    const int64_t c = m->sos_col[b + t];
                    const double zlo = fmax(0.0, rel->col_lower[c]);
                    const double zhi = fmin(0.0, rel->col_upper[c]);
                    if (t > r) {
                        fcol[nd] = c;
                        flo[nd] = zlo;
                        fhi[nd] = zhi;
                        nd++;
                    }
                    if (m->sos_type[sos] == 1 ? t <= r : t < r) {
                        ucol[nu] = c;
                        ulo[nu] = zlo;
                        uhi[nu] = zhi;
                        nu++;
                    }
                }
            }
            bool down_ok = true, up_ok = true;
            for (int64_t k = 0; k < nd; k++)
                down_ok = down_ok && flo[k] <= fhi[k];
            for (int64_t k = 0; k < nu; k++)
                up_ok = up_ok && ulo[k] <= uhi[k];
            ct_node *down = down_ok ? ct_child(cur, next_id++, nd, fcol, flo,
                                               fhi, key)
                                    : nullptr;
            ct_node *up = up_ok ? ct_child(cur, next_id++, nu, ucol, ulo, uhi,
                                           key)
                                : nullptr;
            if ((down_ok && down == nullptr) || (up_ok && up == nullptr)) {
                ct_node_free(down);
                ct_node_free(up);
                goto done;
            }
            if (j >= 0 && down != nullptr) {
                down->bcol = j;
                down->bdir = 0;
                down->bfrac = f;
            }
            if (j >= 0 && up != nullptr) {
                up->bcol = j;
                up->bdir = 1;
                up->bfrac = fu;
            }
            const bool down_first = f < 0.5;
            ct_node *first = down_first ? down : up;
            ct_node *other = down_first ? up : down;
            if (first == nullptr) {
                first = other;
                other = nullptr;
            }
            if (other != nullptr) {
                bool kept = inc.model == nullptr ? JM_GROW(sv, scap, sn + 1)
                                                 : ct_push(&heap, other);
                if (kept && inc.model == nullptr)
                    sv[sn++] = other;
                if (!kept) {
                    ct_node_free(down);
                    ct_node_free(up);
                    goto done;
                }
            }
            if (first == nullptr)
                continue;
            if (next != nullptr) {
                const bool kept = inc.model == nullptr
                                      ? JM_GROW(sv, scap, sn + 1)
                                      : ct_push(&heap, next);
                if (kept && inc.model == nullptr)
                    sv[sn++] = next;
                if (!kept) {
                    ct_node_free(first);
                    goto done;
                }
            }
            next = first;
        }
        for (int64_t b = at; b < nb; b++)
            if (batch[b]->key < stopped_key)
                stopped_key = batch[b]->key;
        for (int64_t b = 0; b < nb; b++) {
            if (batch[b] == cur)
                cur = nullptr;
            ct_node_free(batch[b]);
            batch[b] = nullptr;
        }
    }
    if (outcome == JAOS_SOLVE_NOT_RUN)
        outcome = inc.model != nullptr ? JAOS_SOLVE_OPTIMAL
                                       : JAOS_SOLVE_INFEASIBLE;
    if (parked > 0 &&
        (outcome == JAOS_SOLVE_INFEASIBLE ||
         (outcome == JAOS_SOLVE_OPTIMAL &&
          !ct_closed(&inc, parked_key, gap, gap_shift)))) {
        outcome = JAOS_SOLVE_NUMERICAL_ERROR;
        jm_set_err(m, "%s", why);
    }

    rc = JAOS_OK;
    m->solve_status = outcome;
    m->solve_work = work;
    m->solve_iters = iters;
    m->solve_time = jm_monotonic_seconds() - t0;
    m->mip_nodes = nodes;
    m->mip_solves = solves;
    m->mip_cuts = cuts;
    m->mip_heur = inc.heur;
    m->mip_first_inc = inc.first;
    m->mip_rcfix_n = m->mip_prop_n = 0;
    m->mip_sym_gen = m->mip_sym_orbits = 0;
    {
        double open = cur != nullptr && outcome != JAOS_SOLVE_OPTIMAL
                          ? cur->key : INFINITY;
        if (next != nullptr && next->key < open)
            open = next->key;
        for (int64_t k = 0; k < sn; k++)
            if (sv[k]->key < open)
                open = sv[k]->key;
        for (int64_t k = 0; k < heap.n; k++)
            if (heap.v[k]->key < open)
                open = heap.v[k]->key;
        if (parked_key < open)
            open = parked_key;
        if (stopped_key < open)
            open = stopped_key;
        if (!isnan(outer_bound))
            open = outer_bound;
        m->mip_bound = sigma * (open < INFINITY ? open : best_bound);
    }
    rc = ct_conclude(m, &inc, outcome);
    if (rc != JAOS_OK)
        goto done;
    jm_mip_progress_end(m, nodes, work, iters);
    jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: %s after %lld nodes "
           "and %lld solves, %lld work units; %lld relaxations the checker "
           "refused were branched on, %lld of them under a bound from their "
           "own duals above their parent's, %lld nodes the relaxation "
           "failed on were split, and %lld with every integer column fixed "
           "were set aside with their bound; %lld leaves their fixed solve "
           "did not settle were closed by their bound against the incumbent",
           jaos_solve_status_str(outcome), (long long)nodes, (long long)solves,
           (long long)work, (long long)roughs, (long long)lifted,
           (long long)splits, (long long)parked, (long long)settled);
    if (emptied > 0)
        jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: %lld nodes whose "
               "solve failed were closed because the bounds their cones imply "
               "leave their box empty",
               (long long)emptied);
    if (open_splits > 0)
        jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: %lld nodes with "
               "an unbounded relaxation were split on an SOS set or an "
               "indicator row the node's box leaves open",
               (long long)open_splits);

done:
    if (rc == JAOS_ERR_OUT_OF_MEMORY && m->err[0] == '\0')
        jm_set_err(m, "out of memory in the conic branch and bound");
    for (int64_t b = 0; b < CT_BATCH_MAX; b++) {
        if (batch[b] == cur)
            cur = nullptr;
        ct_node_free(batch[b]);
        jaos_model_free(rels[b]);
    }
    ct_node_free(cur);
    ct_node_free(next);
    while (sn > 0)
        ct_node_free(sv[--sn]);
    free(sv);
    while (heap.n > 0)
        ct_node_free(ct_pop(&heap));
    free(heap.v);
    free(ilo);
    free(ihi);
    free(x);
    free(xc);
    free(xd);
    free(fcol);
    free(flo);
    free(fhi);
    free(pc.sum);
    free(pc.cnt);
    free(rootx);
    jaos_model_free(inc.model);
    return rc;
}

static bool ct_mirror_set(const jaos_model *m, bool *flip, bool *neg)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    for (int64_t j = 0; j < nc; j++)
        flip[j] = false;
    for (int64_t i = 0; i < nr; i++)
        neg[i] = false;
    if (m->cfg.incumbent_cb != nullptr || m->cfg.node_cb != nullptr)
        return false;
    double *sign = jm_alloc_array(nr > 0 ? nr : 1, sizeof *sign);
    double *sum = jm_calloc_array(nr > 0 ? nr : 1, sizeof *sum);
    double *first = jm_calloc_array(nr > 0 ? nr : 1, sizeof *first);
    bool *keep = jm_calloc_array(nc > 0 ? nc : 1, sizeof *keep);
    if (sign == nullptr || sum == nullptr || first == nullptr ||
        keep == nullptr) {
        free(sign); free(sum); free(first); free(keep);
        return false;
    }
    for (int64_t k = 0; k < m->num_cone; k++) {
        const int64_t b = m->cone_start[k];
        keep[m->cone_col[b]] = true;
        if (m->cone_type[k] == JAOS_CONE_ROTATED && b + 1 < m->cone_start[k + 1])
            keep[m->cone_col[b + 1]] = true;
    }
    for (int64_t j = 0; m->col_semi != nullptr && j < nc; j++)
        if (m->col_semi[j])
            keep[j] = true;
    for (int64_t i = 0; m->row_ind_col != nullptr && i < nr; i++)
        if (m->row_ind_col[i] >= 0)
            keep[m->row_ind_col[i]] = true;
    for (int64_t i = 0; i < nr; i++)
        sign[i] = jm_row_sign(m, i);
    bool any = false;
    for (int64_t j = 0; j < nc; j++) {
        flip[j] = !keep[j] && jm_column_mirrors(m, j, sign);
        any = any || flip[j];
        for (int64_t k = m->a_start[j]; k < m->a_start[j + 1]; k++) {
            const int64_t i = m->a_index[k];
            const double v = flip[j] ? 0.0 - m->a_value[k] : m->a_value[k];
            sum[i] += v;
            if (first[i] == 0.0)
                first[i] = v;
        }
    }
    for (int64_t i = 0; i < nr; i++) {
        neg[i] = sign[i] != 0.0 ? sign[i] < 0.0
                 : sum[i] != 0.0 ? sum[i] < 0.0 : first[i] < 0.0;
        any = any || neg[i];
    }
    free(sign); free(sum); free(first); free(keep);
    return any;
}

static jaos_status ct_mirror_pairs(jaos_model *c, const bool *flip, int64_t row,
                                   bool negate)
{
    const int64_t n = row < 0 ? jaos_quadratic_nz(c)
                              : jaos_row_quadratic_nz(c, row);
    if (n == 0)
        return JAOS_OK;
    int64_t *r = jm_alloc_array(n, sizeof *r);
    int64_t *q = jm_alloc_array(n, sizeof *q);
    double *v = jm_alloc_array(n, sizeof *v);
    jaos_status st = r == nullptr || q == nullptr || v == nullptr
                         ? JAOS_ERR_OUT_OF_MEMORY : JAOS_OK;
    if (st == JAOS_OK)
        st = row < 0 ? jaos_quadratic(c, r, q, v)
                     : jaos_row_quadratic(c, row, r, q, v);
    bool moved = false;
    for (int64_t t = 0; st == JAOS_OK && t < n; t++)
        if ((flip[r[t]] != flip[q[t]]) != negate) {
            v[t] = 0.0 - v[t];
            moved = true;
        }
    if (st == JAOS_OK && moved)
        st = row < 0 ? jaos_set_quadratic(c, n, r, q, v)
                     : jaos_set_row_quadratic(c, row, n, r, q, v);
    free(r);
    free(q);
    free(v);
    return st;
}

static jaos_status ct_mirror_copy(const jaos_model *m, const bool *flip,
                                  const bool *neg, jaos_model **out)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    jaos_model *c = nullptr;
    jaos_status st = jaos_model_copy(m, &c);
    for (int64_t j = 0; st == JAOS_OK && j < nc; j++) {
        if (flip[j]) {
            st = jaos_set_col_bounds(c, j, 0.0 - m->col_upper[j],
                                     0.0 - m->col_lower[j]);
            if (st == JAOS_OK)
                st = jaos_set_col_cost(c, j, 0.0 - m->col_cost[j]);
        }
        for (int64_t k = m->a_start[j]; st == JAOS_OK && k < m->a_start[j + 1];
             k++)
            if (flip[j] != neg[m->a_index[k]])
                st = jaos_set_coefficient(c, m->a_index[k], j,
                                          0.0 - m->a_value[k]);
    }
    for (int64_t i = 0; st == JAOS_OK && i < nr; i++)
        if (neg[i])
            st = jaos_set_row_bounds(c, i, 0.0 - m->row_upper[i],
                                     0.0 - m->row_lower[i]);
    if (st == JAOS_OK)
        st = ct_mirror_pairs(c, flip, -1, false);
    for (int64_t i = 0; st == JAOS_OK && m->rq_nz > 0 && i < nr; i++)
        st = ct_mirror_pairs(c, flip, i, neg[i]);
    if (st == JAOS_OK && m->mip_start != nullptr) {
        double *start = jm_alloc_array(nc > 0 ? nc : 1, sizeof *start);
        if (start == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
        } else {
            for (int64_t j = 0; j < nc; j++)
                start[j] = flip[j] ? 0.0 - m->mip_start[j] : m->mip_start[j];
            st = jaos_set_mip_start(c, start);
            free(start);
        }
    }
    if (st != JAOS_OK) {
        jaos_model_free(c);
        c = nullptr;
    }
    *out = c;
    return st;
}

static jaos_status ct_mirror_back(jaos_model *m, const jaos_model *c,
                                  const bool *flip, const bool *neg)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const int64_t members = m->num_cone > 0 ? m->cone_start[m->num_cone] : 0;
    const int64_t cap = nc > 0 ? nc : 1;
    m->mip_started = c->mip_started;
    m->solve_status = c->solve_status;
    m->solve_work = c->solve_work;
    m->solve_iters = c->solve_iters;
    m->solve_time = c->solve_time;
    m->mip_nodes = c->mip_nodes;
    m->mip_solves = c->mip_solves;
    m->mip_cuts = c->mip_cuts;
    m->mip_heur = c->mip_heur;
    m->mip_first_inc = c->mip_first_inc;
    m->mip_rcfix_n = c->mip_rcfix_n;
    m->mip_prop_n = c->mip_prop_n;
    m->mip_sym_gen = c->mip_sym_gen;
    m->mip_sym_orbits = c->mip_sym_orbits;
    m->mip_bound = c->mip_bound;
    m->mip_start_taken = c->mip_start_taken;
    if (c->err[0] != '\0')
        jm_set_err(m, "%s", c->err);
    free(m->mip_inc_x);
    free(m->mip_pool_x);
    free(m->mip_pool_obj);
    m->mip_inc_x = nullptr;
    m->mip_pool_x = nullptr;
    m->mip_pool_obj = nullptr;
    m->mip_pool_n = 0;
    m->mip_has_incumbent = false;
    m->sol_basis_ok = false;
    m->farkas_ok = false;
    m->ray_ok = false;
    if (c->mip_has_incumbent && c->mip_inc_x != nullptr) {
        const int64_t pn = c->mip_pool_n > 0 ? c->mip_pool_n : 0;
        m->mip_inc_x = jm_alloc_array(cap, sizeof *m->mip_inc_x);
        m->mip_pool_x = jm_alloc_array((pn > 0 ? pn : 1) * cap,
                                       sizeof *m->mip_pool_x);
        m->mip_pool_obj = jm_alloc_array(pn > 0 ? pn : 1,
                                         sizeof *m->mip_pool_obj);
        if (m->mip_inc_x == nullptr || m->mip_pool_x == nullptr ||
            m->mip_pool_obj == nullptr)
            return JAOS_ERR_OUT_OF_MEMORY;
        for (int64_t j = 0; j < nc; j++)
            m->mip_inc_x[j] = flip[j] ? 0.0 - c->mip_inc_x[j] : c->mip_inc_x[j];
        for (int64_t k = 0; k < pn; k++) {
            for (int64_t j = 0; j < nc; j++) {
                const double v = c->mip_pool_x[k * nc + j];
                m->mip_pool_x[k * nc + j] = flip[j] ? 0.0 - v : v;
            }
            m->mip_pool_obj[k] = c->mip_pool_obj[k];
        }
        m->mip_pool_n = pn;
        m->mip_inc_obj = c->mip_inc_obj;
        m->mip_has_incumbent = true;
    }
    if (c->solve_status != JAOS_SOLVE_OPTIMAL && !c->farkas_ok)
        return JAOS_OK;
    jaos_status st = jm_model_ensure_solution_arrays(m);
    if (st != JAOS_OK)
        return st;
    if (members > 0 && m->sol_cone == nullptr) {
        m->sol_cone = jm_calloc_array(members, sizeof *m->sol_cone);
        if (m->sol_cone == nullptr)
            return JAOS_ERR_OUT_OF_MEMORY;
    }
    if (c->solve_status != JAOS_SOLVE_OPTIMAL) {
        for (int64_t i = 0; i < nr; i++)
            m->sol_farkas[i] = neg[i] ? 0.0 - c->sol_farkas[i]
                                      : c->sol_farkas[i];
        for (int64_t t = 0; t < members && c->sol_cone != nullptr; t++)
            m->sol_cone[t] = flip[m->cone_col[t]] ? 0.0 - c->sol_cone[t]
                                                  : c->sol_cone[t];
        m->farkas_ok = true;
        m->cone_ok = members > 0 && c->cone_ok;
        return JAOS_OK;
    }
    for (int64_t j = 0; j < nc; j++) {
        m->sol_col[j] = flip[j] ? 0.0 - c->sol_col[j] : c->sol_col[j];
        m->sol_redcost[j] = flip[j] ? 0.0 - c->sol_redcost[j]
                                    : c->sol_redcost[j];
        const jaos_basis_status at = c->sol_col_status[j];
        m->sol_col_status[j] =
            !flip[j] ? at
            : at == JAOS_BASIS_AT_LOWER ? JAOS_BASIS_AT_UPPER
            : at == JAOS_BASIS_AT_UPPER ? JAOS_BASIS_AT_LOWER : at;
    }
    for (int64_t i = 0; i < nr; i++) {
        const jaos_basis_status at = c->sol_row_status[i];
        m->sol_dual[i] = neg[i] ? 0.0 - c->sol_dual[i] : c->sol_dual[i];
        m->sol_row_status[i] =
            !neg[i] ? at
            : at == JAOS_BASIS_AT_LOWER ? JAOS_BASIS_AT_UPPER
            : at == JAOS_BASIS_AT_UPPER ? JAOS_BASIS_AT_LOWER : at;
    }
    for (int64_t t = 0; t < members && c->sol_cone != nullptr; t++)
        m->sol_cone[t] = flip[m->cone_col[t]] ? 0.0 - c->sol_cone[t]
                                              : c->sol_cone[t];
    st = jm_model_ensure_rowwise(m);
    if (st != JAOS_OK)
        return st;
    ct_activities(m);
    m->cone_ok = members > 0 && c->cone_ok;
    jm_model_publish_objective(m);
    jm_mip_take_published(m);
    return JAOS_OK;
}

jaos_status jm_conic_branch_and_bound(jaos_model *m)
{
    bool *flip = jm_alloc_array(m->num_col > 0 ? m->num_col : 1, sizeof *flip);
    bool *neg = jm_alloc_array(m->num_row > 0 ? m->num_row : 1, sizeof *neg);
    if (flip == nullptr || neg == nullptr) {
        free(flip);
        free(neg);
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    if (!ct_mirror_set(m, flip, neg)) {
        free(flip);
        free(neg);
        return ct_run(m);
    }
    jaos_model *c = nullptr;
    jaos_status st = ct_mirror_copy(m, flip, neg, &c);
    if (st != JAOS_OK) {
        free(flip);
        free(neg);
        return st == JAOS_ERR_OUT_OF_MEMORY ? st : ct_run(m);
    }
    int64_t cols = 0, rows = 0;
    for (int64_t j = 0; j < m->num_col; j++)
        cols += flip[j] ? 1 : 0;
    for (int64_t i = 0; i < m->num_row; i++)
        rows += neg[i] ? 1 : 0;
    jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: %lld columns are "
           "mirrored and %lld rows negated, so that the tree reads the model "
           "in one sign whatever sign it was written in",
           (long long)cols, (long long)rows);
    st = ct_run(c);
    if (st == JAOS_ERR_OUT_OF_MEMORY) {
        jm_set_err(m, "%s", c->err);
    } else if (st != JAOS_OK ||
               c->solve_status == JAOS_SOLVE_NUMERICAL_ERROR) {
        if (st == JAOS_OK)
            jm_log(m, JAOS_LOG_SUMMARY, "conic branch and bound: the tree on "
                   "the mirrored copy ended numerical error (%s); the tree "
                   "runs again on the model as written", c->err);
        const int64_t spent = c->solve_work;
        const int64_t limit = m->cfg.work_limit;
        if (limit > 0)
            m->cfg.work_limit = limit > spent ? limit - spent : 1;
        st = ct_run(m);
        m->cfg.work_limit = limit;
        m->solve_work += spent;
    } else {
        st = ct_mirror_back(m, c, flip, neg);
    }
    jaos_model_free(c);
    free(flip);
    free(neg);
    return st;
}
