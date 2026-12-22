/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

static const char *const PROOF = "build/tq_tmp.proof";
static uint64_t rng;

static int64_t pick(int64_t lo, int64_t hi)
{
    rng ^= rng >> 12;
    rng ^= rng << 25;
    rng ^= rng >> 27;
    return lo + (int64_t)((rng * 0x2545f4914f6cdd1du >> 33) %
                          (uint64_t)(hi - lo + 1));
}

typedef struct {
    int64_t nc, nr;
    double cost[8], lo[8], hi[8], rlo[8], rhi[8], a[64], f[64];
    int64_t rank;
    bool maximise;
} shape;

static void add_quadratic(jaos_model *m, const shape *s)
{
    int64_t row[64], col[64], n = 0;
    double value[64];
    for (int64_t i = 0; i < s->nc; i++)
        for (int64_t j = 0; j <= i; j++) {
            double v = 0.0;
            for (int64_t k = 0; k < s->rank; k++)
                v += s->f[k * s->nc + i] * s->f[k * s->nc + j];
            if (v == 0.0)
                continue;
            row[n] = i;
            col[n] = j;
            value[n++] = s->maximise ? -v : v;
        }
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_quadratic(m, n, row, col, value));
}

static jaos_model *model_of(const shape *s)
{
    int64_t start[9] = {0}, index[64], nz = 0;
    double value[64];
    for (int64_t j = 0; j < s->nc; j++) {
        for (int64_t i = 0; i < s->nr; i++)
            if (s->a[i * s->nc + j] != 0.0) {
                index[nz] = i;
                value[nz++] = s->a[i * s->nc + j];
            }
        start[j + 1] = nz;
    }
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, s->nc, s->nr, s->maximise ? JAOS_MAXIMIZE : JAOS_MINIMIZE,
                     0.25, s->cost, s->lo, s->hi, s->rlo, s->rhi, nz, start, index,
                     value));
    add_quadratic(m, s);
    return m;
}

static void random_shape(shape *s, bool finite)
{
    *s = (shape){ .nc = pick(1, 6), .nr = pick(0, 4), .maximise = pick(0, 1) == 1 };
    s->rank = pick(1, s->nc + 1);
    for (int64_t j = 0; j < s->nc; j++) {
        s->cost[j] = (double)pick(-30, 30) / 10.0;
        s->lo[j] = finite || pick(0, 2) > 0 ? (double)pick(-20, 0) / 10.0 : -INFINITY;
        s->hi[j] = finite || pick(0, 2) > 0 ? (double)pick(1, 30) / 10.0 : INFINITY;
    }
    for (int64_t k = 0; k < s->rank * s->nc; k++)
        s->f[k] = pick(0, 2) == 0 ? 0.0 : (double)pick(-4, 4) / 2.0;
    for (int64_t i = 0; i < s->nr; i++) {
        for (int64_t j = 0; j < s->nc; j++)
            s->a[i * s->nc + j] = pick(0, 2) == 0 ? 0.0 : (double)pick(-20, 20) / 10.0;
        const int64_t kind = pick(0, 3);
        const double b = (double)pick(-20, 20) / 10.0;
        s->rlo[i] = kind == 1 ? -INFINITY : b;
        s->rhi[i] = kind == 2 ? INFINITY : kind == 0 ? b : b + 0.1 * (double)pick(1, 9);
    }
}

static bool proof_holds(jaos_model *m)
{
    jaos_proof_report r;
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_write_proof(m, PROOF),
                                  jaos_model_error(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_proof(m, PROOF, &r));
    TEST_ASSERT_EQUAL_INT(0, remove(PROOF));
    return r.certified;
}

