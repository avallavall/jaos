/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"

#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr int64_t TREE_HULL_COLS = 64;
constexpr int64_t TREE_HULL_POINTS = 1048576;

void jm_text_free(jm_text *t)
{
    free(t->s);
    *t = (jm_text){0};
}

void jm_text_put(jm_text *t, const char *fmt, ...)
{
    if (t->bad)
        return;
    for (int turn = 0; turn < 2; turn++) {
        va_list ap;
        va_start(ap, fmt);
        const int64_t room = t->cap - t->n;
        const int got = vsnprintf(t->s != nullptr ? t->s + t->n : nullptr,
                                  (size_t)room, fmt, ap);
        va_end(ap);
        if (got < 0)
            break;
        if (got < room) {
            t->n += got;
            return;
        }
        const int64_t cap = 2 * t->cap + got + 64;
        char *s = realloc(t->s, (size_t)cap);
        if (s == nullptr)
            break;
        t->s = s;
        t->cap = cap;
    }
    t->bad = true;
}

jaos_status jm_tree_proof_write(jaos_model *m, const char *path)
{
    const bool gz = jm_path_is_gz(path);
    const char *const claim = m->solve_status == JAOS_SOLVE_INFEASIBLE
                                  ? "infeasible"
                              : m->solve_status == JAOS_SOLVE_UNBOUNDED
                                  ? "unbounded" : "optimal";
    char nm[JAOS_NAME_MAX + 1];
    jm_text h = {0};
    jm_text_put(&h, "# JAOS tree proof file, format 3\n# written by JAOS %s\n"
                    "# every number is an integer or a ratio of two, exactly\n"
                    "proof tree 3\nclaims %s\nsense %s\ncolumns %" PRId64
                    "\nrows %" PRId64 "\n%s", JAOS_VERSION_STRING, claim,
                m->sense == JAOS_MAXIMIZE ? "max" : "min", m->num_col,
                m->num_row, m->cfg.exact_decimal ? "data decimal\n" : "");
    for (int64_t j = 0; !h.bad && j < m->num_col; j++) {
        h.bad = jaos_col_name(m, j, nm, sizeof nm) != JAOS_OK;
        jm_text_put(&h, "col %s\n", nm);
    }
    for (int64_t i = 0; !h.bad && i < m->num_row; i++) {
        h.bad = jaos_row_name(m, i, nm, sizeof nm) != JAOS_OK;
        jm_text_put(&h, "row %s\n", nm);
    }
    static const char tail[] = "end\n";
    const size_t nt = strlen(m->exact_tree);
    char *packed = nullptr;
    int64_t np = 0;
    if (gz && !h.bad) {
        char *all = malloc((size_t)h.n + nt + sizeof tail);
        h.bad = all == nullptr;
        if (all != nullptr) {
            memcpy(all, h.s, (size_t)h.n);
            memcpy(all + h.n, m->exact_tree, nt);
            memcpy(all + h.n + nt, tail, sizeof tail);
            h.bad = !jm_gzip(all, h.n + (int64_t)(nt + sizeof tail - 1), &packed,
                             &np);
        }
        free(all);
    }
    if (h.bad) {
        jm_text_free(&h);
        free(packed);
        jm_set_err(m, "out of memory");
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    FILE *const f = fopen(path, "wb");
    if (f == nullptr) {
        jm_text_free(&h);
        free(packed);
        jm_set_err(m, "cannot open '%s' for writing", path);
        return JAOS_ERR_IO;
    }
    bool ok = gz ? fwrite(packed, 1, (size_t)np, f) == (size_t)np
                 : fwrite(h.s, 1, (size_t)h.n, f) == (size_t)h.n &&
                   fwrite(m->exact_tree, 1, nt, f) == nt &&
                   fwrite(tail, 1, sizeof tail - 1, f) == sizeof tail - 1;
    ok = fclose(f) == 0 && ok;
    jm_text_free(&h);
    free(packed);
    if (!ok) {
        remove(path);
        jm_set_err(m, "cannot write '%s'", path);
        return JAOS_ERR_IO;
    }
    return JAOS_OK;
}

typedef struct {
    int64_t col;
    jm_rational a;
} tterm;

typedef struct {
    int64_t from, to;
    jm_rational lo, hi;
    bool has_lo, has_hi, whole, fires_at;
    int64_t switch_col;
} trow;

typedef struct {
    jm_rational lo, hi;
    bool has_lo, has_hi;
} tbox;

typedef struct {
    int64_t col;
    tbox was;
} tundo;

typedef struct {
    char kind;
    int64_t who, at, mark, nrow, nterm;
    bool up, second;
} tframe;

typedef enum {
    TREE_OK = 0,
    TREE_BROKEN,
    TREE_BAD_FILE,
    TREE_NO_LIMBS,
    TREE_NO_MEMORY,
} tres;

typedef struct {
    jaos_model *m;
    const char *path;
    jaos_proof_report *out;
    char *at;
    int64_t line;
    const char *what;

    bool decimal, saw_claim, saw_point, has_best, has_grain, done;
    int64_t form;
    jaos_proof_kind kind;
    double sigma;
    int64_t nc, nr, ncol_named, nrow_named;
    int64_t *col_of, *row_of;
    bool *named;

    tterm *term;
    int64_t nterm, term_cap;
    trow *row;
    int64_t nrow, row_cap;
    tbox *box;
    int64_t nempty;
    tundo *undo;
    int64_t nundo, undo_cap;
    tframe *frame;
    int64_t depth, frame_cap;

    jm_rational *cost, offset, best, grain;
    bool quadratic;
    jm_symmetric q;
    jm_rational *at_x;
    int64_t *xlist, nx;
    jm_rational *d;
    int64_t *touched, ntouched;
    bool *mark, *high, *drop;
    int64_t high_cap;
    jm_rational *point, *ray;
    jm_rational *w;
    int64_t *wrow, nw, w_cap;

    jm_rational L, t, u, b, y, f0, g0;
    int64_t nodes;
} tcheck;

#define TQ(expr) do { if (!(expr)) return TREE_NO_LIMBS; } while (0)
#define TRY(expr) do { const tres r_ = (expr); if (r_ != TREE_OK) return r_; } while (0)

static tres bad_file(tcheck *C, const char *what)
{
    C->what = what;
    return TREE_BAD_FILE;
}

static char *word(char **p)
{
    char *s = *p;
    while (*s == ' ')
        s++;
    if (*s == '\0')
        return nullptr;
    char *e = s;
    while (*e != '\0' && *e != ' ')
        e++;
    if (*e != '\0')
        *e++ = '\0';
    *p = e;
    return s;
}

static bool whole_word(const char *s, int64_t *v)
{
    if (s == nullptr || *s == '\0')
        return false;
    char *e = nullptr;
    errno = 0;
    const long long got = strtoll(s, &e, 10);
    *v = (int64_t)got;
    return *e == '\0' && errno == 0;
}

static bool number_word(const char *s, jm_rational *v)
{
    int64_t k = 0;
    if (strlen(s) <= 18 && whole_word(s, &k)) {
        jm_rational_set_i64(v, k);
        return true;
    }
    return jm_rational_from_decimal(v, s);
}

static tres unread_word(tcheck *C, const char *s, const char *what)
{
    return s != nullptr && jm_rational_is_spelled(s) ? TREE_NO_LIMBS : bad_file(C, what);
}

static tres pair_word(tcheck *C, char *s, int64_t limit, int64_t *k,
                      jm_rational *v)
{
    char *const colon = strchr(s, ':');
    if (colon == nullptr)
        return bad_file(C, "expected an index, a colon and a number");
    *colon = '\0';
    if (!whole_word(s, k) || *k < 0 || *k >= limit)
        return bad_file(C, "an index names nothing in this model");
    if (!number_word(colon + 1, v))
        return unread_word(C, colon + 1, "a number is not an exact rational");
    return TREE_OK;
}

static bool rat_whole(const jm_rational *v)
{
    return jm_rational_is_zero(v) || jm_nat_is_one(&v->den);
}

static bool rat_floor(const jm_rational *v, jm_rational *out)
{
    if (rat_whole(v))
        return jm_rational_copy(out, v);
    jm_nat q = {0}, r = {0}, one = {0};
    jm_bigint n = {0};
    bool ok = jm_nat_divmod(&q, &r, &v->num.mag, &v->den);
    const bool below = jm_rational_sign(v) < 0;
    if (ok && below) {
        jm_nat_set_u64(&one, 1);
        ok = jm_nat_add(&q, &q, &one);
    }
    if (ok) {
        jm_nat_swap(&n.mag, &q);
        n.sign = jm_nat_is_zero(&n.mag) ? 0 : below ? -1 : 1;
        ok = jm_rational_from_bigint(out, &n);
    }
    jm_nat_free(&q);
    jm_nat_free(&r);
    jm_nat_free(&one);
    jm_bigint_free(&n);
    return ok;
}

static bool value_of(const tcheck *C, jm_rational *r, double d)
{
    return jm_rational_from_value(r, d, C->decimal);
}

static bool semi_col(const jaos_model *m, int64_t j)
{
    return m->col_semi != nullptr && m->col_semi[j] && m->col_lower[j] > 0.0;
}

static bool rat_is(const jm_rational *a, const jm_rational *b, int sign)
{
    int c = 0;
    return jm_rational_cmp_checked(a, b, &c) && (c > 0) - (c < 0) == sign;
}

static bool box_empty(const tbox *b)
{
    return b->has_lo && b->has_hi && rat_is(&b->lo, &b->hi, 1);
}

static tres box_touch(tcheck *C, int64_t j, tbox **out)
{
    if (!JM_GROW(C->undo, C->undo_cap, C->nundo + 1))
        return TREE_NO_MEMORY;
    tundo *const u = &C->undo[C->nundo];
    *u = (tundo){ .col = j };
    tbox *const b = &C->box[j];
    u->was.has_lo = b->has_lo;
    u->was.has_hi = b->has_hi;
    C->nundo++;
    TQ((!b->has_lo || jm_rational_copy(&u->was.lo, &b->lo)) &&
       (!b->has_hi || jm_rational_copy(&u->was.hi, &b->hi)));
    C->nempty -= box_empty(b);
    *out = b;
    return TREE_OK;
}

static tres box_cut(tcheck *C, int64_t j, const jm_rational *v, bool upper)
{
    tbox *b = nullptr;
    TRY(box_touch(C, j, &b));
    jm_rational *const side = upper ? &b->hi : &b->lo;
    bool *const has = upper ? &b->has_hi : &b->has_lo;
    int cmp = 0;
    if (*has)
        TQ(jm_rational_cmp_checked(v, side, &cmp));
    if (!*has || (upper ? cmp < 0 : cmp > 0))
        TQ(jm_rational_copy(side, v));
    *has = true;
    C->nempty += box_empty(b);
    return TREE_OK;
}

static tres row_cut(tcheck *C, int64_t i, const jm_rational *v, bool upper)
{
    if (!JM_GROW(C->undo, C->undo_cap, C->nundo + 1))
        return TREE_NO_MEMORY;
    trow *const r = &C->row[i];
    tundo *const u = &C->undo[C->nundo];
    *u = (tundo){ .col = C->nc + i };
    u->was.has_lo = r->has_lo;
    u->was.has_hi = r->has_hi;
    C->nundo++;
    TQ((!r->has_lo || jm_rational_copy(&u->was.lo, &r->lo)) &&
       (!r->has_hi || jm_rational_copy(&u->was.hi, &r->hi)));
    jm_rational *const side = upper ? &r->hi : &r->lo;
    bool *const has = upper ? &r->has_hi : &r->has_lo;
    int cmp = 0;
    if (*has)
        TQ(jm_rational_cmp_checked(v, side, &cmp));
    if (!*has || (upper ? cmp < 0 : cmp > 0))
        TQ(jm_rational_copy(side, v));
    *has = true;
    return TREE_OK;
}

static void row_undo(tcheck *C, tundo *u)
{
    trow *const r = &C->row[u->col - C->nc];
    jm_rational_swap(&r->lo, &u->was.lo);
    jm_rational_swap(&r->hi, &u->was.hi);
    r->has_lo = u->was.has_lo;
    r->has_hi = u->was.has_hi;
    jm_rational_free(&u->was.lo);
    jm_rational_free(&u->was.hi);
}

static void box_undo(tcheck *C, int64_t mark)
{
    while (C->nundo > mark) {
        tundo *const u = &C->undo[--C->nundo];
        if (u->col >= C->nc) {
            row_undo(C, u);
            continue;
        }
        tbox *const b = &C->box[u->col];
        C->nempty -= box_empty(b);
        jm_rational_swap(&b->lo, &u->was.lo);
        jm_rational_swap(&b->hi, &u->was.hi);
        b->has_lo = u->was.has_lo;
        b->has_hi = u->was.has_hi;
        C->nempty += box_empty(b);
        jm_rational_free(&u->was.lo);
        jm_rational_free(&u->was.hi);
    }
}

static bool row_active(const tcheck *C, const trow *r)
{
    if (r->switch_col < 0)
        return true;
    const tbox *const b = &C->box[r->switch_col];
    jm_rational v = {0};
    jm_rational_set_i64(&v, r->fires_at ? 1 : 0);
    const bool on = b->has_lo && b->has_hi && rat_is(&b->lo, &v, 0) &&
                    rat_is(&b->hi, &v, 0);
    jm_rational_free(&v);
    return on;
}

static tres row_side(tcheck *C, int64_t i, bool upper, const jm_rational **side)
{
    const trow *const r = &C->row[i];
    if (!(upper ? r->has_hi : r->has_lo) || !row_active(C, r)) {
        C->out->bad_row = i < C->nr ? i : -1;
        return TREE_BROKEN;
    }
    *side = upper ? &r->hi : &r->lo;
    return TREE_OK;
}

static void touch(tcheck *C, int64_t j)
{
    if (C->mark[j])
        return;
    C->mark[j] = true;
    C->touched[C->ntouched++] = j;
    jm_rational_set_zero(&C->d[j]);
}

static void untouch(tcheck *C)
{
    for (int64_t k = 0; k < C->ntouched; k++)
        C->mark[C->touched[k]] = false;
    C->ntouched = 0;
}

static tres add_row(tcheck *C, int64_t i, const jm_rational *y, bool minus)
{
    for (int64_t k = C->row[i].from; k < C->row[i].to; k++) {
        const int64_t j = C->term[k].col;
        touch(C, j);
        TQ(jm_rational_mul(&C->t, &C->term[k].a, y));
        TQ(minus ? jm_rational_sub(&C->d[j], &C->d[j], &C->t)
                 : jm_rational_add(&C->d[j], &C->d[j], &C->t));
        C->out->terms++;
    }
    return TREE_OK;
}

static tres read_linear_at(tcheck *C, char **p, const char *stop)
{
    for (char *s = word(p); s != nullptr; s = word(p)) {
        if (stop != nullptr && strcmp(s, stop) == 0)
            return TREE_OK;
        int64_t j = -1;
        TRY(pair_word(C, s, C->nc, &j, &C->y));
        j = C->col_of[j];
        if (!C->quadratic || C->nx >= C->nc)
            return bad_file(C, "a linearization point needs a quadratic objective");
        jm_rational_swap(&C->at_x[j], &C->y);
        C->xlist[C->nx++] = j;
    }
    return stop == nullptr ? TREE_OK : bad_file(C, "a record ends too soon");
}

static tres read_weights(tcheck *C, char **p, const char *stop)
{
    for (int64_t k = 0; k < C->nx; k++)
        jm_rational_set_zero(&C->at_x[C->xlist[k]]);
    C->nx = 0;
    int64_t e = 0;
    if (!whole_word(word(p), &e) || e < -4096 || e > 4096)
        return bad_file(C, "the weights need their power of two first");
    C->nw = 0;
    for (char *s = word(p); s != nullptr; s = word(p)) {
        if (stop != nullptr && strcmp(s, stop) == 0)
            return TREE_OK;
        if (strcmp(s, "@") == 0)
            return read_linear_at(C, p, stop);
        int64_t i = -1;
        TRY(pair_word(C, s, C->nrow, &i, &C->y));
        const int64_t had = C->w_cap;
        if (C->nw + 1 > C->w_cap) {
            const int64_t cap = 2 * C->w_cap + 16;
            jm_rational *w = realloc(C->w, (size_t)cap * sizeof *w);
            if (w == nullptr)
                return TREE_NO_MEMORY;
            memset(w + had, 0, (size_t)(cap - had) * sizeof *w);
            C->w = w;
            int64_t *wr = realloc(C->wrow, (size_t)cap * sizeof *wr);
            if (wr == nullptr)
                return TREE_NO_MEMORY;
            C->wrow = wr;
            C->w_cap = cap;
        }
        TQ(jm_rational_scale2(&C->y, -e));
        jm_rational_swap(&C->w[C->nw], &C->y);
        C->wrow[C->nw++] = i;
    }
    return stop == nullptr ? TREE_OK : bad_file(C, "a record ends too soon");
}

static tres add_slope(tcheck *C)
{
    for (int64_t k = 0; k < C->nx; k++) {
        const int64_t i = C->xlist[k];
        if (jm_rational_is_zero(&C->at_x[i]))
            continue;
        for (int64_t p = C->q.start[i]; p < C->q.start[i + 1]; p++) {
            const int64_t j = C->q.index[p];
            touch(C, j);
            TQ(jm_rational_from_value(&C->t, C->q.value[p], C->decimal) &&
               jm_rational_mul(&C->t, &C->t, &C->at_x[i]) &&
               jm_rational_add(&C->d[j], &C->d[j], &C->t) &&
               jm_rational_mul(&C->t, &C->t, &C->at_x[j]) &&
               jm_rational_scale2(&C->t, -1) &&
               jm_rational_sub(&C->L, &C->L, &C->t));
            C->out->terms++;
        }
    }
    return TREE_OK;
}

static tres bound_from_weights(tcheck *C, bool with_cost)
{
    untouch(C);
    if (with_cost) {
        TQ(jm_rational_copy(&C->L, &C->offset));
        for (int64_t j = 0; j < C->nc; j++)
            if (!jm_rational_is_zero(&C->cost[j])) {
                touch(C, j);
                TQ(jm_rational_copy(&C->d[j], &C->cost[j]));
            }
        TRY(add_slope(C));
    } else {
        jm_rational_set_zero(&C->L);
    }
    for (int64_t k = 0; k < C->nw; k++) {
        const int32_t sg = jm_rational_sign(&C->w[k]);
        if (sg == 0)
            continue;
        const jm_rational *side = nullptr;
        TRY(row_side(C, C->wrow[k], sg < 0, &side));
        TQ(jm_rational_mul(&C->t, &C->w[k], side) &&
           jm_rational_add(&C->L, &C->L, &C->t));
        TRY(add_row(C, C->wrow[k], &C->w[k], true));
    }
    for (int64_t k = 0; k < C->ntouched; k++) {
        const int64_t j = C->touched[k];
        const int32_t sg = jm_rational_sign(&C->d[j]);
        if (sg == 0)
            continue;
        const tbox *const b = &C->box[j];
        if (!(sg < 0 ? b->has_hi : b->has_lo)) {
            C->out->bad_col = j;
            return TREE_BROKEN;
        }
        TQ(jm_rational_mul(&C->t, &C->d[j], sg < 0 ? &b->hi : &b->lo) &&
           jm_rational_add(&C->L, &C->L, &C->t));
    }
    return TREE_OK;
}

static tres beats_nothing(tcheck *C, const jm_rational *bound, bool *closed)
{
    int cmp = 0;
    *closed = false;
    if (!C->has_best)
        return TREE_OK;
    if (!C->has_grain) {
        TQ(jm_rational_cmp_checked(bound, &C->best, &cmp));
        *closed = cmp >= 0;
        return TREE_OK;
    }
    TQ(jm_rational_sub(&C->t, &C->best, &C->grain) &&
       jm_rational_cmp_checked(bound, &C->t, &cmp));
    *closed = cmp > 0;
    return TREE_OK;
}

static tres check_leaf(tcheck *C, char *p, bool ray)
{
    if (C->nempty > 0)
        return TREE_OK;
    TRY(read_weights(C, &p, nullptr));
    TRY(bound_from_weights(C, !ray));
    bool closed = jm_rational_sign(&C->L) > 0;
    if (!ray)
        TRY(beats_nothing(C, &C->L, &closed));
    return closed ? TREE_OK : TREE_BROKEN;
}

static tres check_fix(tcheck *C, char *p)
{
    if (C->form < 2 && (C->nodes > 0 || C->depth > 0))
        return bad_file(C, "a 'fix' record of format 1 belongs before the first "
                           "node");
    TRY(read_weights(C, &p, "="));
    TRY(bound_from_weights(C, true));
    jm_rational *const L = &C->f0;
    jm_rational_swap(L, &C->L);
    char *const from = p;
    for (int pass = 0; pass < 2; pass++) {
        for (char *s = word(&p); s != nullptr; s = word(&p)) {
            char *const c1 = strchr(s, ':');
            char *const c2 = c1 != nullptr ? strchr(c1 + 1, ':') : nullptr;
            int64_t j = -1, v[2] = {0, 0};
            if (c2 == nullptr)
                return bad_file(C, "a fixing needs a column and two bounds");
            *c1 = *c2 = '\0';
            if (!whole_word(s, &j) || j < 0 || j >= C->nc ||
                !whole_word(c1 + 1, &v[0]) || !whole_word(c2 + 1, &v[1]))
                return bad_file(C, "a fixing needs a column and two whole "
                                   "bounds");
            *c1 = *c2 = ':';
            if (p[-1] == '\0' && *p != '\0')
                p[-1] = ' ';
            const int64_t col = C->col_of[j];
            const int32_t sg = C->mark[col] ? jm_rational_sign(&C->d[col]) : 0;
            const tbox *const b = &C->box[col];
            for (int up = 0; up < 2; up++) {
                int cmp = 0;
                jm_rational_set_i64(&C->u, v[up]);
                if (pass == 1) {
                    TRY(box_cut(C, col, &C->u, up == 1));
                    continue;
                }
                const bool has = up ? b->has_hi : b->has_lo;
                if (has)
                    TQ(jm_rational_cmp_checked(&C->u, up ? &b->hi : &b->lo,
                                               &cmp));
                if (has && (up ? cmp >= 0 : cmp <= 0))
                    continue;
                if (sg != (up ? 1 : -1) || !C->m->col_integer[col]) {
                    C->out->bad_col = col;
                    return TREE_BROKEN;
                }
                bool closed = false;
                jm_rational_set_i64(&C->b, up ? v[1] + 1 : v[0] - 1);
                TQ(jm_rational_sub(&C->t, &C->b, up ? &b->lo : &b->hi) &&
                   jm_rational_mul(&C->t, &C->t, &C->d[col]) &&
                   jm_rational_add(&C->b, L, &C->t));
                TRY(beats_nothing(C, &C->b, &closed));
                if (!closed) {
                    C->out->bad_col = col;
                    return TREE_BROKEN;
                }
            }
        }
        p = from;
    }
    return TREE_OK;
}

static tres check_side(tcheck *C, char *p)
{
    int64_t jf = -1, i = -1;
    char *const sj = word(&p), *const ss = word(&p), *const sv = word(&p);
    char *const si = word(&p), *const se = word(&p);
    if (se == nullptr || !whole_word(sj, &jf) || jf < 0 || jf >= C->nc ||
        !whole_word(si, &i) || i < 0 || i >= C->nrow || strlen(ss) != 1 ||
        strlen(se) != 1 || strchr("lu", ss[0]) == nullptr ||
        strchr("lu", se[0]) == nullptr)
        return bad_file(C, "a 'side' record needs a column, a side, a value, a "
                           "row and its end");
    if (!number_word(sv, &C->y))
        return unread_word(C, sv, "a side's value is not an exact rational");
    if (C->form < 2 && (C->nodes > 0 || C->depth > 0))
        return bad_file(C, "a 'side' record of format 1 belongs before the first "
                           "node");
    const int64_t j = C->col_of[jf];
    const bool up = ss[0] == 'u', end = se[0] == 'u';
    const jm_rational *side = nullptr;
    TRY(row_side(C, i, end, &side));
    TQ(jm_rational_copy(&C->L, side));
    const jm_rational *own = nullptr;
    for (int64_t k = C->row[i].from; k < C->row[i].to; k++) {
        const tterm *const a = &C->term[k];
        if (a->col == j) {
            own = &a->a;
            continue;
        }
        const bool high = (jm_rational_sign(&a->a) < 0) == end;
        const tbox *const b = &C->box[a->col];
        if (!(high ? b->has_hi : b->has_lo)) {
            C->out->bad_col = a->col;
            return TREE_BROKEN;
        }
        TQ(jm_rational_mul(&C->t, &a->a, high ? &b->hi : &b->lo) &&
           jm_rational_sub(&C->L, &C->L, &C->t));
        C->out->terms++;
    }
    if (own == nullptr || ((jm_rational_sign(own) > 0) == end) != up) {
        C->out->bad_row = i;
        return TREE_BROKEN;
    }
    TQ(jm_rational_div(&C->b, &C->L, own));
    if (C->m->col_integer[j]) {
        if (!up)
            jm_rational_neg(&C->b);
        TQ(rat_floor(&C->b, &C->b));
        if (!up)
            jm_rational_neg(&C->b);
    }
    int cmp = 0;
    TQ(jm_rational_cmp_checked(&C->y, &C->b, &cmp));
    if (up ? cmp < 0 : cmp > 0) {
        C->out->bad_col = j;
        return TREE_BROKEN;
    }
    return box_cut(C, j, &C->y, up);
}

static tres mir_weight(tcheck *C, const jm_rational *g, bool high, bool whole,
                       jm_rational *out)
{
    TQ(jm_rational_copy(&C->t, g));
    if (high)
        jm_rational_neg(&C->t);
    if (whole) {
        int cmp = 0;
        TQ(rat_floor(&C->t, &C->u) && jm_rational_sub(&C->t, &C->t, &C->u) &&
           jm_rational_cmp_checked(&C->t, &C->f0, &cmp));
        if (cmp > 0) {
            jm_rational_set_i64(&C->u, 1);
            TQ(jm_rational_sub(&C->t, &C->u, &C->t));
        }
        TQ(jm_rational_mul(out, &C->t, cmp > 0 ? &C->f0 : &C->g0));
    } else {
        const bool below = jm_rational_sign(&C->t) < 0;
        if (below)
            jm_rational_neg(&C->t);
        TQ(jm_rational_mul(out, &C->t, below ? &C->f0 : &C->g0));
    }
    if (high)
        jm_rational_neg(out);
    return TREE_OK;
}

static bool settled(const tcheck *C, const tbox *b)
{
    return C->form >= 2 && b->has_lo && b->has_hi && rat_is(&b->lo, &b->hi, 0);
}

static tres mir_row(tcheck *C)
{
    untouch(C);
    for (int64_t k = 0; k < C->nw; k++)
        TRY(add_row(C, C->wrow[k], &C->w[k], false));
    jm_rational *const beta = &C->L;
    jm_rational_set_zero(beta);
    for (int64_t k = 0; k < C->ntouched; k++) {
        const int64_t j = C->touched[k];
        if (jm_rational_is_zero(&C->d[j]))
            continue;
        const bool high = C->high[j];
        const tbox *const b = &C->box[j];
        if (!(high ? b->has_hi : b->has_lo)) {
            C->out->bad_col = j;
            return TREE_BROKEN;
        }
        TQ(jm_rational_mul(&C->t, &C->d[j], high ? &b->hi : &b->lo) &&
           jm_rational_sub(beta, beta, &C->t));
    }
    for (int64_t k = 0; k < C->nw; k++) {
        const jm_rational *side = nullptr;
        if (jm_rational_is_zero(&C->w[k]))
            continue;
        TRY(row_side(C, C->wrow[k], C->high[C->nc + C->wrow[k]], &side));
        TQ(jm_rational_mul(&C->t, &C->w[k], side) &&
           jm_rational_add(beta, beta, &C->t));
    }
    TQ(rat_floor(beta, &C->t) && jm_rational_sub(&C->f0, beta, &C->t));
    if (jm_rational_is_zero(&C->f0))
        return TREE_BROKEN;
    jm_rational_set_i64(&C->g0, 1);
    TQ(jm_rational_sub(&C->g0, &C->g0, &C->f0) &&
       jm_rational_mul(beta, &C->f0, &C->g0));
    const int64_t n = C->ntouched;
    for (int64_t k = 0; k < n; k++) {
        const int64_t j = C->touched[k];
        if (jm_rational_is_zero(&C->d[j]))
            continue;
        const bool high = C->high[j];
        const tbox *const at = &C->box[j];
        const jm_rational *const side = high ? &at->hi : &at->lo;
        if (settled(C, at)) {
            jm_rational_set_zero(&C->d[j]);
            continue;
        }
        TRY(mir_weight(C, &C->d[j], high, C->m->col_integer[j] && rat_whole(side),
                       &C->b));
        TQ(jm_rational_mul(&C->t, &C->b, side) &&
           jm_rational_add(beta, beta, &C->t));
        jm_rational_swap(&C->d[j], &C->b);
    }
    for (int64_t k = 0; k < C->nw; k++) {
        const int64_t i = C->wrow[k];
        if (jm_rational_is_zero(&C->w[k]) || C->drop[C->nc + i])
            continue;
        const bool high = C->high[C->nc + i];
        const jm_rational *const side = high ? &C->row[i].hi : &C->row[i].lo;
        jm_rational_neg(&C->w[k]);
        TRY(mir_weight(C, &C->w[k], high, C->row[i].whole && rat_whole(side),
                       &C->y));
        TQ(jm_rational_mul(&C->t, &C->y, side) &&
           jm_rational_add(beta, beta, &C->t));
        TRY(add_row(C, i, &C->y, false));
    }
    return TREE_OK;
}

static tres row_room(tcheck *C, int64_t terms)
{
    if (C->nrow + 1 > C->row_cap) {
        const int64_t cap = 2 * C->row_cap + 16;
        trow *r = realloc(C->row, (size_t)cap * sizeof *r);
        if (r == nullptr)
            return TREE_NO_MEMORY;
        memset(r + C->row_cap, 0, (size_t)(cap - C->row_cap) * sizeof *r);
        C->row = r;
        C->row_cap = cap;
    }
    if (C->nterm + terms > C->term_cap) {
        const int64_t cap = 2 * C->term_cap + terms + 16;
        tterm *t = realloc(C->term, (size_t)cap * sizeof *t);
        if (t == nullptr)
            return TREE_NO_MEMORY;
        memset(t + C->term_cap, 0, (size_t)(cap - C->term_cap) * sizeof *t);
        C->term = t;
        C->term_cap = cap;
    }
    if (C->nc + C->nrow + 1 > C->high_cap) {
        const int64_t cap = 2 * (C->nc + C->nrow) + 16;
        bool *h = realloc(C->high, (size_t)cap * sizeof *h);
        if (h == nullptr)
            return TREE_NO_MEMORY;
        memset(h + C->high_cap, 0, (size_t)(cap - C->high_cap) * sizeof *h);
        C->high = h;
        bool *d = realloc(C->drop, (size_t)cap * sizeof *d);
        if (d == nullptr)
            return TREE_NO_MEMORY;
        memset(d + C->high_cap, 0, (size_t)(cap - C->high_cap) * sizeof *d);
        C->drop = d;
        C->high_cap = cap;
    }
    return TREE_OK;
}

static tres row_reach(tcheck *C, int64_t i, bool end, int64_t j, int64_t one,
                      bool up)
{
    const jm_rational *side = nullptr;
    TRY(row_side(C, i, end, &side));
    TQ(jm_rational_copy(&C->L, side));
    const jm_rational *own = nullptr;
    for (int64_t k = C->row[i].from; k < C->row[i].to; k++) {
        const tterm *const a = &C->term[k];
        if (a->col == j) {
            own = &a->a;
            continue;
        }
        C->out->terms++;
        if (a->col == one) {
            TQ(jm_rational_sub(&C->L, &C->L, &a->a));
            continue;
        }
        const bool high = (jm_rational_sign(&a->a) < 0) == end;
        const tbox *const b = &C->box[a->col];
        if (!(high ? b->has_hi : b->has_lo)) {
            C->out->bad_col = a->col;
            return TREE_BROKEN;
        }
        TQ(jm_rational_mul(&C->t, &a->a, high ? &b->hi : &b->lo) &&
           jm_rational_sub(&C->L, &C->L, &C->t));
    }
    if (own == nullptr || jm_rational_is_zero(own) ||
        ((jm_rational_sign(own) > 0) == end) != up) {
        C->out->bad_row = i < C->nr ? i : -1;
        return TREE_BROKEN;
    }
    TQ(jm_rational_div(&C->b, &C->L, own));
    return TREE_OK;
}

static tres one_at_most(tcheck *C, int64_t i, bool end, int64_t from)
{
    const jm_rational *side = nullptr;
    TRY(row_side(C, i, end, &side));
    TQ(jm_rational_copy(&C->L, side));
    if (!end)
        jm_rational_neg(&C->L);
    int64_t found = 0;
    jm_rational *const low = &C->f0, *const next = &C->g0;
    for (int64_t k = C->row[i].from; k < C->row[i].to; k++) {
        const tterm *const a = &C->term[k];
        TQ(jm_rational_copy(&C->u, &a->a));
        if (!end)
            jm_rational_neg(&C->u);
        bool member = false;
        for (int64_t q = from + 1; q < C->nterm; q++)
            member = member || C->term[q].col == a->col;
        if (!member) {
            const bool high = jm_rational_sign(&C->u) < 0;
            const tbox *const b = &C->box[a->col];
            if (!(high ? b->has_hi : b->has_lo)) {
                C->out->bad_col = a->col;
                return TREE_BROKEN;
            }
            TQ(jm_rational_mul(&C->t, &C->u, high ? &b->hi : &b->lo) &&
               jm_rational_sub(&C->L, &C->L, &C->t));
            continue;
        }
        if (jm_rational_sign(&C->u) <= 0)
            return TREE_BROKEN;
        int cmp = -1;
        if (found > 0)
            TQ(jm_rational_cmp_checked(&C->u, low, &cmp));
        if (cmp < 0) {
            jm_rational_swap(low, next);
            jm_rational_swap(low, &C->u);
        } else {
            if (found > 1)
                TQ(jm_rational_cmp_checked(&C->u, next, &cmp));
            if (found == 1 || cmp < 0)
                jm_rational_swap(next, &C->u);
        }
        found++;
    }
    if (found != C->nterm - from - 1)
        return TREE_BROKEN;
    int cmp = 0;
    TQ(jm_rational_add(&C->t, low, next) &&
       jm_rational_cmp_checked(&C->t, &C->L, &cmp));
    return cmp > 0 ? TREE_OK : TREE_BROKEN;
}

static tres join_member(tcheck *C, char *s, int64_t j, bool up,
                        const jm_rational *want, int64_t from)
{
    char *const c1 = strchr(s, ':');
    char *const c2 = c1 != nullptr ? strchr(c1 + 1, ':') : nullptr;
    int64_t c = -1, i = -1;
    if (c2 != nullptr)
        *c1 = *c2 = '\0';
    if (c2 == nullptr || !whole_word(s, &c) || c < 0 || c >= C->nc ||
        !whole_word(c1 + 1, &i) || i < 0 || i >= C->nrow || strlen(c2 + 1) != 1 ||
        strchr("lu", c2[1]) == nullptr)
        return bad_file(C, "a member of a 'join' needs a column, a row and its end");
    c = C->col_of[c];
    const tbox *const b = &C->box[c];
    jm_rational_set_i64(&C->u, 1);
    if (c == j || !C->m->col_integer[c] || !b->has_lo || !b->has_hi ||
        jm_rational_sign(&b->lo) < 0 || rat_is(&b->hi, &C->u, 1)) {
        C->out->bad_col = c;
        return TREE_BROKEN;
    }
    for (int64_t q = from + 1; q < C->nterm; q++)
        if (C->term[q].col == c)
            return bad_file(C, "a 'join' names a column twice");
    TRY(row_reach(C, i, c2[1] == 'u', j, c, up));
    int cmp = 0;
    TQ(jm_rational_cmp_checked(&C->b, want, &cmp));
    if (up ? cmp > 0 : cmp < 0) {
        C->out->bad_col = c;
        return TREE_BROKEN;
    }
    TRY(row_room(C, 1));
    C->term[C->nterm++].col = c;
    return TREE_OK;
}

static tres check_join(tcheck *C, char *p)
{
    if (C->form < 3)
        return bad_file(C, "a 'join' record needs a file of format 3");
    int64_t j = -1, pack = -1;
    char *const sj = word(&p), *const ss = word(&p), *const sb = word(&p);
    char *const sd = word(&p), *const se = word(&p);
    jm_rational base = {0}, step = {0}, want = {0};
    tres res = TREE_OK;
    if (se == nullptr || !whole_word(sj, &j) || j < 0 || j >= C->nc ||
        strlen(ss) != 1 || strchr("lu", ss[0]) == nullptr ||
        !number_word(sb, &base) || !number_word(sd, &step) ||
        jm_rational_sign(&step) <= 0 || strcmp(se, "=") != 0) {
        res = bad_file(C, "a 'join' record needs a column, a side, its value, a "
                          "step and its members");
        goto out;
    }
    j = C->col_of[j];
    const bool up = ss[0] == 'u';
    const tbox *const b = &C->box[j];
    if (!(up ? b->has_hi : b->has_lo) ||
        rat_is(&base, up ? &b->hi : &b->lo, up ? -1 : 1)) {
        C->out->bad_col = j;
        res = TREE_BROKEN;
        goto out;
    }
    if (!(up ? jm_rational_sub(&want, &base, &step)
             : jm_rational_add(&want, &base, &step))) {
        res = TREE_NO_LIMBS;
        goto out;
    }
    const int64_t from = C->nterm;
    res = row_room(C, 1);
    if (res != TREE_OK)
        goto out;
    jm_rational_set_i64(&C->term[from].a, up ? -1 : 1);
    C->term[C->nterm++].col = j;
    char *s = word(&p);
    for (; res == TREE_OK && s != nullptr && strcmp(s, "=") != 0; s = word(&p))
        res = join_member(C, s, j, up, &want, from);
    if (res != TREE_OK)
        goto out;
    const int64_t n = C->nterm - from - 1;
    if (n == 0 || (n > 1) != (s != nullptr)) {
        res = bad_file(C, "a 'join' of two or more ends with the row that holds "
                          "one of them at most");
        goto out;
    }
    if (n > 1) {
        char *const si = word(&p), *const sd2 = word(&p);
        if (sd2 == nullptr || !whole_word(si, &pack) || pack < 0 ||
            pack >= C->nrow || strlen(sd2) != 1 || strchr("lu", sd2[0]) == nullptr)
            res = bad_file(C, "a 'join' names no such row");
        else
            res = one_at_most(C, pack, sd2[0] == 'u', from);
        if (res != TREE_OK)
            goto out;
    }
    for (int64_t k = from + 1; k < C->nterm; k++) {
        if (!jm_rational_copy(&C->term[k].a, &step)) {
            res = TREE_NO_LIMBS;
            goto out;
        }
        jm_rational_neg(&C->term[k].a);
    }
    if (up)
        jm_rational_neg(&base);
    trow *const r = &C->row[C->nrow++];
    r->from = from;
    r->to = C->nterm;
    r->has_lo = true;
    r->has_hi = r->fires_at = r->whole = false;
    r->switch_col = -1;
    jm_rational_swap(&r->lo, &base);
    C->out->cuts++;
out:
    jm_rational_free(&base);
    jm_rational_free(&step);
    jm_rational_free(&want);
    return res;
}

static tres check_cut(tcheck *C, char *p)
{
    if (C->form < 2 && (C->nodes > 0 || C->depth > 0))
        return bad_file(C, "a 'cut' record of format 1 belongs before the first "
                           "node");
    int64_t part = 0;
    char *const sl = word(&p), *const sb = word(&p), *const sp = word(&p);
    jm_rational scale = {0}, rhs = {0};
    tres res = TREE_OK;
    if (sp == nullptr || !number_word(sl, &scale) || !number_word(sb, &rhs) ||
        !whole_word(sp, &part) || part < 0 || jm_rational_sign(&scale) <= 0) {
        res = bad_file(C, "a 'cut' record needs its scale, its right side and "
                          "its denominator");
        goto out;
    }
    res = row_room(C, 0);
    if (res != TREE_OK)
        goto out;
    const int64_t from = C->nterm;
    char *s = word(&p);
    for (; s != nullptr && strcmp(s, "=") != 0; s = word(&p)) {
        int64_t j = -1;
        res = row_room(C, 1);
        if (res == TREE_OK)
            res = pair_word(C, s, C->nc, &j, &C->term[C->nterm].a);
        if (res != TREE_OK)
            goto out;
        C->term[C->nterm++].col = C->col_of[j];
    }
    if (s == nullptr) {
        res = bad_file(C, "a 'cut' record ends too soon");
        goto out;
    }
    memset(C->high, 0, (size_t)(C->nc + C->nrow) * sizeof *C->high);
    memset(C->drop, 0, (size_t)(C->nc + C->nrow) * sizeof *C->drop);
    for (s = word(&p); s != nullptr && strcmp(s, "=") != 0; s = word(&p)) {
        int64_t k = -1;
        const bool drop = s[0] == 'z' && C->form >= 2;
        const bool row = s[0] == 'r' || drop;
        if ((s[0] != 'c' && !row) || !whole_word(s + 1, &k) || k < 0 ||
            k >= (row ? C->nrow : C->nc)) {
            res = bad_file(C, "a 'cut' record names no such column or row");
            goto out;
        }
        if (drop && !(C->row[k].has_lo && C->row[k].has_hi &&
                      rat_is(&C->row[k].lo, &C->row[k].hi, 0))) {
            C->out->bad_row = k < C->nr ? k : -1;
            res = TREE_BROKEN;
            goto out;
        }
        (drop ? C->drop : C->high)[row ? C->nc + k : C->col_of[k]] = true;
    }
    res = s == nullptr ? bad_file(C, "a 'cut' record ends too soon")
                       : read_weights(C, &p, nullptr);
    if (res == TREE_OK)
        res = mir_row(C);
    bool integral = part > 0;
    for (int64_t k = from; res == TREE_OK && k < C->nterm; k++) {
        tterm *const a = &C->term[k];
        touch(C, a->col);
        jm_rational_set_i64(&C->b, part);
        if (!jm_rational_mul(&C->t, &scale, &a->a) ||
            !jm_rational_sub(&C->d[a->col], &C->d[a->col], &C->t) ||
            !jm_rational_mul(&C->b, &C->b, &a->a))
            res = TREE_NO_LIMBS;
        integral = integral && C->m->col_integer[a->col] && rat_whole(&C->b);
    }
    for (int64_t k = 0; res == TREE_OK && k < C->ntouched; k++) {
        const int64_t j = C->touched[k];
        const int32_t sg = jm_rational_sign(&C->d[j]);
        if (sg == 0)
            continue;
        const tbox *const b = &C->box[j];
        if (!(sg > 0 ? b->has_hi : b->has_lo)) {
            C->out->bad_col = j;
            res = TREE_BROKEN;
        } else if (!jm_rational_mul(&C->t, &C->d[j], sg > 0 ? &b->hi : &b->lo) ||
                   !jm_rational_sub(&C->L, &C->L, &C->t)) {
            res = TREE_NO_LIMBS;
        }
    }
    if (res == TREE_OK && part > 0 && !integral)
        res = TREE_BROKEN;
    if (res == TREE_OK) {
        int cmp = 0;
        bool ok = jm_rational_div(&C->L, &C->L, &scale);
        if (ok && integral) {
            jm_rational_set_i64(&C->b, part);
            ok = jm_rational_mul(&C->L, &C->L, &C->b);
            jm_rational_neg(&C->L);
            ok = ok && rat_floor(&C->L, &C->L);
            jm_rational_neg(&C->L);
            ok = ok && jm_rational_div(&C->L, &C->L, &C->b);
        }
        ok = ok && jm_rational_cmp_checked(&rhs, &C->L, &cmp);
        res = !ok ? TREE_NO_LIMBS : cmp > 0 ? TREE_BROKEN : TREE_OK;
    }
    if (res == TREE_OK) {
        trow *const r = &C->row[C->nrow++];
        r->from = from;
        r->to = C->nterm;
        r->has_lo = true;
        r->has_hi = r->fires_at = false;
        r->whole = C->form >= 2 && part == 1 && rat_whole(&rhs);
        r->switch_col = -1;
        jm_rational_swap(&r->lo, &rhs);
        C->out->cuts++;
    }
out:
    jm_rational_free(&scale);
    jm_rational_free(&rhs);
    return res;
}

typedef struct {
    int64_t at, lo, hi;
    const jm_rational *a;
    jm_rational q;
} thull;

static tres hull_column(tcheck *C, const tterm *a, thull *h, int64_t *box)
{
    const tbox *const b = &C->box[a->col];
    const double lo = b->has_lo ? jm_rational_to_double(&b->lo) : -INFINITY;
    const double hi = b->has_hi ? jm_rational_to_double(&b->hi) : INFINITY;
    if (!C->m->col_integer[a->col] || !(fabs(lo) < 0x1p53) ||
        !(fabs(hi) < 0x1p53) || !rat_whole(&b->lo) || !rat_whole(&b->hi) ||
        !((hi - lo + 1.0) * (double)*box <= (double)TREE_HULL_POINTS)) {
        C->out->bad_col = a->col;
        return TREE_BROKEN;
    }
    h->at = h->lo = (int64_t)lo;
    h->hi = (int64_t)hi;
    h->a = &a->a;
    *box *= hi >= lo ? (int64_t)(hi - lo) + 1 : 1;
    return TREE_OK;
}

static tres hull_holds(tcheck *C, const trow *r, thull *h, int64_t n,
                       const jm_rational *rhs)
{
    for (;;) {
        bool inside = true;
        jm_rational_set_zero(&C->b);
        jm_rational_set_zero(&C->L);
        for (int64_t t = 0; t < n; t++) {
            jm_rational_set_i64(&C->u, h[t].at);
            TQ(jm_rational_mul(&C->t, h[t].a, &C->u) &&
               jm_rational_add(&C->b, &C->b, &C->t) &&
               jm_rational_mul(&C->t, &h[t].q, &C->u) &&
               jm_rational_add(&C->L, &C->L, &C->t));
        }
        C->out->terms += n;
        int low = 0, high = 0, cut = 0;
        TQ((!r->has_lo || jm_rational_cmp_checked(&C->b, &r->lo, &low)) &&
           (!r->has_hi || jm_rational_cmp_checked(&C->b, &r->hi, &high)) &&
           jm_rational_cmp_checked(&C->L, rhs, &cut));
        inside = low >= 0 && high <= 0;
        if (inside && cut < 0)
            return TREE_BROKEN;
        int64_t t = 0;
        while (t < n && h[t].at >= h[t].hi) {
            h[t].at = h[t].lo;
            t++;
        }
        if (t == n)
            return TREE_OK;
        h[t].at++;
    }
}

static tres read_hull(tcheck *C, char *p, int64_t i, const jm_rational *rhs,
                      thull *h)
{
    const trow *const r = &C->row[i];
    const int64_t n = r->to - r->from, from = C->nterm;
    int64_t box = 1;
    bool whole = rat_whole(rhs), empty = false;
    for (int64_t t = 0; t < n; t++) {
        TRY(hull_column(C, &C->term[r->from + t], &h[t], &box));
        empty = empty || h[t].hi < h[t].lo;
    }
    for (char *s = word(&p); s != nullptr; s = word(&p)) {
        int64_t j = -1, t = 0;
        TRY(row_room(C, 1));
        TRY(pair_word(C, s, C->nc, &j, &C->term[C->nterm].a));
        const int64_t col = C->col_of[j];
        while (t < n && C->term[C->row[i].from + t].col != col)
            t++;
        if (t == n) {
            C->out->bad_col = col;
            return TREE_BROKEN;
        }
        whole = whole && rat_whole(&C->term[C->nterm].a);
        TQ(jm_rational_copy(&h[t].q, &C->term[C->nterm].a));
        C->term[C->nterm++].col = col;
    }
    for (int64_t t = 0; t < n; t++)
        h[t].a = &C->term[C->row[i].from + t].a;
    if (!empty)
        TRY(hull_holds(C, &C->row[i], h, n, rhs));
    trow *const made = &C->row[C->nrow++];
    made->from = from;
    made->to = C->nterm;
    made->has_lo = true;
    made->has_hi = made->fires_at = false;
    made->whole = whole;
    made->switch_col = -1;
    TQ(jm_rational_copy(&made->lo, rhs));
    C->out->cuts++;
    return TREE_OK;
}

static tres check_hull(tcheck *C, char *p)
{
    int64_t i = -1;
    char *const si = word(&p), *const sr = word(&p);
    if (C->form < 2 || sr == nullptr || !whole_word(si, &i) || i < 0 ||
        i >= C->nrow || !number_word(sr, &C->y))
        return bad_file(C, "a 'hull' record needs a row of the model and its "
                           "right side, in a file of format 2");
    const int64_t n = C->row[i].to - C->row[i].from;
    if (!row_active(C, &C->row[i]) || n > TREE_HULL_COLS) {
        C->out->bad_row = i < C->nr ? i : -1;
        return TREE_BROKEN;
    }
    thull h[TREE_HULL_COLS] = {0};
    jm_rational rhs = {0};
    tres res = row_room(C, 1);
    jm_rational_swap(&rhs, &C->y);
    if (res == TREE_OK)
        res = read_hull(C, p, i, &rhs, h);
    jm_rational_free(&rhs);
    for (int64_t t = 0; t < TREE_HULL_COLS; t++)
        jm_rational_free(&h[t].q);
    return res;
}

static tres check_form(tcheck *C, char *p)
{
    if (C->form < 2)
        return bad_file(C, "a 'form' record needs a file of format 2");
    TRY(row_room(C, 0));
    const int64_t from = C->nterm;
    for (char *s = word(&p); s != nullptr; s = word(&p)) {
        int64_t j = -1;
        TRY(row_room(C, 1));
        tterm *const a = &C->term[C->nterm];
        TRY(pair_word(C, s, C->nc, &j, &a->a));
        a->col = C->col_of[j];
        if (!C->m->col_integer[a->col] || !rat_whole(&a->a)) {
            C->out->bad_col = a->col;
            return TREE_BROKEN;
        }
        C->nterm++;
    }
    trow *const r = &C->row[C->nrow++];
    r->from = from;
    r->to = C->nterm;
    r->has_lo = r->has_hi = r->fires_at = false;
    r->whole = true;
    r->switch_col = -1;
    return TREE_OK;
}

static tres child_zero(tcheck *C, int64_t j)
{
    jm_rational_set_zero(&C->u);
    TRY(box_cut(C, j, &C->u, false));
    return box_cut(C, j, &C->u, true);
}

static tres child_set(tcheck *C, const tframe *f, bool up)
{
    const jaos_model *const m = C->m;
    box_undo(C, f->mark);
    if (f->kind == 'c' || f->kind == 'r') {
        jm_rational_set_i64(&C->u, up ? f->at + 1 : f->at);
        return f->kind == 'c' ? box_cut(C, f->who, &C->u, !up)
                              : row_cut(C, f->who, &C->u, !up);
    }
    if (f->kind == 'z') {
        if (!up)
            return child_zero(C, f->who);
        const double lo = m->col_lower[f->who];
        TQ(value_of(C, &C->u, m->col_integer[f->who] ? ceil(lo) : lo));
        return box_cut(C, f->who, &C->u, false);
    }
    const int64_t b = m->sos_start[f->who];
    const int64_t keep = f->at + (m->sos_type[f->who] == 1 ? 1 : 0);
    for (int64_t t = b; t < m->sos_start[f->who + 1]; t++)
        if (up ? t - b < keep : t - b > f->at)
            TRY(child_zero(C, m->sos_col[t]));
    return TREE_OK;
}

static tres check_split(tcheck *C, char *p)
{
    char *const sk = word(&p), *const sw = word(&p), *const sa = word(&p);
    char *const sd = word(&p);
    int64_t who = -1, at = 0;
    if (sd == nullptr || strlen(sk) != 1 || strlen(sd) != 1 ||
        !whole_word(sw, &who) || !whole_word(sa, &at) ||
        strchr("ud", sd[0]) == nullptr ||
        strchr(C->form >= 2 ? "czsr" : "czs", sk[0]) == nullptr)
        return bad_file(C, "a 'split' record needs a kind, what it splits, "
                           "where and the side it takes first");
    const jaos_model *const m = C->m;
    const bool set = sk[0] == 's', row = sk[0] == 'r';
    if (who < 0 || who >= (set ? m->num_sos : row ? C->nrow : C->nc) ||
        at <= -((int64_t)1 << 62) || at >= (int64_t)1 << 62)
        return bad_file(C, "a 'split' record names nothing in this model");
    if (!set && !row)
        who = C->col_of[who];
    if (row && (!C->row[who].whole || C->row[who].switch_col >= 0)) {
        C->out->bad_row = who < C->nr ? who : -1;
        return TREE_BROKEN;
    }
    if (sk[0] == 'c' ? !m->col_integer[who]
        : sk[0] == 'z' ? !semi_col(m, who) : false) {
        C->out->bad_col = who;
        return TREE_BROKEN;
    }
    if (!JM_GROW(C->frame, C->frame_cap, C->depth + 1))
        return TREE_NO_MEMORY;
    tframe *const f = &C->frame[C->depth++];
    *f = (tframe){ .kind = sk[0], .who = who, .at = at, .mark = C->nundo,
                   .nrow = C->nrow, .nterm = C->nterm, .up = sd[0] == 'u' };
    return child_set(C, f, f->up);
}

static tres next_open(tcheck *C)
{
    while (C->depth > 0 && C->frame[C->depth - 1].second)
        box_undo(C, C->frame[--C->depth].mark);
    if (C->depth == 0) {
        C->done = true;
        return TREE_OK;
    }
    tframe *const f = &C->frame[C->depth - 1];
    f->second = true;
    C->nrow = f->nrow;
    C->nterm = f->nterm;
    return child_set(C, f, !f->up);
}

static tres grain_of(tcheck *C)
{
    jm_rational_set_zero(&C->grain);
    for (int64_t j = 0; C->quadratic && j < C->nc; j++) {
        const int64_t from = C->q.start[j], to = C->q.start[j + 1];
        if (from == to && jm_rational_is_zero(&C->cost[j]))
            continue;
        if (!C->m->col_integer[j])
            return TREE_OK;
        TQ(jm_rational_copy(&C->b, &C->cost[j]));
        for (int64_t p = from; p < to; p++) {
            TQ(jm_rational_from_value(&C->t, C->q.value[p], C->decimal) &&
               jm_rational_gcd(&C->grain, &C->t));
            if (C->q.index[p] == j)
                TQ(jm_rational_scale2(&C->t, -1) &&
                   jm_rational_add(&C->b, &C->b, &C->t));
        }
        TQ(jm_rational_gcd(&C->grain, &C->b));
    }
    if (C->quadratic) {
        C->has_grain = !jm_rational_is_zero(&C->grain);
        return TREE_OK;
    }
    for (int64_t j = 0; j < C->nc; j++) {
        if (jm_rational_is_zero(&C->cost[j]))
            continue;
        if (!C->m->col_integer[j])
            return TREE_OK;
        TQ(jm_rational_gcd(&C->grain, &C->cost[j]));
    }
    C->has_grain = !jm_rational_is_zero(&C->grain);
    return TREE_OK;
}

static tres model_read(tcheck *C)
{
    const jaos_model *const m = C->m;
    C->sigma = m->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    TQ(value_of(C, &C->offset, C->sigma * m->obj_offset));
    C->quadratic = jm_model_has_quadratic(m);
    if (C->quadratic) {
        if (!jm_symmetric_of(m, C->sigma, &C->q))
            return TREE_NO_MEMORY;
        if (jm_quadratic_psd(m, C->decimal) != JM_PSD_YES)
            return bad_file(C, "the quadratic objective has no exact proof of "
                               "convexity");
    }
    for (int64_t j = 0; j < C->nc; j++) {
        const bool whole = m->col_integer[j];
        const double lo = semi_col(m, j) ? 0.0 : m->col_lower[j];
        const double hi = m->col_upper[j];
        tbox *const b = &C->box[j];
        b->has_lo = isfinite(lo);
        b->has_hi = isfinite(hi);
        TQ(value_of(C, &C->cost[j], C->sigma * m->col_cost[j]) &&
           (!b->has_lo || value_of(C, &b->lo, whole ? ceil(lo) : lo)) &&
           (!b->has_hi || value_of(C, &b->hi, whole ? floor(hi) : hi)));
        C->nempty += box_empty(b);
    }
    for (int64_t i = 0; i < C->nr; i++) {
        TRY(row_room(C, m->ar_start[i + 1] - m->ar_start[i]));
        trow *const r = &C->row[C->nrow++];
        r->from = C->nterm;
        r->has_lo = isfinite(m->row_lower[i]);
        r->has_hi = isfinite(m->row_upper[i]);
        r->switch_col = m->row_ind_col != nullptr ? m->row_ind_col[i] : -1;
        r->fires_at = r->switch_col >= 0 && m->row_ind_val[i] != 0;
        r->whole = true;
        for (int64_t k = m->ar_start[i]; k < m->ar_start[i + 1]; k++) {
            if (m->ar_value[k] == 0.0)
                continue;
            tterm *const t = &C->term[C->nterm++];
            t->col = m->ar_index[k];
            TQ(value_of(C, &t->a, m->ar_value[k]));
            r->whole = r->whole && m->col_integer[t->col] && rat_whole(&t->a);
        }
        r->to = C->nterm;
        TQ((!r->has_lo || value_of(C, &r->lo, m->row_lower[i])) &&
           (!r->has_hi || value_of(C, &r->hi, m->row_upper[i])));
        r->whole = r->whole && (!r->has_lo || rat_whole(&r->lo)) &&
                   (!r->has_hi || rat_whole(&r->hi));
    }
    return grain_of(C);
}

static bool holds_between(const jm_rational *v, const jm_rational *lo, bool has_lo,
                          const jm_rational *hi, bool has_hi, bool *inside)
{
    int a = 0, b = 0;
    const bool ok = (!has_lo || jm_rational_cmp_checked(v, lo, &a)) &&
                    (!has_hi || jm_rational_cmp_checked(v, hi, &b));
    *inside = a >= 0 && b <= 0;
    return ok;
}

static tres check_sets(tcheck *C, bool with_ray)
{
    const jaos_model *const m = C->m;
    for (int64_t k = 0; k < m->num_sos; k++) {
        const int64_t b = m->sos_start[k];
        int64_t first = -1, last = -1;
        for (int64_t t = b; t < m->sos_start[k + 1]; t++) {
            const int64_t j = m->sos_col[t];
            if (jm_rational_is_zero(&C->point[j]) &&
                (!with_ray || jm_rational_is_zero(&C->ray[j])))
                continue;
            first = first < 0 ? t : first;
            last = t;
        }
        if (first >= 0 && last - first >= m->sos_type[k]) {
            C->out->bad_col = m->sos_col[last];
            return TREE_BROKEN;
        }
    }
    return TREE_OK;
}

static tres check_point(tcheck *C)
{
    const jaos_model *const m = C->m;
    bool inside = true;
    TQ(jm_rational_copy(&C->L, &C->offset));
    for (int64_t j = 0; j < C->nc; j++) {
        const jm_rational *const x = &C->point[j];
        const tbox *const b = &C->box[j];
        TQ(holds_between(x, &b->lo, b->has_lo, &b->hi, b->has_hi, &inside));
        if (semi_col(m, j) && inside && !jm_rational_is_zero(x)) {
            int cmp = 0;
            TQ(value_of(C, &C->t, m->col_lower[j]) &&
               jm_rational_cmp_checked(x, &C->t, &cmp));
            inside = cmp >= 0;
        }
        if (!inside || (m->col_integer[j] && !rat_whole(x))) {
            C->out->bad_col = j;
            return TREE_BROKEN;
        }
        TQ(jm_rational_mul(&C->t, &C->cost[j], x) &&
           jm_rational_add(&C->L, &C->L, &C->t));
        for (int64_t p = C->quadratic ? C->q.start[j] : 0;
             C->quadratic && p < C->q.start[j + 1]; p++)
            TQ(jm_rational_from_value(&C->t, C->q.value[p], C->decimal) &&
               jm_rational_mul(&C->t, &C->t, x) &&
               jm_rational_mul(&C->t, &C->t, &C->point[C->q.index[p]]) &&
               jm_rational_scale2(&C->t, -1) &&
               jm_rational_add(&C->L, &C->L, &C->t));
    }
    for (int64_t i = 0; i < C->nr; i++) {
        const trow *const r = &C->row[i];
        if (r->switch_col >= 0) {
            int cmp = 0;
            jm_rational_set_i64(&C->t, r->fires_at ? 1 : 0);
            TQ(jm_rational_cmp_checked(&C->point[r->switch_col], &C->t, &cmp));
            if (cmp != 0)
                continue;
        }
        jm_rational_set_zero(&C->b);
        for (int64_t k = r->from; k < r->to; k++) {
            TQ(jm_rational_mul(&C->t, &C->term[k].a, &C->point[C->term[k].col]) &&
               jm_rational_add(&C->b, &C->b, &C->t));
            C->out->terms++;
        }
        TQ(holds_between(&C->b, &r->lo, r->has_lo, &r->hi, r->has_hi, &inside));
        if (!inside) {
            C->out->bad_row = i;
            return TREE_BROKEN;
        }
    }
    return check_sets(C, false);
}

static tres check_ray(tcheck *C)
{
    const jaos_model *const m = C->m;
    jm_rational_set_zero(&C->L);
    for (int64_t j = 0; j < C->nc; j++) {
        const int32_t sg = jm_rational_sign(&C->ray[j]);
        if (sg == 0)
            continue;
        const tbox *const b = &C->box[j];
        if ((sg > 0 ? b->has_hi : b->has_lo) ||
            (semi_col(m, j) && jm_rational_is_zero(&C->point[j]))) {
            C->out->bad_col = j;
            return TREE_BROKEN;
        }
        TQ(jm_rational_mul(&C->t, &C->cost[j], &C->ray[j]) &&
           jm_rational_add(&C->L, &C->L, &C->t));
    }
    for (int64_t i = 0; i < C->nr; i++) {
        const trow *const r = &C->row[i];
        if (r->switch_col >= 0) {
            if (!jm_rational_is_zero(&C->ray[r->switch_col]))
                continue;
            int cmp = 0;
            jm_rational_set_i64(&C->t, r->fires_at ? 1 : 0);
            TQ(jm_rational_cmp_checked(&C->point[r->switch_col], &C->t, &cmp));
            if (cmp != 0)
                continue;
        }
        jm_rational_set_zero(&C->b);
        for (int64_t k = r->from; k < r->to; k++)
            TQ(jm_rational_mul(&C->t, &C->term[k].a, &C->ray[C->term[k].col]) &&
               jm_rational_add(&C->b, &C->b, &C->t));
        const int32_t sg = jm_rational_sign(&C->b);
        if (sg > 0 ? r->has_hi : sg < 0 && r->has_lo) {
            C->out->bad_row = i;
            return TREE_BROKEN;
        }
    }
    TRY(check_sets(C, true));
    return jm_rational_sign(&C->L) < 0 ? TREE_OK : TREE_BROKEN;
}

static tres read_vector(tcheck *C, char *p, jm_rational *v)
{
    for (char *s = word(&p); s != nullptr; s = word(&p)) {
        int64_t j = -1;
        TRY(pair_word(C, s, C->nc, &j, &C->y));
        jm_rational_swap(&v[C->col_of[j]], &C->y);
    }
    return TREE_OK;
}

static tres read_objective(tcheck *C, char *p)
{
    char *const s = word(&p);
    if (s == nullptr || !number_word(s, &C->best))
        return unread_word(C, s, "the objective is not an exact rational");
    if (C->kind != JAOS_PROOF_FILE_OPTIMAL)
        return bad_file(C, "only an optimum has an objective");
    if (C->sigma < 0.0)
        jm_rational_neg(&C->best);
    C->has_best = true;
    return TREE_OK;
}

static tres named(tcheck *C, char *p, bool col)
{
    char *const nm = word(&p);
    int64_t *const n = col ? &C->ncol_named : &C->nrow_named;
    int64_t at = -1;
    if (nm == nullptr || *n >= (col ? C->nc : C->nr) ||
        (col ? jaos_col_index(C->m, nm, &at)
             : jaos_row_index(C->m, nm, &at)) != JAOS_OK)
        return bad_file(C, "a name is none of this model's");
    bool *const seen = &C->named[col ? at : C->nc + at];
    if (*seen)
        return bad_file(C, "a name appears twice");
    if (!col && at != *n)
        return bad_file(C, "the rows are not in this model's order");
    *seen = true;
    (col ? C->col_of : C->row_of)[(*n)++] = at;
    return TREE_OK;
}

static tres read_count(tcheck *C, char *p, int64_t want)
{
    int64_t v = -1;
    if (!whole_word(word(&p), &v) || v != want)
        return bad_file(C, "the proof is for a model of another size");
    return TREE_OK;
}

static tres read_claim(tcheck *C, char *p)
{
    const char *const s = word(&p);
    static const char *const names[] = {"optimal", "infeasible", "unbounded"};
    for (int k = 0; s != nullptr && k < 3; k++)
        if (strcmp(s, names[k]) == 0) {
            C->kind = C->out->kind = (jaos_proof_kind)k;
            C->saw_claim = true;
            return TREE_OK;
        }
    return bad_file(C, "a tree proves an optimum, an infeasibility or an "
                       "unboundedness");
}

static tres head_record(tcheck *C, const char *k, char *p, bool *used)
{
    *used = true;
    if (strcmp(k, "proof") == 0) {
        (void)word(&p);
        char *const v = word(&p);
        C->form = 1;
        return v == nullptr || (whole_word(v, &C->form) && C->form >= 1 &&
                                C->form <= 3)
                   ? TREE_OK : bad_file(C, "a tree proof of another format");
    }
    if (strcmp(k, "claims") == 0)
        return read_claim(C, p);
    if (strcmp(k, "sense") == 0) {
        const char *const s = word(&p);
        return s != nullptr && strcmp(s, C->m->sense == JAOS_MAXIMIZE
                                             ? "max" : "min") == 0
                   ? TREE_OK
                   : bad_file(C, "the objective sense is not this model's");
    }
    if (strcmp(k, "columns") == 0)
        return read_count(C, p, C->nc);
    if (strcmp(k, "rows") == 0)
        return read_count(C, p, C->nr);
    if (strcmp(k, "data") == 0) {
        const char *const s = word(&p);
        C->decimal = s != nullptr && strcmp(s, "decimal") == 0;
        return C->decimal || (s != nullptr && strcmp(s, "binary") == 0)
                   ? TREE_OK : bad_file(C, "the data is binary or decimal");
    }
    if (strcmp(k, "col") == 0)
        return named(C, p, true);
    if (strcmp(k, "row") == 0)
        return named(C, p, false);
    *used = false;
    return TREE_OK;
}

static tres body_record(tcheck *C, const char *k, char *p)
{
    if (C->done)
        return bad_file(C, "a record follows a tree that has closed");
    if (strcmp(k, "objective") == 0)
        return read_objective(C, p);
    if (strcmp(k, "point") == 0) {
        C->saw_point = true;
        return read_vector(C, p, C->point);
    }
    if (strcmp(k, "ray") == 0)
        return C->kind == JAOS_PROOF_FILE_UNBOUNDED
                   ? read_vector(C, p, C->ray)
                   : bad_file(C, "only an unbounded answer has a ray");
    if (C->kind == JAOS_PROOF_FILE_UNBOUNDED)
        return bad_file(C, "an unbounded answer needs a point and a ray alone");
    if (strcmp(k, "side") == 0)
        return check_side(C, p);
    if (strcmp(k, "cut") == 0)
        return check_cut(C, p);
    if (strcmp(k, "join") == 0)
        return check_join(C, p);
    if (strcmp(k, "fix") == 0)
        return check_fix(C, p);
    if (strcmp(k, "form") == 0)
        return check_form(C, p);
    if (strcmp(k, "hull") == 0)
        return check_hull(C, p);
    C->nodes++;
    if (strcmp(k, "split") == 0)
        return check_split(C, p);
    if (strcmp(k, "bound") == 0)
        TRY(check_leaf(C, p, false));
    else if (strcmp(k, "farkas") == 0)
        TRY(check_leaf(C, p, true));
    else if (strcmp(k, "empty") != 0)
        return bad_file(C, "not a record of a tree proof");
    else if (C->nempty == 0)
        return TREE_BROKEN;
    return next_open(C);
}

static tres run_file(tcheck *C)
{
    bool body = false, ended = false;
    for (char *next = C->at; next != nullptr && *next != '\0';) {
        char *const line = next;
        char *const nl = strchr(line, '\n');
        next = nl != nullptr ? nl + 1 : nullptr;
        if (nl != nullptr)
            *nl = '\0';
        if (nl != nullptr && nl > line && nl[-1] == '\r')
            nl[-1] = '\0';
        C->line++;
        char *p = line;
        const char *const k = word(&p);
        if (k == nullptr || k[0] == '#')
            continue;
        if (strcmp(k, "end") == 0) {
            ended = true;
            continue;
        }
        if (ended)
            return bad_file(C, "a record follows the end");
        bool used = false;
        TRY(head_record(C, k, p, &used));
        if (used && body)
            return bad_file(C, "the head of the file ends where its first "
                               "value starts");
        if (used)
            continue;
        if (!body) {
            if (C->ncol_named != C->nc || C->nrow_named != C->nr || !C->saw_claim)
                return bad_file(C, "the head of the file does not name every "
                                   "column and row, or makes no claim");
            TRY(model_read(C));
            body = true;
        }
        TRY(body_record(C, k, p));
    }
    const bool tree = C->kind != JAOS_PROOF_FILE_UNBOUNDED;
    if (!ended || !body || (tree && !C->done) ||
        (C->kind == JAOS_PROOF_FILE_OPTIMAL && !C->has_best) ||
        (C->kind != JAOS_PROOF_FILE_INFEASIBLE && !C->saw_point))
        return bad_file(C, "the file is not complete");
    C->out->dual = C->kind == JAOS_PROOF_FILE_OPTIMAL;
    if (C->kind == JAOS_PROOF_FILE_INFEASIBLE)
        return TREE_OK;
    box_undo(C, 0);
    TRY(check_point(C));
    C->out->primal = true;
    if (C->kind == JAOS_PROOF_FILE_UNBOUNDED)
        return C->quadratic ? bad_file(C, "a tree proves no quadratic objective "
                                          "unbounded")
                            : check_ray(C);
    int cmp = 1;
    TQ(jm_rational_cmp_checked(&C->L, &C->best, &cmp));
    C->out->objective = cmp == 0;
    return cmp == 0 ? TREE_OK : TREE_BROKEN;
}

bool jm_proof_is(const char *text, const char *form)
{
    const size_t n = strlen(form);
    for (;;) {
        text += strspn(text, " \t\r\n");
        if (*text != '#')
            break;
        text += strcspn(text, "\n");
    }
    if (strncmp(text, "proof ", 6) != 0)
        return false;
    text += 6 + strspn(text + 6, " \t");
    return strncmp(text, form, n) == 0 && strspn(text + n, " \t\r\n") > 0;
}

static void check_free(tcheck *C)
{
    const int64_t nc = C->nc;
    for (int64_t k = 0; C->term != nullptr && k < C->term_cap; k++)
        jm_rational_free(&C->term[k].a);
    for (int64_t i = 0; C->row != nullptr && i < C->row_cap; i++) {
        jm_rational_free(&C->row[i].lo);
        jm_rational_free(&C->row[i].hi);
    }
    if (C->box != nullptr)
        box_undo(C, 0);
    for (int64_t j = 0; C->box != nullptr && j < nc; j++) {
        jm_rational_free(&C->box[j].lo);
        jm_rational_free(&C->box[j].hi);
    }
    jm_symmetric_free(&C->q);
    free(C->xlist);
    jm_rational *const wide[] = {C->cost, C->d, C->point, C->ray, C->at_x};
    for (size_t k = 0; k < sizeof wide / sizeof *wide; k++)
        jm_rational_free_array(wide[k], wide[k] != nullptr ? nc : 0);
    jm_rational_free_array(C->w, C->w_cap);
    jm_rational *const one[] = {&C->offset, &C->best, &C->grain, &C->L, &C->t,
                                &C->u, &C->b, &C->y, &C->f0, &C->g0};
    for (size_t k = 0; k < sizeof one / sizeof *one; k++)
        jm_rational_free(one[k]);
    free(C->term);
    free(C->row);
    free(C->box);
    free(C->undo);
    free(C->frame);
    free(C->touched);
    free(C->mark);
    free(C->high);
    free(C->drop);
    free(C->wrow);
    free(C->col_of);
    free(C->row_of);
    free(C->named);
}

jaos_status jm_tree_proof_check(jaos_model *m, const char *path, char *text,
                                jaos_proof_report *out)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    const size_t c1 = (size_t)nc + 1, r1 = (size_t)nr + 1;
    tcheck C = { .m = m, .path = path, .out = out, .at = text, .nc = nc, .nr = nr };
    if (jm_model_has_conic(m)) {
        jm_set_err(m, "a tree proof is about linear rows");
        return JAOS_ERR_INVALID_INPUT;
    }
    if (jm_model_ensure_rowwise(m) != JAOS_OK)
        return JAOS_ERR_OUT_OF_MEMORY;
    C.box = calloc(c1, sizeof *C.box);
    C.cost = calloc(c1, sizeof *C.cost);
    C.d = calloc(c1, sizeof *C.d);
    C.point = calloc(c1, sizeof *C.point);
    C.ray = calloc(c1, sizeof *C.ray);
    C.at_x = calloc(c1, sizeof *C.at_x);
    C.xlist = calloc(c1, sizeof *C.xlist);
    C.touched = calloc(c1, sizeof *C.touched);
    C.mark = calloc(c1, sizeof *C.mark);
    C.col_of = calloc(c1, sizeof *C.col_of);
    C.row_of = calloc(r1, sizeof *C.row_of);
    C.named = calloc(c1 + r1, sizeof *C.named);
    tres res = C.at_x && C.xlist && C.box && C.cost && C.d && C.point && C.ray && C.touched &&
                       C.mark && C.col_of && C.row_of && C.named
                   ? run_file(&C) : TREE_NO_MEMORY;
    out->nodes = C.nodes;
    jaos_status st = JAOS_OK;
    switch (res) {
    case TREE_OK:
        out->certified = true;
        break;
    case TREE_BROKEN:
        out->at_line = C.line;
        break;
    case TREE_BAD_FILE:
        jm_set_err(m, "%s:%" PRId64 ": %s", path, C.line, C.what);
        st = JAOS_ERR_INVALID_INPUT;
        break;
    case TREE_NO_LIMBS:
        jm_set_err(m, "%s:%" PRId64 ": the check ran out of exact arithmetic; "
                      "raise exact_limbs to judge this file", path, C.line);
        st = JAOS_ERR_NUMERICAL;
        break;
    case TREE_NO_MEMORY:
        jm_set_err(m, "out of memory");
        st = JAOS_ERR_OUT_OF_MEMORY;
        break;
    }
    check_free(&C);
    return st;
}
