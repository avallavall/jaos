/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

__extension__ typedef unsigned __int128 wide;

constexpr uint64_t DIXON_PRIME = ((uint64_t)1 << 61) - 1;
constexpr int DIXON_DIGIT = 61;
constexpr double DIXON_DENSE = 0.3;
constexpr int DIXON_COLUMNS = 4;
constexpr int64_t DIXON_FIRST = 12;
constexpr int64_t DIXON_MARGIN = 64;
constexpr int DIXON_FOLD = 32;
constexpr int64_t DIXON_LEAF = 64;
constexpr int64_t DIXON_SIDE = 8;

typedef struct {
    int64_t *start, *at;
    uint64_t *v;
} band;

typedef struct {
    int64_t n, cap;
    int64_t *a, *b;
    uint64_t *v;
} triplets;

typedef struct {
    int64_t n, cap_c, cap_v;
    int64_t *c;
    uint64_t *v;
} srow;

typedef struct {
    int64_t n, cap;
    int64_t *r;
} scol;

struct jm_dixon {
    int64_t k, nnz, bits;
    double hadamard[2];
    int64_t *cstart, *crow, *rstart, *rcol, *rpos;
    int64_t *lat, *ln;
    uint64_t *limb;
    int32_t *sign;
    int64_t *prow, *pcol;
    uint64_t *pinv;
    band lr, lc, ur, uc;
};

static uint64_t fold(wide t)
{
    const wide a = (t & DIXON_PRIME) + (t >> DIXON_DIGIT);
    const uint64_t r = (uint64_t)(a & DIXON_PRIME) + (uint64_t)(a >> DIXON_DIGIT);
    return r >= DIXON_PRIME ? r - DIXON_PRIME : r;
}

static uint64_t mulmod(uint64_t a, uint64_t b)
{
    const wide t = (wide)a * b;
    const uint64_t r = (uint64_t)(t & DIXON_PRIME) + (uint64_t)(t >> DIXON_DIGIT);
    return r >= DIXON_PRIME ? r - DIXON_PRIME : r;
}

static uint64_t submod(uint64_t a, uint64_t b)
{
    return a >= b ? a - b : a + DIXON_PRIME - b;
}

static uint64_t invmod(uint64_t a)
{
    uint64_t r = 1;
    for (uint64_t e = DIXON_PRIME - 2; e != 0; e >>= 1) {
        if ((e & 1) != 0)
            r = mulmod(r, a);
        a = mulmod(a, a);
    }
    return r;
}

static uint64_t limbs_mod(const uint64_t *w, int64_t n)
{
    uint64_t h = 0;
    for (int64_t l = n - 1; l >= 0; l--)
        h = fold(((wide)h << 3) + w[l]);
    return h;
}

static void band_free(band *b)
{
    free(b->start);
    free(b->at);
    free(b->v);
}

void jm_dixon_free(jm_dixon *D)
{
    if (D == nullptr)
        return;
    int64_t *const ints[] = {D->cstart, D->crow, D->rstart, D->rcol, D->rpos,
                             D->lat, D->ln, D->prow, D->pcol};
    for (size_t k = 0; k < sizeof ints / sizeof *ints; k++)
        free(ints[k]);
    free(D->limb);
    free(D->sign);
    free(D->pinv);
    band_free(&D->lr);
    band_free(&D->lc);
    band_free(&D->ur);
    band_free(&D->uc);
    free(D);
}

static bool triplet_add(triplets *t, int64_t a, int64_t b, uint64_t v)
{
    if (t->n == t->cap) {
        const int64_t cap = 2 * t->cap + 64;
        int64_t *const na = jm_realloc_array(t->a, cap, sizeof *na);
        if (na != nullptr)
            t->a = na;
        int64_t *const nb = jm_realloc_array(t->b, cap, sizeof *nb);
        if (nb != nullptr)
            t->b = nb;
        uint64_t *const nv = jm_realloc_array(t->v, cap, sizeof *nv);
        if (nv != nullptr)
            t->v = nv;
        if (na == nullptr || nb == nullptr || nv == nullptr)
            return false;
        t->cap = cap;
    }
    t->a[t->n] = a;
    t->b[t->n] = b;
    t->v[t->n++] = v;
    return true;
}

static void triplet_free(triplets *t)
{
    free(t->a);
    free(t->b);
    free(t->v);
}

static bool band_build(band *b, int64_t k, const triplets *t, const int64_t *major,
                       const int64_t *minor)
{
    b->start = jm_calloc_array(k + 1, sizeof *b->start);
    b->at = jm_alloc_array(t->n > 0 ? t->n : 1, sizeof *b->at);
    b->v = jm_alloc_array(t->n > 0 ? t->n : 1, sizeof *b->v);
    if (b->start == nullptr || b->at == nullptr || b->v == nullptr)
        return false;
    for (int64_t e = 0; e < t->n; e++)
        b->start[major[e] + 1]++;
    for (int64_t i = 0; i < k; i++)
        b->start[i + 1] += b->start[i];
    for (int64_t e = t->n - 1; e >= 0; e--) {
        const int64_t at = --b->start[major[e] + 1];
        b->at[at] = minor[e];
        b->v[at] = t->v[e];
    }
    for (int64_t i = 0; i < k; i++)
        b->start[i] = b->start[i + 1];
    b->start[k] = t->n;
    return true;
}

typedef struct {
    int64_t key, id;
} mark;

typedef struct {
    int64_t n, cap;
    mark *at;
} heap;

static bool mark_first(mark a, mark b)
{
    return a.key != b.key ? a.key < b.key : a.id < b.id;
}

static bool heap_push(heap *h, int64_t key, int64_t id)
{
    if (!JM_GROW(h->at, h->cap, h->n + 1))
        return false;
    const mark m = { .key = key, .id = id };
    int64_t i = h->n++;
    for (; i > 0 && mark_first(m, h->at[(i - 1) / 2]); i = (i - 1) / 2)
        h->at[i] = h->at[(i - 1) / 2];
    h->at[i] = m;
    return true;
}

