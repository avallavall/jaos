/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "jaos_sys.h"
#include <ctype.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr double QPLIB_INF = 1e20;

typedef struct {
    jaos_model *m;
    char *buf;
    int64_t len, pos, line;
    char kind[4];
    int64_t *qri, *qci;
    double  *qvv;
    int64_t nqoff, qoff_cap;
    jm_pairs qmap;
    jaos_obj_sense sense;
    int64_t nvar, ncon;
    double *cost, *cl, *cu, *rl, *ru, *quad;
    bool *cint;
    int64_t *ei, *ej;
    double *ev;
    int64_t nent, ecap, jcap, vcap;
    int64_t *ki, *kh, *kk;
    double *kv;
    int64_t nkq, kicap, khcap, kkcap, kvcap;
    double offset, inf;
    char **cname, **rname;
    char *pname;
} qp;

#define FAIL(...) \
    do { \
        jm_set_err(p->m, __VA_ARGS__); \
        return JAOS_ERR_INVALID_INPUT; \
    } while (0)

#define FAIL_OOM() \
    do { \
        jm_set_err(p->m, "out of memory"); \
        return JAOS_ERR_OUT_OF_MEMORY; \
    } while (0)

static bool q_next(qp *p, char **out)
{
    for (;;) {
        if (p->pos >= p->len)
            return false;
        char *s = p->buf + p->pos;
        char *e = memchr(s, '\n', (size_t)(p->len - p->pos));
        if (e == nullptr) {
            p->pos = p->len;
        } else {
            *e = '\0';
            p->pos = (e - p->buf) + 1;
        }
        p->line++;
        char *hash = strchr(s, '#');
        if (hash != nullptr)
            *hash = '\0';
        char *bang = strchr(s, '!');
        if (bang != nullptr)
            *bang = '\0';
        size_t n = strlen(s);
        while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r'))
            s[--n] = '\0';
        while (*s == ' ' || *s == '\t')
            s++;
        if (*s == '\0' || *s == '%')
            continue;
        *out = s;
        return true;
    }
}

static double q_strtod(const char *s, char **end)
{
    char *e;
    const double v = strtod(s, &e);
    if (e == s || (*e != 'D' && *e != 'd')) {
        *end = e;
        return v;
    }
    const char *q = e + 1;
    if (*q == '+' || *q == '-')
        q++;
    if (!isdigit((unsigned char)*q)) {
        *end = e;
        return v;
    }
    while (isdigit((unsigned char)*q))
        q++;
    const size_t at = (size_t)(e - s), len = (size_t)(q - s);
    char tmp[64];
    if (len >= sizeof tmp) {
        *end = e;
        return v;
    }
    memcpy(tmp, s, len);
    tmp[len] = '\0';
    tmp[at] = 'e';
    char *t;
    const double w = strtod(tmp, &t);
    if (t != tmp + len) {
        *end = e;
        return v;
    }
    *end = (char *)q;
    return w;
}

static jaos_status q_int(qp *p, const char *what, int64_t *v)
{
    char *s;
    if (!q_next(p, &s))
        FAIL("line %" PRId64 ": the file ends where %s was expected",
             p->line, what);
    char *end;
    const long long x = strtoll(s, &end, 10);
    if (end == s)
        FAIL("line %" PRId64 ": expected %s, found '%s'", p->line, what, s);
    *v = x;
    return JAOS_OK;
}

static double q_value(const qp *p, double v)
{
    if (v >= p->inf)
        return INFINITY;
    if (v <= -p->inf)
        return -INFINITY;
    return v;
}

static jaos_status q_num(qp *p, const char *what, double *v)
{
    char *s;
    if (!q_next(p, &s))
        FAIL("line %" PRId64 ": the file ends where %s was expected",
             p->line, what);
    char *end;
    const double x = q_strtod(s, &end);
    if (end == s)
        FAIL("line %" PRId64 ": expected %s, found '%s'", p->line, what, s);
    *v = x;
    return JAOS_OK;
}

