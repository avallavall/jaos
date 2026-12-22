/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

constexpr int PIVOT_SEARCH_LIMIT = 4;

constexpr double DROP_REL = 1e-14;

constexpr double TINY = 1e-300;

constexpr int64_t LU_DENSE_PASS = 8;

constexpr int64_t LU_MAP_MIN = 64;

constexpr int64_t LU_MAP_ROWS = 8;

void jm_svec_free(jm_svec *v)
{
    free(v->idx);
    free(v->val);
    memset(v, 0, sizeof *v);
}

static bool grow_pair(int64_t **idx, double **val, int64_t *cap, int64_t need)
{
    int64_t cap_idx = *cap;
    int64_t cap_val = *cap;
    if (!jm_grow((void **)idx, &cap_idx, need, sizeof **idx))
        return false;
    if (!jm_grow((void **)val, &cap_val, need, sizeof **val))
        return false;
    *cap = cap_idx < cap_val ? cap_idx : cap_val;

    assert(*cap >= need);
    return true;
}

bool jm_svec_push(jm_svec *v, int64_t i, double x)
{
    if (v->n == v->cap && !grow_pair(&v->idx, &v->val, &v->cap, v->n + 1))
        return false;
    v->idx[v->n] = i;
    v->val[v->n] = x;
    v->n++;
    return true;
}

void jm_svec_erase(jm_svec *v, int64_t i)
{
    for (int64_t k = 0; k < v->n; k++) {
        if (v->idx[k] == i) {
            v->idx[k] = v->idx[v->n - 1];
            v->val[k] = v->val[v->n - 1];
            v->n--;
            return;
        }
    }
}

typedef struct {
    int64_t *idx, *pos;
    int64_t n, cap;
} pat;

struct jm_lu_keep {
    jm_svec *col;
    pat *row;
    jm_svec *urow, *ucol;
};

typedef struct {
    int64_t next, prev, cnt;
    int32_t map;
    bool in, done, mapped;
} bcol;

typedef struct {
    int64_t j;
    double v;
} rent;

typedef struct {
    int64_t dim;

    int64_t *col_idx;
    double *col_val;
    jm_svec *col, *own;
    bcol *bk;
    int64_t *bhead;

    int64_t *r0;
    rent *r0e;
    int64_t *r0pos;
    pat *row;
    int64_t *row_cnt;
    bool *row_done;
    bool *touched;

    int64_t *piv_row;
    double *piv_mult;
    int64_t *fill;
    int64_t piv_n;

    double *mult_of;
    bool *mult_set;
    uint32_t *hit;

    int32_t *loc;
    int64_t nloc;
    int32_t **maps;
    int64_t nmap, map_cap;

    int64_t *seen;
    int64_t *rowcol;
    double *rowval;

    double drop;
} elim;

static bool view_room(jm_svec *v, jm_svec *own, int64_t need)
{
    if (need <= v->cap)
        return true;
    const bool moved = v->idx != nullptr && v->idx == own->idx;
    if (need > own->cap && !grow_pair(&own->idx, &own->val, &own->cap, need))
        return false;
    if (!moved && v->n > 0) {
        memcpy(own->idx, v->idx, (size_t)v->n * sizeof *v->idx);
        memcpy(own->val, v->val, (size_t)v->n * sizeof *v->val);
    }
    v->idx = own->idx;
    v->val = own->val;
    v->cap = own->cap;
    return true;
}

static bool view_push(jm_svec *v, jm_svec *own, int64_t i, double x)
{
    if (v->n == v->cap && !view_room(v, own, v->n + 1))
        return false;
    v->idx[v->n] = i;
    v->val[v->n] = x;
    v->n++;
    return true;
}

static bool pat_push(pat *p, int64_t j, int64_t at)
{
    if (p->n == p->cap) {
        int64_t cap_idx = p->cap, cap_pos = p->cap;
        if (!jm_grow((void **)&p->idx, &cap_idx, p->n + 1, sizeof *p->idx) ||
            !jm_grow((void **)&p->pos, &cap_pos, p->n + 1, sizeof *p->pos))
            return false;
        p->cap = cap_idx < cap_pos ? cap_idx : cap_pos;
    }
    p->idx[p->n] = j;
    p->pos[p->n] = at;
    p->n++;
    return true;
}

static void elim_free(elim *e)
{
    free(e->col_idx);
    free(e->col_val);
    free(e->col);
    free(e->bk);
    free(e->bhead);
    free(e->r0);
    free(e->r0e);
    free(e->r0pos);
    free(e->row_cnt);
    free(e->row_done);
    free(e->touched);
    free(e->mult_of);
    free(e->mult_set);
    free(e->hit);
    free(e->loc);
    for (int64_t k = 0; k < e->nmap; k++)
        free(e->maps[k]);
    free(e->maps);
    free(e->piv_row);
    free(e->piv_mult);
    free(e->fill);
    free(e->seen);
    free(e->rowcol);
    free(e->rowval);
    memset(e, 0, sizeof *e);
}

static void bucket_remove(elim *e, int64_t j)
{
    bcol *b = &e->bk[j];
    if (!b->in)
        return;
    if (b->prev >= 0)
        e->bk[b->prev].next = b->next;
    else
        e->bhead[b->cnt] = b->next;
    if (b->next >= 0)
        e->bk[b->next].prev = b->prev;
    b->in = false;
}

static void bucket_insert(elim *e, int64_t j)
{
    bcol *b = &e->bk[j];
    const int64_t head = e->bhead[b->cnt];
    b->next = head;
    b->prev = -1;
    if (head >= 0)
        e->bk[head].prev = j;
    e->bhead[b->cnt] = j;
    b->in = true;
}

static void bucket_move(elim *e, int64_t j, int64_t new_cnt)
{
    bucket_remove(e, j);
    e->bk[j].cnt = new_cnt;
    if (!e->bk[j].done)
        bucket_insert(e, j);
}

static double col_max_abs(const elim *e, int64_t j, int64_t *live, int64_t *at)
{
    double mx = 0.0;
    int64_t n = 0, last = -1;
    const jm_svec *v = &e->col[j];
    for (int64_t k = 0; k < v->n; k++) {
        if (e->row_done[v->idx[k]])
            continue;
        n++;
        last = k;
        double a = fabs(v->val[k]);
        if (a > mx)
            mx = a;
    }
    *live = n;
    *at = last;
    return mx;
}

static bool find_pivot(const elim *e, double tol, int64_t *pi, int64_t *pj,
                       double *pval, bool *alone)
{
    int64_t best_i = -1, best_j = -1, best_cost = -1;
    double best_val = 0.0;
    int examined = 0;
    *alone = false;

    for (int64_t cnt = 0; cnt <= e->dim; cnt++) {
        for (int64_t j = e->bhead[cnt]; j >= 0; j = e->bk[j].next) {
            int64_t live, at;
            double mx = col_max_abs(e, j, &live, &at);
            if (mx <= e->drop)
                continue;

            const jm_svec *v = &e->col[j];
            if (live == 1 && cnt <= 1) {
                *pi = v->idx[at];
                *pj = j;
                *pval = v->val[at];
                *alone = true;
                return true;
            }
            for (int64_t k = 0; k < v->n; k++) {
                int64_t i = v->idx[k];
                if (e->row_done[i])
                    continue;
                double a = fabs(v->val[k]);
                if (a < tol * mx)
                    continue;
                int64_t rows = e->row_cnt[i] < 1 ? 1 : e->row_cnt[i];
                int64_t cost = (rows - 1) * (cnt < 1 ? 0 : cnt - 1);

                if (best_cost < 0 || cost < best_cost ||
                    (cost == best_cost && a > fabs(best_val))) {
                    best_cost = cost;
                    best_i = i;
                    best_j = j;
                    best_val = v->val[k];
                }
            }
            examined++;
            if (best_cost == 0)
                goto found;
            if (examined >= PIVOT_SEARCH_LIMIT && best_cost >= 0)
                goto found;
        }
        if (best_cost >= 0 && cnt >= 1 &&
            best_cost <= (cnt - 1) * (cnt - 1))
            goto found;
    }

found:
    if (best_cost < 0)
        return false;
    *pi = best_i;
    *pj = best_j;
    *pval = best_val;
    return true;
}

