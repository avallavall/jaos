/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

typedef struct {
    int64_t subst, fixed, sided, rows, again, left_rows, left_cols;
} seen;

static int64_t number_before(const char *text, const char *word)
{
    const char *at = strstr(text, word);
    if (at == nullptr)
        return 0;
    while (at > text && (at[-1] == ' ' || (at[-1] >= '0' && at[-1] <= '9')))
        at--;
    long long v = 0;
    return sscanf(at, "%lld", &v) == 1 ? (int64_t)v : 0;
}

static void listen(void *user, jaos_log_level level, const char *text)
{
    (void)level;
    seen *const s = user;
    if (strstr(text, "MIP presolve: ") != nullptr && strstr(text, "substituted")) {
        s->subst = number_before(text, "columns substituted");
        s->fixed = number_before(text, "fixed");
        s->sided = number_before(text, "of them sent");
        s->rows = number_before(text, "other rows");
        s->left_rows = number_before(text, "rows and ");
        s->left_cols = number_before(text, "columns left");
    }
    s->again += strstr(text, "MIP presolve again") != nullptr;
}

static jaos_model *model(int64_t nc, int64_t nr, jaos_obj_sense sense,
                         const double *cost, const double *lo, const double *hi,
                         const double *rlo, const double *rhi, const double *dense,
                         const bool *integer)
{
    int64_t start[33] = {0}, index[400], nz = 0;
    double value[400];
    for (int64_t j = 0; j < nc; j++) {
        for (int64_t i = 0; i < nr; i++)
            if (dense[i * nc + j] != 0.0) {
                index[nz] = i;
                value[nz++] = dense[i * nc + j];
            }
        start[j + 1] = nz;
    }
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_load_lp(m, nc, nr, sense, 0.0, cost, lo, hi,
                                                rlo, rhi, nz, start, index, value));
    for (int64_t j = 0; j < nc; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, integer[j]));
    return m;
}

static seen solved(jaos_model *m, double objective)
{
    seen s = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, listen, &s));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double got = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &got));
    TEST_ASSERT_DOUBLE_WITHIN(1e-7, objective, got);
    return s;
}

static void test_an_equality_of_two_columns_takes_one_out(void)
{
    const double inf = INFINITY;
    const double cost[] = {3.0, -2.0, 1.0, -1.0}, lo[] = {0.0, 0.0, 0.0, 0.0};
    const double hi[] = {1.0, inf, 6.0, 9.0};
    const double rlo[] = {0.0, 1.0, -inf}, rhi[] = {0.0, 1.0, 12.0};
    const double a[] = {-5.0, 1.0, 0.0, 0.0,
                        0.0, 0.0, -2.0, 1.0,
                        0.0, 1.0, 1.0, 1.0};
    const bool whole[] = {true, false, true, true};
    jaos_model *m = model(4, 3, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
    const seen s = solved(m, -10.0);
    TEST_ASSERT_TRUE(s.subst >= 2);
    double x[4];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_DOUBLE(5.0 * x[0], x[1]);
    TEST_ASSERT_EQUAL_DOUBLE(2.0 * x[2] + 1.0, x[3]);
    jaos_model_free(m);
}

static void test_the_dearer_of_two_equal_columns_stays_out(void)
{
    const double cost[] = {4.0, 3.0, 5.0, 2.0, 6.0}, zero[5] = {0.0};
    const double one[] = {1.0, 1.0, 1.0, 1.0, 1.0};
    const double rhs[] = {1.0, 1.0, 1.0};
    const double a[] = {1.0, 1.0, 1.0, 0.0, 0.0,
                        1.0, 1.0, 0.0, 1.0, 0.0,
                        0.0, 0.0, 1.0, 1.0, 1.0};
    const bool whole[] = {true, true, true, true, true};
    jaos_model *m = model(5, 3, JAOS_MINIMIZE, cost, zero, one, rhs, rhs, a, whole);
    const seen s = solved(m, 9.0);
    TEST_ASSERT_TRUE(s.sided >= 1);
    double x[5];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, x[0]);
    jaos_model_free(m);
}

static void test_a_row_of_one_column_becomes_its_whole_bound(void)
{
    const double inf = INFINITY;
    const double cost[] = {-1.0, -1.0, 2.0}, lo[] = {0.0, 0.0, 0.0};
    const double hi[] = {inf, 4.0, 5.0};
    const double rlo[] = {-inf, -inf, 1.5}, rhi[] = {7.0, 6.5, inf};
    const double a[] = {2.0, 0.0, 0.0,
                        1.0, 1.0, 0.0,
                        0.0, 1.0, 1.0};
    const bool whole[] = {true, true, true};
    jaos_model *m = model(3, 3, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a, whole);
    const seen s = solved(m, -6.0);
    TEST_ASSERT_TRUE(s.rows >= 1);
    jaos_model_free(m);
}

static uint64_t rng;

static int64_t draw(int64_t lo, int64_t hi)
{
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return lo + (int64_t)(rng % (uint64_t)(hi - lo + 1));
}