static void test_the_exact_optimum_is_proved_and_near_the_floating_one(void)
{
    rng = 0x9e3779b97f4a7c15u;
    int64_t optimal = 0, infeasible = 0, unbounded = 0;
    for (int trial = 0; trial < 600; trial++) {
        shape s;
        random_shape(&s, false);
        jaos_model *m = model_of(&s);
        double near = 0.0, v = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        const jaos_solve_status first = jaos_status_of(m);
        if (first == JAOS_SOLVE_OPTIMAL)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &near));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_decimal(m, pick(0, 1) == 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT_MESSAGE(first, jaos_status_of(m), jaos_model_error(m));
        TEST_ASSERT_TRUE(proof_holds(m));
        if (first == JAOS_SOLVE_OPTIMAL) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &v));
            TEST_ASSERT_DOUBLE_WITHIN(1e-6 * (1.0 + fabs(v)), v, near);
        }
        optimal += first == JAOS_SOLVE_OPTIMAL;
        infeasible += first == JAOS_SOLVE_INFEASIBLE;
        unbounded += first == JAOS_SOLVE_UNBOUNDED;
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(optimal > 200);
    TEST_ASSERT_TRUE(infeasible > 20);
    TEST_ASSERT_TRUE(unbounded > 5);
}

static void test_a_third_and_a_changed_proof(void)
{
    shape s = { .nc = 2, .nr = 1, .cost = {-1.0, -1.0}, .hi = {9.0, 9.0},
                .rlo = {-INFINITY}, .rhi = {1.0}, .a = {1.0, 2.0},
                .f = {1.0, 0.0, 0.0, 1.0}, .rank = 2 };
    jaos_model *m = model_of(&s);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_SOLVE_OPTIMAL, jaos_status_of(m),
                                  jaos_model_error(m));
    const char *t = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_col_value(m, 0, &t));
    TEST_ASSERT_EQUAL_STRING("3/5", t);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_col_value(m, 1, &t));
    TEST_ASSERT_EQUAL_STRING("1/5", t);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_row_dual(m, 0, &t));
    TEST_ASSERT_EQUAL_STRING("-2/5", t);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_objective(m, &t));
    TEST_ASSERT_EQUAL_STRING("-7/20", t);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_write_proof(m, PROOF));
    char text[4096] = {0};
    FILE *f = fopen(PROOF, "rb");
    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_TRUE(fread(text, 1, sizeof text - 1, f) > 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(f));
    static const char *const edits[][2] = {
        {"objective -7/20", "objective -8/20"}, {" 3/5", " 2/5"}, {" -2/5", " -1/5"} };
    for (size_t k = 0; k < sizeof edits / sizeof *edits; k++) {
        const char *const at = strstr(text, edits[k][0]);
        TEST_ASSERT_NOT_NULL(at);
        f = fopen(PROOF, "wb");
        TEST_ASSERT_NOT_NULL(f);
        TEST_ASSERT_TRUE(fprintf(f, "%.*s%s%s", (int)(at - text), text, edits[k][1],
                                 at + strlen(edits[k][0])) > 0);
        TEST_ASSERT_EQUAL_INT(0, fclose(f));
        jaos_proof_report r;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_proof(m, PROOF, &r));
        TEST_ASSERT_FALSE(r.certified);
    }
    TEST_ASSERT_EQUAL_INT(0, remove(PROOF));
    jaos_model_free(m);
}

static jm_psd psd_of(int64_t n, const double *dense)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    for (int64_t j = 0; j < n; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cols(m, 1, &(double){0.0},
            &(double){0.0}, &(double){1.0}, 0, (int64_t[]){0, 0}, nullptr, nullptr));
    int64_t *row = calloc((size_t)(n * n), sizeof *row), k = 0;
    int64_t *col = calloc((size_t)(n * n), sizeof *col);
    double *value = calloc((size_t)(n * n), sizeof *value);
    TEST_ASSERT_TRUE(row && col && value);
    for (int64_t i = 0; i < n; i++)
        for (int64_t j = 0; j <= i; j++)
            if (dense[i * n + j] != 0.0) {
                row[k] = i;
                col[k] = j;
                value[k++] = dense[i * n + j];
            }
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_quadratic(m, k, row, col, value));
    const jm_psd got = jm_quadratic_psd(m, false);
    free(row);
    free(col);
    free(value);
    jaos_model_free(m);
    return got;
}