[[gnu::noinline]]
static int64_t col_update(int64_t *ci, double *cx, int64_t n,
                          const bool *done, const bool *in_piv,
                          const double *mult, double urow, bool dense,
                          double drop, int64_t *row_cnt, uint32_t *hit,
                          uint32_t cst, int64_t *found)
{
    int64_t keep = 0, met = 0;
    if (dense && isfinite(urow)) {
        for (int64_t k = 0; k < n; k++) {
            const int64_t i = ci[k];
            if (done[i])
                continue;
            const double m = mult[i];
            assert(m != 0.0 || fabs(cx[k]) > drop || isnan(cx[k]));
            const double v = cx[k] - m * urow;
            met += m != 0.0;
            if (fabs(v) <= drop) {
                row_cnt[i]--;
                hit[i] = cst;
                continue;
            }
            ci[keep] = i;
            cx[keep] = v;
            keep++;
        }
    } else {
        for (int64_t k = 0; k < n; k++) {
            const int64_t i = ci[k];
            if (done[i])
                continue;
            double v = cx[k];
            if (in_piv[i]) {
                v -= mult[i] * urow;
                met++;
                if (fabs(v) <= drop) {
                    row_cnt[i]--;
                    hit[i] = cst;
                    continue;
                }
            }
            ci[keep] = i;
            cx[keep] = v;
            keep++;
        }
    }
    *found = met;
    return keep;
}

static bool map_ready(elim *e, int64_t j)
{
    bcol *b = &e->bk[j];
    jm_svec *v = &e->col[j];
    if (b->mapped && v->n <= 2 * b->cnt)
        return true;
    if (e->loc == nullptr) {
        if (e->dim > INT32_MAX)
            return false;
        e->loc = jm_alloc_array(e->dim, sizeof *e->loc);
        if (e->loc == nullptr)
            return false;
        for (int64_t i = 0; i < e->dim; i++)
            if (!e->row_done[i])
                e->loc[i] = (int32_t)e->nloc++;
    }
    if (LU_MAP_ROWS * b->cnt < e->nloc)
        return false;
    if (b->map == 0) {
        if (!JM_GROW(e->maps, e->map_cap, e->nmap + 1))
            return false;
        int32_t *m = jm_alloc_array(e->nloc, sizeof *m);
        if (m == nullptr)
            return false;
        e->maps[e->nmap++] = m;
        b->map = (int32_t)e->nmap;
    }
    int32_t *m = e->maps[b->map - 1];
    memset(m, -1, (size_t)e->nloc * sizeof *m);
    int64_t keep = 0;
    for (int64_t k = 0; k < v->n; k++) {
        const int64_t i = v->idx[k];
        if (e->row_done[i])
            continue;
        m[e->loc[i]] = (int32_t)keep;
        v->idx[keep] = i;
        v->val[keep] = v->val[k];
        keep++;
    }
    v->n = keep;
    b->mapped = true;
    return true;
}

static bool map_update(elim *e, int64_t j, double urow)
{
    bcol *b = &e->bk[j];
    jm_svec *v = &e->col[j];
    int32_t *m = e->maps[b->map - 1];
    int64_t live = b->cnt - 1, nfill = 0;
    for (int64_t k = 0; k < e->piv_n; k++) {
        const int64_t i = e->piv_row[k], at = m[e->loc[i]];
        if (at < 0) {
            e->fill[nfill++] = k;
            continue;
        }
        const double x = v->val[at] - e->piv_mult[k] * urow;
        if (fabs(x) <= e->drop) {
            e->row_cnt[i]--;
            v->idx[at] = e->dim;
            m[e->loc[i]] = -1;
            live--;
            continue;
        }
        v->val[at] = x;
    }
    if (nfill > 0 && !view_room(v, &e->own[j], v->n + nfill))
        return false;
    for (int64_t q = 0; q < nfill; q++) {
        const int64_t k = e->fill[q], i = e->piv_row[k];
        const double x = -(e->piv_mult[k] * urow);
        if (!pat_push(&e->row[i], j, v->n))
            return false;
        if (fabs(x) <= e->drop)
            continue;
        e->row_cnt[i]++;
        m[e->loc[i]] = (int32_t)v->n;
        v->idx[v->n] = i;
        v->val[v->n] = x;
        v->n++;
        live++;
    }
    bucket_move(e, j, live);
    return true;
}

static int64_t row_take(elim *e, int64_t pi, int64_t j, int64_t at,
                        int64_t stamp, int64_t keep)
{
    if (e->bk[j].done || e->seen[j] == stamp)
        return keep;
    e->seen[j] = stamp;

    const jm_svec *cv = &e->col[j];
    if (e->bk[j].mapped) {
        at = e->maps[e->bk[j].map - 1][e->loc[pi]];
    } else if (at >= cv->n || cv->idx[at] != pi) {
        at = -1;
        for (int64_t q = 0; q < cv->n; q++)
            if (cv->idx[q] == pi) {
                at = q;
                break;
            }
    }
    const double aij = at >= 0 ? cv->val[at] : 0.0;
    if (aij == 0.0)
        return keep;
    e->rowcol[keep] = j;
    e->rowval[keep] = aij;
    return keep + 1;
}

static int64_t pivot_row(elim *e, int64_t pi, int64_t step)
{
    int64_t keep = 0;
    if (!e->touched[pi]) {
        for (int64_t k = e->r0[pi]; k < e->r0[pi + 1]; k++) {
            const rent *r = &e->r0e[k];
            if (e->bk[r->j].done)
                continue;
            e->rowcol[keep] = r->j;
            e->rowval[keep] = r->v;
            keep++;
        }
        return keep;
    }
    for (int64_t k = e->r0[pi]; k < e->r0[pi + 1]; k++)
        keep = row_take(e, pi, e->r0e[k].j, e->r0pos[k], step + 1, keep);
    const pat *fill = &e->row[pi];
    for (int64_t k = 0; k < fill->n; k++)
        keep = row_take(e, pi, fill->idx[k], fill->pos[k], step + 1, keep);
    return keep;
}

void jm_lu_init(jm_lu *lu)
{
    memset(lu, 0, sizeof *lu);
}

static void svecs_free(jm_svec *v, int64_t n)
{
    for (int64_t s = 0; v != nullptr && s < n; s++)
        jm_svec_free(&v[s]);
    free(v);
}

void jm_lu_free(jm_lu *lu)
{
    free(lu->uarena_idx);
    free(lu->uarena_val);
    free(lu->rarena_idx);
    free(lu->rarena_val);
    free(lu->urow);
    free(lu->ucol);
    free(lu->l_start); free(lu->l_index); free(lu->l_value);
    free(lu->u_diag);
    jm_svec_free(&lu->ft);
    free(lu->ft_source);
    free(lu->slot_at); free(lu->pos_of);
    free(lu->dead); free(lu->heap);
    free(lu->perm_row); free(lu->perm_col);
    free(lu->inv_col);
    free(lu->tmp);
    free(lu->ys);
    free(lu->inv_row);
    free(lu->cand);
    free(lu->spike);
    free(lu->spike_pat);
    free(lu->zrow);
    free(lu->mark);
    free(lu->dfs_node);
    free(lu->dfs_next);
    free(lu->pattern);
    free(lu->bits);
    free(lu->lrow_start);
    free(lu->lrow_index);
    if (lu->keep) {
        if (lu->keep->row)
            for (int64_t i = 0; i < lu->keep_dim; i++) {
                free(lu->keep->row[i].idx);
                free(lu->keep->row[i].pos);
            }
        svecs_free(lu->keep->col, lu->keep_dim);
        svecs_free(lu->keep->urow, lu->keep_dim);
        svecs_free(lu->keep->ucol, lu->keep_dim);
        free(lu->keep->row);
        free(lu->keep);
    }
    memset(lu, 0, sizeof *lu);
}

static bool grow_zeroed(void **arr, int64_t old, int64_t n, size_t elsize)
{
    char *p = jm_realloc_array(*arr, n, elsize);
    if (p == nullptr)
        return false;
    memset(p + (size_t)old * elsize, 0, (size_t)(n - old) * elsize);
    *arr = p;
    return true;
}

static bool keep_fits(jm_lu *lu, int64_t dim)
{
    const int64_t old = lu->keep_dim;
    if (dim <= old)
        return true;
    if (!grow_zeroed((void **)&lu->urow, old, dim, sizeof *lu->urow) ||
        !grow_zeroed((void **)&lu->ucol, old, dim, sizeof *lu->ucol) ||
        !grow_zeroed((void **)&lu->keep->col, old, dim,
                     sizeof *lu->keep->col) ||
        !grow_zeroed((void **)&lu->keep->urow, old, dim,
                     sizeof *lu->keep->urow) ||
        !grow_zeroed((void **)&lu->keep->ucol, old, dim,
                     sizeof *lu->keep->ucol) ||
        !grow_zeroed((void **)&lu->keep->row, old, dim,
                     sizeof *lu->keep->row))
        return false;
    lu->keep_dim = dim;
    return true;
}

