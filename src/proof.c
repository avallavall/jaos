#include "jaos.h"
#include "jaos_internal.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

static char *rational_of_double(double v)
{
    jm_rational r = {0};
    char *s = jm_rational_from_double(&r, v) ? jm_rational_decimal(&r) : nullptr;
    jm_rational_free(&r);
    return s;
}

static bool write_ray(FILE *f, const jaos_model *m, const double *v,
                      bool per_row)
{
    char nm[JAOS_NAME_MAX + 1];
    const int64_t n = per_row ? m->num_row : m->num_col;
    for (int64_t k = 0; k < n; k++) {
        const jaos_status st = per_row ? jaos_row_name(m, k, nm, sizeof nm)
                                       : jaos_col_name(m, k, nm, sizeof nm);
        if (st != JAOS_OK)
            return false;
        char *d = rational_of_double(v[k]);
        if (d == nullptr)
            return false;
        fprintf(f, "ray %s %s\n", nm, d);
        free(d);
    }
    return true;
}

static jaos_status judge_own(jaos_model *m, const char *path)
{
    jaos_proof_report pr;
    const jaos_status ck = jaos_check_proof(m, path, &pr);
    if (ck == JAOS_OK && pr.certified)
        return JAOS_OK;
    remove(path);
    if (ck != JAOS_OK)
        return ck;
    jm_set_err(m, "no proof written: the numbers this answer carries do not "
                  "hold exactly, and the exact ones outgrew the limb budget, "
                  "so a file of them would say broken to its own checker");
    return JAOS_ERR_INVALID_INPUT;
}