static void test_convexity_is_proved_or_refused(void)
{
    const double one_low[] = {1.0, 2.0, 2.0, 1.0}, edge[] = {1.0, 2.0, 2.0, 4.0};
    const double under[] = {1.0, 2.0, 2.0, 0x1.fffffffffffffp1};
    TEST_ASSERT_EQUAL_INT(JM_PSD_NO, psd_of(2, one_low));
    TEST_ASSERT_EQUAL_INT(JM_PSD_YES, psd_of(2, edge));
    TEST_ASSERT_EQUAL_INT(JM_PSD_NO, psd_of(2, under));
    rng = 0xd1b54a32d192ed03u;
    for (int trial = 0; trial < 60; trial++) {
        const int64_t n = pick(9, 40), rank = trial % 2 == 0 ? n + 2 : pick(1, n);
        double *const f = calloc((size_t)(rank * n), sizeof *f);
        double *const q = calloc((size_t)(n * n), sizeof *q);
        TEST_ASSERT_TRUE(f && q);
        for (int64_t k = 0; k < rank * n; k++)
            f[k] = pick(0, 3) == 0 ? (double)pick(-5, 5) : 0.0;
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = 0; j < n; j++)
                for (int64_t k = 0; k < rank; k++)
                    q[i * n + j] += f[k * n + i] * f[k * n + j];
        TEST_ASSERT_EQUAL_INT(JM_PSD_YES, psd_of(n, q));
        double all = 0.0;
        for (int64_t i = 0; i < n; i++)
            all += q[i * n + i];
        const int64_t at = pick(0, n - 1);
        q[at * n + at] -= all + 1.0;
        TEST_ASSERT_EQUAL_INT(JM_PSD_NO, psd_of(n, q));
        free(f);
        free(q);
    }
}

static void test_an_integer_quadratic_agrees_with_every_point(void)
{
    rng = 0xa0761d6478bd642fu;
    int64_t solved = 0, split = 0;
    for (int trial = 0; trial < 250; trial++) {
        shape s;
        random_shape(&s, true);
        s.nc = s.nc > 4 ? 4 : s.nc;
        jaos_model *m = model_of(&s);
        bool whole[8];
        double at[8], best = INFINITY;
        for (int64_t j = 0; j < s.nc; j++) {
            whole[j] = j == 0 || pick(0, 3) > 0;
            if (whole[j])
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
            at[j] = ceil(s.lo[j]);
        }
        bool more = true;
        while (more) {
            shape t = s;
            bool any = false;
            for (int64_t j = 0; j < s.nc; j++)
                if (whole[j])
                    t.lo[j] = t.hi[j] = at[j];
                else
                    any = true;
            (void)any;
            jaos_model *c = model_of(&t);
            double v = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(c, true));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(c));
            if (jaos_status_of(c) == JAOS_SOLVE_OPTIMAL) {
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(c, &v));
                best = fmin(best, s.maximise ? -v : v);
            } else {
                TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_SOLVE_INFEASIBLE, jaos_status_of(c),
                                              jaos_model_error(c));
            }
            jaos_model_free(c);
            more = false;
            for (int64_t j = 0; j < s.nc && !more; j++) {
                if (!whole[j])
                    continue;
                if (at[j] + 1.0 <= s.hi[j]) {
                    at[j] += 1.0;
                    more = true;
                } else {
                    at[j] = ceil(s.lo[j]);
                }
            }
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT_MESSAGE(isfinite(best) ? JAOS_SOLVE_OPTIMAL
                                                     : JAOS_SOLVE_INFEASIBLE,
                                      jaos_status_of(m), jaos_model_error(m));
        if (isfinite(best)) {
            double v = 0.0;
            jaos_mip_report r;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &v));
            TEST_ASSERT_EQUAL_DOUBLE(best, s.maximise ? -v : v);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &r));
            split += r.nodes > 3;
            solved++;
        }
        TEST_ASSERT_TRUE(proof_holds(m));
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(solved > 60);
    TEST_ASSERT_TRUE(split > 5);
}

static jaos_model *solved_from(const char *path)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_read_lp(m, path));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 5000));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    return m;
}

static bool proof_has(jaos_model *m, const char *word)
{
    char line[4096];
    bool found = false;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_write_proof(m, PROOF));
    FILE *const f = fopen(PROOF, "r");
    TEST_ASSERT_NOT_NULL(f);
    while (fgets(line, sizeof line, f) != nullptr)
        found = found || strncmp(line, word, strlen(word)) == 0;
    fclose(f);
    TEST_ASSERT_EQUAL_INT(0, remove(PROOF));
    return found;
}