static jaos_model *random_model(uint64_t seed, int64_t wide)
{
    const double inf = INFINITY;
    rng = seed * 0x9e3779b97f4a7c15ull;
    const int64_t nc = draw(wide, wide + 6), nr = draw(wide / 3 + 1, wide / 2 + 4);
    double cost[32], lo[32], hi[32], rlo[24], rhi[24], a[24 * 32] = {0}, at[24] = {0};
    bool whole[32];
    for (int64_t j = 0; j < nc; j++) {
        const int64_t from = j > 0 && draw(0, 3) == 0 ? draw(0, j - 1) : -1;
        whole[j] = draw(0, 3) > 0;
        cost[j] = (double)draw(-9, 12);
        for (int64_t i = 0; i < nr; i++)
            a[i * nc + j] = from >= 0 ? a[i * nc + from]
                            : draw(0, 2) == 0 ? (double)draw(-3, 5) : 0.0;
        const int64_t kind = draw(0, 5);
        lo[j] = kind == 5 ? (double)draw(-2, 2) : 0.0;
        hi[j] = kind < 3 ? 1.0 : kind == 4 ? inf : lo[j] + (double)draw(1, 7);
    }
    for (int64_t i = 0; i < nr; i++) {
        const int64_t shape = draw(0, 5);
        int64_t kept = 0;
        for (int64_t j = 0; j < nc; j++)
            if (a[i * nc + j] != 0.0) {
                if (kept >= (shape == 0 ? 1 : shape <= 2 ? 2 : nc))
                    a[i * nc + j] = 0.0;
                else if (shape == 3)
                    a[i * nc + j] = 1.0;
                kept++;
            }
        for (int64_t j = 0; j < nc; j++)
            at[i] += a[i * nc + j] * (lo[j] + (double)(j % 2));
        const int64_t kind = draw(0, 3);
        rlo[i] = kind == 0 ? -inf : at[i];
        rhi[i] = kind == 1 ? inf : at[i] + (double)(kind == 2 ? 0 : draw(0, 4));
    }
    return model(nc, nr, seed % 4 == 0 ? JAOS_MAXIMIZE : JAOS_MINIMIZE, cost, lo, hi,
                 rlo, rhi, a, whole);
}

static void compare(uint64_t seed, int64_t wide, bool restart, seen *sum,
                    int64_t *optimal)
{
    jaos_model *m = random_model(seed, wide), *plain = random_model(seed, wide);
    char what[40];
    (void)snprintf(what, sizeof what, "seed %d", (int)seed);
    seen s = {0};
    if (restart)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_restart(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(plain, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, listen, &s));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(plain));
    TEST_ASSERT_EQUAL_INT_MESSAGE(jaos_status_of(plain), jaos_status_of(m), what);
    if (jaos_status_of(m) == JAOS_SOLVE_OPTIMAL) {
        double want = 0.0, got = 0.0, x[32];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(plain, &want));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &got));
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-6 * (1.0 + fabs(want)), want, got, what);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        jaos_check_report r;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, nullptr, 1e-6, &r));
        TEST_ASSERT_TRUE_MESSAGE(r.primal_feasible, what);
        (*optimal)++;
    }
    sum->subst += s.subst;
    sum->fixed += s.fixed;
    sum->sided += s.sided;
    sum->rows += s.rows;
    sum->again += s.again;
    jaos_model_free(m);
    jaos_model_free(plain);
}

static void test_the_reductions_leave_every_answer_alone(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 400; seed++)
        compare(seed, 6, false, &sum, &optimal);
    TEST_ASSERT_TRUE(optimal >= 100);
    TEST_ASSERT_TRUE(sum.subst >= 40);
    TEST_ASSERT_TRUE(sum.sided >= 40);
    TEST_ASSERT_TRUE(sum.fixed - sum.sided >= 40);
    TEST_ASSERT_TRUE(sum.rows >= 40);
}

static void test_a_restart_reduces_the_model_again(void)
{
    seen sum = {0};
    int64_t optimal = 0;
    for (uint64_t seed = 1; seed <= 120; seed++)
        compare(seed, 24, true, &sum, &optimal);
    TEST_ASSERT_TRUE(optimal >= 20);
    TEST_ASSERT_TRUE(sum.again >= 5);
}

static jaos_callback_action count_points(const jaos_incumbent *inc, void *user)
{
    (void)inc;
    ++*(int64_t *)user;
    return JAOS_CALLBACK_CONTINUE;
}

static void test_callbacks_keep_every_column_of_the_model(void)
{
    const double cost[] = {4.0, 3.0, 5.0, 2.0, 6.0}, zero[5] = {0.0};
    const double one[] = {1.0, 1.0, 1.0, 1.0, 1.0};
    const double rhs[] = {1.0, 1.0, 1.0};
    const double a[] = {1.0, 1.0, 1.0, 0.0, 0.0,
                        1.0, 1.0, 0.0, 1.0, 0.0,
                        0.0, 0.0, 1.0, 1.0, 1.0};
    const bool whole[] = {true, true, true, true, true};
    jaos_model *m = model(5, 3, JAOS_MINIMIZE, cost, zero, one, rhs, rhs, a, whole);
    int64_t points = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_incumbent_callback(m, count_points, &points));
    const seen s = solved(m, 9.0);
    TEST_ASSERT_EQUAL_INT64(0, s.sided);
    TEST_ASSERT_TRUE(points >= 1);
    jaos_model_free(m);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_an_equality_of_two_columns_takes_one_out);
    RUN_TEST(test_the_dearer_of_two_equal_columns_stays_out);
    RUN_TEST(test_a_row_of_one_column_becomes_its_whole_bound);
    RUN_TEST(test_the_reductions_leave_every_answer_alone);
    RUN_TEST(test_a_restart_reduces_the_model_again);
    RUN_TEST(test_callbacks_keep_every_column_of_the_model);
    return UNITY_END();
}