static mark heap_pop(heap *h)
{
    const mark top = h->at[0], m = h->at[--h->n];
    int64_t i = 0;
    for (int64_t c = 1; c < h->n; c = 2 * i + 1) {
        c += c + 1 < h->n && mark_first(h->at[c + 1], h->at[c]);
        if (!mark_first(h->at[c], m))
            break;
        h->at[i] = h->at[c];
        i = c;
    }
    if (h->n > 0)
        h->at[i] = m;
    return top;
}

typedef struct {
    jm_dixon *D;
    srow *row;
    scol *col;
    int64_t *count, *pos, *rank_row, *rank_col;
    bool *row_on, *col_on;
    int64_t active, step;
    heap cheap, single;
    triplets lower, upper;
} elimination;

static bool row_put(srow *r, int64_t c, uint64_t v)
{
    if (!JM_GROW(r->c, r->cap_c, r->n + 1) || !JM_GROW(r->v, r->cap_v, r->n + 1))
        return false;
    r->c[r->n] = c;
    r->v[r->n++] = v;
    return true;
}

static int64_t row_find(const srow *r, int64_t c)
{
    for (int64_t t = 0; t < r->n; t++)
        if (r->c[t] == c)
            return t;
    return -1;
}

static bool elimination_start(elimination *E, jm_dixon *D)
{
    const int64_t k = D->k;
    E->D = D;
    E->row = jm_calloc_array(k, sizeof *E->row);
    E->col = jm_calloc_array(k, sizeof *E->col);
    E->count = jm_calloc_array(k, sizeof *E->count);
    E->pos = jm_calloc_array(k, sizeof *E->pos);
    E->rank_row = jm_alloc_array(k, sizeof *E->rank_row);
    E->rank_col = jm_alloc_array(k, sizeof *E->rank_col);
    E->row_on = jm_alloc_array(k, sizeof *E->row_on);
    E->col_on = jm_alloc_array(k, sizeof *E->col_on);
    if (!E->row || !E->col || !E->count || !E->pos || !E->rank_row ||
        !E->rank_col || !E->row_on || !E->col_on)
        return false;
    memset(E->row_on, 1, (size_t)k * sizeof *E->row_on);
    memset(E->col_on, 1, (size_t)k * sizeof *E->col_on);
    for (int64_t c = 0; c < k; c++)
        for (int64_t e = D->cstart[c]; e < D->cstart[c + 1]; e++) {
            uint64_t v = limbs_mod(D->limb + D->lat[e], D->ln[e]);
            if (D->sign[e] < 0 && v != 0)
                v = DIXON_PRIME - v;
            if (v == 0)
                continue;
            scol *const s = &E->col[c];
            if (!row_put(&E->row[D->crow[e]], c, v) ||
                !JM_GROW(s->r, s->cap, s->n + 1))
                return false;
            s->r[s->n++] = D->crow[e];
            E->count[c]++;
            E->active++;
        }
    bool ok = true;
    for (int64_t i = 0; ok && i < k; i++)
        ok = heap_push(&E->cheap, E->count[i], i) &&
             (E->row[i].n != 1 || heap_push(&E->single, 0, i));
    return ok;
}

static void elimination_free(elimination *E, int64_t k)
{
    for (int64_t i = 0; E->row != nullptr && i < k; i++) {
        free(E->row[i].c);
        free(E->row[i].v);
    }
    for (int64_t c = 0; E->col != nullptr && c < k; c++)
        free(E->col[c].r);
    free(E->row);
    free(E->col);
    free(E->count);
    free(E->pos);
    free(E->rank_row);
    free(E->rank_col);
    free(E->row_on);
    free(E->col_on);
    free(E->cheap.at);
    free(E->single.at);
    triplet_free(&E->lower);
    triplet_free(&E->upper);
}

static bool pivot_pick(elimination *E, int64_t *pr, int64_t *pc)
{
    int64_t cand[DIXON_COLUMNS], n = 0;
    while (n < DIXON_COLUMNS && E->cheap.n > 0) {
        const mark m = heap_pop(&E->cheap);
        if (E->col_on[m.id] && E->count[m.id] == m.key &&
            (n == 0 || cand[n - 1] != m.id))
            cand[n++] = m.id;
    }
    for (int64_t q = 0; q < n; q++)
        if (!heap_push(&E->cheap, E->count[cand[q]], cand[q]))
            return false;
    if (n > 0 && E->count[cand[0]] <= 0)
        return false;
    int64_t best = -1;
    *pr = -1;
    while (n > 0 && E->count[cand[0]] > 1 && E->single.n > 0) {
        const int64_t i = heap_pop(&E->single).id;
        if (E->row_on[i] && E->row[i].n == 1 && E->row[i].v[0] != 0) {
            *pr = i;
            *pc = E->row[i].c[0];
            return true;
        }
    }
    for (int64_t q = 0; q < n; q++) {
        const int64_t c = cand[q];
        const scol *const s = &E->col[c];
        for (int64_t t = 0; t < s->n; t++) {
            const int64_t i = s->r[t];
            if (!E->row_on[i])
                continue;
            const int64_t score = (E->row[i].n - 1) * (E->count[c] - 1);
            if (best >= 0 && score >= best)
                continue;
            const int64_t f = row_find(&E->row[i], c);
            if (f < 0 || E->row[i].v[f] == 0)
                continue;
            best = score;
            *pr = i;
            *pc = c;
        }
    }
    return *pr >= 0;
}