static void test_the_tree_of_an_integer_quadratic_takes_cuts(void)
{
    jaos_model *m = solved_from("tests/data/miqp_lots.lp");
    jaos_mip_report r;
    double v = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &v));
    TEST_ASSERT_EQUAL_DOUBLE(660.75, v);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &r));
    TEST_ASSERT_TRUE(r.nodes < 200);
    TEST_ASSERT_TRUE(proof_has(m, "cut "));
    TEST_ASSERT_TRUE(proof_holds(m));
    jaos_model_free(m);
}

static void test_an_integer_quadratic_with_no_bound_ends(void)
{
    jaos_model *m = solved_from("tests/data/iqp_open_gap.lp");
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m),
                                  jaos_model_error(m));
    TEST_ASSERT_TRUE(proof_holds(m));
    jaos_model_free(m);
}

static jaos_model *chain_of(int64_t n, int64_t alone)
{
    const int64_t nc = n + alone;
    double *const cost = calloc((size_t)nc, sizeof *cost);
    double *const lo = calloc((size_t)nc, sizeof *lo);
    double *const hi = calloc((size_t)nc, sizeof *hi);
    int64_t *const start = calloc((size_t)nc + 1, sizeof *start);
    int64_t *const row = calloc((size_t)(nc + n), sizeof *row);
    int64_t *const col = calloc((size_t)(nc + n), sizeof *col);
    double *const value = calloc((size_t)(nc + n), sizeof *value);
    TEST_ASSERT_TRUE(cost && lo && hi && start && row && col && value);
    int64_t nz = 0;
    for (int64_t j = 0; j < nc; j++) {
        cost[j] = -0.5 - (double)pick(0, 1 << 30) / (1 << 30);
        lo[j] = -100.0;
        hi[j] = 100.0;
        row[nz] = col[nz] = j;
        value[nz++] = j < n ? 4.0 + (double)pick(0, 1 << 30) / 1e9 : 1.0;
        if (j == 0 || j >= n)
            continue;
        row[nz] = j;
        col[nz] = j - 1;
        value[nz++] = (double)pick(1, 1 << 30) / 1e9;
    }
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_load_lp(m, nc, 0, JAOS_MINIMIZE, 0.0, cost, lo, hi,
                                       nullptr, nullptr, 0, start, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_quadratic(m, nz, row, col, value));
    free(cost); free(lo); free(hi); free(start); free(row); free(col); free(value);
    return m;
}

static void test_a_system_past_its_memory_proves_with_more(void)
{
    rng = 0x9e3779b97f4a7c15u;
    jaos_model *const m = chain_of(150, 600);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_memory(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NUMERICAL_ERROR, jaos_status_of(m));
    TEST_ASSERT_NOT_NULL(strstr(jaos_model_error(m), "exact_memory"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_memory(m, 64));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_SOLVE_OPTIMAL, jaos_status_of(m),
                                  jaos_model_error(m));
    char text[32];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_get_option(m, "exact_memory", text,
                                                   sizeof text));
    TEST_ASSERT_EQUAL_STRING("64", text);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_exact_memory(m, -1));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_exact_memory(m, JM_EXACT_MEMORY_MOST + 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_memory(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_get_option(m, "exact_memory", text,
                                                   sizeof text));
    TEST_ASSERT_EQUAL_STRING("512", text);
    jaos_model_free(m);
}

static jm_psd long_chain_psd(double last, bool decimal)
{
    enum { CHAIN = 26, ALL = 230 };
    static double dense[ALL][ALL];
    memset(dense, 0, sizeof dense);
    for (int i = 0; i + 1 < CHAIN; i++) {
        dense[i][i] += 1.0;
        dense[i + 1][i + 1] += 4.0;
        dense[i][i + 1] -= 2.0;
        dense[i + 1][i] -= 2.0;
    }
    dense[CHAIN - 1][CHAIN - 1] += last;
    for (int i = CHAIN; i < ALL; i++) {
        dense[i][i] += 1.0;
        dense[0][0] += 1.0;
        dense[0][i] -= 1.0;
        dense[i][0] -= 1.0;
    }
    jm_symmetric q = { .n = ALL };
    q.start = calloc(ALL + 1, sizeof *q.start);
    q.index = calloc(ALL * ALL, sizeof *q.index);
    q.value = calloc(ALL * ALL, sizeof *q.value);
    TEST_ASSERT_TRUE(q.start && q.index && q.value);
    for (int i = 0; i < ALL; i++) {
        q.start[i + 1] = q.start[i];
        for (int j = 0; j < ALL; j++)
            if (dense[i][j] != 0.0) {
                q.index[q.start[i + 1]] = j;
                q.value[q.start[i + 1]++] = dense[i][j];
            }
    }
    const jm_psd res = jm_symmetric_psd(&q, decimal);
    jm_symmetric_free(&q);
    return res;
}