static jaos_status q_index_value(qp *p, const char *what, int64_t limit,
                                 int64_t *i, double *v)
{
    char *s;
    if (!q_next(p, &s))
        FAIL("line %" PRId64 ": the file ends inside the %s entries",
             p->line, what);
    char *end;
    const long long k = strtoll(s, &end, 10);
    if (end == s)
        FAIL("line %" PRId64 ": expected an index in the %s entries",
             p->line, what);
    const char *num = end;
    const double x = q_strtod(num, &end);
    if (end == num)
        FAIL("line %" PRId64 ": expected a value in the %s entries",
             p->line, what);
    if (k < 1 || k > limit)
        FAIL("line %" PRId64 ": index %lld in the %s entries is outside 1 to "
             "%" PRId64, p->line, k, what, limit);
    *i = k - 1;
    *v = x;
    return JAOS_OK;
}

static jaos_status q_vector(qp *p, const char *what, int64_t n, double *out,
                            bool bound)
{
    double dflt;
    jaos_status st = q_num(p, what, &dflt);
    if (st != JAOS_OK)
        return st;
    for (int64_t k = 0; k < n; k++)
        out[k] = bound ? q_value(p, dflt) : dflt;
    int64_t count;
    if ((st = q_int(p, what, &count)) != JAOS_OK)
        return st;
    if (count < 0 || count > n)
        FAIL("line %" PRId64 ": %" PRId64 " entries of %s against %" PRId64,
             p->line, count, what, n);
    for (int64_t k = 0; k < count; k++) {
        int64_t i;
        double v;
        if ((st = q_index_value(p, what, n, &i, &v)) != JAOS_OK)
            return st;
        out[i] = bound ? q_value(p, v) : v;
    }
    return JAOS_OK;
}

static jaos_status q_skip_vector(qp *p, const char *what, int64_t n)
{
    double dflt;
    jaos_status st = q_num(p, what, &dflt);
    if (st != JAOS_OK)
        return st;
    int64_t count;
    if ((st = q_int(p, what, &count)) != JAOS_OK)
        return st;
    if (count < 0 || count > n)
        FAIL("line %" PRId64 ": %" PRId64 " entries of %s against %" PRId64,
             p->line, count, what, n);
    for (int64_t k = 0; k < count; k++) {
        int64_t i;
        double v;
        if ((st = q_index_value(p, what, n, &i, &v)) != JAOS_OK)
            return st;
    }
    return JAOS_OK;
}

static jaos_status q_names(qp *p, const char *what, int64_t n, char ***out)
{
    int64_t count;
    jaos_status st = q_int(p, what, &count);
    if (st != JAOS_OK)
        return st;
    if (count < 0 || count > n)
        FAIL("line %" PRId64 ": %" PRId64 " %s against %" PRId64, p->line,
             count, what, n);
    if (count == 0)
        return JAOS_OK;
    char **names = jm_calloc_array(n > 0 ? n : 1, sizeof *names);
    if (names == nullptr)
        FAIL_OOM();
    *out = names;
    for (int64_t k = 0; k < count; k++) {
        char *s;
        if (!q_next(p, &s))
            FAIL("line %" PRId64 ": the file ends inside the %s", p->line,
                 what);
        char *end;
        const long long i = strtoll(s, &end, 10);
        if (end == s || i < 1 || i > n)
            FAIL("line %" PRId64 ": expected an index in the %s", p->line,
                 what);
        while (*end == ' ' || *end == '\t')
            end++;
        if (*end == '\0' || !jm_name_ok(end))
            FAIL("line %" PRId64 ": '%s' is not a name JAOS accepts", p->line,
                 end);
        free(names[i - 1]);
        names[i - 1] = jm_name_copy(end);
        if (names[i - 1] == nullptr)
            FAIL_OOM();
    }
    return JAOS_OK;
}

