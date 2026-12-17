/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

jaos_status jm_bounds_proof_write(jaos_model *m, const char *path)
{
    char nm[JAOS_NAME_MAX + 1];
    FILE *const f = fopen(path, "wb");
    if (f == nullptr) {
        jm_set_err(m, "cannot open '%s' for writing", path);
        return JAOS_ERR_IO;
    }
    fprintf(f, "# JAOS proof file, format 1\n# written by JAOS %s\n"
               "# every number is an integer or a ratio of two, exactly\n"
               "proof bounds\nsense %s\ncolumns %" PRId64 "\nrows %" PRId64 "\n%s",
            JAOS_VERSION_STRING, m->sense == JAOS_MAXIMIZE ? "max" : "min",
            m->num_col, m->num_row, m->cfg.exact_decimal ? "data decimal\n" : "");
    fprintf(f, "lower %s\nupper %s\n", m->exact_lower, m->exact_upper);
    fprintf(f, "# col <name> <exact value> <value the slopes are taken at> "
               "<slope a cone member leaves to its own sides>\n");
    bool ok = true;
    for (int64_t j = 0; ok && j < m->num_col; j++) {
        ok = jaos_col_name(m, j, nm, sizeof nm) == JAOS_OK;
        fprintf(f, "col %s %s %s %s\n", nm, m->exact_col[j], m->exact_at[j],
                m->exact_own[j]);
    }
    fprintf(f, "# row <name> <exact multiplier>\n");
    for (int64_t i = 0; ok && i < m->num_row; i++) {
        ok = jaos_row_name(m, i, nm, sizeof nm) == JAOS_OK;
        fprintf(f, "row %s %s\n", nm, m->exact_dual[i]);
    }
    fprintf(f, "end\n");
    ok = ferror(f) == 0 && ok;
    if (fclose(f) != 0 || !ok) {
        remove(path);
        jm_set_err(m, "cannot write '%s'", path);
        return JAOS_ERR_IO;
    }
    return JAOS_OK;
}

typedef struct {
    jaos_model *m;
    jm_rational *x, *y, *at, *own, low, high;
    bool *seen, decimal, ended, too_long;
    int64_t line, named;
    int got;
    const char *what;
} bcheck;

static char *word(char **p)
{
    char *s = *p + strspn(*p, " \t\r");
    if (*s == '\0')
        return nullptr;
    char *const e = s + strcspn(s, " \t\r");
    *p = *e != '\0' ? e + 1 : e;
    *e = '\0';
    return s;
}

static bool bad(bcheck *C, const char *what)
{
    C->what = what;
    return false;
}

static bool number_of(bcheck *C, char **p, jm_rational *r)
{
    const char *const s = word(p);
    if (s != nullptr && jm_rational_from_decimal(r, s))
        return true;
    C->too_long = s != nullptr && jm_rational_is_spelled(s);
    return bad(C, C->too_long ? "a number is past the limbs of the exact arithmetic; "
                                "raise exact_limbs to judge this file"
                              : "a number is not an exact rational");
}

static bool named_value(bcheck *C, char **p, bool col)
{
    jaos_model *const m = C->m;
    const char *const nm = word(p);
    int64_t at = -1;
    if (nm == nullptr || (col ? jaos_col_index(m, nm, &at)
                              : jaos_row_index(m, nm, &at)) != JAOS_OK)
        return bad(C, "a name is none of this model's");
    bool *const seen = &C->seen[col ? at : m->num_col + at];
    if (*seen)
        return bad(C, "a name appears twice");
    *seen = true;
    C->named++;
    return number_of(C, p, col ? &C->x[at] : &C->y[at]) &&
           (!col || (number_of(C, p, &C->at[at]) && number_of(C, p, &C->own[at])));
}

static bool counted(bcheck *C, char **p, int64_t want)
{
    const char *const s = word(p);
    char *e = nullptr;
    const long long v = s != nullptr ? strtoll(s, &e, 10) : -1;
    C->got++;
    return (s != nullptr && *e == '\0' && v == want) ||
           bad(C, "the proof is for a model of another size");
}