static bool pivot_take(elimination *E, int64_t pr, int64_t pc)
{
    srow *const p = &E->row[pr];
    const int64_t at = row_find(p, pc), s = E->step;
    const uint64_t inv = invmod(p->v[at]);
    E->D->prow[s] = pr;
    E->D->pcol[s] = pc;
    E->D->pinv[s] = inv;
    E->rank_row[pr] = E->rank_col[pc] = s;
    E->row_on[pr] = E->col_on[pc] = false;
    p->n--;
    p->c[at] = p->c[p->n];
    p->v[at] = p->v[p->n];
    for (int64_t t = 0; t < p->n; t++) {
        E->count[p->c[t]]--;
        if (!triplet_add(&E->upper, s, p->c[t], p->v[t]))
            return false;
    }
    E->active -= p->n + 1;
    const scol *const list = &E->col[pc];
    for (int64_t q = 0; q < list->n; q++) {
        const int64_t i = list->r[q];
        if (!E->row_on[i])
            continue;
        srow *const r = &E->row[i];
        const int64_t f = row_find(r, pc);
        if (f < 0)
            continue;
        const uint64_t g = mulmod(r->v[f], inv);
        r->n--;
        r->c[f] = r->c[r->n];
        r->v[f] = r->v[r->n];
        E->active--;
        if (g == 0 && r->n == 1 && !heap_push(&E->single, 0, i))
            return false;
        if (g == 0)
            continue;
        if (!triplet_add(&E->lower, i, s, g))
            return false;
        for (int64_t t = 0; t < r->n; t++)
            E->pos[r->c[t]] = t + 1;
        const int64_t had = r->n;
        for (int64_t t = 0; t < p->n; t++) {
            const int64_t c = p->c[t];
            const uint64_t v = mulmod(g, p->v[t]);
            if (E->pos[c] > 0) {
                uint64_t *const x = &r->v[E->pos[c] - 1];
                *x = submod(*x, v);
                continue;
            }
            scol *const sc = &E->col[c];
            if (!row_put(r, c, submod(0, v)) || !JM_GROW(sc->r, sc->cap, sc->n + 1))
                return false;
            sc->r[sc->n++] = i;
            E->count[c]++;
            E->active++;
        }
        for (int64_t t = 0; t < had; t++)
            E->pos[r->c[t]] = 0;
        for (int64_t t = had - 1; t >= 0; t--) {
            if (r->v[t] != 0)
                continue;
            E->count[r->c[t]]--;
            E->active--;
            r->n--;
            r->c[t] = r->c[r->n];
            r->v[t] = r->v[r->n];
        }
        if (r->n == 1 && !heap_push(&E->single, 0, i))
            return false;
    }
    for (int64_t t = 0; t < p->n; t++)
        if (!heap_push(&E->cheap, E->count[p->c[t]], p->c[t]))
            return false;
    E->step++;
    return true;
}

static bool dense_rest(elimination *E)
{
    const int64_t k = E->D->k, n = k - E->step;
    uint64_t *const a = jm_calloc_array(n * n, sizeof *a);
    int64_t *const rows = jm_alloc_array(n, sizeof *rows);
    int64_t *const cols = jm_alloc_array(n, sizeof *cols);
    bool ok = a != nullptr && rows != nullptr && cols != nullptr;
    int64_t nr = 0, nc = 0;
    for (int64_t c = 0; ok && c < k; c++)
        if (E->col_on[c]) {
            E->pos[c] = nc;
            cols[nc++] = c;
        }
    for (int64_t i = 0; ok && i < k; i++)
        if (E->row_on[i]) {
            for (int64_t t = 0; t < E->row[i].n; t++)
                a[nr * n + E->pos[E->row[i].c[t]]] = E->row[i].v[t];
            rows[nr++] = i;
        }
    for (int64_t p = 0; ok && p < n; p++) {
        int64_t at = p;
        while (at < n && a[at * n + p] == 0)
            at++;
        if (at == n) {
            ok = false;
            break;
        }
        if (at != p) {
            for (int64_t j = 0; j < n; j++) {
                const uint64_t t = a[p * n + j];
                a[p * n + j] = a[at * n + j];
                a[at * n + j] = t;
            }
            const int64_t t = rows[p];
            rows[p] = rows[at];
            rows[at] = t;
        }
        const uint64_t *const u = a + p * n;
        const uint64_t inv = invmod(u[p]);
        const int64_t s = E->step++;
        E->D->prow[s] = rows[p];
        E->D->pcol[s] = cols[p];
        E->D->pinv[s] = inv;
        E->rank_row[rows[p]] = E->rank_col[cols[p]] = s;
        for (int64_t j = p + 1; ok && j < n; j++)
            if (u[j] != 0)
                ok = triplet_add(&E->upper, s, cols[j], u[j]);
        for (int64_t i = p + 1; ok && i < n; i++) {
            uint64_t *const x = a + i * n;
            if (x[p] == 0)
                continue;
            const uint64_t g = mulmod(x[p], inv), m = DIXON_PRIME - g;
            x[p] = g;
            for (int64_t j = p + 1; j < n; j++)
                x[j] = fold((wide)m * u[j] + x[j]);
        }
    }
    for (int64_t p = 0; ok && p < n; p++)
        for (int64_t i = p + 1; ok && i < n; i++)
            if (a[i * n + p] != 0)
                ok = triplet_add(&E->lower, rows[i], k - n + p, a[i * n + p]);
    free(a);
    free(rows);
    free(cols);
    return ok;
}

static bool factor(jm_dixon *D)
{
    elimination E = {0};
    const int64_t k = D->k;
    bool ok = elimination_start(&E, D);
    while (ok && E.step < k) {
        const double left = (double)(k - E.step);
        if ((double)E.active > DIXON_DENSE * left * left) {
            ok = dense_rest(&E);
            break;
        }
        int64_t pr = -1, pc = -1;
        ok = pivot_pick(&E, &pr, &pc) && pivot_take(&E, pr, pc);
    }
    for (int64_t e = 0; ok && e < E.lower.n; e++)
        E.lower.a[e] = E.rank_row[E.lower.a[e]];
    for (int64_t e = 0; ok && e < E.upper.n; e++)
        E.upper.b[e] = E.rank_col[E.upper.b[e]];
    ok = ok && band_build(&D->lr, k, &E.lower, E.lower.a, E.lower.b) &&
         band_build(&D->lc, k, &E.lower, E.lower.b, E.lower.a) &&
         band_build(&D->ur, k, &E.upper, E.upper.a, E.upper.b) &&
         band_build(&D->uc, k, &E.upper, E.upper.b, E.upper.a);
    elimination_free(&E, k);
    return ok;
}