static jaos_status q_parse(qp *p)
{
    char *s;
    if (!q_next(p, &s))
        FAIL("line 1: an empty file");
    p->pname = jm_name_ok(s) ? jm_name_copy(s) : nullptr;
    if (!q_next(p, &s) || strlen(s) != 3)
        FAIL("line %" PRId64 ": expected the three-letter problem type",
             p->line);
    for (int k = 0; k < 3; k++)
        p->kind[k] = (char)toupper((unsigned char)s[k]);
    p->kind[3] = '\0';
    const char obj = p->kind[0], var = p->kind[1], con = p->kind[2];
    if (obj != 'L' && obj != 'D' && obj != 'C' && obj != 'Q')
        FAIL("line %" PRId64 ": objective type '%c' is not one of L, D, C, Q",
             p->line, obj);
    if (var != 'C' && var != 'B' && var != 'M' && var != 'I' && var != 'G')
        FAIL("line %" PRId64 ": variable type '%c' is not one of C, B, M, I, "
             "G", p->line, var);
    if (con != 'N' && con != 'B' && con != 'L' && con != 'D' && con != 'C' &&
        con != 'Q')
        FAIL("line %" PRId64 ": constraint type '%c' is not one of N, B, L, "
             "D, C, Q", p->line, con);
    const bool rows = con == 'L' || con == 'D' || con == 'C' || con == 'Q';
    const bool qrows = con == 'D' || con == 'C' || con == 'Q';
    if (!q_next(p, &s))
        FAIL("line %" PRId64 ": expected minimize or maximize", p->line);
    for (char *c = s; *c; c++)
        *c = (char)tolower((unsigned char)*c);
    if (strncmp(s, "min", 3) == 0)
        p->sense = JAOS_MINIMIZE;
    else if (strncmp(s, "max", 3) == 0)
        p->sense = JAOS_MAXIMIZE;
    else
        FAIL("line %" PRId64 ": expected minimize or maximize, found '%s'",
             p->line, s);

    jaos_status st;
    if ((st = q_int(p, "the number of variables", &p->nvar)) != JAOS_OK)
        return st;
    if (p->nvar < 0)
        FAIL("line %" PRId64 ": a negative number of variables", p->line);
    if (rows) {
        if ((st = q_int(p, "the number of constraints", &p->ncon)) != JAOS_OK)
            return st;
        if (p->ncon < 0)
            FAIL("line %" PRId64 ": a negative number of constraints", p->line);
    }
    if (!jm_declared_fits(p->nvar, p->len) ||
        !jm_declared_fits(p->ncon, p->len))
        FAIL("line %" PRId64 ": %" PRId64 " variables and %" PRId64
             " constraints in a file of %" PRId64 " bytes; JAOS reads a count "
             "past %" PRId64 " only from a file at least that many bytes long",
             p->line, p->nvar, p->ncon, p->len, JM_READ_DECLARED_FLOOR);
    const int64_t nv = p->nvar > 0 ? p->nvar : 1;
    const int64_t nr = p->ncon > 0 ? p->ncon : 1;
    p->cost = jm_calloc_array(nv, sizeof(double));
    p->cl = jm_calloc_array(nv, sizeof(double));
    p->cu = jm_calloc_array(nv, sizeof(double));
    p->quad = jm_calloc_array(nv, sizeof(double));
    p->cint = jm_calloc_array(nv, sizeof(bool));
    p->rl = jm_calloc_array(nr, sizeof(double));
    p->ru = jm_calloc_array(nr, sizeof(double));
    if (!p->cost || !p->cl || !p->cu || !p->quad || !p->cint || !p->rl ||
        !p->ru)
        FAIL_OOM();

    if (obj != 'L') {
        int64_t nq;
        if ((st = q_int(p, "the number of objective Q entries", &nq)) != JAOS_OK)
            return st;
        for (int64_t k = 0; k < nq; k++) {
            if (!q_next(p, &s))
                FAIL("line %" PRId64 ": the file ends inside the Q entries",
                     p->line);
            char *end;
            const char *at = s;
            const long long i = strtoll(at, &end, 10);
            if (end == at)
                FAIL("line %" PRId64 ": expected a row index in the Q entries",
                     p->line);
            const long long j = strtoll(at = end, &end, 10);
            if (end == at)
                FAIL("line %" PRId64 ": expected a column index in the Q "
                     "entries", p->line);
            const double v = q_strtod(at = end, &end);
            if (end == at)
                FAIL("line %" PRId64 ": expected a value in the Q entries",
                     p->line);
            if (i < 1 || i > p->nvar || j < 1 || j > p->nvar)
                FAIL("line %" PRId64 ": a Q entry names variable %lld or %lld "
                     "outside 1 to %" PRId64, p->line, i, j, p->nvar);
            if (!isfinite(v))
                FAIL("line %" PRId64 ": a Q entry is not finite", p->line);
            if (i == j) {
                p->quad[i - 1] += v;
                if (!isfinite(p->quad[i - 1]))
                    FAIL("line %" PRId64 ": the Q entries on variable %lld "
                         "add up past what a double holds", p->line, i);
                continue;
            }

            int64_t lo = i - 1, hi = j - 1;
            if (lo < hi) {
                const int64_t t = lo;
                lo = hi;
                hi = t;
            }
            int64_t slot = jm_pairs_find(&p->qmap, p->qri, p->qci, lo, hi);
            if (slot < 0) {
                int64_t cap = p->qoff_cap;
                if (!JM_GROW(p->qri, cap, p->nqoff + 1))
                    FAIL_OOM();
                cap = p->qoff_cap;
                if (!JM_GROW(p->qci, cap, p->nqoff + 1))
                    FAIL_OOM();
                cap = p->qoff_cap;
                if (!JM_GROW(p->qvv, cap, p->nqoff + 1))
                    FAIL_OOM();
                p->qoff_cap = cap;
                slot = p->nqoff++;
                p->qri[slot] = lo;
                p->qci[slot] = hi;
                p->qvv[slot] = 0.0;
                if (!jm_pairs_add(&p->qmap, p->qri, p->qci, slot))
                    FAIL_OOM();
            }
            p->qvv[slot] += 0.5 * v;
        }
    }
    if ((st = q_vector(p, "the objective coefficients", p->nvar, p->cost,
                       false)) != JAOS_OK)
        return st;
    if ((st = q_num(p, "the objective constant", &p->offset)) != JAOS_OK)
        return st;

    if (qrows) {
        int64_t nq;
        if ((st = q_int(p, "the number of constraint Q entries", &nq)) != JAOS_OK)
            return st;
        for (int64_t k = 0; k < nq; k++) {
            if (!q_next(p, &s))
                FAIL("line %" PRId64 ": the file ends inside the constraint Q "
                     "entries", p->line);
            char *end;
            const char *at = s;
            const long long i = strtoll(at, &end, 10);
            if (end == at)
                FAIL("line %" PRId64 ": expected a constraint index in the "
                     "constraint Q entries", p->line);
            const long long h = strtoll(at = end, &end, 10);
            if (end == at)
                FAIL("line %" PRId64 ": expected a row index in the constraint "
                     "Q entries", p->line);
            const long long c = strtoll(at = end, &end, 10);
            if (end == at)
                FAIL("line %" PRId64 ": expected a column index in the "
                     "constraint Q entries", p->line);
            const double v = q_strtod(at = end, &end);
            if (end == at)
                FAIL("line %" PRId64 ": expected a value in the constraint Q "
                     "entries", p->line);
            if (i < 1 || i > p->ncon)
                FAIL("line %" PRId64 ": constraint %lld is outside 1 to %"
                     PRId64, p->line, i, p->ncon);
            if (h < 1 || h > p->nvar || c < 1 || c > p->nvar)
                FAIL("line %" PRId64 ": a constraint Q entry names variable "
                     "%lld or %lld outside 1 to %" PRId64, p->line, h, c,
                     p->nvar);
            if (!isfinite(v))
                FAIL("line %" PRId64 ": a constraint Q entry is not finite",
                     p->line);
            if (!JM_GROW(p->ki, p->kicap, p->nkq + 1) ||
                !JM_GROW(p->kh, p->khcap, p->nkq + 1) ||
                !JM_GROW(p->kk, p->kkcap, p->nkq + 1) ||
                !JM_GROW(p->kv, p->kvcap, p->nkq + 1))
                FAIL_OOM();
            p->ki[p->nkq] = i - 1;
            p->kh[p->nkq] = h - 1;
            p->kk[p->nkq] = c - 1;
            p->kv[p->nkq] = h == c ? v : 0.5 * v;
            p->nkq++;
        }
    }
    if (rows) {
        int64_t na;
        if ((st = q_int(p, "the number of constraint entries", &na)) != JAOS_OK)
            return st;
        for (int64_t k = 0; k < na; k++) {
            if (!q_next(p, &s))
                FAIL("line %" PRId64 ": the file ends inside the constraint "
                     "entries", p->line);
            char *end;
            const char *at = s;
            const long long i = strtoll(at, &end, 10);
            if (end == at)
                FAIL("line %" PRId64 ": expected a row index in the constraint "
                     "entries", p->line);
            const long long j = strtoll(at = end, &end, 10);
            if (end == at)
                FAIL("line %" PRId64 ": expected a column index in the "
                     "constraint entries", p->line);
            const double v = q_strtod(at = end, &end);
            if (end == at)
                FAIL("line %" PRId64 ": expected a value in the constraint "
                     "entries", p->line);
            if (i < 1 || i > p->ncon)
                FAIL("line %" PRId64 ": constraint %lld is outside 1 to %"
                     PRId64, p->line, i, p->ncon);
            if (j < 1 || j > p->nvar)
                FAIL("line %" PRId64 ": variable %lld is outside 1 to %" PRId64,
                     p->line, j, p->nvar);
            if (!isfinite(v))
                FAIL("line %" PRId64 ": a constraint entry is not finite",
                     p->line);
            if (!JM_GROW(p->ei, p->ecap, p->nent + 1) ||
                !JM_GROW(p->ej, p->jcap, p->nent + 1) ||
                !JM_GROW(p->ev, p->vcap, p->nent + 1))
                FAIL_OOM();
            p->ei[p->nent] = i - 1;
            p->ej[p->nent] = j - 1;
            p->ev[p->nent] = v;
            p->nent++;
        }
    }
    if ((st = q_num(p, "the value for infinity", &p->inf)) != JAOS_OK)
        return st;
    if (!(p->inf > 0.0))
        FAIL("line %" PRId64 ": the value for infinity is %g; it must be "
             "positive", p->line, p->inf);
    if (rows) {
        if ((st = q_vector(p, "the constraint lower bounds", p->ncon, p->rl,
                           true)) != JAOS_OK)
            return st;
        if ((st = q_vector(p, "the constraint upper bounds", p->ncon, p->ru,
                           true)) != JAOS_OK)
            return st;
    }
    if (var == 'B') {
        for (int64_t j = 0; j < p->nvar; j++) {
            p->cl[j] = 0.0;
            p->cu[j] = 1.0;
            p->cint[j] = true;
        }
    } else if (con != 'N') {
        if ((st = q_vector(p, "the variable lower bounds", p->nvar, p->cl,
                           true)) != JAOS_OK)
            return st;
        if ((st = q_vector(p, "the variable upper bounds", p->nvar, p->cu,
                           true)) != JAOS_OK)
            return st;
    } else {
        for (int64_t j = 0; j < p->nvar; j++) {
            p->cl[j] = -INFINITY;
            p->cu[j] = INFINITY;
        }
    }
    if (var == 'I') {
        for (int64_t j = 0; j < p->nvar; j++)
            p->cint[j] = true;
    } else if (var == 'M' || var == 'G') {
        double *types = jm_calloc_array(nv, sizeof(double));
        if (types == nullptr)
            FAIL_OOM();
        st = q_vector(p, "the variable types", p->nvar, types, false);
        if (st != JAOS_OK) {
            free(types);
            return st;
        }
        for (int64_t j = 0; j < p->nvar; j++) {
            if (types[j] == 0.0)
                continue;
            if (types[j] != 1.0 && types[j] != 2.0) {
                const double bad = types[j];
                free(types);
                FAIL("variable %" PRId64 " has type %g, which is not 0, 1 or "
                     "2", j + 1, bad);
            }
            p->cint[j] = true;
            if (types[j] == 2.0) {
                p->cl[j] = 0.0;
                p->cu[j] = 1.0;
            }
        }
        free(types);
    }
    if ((st = q_skip_vector(p, "the initial primal values", p->nvar)) != JAOS_OK)
        return st;
    if (rows &&
        (st = q_skip_vector(p, "the initial dual values", p->ncon)) != JAOS_OK)
        return st;
    if ((st = q_skip_vector(p, "the initial reduced costs", p->nvar)) != JAOS_OK)
        return st;
    if ((st = q_names(p, "variable names", p->nvar, &p->cname)) != JAOS_OK)
        return st;
    if ((st = q_names(p, "constraint names", p->ncon, &p->rname)) != JAOS_OK)
        return st;
    return JAOS_OK;
}