static bool record(bcheck *C, const char *k, char *p)
{
    const jaos_model *const m = C->m;
    if (strcmp(k, "proof") == 0)
        return true;
    if (strcmp(k, "sense") == 0) {
        const char *const s = word(&p);
        return (s != nullptr &&
                strcmp(s, m->sense == JAOS_MAXIMIZE ? "max" : "min") == 0) ||
               bad(C, "the objective sense is not this model's");
    }
    if (strcmp(k, "columns") == 0)
        return counted(C, &p, m->num_col);
    if (strcmp(k, "rows") == 0)
        return counted(C, &p, m->num_row);
    if (strcmp(k, "data") == 0) {
        const char *const s = word(&p);
        C->decimal = s != nullptr && strcmp(s, "decimal") == 0;
        return C->decimal || (s != nullptr && strcmp(s, "binary") == 0) ||
               bad(C, "the data is binary or decimal");
    }
    if (strcmp(k, "lower") == 0 || strcmp(k, "upper") == 0) {
        C->got++;
        return number_of(C, &p, k[0] == 'l' ? &C->low : &C->high);
    }
    if (strcmp(k, "col") == 0 || strcmp(k, "row") == 0)
        return named_value(C, &p, k[0] == 'c');
    if (strcmp(k, "end") == 0)
        return C->ended = true;
    return bad(C, "not a record of a proof of bounds");
}

static bool read_all(bcheck *C, char *text)
{
    for (char *next = text; next != nullptr && *next != '\0';) {
        char *p = next;
        next = strchr(p, '\n');
        if (next != nullptr)
            *next++ = '\0';
        C->line++;
        const char *const k = word(&p);
        if (k == nullptr || k[0] == '#')
            continue;
        if (C->ended)
            return bad(C, "a record follows the end");
        if (!record(C, k, p))
            return false;
    }
    return (C->ended && C->got == 4 && C->named == C->m->num_col + C->m->num_row) ||
           bad(C, "the file is not complete");
}

static bool same(const jm_rational *a, const jm_rational *b, bool *equal)
{
    int c = 1;
    const bool ok = jm_rational_cmp_checked(a, b, &c);
    *equal = c == 0;
    return ok;
}

jaos_status jm_bounds_proof_check(jaos_model *m, const char *path, char *text,
                                  jaos_proof_report *out)
{
    const int64_t nc = m->num_col, nr = m->num_row;
    bcheck C = { .m = m };
    jm_conic_verdict v = { .bad_row = -1, .bad_col = -1 };
    jaos_status st = JAOS_OK;
    C.x = calloc((size_t)nc + 1, sizeof *C.x);
    C.at = calloc((size_t)nc + 1, sizeof *C.at);
    C.own = calloc((size_t)nc + 1, sizeof *C.own);
    C.y = calloc((size_t)nr + 1, sizeof *C.y);
    C.seen = calloc((size_t)(nc + nr) + 1, sizeof *C.seen);
    out->kind = JAOS_PROOF_FILE_BOUNDS;
    if (!C.x || !C.at || !C.own || !C.y || !C.seen) {
        st = JAOS_ERR_OUT_OF_MEMORY;
    } else if (jm_model_has_integer(m)) {
        jm_set_err(m, "a proof of bounds is about a continuous model");
        st = JAOS_ERR_INVALID_INPUT;
    } else if (!read_all(&C, text)) {
        jm_set_err(m, "%s:%" PRId64 ": %s", path, C.line, C.what);
        st = C.too_long ? JAOS_ERR_NUMERICAL : JAOS_ERR_INVALID_INPUT;
    } else {
        const bool minus = m->sense == JAOS_MAXIMIZE;
        bool equal[2] = {false, false};
        for (int64_t i = 0; minus && i < nr; i++)
            jm_rational_neg(&C.y[i]);
        for (int64_t j = 0; minus && j < nc; j++)
            jm_rational_neg(&C.own[j]);
        bool ok = jm_conic_interval(m, C.decimal, C.x, C.y, C.at, C.own, &v);
        if (ok && v.above && v.below) {
            if (minus) {
                jm_rational_neg(&v.lower);
                jm_rational_neg(&v.upper);
                jm_rational_swap(&v.lower, &v.upper);
            }
            ok = same(&v.lower, &C.low, &equal[0]) && same(&v.upper, &C.high, &equal[1]);
        }
        if (!ok) {
            jm_set_err(m, "the bounds could not be judged: %s",
                       v.why != nullptr ? v.why : "a number outgrew the limb budget");
            st = JAOS_ERR_NUMERICAL;
        }
        out->primal = v.above;
        out->dual = v.below;
        out->objective = equal[0] && equal[1];
        out->bad_row = v.above && v.below ? -1 : v.bad_row;
        out->bad_col = v.above && v.below ? -1 : v.bad_col;
        out->certified = ok && out->primal && out->dual && out->objective;
    }
    jm_rational_free_array(C.x, C.x != nullptr ? nc : 0);
    jm_rational_free_array(C.at, C.at != nullptr ? nc : 0);
    jm_rational_free_array(C.own, C.own != nullptr ? nc : 0);
    jm_rational_free_array(C.y, C.y != nullptr ? nr : 0);
    jm_rational_free(&C.low);
    jm_rational_free(&C.high);
    jm_rational_free(&v.lower);
    jm_rational_free(&v.upper);
    free(C.seen);
    return st;
}