static void lu_reset(jm_lu *lu, int64_t dim)
{
    if (lu->urow == nullptr || lu->ucol == nullptr || lu->keep == nullptr ||
        lu->keep->col == nullptr || lu->keep->row == nullptr ||
        lu->keep->urow == nullptr || lu->keep->ucol == nullptr ||
        !keep_fits(lu, dim)) {
        jm_lu_free(lu);
        return;
    }
    jm_svec *urow = lu->urow, *ucol = lu->ucol, ft = lu->ft;
    int64_t *ft_source = lu->ft_source, ft_source_cap = lu->ft_source_cap;
    struct jm_lu_keep *keep = lu->keep;
    const int64_t keep_dim = lu->keep_dim;
    lu->urow = nullptr;
    lu->ucol = nullptr;
    lu->ft = (jm_svec){0};
    lu->ft_source = nullptr;
    lu->keep = nullptr;
    jm_lu_free(lu);
    for (int64_t s = 0; s < keep_dim; s++) {
        urow[s] = (jm_svec){0};
        ucol[s] = (jm_svec){0};
        keep->row[s].n = 0;
    }
    ft.n = 0;
    lu->urow = urow;
    lu->ucol = ucol;
    lu->ft = ft;
    lu->ft_source = ft_source;
    lu->ft_source_cap = ft_source_cap;
    lu->keep = keep;
    lu->keep_dim = keep_dim;
}

void *jm_lu_stash(jm_lu *lu)
{
    jm_lu *spare = malloc(sizeof *spare);
    if (spare == nullptr) {
        jm_lu_free(lu);
        return nullptr;
    }
    lu_reset(lu, 0);
    if (lu->keep == nullptr) {
        free(spare);
        return nullptr;
    }
    *spare = *lu;
    memset(lu, 0, sizeof *lu);
    return spare;
}

void jm_lu_unstash(jm_lu *lu, void *spare)
{
    jm_lu_free(lu);
    *lu = *(jm_lu *)spare;
    free(spare);
}

void jm_lu_spare_free(void *spare)
{
    if (spare == nullptr)
        return;
    jm_lu_free(spare);
    free(spare);
}

static void svec_release(jm_svec *v, int64_t **idx, double **val)
{
    *idx = v->idx;
    *val = v->val;
    memset(v, 0, sizeof *v);
}