typedef struct {
    int64_t row, h, k, at;
    double v;
} qk_entry;

static int cmp_qk(const void *pa, const void *pb)
{
    const qk_entry *a = pa, *b = pb;
    if (a->row != b->row)
        return (a->row > b->row) - (a->row < b->row);
    if (a->h != b->h)
        return (a->h > b->h) - (a->h < b->h);
    if (a->k != b->k)
        return (a->k > b->k) - (a->k < b->k);
    return (a->at > b->at) - (a->at < b->at);
}

static jaos_status q_check_rows(qp *p, jaos_model *m)
{
    if (p->nkq == 0)
        return JAOS_OK;
    qk_entry *e = jm_alloc_array(p->nkq, sizeof *e);
    if (e == nullptr) {
        jm_set_err(m, "out of memory");
        return JAOS_ERR_OUT_OF_MEMORY;
    }
    for (int64_t t = 0; t < p->nkq; t++) {
        const int64_t h = p->kh[t] > p->kk[t] ? p->kh[t] : p->kk[t];
        const int64_t k = p->kh[t] > p->kk[t] ? p->kk[t] : p->kh[t];
        e[t] = (qk_entry){p->ki[t], h, k, t, p->kv[t]};
    }
    qsort(e, (size_t)p->nkq, sizeof *e, cmp_qk);
    jaos_status st = JAOS_OK;
    double sum = 0.0;
    for (int64_t t = 0; t < p->nkq && st == JAOS_OK; t++) {
        const bool same = t > 0 && e[t - 1].row == e[t].row &&
                          e[t - 1].h == e[t].h && e[t - 1].k == e[t].k;
        if (same && e[t].h != e[t].k) {
            jm_set_err(m, "constraint %lld gives the Q entry for variables "
                          "%lld and %lld twice, and QPLIB lists each pair of "
                          "the lower triangle once",
                       (long long)e[t].row + 1, (long long)e[t].h + 1,
                       (long long)e[t].k + 1);
            st = JAOS_ERR_INVALID_INPUT;
            break;
        }
        sum = same ? sum + e[t].v : e[t].v;
        if (!isfinite(sum)) {
            jm_set_err(m, "constraint %lld sums its Q entry for variable %lld "
                          "past the largest number", (long long)e[t].row + 1,
                       (long long)e[t].h + 1);
            st = JAOS_ERR_INVALID_INPUT;
        }
    }
    free(e);
    return st;
}