static bool matrix_copy(jm_dixon *D, const int64_t *start, const int64_t *row,
                        const jm_bigint *const *value)
{
    const int64_t k = D->k, nnz = D->nnz;
    int64_t limbs = 0;
    for (int64_t e = 0; e < nnz; e++)
        limbs += jm_nat_bits(&value[e]->mag) / 64 + 1;
    D->cstart = jm_alloc_array(k + 1, sizeof *D->cstart);
    D->crow = jm_alloc_array(nnz + 1, sizeof *D->crow);
    D->rstart = jm_calloc_array(k + 1, sizeof *D->rstart);
    D->rcol = jm_alloc_array(nnz + 1, sizeof *D->rcol);
    D->rpos = jm_alloc_array(nnz + 1, sizeof *D->rpos);
    D->lat = jm_alloc_array(nnz + 1, sizeof *D->lat);
    D->ln = jm_alloc_array(nnz + 1, sizeof *D->ln);
    D->sign = jm_alloc_array(nnz + 1, sizeof *D->sign);
    D->limb = jm_calloc_array(limbs + 1, sizeof *D->limb);
    if (!D->cstart || !D->crow || !D->rstart || !D->rcol || !D->rpos || !D->lat ||
        !D->ln || !D->sign || !D->limb)
        return false;
    memcpy(D->cstart, start, (size_t)(k + 1) * sizeof *start);
    memcpy(D->crow, row, (size_t)nnz * sizeof *row);
    int64_t at = 0;
    for (int64_t e = 0; e < nnz; e++) {
        const int64_t bits = jm_nat_bits(&value[e]->mag);
        D->lat[e] = at;
        D->ln[e] = jm_nat_limbs64(&value[e]->mag, D->limb + at);
        D->sign[e] = jm_bigint_sign(value[e]);
        D->bits = bits > D->bits ? bits : D->bits;
        at += bits / 64 + 1;
        D->rstart[row[e] + 1]++;
    }
    for (int64_t i = 0; i < k; i++)
        D->rstart[i + 1] += D->rstart[i];
    for (int64_t c = k - 1; c >= 0; c--)
        for (int64_t e = start[c + 1] - 1; e >= start[c]; e--) {
            const int64_t q = --D->rstart[row[e] + 1];
            D->rcol[q] = c;
            D->rpos[q] = e;
        }
    for (int64_t i = 0; i < k; i++)
        D->rstart[i] = D->rstart[i + 1];
    D->rstart[k] = nnz;
    for (int side = 0; side < 2; side++)
        for (int64_t i = 0; i < k; i++) {
            const int64_t *const s = side == 0 ? D->cstart : D->rstart;
            int64_t most = 0;
            for (int64_t t = s[i]; t < s[i + 1]; t++) {
                const int64_t e = side == 0 ? t : D->rpos[t];
                const int64_t b = jm_nat_bits(&value[e]->mag);
                most = b > most ? b : most;
            }
            D->hadamard[side] += (double)most + 0.5 * log2((double)(s[i + 1] - s[i] + 1));
        }
    return true;
}

static bool drop_empty(elimination *E, int64_t *left)
{
    while (E->cheap.n > 0) {
        const mark m = E->cheap.at[0];
        const bool live = E->col_on[m.id] && E->count[m.id] == m.key;
        if (live && m.key > 0)
            break;
        (void)heap_pop(&E->cheap);
        if (live) {
            E->col_on[m.id] = false;
            (*left)--;
        }
    }
    return *left > 0;
}

static bool dense_rank(elimination *E, bool *keep)
{
    const int64_t k = E->D->k;
    int64_t nc = 0, nr = 0, at = 0;
    int64_t *const cols = jm_alloc_array(k, sizeof *cols);
    for (int64_t c = 0; cols != nullptr && c < k; c++)
        if (E->col_on[c]) {
            E->pos[c] = nc;
            cols[nc++] = c;
        }
    for (int64_t i = 0; i < k; i++)
        nr += E->row_on[i];
    uint64_t *const a = jm_calloc_array(nr * nc + 1, sizeof *a);
    const bool ok = cols != nullptr && a != nullptr;
    for (int64_t i = 0; ok && i < k; i++) {
        if (!E->row_on[i])
            continue;
        for (int64_t t = 0; t < E->row[i].n; t++)
            a[at * nc + E->pos[E->row[i].c[t]]] = E->row[i].v[t];
        at++;
    }
    int64_t r = 0;
    for (int64_t p = 0; ok && p < nc && r < nr; p++) {
        int64_t q = r;
        while (q < nr && a[q * nc + p] == 0)
            q++;
        if (q == nr)
            continue;
        for (int64_t j = p; q != r && j < nc; j++) {
            const uint64_t t = a[r * nc + j];
            a[r * nc + j] = a[q * nc + j];
            a[q * nc + j] = t;
        }
        const uint64_t *const u = a + r * nc;
        const uint64_t inv = invmod(u[p]);
        for (int64_t i = r + 1; i < nr; i++) {
            uint64_t *const x = a + i * nc;
            if (x[p] == 0)
                continue;
            const uint64_t m = DIXON_PRIME - mulmod(x[p], inv);
            for (int64_t j = p; j < nc; j++)
                x[j] = fold((wide)m * u[j] + x[j]);
        }
        keep[cols[p]] = true;
        r++;
    }
    free(cols);
    free(a);
    return ok;
}