static void test_convexity_below_double_precision_is_proved(void)
{
    TEST_ASSERT_EQUAL_INT(JM_PSD_YES, long_chain_psd(1.0, false));
    TEST_ASSERT_EQUAL_INT(JM_PSD_YES, long_chain_psd(1.0, true));
    TEST_ASSERT_EQUAL_INT(JM_PSD_YES, long_chain_psd(0.5, true));
    TEST_ASSERT_EQUAL_INT(JM_PSD_YES, long_chain_psd(0.0, false));
    TEST_ASSERT_NOT_EQUAL_INT(JM_PSD_YES, long_chain_psd(-1.0, false));
    TEST_ASSERT_NOT_EQUAL_INT(JM_PSD_YES, long_chain_psd(-0x1p-20, false));
    TEST_ASSERT_NOT_EQUAL_INT(JM_PSD_YES, long_chain_psd(-0x1p-20, true));
}

static void test_spare_rows_keep_a_multiplier(void)
{
    for (int flipped = 0; flipped < 2; flipped++) {
        const double inf = INFINITY, g = flipped ? -1.0 : 1.0;
        const double cost[] = {0.0, 0.0}, lo[] = {1.0, 1.0}, hi[] = {inf, inf};
        const double near[] = {2.0, 3.0, 4.0}, far[] = {inf, inf, inf};
        const double back[] = {-2.0, -3.0, -4.0}, none[] = {-inf, -inf, -inf};
        const int64_t start[] = {0, 3, 6}, index[] = {0, 1, 2, 0, 1, 2};
        const double value[] = {g, g, 3.0 * g, g, 2.0 * g, g};
        const int64_t at[] = {0, 1};
        const double two[] = {2.0, 2.0};
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_load_lp(m, 2, 3, JAOS_MINIMIZE, 0.0, cost, lo, hi,
                                           flipped ? none : near, flipped ? back : far,
                                           6, start, index, value));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_quadratic(m, 2, at, at, two));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_SOLVE_OPTIMAL, jaos_status_of(m),
                                      jaos_model_error(m));
        double x[2], row[3];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, row, nullptr, nullptr));
        for (int i = 0; i < 3; i++)
            TEST_ASSERT_EQUAL_DOUBLE(flipped ? back[i] : near[i], row[i]);
        const char *text = nullptr, *again = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_objective(m, &text));
        TEST_ASSERT_EQUAL_STRING("2", text);
        for (int64_t j = 0; j < 2; j++) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_col_value(m, j, &text));
            TEST_ASSERT_EQUAL_STRING("1", text);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_col_value(m, j, &again));
            TEST_ASSERT_EQUAL_PTR(text, again);
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_row_dual(m, 2, &text));
        TEST_ASSERT_TRUE(proof_holds(m));
        jaos_model_free(m);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_system_past_its_memory_proves_with_more);
    RUN_TEST(test_convexity_below_double_precision_is_proved);
    RUN_TEST(test_spare_rows_keep_a_multiplier);
    RUN_TEST(test_the_exact_optimum_is_proved_and_near_the_floating_one);
    RUN_TEST(test_a_third_and_a_changed_proof);
    RUN_TEST(test_convexity_is_proved_or_refused);
    RUN_TEST(test_an_integer_quadratic_agrees_with_every_point);
    RUN_TEST(test_the_tree_of_an_integer_quadratic_takes_cuts);
    RUN_TEST(test_an_integer_quadratic_with_no_bound_ends);
    return UNITY_END();
}