static jaos_status q_build(qp *p)
{
    jaos_model *m = p->m;
    const int64_t nc = p->nvar, nr = p->ncon;
    int64_t *as = jm_calloc_array(nc + 1, sizeof *as);
    int64_t *fill = jm_calloc_array(nc > 0 ? nc : 1, sizeof *fill);
    int64_t *ai = jm_alloc_array(p->nent > 0 ? p->nent : 1, sizeof *ai);
    double *av = jm_alloc_array(p->nent > 0 ? p->nent : 1, sizeof *av);
    jaos_status st = JAOS_ERR_OUT_OF_MEMORY;
    if (as == nullptr || fill == nullptr || ai == nullptr || av == nullptr) {
        jm_set_err(m, "out of memory");
        goto out;
    }
    for (int64_t k = 0; k < p->nent; k++)
        as[p->ej[k] + 1]++;
    for (int64_t j = 0; j < nc; j++)
        as[j + 1] += as[j];
    for (int64_t k = 0; k < p->nent; k++) {
        const int64_t j = p->ej[k];
        const int64_t pos = as[j] + fill[j]++;
        ai[pos] = p->ei[k];
        av[pos] = p->ev[k];
    }
    if ((st = q_check_rows(p, m)) != JAOS_OK)
        goto out;
    st = jaos_load_lp(m, nc, nr, p->sense, p->offset, p->cost, p->cl, p->cu,
                      p->rl, p->ru, p->nent, nc > 0 ? as : nullptr, ai, av);
    if (st != JAOS_OK) {
        if (m->err[0] == '\0')
            jm_set_err(m, "the QPLIB model failed validation");
        goto out;
    }
    bool any_int = false, any_quad = false;
    for (int64_t j = 0; j < nc; j++) {
        any_int |= p->cint[j];
        any_quad |= p->quad[j] != 0.0;
    }
    if (any_int) {
        free(m->col_integer);
        m->col_integer = p->cint;
        p->cint = nullptr;
    }
    if (any_quad && p->nqoff == 0) {
        free(m->col_quad);
        m->col_quad = p->quad;
        p->quad = nullptr;
    } else if (any_quad || p->nqoff > 0) {

        int64_t n = p->nqoff;
        for (int64_t j = 0; j < nc; j++)
            n += p->quad[j] != 0.0;
        int64_t *qr = jm_alloc_array(n > 0 ? n : 1, sizeof *qr);
        int64_t *qc = jm_alloc_array(n > 0 ? n : 1, sizeof *qc);
        double *qv = jm_alloc_array(n > 0 ? n : 1, sizeof *qv);
        if (qr == nullptr || qc == nullptr || qv == nullptr) {
            free(qr); free(qc); free(qv);
            jm_set_err(m, "out of memory");
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto out;
        }
        int64_t at = 0;
        for (int64_t j = 0; j < nc; j++)
            if (p->quad[j] != 0.0) {
                qr[at] = j; qc[at] = j; qv[at] = p->quad[j]; at++;
            }
        for (int64_t k = 0; k < p->nqoff; k++) {
            qr[at] = p->qri[k]; qc[at] = p->qci[k]; qv[at] = p->qvv[k];
            at++;
        }
        st = jaos_set_quadratic(m, at, qr, qc, qv);
        free(qr); free(qc); free(qv);
        if (st != JAOS_OK)
            goto out;
    }
    if (p->nkq > 0) {
        int64_t *start = jm_calloc_array(nr + 1, sizeof *start);
        int64_t *qh = jm_alloc_array(p->nkq, sizeof *qh);
        int64_t *qk = jm_alloc_array(p->nkq, sizeof *qk);
        double *qv = jm_alloc_array(p->nkq, sizeof *qv);
        if (start == nullptr || qh == nullptr ||
            qk == nullptr || qv == nullptr) {
            free(start); free(qh); free(qk); free(qv);
            jm_set_err(m, "out of memory");
            st = JAOS_ERR_OUT_OF_MEMORY;
            goto out;
        }
        for (int64_t t = 0; t < p->nkq; t++)
            start[p->ki[t] + 1]++;
        for (int64_t i = 0; i < nr; i++)
            start[i + 1] += start[i];
        for (int64_t t = 0; t < p->nkq; t++) {
            const int64_t at = start[p->ki[t]]++;
            qh[at] = p->kh[t];
            qk[at] = p->kk[t];
            qv[at] = p->kv[t];
        }
        for (int64_t i = nr; i > 0; i--)
            start[i] = start[i - 1];
        start[0] = 0;
        for (int64_t i = 0; i < nr && st == JAOS_OK; i++)
            if (start[i + 1] > start[i])
                st = jaos_set_row_quadratic(m, i, start[i + 1] - start[i],
                                            qh + start[i], qk + start[i],
                                            qv + start[i]);
        free(start); free(qh); free(qk); free(qv);
        if (st != JAOS_OK)
            goto out;
    }
    if (p->cname != nullptr || p->rname != nullptr) {
        if (p->cname == nullptr) {
            p->cname = jm_calloc_array(nc > 0 ? nc : 1, sizeof *p->cname);
            if (p->cname == nullptr) {
                jm_set_err(m, "out of memory");
                st = JAOS_ERR_OUT_OF_MEMORY;
                goto out;
            }
        }
        if (p->rname == nullptr) {
            p->rname = jm_calloc_array(nr > 0 ? nr : 1, sizeof *p->rname);
            if (p->rname == nullptr) {
                jm_set_err(m, "out of memory");
                st = JAOS_ERR_OUT_OF_MEMORY;
                goto out;
            }
        }
        for (int64_t j = 0; j < nc; j++)
            if (p->cname[j] == nullptr) {
                char tmp[JM_NAME_BUF];
                snprintf(tmp, sizeof tmp, "C%" PRId64, j + 1);
                p->cname[j] = jm_name_copy(tmp);
                if (p->cname[j] == nullptr) {
                    jm_set_err(m, "out of memory");
                    st = JAOS_ERR_OUT_OF_MEMORY;
                    goto out;
                }
            }
        for (int64_t i = 0; i < nr; i++)
            if (p->rname[i] == nullptr) {
                char tmp[JM_NAME_BUF];
                snprintf(tmp, sizeof tmp, "R%" PRId64, i + 1);
                p->rname[i] = jm_name_copy(tmp);
                if (p->rname[i] == nullptr) {
                    jm_set_err(m, "out of memory");
                    st = JAOS_ERR_OUT_OF_MEMORY;
                    goto out;
                }
            }
        jm_model_take_names(m, p->cname, p->rname, nullptr);
        p->cname = nullptr;
        p->rname = nullptr;
    }
    if (p->pname != nullptr) {
        free(m->model_name);
        m->model_name = p->pname;
        p->pname = nullptr;
    }
    st = JAOS_OK;
out:
    free(as);
    free(fill);
    free(ai);
    free(av);
    return st;
}

