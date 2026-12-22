/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>

void setUp(void) {}
void tearDown(void) {}

static uint64_t rng;

static int64_t draw(int64_t lo, int64_t hi)
{
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return lo + (int64_t)(rng % (uint64_t)(hi - lo + 1));
}

static jaos_model *separable(uint64_t seed)
{
    rng = seed * 0x9e3779b97f4a7c15u + 77;
    enum { NC = 9, NR = 5 };
    const bool max = draw(0, 1) == 1;
    double c[NC], cl[NC], cu[NC], rl[NR], ru[NR], v[NR * NC], act[NR] = {0};
    int64_t st[NC + 1] = {0}, ix[NR * NC], nz = 0;
    for (int64_t j = 0; j < NC; j++) {
        c[j] = (double)draw(-20, 20);
        cl[j] = draw(0, 3) == 0 ? -INFINITY : (double)draw(-3, 0);
        cu[j] = draw(0, 3) == 0 ? INFINITY : (double)draw(1, 5);
        for (int64_t i = 0; i < NR; i++)
            if (draw(0, 1) == 0) {
                ix[nz] = i;
                v[nz] = (double)draw(1, 5) * (draw(0, 1) ? 1.0 : -1.0);
                act[i] += v[nz++] * (double)(j % 2);
            }
        st[j + 1] = nz;
    }
    for (int64_t i = 0; i < NR; i++) {
        const int64_t kind = draw(0, 3);
        rl[i] = kind == 0 ? -INFINITY : act[i];
        ru[i] = kind == 1 ? INFINITY : kind == 2 ? act[i] : act[i] + 3.0;
    }
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, NC, NR, max ? JAOS_MAXIMIZE : JAOS_MINIMIZE, 0.0, c, cl,
                     cu, rl, ru, nz, st, ix, v));
    for (int64_t j = 0; j < NC; j++) {
        const double q = ldexp(1.0, (int)draw(-12, 2));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_col_quadratic(m, j, max ? -q : q));
    }
    return m;
}

static void test_the_pivoting_alone_reaches_the_barriers_optimum(void)
{
    int64_t found = 0;
    for (uint64_t seed = 1; seed <= 500; seed++) {
        jaos_model *a = separable(seed), *b = separable(seed);
        char what[40];
        (void)snprintf(what, sizeof what, "seed %d", (int)seed);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(a));
        TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_SOLVE_OPTIMAL, jaos_status_of(a), what);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_qp_pivot(b));
        if (jaos_status_of(b) == JAOS_SOLVE_OPTIMAL) {
            double want = 0.0, got = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(a, &want));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(b, &got));
            TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-6 * (1.0 + fabs(want)), want,
                                              got, what);
            found++;
        }
        jaos_model_free(a);
        jaos_model_free(b);
    }
    TEST_ASSERT_TRUE(found >= 490);
}

static void test_a_circulation_with_flat_curvatures_ends_optimal(void)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_read_mps(m, "tests/data/qp_flat_circulation.mps"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[30], y[12];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, y, nullptr));
    jaos_check_report r;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, y, 1e-9, &r));
    TEST_ASSERT_TRUE(r.primal_feasible);
    TEST_ASSERT_TRUE(r.dual_feasible);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6 * 36094705201571320.0, -36094705201571320.0,
                              obj);
    jaos_model_free(m);
}

static void test_a_column_with_no_curvature_is_left_alone(void)
{
    jaos_model *m = separable(3);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, 0, 0.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_qp_pivot(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NOT_RUN, jaos_status_of(m));
    jaos_model_free(m);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_pivoting_alone_reaches_the_barriers_optimum);
    RUN_TEST(test_a_circulation_with_flat_curvatures_ends_optimal);
    RUN_TEST(test_a_column_with_no_curvature_is_left_alone);
    return UNITY_END();
}
