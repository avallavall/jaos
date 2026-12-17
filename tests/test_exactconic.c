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

static const char *const PROOF = "build/tc_tmp.proof";

static jaos_model *model(int64_t nc, int64_t nr, jaos_obj_sense sense,
                         const double *cost, const double *lo, const double *hi,
                         const double *rlo, const double *rhi, const double *dense)
{
    int64_t start[9] = {0}, index[64], nz = 0;
    double value[64];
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
    return m;
}

static void bounds_of(jaos_model *m, jm_rational *low, jm_rational *high)
{
    const char *a = nullptr, *b = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_SOLVE_OPTIMAL, jaos_status_of(m),
                                  jaos_model_error(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_bounds(m, &a, &b));
    TEST_ASSERT_TRUE(jm_rational_from_decimal(low, a));
    TEST_ASSERT_TRUE(jm_rational_from_decimal(high, b));
    TEST_ASSERT_TRUE(jm_rational_cmp(low, high) <= 0);
    TEST_ASSERT_TRUE(jm_rational_to_double(high) - jm_rational_to_double(low) < 1e-5);
    TEST_ASSERT_NOT_EQUAL_INT(JAOS_OK, jaos_exact_objective(m, &a));
}

static void around_square(const jm_rational *low, const jm_rational *high,
                          int64_t num, int64_t den)
{
    jm_rational want = {0}, d = {0}, t = {0};
    jm_rational_set_i64(&want, num);
    jm_rational_set_i64(&d, den);
    TEST_ASSERT_TRUE(jm_rational_div(&want, &want, &d));
    TEST_ASSERT_TRUE(jm_rational_mul(&t, low, low));
    TEST_ASSERT_TRUE(jm_rational_cmp(&t, &want) <= 0);
    TEST_ASSERT_TRUE(jm_rational_mul(&t, high, high));
    TEST_ASSERT_TRUE(jm_rational_cmp(&t, &want) >= 0);
    jm_rational_free(&want);
    jm_rational_free(&d);
    jm_rational_free(&t);
}

static void test_a_root_of_a_half_lies_between_the_bounds(void)
{
    const double inf = INFINITY;
    const double cost[] = {1.0, 0.0, 0.0}, lo[] = {-inf, -inf, -inf};
    const double hi[] = {inf, inf, inf}, rlo[] = {1.0}, rhi[] = {inf};
    const double a[] = {0.0, 1.0, 1.0};
    const int64_t cols[] = {0, 1, 2};
    jaos_model *m = model(3, 1, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cone(m, JAOS_CONE_QUADRATIC, 3, cols));
    jm_rational low = {0}, high = {0};
    bounds_of(m, &low, &high);
    around_square(&low, &high, 1, 2);
    jm_rational_free(&low);
    jm_rational_free(&high);
    jaos_model_free(m);
}

static void test_a_maximum_over_a_disc_and_a_rotated_cone(void)
{
    const double inf = INFINITY;
    const double cost[] = {1.0, 1.0}, lo[] = {-inf, -inf}, hi[] = {inf, inf};
    const double rlo[] = {-inf}, rhi[] = {3.0}, none[] = {0.0, 0.0};
    const int64_t d[] = {0, 1};
    const double two[] = {2.0, 2.0};
    jaos_model *m = model(2, 1, JAOS_MAXIMIZE, cost, lo, hi, rlo, rhi, none);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_quadratic(m, 0, 2, d, d, two));
    jm_rational low = {0}, high = {0};
    bounds_of(m, &low, &high);
    around_square(&low, &high, 6, 1);
    jaos_model_free(m);

    const double c3[] = {1.0, 3.0, 0.0}, l3[] = {0.0, 0.0, 2.0}, h3[] = {inf, inf, 9.0};
    const int64_t cols[] = {0, 1, 2};
    m = model(3, 0, JAOS_MINIMIZE, c3, l3, h3, nullptr, nullptr, none);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cone(m, JAOS_CONE_ROTATED, 3, cols));
    bounds_of(m, &low, &high);
    around_square(&low, &high, 24, 1);
    jm_rational_free(&low);
    jm_rational_free(&high);
    jaos_model_free(m);
}

static void judge(jaos_model *m, const char *text, const char *from, const char *to,
                  bool holds)
{
    const char *const at = strstr(text, from);
    TEST_ASSERT_NOT_NULL_MESSAGE(at, from);
    FILE *f = fopen(PROOF, "wb");
    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_TRUE(fprintf(f, "%.*s%s%s", (int)(at - text), text, to,
                             at + strlen(from)) > 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(f));
    jaos_proof_report r;
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_check_proof(m, PROOF, &r),
                                  jaos_model_error(m));
    TEST_ASSERT_EQUAL_INT_MESSAGE(holds, r.certified, to);
    TEST_ASSERT_EQUAL_INT(JAOS_PROOF_FILE_BOUNDS, r.kind);
}