jaos_status jm_lu_factor(jm_lu *lu, int64_t dim,
    const int64_t *start, const int64_t *index, const double *value,
    double pivot_tol, jm_work *w)
{
    if (lu == nullptr || dim < 0)
        return JAOS_ERR_INVALID_INPUT;
    if (dim > 0 && (start == nullptr || index == nullptr || value == nullptr))
        return JAOS_ERR_INVALID_INPUT;
    if (!(pivot_tol > 0.0 && pivot_tol <= 1.0))
        return JAOS_ERR_INVALID_INPUT;

    double mat_max = 0.0;
    for (int64_t j = 0; j < dim; j++) {
        if (start[j] > start[j + 1])
            return JAOS_ERR_INVALID_INPUT;
        for (int64_t k = start[j]; k < start[j + 1]; k++) {
            if (index[k] < 0 || index[k] >= dim)
                return JAOS_ERR_INVALID_INPUT;
            double a = fabs(value[k]);
            if (a > mat_max)
                mat_max = a;
        }
    }
    if (dim > 0 && start[0] != 0)
        return JAOS_ERR_INVALID_INPUT;

    jm_work_add(w, JM_WORK_FACTOR);

    const double density0 = lu->ftran_density[0];
    const double density1 = lu->ftran_density[1];
    const double reach = lu->btran_reach;
    lu_reset(lu, dim);
    lu->dim = dim;
    lu->ftran_density[0] = density0;
    lu->ftran_density[1] = density1;
    lu->btran_reach = reach;

    jaos_status st = JAOS_OK;
    elim e = {0};
    e.dim = dim;

    lu->drop = mat_max > 0.0 ? mat_max * DROP_REL : TINY;
    e.drop = lu->drop;

    jm_svec lacc = {0}, uacc = {0};
    int64_t *us_start = jm_alloc_array(dim + 1, sizeof(int64_t));

    int64_t *inv_row = jm_alloc_array(dim, sizeof(int64_t));

    lu->l_start  = jm_alloc_array(dim + 1, sizeof(int64_t));
    lu->u_diag   = jm_alloc_array(dim, sizeof(double));
    if (lu->urow == nullptr) {
        lu->urow = jm_calloc_array(dim, sizeof(jm_svec));
        lu->ucol = jm_calloc_array(dim, sizeof(jm_svec));
        lu->keep_dim = dim;
    }
    if (lu->keep == nullptr && (lu->keep = calloc(1, sizeof *lu->keep))) {
        lu->keep->col = jm_calloc_array(dim, sizeof(jm_svec));
        lu->keep->row = jm_calloc_array(dim, sizeof(pat));
        lu->keep->urow = jm_calloc_array(dim, sizeof(jm_svec));
        lu->keep->ucol = jm_calloc_array(dim, sizeof(jm_svec));
    }
    lu->pos_cap  = dim + dim / 2 + 1;
    lu->slot_at  = jm_alloc_array(lu->pos_cap, sizeof(int64_t));
    lu->pos_of   = jm_alloc_array(dim, sizeof(int64_t));
    lu->dead     = jm_alloc_array(lu->pos_cap - dim, sizeof(int64_t));
    lu->heap     = jm_alloc_array(dim, sizeof(int64_t));
    lu->top      = dim;
    lu->ndead    = 0;
    lu->perm_row = jm_alloc_array(dim, sizeof(int64_t));
    lu->perm_col = jm_alloc_array(dim, sizeof(int64_t));
    lu->inv_col  = jm_alloc_array(dim, sizeof(int64_t));
    lu->tmp      = jm_alloc_array(dim, sizeof(double));
    lu->ys       = jm_calloc_array(dim, sizeof(double));
    lu->cand     = jm_alloc_array(dim, sizeof(int64_t));
    lu->spike    = jm_calloc_array(dim, sizeof(double));
    lu->spike_live = 0;
    lu->zrow     = jm_calloc_array(dim, sizeof(double));
    lu->spike_pat = jm_alloc_array(dim, sizeof(int64_t));

    lu->mark     = jm_calloc_array(dim, sizeof(int64_t));
    lu->stamp    = 0;
    lu->dfs_node = jm_alloc_array(dim, sizeof(int64_t));
    lu->dfs_next = jm_alloc_array(dim, sizeof(int64_t));
    lu->pattern  = jm_alloc_array(dim, sizeof(int64_t));
    lu->bits     = jm_calloc_array((lu->pos_cap + 63) / 64 + 1,
                                   sizeof(uint64_t));

    const int64_t nnz = dim > 0 ? start[dim] : 0;
    e.own       = lu->keep ? lu->keep->col : nullptr;
    e.row       = lu->keep ? lu->keep->row : nullptr;
    e.col_idx   = jm_alloc_array(nnz + 1, sizeof(int64_t));
    e.col_val   = jm_alloc_array(nnz + 1, sizeof(double));
    e.col       = jm_alloc_array(dim, sizeof(jm_svec));
    e.bk        = jm_calloc_array(dim, sizeof(bcol));
    e.bhead     = jm_alloc_array(dim + 1, sizeof(int64_t));
    e.r0        = jm_calloc_array(dim + 2, sizeof(int64_t));
    e.r0e       = jm_alloc_array(nnz + 1, sizeof(rent));
    e.r0pos     = jm_alloc_array(nnz + 1, sizeof(int64_t));
    e.row_cnt   = jm_calloc_array(dim, sizeof(int64_t));
    e.row_done  = jm_calloc_array(dim + 1, sizeof(bool));
    e.touched   = jm_calloc_array(dim, sizeof(bool));
    e.mult_of   = jm_calloc_array(dim, sizeof(double));
    e.mult_set  = jm_calloc_array(dim, sizeof(bool));
    e.hit       = jm_calloc_array(dim, sizeof(uint32_t));
    e.piv_row   = jm_alloc_array(dim, sizeof(int64_t));
    e.piv_mult  = jm_alloc_array(dim, sizeof(double));
    e.fill      = jm_alloc_array(dim, sizeof(int64_t));
    e.seen      = jm_calloc_array(dim, sizeof(int64_t));
    e.rowcol    = jm_alloc_array(dim, sizeof(int64_t));
    e.rowval    = jm_alloc_array(dim, sizeof(double));

    if (!us_start || !inv_row || !lu->l_start || !lu->u_diag || !lu->urow ||
        !lu->ucol || !lu->slot_at || !lu->pos_of || !lu->dead ||
        !lu->heap || !lu->perm_row ||
        !lu->perm_col || !lu->inv_col || !lu->tmp || !lu->ys || !lu->cand ||
        !lu->spike || !lu->zrow || !lu->spike_pat ||
        !lu->mark || !lu->dfs_node || !lu->dfs_next || !lu->pattern ||
        !lu->bits ||
        !e.own || !e.row || !lu->keep->urow || !lu->keep->ucol ||
        !e.col_idx || !e.col_val || !e.col || !e.bk || !e.bhead || !e.r0 ||
        !e.r0e || !e.r0pos || !e.row_cnt || !e.row_done || !e.touched ||
        !e.mult_of || !e.mult_set || !e.hit || !e.piv_row || !e.piv_mult ||
        !e.fill || !e.seen || !e.rowcol || !e.rowval) {
        st = JAOS_ERR_OUT_OF_MEMORY;
        goto done;
    }

    for (int64_t i = 0; i < dim; i++) {
        inv_row[i] = -1;
        lu->inv_col[i] = -1;
    }
    for (int64_t c = 0; c <= dim; c++)
        e.bhead[c] = -1;
    e.row_done[dim] = true;

    int64_t at = 0;
    for (int64_t j = 0; j < dim; j++) {
        const int64_t from = at;
        for (int64_t k = start[j]; k < start[j + 1]; k++) {
            if (fabs(value[k]) <= e.drop)
                continue;
            e.col_idx[at] = index[k];
            e.col_val[at] = value[k];
            at++;
            e.row_cnt[index[k]]++;
        }
        e.col[j] = (jm_svec){ .idx = e.col_idx + from, .val = e.col_val + from,
                              .n = at - from, .cap = at - from };
        e.bk[j].cnt = at - from;
    }
    for (int64_t i = 0; i < dim; i++)
        e.r0[i + 2] = e.r0[i + 1] + e.row_cnt[i];
    for (int64_t j = 0; j < dim; j++)
        for (int64_t k = 0; k < e.col[j].n; k++) {
            const int64_t q = e.r0[e.col[j].idx[k] + 1]++;
            e.r0e[q] = (rent){ .j = j, .v = e.col[j].val[k] };
            e.r0pos[q] = k;
        }
    for (int64_t j = 0; j < dim; j++)
        bucket_insert(&e, j);

    uint32_t cst = 0;
    for (int64_t step = 0; step < dim; step++) {
        int64_t pi, pj;
        double pv;
        bool alone;
        if (!find_pivot(&e, pivot_tol, &pi, &pj, &pv, &alone))
            break;

        lu->perm_row[step] = pi;
        lu->perm_col[step] = pj;
        inv_row[pi] = step;
        lu->inv_col[pj] = step;
        lu->u_diag[step] = pv;

        e.piv_n = 0;
        lu->l_start[step] = lacc.n;
        if (!alone) {
            const jm_svec *pcol = &e.col[pj];
            for (int64_t k = 0; k < pcol->n; k++) {
                int64_t i = pcol->idx[k];
                if (i == pi || e.row_done[i])
                    continue;
                double mult = pcol->val[k] / pv;
                if (mult == 0.0)
                    continue;
                if (!jm_svec_push(&lacc, i, mult)) {
                    st = JAOS_ERR_OUT_OF_MEMORY;
                    goto done;
                }
                e.piv_row[e.piv_n] = i;
                e.piv_mult[e.piv_n] = mult;
                e.piv_n++;
            }
        }
        lu->l_start[step + 1] = lacc.n;

        e.bk[pj].done = true;
        bucket_remove(&e, pj);

        const int64_t nrow = pivot_row(&e, pi, step);

        e.row_done[pi] = true;
        for (int64_t k = 0; !alone && k < e.col[pj].n; k++) {
            int64_t i = e.col[pj].idx[k];
            if (!e.row_done[i])
                e.row_cnt[i]--;
        }

        for (int64_t k = 0; nrow > 0 && k < e.piv_n; k++) {
            e.mult_of[e.piv_row[k]] = e.piv_mult[k];
            e.mult_set[e.piv_row[k]] = true;
            e.touched[e.piv_row[k]] = true;
        }

        us_start[step] = uacc.n;
        for (int64_t rk = 0; rk < nrow; rk++) {
            int64_t j = e.rowcol[rk];
            jm_svec *cv = &e.col[j];
            double urow = e.rowval[rk];

            if (!jm_svec_push(&uacc, j, urow)) {
                st = JAOS_ERR_OUT_OF_MEMORY;
                goto done;
            }

            if (e.piv_n == 0) {
                bucket_move(&e, j, e.bk[j].cnt - 1);
                continue;
            }

            const bool dense = LU_DENSE_PASS * e.piv_n >= cv->n;
            if (!dense && cv->n >= LU_MAP_MIN && map_ready(&e, j)) {
                if (!map_update(&e, j, urow)) {
                    st = JAOS_ERR_OUT_OF_MEMORY;
                    goto done;
                }
                jm_work_add(w, e.piv_n * JM_WORK_ELIMINATED);
                continue;
            }
            e.bk[j].mapped = false;

            if (++cst == 0) {
                memset(e.hit, 0, (size_t)dim * sizeof *e.hit);
                cst = 1;
            }
            int64_t found;
            int64_t keep = col_update(cv->idx, cv->val, cv->n, e.row_done,
                                      e.mult_set, e.mult_of, urow, dense,
                                      e.drop, e.row_cnt, e.hit, cst, &found);

            if (found < e.piv_n) {
                cv->n = keep;
                if (!view_room(cv, &e.own[j], keep + e.piv_n - found)) {
                    st = JAOS_ERR_OUT_OF_MEMORY;
                    goto done;
                }
                for (int64_t k = 0; k < keep; k++)
                    e.hit[cv->idx[k]] = cst;
                for (int64_t k = 0; k < e.piv_n; k++) {
                    int64_t i = e.piv_row[k];
                    if (e.hit[i] == cst)
                        continue;
                    double v = -(e.piv_mult[k] * urow);
                    if (!pat_push(&e.row[i], j, keep)) {
                        st = JAOS_ERR_OUT_OF_MEMORY;
                        goto done;
                    }
                    e.row_cnt[i]++;
                    if (fabs(v) <= e.drop) {
                        e.row_cnt[i]--;
                        continue;
                    }
                    cv->idx[keep] = i;
                    cv->val[keep] = v;
                    keep++;
                }
            }

            jm_work_add(w, e.piv_n * JM_WORK_ELIMINATED);

            cv->n = keep;
            bucket_move(&e, j, keep);
        }
        us_start[step + 1] = uacc.n;

        for (int64_t k = 0; nrow > 0 && k < e.piv_n; k++) {
            e.mult_of[e.piv_row[k]] = 0.0;
            e.mult_set[e.piv_row[k]] = false;
        }

        lu->rank = step + 1;
    }

    for (int64_t step = lu->rank; step < dim; step++) {
        lu->l_start[step] = lacc.n;
        lu->l_start[step + 1] = lacc.n;
        us_start[step] = uacc.n;
        us_start[step + 1] = uacc.n;
        lu->u_diag[step] = 0.0;
        lu->perm_row[step] = -1;
        lu->perm_col[step] = -1;
    }

    for (int64_t s = 0; s < dim; s++) {
        lu->slot_at[s] = s;
        lu->pos_of[s] = s;
    }

    if (lu->rank == dim) {

        for (int64_t k = 0; k < lacc.n; k++) {
            assert(inv_row[lacc.idx[k]] >= 0);
            lacc.idx[k] = inv_row[lacc.idx[k]];
        }
        const int64_t unnz = uacc.n;
        svec_release(&uacc, &lu->rarena_idx, &lu->rarena_val);
        int64_t *ustart = jm_calloc_array(dim + 1, sizeof *ustart);
        lu->uarena_idx = jm_alloc_array(unnz + 1, sizeof *lu->uarena_idx);
        lu->uarena_val = jm_alloc_array(unnz + 1, sizeof *lu->uarena_val);
        if (ustart == nullptr || lu->uarena_idx == nullptr ||
            lu->uarena_val == nullptr) {
            free(ustart);
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        for (int64_t k = 0; k < unnz; k++) {
            const int64_t c = lu->inv_col[lu->rarena_idx[k]];
            assert(c >= 0);
            lu->rarena_idx[k] = c;
            ustart[c]++;
        }
        int64_t off = 0;
        for (int64_t c = dim - 1; c >= 0; c--) {
            const int64_t cnt = ustart[c];
            if (cnt > 0)
                lu->ucol[c] = (jm_svec){ .idx = lu->uarena_idx + off,
                                         .val = lu->uarena_val + off,
                                         .n = cnt, .cap = cnt };
            ustart[c] = off;
            off += cnt;
        }
        for (int64_t s = 0; s < dim; s++) {
            const int64_t from = us_start[s], n = us_start[s + 1] - from;
            if (n > 0)
                lu->urow[s] = (jm_svec){ .idx = lu->rarena_idx + from,
                                         .val = lu->rarena_val + from,
                                         .n = n, .cap = n };
            for (int64_t k = from; k < from + n; k++) {
                const int64_t q = ustart[lu->rarena_idx[k]]++;
                lu->uarena_idx[q] = s;
                lu->uarena_val[q] = lu->rarena_val[k];
            }
        }
        free(ustart);
    }

    svec_release(&lacc, &lu->l_index, &lu->l_value);

    if (lu->rank == dim && dim > 0) {
        const int64_t lnnz = lu->l_start[dim];
        lu->lrow_start = jm_calloc_array(dim + 1, sizeof(int64_t));
        lu->lrow_index = jm_alloc_array(lnnz > 0 ? lnnz : 1,
                                        sizeof(int64_t));
        if (lu->lrow_start == nullptr || lu->lrow_index == nullptr) {
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto done;
        }
        for (int64_t p = 0; p < lnnz; p++)
            lu->lrow_start[lu->l_index[p] + 1]++;
        for (int64_t t = 0; t < dim; t++)
            lu->lrow_start[t + 1] += lu->lrow_start[t];
        for (int64_t s = 0; s < dim; s++)
            for (int64_t p = lu->l_start[s]; p < lu->l_start[s + 1]; p++)
                lu->lrow_index[lu->lrow_start[lu->l_index[p]]++] = s;

        for (int64_t t = dim; t > 0; t--)
            lu->lrow_start[t] = lu->lrow_start[t - 1];
        lu->lrow_start[0] = 0;
    }

done:
    free(us_start);
    if (st == JAOS_OK)
        lu->inv_row = inv_row;
    else
        free(inv_row);
    jm_svec_free(&lacc);
    jm_svec_free(&uacc);
    elim_free(&e);
    if (st != JAOS_OK)
        jm_lu_free(lu);
    return st;
}

#ifndef JAOS_FTRAN_HYPER_DEN
#define JAOS_FTRAN_HYPER_DEN 10
#endif
constexpr int64_t FTRAN_HYPER_DEN = JAOS_FTRAN_HYPER_DEN;

constexpr double BTRAN_FULL = 0.5;
constexpr double FTRAN_DENSITY_KEEP = 0.9;

static int64_t pos_rank(const jm_lu *lu, int64_t p)
{
    int64_t below = 0;
    for (int64_t k = 0; k < lu->ndead; k++)
        below += lu->dead[k] < p;
    return p - below;
}

static int64_t ftran_prefix(const jm_lu *lu, const double *b, double *y,
                            jm_work *w)
{
    const int64_t n = lu->dim;
    int64_t nz = 0;

    for (int64_t s = 0; s < n; s++)
        y[s] = b[lu->perm_row[s]];

    for (int64_t s = 0; s < n; s++) {
        double ys = y[s];
        if (ys == 0.0)
            continue;
        for (int64_t p = lu->l_start[s]; p < lu->l_start[s + 1]; p++)
            y[lu->l_index[p]] -= lu->l_value[p] * ys;
        jm_work_add(w, (lu->l_start[s + 1] - lu->l_start[s]) * JM_WORK_NONZERO);
        nz++;
    }

    for (int64_t k = 0; k < lu->ft.n; k++)
        y[lu->ft.idx[k]] -= lu->ft.val[k] * y[lu->ft_source[k]];
    jm_work_add(w, lu->ft.n * JM_WORK_NONZERO);
    return nz;
}

static int64_t ftran_prefix_in(jm_lu *lu, const double *b, const int64_t *in,
                               int64_t nin, double *y, jm_work *w)
{
    const int64_t n = lu->dim, nwords = (n + 63) / 64;
    uint64_t *const bits = lu->bits;
    memset(y, 0, (size_t)n * sizeof *y);
    for (int64_t k = 0; k < nin; k++) {
        const int64_t s = lu->inv_row[in[k]];
        y[s] = b[in[k]];
        bits[s >> 6] |= UINT64_C(1) << (s & 63);
    }

    const int64_t stamp = ++lu->stamp;
    int64_t np = 0, edges = 0;
    for (int64_t wd = 0; wd < nwords; wd++) {
        while (bits[wd] != 0) {
            const int64_t s = (wd << 6) + __builtin_ctzll(bits[wd]);
            bits[wd] &= bits[wd] - 1;
            lu->mark[s] = stamp;
            lu->pattern[np++] = s;
            const double ys = y[s];
            if (ys == 0.0)
                continue;
            for (int64_t p = lu->l_start[s]; p < lu->l_start[s + 1]; p++) {
                const int64_t t = lu->l_index[p];
                y[t] -= lu->l_value[p] * ys;
                bits[t >> 6] |= UINT64_C(1) << (t & 63);
            }
            edges += lu->l_start[s + 1] - lu->l_start[s];
        }
    }
    jm_work_add(w, edges * JM_WORK_NONZERO);

    for (int64_t k = 0; k < lu->ft.n; k++) {
        const int64_t t = lu->ft.idx[k];
        y[t] -= lu->ft.val[k] * y[lu->ft_source[k]];
        if (y[t] != 0.0 && lu->mark[t] != stamp) {
            lu->mark[t] = stamp;
            lu->pattern[np++] = t;
        }
    }
    jm_work_add(w, lu->ft.n * JM_WORK_NONZERO);
    return np;
}

void jm_lu_ftran(jm_lu *lu, double *x, jm_work *w)
{
    jm_lu_ftran_sparse(lu, x, w, nullptr, nullptr);
}

static int64_t ftran_reach(jm_lu *lu, int64_t n_in, bool through_u,
                           jm_work *w)
{
    int64_t n_out = n_in, sp = 0, edges = 0;

    lu->stamp++;
    assert(lu->stamp > 0);
    for (int64_t k = 0; k < n_in; k++) {
        const int64_t s = lu->pattern[k];
        lu->mark[s] = lu->stamp;
        lu->dfs_node[sp++] = s;
    }
    while (sp > 0) {
        const int64_t t = lu->dfs_node[--sp];
        if (through_u) {
            const jm_svec *col = &lu->ucol[t];
            for (int64_t p = 0; p < col->n; p++) {
                const int64_t c = col->idx[p];
                edges++;
                if (lu->mark[c] != lu->stamp) {
                    lu->mark[c] = lu->stamp;
                    lu->pattern[n_out++] = c;
                    lu->dfs_node[sp++] = c;
                }
            }
        } else {
            for (int64_t p = lu->l_start[t]; p < lu->l_start[t + 1]; p++) {
                const int64_t c = lu->l_index[p];
                edges++;
                if (lu->mark[c] != lu->stamp) {
                    lu->mark[c] = lu->stamp;
                    lu->pattern[n_out++] = c;
                    lu->dfs_node[sp++] = c;
                }
            }
        }
    }
    jm_work_add(w, edges * JM_WORK_NONZERO);
    assert(n_out <= lu->dim);
    return n_out;
}

static void ftran_u_dense(jm_lu *lu, double *y, jm_work *w)
{
    int64_t edges = 0;
    for (int64_t k = lu->top - 1; k >= 0; k--) {
        const int64_t s = lu->slot_at[k];
        if (s < 0)
            continue;
        const double z = y[s] / lu->u_diag[s];
        y[s] = z;
        if (z == 0.0)
            continue;
        const jm_svec *col = &lu->ucol[s];
        for (int64_t p = 0; p < col->n; p++)
            y[col->idx[p]] -= col->val[p] * z;
        edges += col->n;
    }
    jm_work_add(w, edges * JM_WORK_NONZERO);
}

static int64_t ftran_scatter_all(const jm_lu *lu, const double *y,
                                 double *x, int64_t *pat, int64_t *npat)
{
    int64_t k = 0;
    for (int64_t s = 0; s < lu->dim; s++) {
        const double v = y[s];
        const int64_t row = lu->perm_col[s];
        x[row] = v;
        if (pat != nullptr)
            pat[k] = row;
        k += v != 0.0;
    }
    if (npat != nullptr)
        *npat = k;
    return k;
}

static void keep_spike(jm_lu *lu, const double *y, int64_t units,
                       const int64_t *pat, int64_t npat)
{
    memcpy(lu->spike, y, (size_t)lu->dim * sizeof *y);
    lu->spike_live = -1;
    lu->spike_work = units;
    lu->spike_kept = true;
    lu->nspike = -1;
    if (pat != nullptr) {
        memcpy(lu->spike_pat, pat, (size_t)npat * sizeof *pat);
        int64_t words = 0;
        lu->nspike = jm_pattern_order(npat, lu->spike_pat, lu->bits, lu->dim,
                                      &words);
    }
}

static void keep_spike_in(jm_lu *lu, const double *y, int64_t units,
                          const int64_t *pat, int64_t npat)
{
    if (lu->spike_live < 0)
        memset(lu->spike, 0, (size_t)lu->dim * sizeof *lu->spike);
    else
        for (int64_t k = 0; k < lu->spike_live; k++)
            lu->spike[lu->spike_pat[k]] = 0.0;
    for (int64_t k = 0; k < npat; k++)
        lu->spike[pat[k]] = y[pat[k]];
    lu->spike_work = units;
    lu->spike_kept = true;
    memcpy(lu->spike_pat, pat, (size_t)npat * sizeof *pat);
    int64_t words = 0;
    lu->nspike = jm_pattern_order(npat, lu->spike_pat, lu->bits, lu->dim,
                                  &words);
    lu->spike_live = lu->nspike;
}

static void ftran_any(jm_lu *lu, double *x, jm_work *w, int64_t *pat,
                      int64_t *npat, bool keep, int cls, const int64_t *in,
                      int64_t nin, int64_t *wrote, int64_t *nwrote)
{
    const int64_t n = lu->dim;

    if (keep)
        lu->spike_kept = false;
    if (npat != nullptr)
        *npat = 0;
    if (nwrote != nullptr)
        *nwrote = -1;
    if (lu->rank != n || n == 0)
        return;

    const bool hyper = lu->ftran_density[cls] * FTRAN_HYPER_DEN < 1.0;
    int64_t nz = 0;
    jm_work pw = {0};
    double *y = in != nullptr && hyper ? lu->ys : lu->tmp;

    if (!hyper) {
        const int64_t few = n / FTRAN_HYPER_DEN;
        if (in != nullptr && nin < few && lu->prefix_nz[cls] < few) {
            const int64_t np = ftran_prefix_in(lu, x, in, nin, y, &pw);
            lu->prefix_nz[cls] = np;
            if (keep)
                keep_spike_in(lu, y, pw.units, lu->pattern, np);
        } else {
            lu->prefix_nz[cls] = ftran_prefix(lu, x, y, &pw);
            if (keep)
                keep_spike(lu, y, pw.units, nullptr, -1);
        }
        jm_work_add(w, pw.units);
        ftran_u_dense(lu, y, w);
        nz = ftran_scatter_all(lu, y, x, pat, npat);
    } else {
        int64_t nroot = 0;
        if (in == nullptr) {
            for (int64_t s = 0; s < n; s++) {
                const int64_t row = lu->perm_row[s];
                const double v = x[row];
                y[s] = v;
                if (v != 0.0) {
                    lu->pattern[nroot++] = s;
                    x[row] = 0.0;
                }
            }
        } else {
            for (int64_t k = 0; k < nin; k++) {
                const int64_t row = in[k];
                const double v = x[row];
                if (v != 0.0) {
                    const int64_t s = lu->inv_row[row];
                    y[s] = v;
                    lu->pattern[nroot++] = s;
                    x[row] = 0.0;
                }
            }
        }

        int64_t words = 0;
        int64_t nl = ftran_reach(lu, nroot, false, w);
        nl = jm_pattern_order(nl, lu->pattern, lu->bits, n, &words);
        jm_work_add(w, (nl + words) * JM_WORK_NONZERO);
        for (int64_t k = 0; k < nl; k++) {
            const int64_t s = lu->pattern[k];
            const double ys = y[s];
            if (ys == 0.0)
                continue;
            for (int64_t p = lu->l_start[s]; p < lu->l_start[s + 1]; p++)
                y[lu->l_index[p]] -= lu->l_value[p] * ys;
            jm_work_add(&pw, (lu->l_start[s + 1] - lu->l_start[s]) *
                             JM_WORK_NONZERO);
        }

        for (int64_t k = 0; k < lu->ft.n; k++) {
            const int64_t t = lu->ft.idx[k];
            y[t] -= lu->ft.val[k] * y[lu->ft_source[k]];
            if (lu->mark[t] != lu->stamp) {
                lu->mark[t] = lu->stamp;
                lu->pattern[nl++] = t;
            }
        }
        jm_work_add(&pw, lu->ft.n * JM_WORK_NONZERO);
        jm_work_add(w, pw.units);
        if (keep) {
            if (in == nullptr)
                keep_spike(lu, y, pw.units, lu->pattern, nl);
            else
                keep_spike_in(lu, y, pw.units, lu->pattern, nl);
        }

        if (nl * FTRAN_HYPER_DEN >= n) {
            ftran_u_dense(lu, y, w);
            nz = ftran_scatter_all(lu, y, x, pat, npat);
            if (in != nullptr)
                memset(y, 0, (size_t)n * sizeof *y);
        } else {
            int64_t nu = ftran_reach(lu, nl, true, w);
            for (int64_t k = 0; k < nu; k++)
                lu->dfs_next[k] = lu->pos_of[lu->pattern[k]];
            nu = jm_pattern_order(nu, lu->dfs_next, lu->bits, lu->top,
                                  &words);
            if (lu->ndead > 0 && nu > 0)
                words = (pos_rank(lu, lu->dfs_next[nu - 1]) >> 6) -
                        (pos_rank(lu, lu->dfs_next[0]) >> 6) + 1;
            jm_work_add(w, (nu + words) * JM_WORK_NONZERO);
            for (int64_t k = nu - 1; k >= 0; k--) {
                const int64_t s = lu->slot_at[lu->dfs_next[k]];
                const double z = y[s] / lu->u_diag[s];
                y[s] = z;
                if (z == 0.0)
                    continue;
                const jm_svec *col = &lu->ucol[s];
                for (int64_t p = 0; p < col->n; p++)
                    y[col->idx[p]] -= col->val[p] * z;
                jm_work_add(w, col->n * JM_WORK_NONZERO);
            }

            for (int64_t t = 0; t < nu; t++) {
                const int64_t s = lu->slot_at[lu->dfs_next[t]];
                const double v = y[s];
                const int64_t row = lu->perm_col[s];
                x[row] = v;
                if (v != 0.0) {
                    if (pat != nullptr)
                        pat[nz] = row;
                    nz++;
                }
            }
            if (npat != nullptr)
                *npat = nz;
            if (in != nullptr) {
                for (int64_t t = 0; t < nu; t++) {
                    const int64_t s = lu->slot_at[lu->dfs_next[t]];
                    y[s] = 0.0;
                    if (wrote != nullptr)
                        wrote[t] = lu->perm_col[s];
                }
                if (nwrote != nullptr)
                    *nwrote = nu;
            }
        }
    }

    lu->ftran_density[cls] = FTRAN_DENSITY_KEEP * lu->ftran_density[cls] +
                             (1.0 - FTRAN_DENSITY_KEEP) *
                                 ((double)nz / (double)n);
}

void jm_lu_ftran_sparse(jm_lu *lu, double *x, jm_work *w,
                        int64_t *pat, int64_t *npat)
{
    ftran_any(lu, x, w, pat, npat, false, pat != nullptr, nullptr, 0,
              nullptr, nullptr);
}

void jm_lu_ftran_keep(jm_lu *lu, double *x, jm_work *w,
                      int64_t *pat, int64_t *npat)
{
    ftran_any(lu, x, w, pat, npat, true, pat != nullptr, nullptr, 0,
              nullptr, nullptr);
}

void jm_lu_ftran_in(jm_lu *lu, double *x, const int64_t *in, int64_t nin,
                    int cls, bool keep, jm_work *w, int64_t *pat,
                    int64_t *npat, int64_t *wrote, int64_t *nwrote)
{
    ftran_any(lu, x, w, pat, npat, keep, cls, in, nin, wrote, nwrote);
}

static int64_t btran_u_pattern(jm_lu *lu, const double *y,
                               const int64_t *roots, int64_t nroots,
                               jm_work *w)
{
    const int64_t n = lu->dim;
    int64_t top = n;
    int64_t edges = 0;

    lu->stamp++;

    assert(lu->stamp > 0);
    const int64_t nr = roots != nullptr ? nroots : n;
    for (int64_t kr = 0; kr < nr; kr++) {
        const int64_t root = roots != nullptr ? roots[kr] : kr;
        if (y[root] == 0.0 || lu->mark[root] == lu->stamp)
            continue;

        lu->mark[root] = lu->stamp;
        lu->dfs_node[0] = root;
        lu->dfs_next[0] = 0;
        int64_t sp = 1;

        while (sp > 0) {
            const int64_t t = lu->dfs_node[sp - 1];
            const jm_svec *row = &lu->urow[t];
            int64_t i = lu->dfs_next[sp - 1];
            bool descended = false;

            while (i < row->n) {
                const int64_t c = row->idx[i];
                i++;
                edges++;
                if (lu->mark[c] != lu->stamp) {
                    lu->mark[c] = lu->stamp;
                    lu->dfs_next[sp - 1] = i;
                    lu->dfs_node[sp] = c;
                    lu->dfs_next[sp] = 0;
                    sp++;
                    descended = true;
                    break;
                }
            }
            if (!descended) {
                lu->dfs_next[sp - 1] = i;
                sp--;
                lu->pattern[--top] = t;
            }
        }
    }

    jm_work_add(w, edges * JM_WORK_NONZERO);

    assert(top >= 0);
    return top;
}

static int64_t btran_l_pattern(jm_lu *lu, const double *y,
                               const int64_t *roots, int64_t nroots,
                               jm_work *w)
{
    const int64_t n = lu->dim;
    int64_t top = n;
    int64_t edges = 0;

    lu->stamp++;
    assert(lu->stamp > 0);
    const int64_t nr = roots != nullptr ? nroots : n;
    for (int64_t kr = 0; kr < nr; kr++) {
        const int64_t root = roots != nullptr ? roots[kr] : kr;
        if (y[root] == 0.0 || lu->mark[root] == lu->stamp)
            continue;

        lu->mark[root] = lu->stamp;
        lu->dfs_node[0] = root;
        lu->dfs_next[0] = 0;
        int64_t sp = 1;

        while (sp > 0) {
            const int64_t t = lu->dfs_node[sp - 1];
            const int64_t re = lu->lrow_start[t + 1];
            int64_t p = lu->lrow_start[t] + lu->dfs_next[sp - 1];
            bool descended = false;

            while (p < re) {
                const int64_t c = lu->lrow_index[p];
                p++;
                edges++;
                if (lu->mark[c] != lu->stamp) {
                    lu->mark[c] = lu->stamp;
                    lu->dfs_next[sp - 1] = p - lu->lrow_start[t];
                    lu->dfs_node[sp] = c;
                    lu->dfs_next[sp] = 0;
                    sp++;
                    descended = true;
                    break;
                }
            }
            if (!descended) {
                lu->dfs_next[sp - 1] = p - lu->lrow_start[t];
                sp--;
                lu->pattern[--top] = t;
            }
        }
    }

    jm_work_add(w, edges * JM_WORK_NONZERO);
    assert(top >= 0);
    return top;
}

void jm_lu_btran(jm_lu *lu, double *x, jm_work *w)
{
    jm_lu_btran_sparse(lu, x, w, nullptr, nullptr);
}

void jm_lu_btran_sparse(jm_lu *lu, double *x, jm_work *w,
                        int64_t *pat, int64_t *npat)
{
    const int64_t n = lu->dim;
    double *y = lu->tmp;

    if (npat != nullptr)
        *npat = 0;
    if (lu->rank != n)
        return;

    for (int64_t s = 0; s < n; s++)
        y[s] = x[lu->perm_col[s]];

    const int64_t first = btran_u_pattern(lu, y, nullptr, 0, w);
    for (int64_t k = first; k < n; k++) {
        int64_t s = lu->pattern[k];
        const jm_svec *col = &lu->ucol[s];
        double sum = y[s];
        for (int64_t p = 0; p < col->n; p++)
            sum -= col->val[p] * y[col->idx[p]];
        y[s] = sum / lu->u_diag[s];
        jm_work_add(w, col->n * JM_WORK_NONZERO);
    }

    for (int64_t k = lu->ft.n - 1; k >= 0; k--)
        y[lu->ft_source[k]] -= lu->ft.val[k] * y[lu->ft.idx[k]];
    jm_work_add(w, lu->ft.n * JM_WORK_NONZERO);

    const int64_t lfirst = btran_l_pattern(lu, y, nullptr, 0, w);
    for (int64_t k = lfirst; k < n; k++) {
        const int64_t s = lu->pattern[k];
        double sum = y[s];
        for (int64_t p = lu->l_start[s]; p < lu->l_start[s + 1]; p++)
            sum -= lu->l_value[p] * y[lu->l_index[p]];
        y[s] = sum;
        jm_work_add(w, (lu->l_start[s + 1] - lu->l_start[s]) * JM_WORK_NONZERO);
    }

    if (pat == nullptr) {
        for (int64_t s = 0; s < n; s++)
            x[lu->perm_row[s]] = y[s];
        return;
    }
    int64_t k = 0;
    for (int64_t s = 0; s < n; s++) {
        const double v = y[s];
        const int64_t row = lu->perm_row[s];
        x[row] = v;
        if (v != 0.0)
            pat[k++] = row;
    }
    *npat = k;
}

static int64_t btran_full(jm_lu *lu, double *x, double *y, jm_work *w,
                          int64_t *pat, int64_t *npat)
{
    const int64_t n = lu->dim;
    int64_t *const live = lu->dfs_next;
    int64_t edges = 0, reached = 0, k = 0;
    for (int64_t j = 0; j < lu->top; j++) {
        const int64_t s = lu->slot_at[j];
        if (s < 0)
            continue;
        const jm_svec *col = &lu->ucol[s];
        double sum = y[s];
        int64_t hit = sum != 0.0;
        for (int64_t p = 0; p < col->n; p++) {
            sum -= col->val[p] * y[col->idx[p]];
            hit |= live[col->idx[p]];
        }
        live[s] = hit;
        if (hit) {
            y[s] = sum / lu->u_diag[s];
            edges += col->n + lu->urow[s].n;
        }
    }

    for (int64_t t = lu->ft.n - 1; t >= 0; t--)
        y[lu->ft_source[t]] -= lu->ft.val[t] * y[lu->ft.idx[t]];
    edges += lu->ft.n;

    for (int64_t s = n - 1; s >= 0; s--) {
        double sum = y[s];
        int64_t hit = sum != 0.0;
        for (int64_t p = lu->l_start[s]; p < lu->l_start[s + 1]; p++) {
            sum -= lu->l_value[p] * y[lu->l_index[p]];
            hit |= live[lu->l_index[p]];
        }
        live[s] = hit;
        y[s] = sum;
        if (hit) {
            edges += lu->l_start[s + 1] - lu->l_start[s] +
                     lu->lrow_start[s + 1] - lu->lrow_start[s];
            reached++;
        }
    }
    jm_work_add(w, edges * JM_WORK_NONZERO);

    for (int64_t s = 0; s < n; s++) {
        const double v = y[s];
        const int64_t row = lu->perm_row[s];
        y[s] = 0.0;
        x[row] = v;
        if (pat != nullptr)
            pat[k] = row;
        k += v != 0.0;
    }
    if (npat != nullptr)
        *npat = k;
    return reached;
}

static void btran_seen(jm_lu *lu, int64_t reached)
{
    lu->btran_reach = FTRAN_DENSITY_KEEP * lu->btran_reach +
                      (1.0 - FTRAN_DENSITY_KEEP) *
                          ((double)reached / (double)lu->dim);
}

void jm_lu_btran_in(jm_lu *lu, double *x, const int64_t *in, int64_t nin,
                    jm_work *w, int64_t *pat, int64_t *npat, int64_t *wrote,
                    int64_t *nwrote)
{
    const int64_t n = lu->dim;
    double *y = lu->ys;

    if (npat != nullptr)
        *npat = 0;
    if (nwrote != nullptr)
        *nwrote = -1;
    if (lu->rank != n)
        return;

    int64_t nroot = 0;
    for (int64_t k = 0; k < nin; k++) {
        const int64_t row = in[k];
        const double v = x[row];
        x[row] = 0.0;
        if (v != 0.0) {
            const int64_t s = lu->inv_col[row];
            if (y[s] == 0.0)
                lu->cand[nroot++] = s;
            y[s] = v;
        }
    }

    if (wrote == nullptr && lu->btran_reach > BTRAN_FULL) {
        btran_seen(lu, btran_full(lu, x, y, w, pat, npat));
        return;
    }

    const int64_t first = btran_u_pattern(lu, y, lu->cand, nroot, w);
    for (int64_t k = first; k < n; k++) {
        int64_t s = lu->pattern[k];
        const jm_svec *col = &lu->ucol[s];
        double sum = y[s];
        for (int64_t p = 0; p < col->n; p++)
            sum -= col->val[p] * y[col->idx[p]];
        y[s] = sum / lu->u_diag[s];
        jm_work_add(w, col->n * JM_WORK_NONZERO);
    }

    for (int64_t k = lu->ft.n - 1; k >= 0; k--)
        y[lu->ft_source[k]] -= lu->ft.val[k] * y[lu->ft.idx[k]];
    jm_work_add(w, lu->ft.n * JM_WORK_NONZERO);

    const int64_t stamp = ++lu->stamp;
    int64_t nc = 0;
    for (int64_t k = first; k < n; k++) {
        const int64_t s = lu->pattern[k];
        lu->mark[s] = stamp;
        lu->cand[nc++] = s;
    }
    for (int64_t k = 0; k < lu->ft.n; k++) {
        const int64_t s = lu->ft_source[k];
        if (lu->mark[s] != stamp) {
            lu->mark[s] = stamp;
            lu->cand[nc++] = s;
        }
    }

    const int64_t lfirst = btran_l_pattern(lu, y, lu->cand, nc, w);
    btran_seen(lu, n - lfirst);
    for (int64_t k = lfirst; k < n; k++) {
        const int64_t s = lu->pattern[k];
        double sum = y[s];
        for (int64_t p = lu->l_start[s]; p < lu->l_start[s + 1]; p++)
            sum -= lu->l_value[p] * y[lu->l_index[p]];
        y[s] = sum;
        jm_work_add(w, (lu->l_start[s + 1] - lu->l_start[s]) * JM_WORK_NONZERO);
    }

    const int64_t stamp2 = ++lu->stamp;
    int64_t k = 0, nw = 0;
    for (int64_t t = 0; t < nc + (n - lfirst); t++) {
        const int64_t s = t < nc ? lu->cand[t] : lu->pattern[lfirst + t - nc];
        if (lu->mark[s] == stamp2)
            continue;
        lu->mark[s] = stamp2;
        const double v = y[s];
        y[s] = 0.0;
        const int64_t row = lu->perm_row[s];
        x[row] = v;
        if (wrote != nullptr)
            wrote[nw] = row;
        nw++;
        if (v != 0.0 && pat != nullptr)
            pat[k] = row;
        if (v != 0.0)
            k++;
    }
    if (npat != nullptr)
        *npat = k;
    if (nwrote != nullptr)
        *nwrote = nw;
}

static bool pos_grow(jm_lu *lu)
{
    const int64_t cap = lu->pos_cap + lu->pos_cap / 2 + 1;
    int64_t *slot = jm_realloc_array(lu->slot_at, cap, sizeof *slot);
    if (slot == nullptr)
        return false;
    lu->slot_at = slot;
    int64_t *dead = jm_realloc_array(lu->dead, cap - lu->dim, sizeof *dead);
    if (dead == nullptr)
        return false;
    lu->dead = dead;
    const int64_t old_words = (lu->pos_cap + 63) / 64 + 1;
    const int64_t words = (cap + 63) / 64 + 1;
    uint64_t *bits = jm_realloc_array(lu->bits, words, sizeof *bits);
    if (bits == nullptr)
        return false;
    memset(bits + old_words, 0, (size_t)(words - old_words) * sizeof *bits);
    lu->bits = bits;
    lu->pos_cap = cap;
    return true;
}

static void heap_push(int64_t *h, int64_t *n, int64_t v)
{
    int64_t i = (*n)++;
    while (i > 0) {
        const int64_t up = (i - 1) / 2;
        if (h[up] <= v)
            break;
        h[i] = h[up];
        i = up;
    }
    h[i] = v;
}

static int64_t heap_pop(int64_t *h, int64_t *n)
{
    const int64_t top = h[0];
    const int64_t v = h[--(*n)];
    int64_t i = 0;
    for (;;) {
        int64_t c = 2 * i + 1;
        if (c >= *n)
            break;
        if (c + 1 < *n && h[c + 1] < h[c])
            c++;
        if (h[c] >= v)
            break;
        h[i] = h[c];
        i = c;
    }
    if (*n > 0)
        h[i] = v;
    return top;
}

static bool ft_push(jm_lu *lu, int64_t target, int64_t source, double factor)
{
    if (!jm_svec_push(&lu->ft, target, factor))
        return false;
    if (!JM_GROW(lu->ft_source, lu->ft_source_cap, lu->ft.n))
        return false;
    lu->ft_source[lu->ft.n - 1] = source;
    return true;
}

static jaos_status lu_update(jm_lu *lu, int64_t col_out, const double *new_col,
                             bool kept, double min_pivot_ratio, jm_work *w)
{
    if (lu == nullptr || new_col == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    if (lu->rank != lu->dim)
        return JAOS_ERR_INVALID_INPUT;
    if (col_out < 0 || col_out >= lu->dim)
        return JAOS_ERR_INVALID_INPUT;
    if (!(min_pivot_ratio > 0.0 && min_pivot_ratio <= 1.0))
        return JAOS_ERR_INVALID_INPUT;

    const int64_t n = lu->dim;
    const int64_t s_out = lu->inv_col[col_out];
    double *sp = lu->spike;
    double *row = lu->zrow;

    jm_work_add(w, JM_WORK_UPDATE);

    const bool by_pattern = kept && lu->spike_kept && lu->nspike >= 0;
    if (kept && lu->spike_kept) {
        jm_work_add(w, lu->spike_work);
#ifndef NDEBUG

        ftran_prefix(lu, new_col, lu->tmp, nullptr);
        for (int64_t s = 0; s < n; s++)
            assert(memcmp(&lu->tmp[s], &sp[s], sizeof *sp) == 0);
        if (by_pattern) {
            int64_t all = 0, in_pattern = 0;
            for (int64_t s = 0; s < n; s++)
                all += sp[s] != 0.0;
            for (int64_t k = 0; k < lu->nspike; k++)
                in_pattern += sp[lu->spike_pat[k]] != 0.0;
            assert(all == in_pattern);
        }
#endif
    } else {
        ftran_prefix(lu, new_col, sp, w);
        lu->spike_live = -1;
    }
    lu->spike_kept = false;

    const int64_t nvisit = by_pattern ? lu->nspike : n;
    double mx = 0.0;
    for (int64_t k = 0; k < nvisit; k++) {
        double a = fabs(sp[by_pattern ? lu->spike_pat[k] : k]);
        if (a > mx)
            mx = a;
    }
    const double drop = lu->drop;

    const int64_t p = lu->pos_of[s_out];
    if (lu->top >= lu->pos_cap && !pos_grow(lu)) {
        lu->rank = -1;
        return JAOS_ERR_OUT_OF_MEMORY;
    }

    const int64_t stamp = ++lu->stamp;
    int64_t nheap = 0;
    for (int64_t k = 0; k < lu->urow[s_out].n; k++) {
        const int64_t c = lu->urow[s_out].idx[k];
        row[c] = lu->urow[s_out].val[k];
        if (lu->mark[c] != stamp) {
            lu->mark[c] = stamp;
            heap_push(lu->heap, &nheap, lu->pos_of[c]);
        }
    }
    row[s_out] = sp[s_out];

    for (int64_t k = 0; k < lu->urow[s_out].n; k++)
        jm_svec_erase(&lu->ucol[lu->urow[s_out].idx[k]], s_out);
    for (int64_t k = 0; k < lu->ucol[s_out].n; k++)
        jm_svec_erase(&lu->urow[lu->ucol[s_out].idx[k]], s_out);
    lu->urow[s_out].n = 0;
    lu->ucol[s_out].n = 0;

    for (int64_t k = 0; k < nvisit; k++) {
        const int64_t s = by_pattern ? lu->spike_pat[k] : k;
        if (s == s_out || fabs(sp[s]) <= drop)
            continue;
        if (!view_push(&lu->ucol[s_out], &lu->keep->ucol[s_out], s, sp[s]) ||
            !view_push(&lu->urow[s], &lu->keep->urow[s], s_out, sp[s])) {
            lu->rank = -1;
            return JAOS_ERR_OUT_OF_MEMORY;
        }
    }

    lu->slot_at[p] = -1;
    lu->dead[lu->ndead++] = p;
    lu->slot_at[lu->top] = s_out;
    lu->pos_of[s_out] = lu->top;
    lu->top++;
#ifndef NDEBUG

    for (int64_t k = 0; k < lu->ucol[s_out].n; k++)
        assert(lu->pos_of[lu->ucol[s_out].idx[k]] < lu->top - 1);
#endif

    while (nheap > 0) {
        const int64_t k = heap_pop(lu->heap, &nheap);
        int64_t s = lu->slot_at[k];
        assert(s >= 0 && s != s_out && k > p);
        if (fabs(row[s]) <= drop) {
            row[s] = 0.0;
            continue;
        }
        double factor = row[s] / lu->u_diag[s];
        row[s] = 0.0;
        const jm_svec *r = &lu->urow[s];
        for (int64_t q = 0; q < r->n; q++) {
            const int64_t c = r->idx[q];
            row[c] -= factor * r->val[q];
            if (c != s_out && lu->mark[c] != stamp) {
                lu->mark[c] = stamp;
                heap_push(lu->heap, &nheap, lu->pos_of[c]);
            }
        }
        jm_work_add(w, r->n * JM_WORK_ELIMINATED);

        if (!ft_push(lu, s_out, s, factor)) {
            lu->rank = -1;
            return JAOS_ERR_OUT_OF_MEMORY;
        }
    }

    double newdiag = row[s_out];
    row[s_out] = 0.0;
#ifndef NDEBUG

    for (int64_t s = 0; s < n; s++)
        assert(row[s] == 0.0);
#endif
    if (fabs(newdiag) <= TINY || fabs(newdiag) < min_pivot_ratio * mx) {

        lu->rank = -1;
        return JAOS_ERR_NUMERICAL;
    }

    lu->u_diag[s_out] = newdiag;
    lu->n_updates++;
    return JAOS_OK;
}

jaos_status jm_lu_update(jm_lu *lu, int64_t col_out, const double *new_col,
                         double min_pivot_ratio, jm_work *w)
{
    return lu_update(lu, col_out, new_col, false, min_pivot_ratio, w);
}

jaos_status jm_lu_update_kept(jm_lu *lu, int64_t col_out,
                              const double *new_col, double min_pivot_ratio,
                              jm_work *w)
{
    return lu_update(lu, col_out, new_col, true, min_pivot_ratio, w);
}