bool jm_dixon_independent(int64_t k, const int64_t *start, const int64_t *row,
                          const jm_bigint *const *value, bool *keep)
{
    jm_dixon *const D = calloc(1, sizeof *D);
    elimination E = {0};
    memset(keep, 0, (size_t)k * sizeof *keep);
    if (D == nullptr)
        return false;
    D->k = k;
    D->nnz = start[k];
    D->prow = jm_alloc_array(k + 1, sizeof *D->prow);
    D->pcol = jm_alloc_array(k + 1, sizeof *D->pcol);
    D->pinv = jm_alloc_array(k + 1, sizeof *D->pinv);
    bool ok = D->prow != nullptr && D->pcol != nullptr && D->pinv != nullptr &&
              matrix_copy(D, start, row, value) && elimination_start(&E, D);
    int64_t left = k;
    while (ok && drop_empty(&E, &left)) {
        int64_t pr = -1, pc = -1;
        const double n = (double)left;
        if ((double)E.active > DIXON_DENSE * n * n || !pivot_pick(&E, &pr, &pc)) {
            ok = dense_rank(&E, keep);
            break;
        }
        ok = pivot_take(&E, pr, pc);
        keep[pc] = true;
        left--;
    }
    elimination_free(&E, k);
    jm_dixon_free(D);
    return ok;
}

jm_dixon *jm_dixon_new(int64_t k, const int64_t *start, const int64_t *row,
                       const jm_bigint *const *value)
{
    jm_dixon *const D = calloc(1, sizeof *D);
    if (D == nullptr)
        return nullptr;
    D->k = k;
    D->nnz = start[k];
    D->prow = jm_alloc_array(k, sizeof *D->prow);
    D->pcol = jm_alloc_array(k, sizeof *D->pcol);
    D->pinv = jm_alloc_array(k, sizeof *D->pinv);
    if (D->prow == nullptr || D->pcol == nullptr || D->pinv == nullptr ||
        !matrix_copy(D, start, row, value) || !factor(D)) {
        jm_dixon_free(D);
        return nullptr;
    }
    return D;
}

static uint64_t band_dot(const band *b, int64_t i, const uint64_t *x)
{
    wide acc = 0;
    int turn = 0;
    for (int64_t t = b->start[i]; t < b->start[i + 1]; t++) {
        acc += (wide)b->v[t] * x[b->at[t]];
        if (++turn == DIXON_FOLD) {
            acc = fold(acc);
            turn = 0;
        }
    }
    return fold(acc);
}

static void solve_mod(const jm_dixon *D, bool transpose, const uint64_t *b,
                      uint64_t *x, uint64_t *t)
{
    const int64_t k = D->k;
    const int64_t *const from = transpose ? D->pcol : D->prow;
    const int64_t *const to = transpose ? D->prow : D->pcol;
    const band *const down = transpose ? &D->uc : &D->lr;
    const band *const up = transpose ? &D->lc : &D->ur;
    for (int64_t s = 0; s < k; s++) {
        t[s] = submod(b[from[s]], band_dot(down, s, t));
        if (transpose)
            t[s] = mulmod(t[s], D->pinv[s]);
    }
    for (int64_t s = k - 1; s >= 0; s--) {
        t[s] = submod(t[s], band_dot(up, s, t));
        if (!transpose)
            t[s] = mulmod(t[s], D->pinv[s]);
        x[to[s]] = t[s];
    }
}

static uint64_t signed_mod(const uint64_t *w, int64_t n)
{
    const uint64_t h = limbs_mod(w, n);
    if ((w[n - 1] >> 63) == 0)
        return h;
    return submod(h, (uint64_t)1 << (3 * n % DIXON_DIGIT));
}

static void add_wide(uint64_t *r, int64_t n, const uint64_t s[3], bool minus)
{
    uint64_t carry = 0;
    for (int64_t l = 0; l < n && (l < 3 || carry != 0); l++) {
        const uint64_t v = l < 3 ? s[l] : 0;
        if (minus) {
            const wide t = (wide)r[l] - v - carry;
            r[l] = (uint64_t)t;
            carry = (uint64_t)(t >> 64) & 1;
        } else {
            const wide t = (wide)r[l] + v + carry;
            r[l] = (uint64_t)t;
            carry = (uint64_t)(t >> 64);
        }
    }
}

static void mul_into(uint64_t *r, int64_t n, const uint64_t *a, int64_t an,
                     uint64_t d, bool minus)
{
    uint64_t carry = 0, borrow = 0;
    for (int64_t l = 0; l < n && (l < an || carry != 0 || borrow != 0); l++) {
        const wide p = (wide)(l < an ? a[l] : 0) * d + carry;
        const uint64_t low = (uint64_t)p;
        carry = (uint64_t)(p >> 64);
        if (minus) {
            const wide t = (wide)r[l] - low - borrow;
            r[l] = (uint64_t)t;
            borrow = (uint64_t)(t >> 64) & 1;
        } else {
            const wide t = (wide)r[l] + low + borrow;
            r[l] = (uint64_t)t;
            borrow = (uint64_t)(t >> 64);
        }
    }
}

static void exact_by_prime(uint64_t *r, int64_t n)
{
    uint64_t inv = DIXON_PRIME;
    for (int turn = 0; turn < 6; turn++)
        inv *= 2 - DIXON_PRIME * inv;
    uint64_t carry = 0;
    for (int64_t l = 0; l < n; l++) {
        const uint64_t t = r[l] - carry;
        const uint64_t q = t * inv;
        carry = (uint64_t)(((wide)q * DIXON_PRIME) >> 64) + (r[l] < carry);
        r[l] = q;
    }
}