static void q_free(qp *p)
{
    free(p->buf);
    free(p->cost); free(p->cl); free(p->cu); free(p->rl); free(p->ru);
    free(p->quad); free(p->cint);
    free(p->qri); free(p->qci); free(p->qvv);
    free(p->qmap.slot);
    free(p->ei); free(p->ej); free(p->ev);
    free(p->ki); free(p->kh); free(p->kk); free(p->kv);
    if (p->cname != nullptr)
        for (int64_t j = 0; j < p->nvar; j++)
            free(p->cname[j]);
    free(p->cname);
    if (p->rname != nullptr)
        for (int64_t i = 0; i < p->ncon; i++)
            free(p->rname[i]);
    free(p->rname);
    free(p->pname);
}

jaos_status jaos_read_qplib(jaos_model *m, const char *path)
{
    if (m == nullptr || path == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    qp pp = {0};
    qp *p = &pp;
    p->m = m;
    p->sense = JAOS_MINIMIZE;
    p->inf = QPLIB_INF;
    jaos_status st = jm_slurp(m, path, &p->buf, &p->len);
    if (st != JAOS_OK)
        return st;
    {
        jm_locale loc;
        jm_locale_c_enter(&loc);
        st = q_parse(p);
        if (st == JAOS_OK)
            st = q_build(p);
        jm_locale_leave(&loc);
    }
    q_free(p);
    return st;
}