static void test_the_proof_of_bounds_is_judged_from_the_model(void)
{
    const double inf = INFINITY;
    const double cost[] = {1.0, 0.0}, lo[] = {0.0, 3.0}, hi[] = {9.0, 3.0};
    const double rlo[] = {-inf}, rhi[] = {20.0}, a[] = {1.0, 1.0};
    const int64_t cols[] = {0, 1};
    jaos_model *m = model(2, 1, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cone(m, JAOS_CONE_QUADRATIC, 2, cols));
    jm_rational low = {0}, high = {0};
    bounds_of(m, &low, &high);
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_write_proof(m, PROOF),
                                  jaos_model_error(m));
    static char text[65536];
    FILE *f = fopen(PROOF, "rb");
    TEST_ASSERT_NOT_NULL(f);
    const size_t n = fread(text, 1, sizeof text - 1, f);
    text[n] = '\0';
    TEST_ASSERT_EQUAL_INT(0, fclose(f));
    judge(m, text, "proof bounds", "proof bounds", true);
    judge(m, text, "col C2 3 ", "col C2 4 ", false);
    judge(m, text, "lower ", "lower 1", false);
    judge(m, text, "upper ", "upper 1", false);
    judge(m, text, "row R1 ", "row R1 1", false);
    TEST_ASSERT_EQUAL_INT(0, remove(PROOF));
    jm_rational_free(&low);
    jm_rational_free(&high);
    jaos_model_free(m);
}

static void test_an_infeasible_cone_has_no_exact_answer(void)
{
    const double inf = INFINITY;
    const double cost[] = {1.0, 0.0}, lo[] = {0.0, 3.0}, hi[] = {2.0, inf};
    const double none[] = {0.0, 0.0};
    const int64_t cols[] = {0, 1};
    jaos_model *m = model(2, 0, JAOS_MINIMIZE, cost, lo, hi, nullptr, nullptr, none);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cone(m, JAOS_CONE_QUADRATIC, 2, cols));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NUMERICAL_ERROR, jaos_status_of(m));
    TEST_ASSERT_NOT_NULL(strstr(jaos_model_error(m), "certificate"));
    const char *a = nullptr, *b = nullptr;
    TEST_ASSERT_NOT_EQUAL_INT(JAOS_OK, jaos_exact_bounds(m, &a, &b));
    jaos_model_free(m);
}

static void test_the_bounds_of_a_linear_program_are_its_optimum(void)
{
    const double cost[] = {1.0}, lo[] = {0.0}, hi[] = {9.0}, rlo[] = {1.0};
    const double rhi[] = {INFINITY}, a[] = {3.0};
    jaos_model *m = model(1, 1, JAOS_MINIMIZE, cost, lo, hi, rlo, rhi, a);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    const char *low = nullptr, *high = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_bounds(m, &low, &high));
    TEST_ASSERT_EQUAL_STRING("1/3", low);
    TEST_ASSERT_EQUAL_STRING("1/3", high);
    jaos_model_free(m);
}

static void test_a_free_column_split_in_two_keeps_its_bound(void)
{
    const double inf = INFINITY;
    const double cost[] = {1.0, 0.0, 0.0, 0.5, -0.5};
    const double lo[] = {-inf, -inf, -inf, 0.0, 0.0}, hi[] = {inf, inf, inf, inf, inf};
    const double side[] = {0.0, 1.0};
    const double a[] = {0.0, 1.0, 0.0, -1.0, 1.0,
                        0.0, 0.0, 1.0, 0.0, 0.0};
    const int64_t cols[] = {0, 1, 2};
    jaos_model *m = model(5, 2, JAOS_MINIMIZE, cost, lo, hi, side, side, a);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cone(m, JAOS_CONE_QUADRATIC, 3, cols));
    jm_rational low = {0}, high = {0};
    bounds_of(m, &low, &high);
    around_square(&low, &high, 3, 4);
    jm_rational_free(&low);
    jm_rational_free(&high);
    jaos_model_free(m);
}

static void test_a_chain_whose_elimination_grows_gets_its_bounds(void)
{
    constexpr int64_t N = 300;
    double cost[N + 2], lo[N + 2], hi[N + 2], side[N - 1], value[3 * N];
    int64_t start[N + 3], index[3 * N], nz = 0;
    for (int64_t j = 0; j < N + 2; j++) {
        cost[j] = j == N + 1;
        lo[j] = -INFINITY;
        hi[j] = INFINITY;
        start[j] = nz;
        for (int64_t i = j - 2; i <= j && j <= N; i++)
            if (i >= 0 && i < N - 1) {
                index[nz] = i;
                value[nz++] = i == j - 1 ? -2.6 : 1.0;
            }
    }
    start[N + 2] = nz;
    for (int64_t i = 0; i < N - 1; i++)
        side[i] = 0.1 * (double)(i * 37 % 11 - 5) / 7.0;
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_load_lp(m, N + 2, N - 1, JAOS_MINIMIZE, 0.0,
                                                cost, lo, hi, side, side, nz, start,
                                                index, value));
    const int64_t cols[] = {N + 1, 0, N / 2, N};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cone(m, JAOS_CONE_QUADRATIC, 4, cols));
    jm_rational low = {0}, high = {0};
    bounds_of(m, &low, &high);
    TEST_ASSERT_TRUE(jm_rational_sign(&high) > 0);
    jm_rational_free(&low);
    jm_rational_free(&high);
    jaos_model_free(m);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_root_of_a_half_lies_between_the_bounds);
    RUN_TEST(test_a_maximum_over_a_disc_and_a_rotated_cone);
    RUN_TEST(test_the_proof_of_bounds_is_judged_from_the_model);
    RUN_TEST(test_an_infeasible_cone_has_no_exact_answer);
    RUN_TEST(test_the_bounds_of_a_linear_program_are_its_optimum);
    RUN_TEST(test_a_free_column_split_in_two_keeps_its_bound);
    RUN_TEST(test_a_chain_whose_elimination_grows_gets_its_bounds);
    return UNITY_END();
}