static void lift_once(const jm_dixon *D, bool transpose, uint64_t *r, int64_t wide_n,
                      int64_t n, const uint64_t *x)
{
    const int64_t *const start = transpose ? D->cstart : D->rstart;
    for (int64_t i = 0; i < D->k; i++) {
        uint64_t *const ri = r + i * wide_n;
        uint64_t sum[2][3] = {{0}};
        for (int64_t t = start[i]; t < start[i + 1]; t++) {
            const int64_t e = transpose ? t : D->rpos[t];
            const uint64_t d = x[transpose ? D->crow[t] : D->rcol[t]];
            const bool neg = D->sign[e] < 0;
            if (D->ln[e] > 1) {
                mul_into(ri, n, D->limb + D->lat[e], D->ln[e], d, !neg);
                continue;
            }
            const wide p = (wide)D->limb[D->lat[e]] * d;
            uint64_t *const s = sum[neg];
            wide c = (wide)s[0] + (uint64_t)p;
            s[0] = (uint64_t)c;
            c = (c >> 64) + s[1] + (uint64_t)(p >> 64);
            s[1] = (uint64_t)c;
            s[2] += (uint64_t)(c >> 64);
        }
        add_wide(ri, n, sum[0], true);
        add_wide(ri, n, sum[1], false);
        exact_by_prime(ri, n);
    }
}

static int64_t needed(const uint64_t *r, int64_t k, int64_t wide_n, int64_t n,
                      int64_t least)
{
    while (n > least) {
        for (int64_t i = 0; i < k; i++) {
            const uint64_t *const ri = r + i * wide_n;
            if (ri[n - 1] != ((ri[n - 2] >> 63) != 0 ? UINT64_MAX : 0))
                return n;
        }
        n--;
    }
    return n;
}

typedef struct {
    const jm_dixon *D;
    bool transpose;
    const jm_bigint *b;
    int64_t k, n, cap, top, wide_n, width, least;
    uint64_t *r, *dig, *mod, *tmp, *word;
    int64_t word_cap, line_cap, line_at, line_n;
    uint64_t *line;
    jm_nat step[48];
    int steps;
    jm_nat power, den;
    int64_t work, most_work, most_bytes;
    jm_dixon_end end;
} lifting;

static bool word_room(lifting *L, int64_t digits)
{
    return JM_GROW(L->word, L->word_cap, digits + 2);
}

static bool lift_start(lifting *L)
{
    const jm_dixon *const D = L->D;
    int64_t bits = 0;
    for (int64_t i = 0; i < L->k; i++) {
        const int64_t b = jm_nat_bits(&L->b[i].mag);
        bits = b > bits ? b : bits;
    }
    int64_t log = 1;
    while (((int64_t)1 << log) < L->k + 1)
        log++;
    const int64_t step = D->bits + DIXON_DIGIT + log + 2;
    L->least = step / 64 + 2;
    L->wide_n = L->width = (bits > step ? bits + 2 : step) / 64 + 2;
    const double all = 2.0 * D->hadamard[L->transpose] + (double)bits;
    L->top = (int64_t)((all + 2.0 * (double)DIXON_MARGIN) / DIXON_DIGIT) + 8;
    L->r = jm_calloc_array(L->k * L->wide_n, sizeof *L->r);
    L->mod = jm_alloc_array(L->k, sizeof *L->mod);
    L->tmp = jm_alloc_array(L->k, sizeof *L->tmp);
    if (L->r == nullptr || L->mod == nullptr || L->tmp == nullptr)
        return false;
    for (int64_t i = 0; i < L->k; i++) {
        uint64_t *const ri = L->r + i * L->wide_n;
        const int64_t n = jm_nat_limbs64(&L->b[i].mag, ri);
        if (jm_bigint_sign(&L->b[i]) >= 0)
            continue;
        uint64_t carry = 1;
        for (int64_t l = 0; l < L->wide_n; l++) {
            const wide t = (wide)~(l < n ? ri[l] : 0) + carry;
            ri[l] = (uint64_t)t;
            carry = (uint64_t)(t >> 64);
        }
    }
    return true;
}

static bool lift_to(lifting *L, int64_t n)
{
    const jm_dixon *const D = L->D;
    if (n > L->most_bytes / (int64_t)sizeof *L->dig / L->k) {
        L->end = JM_DIXON_BYTES;
        return false;
    }
    if (n > L->cap) {
        uint64_t *const d = jm_realloc_array(L->dig, n * L->k, sizeof *d);
        if (d == nullptr)
            return false;
        L->dig = d;
        L->cap = n;
    }
    const int64_t entries = D->lr.start[L->k] + D->ur.start[L->k] + D->nnz;
    for (; L->n < n; L->n++) {
        uint64_t *const x = L->dig + L->n * L->k;
        for (int64_t i = 0; i < L->k; i++)
            L->mod[i] = signed_mod(L->r + i * L->wide_n, L->width);
        solve_mod(D, L->transpose, L->mod, x, L->tmp);
        lift_once(D, L->transpose, L->r, L->wide_n, L->width, x);
        if (L->width > L->least)
            L->width = needed(L->r, L->k, L->wide_n, L->width, L->least);
        L->work += entries + L->k * L->width;
        if (L->work > L->most_work) {
            L->end = JM_DIXON_WORK;
            return false;
        }
    }
    return true;
}

static bool times_prime_add(uint64_t *w, int64_t *n, uint64_t d)
{
    uint64_t below = 0, carry = d, borrow = 0;
    for (int64_t l = 0; l <= *n; l++) {
        const uint64_t v = l < *n ? w[l] : 0;
        const uint64_t up = (v << DIXON_DIGIT) | (below >> (64 - DIXON_DIGIT));
        const wide t = (wide)up + carry;
        const uint64_t low = (uint64_t)t;
        const wide s = (wide)low - v - borrow;
        w[l] = (uint64_t)s;
        borrow = (uint64_t)(s >> 64) & 1;
        carry = (uint64_t)(t >> 64);
        below = v;
    }
    *n += w[*n] != 0;
    return true;
}

static bool step_up_to(lifting *L, int level)
{
    bool ok = true;
    if (L->steps == 0) {
        int64_t len = 1;
        ok = word_room(L, DIXON_LEAF);
        for (int64_t i = 0; ok && i < DIXON_LEAF; i++) {
            if (i == 0)
                L->word[0] = 1;
            times_prime_add(L->word, &len, 0);
        }
        ok = ok && jm_nat_from_limbs64(&L->step[0], L->word, len);
        L->steps = ok;
    }
    for (; ok && L->steps <= level; L->steps++)
        ok = jm_nat_mul(&L->step[L->steps], &L->step[L->steps - 1],
                        &L->step[L->steps - 1]);
    return ok;
}