static jaos_status proof_write(jaos_model *m, const char *path)
{
    if (m == nullptr || path == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    if (m->exact_tree != nullptr) {
        const jaos_status st = jm_tree_proof_write(m, path);
        return st == JAOS_OK ? judge_own(m, path) : st;
    }
    if (m->exact_lower != nullptr) {
        const jaos_status st = jm_bounds_proof_write(m, path);
        return st == JAOS_OK ? judge_own(m, path) : st;
    }
    if (jm_model_has_integer(m)) {
        jm_set_err(m, "no exact proof to write: a MIP's is the tree of an exact "
                      "solve, kept when exact and exact_proof are on");
        return JAOS_ERR_INVALID_INPUT;
    }

    const jaos_solve_status ss = m->solve_status;
    const bool infeasible = ss == JAOS_SOLVE_INFEASIBLE && m->farkas_ok &&
        m->sol_farkas != nullptr;
    const bool unbounded = ss == JAOS_SOLVE_UNBOUNDED && m->ray_ok &&
        m->sol_ray != nullptr;
    if (infeasible && m->exact_farkas == nullptr) {
        jaos_exact_ray_report rr;
        (void)jaos_exact_certificate(m, &rr);
        m->err[0] = 0;
    }
    if (unbounded && m->exact_uray == nullptr) {
        jaos_exact_ray_report rr;
        (void)jaos_exact_unbounded_ray(m, &rr);
        m->err[0] = 0;
    }
    if (!infeasible && !unbounded) {

        if (m->exact_col == nullptr || m->exact_dual == nullptr) {
            jm_set_err(m, "no exact proof to write: call jaos_verify and get "
                          "JAOS_PROOF_OPTIMAL first, or solve to an "
                          "INFEASIBLE or UNBOUNDED answer with a certificate");
            return JAOS_ERR_INVALID_INPUT;
        }
        if (m->exact_obj == nullptr) {
            jm_set_err(m, "the proof has values but no objective: its sum "
                          "outgrew the limb budget, and a proof file without "
                          "one cannot be checked");
            return JAOS_ERR_INVALID_INPUT;
        }
    }

    FILE *f = fopen(path, "wb");
    if (f == nullptr) {
        jm_set_err(m, "cannot open '%s' for writing", path);
        return JAOS_ERR_IO;
    }
    char nm[JAOS_NAME_MAX + 1];

    fprintf(f, "# JAOS proof file, format 1\n");
    fprintf(f, "# written by JAOS %s\n", JAOS_VERSION_STRING);
    fprintf(f, "# every number is an integer or a ratio of two, exactly\n");
    fprintf(f, "proof %s\n", infeasible ? "infeasible"
                             : unbounded ? "unbounded" : "optimal");
    fprintf(f, "sense %s\n", m->sense == JAOS_MAXIMIZE ? "max" : "min");
    fprintf(f, "columns %" PRId64 "\n", m->num_col);
    fprintf(f, "rows %" PRId64 "\n", m->num_row);
    if (m->cfg.exact_decimal)
        fprintf(f, "data decimal\n");
    if (infeasible) {

        fprintf(f, "# ray <row name> <exact multiplier>\n");
        if (m->exact_farkas != nullptr) {
            for (int64_t i = 0; i < m->num_row; i++) {
                if (jaos_row_name(m, i, nm, sizeof nm) != JAOS_OK)
                    goto io_error;
                fprintf(f, "ray %s %s\n", nm, m->exact_farkas[i]);
            }
        } else if (!write_ray(f, m, m->sol_farkas, true)) {
            goto io_error;
        }
    } else if (unbounded) {

        fprintf(f, "# ray <column name> <exact direction>\n");
        if (m->exact_uray != nullptr) {
            for (int64_t j = 0; j < m->num_col; j++) {
                if (jaos_col_name(m, j, nm, sizeof nm) != JAOS_OK)
                    goto io_error;
                fprintf(f, "ray %s %s\n", nm, m->exact_uray[j]);
            }
        } else if (!write_ray(f, m, m->sol_ray, false)) {
            goto io_error;
        }
    } else {
        fprintf(f, "objective %s\n", m->exact_obj);
        fprintf(f, "# col <name> <exact value>\n");
        for (int64_t j = 0; j < m->num_col; j++) {
            if (jaos_col_name(m, j, nm, sizeof nm) != JAOS_OK)
                goto io_error;
            char *const made = m->exact_col[j] == nullptr ? jm_exact_spell(m, false, j)
                                                          : nullptr;
            const char *const text = made != nullptr ? made : m->exact_col[j];
            if (text != nullptr)
                fprintf(f, "col %s %s\n", nm, text);
            free(made);
            if (text == nullptr)
                goto io_error;
        }
        fprintf(f, "# row <name> <exact dual>\n");
        for (int64_t i = 0; i < m->num_row; i++) {
            if (jaos_row_name(m, i, nm, sizeof nm) != JAOS_OK)
                goto io_error;
            char *const made = m->exact_dual[i] == nullptr ? jm_exact_spell(m, true, i)
                                                           : nullptr;
            const char *const text = made != nullptr ? made : m->exact_dual[i];
            if (text != nullptr)
                fprintf(f, "row %s %s\n", nm, text);
            free(made);
            if (text == nullptr)
                goto io_error;
        }
    }
    fprintf(f, "end\n");

    if (ferror(f) != 0)
        goto io_error;
    if (fclose(f) != 0) {
        jm_set_err(m, "cannot finish writing '%s'", path);
        remove(path);
        return JAOS_ERR_IO;
    }
    return judge_own(m, path);

io_error:
    fclose(f);
    remove(path);
    jm_set_err(m, "cannot write '%s'", path);
    return JAOS_ERR_IO;
}

jaos_status jaos_write_proof(jaos_model *m, const char *path)
{
    if (m == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    const jm_exact_budget was = jm_exact_budget_of(m);
    const jaos_status st = proof_write(m, path);
    jm_exact_budget_set(was);
    return st;
}

#define RQ(expr) do { if (!(expr)) goto no_limbs; } while (0)

static bool place(const jm_rational *v, double lo, double hi,
                  const jm_rational *rlo, const jm_rational *rhi, bool *inside,
                  int *want)
{
    int a = 1, b = -1;
    if ((lo > -INFINITY && !jm_rational_cmp_checked(v, rlo, &a)) ||
        (hi < INFINITY && !jm_rational_cmp_checked(v, rhi, &b)))
        return false;
    *inside = a >= 0 && b <= 0;
    *want = a == 0 && b == 0 ? 2 : a == 0 ? 1 : b == 0 ? -1 : 0;
    return true;
}

static bool farkas_holds(const jaos_model *m, const jm_rational *y,
                         bool decimal, jaos_proof_report *out, int64_t *terms)
{
    jm_rational acc = {0}, a = {0}, gap = {0};
    jm_ratsum s = {0}, total = {0};
    jm_ratvec z = {0};
    bool ok = jm_ratvec_set(&z, y, m->num_row) && jm_ratsum_start(&total, nullptr);
    bool open = true;
    for (int64_t j = 0; ok && open && j < m->num_col; j++) {
        const int64_t from = m->a_start[j], n = m->a_start[j + 1] - from;
        ok = jm_ratvec_dot(&z, n, m->a_index + from, m->a_value + from, decimal,
                           nullptr, false, &s, &acc);
        *terms += n;
        const int32_t sg = jm_rational_sign(&acc);
        if (!ok || sg == 0)
            continue;
        const double bnd = sg > 0 ? m->col_upper[j] : m->col_lower[j];
        if (!isfinite(bnd)) {
            out->bad_col = j;
            open = false;
            break;
        }
        ok = jm_rational_from_value(&a, bnd, decimal) &&
             jm_nat_mul(&acc.den, &acc.den, &a.den) &&
             jm_ratsum_sub(&total, &a.num, &acc);
    }
    for (int64_t i = 0; ok && open && i < m->num_row; i++) {
        const int32_t sg = jm_rational_sign(&y[i]);
        if (sg == 0)
            continue;
        const double bnd = sg > 0 ? m->row_lower[i] : m->row_upper[i];
        if (!isfinite(bnd)) {
            out->bad_row = i;
            open = false;
            break;
        }
        ok = jm_rational_from_value(&a, -bnd, decimal) &&
             jm_rational_mul(&acc, &a, &y[i]);
        jm_bigint one = {0};
        jm_bigint_set_i64(&one, 1);
        ok = ok && jm_ratsum_sub(&total, &one, &acc);
        jm_bigint_free(&one);
    }
    if (ok && open) {
        ok = jm_ratsum_take(&total, &gap, false);
        out->certified = ok && jm_rational_sign(&gap) > 0;
    }
    jm_rational_free(&acc);
    jm_rational_free(&a);
    jm_rational_free(&gap);
    jm_ratsum_free(&s);
    jm_ratsum_free(&total);
    jm_ratvec_free(&z);
    return ok;
}

static bool ray_is_flat(const jaos_model *m, const jm_ratvec *z, bool decimal,
                        bool *flat)
{
    jm_symmetric q = {0};
    jm_ratsum s = {0};
    jm_rational r = {0};
    bool ok = jm_symmetric_of(m, 1.0, &q);
    for (int64_t j = 0; ok && *flat && j < m->num_col; j++) {
        const int64_t from = q.start[j];
        ok = jm_ratvec_dot(z, q.start[j + 1] - from, q.index + from, q.value + from,
                           decimal, nullptr, false, &s, &r);
        *flat = jm_rational_is_zero(&r);
    }
    jm_symmetric_free(&q);
    jm_ratsum_free(&s);
    jm_rational_free(&r);
    return ok;
}

static bool ray_holds(const jaos_model *m, const jm_rational *x, bool decimal,
                      jaos_proof_report *out, int64_t *terms)
{
    for (int64_t j = 0; j < m->num_col; j++) {
        const int32_t sg = jm_rational_sign(&x[j]);
        if (sg == 0)
            continue;
        const double bnd = sg > 0 ? m->col_upper[j] : m->col_lower[j];
        if (isfinite(bnd)) {
            out->bad_col = j;
            return true;
        }
    }
    jm_rational acc = {0}, term = {0}, a = {0};
    jm_ratsum s = {0};
    jm_ratvec z = {0};
    bool ok = jm_ratvec_set(&z, x, m->num_col), open = true;
    if (ok && jm_model_has_quadratic(m))
        ok = ray_is_flat(m, &z, decimal, &open);
    for (int64_t i = 0; ok && open && i < m->num_row; i++) {
        const int64_t from = m->ar_start[i], n = m->ar_start[i + 1] - from;
        ok = jm_ratvec_dot(&z, n, m->ar_index + from, m->ar_value + from, decimal,
                           nullptr, false, &s, &acc);
        *terms += n;
        const int32_t sg = jm_rational_sign(&acc);
        if (!ok || sg == 0)
            continue;
        const double bnd = sg > 0 ? m->row_upper[i] : m->row_lower[i];
        if (isfinite(bnd)) {
            out->bad_row = i;
            open = false;
        }
    }
    if (ok && open) {
        jm_rational_set_zero(&acc);
        for (int64_t j = 0; ok && j < m->num_col; j++) {
            if (m->col_cost[j] == 0.0 || jm_rational_is_zero(&x[j]))
                continue;
            ok = jm_rational_from_value(&a, m->col_cost[j], decimal) &&
                 jm_rational_mul(&term, &a, &x[j]) &&
                 jm_rational_add(&acc, &acc, &term);
            if (ok)
                (*terms)++;
        }
        int32_t rate = jm_rational_sign(&acc);
        if (m->sense == JAOS_MAXIMIZE)
            rate = -rate;
        if (ok)
            out->certified = rate < 0;
    }
    jm_rational_free(&acc);
    jm_rational_free(&term);
    jm_rational_free(&a);
    jm_ratsum_free(&s);
    jm_ratvec_free(&z);
    return ok;
}

jaos_status jm_exact_judge(jaos_model *m, bool *holds)
{
    *holds = false;
    const bool infeasible = m->solve_status == JAOS_SOLVE_INFEASIBLE;
    char **const v = infeasible ? m->exact_farkas : m->exact_uray;
    const int64_t n = infeasible ? m->num_row : m->num_col;
    if (v == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    if (jm_model_ensure_rowwise(m) != JAOS_OK)
        return JAOS_ERR_OUT_OF_MEMORY;
    jm_rational *r = calloc((size_t)(n > 0 ? n : 1), sizeof *r);
    if (r == nullptr)
        return JAOS_ERR_OUT_OF_MEMORY;
    bool ok = true;
    for (int64_t k = 0; ok && k < n; k++)
        ok = jm_rational_from_decimal(&r[k], v[k]);
    jaos_proof_report rep = { .bad_row = -1, .bad_col = -1 };
    int64_t terms = 0;
    if (ok)
        ok = infeasible
            ? farkas_holds(m, r, m->cfg.exact_decimal, &rep, &terms)
            : ray_holds(m, r, m->cfg.exact_decimal, &rep, &terms);
    jm_rational_free_array(r, n);
    if (!ok)
        return JAOS_ERR_NUMERICAL;
    *holds = rep.certified;
    return JAOS_OK;
}

static char *tok(char **p)
{
    char *s = *p;
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == '\0' || *s == '\n' || *s == '\r')
        return nullptr;
    char *e = s;
    while (*e != '\0' && *e != ' ' && *e != '\t' && *e != '\n' && *e != '\r')
        e++;
    if (*e != '\0') {
        *e = '\0';
        e++;
    }
    *p = e;
    return s;
}

static jaos_status unread_number(jaos_model *m, const char *path, int64_t line,
                                 const char *text)
{
    if (text != nullptr && jm_rational_is_spelled(text)) {
        jm_set_err(m, "%s:%" PRId64 ": a number of %" PRId64 " characters is past the limbs of "
                      "the exact arithmetic; raise exact_limbs to judge this file",
                   path, line, (int64_t)strlen(text));
        return JAOS_ERR_NUMERICAL;
    }
    jm_set_err(m, "%s:%" PRId64 ": '%.60s' is not an exact rational", path, line,
               text != nullptr ? text : "");
    return JAOS_ERR_INVALID_INPUT;
}

static jaos_status proof_check(jaos_model *m, const char *path,
                             jaos_proof_report *out)
{
    if (m == nullptr || path == nullptr || out == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    const int64_t nc = m->num_col, nr = m->num_row;

    jaos_status rc = JAOS_ERR_OUT_OF_MEMORY;
    jm_rational *x = nullptr, *y = nullptr;
    bool *seen_col = nullptr, *seen_row = nullptr;
    jm_rational claimed = {0}, acc = {0}, a = {0}, lo = {0}, hi = {0};
    jm_ratvec wx = {0}, wy = {0};
    jm_ratsum sum = {0};
    int64_t *all = nullptr;
    jm_symmetric q = {0};
    const bool quadratic = jm_model_has_quadratic(m);
    bool have_obj = false, decimal = false;
    int64_t terms = 0;

    *out = (jaos_proof_report){ .primal = false, .dual = false,
                                .objective = false, .bad_row = -1,
                                .bad_col = -1, .terms = 0,
                                .kind = JAOS_PROOF_FILE_OPTIMAL,
                                .certified = false };
    jaos_proof_kind kind = JAOS_PROOF_FILE_OPTIMAL;

    char *text = nullptr;
    int64_t len = 0;
    if (jm_slurp(m, path, &text, &len) != JAOS_OK)
        return JAOS_ERR_IO;
    if (jm_proof_is(text, "tree") || jm_proof_is(text, "bounds")) {
        rc = jm_proof_is(text, "tree") ? jm_tree_proof_check(m, path, text, out)
                                       : jm_bounds_proof_check(m, path, text, out);
        free(text);
        return rc;
    }

    const char *const beyond =
        jm_model_has_conic(m)     ? "about a linear program, and this model has "
                                    "cones or quadratic rows"
        : jm_model_has_integer(m) ? "about a linear program, and this model is "
                                    "a MIP: nothing in the file speaks to its "
                                    "integer, semi-continuous or SOS columns"
                                  : nullptr;
    if (beyond != nullptr) {
        free(text);
        jm_set_err(m, "a proof file of this form is %s", beyond);
        return JAOS_ERR_INVALID_INPUT;
    }

    x = calloc((size_t)(nc > 0 ? nc : 1), sizeof *x);
    y = calloc((size_t)(nr > 0 ? nr : 1), sizeof *y);
    seen_col = calloc((size_t)(nc > 0 ? nc : 1), sizeof *seen_col);
    seen_row = calloc((size_t)(nr > 0 ? nr : 1), sizeof *seen_row);
    all = jm_alloc_array(nc + 1, sizeof *all);
    if (x == nullptr || y == nullptr || seen_col == nullptr ||
        seen_row == nullptr || all == nullptr)
        goto done;
    for (int64_t j = 0; j < nc; j++)
        all[j] = j;

    int64_t saw_cols = -1, saw_rows = -1, lineno = 0;
    bool saw_proof = false, saw_end = false;
    for (char *next = text; next != nullptr && *next != '\0';) {
        char *p = next;
        next = strchr(p, '\n');
        if (next != nullptr)
            *next++ = '\0';
        lineno++;
        char *k = tok(&p);
        if (k == nullptr || k[0] == '#')
            continue;
        if (strcmp(k, "proof") == 0) {
            const char *w = tok(&p);
            if (w != nullptr && strcmp(w, "optimal") == 0) {
                kind = JAOS_PROOF_FILE_OPTIMAL;
            } else if (w != nullptr && strcmp(w, "infeasible") == 0) {
                kind = JAOS_PROOF_FILE_INFEASIBLE;
            } else if (w != nullptr && strcmp(w, "unbounded") == 0) {
                kind = JAOS_PROOF_FILE_UNBOUNDED;
            } else {
                jm_set_err(m, "%s:%lld: a proof file proves an optimum, an "
                              "infeasibility or an unboundedness, and nothing "
                              "else", path, (long long)lineno);
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            out->kind = kind;
            saw_proof = true;
        } else if (strcmp(k, "sense") == 0) {
            const char *w = tok(&p);
            const bool want_max = m->sense == JAOS_MAXIMIZE;
            if (w == nullptr ||
                (strcmp(w, "max") != 0 && strcmp(w, "min") != 0) ||
                (strcmp(w, "max") == 0) != want_max) {
                jm_set_err(m, "%s:%lld: the file's objective sense is not "
                              "this model's", path, (long long)lineno);
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
        } else if (strcmp(k, "columns") == 0 || strcmp(k, "rows") == 0) {
            const char *w = tok(&p);
            char *e = nullptr;
            const long long v = w ? strtoll(w, &e, 10) : -1;
            if (w == nullptr || *e != '\0' || v < 0) {
                jm_set_err(m, "%s:%lld: '%s' needs a count", path,
                           (long long)lineno, k);
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            if (k[0] == 'c')
                saw_cols = (int64_t)v;
            else
                saw_rows = (int64_t)v;
        } else if (strcmp(k, "data") == 0) {
            const char *w = tok(&p);
            if (w == nullptr ||
                (strcmp(w, "decimal") != 0 && strcmp(w, "binary") != 0)) {
                jm_set_err(m, "%s:%lld: the model's numbers are read as "
                              "binary or as decimal, and nothing else",
                           path, (long long)lineno);
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            decimal = strcmp(w, "decimal") == 0;
        } else if (strcmp(k, "objective") == 0) {
            const char *w = tok(&p);
            if (w == nullptr || !jm_rational_from_decimal(&claimed, w)) {
                rc = unread_number(m, path, lineno, w);
                goto done;
            }
            have_obj = true;
        } else if (strcmp(k, "col") == 0 || strcmp(k, "row") == 0) {
            if (kind != JAOS_PROOF_FILE_OPTIMAL) {
                jm_set_err(m, "%s:%lld: a '%s' record belongs to an optimum's "
                              "proof, and this file claims something else",
                           path, (long long)lineno, k);
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            const bool is_col = k[0] == 'c';
            char *nm = tok(&p);
            char *val = tok(&p);
            int64_t at = -1;
            if (nm == nullptr || val == nullptr ||
                (is_col ? jaos_col_index(m, nm, &at)
                        : jaos_row_index(m, nm, &at)) != JAOS_OK) {
                jm_set_err(m, "%s:%lld: no %s of this model is named '%s'",
                           path, (long long)lineno, is_col ? "column" : "row",
                           nm ? nm : "");
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            bool *seen = is_col ? &seen_col[at] : &seen_row[at];
            if (*seen) {
                jm_set_err(m, "%s:%lld: '%s' appears twice", path,
                           (long long)lineno, nm);
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            if (!jm_rational_from_decimal(is_col ? &x[at] : &y[at], val)) {
                rc = unread_number(m, path, lineno, val);
                goto done;
            }
            *seen = true;
        } else if (strcmp(k, "ray") == 0) {

            if (!saw_proof || kind == JAOS_PROOF_FILE_OPTIMAL) {
                jm_set_err(m, "%s:%lld: a 'ray' record needs a file that "
                              "claims an infeasibility or an unboundedness",
                           path, (long long)lineno);
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            const bool per_row = kind == JAOS_PROOF_FILE_INFEASIBLE;
            char *nm = tok(&p);
            char *val = tok(&p);
            int64_t at = -1;
            if (nm == nullptr || val == nullptr ||
                (per_row ? jaos_row_index(m, nm, &at)
                         : jaos_col_index(m, nm, &at)) != JAOS_OK) {
                jm_set_err(m, "%s:%lld: no %s of this model is named '%s'",
                           path, (long long)lineno, per_row ? "row" : "column",
                           nm ? nm : "");
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            bool *seen = per_row ? &seen_row[at] : &seen_col[at];
            if (*seen) {
                jm_set_err(m, "%s:%lld: '%s' appears twice", path,
                           (long long)lineno, nm);
                rc = JAOS_ERR_INVALID_INPUT;
                goto done;
            }
            if (!jm_rational_from_decimal(per_row ? &y[at] : &x[at], val)) {
                rc = unread_number(m, path, lineno, val);
                goto done;
            }
            *seen = true;
        } else if (strcmp(k, "end") == 0) {
            saw_end = true;
        } else {
            jm_set_err(m, "%s:%lld: '%s' is not a proof record", path,
                       (long long)lineno, k);
            rc = JAOS_ERR_INVALID_INPUT;
            goto done;
        }
    }
    if (!saw_proof || !saw_end ||
        (kind == JAOS_PROOF_FILE_OPTIMAL && !have_obj)) {
        jm_set_err(m, "'%s' is not a complete proof file", path);
        rc = JAOS_ERR_INVALID_INPUT;
        goto done;
    }
    if (kind != JAOS_PROOF_FILE_OPTIMAL && have_obj) {
        jm_set_err(m, "'%s' claims a certificate and carries an objective; a "
                      "certificate proves that no answer exists, not what one "
                      "is", path);
        rc = JAOS_ERR_INVALID_INPUT;
        goto done;
    }
    if (saw_cols != nc || saw_rows != nr) {
        jm_set_err(m, "'%s' is a proof for %lld columns and %lld rows, and "
                      "this model has %lld and %lld", path,
                   (long long)saw_cols, (long long)saw_rows, (long long)nc,
                   (long long)nr);
        rc = JAOS_ERR_INVALID_INPUT;
        goto done;
    }

    const bool need_col = kind != JAOS_PROOF_FILE_INFEASIBLE;
    const bool need_row = kind != JAOS_PROOF_FILE_UNBOUNDED;
    for (int64_t j = 0; need_col && j < nc; j++)
        if (!seen_col[j]) {
            jm_set_err(m, "'%s' names nothing for column %lld", path,
                       (long long)j);
            rc = JAOS_ERR_INVALID_INPUT;
            goto done;
        }
    for (int64_t i = 0; need_row && i < nr; i++)
        if (!seen_row[i]) {
            jm_set_err(m, "'%s' names nothing for row %lld", path,
                       (long long)i);
            rc = JAOS_ERR_INVALID_INPUT;
            goto done;
        }

    if (jm_model_ensure_rowwise(m) != JAOS_OK)
        goto done;

    const bool maximize = m->sense == JAOS_MAXIMIZE;
    jm_rational_set_zero(&lo);
    jm_rational_set_zero(&hi);

    if (kind == JAOS_PROOF_FILE_INFEASIBLE ||
        kind == JAOS_PROOF_FILE_UNBOUNDED) {
        RQ(kind == JAOS_PROOF_FILE_INFEASIBLE
               ? farkas_holds(m, y, decimal, out, &terms)
               : ray_holds(m, x, decimal, out, &terms));
        out->terms = terms;
        rc = JAOS_OK;
        goto done;
    }

    bool primal = true;
    for (int64_t j = 0; j < nc; j++) {

        if (isfinite(m->col_lower[j]))
            RQ(jm_rational_from_value(&lo, m->col_lower[j], decimal));
        if (isfinite(m->col_upper[j]))
            RQ(jm_rational_from_value(&hi, m->col_upper[j], decimal));
        bool inside = false;
        int want = 0;
        RQ(place(&x[j], m->col_lower[j], m->col_upper[j], &lo, &hi, &inside, &want));
        if (!inside) {
            primal = false;
            if (out->bad_col < 0)
                out->bad_col = j;
            break;
        }
    }

    if (quadratic) {
        const jm_psd convex = jm_quadratic_psd(m, decimal);
        if (convex == JM_PSD_UNKNOWN) {
            jm_set_err(m, "the quadratic objective has no exact proof of convexity, "
                          "so the conditions of this file prove no optimum");
            rc = JAOS_ERR_NUMERICAL;
            goto done;
        }
        if (convex == JM_PSD_NO) {
            rc = JAOS_OK;
            goto done;
        }
        RQ(jm_symmetric_of(m, 1.0, &q));
    }
    RQ(jm_ratvec_set(&wx, x, nc) && jm_ratvec_set(&wy, y, nr));
    for (int64_t i = 0; primal && i < nr; i++) {
        const int64_t from = m->ar_start[i], n = m->ar_start[i + 1] - from;
        RQ(jm_ratvec_dot(&wx, n, m->ar_index + from, m->ar_value + from, decimal,
                         nullptr, false, &sum, &acc));
        terms += n;
        if (isfinite(m->row_lower[i]))
            RQ(jm_rational_from_value(&lo, m->row_lower[i], decimal));
        if (isfinite(m->row_upper[i]))
            RQ(jm_rational_from_value(&hi, m->row_upper[i], decimal));
        bool inside = false;
        int want = 0;
        RQ(place(&acc, m->row_lower[i], m->row_upper[i], &lo, &hi, &inside, &want));
        if (!inside) {
            primal = false;
            out->bad_row = i;
            break;
        }
        if (want != 2) {
            int32_t sg = jm_rational_sign(&y[i]);
            if (maximize)
                sg = -sg;
            if ((want == 0 && sg != 0) || (want == 1 && sg < 0) ||
                (want == -1 && sg > 0)) {
                out->bad_row = i;
                goto dual_failed;
            }
        }
    }

    for (int64_t j = 0; j < nc; j++) {
        const int64_t from = m->a_start[j], n = m->a_start[j + 1] - from;
        RQ(jm_rational_from_value(&a, m->col_cost[j], decimal));
        if (quadratic) {
            const int64_t s = q.start[j];
            RQ(jm_ratvec_dot(&wx, q.start[j + 1] - s, q.index + s, q.value + s,
                             decimal, &a, false, &sum, &acc));
            jm_rational_swap(&a, &acc);
            terms += q.start[j + 1] - s;
        }
        RQ(jm_ratvec_dot(&wy, n, m->a_index + from, m->a_value + from, decimal, &a,
                         true, &sum, &acc));
        terms += n;
        if (isfinite(m->col_lower[j]))
            RQ(jm_rational_from_value(&lo, m->col_lower[j], decimal));
        if (isfinite(m->col_upper[j]))
            RQ(jm_rational_from_value(&hi, m->col_upper[j], decimal));
        bool inside = false;
        int want = 0;
        RQ(place(&x[j], m->col_lower[j], m->col_upper[j], &lo, &hi, &inside, &want));
        if (want == 2)
            continue;
        int32_t sg = jm_rational_sign(&acc);
        if (maximize)
            sg = -sg;
        if ((want == 0 && sg != 0) || (want == 1 && sg < 0) ||
            (want == -1 && sg > 0)) {
            if (out->bad_col < 0)
                out->bad_col = j;
            goto dual_failed;
        }
    }
    out->dual = true;
dual_failed:
    out->primal = primal;

    if (quadratic)
        RQ(jm_quadratic_value(m, &q, 1.0, decimal, &wx, &acc));
    else
        RQ(jm_rational_from_value(&a, m->obj_offset, decimal) &&
           jm_ratvec_dot(&wx, nc, all, m->col_cost, decimal, &a, false, &sum, &acc));
    terms += nc;
    int same = 1;
    RQ(jm_rational_cmp_checked(&acc, &claimed, &same));
    out->objective = same == 0;
    out->certified = out->primal && out->dual && out->objective;
    out->terms = terms;
    rc = JAOS_OK;
    goto done;

no_limbs:
    out->terms = terms;
    jm_set_err(m, "the check ran out of exact arithmetic after %lld "
                  "products; raise exact_limbs to judge this file", (long long)terms);
    rc = JAOS_ERR_NUMERICAL;

done:
    free(text);
    jm_rational_free_array(x, nc);
    jm_rational_free_array(y, nr);
    jm_ratvec_free(&wx);
    jm_ratvec_free(&wy);
    jm_ratsum_free(&sum);
    jm_symmetric_free(&q);
    free(all);
    jm_rational *temps[] = {&claimed, &acc, &a, &lo, &hi};
    for (size_t k = 0; k < sizeof temps / sizeof *temps; k++)
        jm_rational_free(temps[k]);
    free(seen_col);
    free(seen_row);
    return rc;
}

jaos_status jaos_check_proof(jaos_model *m, const char *path,
                             jaos_proof_report *out)
{
    if (m == nullptr)
        return JAOS_ERR_INVALID_INPUT;
    const jm_exact_budget was = jm_exact_budget_of(m);
    const jaos_status st = proof_check(m, path, out);
    jm_exact_budget_set(was);
    return st;
}