static bool digits_value(lifting *L, const uint64_t *d, int64_t n, jm_nat *x)
{
    if (n <= DIXON_LEAF) {
        int64_t len = 0;
        if (!word_room(L, n))
            return false;
        for (int64_t i = n - 1; i >= 0; i--)
            times_prime_add(L->word, &len, d[i]);
        return jm_nat_from_limbs64(x, L->word, len);
    }
    int level = 0;
    while (DIXON_LEAF << (level + 1) < n)
        level++;
    const int64_t low = DIXON_LEAF << level;
    jm_nat rest = {0};
    const bool ok = step_up_to(L, level) && digits_value(L, d + low, n - low, x) &&
                    digits_value(L, d, low, &rest) &&
                    jm_nat_mul(x, x, &L->step[level]) && jm_nat_add(x, x, &rest);
    jm_nat_free(&rest);
    return ok;
}

static bool component(lifting *L, int64_t j, int64_t n, jm_nat *x)
{
    const int64_t side = j / DIXON_SIDE, from = side * DIXON_SIDE;
    const int64_t wide_by = L->k - from < DIXON_SIDE ? L->k - from : DIXON_SIDE;
    if (L->line_at != side || L->line_n < n) {
        if (!JM_GROW(L->line, L->line_cap, DIXON_SIDE * n))
            return false;
        for (int64_t i = 0; i < n; i++)
            for (int64_t t = 0; t < wide_by; t++)
                L->line[t * n + i] = L->dig[i * L->k + from + t];
        L->line_at = side;
        L->line_n = n;
    }
    L->work += n * n / 2;
    return digits_value(L, L->line + (j - from) * L->line_n, n, x);
}

static bool power_of(lifting *L, int64_t n, jm_nat *p)
{
    int64_t len = 1, left = n % DIXON_LEAF;
    if (!word_room(L, left))
        return false;
    L->word[0] = 1;
    for (int64_t i = 0; i < left; i++)
        times_prime_add(L->word, &len, 0);
    bool ok = jm_nat_from_limbs64(p, L->word, len);
    left = n / DIXON_LEAF;
    for (int level = 0; ok && left > 0; level++, left /= 2)
        ok = step_up_to(L, level) &&
             (left % 2 == 0 || jm_nat_mul(p, p, &L->step[level]));
    return ok;
}

static bool centred(const jm_nat *y, const jm_nat *m, jm_bigint *out)
{
    jm_nat twice = {0};
    bool ok = jm_nat_shl(&twice, y, 1);
    const bool high = ok && jm_nat_cmp(&twice, m) > 0;
    ok = ok && (high ? jm_nat_sub(&out->mag, m, y) : jm_nat_copy(&out->mag, y));
    out->sign = jm_nat_is_zero(&out->mag) ? 0 : high ? -1 : 1;
    jm_nat_free(&twice);
    return ok;
}

typedef enum {
    PIECE_OK = 0,
    PIECE_MORE,
    PIECE_FAIL,
} piece;

static piece scaled_value(lifting *L, int64_t j, int64_t n, const jm_nat *power,
                          jm_nat *x, jm_nat *y, jm_bigint *num)
{
    const bool ok = component(L, j, n, x) && jm_nat_mul(y, x, &L->den) &&
                    jm_nat_divmod(nullptr, y, y, power) && centred(y, power, num);
    L->work += 2 * n * (jm_nat_bits(&L->den) / 64 + 1);
    if (!ok)
        return PIECE_FAIL;
    return jm_nat_bits(&num->mag) + DIXON_MARGIN <= jm_nat_bits(power) ? PIECE_OK
                                                                      : PIECE_MORE;
}

static piece widen_den(lifting *L, int64_t j, jm_nat *x, jm_nat *y, jm_bigint *num,
                       jm_nat *factor_)
{
    bool found = false;
    int32_t sign = 1;
    const piece p = scaled_value(L, j, L->n, &L->power, x, y, num);
    jm_nat_set_u64(factor_, 1);
    if (p == PIECE_FAIL)
        return p;
    if (p == PIECE_OK && jm_nat_bits(&num->mag) + jm_nat_bits(&L->den) +
                                 DIXON_MARGIN <= jm_nat_bits(&L->power))
        return PIECE_OK;
    L->work += L->n * L->n;
    if (!jm_nat_reconstruct(y, &L->power, DIXON_MARGIN, &num->mag, factor_, &sign,
                            &found))
        return PIECE_FAIL;
    if (!found)
        return PIECE_MORE;
    num->sign = jm_nat_is_zero(&num->mag) ? 0 : sign;
    return jm_nat_mul(&L->den, &L->den, factor_) ? PIECE_OK : PIECE_FAIL;
}

static bool holds(const lifting *L, const jm_bigint *num)
{
    const jm_dixon *const D = L->D;
    const int64_t *const start = L->transpose ? D->cstart : D->rstart;
    jm_bigint sum = {0}, t = {0}, a = {0}, den = {0};
    bool ok = jm_nat_copy(&den.mag, &L->den);
    den.sign = 1;
    for (int64_t i = 0; ok && i < L->k; i++) {
        ok = jm_bigint_mul(&sum, &den, &L->b[i]);
        for (int64_t q = start[i]; ok && q < start[i + 1]; q++) {
            const int64_t e = L->transpose ? q : D->rpos[q];
            const int64_t j = L->transpose ? D->crow[q] : D->rcol[q];
            ok = jm_nat_from_limbs64(&a.mag, D->limb + D->lat[e], D->ln[e]);
            a.sign = D->sign[e];
            ok = ok && jm_bigint_mul(&t, &a, &num[j]) && jm_bigint_sub(&sum, &sum, &t);
        }
        ok = ok && jm_bigint_is_zero(&sum);
    }
    jm_bigint_free(&sum);
    jm_bigint_free(&t);
    jm_bigint_free(&a);
    jm_bigint_free(&den);
    return ok;
}

typedef struct {
    jm_nat *at;
    int64_t n, cap;
} nats;

static bool note_den(nats *dens, const jm_nat *den)
{
    if (dens->n > 0 && jm_nat_cmp(&dens->at[dens->n - 1], den) == 0)
        return true;
    if (!JM_GROW(dens->at, dens->cap, dens->n + 1))
        return false;
    dens->at[dens->n] = (jm_nat){0};
    return jm_nat_copy(&dens->at[dens->n++], den);
}

static piece read_all(lifting *L, int64_t *hard, jm_bigint *num, int64_t *each)
{
    nats dens = {0};
    jm_nat x = {0}, y = {0}, g = {0}, part = {0};
    piece p = power_of(L, L->n, &L->power) ? PIECE_OK : PIECE_FAIL;
    jm_nat_set_u64(&L->den, 1);
    if (p == PIECE_OK)
        p = widen_den(L, *hard, &x, &y, &num[*hard], &g);
    int64_t most = jm_nat_bits(&num[*hard].mag), n1 = 0;
    for (int64_t j = 0; p == PIECE_OK && j < L->k; j++) {
        const int64_t want = (most + 2 * DIXON_MARGIN) / DIXON_DIGIT + 2;
        if (want < L->n && (n1 < want || n1 > 2 * want)) {
            n1 = want;
            if (!power_of(L, n1, &part)) {
                p = PIECE_FAIL;
                break;
            }
        }
        p = PIECE_MORE;
        if (want < L->n)
            p = scaled_value(L, j, n1, &part, &x, &y, &num[j]);
        if (p == PIECE_MORE) {
            p = widen_den(L, j, &x, &y, &num[j], &g);
            if (p == PIECE_MORE)
                *hard = j;
        }
        if (p == PIECE_OK && !note_den(&dens, &L->den))
            p = PIECE_FAIL;
        each[j] = dens.n - 1;
        const int64_t bits = jm_nat_bits(&num[j].mag);
        most = bits > most ? bits : most;
        if (L->work > L->most_work) {
            L->end = JM_DIXON_WORK;
            p = PIECE_FAIL;
        }
    }
    for (int64_t j = 0; p == PIECE_OK && j < L->k; j++) {
        if (jm_nat_cmp(&dens.at[each[j]], &L->den) == 0)
            continue;
        if (!jm_nat_divexact(&g, &L->den, &dens.at[each[j]]) ||
            !jm_nat_mul(&num[j].mag, &num[j].mag, &g))
            p = PIECE_FAIL;
    }
    jm_nat_free(&x);
    jm_nat_free(&y);
    jm_nat_free(&g);
    jm_nat_free(&part);
    for (int64_t d = 0; d < dens.n; d++)
        jm_nat_free(&dens.at[d]);
    free(dens.at);
    return p;
}

static void lift_free(lifting *L)
{
    free(L->r);
    free(L->dig);
    free(L->mod);
    free(L->tmp);
    free(L->word);
    free(L->line);
    for (int k = 0; k < L->steps; k++)
        jm_nat_free(&L->step[k]);
    jm_nat_free(&L->power);
    jm_nat_free(&L->den);
}

jm_dixon_end jm_dixon_solve(const jm_dixon *D, bool transpose, const jm_bigint *b,
                            int64_t most_work, int64_t most_bytes, jm_bigint *num,
                            jm_nat *den, int64_t *work)
{
    const int64_t limbs = jm_exact_limbs_set(INT32_MAX);
    lifting L = { .D = D, .transpose = transpose, .b = b, .k = D->k,
                  .most_work = most_work, .most_bytes = most_bytes,
                  .line_at = -1, .end = JM_DIXON_FAILED };
    int64_t *const each = jm_calloc_array(D->k, sizeof *each);
    int64_t hard = 0, n = DIXON_FIRST;
    const int64_t room = most_bytes / (int64_t)sizeof *L.dig / (D->k > 0 ? D->k : 1);
    bool go = each != nullptr && lift_start(&L);
    while (go) {
        n = n < L.top ? n : L.top;
        go = lift_to(&L, n);
        L.line_at = -1;
        const piece p = go ? read_all(&L, &hard, num, each) : PIECE_FAIL;
        if (p == PIECE_OK && holds(&L, num)) {
            L.end = JM_DIXON_DONE;
            break;
        }
        go = p != PIECE_FAIL && n < L.top;
        const int64_t next = n + n / 2;
        n = next > room && n < room ? room : next;
    }
    if (L.end == JM_DIXON_DONE)
        jm_nat_swap(den, &L.den);
    *work += L.work;
    free(each);
    lift_free(&L);
    (void)jm_exact_limbs_set(limbs);
    return L.end;
}

jm_dixon_end jm_dixon_over(const jm_dixon *D, bool transpose, const jm_rational *b,
                           int64_t most_work, int64_t most_bytes, jm_ratvec *x,
                           int64_t *work)
{
    const int64_t k = D->k;
    jm_ratvec rhs = {0};
    jm_nat d = {0};
    jm_dixon_end end = JM_DIXON_FAILED;
    jm_ratvec_free(x);
    x->n = k;
    x->v = jm_calloc_array(k + 1, sizeof *x->v);
    if (x->v != nullptr && jm_ratvec_set(&rhs, b, k))
        end = jm_dixon_solve(D, transpose, rhs.v, most_work, most_bytes, x->v, &d,
                             work);
    if (end == JM_DIXON_DONE && !jm_nat_mul(&x->den, &d, &rhs.den))
        end = JM_DIXON_FAILED;
    jm_ratvec_free(&rhs);
    jm_nat_free(&d);
    return end;
}
