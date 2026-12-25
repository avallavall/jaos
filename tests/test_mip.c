/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "jaos_sys.h"
#include "unity.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

void setUp(void) {}
void tearDown(void) {}

static jaos_model *fresh(void)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 0));
    m->cfg.no_column_presolve = true;
    return m;
}

static void unreduced(jaos_model *m)
{
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 0));
    m->cfg.no_column_presolve = true;
}

static jaos_model *knapsack(void)
{
    const double cost[3] = { 5.0, 4.0, 3.0 }, cl[3] = { 0, 0, 0 };
    const double cu[3] = { 1.0, 1.0, 1.0 };
    const double rl[1] = { -INFINITY }, ru[1] = { 5.0 };
    const int64_t as[4] = { 0, 1, 2, 3 }, ai[3] = { 0, 0, 0 };
    const double av[3] = { 2.0, 3.0, 1.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 3, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     3, as, ai, av));
    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    return m;
}

static jaos_model *miqp(bool with_row)
{
    jaos_model *m = fresh();
    const double cost[2] = {-5.2, -2.6}, cl[2] = {0.0, 0.0}, cu[2] = {5.0, 5.0};
    const double rl[1] = {-INFINITY}, ru[1] = {3.0};
    const int64_t as[3] = {0, 1, 2}, as0[3] = {0, 0, 0}, ai[2] = {0, 0};
    const double av[2] = {1.0, 1.0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, with_row ? 1 : 0, JAOS_MINIMIZE, 0.0, cost, cl, cu,
                     rl, ru, with_row ? 2 : 0, with_row ? as : as0, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, 0, 2.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, 1, 2.0));
    return m;
}

static void test_a_quadratic_objective_branches_on_barrier_relaxations(void)
{
    jaos_model *m = miqp(true);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[2];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -8.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 2.0, x[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 1.0, x[1]);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.nodes >= 1);
    jaos_check_report chk;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, nullptr, 1e-6, &chk));
    TEST_ASSERT_TRUE(chk.primal_feasible);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -8.0, chk.primal_objective);

    jaos_model *b = miqp(true);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(b));
    TEST_ASSERT_EQUAL_INT64(jaos_work_units(m), jaos_work_units(b));
    double xb[2];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(b, xb, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_MEMORY(x, xb, sizeof x);
    jaos_model_free(b);
    jaos_model_free(m);

    m = miqp(false);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -8.2, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 3.0, x[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 1.0, x[1]);
    jaos_model_free(m);

    m = miqp(true);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_algorithm(m, JAOS_ALGORITHM_PRIMAL));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_solve(m));
    jaos_model_free(m);
}

static uint64_t miqp_next(uint64_t *s)
{
    *s = *s * 6364136223846793005u + 1442695040888963407u;
    return *s >> 33;
}

static void test_a_quadratic_objective_matches_enumeration(void)
{
    constexpr int64_t N = 6;
    constexpr int64_t M = 3;
    constexpr int64_t POINTS = 729;
    uint64_t seed = 20260909u;
    for (int inst = 0; inst < 24; inst++) {
        const double scale = inst % 2 == 0 ? 1.0 : 1000.0;
        double cost[N], quad[N], cl[N], cu[N], rl[M], ru[M], dense[M][N];
        double av[M * N];
        int64_t ai[M * N], as[N + 1], pt[N];
        for (int64_t j = 0; j < N; j++) {
            cost[j] = scale * ((double)(int64_t)(miqp_next(&seed) % 21) - 10.0);
            quad[j] = scale * (double)(1 + (int64_t)(miqp_next(&seed) % 6));
            cl[j] = 0.0;
            cu[j] = 2.0;
        }
        for (int64_t i = 0; i < M; i++)
            for (int64_t j = 0; j < N; j++)
                dense[i][j] = (double)(int64_t)(miqp_next(&seed) % 7) - 3.0;
        for (int64_t i = 0; i < M; i++) {
            rl[i] = -INFINITY;
            ru[i] = (double)(int64_t)(miqp_next(&seed) % 8);
        }
        int64_t nz = 0;
        as[0] = 0;
        for (int64_t j = 0; j < N; j++) {
            for (int64_t i = 0; i < M; i++)
                if (dense[i][j] != 0.0) {
                    ai[nz] = i;
                    av[nz] = dense[i][j];
                    nz++;
                }
            as[j + 1] = nz;
        }
        double best = INFINITY;
        for (int64_t code = 0; code < POINTS; code++) {
            int64_t c = code;
            for (int64_t j = 0; j < N; j++) {
                pt[j] = c % 3;
                c /= 3;
            }
            bool ok = true;
            for (int64_t i = 0; ok && i < M; i++) {
                double a = 0.0;
                for (int64_t j = 0; j < N; j++)
                    a += dense[i][j] * (double)pt[j];
                if (a > ru[i])
                    ok = false;
            }
            if (!ok)
                continue;
            double v = 0.0;
            for (int64_t j = 0; j < N; j++) {
                const double xj = (double)pt[j];
                v += cost[j] * xj + 0.5 * quad[j] * xj * xj;
            }
            if (v < best)
                best = v;
        }
        TEST_ASSERT_TRUE(best < INFINITY);

        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, N, M, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                         nz, as, ai, av));
        for (int64_t j = 0; j < N; j++) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jaos_set_col_quadratic(m, j, quad[j]));
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[N];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_solution(m, x, nullptr, nullptr, nullptr));
        const double slack = 1e-6 * (1.0 + fabs(best));
        TEST_ASSERT_TRUE(obj <= best + slack);
        TEST_ASSERT_TRUE(obj >= best - slack);
        for (int64_t j = 0; j < N; j++) {
            TEST_ASSERT_DOUBLE_WITHIN(1e-6, floor(x[j] + 0.5), x[j]);
            TEST_ASSERT_TRUE(x[j] >= -1e-6 && x[j] <= 2.0 + 1e-6);
        }
        for (int64_t i = 0; i < M; i++) {
            double a = 0.0;
            for (int64_t j = 0; j < N; j++)
                a += dense[i][j] * x[j];
            TEST_ASSERT_TRUE(a <= ru[i] + 1e-6);
        }
        jaos_model *b = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(b, N, M, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                         nz, as, ai, av));
        for (int64_t j = 0; j < N; j++) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(b, j, true));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jaos_set_col_quadratic(b, j, quad[j]));
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(b));
        TEST_ASSERT_EQUAL_INT64(jaos_work_units(m), jaos_work_units(b));
        double xb[N];
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_solution(b, xb, nullptr, nullptr, nullptr));
        TEST_ASSERT_EQUAL_MEMORY(x, xb, sizeof x);
        jaos_model_free(b);
        jaos_model_free(m);
    }
}

static void test_symmetry_does_not_swap_a_column_an_indicator_reads(void)
{
    constexpr int64_t N = 6;
    constexpr int64_t M = 1;
    const double cost[N] = {-8, -9, -8, 4, -7, 10};
    const double cl[N] = {0, -1, 0, 0, -1, 0};
    const double cu[N] = {1, 2, 1, 1, 1, 2};
    const double rl[M] = {-2.0}, ru[M] = {-2.0};
    const int64_t as[N + 1] = {0, 1, 2, 3, 3, 4, 5};
    const int64_t ai[5] = {0, 0, 0, 0, 0};
    const double av[5] = {-1, -2, -1, 1, -1};

    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, M, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     5, as, ai, av));
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 0, 0, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));

    double obj = 0.0, x[N];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -33.0, obj);
    if (fabs(x[0] - 1.0) < 0.5) {
        const double act = -x[0] - 2.0 * x[1] - x[2] + x[4] - x[5];
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, -2.0, act);
    }
    jaos_model_free(m);
}

static void test_an_indicator_column_wider_than_a_binary_still_branches(void)
{
    constexpr int64_t N = 4;
    constexpr int64_t M = 3;
    const double cost[N] = {3, 8, -4, 9};
    const double cl[N] = {-2, 0, 0, -2};
    const double cu[N] = {1, 2, 2, 2};
    const double rl[M] = {3.0, -INFINITY, -INFINITY};
    const double ru[M] = {3.0, -1.0, -1.0};
    const int64_t as[N + 1] = {0, 2, 5, 8, 11};
    const int64_t ai[11] = {0, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2};
    const double av[11] = {-2, -1, 1, 1, -2, 1, -2, 2, -1, -2, 2};

    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, M, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     11, as, ai, av));
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 2, 0, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 2000));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));

    double obj = 0.0, x[N];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -7.0, obj);
    if (fabs(x[0]) < 0.5) {
        const double act = -x[0] - 2.0 * x[1] + 2.0 * x[2] + 2.0 * x[3];
        TEST_ASSERT_TRUE(act <= -1.0 + 1e-6);
    }
    jaos_model_free(m);
}

static void test_propagation_that_fixes_an_indicator_column_wakes_its_row(void)
{
    constexpr int64_t N = 6;
    constexpr int64_t M = 3;
    const double cost[N] = {2, -7, -5, 6, 3, 8};
    const double cl[N] = {0, 0, 0, 0, 0, 0};
    const double cu[N] = {1, 3, 3, 1, 1, 1};
    const double rl[M] = {0.0, -2.0, -INFINITY};
    const double ru[M] = {INFINITY, INFINITY, -2.0};
    const int64_t as[N + 1] = {0, 3, 3, 5, 7, 10, 13};
    const int64_t ai[13] = {0, 1, 2, 0, 1, 1, 2, 0, 1, 2, 0, 1, 2};
    const double av[13] = {-2, -1, 1, -1, -2, 1, 1, -2, -1, 2, 1, 1, -2};

    for (int64_t rounds = 0; rounds <= 8; rounds += 8) {
        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, N, M, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                         13, as, ai, av));
        for (int64_t j = 0; j < N; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 2, 4, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_propagate(m, rounds));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1000));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));

        double obj = 0.0, x[N];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_solution(m, x, nullptr, nullptr, nullptr));
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, -18.0, obj);
        if (fabs(x[4]) < 0.5) {
            const double act = x[0] + x[3] + 2.0 * x[4] - 2.0 * x[5];
            TEST_ASSERT_TRUE(act <= -2.0 + 1e-6);
        }
        jaos_model_free(m);
    }
}

static void test_coefficient_tightening_shrinks_a_variable_upper_bound(void)
{
    constexpr int64_t N = 2;
    constexpr int64_t M = 1;
    const double cost[N] = {-1.0, 2.0};
    const double cl[N] = {0.0, 0.0}, cu[N] = {3.0, 1.0};
    const double rl[M] = {-INFINITY}, ru[M] = {0.0};
    const int64_t as[N + 1] = {0, 1, 2};
    const int64_t ai[2] = {0, 0};
    const double av[2] = {1.0, -10.0};

    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, M, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     2, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -1.0, obj);
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_EQUAL_INT64(0, rep.cuts);
    jaos_model_free(m);
}

static void test_coefficient_tightening_leaves_an_indicator_row_alone(void)
{
    constexpr int64_t N = 5;
    constexpr int64_t M = 1;
    const double cost[N] = {2, -3, -1, -3, -9};
    const double cl[N] = {0, 0, 0, 0, 0};
    const double cu[N] = {3, 3, 2, 1, 1};
    const double rl[M] = {-INFINITY}, ru[M] = {4.0};
    const int64_t as[N + 1] = {0, 1, 1, 2, 3, 4};
    const int64_t ai[4] = {0, 0, 0, 0};
    const double av[4] = {-2.0, 1.0, 2.0, 1.0};

    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, M, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     4, as, ai, av));
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 0, 3, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1000));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));

    double obj = 0.0, x[N];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -22.0, obj);
    const double act = -2.0 * x[0] + x[2] + 2.0 * x[3] + x[4];
    if (fabs(x[3] - 1.0) < 0.5)
        TEST_ASSERT_TRUE(act <= 4.0 + 1e-6);
    jaos_model_free(m);
}

static jaos_model *cover_of_three(double cost, double offset,
                                  bool continuous_cost)
{
    const int64_t n = continuous_cost ? 4 : 3;
    const double c[4] = {cost, cost, cost, 0.001};
    const double cl[4] = {0, 0, 0, 0}, cu[4] = {1, 1, 1, 1};
    const double rl[1] = {3.0}, ru[1] = {INFINITY};
    const int64_t as[5] = {0, 1, 2, 3, 3}, ai[3] = {0, 0, 0};
    const double av[3] = {2.0, 2.0, 2.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, n, 1, JAOS_MINIMIZE, offset, c, cl, cu, rl, ru, 3,
                     as, ai, av));
    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    return m;
}

static void test_a_whole_number_objective_rounds_the_bound_up(void)
{
    jaos_model *m = cover_of_three(1.0, 0.0, false);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, obj);
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    jaos_model_free(m);
}

static void test_an_objective_on_a_step_from_an_offset_rounds_to_it(void)
{
    jaos_model *m = cover_of_three(0.5, 0.25, false);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.25, obj);
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.25, rep.bound);
    jaos_model_free(m);
}

static void test_a_cost_on_a_continuous_column_keeps_the_bound_as_is(void)
{
    jaos_model *m = cover_of_three(1.0, 0.0, true);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, obj);
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.nodes > 1);
    jaos_model_free(m);
}

static jaos_model *forced_arc(void)
{
    const double c[2] = {0.01, 1.0}, cl[2] = {0, 0}, cu[2] = {10, 1};
    const double rl[2] = {-INFINITY, 3.0}, ru[2] = {0.0, INFINITY};
    const int64_t as[3] = {0, 2, 3}, ai[3] = {0, 1, 0};
    const double av[3] = {1.0, 1.0, -10.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 2, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, 3, as,
                     ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    return m;
}

static void test_implied_bounds_fix_the_binary_a_flow_needs(void)
{
    jaos_model *m = forced_arc();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.03, obj);
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    jaos_model_free(m);

    m = forced_arc();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.03, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.nodes > 1);
    jaos_model_free(m);
}

static void test_rounding_away_from_the_locks_finds_a_first_point(void)
{
    const double c[4] = {0.1, 0.2, 1.0, 1.0};
    const double cl[4] = {0, 0, 0, 0}, cu[4] = {20, 20, 1, 1};
    const double rl[3] = {5.0, -INFINITY, -INFINITY};
    const double ru[3] = {INFINITY, 0.0, 0.0};
    const int64_t as[5] = {0, 2, 4, 5, 6}, ai[6] = {0, 1, 0, 2, 1, 2};
    const double av[6] = {1.0, 1.0, 1.0, 1.0, -12.0, -12.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 4, 3, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, 6, as,
                     ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 2, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 3, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rins(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.has_incumbent);
    TEST_ASSERT_EQUAL_INT64(1, rep.first_incumbent_node);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.5, rep.incumbent);
    jaos_model_free(m);
}

static void test_a_quadratic_node_without_an_interior_still_solves(void)
{
    constexpr int64_t N = 6;
    constexpr int64_t M = 2;
    const double cost[N] = {-19, -19, -19, -19, -19, -19};
    const double quad[N] = {4, 2, 6, 4, 8, 12};
    const double cl[N] = {0, 0, 0, 0, 0, 0};
    const double cu[N] = {1, 1, 1, 1, 1, 1};
    const double rl[M] = {3.0, 1.0}, ru[M] = {3.0, 1.0};
    const int64_t as[N + 1] = {0, 1, 3, 5, 7, 9, 10};
    const int64_t ai[10] = {0, 0, 1, 0, 1, 0, 1, 0, 1, 0};
    const double av[10] = {1, 1, 2, 1, 1, 1, 1, 1, 1, 1};

    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, M, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     10, as, ai, av));
    for (int64_t j = 0; j < N; j++) {
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, j, quad[j]));
    }
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));

    double obj = 0.0, x[N];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -47.0, obj);
    const double want[N] = {1, 0, 0, 1, 0, 1};
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, want[j], x[j]);
    jaos_model_free(m);
}

static void test_a_quadratic_objective_breaks_the_symmetry(void)
{
    constexpr int64_t N = 6;
    const double cost[N] = {-10.0, -10.0, -10.0, -10.0, -10.0, -10.0};
    const double q[N] = {2.0, 4.0, 6.0, 8.0, 10.0, 12.0};
    double lo[N], hi[N], av[N];
    int64_t as[N + 1], ai[N];
    for (int64_t j = 0; j < N; j++) {
        lo[j] = 0.0;
        hi[j] = 1.0;
        as[j] = j;
        ai[j] = 0;
        av[j] = 1.0;
    }
    as[N] = N;
    const double rl[1] = {-INFINITY}, ru[1] = {3.0};

    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, 1, JAOS_MINIMIZE, 0.0, cost, lo, hi, rl, ru, N, as,
                     ai, av));
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    jaos_mip_report sym;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &sym));
    TEST_ASSERT_TRUE(sym.symmetry_generators > 0);
    jaos_model_free(m);

    m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, 1, JAOS_MINIMIZE, 0.0, cost, lo, hi, rl, ru, N, as,
                     ai, av));
    for (int64_t j = 0; j < N; j++) {
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, j, q[j]));
    }
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(0, rep.symmetry_generators);
    double obj = 0.0, x[N];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -24.0, obj);
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, j < 3 ? 1.0 : 0.0, x[j]);
    jaos_model_free(m);
}

static void test_the_symmetry_search_finds_the_groups_of_a_partition_with_twins(void)
{
    constexpr int64_t P = 26;
    constexpr int64_t G = 5;
    constexpr int64_t TWINS = 6;
    constexpr int64_t NC = P + P * G;
    constexpr int64_t NR = P * G + P + G;
    constexpr int64_t NZ = P * G + P * G * (P + 2);
    const int64_t size[G] = {5, 5, 5, 5, 6};
    static int64_t a[P][P];
    uint64_t s = 7;
    for (int64_t i = 0; i < P; i++)
        for (int64_t k = i + 1; k < P; k++) {
            s = (s * 1103515245u + 12345u) % 2147483648u;
            a[i][k] = a[k][i] = 1 + (int64_t)(s >> 16) % 5;
        }
    for (int64_t t = 0; t < TWINS; t++)
        for (int64_t l = 0; l < P; l++)
            if (l != 2 * t && l != 2 * t + 1)
                a[2 * t + 1][l] = a[l][2 * t + 1] = a[2 * t][l];
    static double cost[NC], cl[NC], cu[NC], rl[NR], ru[NR], av[NZ];
    static int64_t as[NC + 1], ai[NZ];
    int64_t nz = 0;
    for (int64_t i = 0; i < P; i++) {
        as[i] = nz;
        cost[i] = 1.0;
        cl[i] = 0.0;
        cu[i] = 20.0;
        for (int64_t g = 0; g < G; g++) {
            ai[nz] = i * G + g;
            av[nz++] = 1.0;
        }
    }
    for (int64_t k = 0; k < P; k++)
        for (int64_t g = 0; g < G; g++) {
            const int64_t j = P + k * G + g;
            as[j] = nz;
            cost[j] = 0.0;
            cl[j] = 0.0;
            cu[j] = 1.0;
            for (int64_t i = 0; i < P; i++) {
                ai[nz] = i * G + g;
                av[nz++] = -(double)(i == k ? 5 : a[i][k]);
            }
            ai[nz] = P * G + k;
            av[nz++] = 1.0;
            ai[nz] = P * G + P + g;
            av[nz++] = 1.0;
        }
    as[NC] = nz;
    for (int64_t r = 0; r < P * G; r++) {
        rl[r] = -5.0;
        ru[r] = INFINITY;
    }
    for (int64_t k = 0; k < P; k++)
        rl[P * G + k] = ru[P * G + k] = 1.0;
    for (int64_t g = 0; g < G; g++)
        rl[P * G + P + g] = ru[P * G + P + g] = (double)size[g];

    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, NC, NR, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru, nz,
                     as, ai, av));
    for (int64_t j = P; j < NC; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(32, rep.symmetry_orbits);
    jaos_model_free(m);
}

static void test_an_infeasible_quadratic_model_says_so(void)
{
    const double cost[2] = {1.0, 1.0}, lo[2] = {0.0, 0.0}, hi[2] = {1.0, 1.0};
    const double rl[1] = {3.0}, ru[1] = {INFINITY};
    const int64_t as[3] = {0, 1, 2}, ai[2] = {0, 0};
    const double av[2] = {1.0, 1.0};

    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, cost, lo, hi, rl, ru, 2, as,
                     ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, 0, 2.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, 1, 2.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    jaos_model_free(m);

    m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, cost, lo, hi, rl, ru, 2, as,
                     ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, 0, 2.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, 1, 2.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    jaos_model_free(m);
}

static void test_a_cut_never_shuts_out_every_point(void)
{
    constexpr int64_t N = 5;
    constexpr int64_t M = 3;
    const double cost[N] = {6.0, -1.0, 9.0, 8.0, 3.0};
    const double dense[M][N] = {
        {-3.0,  2.0,  2.0,  0.0,  2.0},
        { 3.0,  0.0,  2.0,  1.0,  3.0},
        { 0.0, -1.0, -1.0,  3.0,  3.0},
    };
    const double rl[M] = {-3.0, -INFINITY, 2.0};
    const double ru[M] = {-1.0, 4.0, 2.0};
    double lo[N], hi[N], av[M * N];
    int64_t ai[M * N], as[N + 1], nz = 0;
    for (int64_t j = 0; j < N; j++) {
        lo[j] = 0.0;
        hi[j] = 1.0;
    }
    as[0] = 0;
    for (int64_t j = 0; j < N; j++) {
        for (int64_t i = 0; i < M; i++)
            if (dense[i][j] != 0.0) {
                ai[nz] = i;
                av[nz] = dense[i][j];
                nz++;
            }
        as[j + 1] = nz;
    }
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, M, JAOS_MINIMIZE, 0.0, cost, lo, hi, rl, ru, nz, as,
                     ai, av));
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[N];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 13.0, obj);
    const double want[N] = {1.0, 1.0, 0.0, 1.0, 0.0};
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, want[j], x[j]);
    jaos_model_free(m);
}

static void test_a_conflict_rests_only_on_rows_that_always_hold(void)
{
    constexpr int64_t N = 9;
    constexpr int64_t M = 3;
    const double cost[N] = {0.0, -8.0, 9.0, -1.0, 3.0, -2.0, -10.0, 10.0, -5.0};
    const double dense[M][N] = {
        { 2.0, -1.0,  3.0,  2.0,  0.0,  1.0, -3.0,  3.0,  0.0},
        { 1.0, -3.0,  2.0,  3.0,  2.0,  2.0,  0.0,  3.0, -1.0},
        {-1.0, -3.0,  1.0, -1.0, -2.0, -1.0, -3.0, -3.0,  1.0},
    };
    const double rl[M] = {3.0, 3.0, -7.0};
    const double ru[M] = {3.0, 4.0, -7.0};
    const double want[N] = {1.0, 1.0, 0.0, 1.0, 1.0, 0.0, 0.0, 0.0, 0.0};
    double lo[N], hi[N], av[M * N];
    int64_t ai[M * N], as[N + 1], nz = 0;
    for (int64_t j = 0; j < N; j++) {
        lo[j] = 0.0;
        hi[j] = 1.0;
    }
    as[0] = 0;
    for (int64_t j = 0; j < N; j++) {
        for (int64_t i = 0; i < M; i++)
            if (dense[i][j] != 0.0) {
                ai[nz] = i;
                av[nz] = dense[i][j];
                nz++;
            }
        as[j + 1] = nz;
    }
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, M, JAOS_MAXIMIZE, 0.0, cost, lo, hi, rl, ru, nz, as,
                     ai, av));
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 4));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[N];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -6.0, obj);
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, want[j], x[j]);
    jaos_model_free(m);
}

static void test_the_knapsack_finds_the_integer_optimum(void)
{
    jaos_model *m = knapsack();
    bool isint = false;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(m, 1, &isint));
    TEST_ASSERT_TRUE(isint);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[1]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, x[2]);

    TEST_ASSERT_TRUE(x[0] == 1.0 && x[1] == 1.0 && x[2] == 0.0);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));

    TEST_ASSERT_TRUE(rep.cuts >= 1);
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_TRUE(rep.has_incumbent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, rep.incumbent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, rep.bound);

    jaos_check_report ck;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, nullptr, 1e-7, &ck));
    TEST_ASSERT_TRUE(ck.primal_feasible);
    TEST_ASSERT_EQUAL_DOUBLE(0.0, ck.max_integrality_violation);
    x[2] = 0.5;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, nullptr, 1e-7, &ck));
    TEST_ASSERT_FALSE(ck.primal_feasible);
    TEST_ASSERT_EQUAL_DOUBLE(0.5, ck.max_integrality_violation);

    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, false));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NOT_RUN, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_TRUE(obj > 9.0 + 1e-6);
    jaos_model_free(m);
}

static void test_a_fractional_root_branches_to_the_integer_answer(void)
{
    const double cost[2] = { 1.0, 1.0 }, cl[2] = { 0, 0 };
    const double cu[2] = { INFINITY, INFINITY };
    const double rl[1] = { -INFINITY }, ru[1] = { 3.0 };
    const int64_t as[3] = { 0, 1, 2 }, ai[2] = { 0, 0 };
    const double av[2] = { 2.0, 2.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     2, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, obj);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.cuts >= 1);
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);

    double x1[2], x2[2];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x1, nullptr, nullptr, nullptr));
    const int64_t nodes = rep.nodes, work = jaos_work_units(m);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(nodes, rep.nodes);
    TEST_ASSERT_EQUAL_INT64(work, jaos_work_units(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x2, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    jaos_model_free(m);
}

static void test_an_integer_model_with_no_integer_point_is_infeasible(void)
{

    const double cost[1] = { 1.0 }, cl[1] = { 0.2 }, cu[1] = { 0.8 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 1, 0, JAOS_MINIMIZE, 0.0, cost, cl, cu, nullptr,
                     nullptr, 0, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_FALSE(rep.has_incumbent);

    TEST_ASSERT_EQUAL_INT64(0, rep.nodes);
    double x[1];
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_mip_incumbent(m, x, nullptr));
    jaos_model_free(m);
}

static jaos_model *ray_over_parity(double rhs)
{
    const double inf = jaos_infinity();
    const double cost[2] = {0.0, -1.0}, cl[2] = {-5.0, 0.0}, cu[2] = {5.0, inf};
    const double rl[1] = {rhs}, ru[1] = {rhs};
    const int64_t as[3] = {0, 1, 1}, ai[1] = {0};
    const double av[1] = {2.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru, 1, as,
                     ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    return m;
}

static void test_an_unbounded_relaxation_with_no_integer_point_is_infeasible(void)
{
    jaos_model *m = ray_over_parity(1.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    jaos_model_free(m);
    m = ray_over_parity(2.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_UNBOUNDED, jaos_status_of(m));
    jaos_model_free(m);
}

static jaos_model *ray_under_sos(double x2_cost)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    const double inf = jaos_infinity();
    const double cost[2] = {-1.0, x2_cost};
    const double cl[2] = {0.0, 0.0}, cu[2] = {inf, inf};
    const double rl[1] = {-inf}, ru[1] = {1.0};
    const int64_t as[3] = {0, 1, 2}, ai[2] = {0, 0};
    const double av[2] = {1.0, -1.0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru, 2, as,
                     ai, av));
    const int64_t sc[2] = {0, 1};
    const double sw[2] = {1.0, 2.0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_sos(m, 1, 2, sc, sw));
    return m;
}

static jaos_model *ray_under_indicator(void)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    const double inf = jaos_infinity();
    const double cost[3] = {-1.0, 0.0, 0.0};
    const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {inf, inf, 1.0};
    const double rl[3] = {-inf, 1.0, -inf}, ru[3] = {0.0, inf, 5.0};
    const int64_t as[4] = {0, 1, 3, 4}, ai[4] = {0, 0, 2, 1};
    const double av[4] = {1.0, -1.0, 1.0, 1.0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 3, 3, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru, 4, as,
                     ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 2, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 2, 2, 1));
    return m;
}

static void test_an_unbounded_relaxation_splits_on_sos_sets_and_indicators(void)
{
    jaos_model *m = ray_under_sos(0.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -1.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, x[1]);
    jaos_model_free(m);
    m = ray_under_sos(-1.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_UNBOUNDED, jaos_status_of(m));
    jaos_model_free(m);
    m = ray_under_indicator();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -5.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_DOUBLE(1.0, x[2]);
    jaos_model_free(m);
}

static void test_a_work_limit_stops_the_tree_and_keeps_the_incumbent(void)
{
    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    const int64_t full = jaos_work_units(m);
    TEST_ASSERT_TRUE(full > 0);

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_work_limit(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_WORK_LIMIT, jaos_status_of(m));
    double x[3];
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
        jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_work_limit(m, 4 * full + 1000));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_incumbent(m, x, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
    jaos_model_free(m);
}

static jaos_model *knapsack5(void);

static void test_a_work_limit_on_a_tree_lands_near_the_limit(void)
{
    jaos_model *m = knapsack5();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    const int64_t full = jaos_work_units(m);
    TEST_ASSERT_TRUE(full > 1);
    jaos_model_free(m);

    m = knapsack5();
    const int64_t limit = full / 2;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_work_limit(m, limit));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_WORK_LIMIT, jaos_status_of(m));
    TEST_ASSERT_TRUE(jaos_work_units(m) >= limit);
    TEST_ASSERT_TRUE(jaos_work_units(m) < full);
    jaos_model_free(m);
}

static void test_the_marks_ride_with_their_columns_and_copy(void)
{
    jaos_model *m = knapsack();
    const int64_t del[1] = { 0 };
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_delete_cols(m, 1, del));
    bool isint = true;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(m, 0, &isint));
    TEST_ASSERT_FALSE(isint);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(m, 1, &isint));
    TEST_ASSERT_TRUE(isint);
    const double one = 1.0, zero = 0.0, inf = INFINITY;
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_add_cols(m, 1, &one, &zero, &inf, 0, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(m, 2, &isint));
    TEST_ASSERT_FALSE(isint);
    jaos_model *c = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &c));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(c, 1, &isint));
    TEST_ASSERT_TRUE(isint);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_col_integer(m, 3, true));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_gap(m, -1.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_gap(m, 0.0));
    jaos_model_free(c);
    jaos_model_free(m);
}

static void test_the_readers_and_writers_carry_the_marks(void)
{

    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_read_mps(m, "tests/data/t4_int.mps"),
                                  jaos_model_error(m));
    bool a = false, b = false, c = false;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(m, 0, &a));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(m, 1, &b));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(m, 2, &c));
    TEST_ASSERT_TRUE(a && !b && c);
    TEST_ASSERT_EQUAL_DOUBLE(1.0, m->col_upper[2]);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.5, obj);
    double xz[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, xz, nullptr, nullptr, nullptr));
    TEST_ASSERT_TRUE(xz[0] == floor(xz[0]) && xz[2] == 1.0);

    const char *paths[2] = { "build/tm_tmp.mps", "build/tm_tmp.lp" };
    for (int k = 0; k < 2; k++) {
        jaos_model *back = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, k == 0 ? jaos_write_mps(m, paths[k])
                                              : jaos_write_lp(m, paths[k]));
        TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, k == 0 ? jaos_read_mps(back, paths[k])
                                                      : jaos_read_lp(back, paths[k]),
                                      jaos_model_error(back));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(back, 0, &a));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(back, 1, &b));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(back, 2, &c));
        TEST_ASSERT_TRUE(a && !b && c);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(back));
        double o2 = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(back, &o2));
        TEST_ASSERT_EQUAL_MEMORY(&obj, &o2, sizeof obj);
        jaos_model_free(back);
        remove(paths[k]);
    }

    jaos_model *l = fresh();
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_read_lp(l, "tests/data/g_int.lp"),
                                  jaos_model_error(l));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(l, 0, &a));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_integer(l, 1, &b));
    TEST_ASSERT_TRUE(a && b);
    TEST_ASSERT_EQUAL_DOUBLE(1.0, l->col_upper[1]);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(l));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(l, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, obj);

    jaos_model_free(l);
    jaos_model_free(m);
}

static void test_without_cuts_or_dive_the_tree_branches_to_the_same_answer(void)
{
    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(0, rep.cuts);
    TEST_ASSERT_TRUE(rep.nodes >= 2);
    const int64_t dived = rep.nodes;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.nodes >= 2);
    (void)dived;

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_cut_rounds_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.cuts >= 1);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
    jaos_model_free(m);

    const double cost[2] = { 1.0, 0.999 }, cl[2] = { 0, 0 };
    const double cu[2] = { INFINITY, INFINITY };
    const double rl[1] = { -INFINITY }, ru[1] = { 3.0 };
    const int64_t as[3] = { 0, 1, 2 }, ai[2] = { 0, 0 };
    const double av[2] = { 2.0, 2.0 };
    m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     2, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.nodes >= 3);
    jaos_model_free(m);
}

static void test_a_cut_over_continuous_columns_keeps_the_integer_optimum(void)
{
    const double cost[3] = { 3.0, 2.0, 1.0 }, cl[3] = { 0, 0, 0 };
    const double cu[3] = { 3.0, 3.0, 1.0 };
    const double rl[2] = { -INFINITY, -INFINITY }, ru[2] = { 5.5, 4.5 };
    const int64_t as[4] = { 0, 2, 4, 6 }, ai[6] = { 0, 1, 0, 1, 0, 1 };
    const double av[6] = { 2.0, 1.0, 1.0, 2.0, 1.0, 1.0 };
    for (int pass = 0; pass < 2; pass++) {
        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 3, 2, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                         6, as, ai, av));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
        if (pass == 1)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[3];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 8.5, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        TEST_ASSERT_TRUE(x[0] == 2.0 && x[1] == 1.0);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.5, x[2]);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (pass == 0)
            TEST_ASSERT_TRUE(rep.cuts >= 1);
        else
            TEST_ASSERT_EQUAL_INT64(0, rep.cuts);
        jaos_check_report ck;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_check_solution(m, x, nullptr, 1e-7, &ck));
        TEST_ASSERT_TRUE(ck.primal_feasible);
        jaos_model_free(m);
    }
}

static void test_the_rounding_heuristic_takes_the_relaxations_neighbour(void)
{
    const double cost[2] = { 1.0, 1.0 }, cl[2] = { 0, 0 };
    const double cu[2] = { INFINITY, INFINITY };
    const double rl[3] = { -INFINITY, -INFINITY, -INFINITY };
    const double ru[3] = { 3.6, 2.2, 1.4 };
    const int64_t as[3] = { 0, 2, 4 }, ai[4] = { 0, 1, 0, 2 };
    const double av[4] = { 1.0, 1.0, 1.0, 1.0 };
    for (int on = 1; on >= 0; on--) {
        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 2, 3, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                         4, as, ai, av));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, on != 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));

        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[2], ra[3];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, ra, nullptr, nullptr));
        TEST_ASSERT_TRUE(x[0] == 2.0 && x[1] == 1.0);

        TEST_ASSERT_DOUBLE_WITHIN(1e-12, 3.0, ra[0]);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (on) {
            TEST_ASSERT_TRUE(rep.heuristic_points >= 1);
            TEST_ASSERT_EQUAL_INT64(1, rep.first_incumbent_node);
        } else {
            TEST_ASSERT_EQUAL_INT64(0, rep.heuristic_points);
            TEST_ASSERT_TRUE(rep.first_incumbent_node >= 2);
        }
        jaos_check_report ck;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_check_solution(m, x, nullptr, 1e-7, &ck));
        TEST_ASSERT_TRUE(ck.primal_feasible);
        jaos_model_free(m);
    }
}

static char g_log[4096];
static void capture_log(void *user, jaos_log_level level, const char *line)
{
    (void)level; (void)user;
    const size_t have = strlen(g_log);
    snprintf(g_log + have, sizeof g_log - have, "%s\n", line);
}

static void test_an_infeasible_rounding_is_not_taken(void)
{
    const double cost[2] = { 1.0, 1.0 }, cl[2] = { 0, 0 };
    const double cu[2] = { INFINITY, INFINITY };
    const double rl[1] = { 1.0 }, ru[1] = { 3.0 };
    const int64_t as[3] = { 0, 1, 2 }, ai[2] = { 0, 0 };
    const double av[2] = { 2.0, 2.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     2, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rins(m, 0));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, obj);
    TEST_ASSERT_NULL(strstr(g_log, "incumbent 2"));
    TEST_ASSERT_NOT_NULL(strstr(g_log, "incumbent 1 by"));
    jaos_model_free(m);
}

static void test_the_tree_logs_its_start_root_and_end(void)
{
    jaos_model *m = knapsack();
    double x1[3], x2[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x1, nullptr, nullptr, nullptr));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x2, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "branch and bound: 3 integer columns of 3"));
    TEST_ASSERT_NOT_NULL(strstr(g_log, "root: relaxation"));
    TEST_ASSERT_NOT_NULL(strstr(g_log, "branch and bound: optimal after"));
    jaos_model_free(m);
}

static jaos_model *excess_model(double zcoef)
{
    const double cost[4] = {1.0, 0.0, 0.0, 0.0};
    const double cl[4] = {0.0, 0.0, 0.0, 0.0}, cu[4] = {10.0, 1.0, 1.0, 1.0};
    const double rl[2] = {-1.0, 2.0}, ru[2] = {INFINITY, INFINITY};
    const int64_t as[5] = {0, 1, 3, 5, 7};
    const int64_t ai[7] = {0, 0, 1, 0, 1, 0, 1};
    const double av[7] = {zcoef, -1.0, 1.0, -1.0, 1.0, -1.0, 1.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 4, 2, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     7, as, ai, av));
    for (int64_t j = 1; j < 4; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    return m;
}

static void test_a_costed_continuous_column_bounded_by_whole_rows_rounds_the_bound(void)
{
    jaos_model *m = excess_model(1.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, obj);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "branch and bound: 1 continuous columns "
                                       "share rows"));
    jaos_model_free(m);

    m = excess_model(2.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.5, obj);
    TEST_ASSERT_NULL(strstr(g_log, "continuous columns share rows"));
    TEST_ASSERT_NULL(strstr(g_log, "is a multiple of"));
    jaos_model_free(m);
}

static jaos_model *defined_cost_model(double coef)
{
    const double cost[4] = {1.0, 0.0, 0.0, 0.0};
    const double cl[4] = {0.0, 0.0, 0.0, 0.0}, cu[4] = {99.0, 1.0, 1.0, 1.0};
    const double rl[3] = {0.0, 3.0, 0.0}, ru[3] = {0.0, INFINITY, INFINITY};
    const int64_t as[5] = {0, 2, 4, 6, 8};
    const int64_t ai[8] = {0, 2, 0, 1, 0, 1, 0, 1};
    const double av[8] = {1.0, 1.0, -3.0, 2.0, -coef, 2.0, -4.0, 2.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 4, 3, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     8, as, ai, av));
    for (int64_t j = 1; j < 4; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    return m;
}

static void test_a_cost_defined_by_whole_columns_rounds_the_bound(void)
{
    const double coef[2] = {5.0, 5.0001234}, want[2] = {7.0, 7.0};
    for (int k = 0; k < 2; k++) {
        jaos_model *m = defined_cost_model(coef[k]);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, want[k], obj);
        if (k == 0)
            TEST_ASSERT_NOT_NULL(strstr(g_log, "the objective is a multiple of 1 "));
        else
            TEST_ASSERT_NULL(strstr(g_log, "the objective is a multiple of"));
        jaos_model_free(m);
    }
}

static jaos_model *cluster_model(bool whole_cost)
{
    enum { P = 4, G = 2, NC = P + P * G, NR = P * G + P + G };
    static const double w[P][P] = {{0, 1, 0, 2}, {1, 0, 0, 3},
                                   {0, 0, 0, 3}, {2, 3, 3, 0}};
    double cost[NC], cl[NC], cu[NC], rl[NR], ru[NR], av[64];
    int64_t as[NC + 1], ai[64], nz = 0;
    for (int64_t j = 0; j < NC; j++) {
        cost[j] = j < P ? 1.0 : 0.0;
        cl[j] = 0.0;
        cu[j] = j < P ? 20.0 : 1.0;
    }
    for (int64_t r = 0; r < NR; r++) {
        rl[r] = r < P * G ? -3.0 : r < P * G + P ? 1.0 : 2.0;
        ru[r] = r < P * G ? INFINITY : rl[r];
    }
    for (int64_t i = 0; i < P; i++) {
        as[i] = nz;
        for (int64_t g = 0; g < G; g++) {
            ai[nz] = i * G + g;
            av[nz++] = 1.0;
        }
    }
    for (int64_t k = 0; k < P; k++)
        for (int64_t g = 0; g < G; g++) {
            as[P + k * G + g] = nz;
            for (int64_t i = 0; i < P; i++) {
                const double v = i == k ? -3.0 : -w[i][k];
                if (v != 0.0) {
                    ai[nz] = i * G + g;
                    av[nz++] = v;
                }
            }
            ai[nz] = P * G + k;
            av[nz++] = 1.0;
            ai[nz] = P * G + P + g;
            av[nz++] = 1.0;
        }
    as[NC] = nz;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, NC, NR, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     nz, as, ai, av));
    for (int64_t j = whole_cost ? 0 : P; j < NC; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    return m;
}

static void test_gomory_cuts_read_a_column_whole_at_an_optimum_as_integer(void)
{
    double root[2] = {0.0, 0.0};
    for (int k = 0; k < 2; k++) {
        jaos_model *m = cluster_model(k == 1);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        const char *at = strstr(g_log, "root: relaxation ");
        TEST_ASSERT_NOT_NULL(at);
        root[k] = strtod(at + strlen("root: relaxation "), nullptr);
        if (k == 0)
            TEST_ASSERT_NOT_NULL(strstr(g_log, "4 continuous columns share "
                                               "rows"));
        jaos_model_free(m);
    }
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, root[1], root[0]);
    TEST_ASSERT_TRUE(root[0] > 4.25);

    jaos_model *m = cluster_model(false);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 6.0, obj);
    jaos_model_free(m);
}

static double cluster_root(bool whole_cost, int64_t rounds, int64_t *gomory)
{
    jaos_model *m = cluster_model(whole_cost);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    if (rounds >= 0)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, rounds));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    const char *at = strstr(g_log, "root: relaxation ");
    TEST_ASSERT_NOT_NULL(at);
    const double root = strtod(at + strlen("root: relaxation "), nullptr);
    const char *g = strstr(g_log, " rounds of Gomory cuts");
    *gomory = 0;
    if (g != nullptr) {
        while (g > g_log && g[-1] >= '0' && g[-1] <= '9')
            g--;
        *gomory = strtoll(g, nullptr, 10);
    }
    jaos_model_free(m);
    return root;
}

static void test_gomory_rounds_go_past_the_first_while_they_lift(void)
{
    int64_t more = 0, one = 0, whole = 0;
    const double r_more = cluster_root(false, -1, &more);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "the root's Gomory rounds go past "
                                       "the first"));
    const double r_one = cluster_root(false, 1, &one);
    TEST_ASSERT_NULL(strstr(g_log, "rounds of Gomory cuts"));
    const double r_whole = cluster_root(true, -1, &whole);
    TEST_ASSERT_NULL(strstr(g_log, "rounds of Gomory cuts"));
    TEST_ASSERT_TRUE(more > 1);
    TEST_ASSERT_EQUAL_INT64(0, one);
    TEST_ASSERT_EQUAL_INT64(0, whole);
    TEST_ASSERT_TRUE(r_more > r_one + 1e-6);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, r_one, r_whole);
}

static jaos_model *exact_pick(void)
{
    const double c[5] = {2, 3, 4, 3, 5};
    const double cl[5] = {0, 0, 0, 0, 0}, cu[5] = {1, 1, 1, 1, 1};
    const double rl[2] = {13.0, -INFINITY}, ru[2] = {13.0, 3.0};
    const int64_t as[6] = {0, 2, 4, 6, 8, 10};
    const int64_t ai[10] = {0, 1, 0, 1, 0, 1, 0, 1, 0, 1};
    const double av[10] = {3, 1, 5, 1, 7, 1, 4, 1, 6, 1};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 5, 2, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, 10, as,
                     ai, av));
    for (int64_t j = 0; j < 5; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rins(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
    return m;
}

static void test_a_feasibility_jump_finds_a_point_on_an_equality_row(void)
{
    jaos_model *m = exact_pick();
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.has_incumbent);
    TEST_ASSERT_EQUAL_INT64(1, rep.first_incumbent_node);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, rep.incumbent);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "root: incumbent 9 by feasibility jump"));
    jaos_model_free(m);

    m = exact_pick();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_FALSE(rep.has_incumbent);
    jaos_model_free(m);
}

static void test_a_jump_under_the_objective_row_reaches_the_bound(void)
{
    const double c[9] = {11, 13, 7, 20, 2, 19, 15, 2, 12};
    const double first[9] = {6, 4, 6, 3, 1, 4, 3, 2, 3};
    const double second[9] = {5, 3, 1, 3, 1, 8, 6, 1, 8};
    const double cl[9] = {0}, cu[9] = {1, 1, 1, 1, 1, 1, 1, 1, 1};
    const double rl[2] = {13.0, 16.0}, ru[2] = {13.0, 16.0};
    int64_t as[10], ai[18];
    double av[18];
    for (int64_t j = 0; j < 9; j++) {
        as[j] = 2 * j;
        ai[2 * j] = 0;
        ai[2 * j + 1] = 1;
        av[2 * j] = first[j];
        av[2 * j + 1] = second[j];
    }
    as[9] = 18;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 9, 2, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, 18, as,
                     ai, av));
    for (int64_t j = 0; j < 9; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rins(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 36.0, rep.incumbent);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "root: incumbent 50 by feasibility jump\n"));
    TEST_ASSERT_NOT_NULL(strstr(g_log, "root: incumbent 36 by feasibility jump "
                                       "under the objective row 36"));
    jaos_model_free(m);
}

static jaos_model *cryptarithm(void)
{
    constexpr int64_t N = 7;
    constexpr int64_t C = N * N;
    constexpr int64_t R = 2 * N + 1;
    const int64_t perm[N] = { 0, 3, 5, 1, 6, 2, 4 };
    double c[C], cl[C], cu[C], rl[R], ru[R], av[3 * C], place = 1.0, total = 0.0;
    int64_t as[C + 1], ai[3 * C], p = 0;
    for (int64_t l = 0; l < N; l++) {
        for (int64_t d = 0; d < N; d++) {
            const int64_t q = l * N + d;
            as[q] = p;
            c[q] = l == 0 ? (double)d : 0.0;
            cl[q] = 0.0;
            cu[q] = 1.0;
            ai[p] = l;
            av[p++] = 1.0;
            ai[p] = N + d;
            av[p++] = 1.0;
            if (d > 0) {
                ai[p] = 2 * N;
                av[p++] = place * (double)d;
            }
        }
        total += place * (double)perm[l];
        place *= (double)N;
    }
    as[C] = p;
    for (int64_t i = 0; i < 2 * N; i++)
        rl[i] = ru[i] = 1.0;
    rl[2 * N] = ru[2 * N] = total;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, C, R, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, p, as, ai,
                     av));
    for (int64_t q = 0; q < C; q++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, q, true));
    return m;
}

static void test_exchanges_between_assignment_rows_find_a_permutation(void)
{
    const int64_t perm[7] = { 0, 3, 5, 1, 6, 2, 4 };
    jaos_model *m = cryptarithm();
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.first_incumbent_node);
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, rep.incumbent);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "by exchanges between assignment rows"));
    double x[49];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    for (int64_t l = 0; l < 7; l++)
        for (int64_t d = 0; d < 7; d++)
            TEST_ASSERT_EQUAL_DOUBLE(d == perm[l] ? 1.0 : 0.0, x[l * 7 + d]);
    jaos_model_free(m);

    m = cryptarithm();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, rep.incumbent);
    TEST_ASSERT_TRUE(rep.first_incumbent_node > 1);
    jaos_model_free(m);
}

static jaos_model *balanced_groups(void)
{
    constexpr int64_t N = 12;
    constexpr int64_t K = 3;
    constexpr int64_t C = N * K + 2 * K;
    constexpr int64_t R = N + K;
    const double wt[N] = { 12, 89, 98, 31, 97, 15, 55, 38, 65, 99, 19, 24 };
    double c[C], cl[C], cu[C], rl[R], ru[R], av[2 * C];
    int64_t as[C + 1], ai[2 * C], p = 0;
    for (int64_t i = 0; i < N; i++)
        for (int64_t k = 0; k < K; k++) {
            const int64_t q = i * K + k;
            as[q] = p;
            c[q] = 0.0;
            cl[q] = 0.0;
            cu[q] = 1.0;
            ai[p] = i;
            av[p++] = 1.0;
            ai[p] = N + k;
            av[p++] = wt[i];
        }
    for (int64_t k = 0; k < K; k++)
        for (int64_t s = 0; s < 2; s++) {
            const int64_t q = N * K + 2 * k + s;
            as[q] = p;
            c[q] = 1.0;
            cl[q] = 0.0;
            cu[q] = INFINITY;
            ai[p] = N + k;
            av[p++] = s == 0 ? -1.0 : 1.0;
        }
    as[C] = p;
    for (int64_t i = 0; i < N; i++)
        rl[i] = ru[i] = 1.0;
    for (int64_t k = 0; k < K; k++)
        rl[N + k] = ru[N + k] = 214.0;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, C, R, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, p, as, ai,
                     av));
    for (int64_t q = 0; q < N * K; q++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, q, true));
    return m;
}

static void test_threshold_accepting_over_items_balances_the_groups(void)
{
    jaos_model *m = balanced_groups();
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, rep.incumbent);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "by threshold accepting over the items "
                                       "of the partitioning rows"));
    double x[48], load[3] = { 0.0, 0.0, 0.0 };
    const double wt[12] = { 12, 89, 98, 31, 97, 15, 55, 38, 65, 99, 19, 24 };
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    for (int64_t i = 0; i < 12; i++)
        for (int64_t k = 0; k < 3; k++)
            load[k] += wt[i] * x[i * 3 + k];
    for (int64_t k = 0; k < 3; k++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, 214.0, load[k]);
    jaos_model_free(m);

    m = balanced_groups();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, rep.incumbent);
    TEST_ASSERT_TRUE(rep.nodes > 1);
    jaos_model_free(m);
}

static char g_found[8192];
static void capture_found(void *user, jaos_log_level level, const char *line)
{
    (void)level; (void)user;
    if (strstr(line, ": incumbent ") == nullptr)
        return;
    const size_t have = strlen(g_found);
    snprintf(g_found + have, sizeof g_found - have, "%s\n", line);
}

static jaos_model *market_split(int64_t nrow, int64_t nbin, uint32_t seed)
{
    uint32_t s = seed * 2654435761u;
    if (s == 0)
        s = 1;
    const int64_t nc = nbin + 2 * nrow;
    double *a = malloc((size_t)(nrow * nbin) * sizeof *a);
    double *c = malloc((size_t)nc * sizeof *c);
    double *cl = malloc((size_t)nc * sizeof *cl);
    double *cu = malloc((size_t)nc * sizeof *cu);
    double *rl = malloc((size_t)nrow * sizeof *rl);
    double *av = malloc((size_t)(nrow * nbin + 2 * nrow) * sizeof *av);
    int64_t *as = malloc((size_t)(nc + 1) * sizeof *as);
    int64_t *ai = malloc((size_t)(nrow * nbin + 2 * nrow) * sizeof *ai);
    TEST_ASSERT_NOT_NULL(a);
    TEST_ASSERT_NOT_NULL(c);
    TEST_ASSERT_NOT_NULL(cl);
    TEST_ASSERT_NOT_NULL(cu);
    TEST_ASSERT_NOT_NULL(rl);
    TEST_ASSERT_NOT_NULL(av);
    TEST_ASSERT_NOT_NULL(as);
    TEST_ASSERT_NOT_NULL(ai);
    for (int64_t i = 0; i < nrow; i++) {
        double sum = 0.0;
        for (int64_t j = 0; j < nbin; j++) {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            a[i * nbin + j] = (double)(s % 100u);
            sum += a[i * nbin + j];
        }
        rl[i] = floor(sum / 2.0);
    }
    int64_t p = 0;
    for (int64_t j = 0; j < nbin; j++) {
        as[j] = p;
        c[j] = 0.0;
        cl[j] = 0.0;
        cu[j] = 1.0;
        for (int64_t i = 0; i < nrow; i++) {
            if (a[i * nbin + j] == 0.0)
                continue;
            ai[p] = i;
            av[p++] = a[i * nbin + j];
        }
    }
    for (int64_t i = 0; i < nrow; i++)
        for (int64_t k = 0; k < 2; k++) {
            const int64_t q = nbin + 2 * i + k;
            as[q] = p;
            c[q] = 1.0;
            cl[q] = 0.0;
            cu[q] = INFINITY;
            ai[p] = i;
            av[p++] = k == 0 ? 1.0 : -1.0;
        }
    as[nc] = p;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, nc, nrow, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, rl, p, as,
                     ai, av));
    for (int64_t j = 0; j < nbin; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    free(a); free(c); free(cl); free(cu); free(rl); free(av); free(as); free(ai);
    return m;
}

static jaos_model *knapsack_rows(int64_t nrow, int64_t ncol, uint32_t seed)
{
    uint32_t s = seed * 2654435761u;
    if (s == 0)
        s = 1;
    double *c = malloc((size_t)ncol * sizeof *c);
    double *cl = malloc((size_t)ncol * sizeof *cl);
    double *cu = malloc((size_t)ncol * sizeof *cu);
    double *rl = malloc((size_t)nrow * sizeof *rl);
    double *ru = malloc((size_t)nrow * sizeof *ru);
    double *av = malloc((size_t)(nrow * ncol) * sizeof *av);
    int64_t *as = malloc((size_t)(ncol + 1) * sizeof *as);
    int64_t *ai = malloc((size_t)(nrow * ncol) * sizeof *ai);
    TEST_ASSERT_NOT_NULL(c);
    TEST_ASSERT_NOT_NULL(cl);
    TEST_ASSERT_NOT_NULL(cu);
    TEST_ASSERT_NOT_NULL(rl);
    TEST_ASSERT_NOT_NULL(ru);
    TEST_ASSERT_NOT_NULL(av);
    TEST_ASSERT_NOT_NULL(as);
    TEST_ASSERT_NOT_NULL(ai);
    for (int64_t i = 0; i < nrow; i++) {
        rl[i] = -INFINITY;
        ru[i] = 0.0;
    }
    int64_t p = 0;
    for (int64_t j = 0; j < ncol; j++) {
        as[j] = p;
        cl[j] = 0.0;
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        cu[j] = (double)(1u + s % 6u);
        double w = 0.0;
        for (int64_t i = 0; i < nrow; i++) {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            const double a = (double)(1u + s % 30u);
            ai[p] = i;
            av[p++] = a;
            ru[i] += a * cu[j];
            w += a;
        }
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        c[j] = -(w + (double)(s % 20u));
    }
    as[ncol] = p;
    for (int64_t i = 0; i < nrow; i++)
        ru[i] = floor(ru[i] / 3.0);
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, ncol, nrow, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, p,
                     as, ai, av));
    for (int64_t j = 0; j < ncol; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    free(c); free(cl); free(cu); free(rl); free(ru); free(av); free(as); free(ai);
    return m;
}

static void found_by(jaos_model *m, const char *what, double optimum)
{
    g_found[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_found, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, optimum, rep.incumbent);
    TEST_ASSERT_NOT_NULL(strstr(g_found, what));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, nullptr, nullptr));
}

static void test_zi_rounding_moves_columns_within_their_rows_slack(void)
{
    jaos_model *m = knapsack_rows(2, 15, 3);
    found_by(m, "node 2: incumbent -767 by ZI rounding", -767.0);
    jaos_model_free(m);

    m = knapsack_rows(2, 15, 3);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    g_found[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_found, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -767.0, rep.incumbent);
    TEST_ASSERT_NULL(strstr(g_found, "ZI rounding"));
    jaos_model_free(m);
}

static char g_zi[256];
static void capture_zi(void *user, jaos_log_level level, const char *line)
{
    (void)level; (void)user;
    if (strstr(line, "ZI rounding") != nullptr)
        snprintf(g_zi, sizeof g_zi, "%s", line);
}

static void test_zi_rounding_stops_after_500_runs_without_an_incumbent(void)
{
    for (int on = 1; on >= 0; on--) {
        jaos_model *m = knapsack_rows(4, 25, 1);
        g_zi[0] = '\0';
        m->cfg.no_aim = true;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dual_proofs(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zi_round(m, on));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_zi, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        jaos_mip_report rep = {0};
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, -2011.0, rep.incumbent);
        if (on) {
            TEST_ASSERT_TRUE(rep.nodes > 547);
            TEST_ASSERT_EQUAL_STRING(
                "branch and bound: ZI rounding ran 547 times for 1 incumbents "
                "in 38439 work units", g_zi);
        } else {
            TEST_ASSERT_EQUAL_STRING("", g_zi);
        }
        jaos_model_free(m);
    }
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_zi_round(nullptr, 1));
}

static void test_crossover_fixes_what_the_pool_agrees_on(void)
{
    jaos_model *m = market_split(2, 18, 7);
    found_by(m, "by crossover over the pool", 0.0);
    jaos_model_free(m);
}

static long long g_widened, g_narrowed;
static void capture_size(void *user, jaos_log_level level, const char *line)
{
    (void)level; (void)user;
    const char *at = strstr(line, "disagree on were widened ");
    long long w = 0, n = 0;
    if (at != nullptr &&
        sscanf(at, "disagree on were widened %lld times and narrowed %lld",
               &w, &n) == 2) {
        g_widened += w;
        g_narrowed += n;
    }
}

static void test_a_sub_mip_that_ran_out_of_search_widens_the_next(void)
{
    const int seeds[] = {5, 6, 8, 10, 12};
    for (size_t k = 0; k < sizeof seeds / sizeof *seeds; k++) {
        jaos_model *m = market_split(2, 20, seeds[k]);
        g_widened = g_narrowed = 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dual_proofs(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_callback(m, capture_size, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = -1.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, 0.0, obj);
        TEST_ASSERT_TRUE(g_widened > 0);
        TEST_ASSERT_TRUE(g_narrowed > 0);
        jaos_model_free(m);
    }
}

static void row_of(jaos_model *m, double lo, double hi, int64_t n,
                   const int64_t *idx, const double *val)
{
    const int64_t start[2] = {0, n};
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_add_rows(m, 1, &lo, &hi, n, start, idx, val));
}

static jaos_model *hung_on_three(int groups, int items, uint32_t seed)
{
    jaos_model *m = fresh();
    const int nb = groups * items, nc = 3 + groups + 2 * nb;
    for (int j = 0; j < nc; j++) {
        const bool binary = j >= 3 + groups + nb;
        const bool wanted = binary && (j - 3 - groups - nb) % items == 0;
        const double cost = wanted ? -1.0 : 0.0, lo = 0.0, hi = 1.0;
        const int64_t none[2] = {0, 0};
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cols(m, 1, &cost, &lo, &hi, 0,
                                                     none, nullptr, nullptr));
        if (binary)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    }
    const int64_t three[] = {0, 1, 2};
    const double ones[] = {1.0, 1.0, 1.0};
    row_of(m, 1.0, 1.0, 3, three, ones);
    for (int g = 0; g < groups; g++) {
        int64_t set[64];
        double one[64];
        for (int i = 0; i < items; i++) {
            const int64_t y = 3 + groups + g * items + i, b = y + nb, z = 3 + g;
            double a[4] = {0.0, 0.0, 0.0, -1.0};
            for (int k = 0; k < 3; k++) {
                seed = seed * 1103515245u + 12345u;
                a[k] = 0.05 + (double)(seed >> 16 & 0x7fff) / 32768.0 * 0.9;
            }
            const int64_t own[] = {0, 1, 2, y}, tie[] = {b, z, y};
            const double under[] = {-1e-3, 1.0, -1.0}, over[] = {1.0, -1.0, 1.0};
            row_of(m, 0.0, 0.0, 4, own, a);
            row_of(m, -INFINITY, -1e-3, 3, tie, under);
            row_of(m, -INFINITY, 1.0, 3, tie, over);
            const int64_t least[] = {z, y};
            const double below[] = {1.0, -1.0};
            row_of(m, -INFINITY, 0.0, 2, least, below);
            set[i] = b;
            one[i] = 1.0;
        }
        row_of(m, 1.0, INFINITY, items, set, one);
    }
    return m;
}

static void test_the_columns_most_rows_hang_on_are_held(void)
{
    jaos_model *m = hung_on_three(20, 15, 3);
    found_by(m, "by a sub-MIP that holds the columns most rows hang on", -4.0);
    jaos_model_free(m);

    m = hung_on_three(20, 15, 3);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double optimum = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &optimum));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -4.0, optimum);
    jaos_model_free(m);
}

static void test_mutation_fixes_a_seeded_share_of_the_incumbent(void)
{
    jaos_model *m = market_split(2, 20, 59);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dual_proofs(m, 0));
    found_by(m, "by mutation of the incumbent", 0.0);
    jaos_model_free(m);
}

static void test_dins_boxes_each_column_by_its_distance(void)
{
    jaos_model *m = market_split(2, 20, 48);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dual_proofs(m, 0));
    found_by(m, "by a sub-MIP boxed by the incumbent's distances", 0.0);
    jaos_model_free(m);

    m = market_split(2, 20, 48);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    g_found[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_found, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_NULL(strstr(g_found, "boxed by"));
    TEST_ASSERT_NULL(strstr(g_found, "crossover"));
    TEST_ASSERT_NULL(strstr(g_found, "mutation"));
    TEST_ASSERT_NULL(strstr(g_found, "propagates"));
    jaos_model_free(m);
}

static void test_a_dive_propagates_its_roundings(void)
{
    jaos_model *m = market_split(2, 20, 25);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dual_proofs(m, 0));
    found_by(m, "by a dive that propagates its roundings", 0.0);
    jaos_model_free(m);
}

static jaos_model *one_machine(void)
{
    constexpr int64_t N = 8;
    constexpr int64_t P = N * (N - 1) / 2;
    constexpr int64_t C = N + P;
    constexpr int64_t R = 2 * P;
    constexpr double M = 1000.0;
    const double dur[N] = { 4, 3, 7, 2, 5, 6, 3, 4 };
    const double rel[N] = { 0, 1, 3, 5, 6, 2, 8, 4 };
    const double wt[N] = { 3, 1, 4, 2, 5, 1, 2, 3 };
    double c[C], cl[C], cu[C], rl[R], ru[R], av[6 * P];
    int64_t as[C + 1], ai[6 * P], p = 0;
    for (int64_t k = 0; k < N; k++) {
        as[k] = p;
        c[k] = wt[k];
        cl[k] = rel[k] + dur[k];
        cu[k] = INFINITY;
        for (int64_t i = 0, q = 0; i < N; i++)
            for (int64_t j = i + 1; j < N; j++, q++) {
                if (k != i && k != j)
                    continue;
                ai[p] = 2 * q;
                av[p++] = k == j ? 1.0 : -1.0;
                ai[p] = 2 * q + 1;
                av[p++] = k == j ? -1.0 : 1.0;
            }
    }
    for (int64_t i = 0, q = 0; i < N; i++)
        for (int64_t j = i + 1; j < N; j++, q++) {
            as[N + q] = p;
            c[N + q] = 0.0;
            cl[N + q] = 0.0;
            cu[N + q] = 1.0;
            ai[p] = 2 * q;
            av[p++] = -M;
            ai[p] = 2 * q + 1;
            av[p++] = M;
            rl[2 * q] = dur[j] - M;
            rl[2 * q + 1] = dur[i];
            ru[2 * q] = ru[2 * q + 1] = INFINITY;
        }
    as[C] = p;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, C, R, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, p, as, ai,
                     av));
    for (int64_t q = N; q < C; q++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, q, true));
    return m;
}

static void test_moves_over_big_m_disjunctions_order_one_machine(void)
{
    jaos_model *m = one_machine();
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 329.0, rep.incumbent);
    TEST_ASSERT_EQUAL_INT64(1, rep.first_incumbent_node);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "node 1: incumbent 329 by moves over "
                                       "the disjunctions of the big-M rows"));
    jaos_model_free(m);

    m = one_machine();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 329.0, rep.incumbent);
    TEST_ASSERT_TRUE(rep.first_incumbent_node > 1);
    jaos_model_free(m);
}

enum { TI_JOBS = 7, TI_T = 20, TI_X = 49 };
static const int64_t ti_dur[TI_JOBS] = { 2, 4, 1, 3, 6, 5, 2 };
static const double ti_use[TI_JOBS] = { 2, 2, 2, 2, 1, 3, 2 };
static const int64_t ti_first[TI_JOBS] = { 1, 2, 5, 9, 10, 5, 2 };
static const int64_t ti_last[TI_JOBS] = { 11, 8, 6, 16, 11, 12, 12 };

static jaos_model *time_indexed_jobs(void)
{
    constexpr int64_t J = TI_JOBS;
    constexpr int64_t T = TI_T;
    constexpr int64_t C = TI_X + T + 1 + J + 1;
    constexpr int64_t R = T + 1 + 3 * J;
    double c[C], cl[C], cu[C], rl[R], ru[R], av[4 * C];
    int64_t as[C + 1], ai[4 * C], p = 0, q = 0;
    for (int64_t j = 0; j < J; j++)
        for (int64_t t = ti_first[j]; t <= ti_last[j]; t++, q++) {
            as[q] = p;
            c[q] = 0.0;
            cl[q] = 0.0;
            cu[q] = 1.0;
            ai[p] = t;
            av[p++] = -ti_use[j];
            if (t + ti_dur[j] <= T) {
                ai[p] = t + ti_dur[j];
                av[p++] = ti_use[j];
            }
            ai[p] = T + 1 + j;
            av[p++] = 1.0;
            ai[p] = T + 1 + J + j;
            av[p++] = -(double)t;
        }
    TEST_ASSERT_EQUAL_INT64(TI_X, q);
    for (int64_t t = 0; t <= T; t++, q++) {
        as[q] = p;
        c[q] = 0.0;
        cl[q] = 0.0;
        cu[q] = 4.0;
        ai[p] = t;
        av[p++] = 1.0;
        if (t < T) {
            ai[p] = t + 1;
            av[p++] = -1.0;
        }
    }
    for (int64_t j = 0; j < J; j++, q++) {
        as[q] = p;
        c[q] = 0.0;
        cl[q] = (double)ti_first[j];
        cu[q] = (double)ti_last[j];
        ai[p] = T + 1 + J + j;
        av[p++] = 1.0;
        ai[p] = T + 1 + 2 * J + j;
        av[p++] = -1.0;
    }
    as[q] = p;
    c[q] = 1.0;
    cl[q] = 0.0;
    cu[q] = INFINITY;
    for (int64_t j = 0; j < J; j++) {
        ai[p] = T + 1 + 2 * J + j;
        av[p++] = 1.0;
    }
    as[C] = p;
    for (int64_t i = 0; i <= T; i++)
        rl[i] = ru[i] = 0.0;
    for (int64_t j = 0; j < J; j++) {
        rl[T + 1 + j] = ru[T + 1 + j] = 1.0;
        rl[T + 1 + J + j] = ru[T + 1 + J + j] = 0.0;
        rl[T + 1 + 2 * J + j] = (double)ti_dur[j];
        ru[T + 1 + 2 * J + j] = INFINITY;
    }
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, C, R, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, p, as, ai,
                     av));
    for (int64_t k = 0; k < TI_X; k++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, k, true));
    return m;
}

static void test_search_over_starts_schedules_the_jobs_on_the_profile(void)
{
    jaos_model *m = time_indexed_jobs();
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 16.0, rep.incumbent);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "by a search over the jobs' starts on "
                                       "the chain of profile columns"));
    double x[TI_X + TI_T + 1 + TI_JOBS + 1], load[TI_T + 1] = { 0.0 };
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    int64_t q = 0;
    for (int64_t j = 0; j < TI_JOBS; j++) {
        int64_t starts = 0;
        for (int64_t t = ti_first[j]; t <= ti_last[j]; t++, q++) {
            if (x[q] < 0.5)
                continue;
            starts++;
            TEST_ASSERT_TRUE(t + ti_dur[j] <= 16);
            for (int64_t k = t; k < t + ti_dur[j]; k++)
                load[k] += ti_use[j];
        }
        TEST_ASSERT_EQUAL_INT64(1, starts);
    }
    for (int64_t k = 0; k <= TI_T; k++)
        TEST_ASSERT_TRUE(load[k] <= 4.0 + 1e-9);
    jaos_model_free(m);

    m = time_indexed_jobs();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 16.0, rep.incumbent);
    jaos_model_free(m);
}

static jaos_model *linked_groups(void)
{
    constexpr int64_t N = 12;
    constexpr int64_t K = 3;
    constexpr int64_t C = N * K + K;
    constexpr int64_t R = N + 2 * K;
    const double wt[N] = { 12, 89, 98, 31, 97, 15, 55, 38, 65, 99, 19, 24 };
    double c[C], cl[C], cu[C], rl[R], ru[R], av[3 * C];
    int64_t as[C + 1], ai[3 * C], p = 0;
    for (int64_t i = 0; i < N; i++)
        for (int64_t k = 0; k < K; k++) {
            const int64_t q = i * K + k;
            as[q] = p;
            c[q] = 0.0;
            cl[q] = 0.0;
            cu[q] = 1.0;
            ai[p] = i;
            av[p++] = 1.0;
            ai[p] = N + 2 * k;
            av[p++] = wt[i];
            ai[p] = N + 2 * k + 1;
            av[p++] = wt[i];
        }
    for (int64_t k = 0; k < K; k++) {
        const int64_t q = N * K + k;
        as[q] = p;
        c[q] = 1.0;
        cl[q] = 0.0;
        cu[q] = INFINITY;
        ai[p] = N + 2 * k;
        av[p++] = -1.0;
        ai[p] = N + 2 * k + 1;
        av[p++] = 1.0;
    }
    as[C] = p;
    for (int64_t i = 0; i < N; i++)
        rl[i] = ru[i] = 1.0;
    for (int64_t k = 0; k < K; k++) {
        rl[N + 2 * k] = -INFINITY;
        ru[N + 2 * k] = 214.0;
        rl[N + 2 * k + 1] = 214.0;
        ru[N + 2 * k + 1] = INFINITY;
    }
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, C, R, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, p, as, ai,
                     av));
    for (int64_t q = 0; q < N * K; q++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, q, true));
    return m;
}

static void test_threshold_accepting_with_an_lp_over_linking_columns(void)
{
    jaos_model *m = linked_groups();
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_PROGRESS));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, rep.incumbent);
    const char *last = nullptr;
    for (const char *ln = g_log; *ln != '\0';) {
        const char *end = strchr(ln, '\n');
        if (strncmp(ln, "root: incumbent", 15) == 0 ||
            strncmp(ln, "node 1: incumbent", 17) == 0)
            last = ln;
        if (end == nullptr)
            break;
        ln = end + 1;
    }
    TEST_ASSERT_NOT_NULL(last);
    const char *eol = strchr(last, '\n');
    const char *lp_line = strstr(last, "an LP pricing the columns that link "
                                       "the rows");
    TEST_ASSERT_TRUE(lp_line != nullptr && (eol == nullptr || lp_line < eol));
    double x[39], load[3] = { 0.0, 0.0, 0.0 };
    const double wt[12] = { 12, 89, 98, 31, 97, 15, 55, 38, 65, 99, 19, 24 };
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    for (int64_t i = 0; i < 12; i++)
        for (int64_t k = 0; k < 3; k++)
            load[k] += wt[i] * x[i * 3 + k];
    for (int64_t k = 0; k < 3; k++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, 214.0, load[k]);
    jaos_model_free(m);

    m = linked_groups();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, rep.incumbent);
    TEST_ASSERT_TRUE(rep.nodes > 1);
    jaos_model_free(m);
}

static jaos_model *lights_out(void)
{
    constexpr int64_t N = 3;
    constexpr int64_t R = N * N;
    constexpr int64_t C = 2 * R;
    double c[C], cl[C], cu[C], rl[R], ru[R], av[64];
    int64_t as[C + 1], ai[64], p = 0;
    for (int64_t q = 0; q < C; q++) {
        as[q] = p;
        cl[q] = 0.0;
        if (q < R) {
            c[q] = 1.0;
            cu[q] = 1.0;
            const int64_t r = q / N, s = q % N;
            const int64_t near[5] = {r > 0 ? q - N : -1, s > 0 ? q - 1 : -1, q,
                                     s < N - 1 ? q + 1 : -1,
                                     r < N - 1 ? q + N : -1};
            for (int t = 0; t < 5; t++)
                if (near[t] >= 0) {
                    ai[p] = near[t];
                    av[p++] = 1.0;
                }
        } else {
            c[q] = 0.0;
            cu[q] = 2.0;
            ai[p] = q - R;
            av[p++] = -2.0;
        }
    }
    as[C] = p;
    for (int64_t i = 0; i < R; i++)
        rl[i] = ru[i] = 1.0;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, C, R, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, p, as,
                     ai, av));
    for (int64_t j = 0; j < C; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    return m;
}

static void test_parity_rows_fix_every_press_of_a_lights_out_board(void)
{
    jaos_model *m = lights_out();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[18];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 5.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    const double press[9] = {1, 0, 1, 0, 1, 0, 1, 0, 1};
    for (int j = 0; j < 9; j++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, press[j], x[j]);
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "parity: 9 rows hold their binaries' "
                                       "sum mod 2, rank 9, 9 binaries fixed"));
    jaos_model_free(m);

    m = lights_out();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 5.0, obj);
    TEST_ASSERT_NULL(strstr(g_log, "parity:"));
    jaos_model_free(m);
}

static void test_parity_rows_that_contradict_end_infeasible(void)
{
    const double c[4] = {1, 1, 0, 0}, cl[4] = {0, 0, 0, 0}, cu[4] = {1, 1, 1, 1};
    const double rl[2] = {1.0, 0.0}, ru[2] = {1.0, 0.0};
    const int64_t as[5] = {0, 2, 4, 5, 6}, ai[6] = {0, 1, 0, 1, 0, 1};
    const double av[6] = {1.0, 1.0, 1.0, 1.0, -2.0, -2.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 4, 2, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, 6, as,
                     ai, av));
    for (int64_t j = 0; j < 4; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    TEST_ASSERT_NOT_NULL(strstr(g_log, "parity: the equality rows' sums mod 2 "
                                       "contradict each other"));
    jaos_model_free(m);

    m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 4, 2, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, 6, as,
                     ai, av));
    for (int64_t j = 0; j < 4; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    jaos_model_free(m);
}

static jaos_model *pass_through_path(void)
{
    const double c[6] = {0.1, 0.1, 0.1, 1.0, 1.0, 1.0};
    const double cl[6] = {0, 0, 0, 0, 0, 0}, cu[6] = {10, 10, 10, 1, 1, 1};
    const double rl[6] = {0.0, 0.0, 5.0, -INFINITY, -INFINITY, -INFINITY};
    const double ru[6] = {0.0, 0.0, 5.0, 0.0, 0.0, 0.0};
    const int64_t as[7] = {0, 2, 5, 8, 9, 10, 11};
    const int64_t ai[11] = {0, 3, 0, 1, 4, 1, 2, 5, 3, 4, 5};
    const double av[11] = {1, 1, -1, 1, 1, -1, 1, 1, -10, -10, -10};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 6, 6, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, 11, as,
                     ai, av));
    for (int64_t j = 3; j < 6; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    return m;
}

static void test_the_mip_presolve_substitutes_flow_through_a_node(void)
{
    const double want[6] = {5, 5, 5, 1, 1, 1};
    for (int on = 1; on >= 0; on--) {
        jaos_model *m = pass_through_path();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, on));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[6], row[6];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 4.5, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, row, nullptr, nullptr));
        for (int j = 0; j < 6; j++)
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, want[j], x[j]);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, row[0]);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 5.0, row[2]);
        double inc[6], iobj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_incumbent(m, inc, &iobj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 4.5, iobj);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 5.0, inc[1]);
        if (on)
            TEST_ASSERT_NOT_NULL(strstr(g_log, "substituted out by an equality row"));
        else
            TEST_ASSERT_NULL(strstr(g_log, "MIP presolve"));
        jaos_model_free(m);
    }
}

static jaos_model *packing(int64_t nc, int64_t nr, const uint32_t *row,
                           const bool *equal, const double *cost)
{
    double cl[16], cu[16], rl[64], ru[64], av[1024];
    int64_t as[17], ai[1024], nz = 0;
    for (int64_t i = 0; i < nr; i++) {
        rl[i] = equal[i] ? 1.0 : -INFINITY;
        ru[i] = 1.0;
    }
    for (int64_t j = 0; j < nc; j++) {
        cl[j] = 0.0;
        cu[j] = 1.0;
        as[j] = nz;
        for (int64_t i = 0; i < nr; i++)
            if (row[i] >> j & 1) {
                ai[nz] = i;
                av[nz++] = 1.0;
            }
    }
    as[nc] = nz;
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, nc, nr, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     nz, as, ai, av));
    for (int64_t j = 0; j < nc; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    g_log[0] = '\0';
    return m;
}

static void test_the_mip_presolve_merges_rows_that_exclude_each_other(void)
{
    uint64_t seed = 20261223;
    int64_t joined = 0;
    for (int trial = 0; trial < 300; trial++) {
        const int64_t nc = 6 + (int64_t)(miqp_next(&seed) % 9);
        const int64_t nr = 6 + (int64_t)(miqp_next(&seed) % 40);
        uint32_t row[64];
        bool equal[64];
        double cost[16];
        for (int64_t j = 0; j < nc; j++)
            cost[j] = (double)(1 + miqp_next(&seed) % 9);
        for (int64_t i = 0; i < nr; i++) {
            const int64_t a = (int64_t)(miqp_next(&seed) % (uint64_t)nc);
            const int64_t b = (int64_t)(miqp_next(&seed) % (uint64_t)nc);
            row[i] = 1u << a | 1u << b | 1u << (a + 1) % nc;
            equal[i] = miqp_next(&seed) % 40 == 0;
        }
        double best = -1.0;
        for (uint32_t x = 0; x < 1u << nc; x++) {
            bool ok = true;
            double v = 0.0;
            for (int64_t i = 0; i < nr && ok; i++) {
                const uint32_t on = x & row[i];
                ok = (on & (on - 1)) == 0 && (!equal[i] || on != 0);
            }
            for (int64_t j = 0; j < nc && ok; j++)
                v += x >> j & 1 ? cost[j] : 0.0;
            if (ok && v > best)
                best = v;
        }
        jaos_model *m = packing(nc, nr, row, equal, cost);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        joined += strstr(g_log, "joined a row that lets one of") != nullptr;
        TEST_ASSERT_EQUAL_INT(best < 0.0 ? JAOS_SOLVE_INFEASIBLE
                                         : JAOS_SOLVE_OPTIMAL,
                              jaos_status_of(m));
        if (best >= 0.0) {
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, best, obj);
        }
        jaos_model_free(m);
    }
    TEST_ASSERT_GREATER_THAN_INT64(50, joined);
}

static void test_a_wider_row_that_drops_none_is_given_back(void)
{
    const uint32_t row[] = {0x03, 0x0d, 0x16, 0x07};
    const bool equal[4] = {0};
    const double cost[] = {2.0, 2.0, 2.0, 1.0, 1.0};
    for (int rows = 3; rows <= 4; rows++) {
        jaos_model *m = packing(5, rows, row, equal, cost);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_NULL(strstr(g_log, "joined a row that lets one of"));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.0, obj);
        jaos_model_free(m);
    }
    const uint32_t pairs[] = {0x03, 0x05, 0x06, 0x19};
    jaos_model *m = packing(5, 4, pairs, equal, cost);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_NOT_NULL(strstr(g_log, "joined a row that lets one of"));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.0, obj);
    jaos_model_free(m);
}

static jaos_model *whole_model(int64_t nc, int64_t nr, const double *cost,
                               const double *hi, const double *dense,
                               const double *rl, const double *ru)
{
    double cl[12] = {0}, av[256];
    int64_t as[13], ai[256], nz = 0;
    for (int64_t j = 0; j < nc; j++) {
        as[j] = nz;
        for (int64_t i = 0; i < nr; i++)
            if (dense[i * nc + j] != 0.0) {
                ai[nz] = i;
                av[nz++] = dense[i * nc + j];
            }
    }
    as[nc] = nz;
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, nc, nr, JAOS_MINIMIZE, 0.0, cost, cl, hi, rl, ru,
                     nz, as, ai, av));
    for (int64_t j = 0; j < nc; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    g_log[0] = '\0';
    return m;
}

static void test_the_mip_presolve_joins_lowers_and_replaces(void)
{
    uint64_t seed = 20261224;
    int64_t joined = 0, replaced = 0, lowered = 0, followed = 0;
    for (int trial = 0; trial < 600; trial++) {
        const int64_t nc = 5 + (int64_t)(miqp_next(&seed) % 5);
        double cost[12], hi[12], dense[256] = {0}, rl[16], ru[16];
        int64_t nr = 0;
        for (int64_t j = 0; j < nc; j++) {
            cost[j] = (double)(miqp_next(&seed) % 19) - 6.0;
            hi[j] = miqp_next(&seed) % 4 == 0 ? 2.0 : 1.0;
        }
        const int64_t blocks = 2 + (int64_t)(miqp_next(&seed) % 3);
        for (int64_t q = 0; q < blocks; q++) {
            double *const a = &dense[nr * nc];
            const int64_t kind = (int64_t)(miqp_next(&seed) % 3);
            double span = 0.0;
            for (int64_t j = 0; j < nc; j++) {
                if (miqp_next(&seed) % 2 == 0)
                    continue;
                a[j] = kind == 2 ? (double)(1 + miqp_next(&seed) % 9)
                     : miqp_next(&seed) % 2 == 0 ? 1.0
                     : miqp_next(&seed) % 2 == 0 ? -1.0 : -2.0;
                span += a[j] > 0.0 ? a[j] * hi[j] : 0.0;
            }
            if (kind == 2) {
                rl[nr] = -INFINITY;
                ru[nr++] = floor(0.8 * span);
                continue;
            }
            const double side = (double)(miqp_next(&seed) % 2);
            if (kind == 1) {
                rl[nr] = ru[nr] = side;
                nr++;
                continue;
            }
            rl[nr] = -INFINITY;
            ru[nr++] = side;
            for (int64_t j = 0; j < nc; j++)
                dense[nr * nc + j] = 0.0 - a[j];
            rl[nr] = -INFINITY;
            ru[nr++] = 0.0 - side;
        }
        double best = INFINITY, x[12] = {0};
        for (;;) {
            bool ok = true;
            for (int64_t i = 0; i < nr && ok; i++) {
                double v = 0.0;
                for (int64_t j = 0; j < nc; j++)
                    v += dense[i * nc + j] * x[j];
                ok = v >= rl[i] && v <= ru[i];
            }
            double v = 0.0;
            for (int64_t j = 0; j < nc; j++)
                v += cost[j] * x[j];
            if (ok && v < best)
                best = v;
            int64_t j = 0;
            while (j < nc && x[j] == hi[j])
                x[j++] = 0.0;
            if (j == nc)
                break;
            x[j] += 1.0;
        }
        jaos_model *m = whole_model(nc, nr, cost, hi, dense, rl, ru);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        joined += strstr(g_log, "became one equality") != nullptr;
        replaced += strstr(g_log, "as the rest of an equality") != nullptr;
        lowered += strstr(g_log, "coefficients lowered") != nullptr;
        followed += strstr(g_log, "columns follow a binary") != nullptr;
        TEST_ASSERT_EQUAL_INT(isfinite(best) ? JAOS_SOLVE_OPTIMAL
                                             : JAOS_SOLVE_INFEASIBLE,
                              jaos_status_of(m));
        if (isfinite(best)) {
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, best, obj);
        }
        jaos_model_free(m);
    }
    TEST_ASSERT_GREATER_THAN_INT64(50, joined);
    TEST_ASSERT_GREATER_THAN_INT64(50, replaced);
    TEST_ASSERT_GREATER_THAN_INT64(50, lowered);
    TEST_ASSERT_GREATER_THAN_INT64(50, followed);
}

static void test_a_mirrored_column_gives_the_same_tree(void)
{
    const double rl[2] = { -INFINITY, -INFINITY }, ru[2] = { 17.0, 11.0 };
    const int64_t as[5] = { 0, 2, 4, 6, 8 };
    const int64_t ai[8] = { 0, 1, 0, 1, 0, 1, 0, 1 };
    double obj[2] = { 0.0, 0.0 }, x[2][4];
    int64_t nodes[2] = { 0, 0 };
    for (int pass = 0; pass < 2; pass++) {
        const double z = pass == 0 ? 1.0 : -1.0;
        const double cost[4] = { 7.0 * z, 5.0 * z, 9.0 * z, 4.0 * z };
        const double cl[4] = { pass == 0 ? 0.0 : -4.0, pass == 0 ? 0.0 : -5.0,
                               pass == 0 ? 0.0 : -3.0, pass == 0 ? 0.0 : -6.0 };
        const double cu[4] = { pass == 0 ? 4.0 : 0.0, pass == 0 ? 5.0 : 0.0,
                               pass == 0 ? 3.0 : 0.0, pass == 0 ? 6.0 : 0.0 };
        const double av[8] = { 3.0 * z, 2.0 * z, 2.0 * z, 3.0 * z,
                               5.0 * z, 1.0 * z, 1.0 * z, 4.0 * z };
        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 4, 2, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                         8, as, ai, av));
        for (int64_t j = 0; j < 4; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj[pass]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, x[pass], nullptr, nullptr, nullptr));
        jaos_mip_report rep = {0};
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[pass] = rep.nodes;
        if (pass == 0)
            TEST_ASSERT_NULL(strstr(g_log, "are mirrored"));
        else
            TEST_ASSERT_NOT_NULL_MESSAGE(
                strstr(g_log, "MIP presolve: 4 columns"),
                "a column in [-u, 0] is mirrored before the search");
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(obj[0] == obj[1]);
    TEST_ASSERT_EQUAL_INT64_MESSAGE(nodes[0], nodes[1],
        "the tree of the mirrored model is the tree of the model");
    for (int j = 0; j < 4; j++)
        TEST_ASSERT_TRUE(x[1][j] == 0.0 - x[0][j]);
}

static void test_a_mirrored_column_gives_the_same_miqp_tree(void)
{
    const double rl[2] = { -INFINITY, -INFINITY }, ru[2] = { 17.0, 11.0 };
    const int64_t as[5] = { 0, 2, 4, 6, 8 };
    const int64_t ai[8] = { 0, 1, 0, 1, 0, 1, 0, 1 };
    const int64_t qr[7] = { 0, 1, 2, 3, 1, 3, 2 };
    const int64_t qc[7] = { 0, 1, 2, 3, 0, 2, 0 };
    double obj[2] = { 0.0, 0.0 }, x[2][4];
    int64_t nodes[2] = { 0, 0 };
    for (int pass = 0; pass < 2; pass++) {
        const double z = pass == 0 ? 1.0 : -1.0;
        const double cost[4] = { -7.0 * z, -5.0, -9.0 * z, -4.0 };
        const double cl[4] = { pass == 0 ? 0.0 : -4.0, 0.0,
                               pass == 0 ? 0.0 : -3.0, 0.0 };
        const double cu[4] = { pass == 0 ? 4.0 : 0.0, 5.0,
                               pass == 0 ? 3.0 : 0.0, 6.0 };
        const double av[8] = { 3.0 * z, 2.0 * z, 2.0, 3.0,
                               5.0 * z, 1.0 * z, 1.0, 4.0 };
        const double qv[7] = { 2.0, 1.0, 2.0, 1.0, 0.5 * z, 0.5 * z, 0.3 };
        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 4, 2, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                         8, as, ai, av));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_quadratic(m, 7, qr, qc, qv));
        for (int64_t j = 0; j < 3; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj[pass]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, x[pass], nullptr, nullptr, nullptr));
        jaos_mip_report rep = {0};
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[pass] = rep.nodes;
        if (pass == 0)
            TEST_ASSERT_NULL(strstr(g_log, "are mirrored"));
        else
            TEST_ASSERT_NOT_NULL_MESSAGE(
                strstr(g_log, "MIP presolve: 2 columns"),
                "a column in [-u, 0] of a MIQP is mirrored before the search");
        jaos_model_free(m);
    }
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, obj[0], obj[1]);
    TEST_ASSERT_EQUAL_INT64_MESSAGE(nodes[0], nodes[1],
        "the tree of the mirrored MIQP is the tree of the MIQP");
    for (int j = 0; j < 4; j++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-12, j == 0 || j == 2 ? 0.0 - x[0][j]
                                                          : x[0][j],
                                  x[1][j]);
}

static jaos_model *alike_centres(uint64_t *seed, int64_t *groups, bool *start)
{
    const int64_t kinds = 1 + (int64_t)(miqp_next(seed) % 3);
    const int64_t each = 2 + (int64_t)(miqp_next(seed) % 3);
    const int64_t items = 2 + (int64_t)(miqp_next(seed) % 3);
    const int64_t shape = (int64_t)(miqp_next(seed) % 3);
    const int64_t top = (int64_t)(miqp_next(seed) % 4);
    const double z = miqp_next(seed) % 2 == 0 ? 1.0 : -1.0;
    const int64_t units = kinds * each, nc = units * (items + 1);
    const int64_t nr = units + items + each;
    double c[256], cl[256], cu[256], av[1024], rl[64], ru[64];
    int64_t as[257], ai[1024], p = 0;
    double size[3], pay[3][8], need[8];
    for (int64_t i = 0; i < items; i++)
        need[i] = 1.0 + (double)(miqp_next(seed) % 3);
    for (int64_t k = 0; k < kinds; k++) {
        size[k] = 2.0 + (double)(miqp_next(seed) % 5);
        for (int64_t i = 0; i < items; i++)
            pay[k][i] = 1.0 + (double)(miqp_next(seed) % 9);
    }
    for (int64_t k = 0; k < units; k++) {
        rl[k] = shape == 2 || z < 0.0 ? 0.0 : -INFINITY;
        ru[k] = shape == 2 || z > 0.0 ? 0.0 : INFINITY;
    }
    for (int64_t i = 0; i < items; i++) {
        rl[units + i] = need[i];
        ru[units + i] = shape == 1 ? INFINITY : need[i];
    }
    for (int64_t e = 0; e < each; e++) {
        rl[units + items + e] = 0.0;
        ru[units + items + e] = (double)(1 + miqp_next(seed) % (uint64_t)kinds);
    }
    for (int64_t k = 0; k < units; k++)
        for (int64_t i = 0; i < items; i++) {
            const int64_t j = k * items + i;
            as[j] = p;
            c[j] = pay[k / each][i];
            cl[j] = 0.0;
            cu[j] = top == 0 ? INFINITY : top == 1 ? need[i]
                  : top == 2 ? 7.0 : 0.75 * need[i];
            ai[p] = k;
            av[p++] = z;
            ai[p] = units + i;
            av[p++] = 1.0;
        }
    for (int64_t k = 0; k < units; k++) {
        const int64_t j = units * items + k;
        as[j] = p;
        c[j] = 3.0 + (double)(miqp_next(seed) % 6);
        cl[j] = 0.0;
        cu[j] = 1.0 + (double)(miqp_next(seed) % 2);
        ai[p] = k;
        av[p++] = -z * size[k / each];
        ai[p] = units + items + k % each;
        av[p++] = 1.0;
    }
    as[nc] = p;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, nc, nr, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, p, as,
                     ai, av));
    for (int64_t k = 0; k < units; k++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_col_integer(m, units * items + k, true));
    *groups = kinds;
    *start = miqp_next(seed) % 2 == 0;
    return m;
}

static void test_the_mip_presolve_merges_rows_that_are_alike(void)
{
    uint64_t seed = 20261225;
    int64_t merged = 0, taken = 0;
    for (int trial = 0; trial < 400; trial++) {
        int64_t groups = 0;
        bool start = false;
        double x[256], obj[2] = { 0.0, 0.0 };
        jaos_solve_status got[2];
        uint64_t again = seed;
        for (int pass = 0; pass < 2; pass++) {
            seed = again;
            jaos_model *m = alike_centres(&seed, &groups, &start);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, pass));
            if (pass == 1 && start && got[0] == JAOS_SOLVE_OPTIMAL)
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, x));
            g_log[0] = '\0';
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jaos_set_log_callback(m, capture_log, nullptr));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jaos_set_log_level(m, JAOS_LOG_SUMMARY));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            got[pass] = jaos_status_of(m);
            if (got[pass] == JAOS_SOLVE_OPTIMAL) {
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj[pass]));
                TEST_ASSERT_EQUAL_INT(JAOS_OK,
                    jaos_solution(m, x, nullptr, nullptr, nullptr));
                jaos_check_report chk = {0};
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, nullptr, 1e-6, &chk));
                TEST_ASSERT_TRUE(chk.max_row_violation <= 1e-6);
                TEST_ASSERT_TRUE(chk.max_col_violation <= 1e-6);
            }
            if (pass == 1) {
                const bool hit = strstr(g_log, "which integer column opens") !=
                                 nullptr;
                merged += hit;
                jaos_mip_report rep = {0};
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
                if (hit && start && got[0] == JAOS_SOLVE_OPTIMAL) {
                    TEST_ASSERT_TRUE(rep.start_accepted);
                    taken++;
                }
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_EQUAL_INT(got[0], got[1]);
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, obj[0], obj[1]);
    }
    TEST_ASSERT_GREATER_THAN_INT64(100, merged);
    TEST_ASSERT_GREATER_THAN_INT64(30, taken);
}

static void test_a_mip_start_crosses_the_mip_presolve(void)
{
    jaos_model *m = pass_through_path();
    const double start[6] = {5, 5, 5, 1, 1, 1};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, start));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.start_accepted);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "substituted out by an equality row"));
    jaos_model_free(m);
}

static jaos_model *parallel_arcs(int64_t arcs)
{
    jaos_model *m = fresh();
    double c[200], cl[200], cu[200], av[300];
    double rl[101], ru[101];
    int64_t as[201], ai[300], p = 0;
    for (int64_t a = 0; a < arcs; a++) {
        c[a] = 0.0;
        cl[a] = 0.0;
        cu[a] = 2.0;
        c[arcs + a] = 1.0;
        cl[arcs + a] = 0.0;
        cu[arcs + a] = 1.0;
    }
    for (int64_t a = 0; a < arcs; a++) {
        as[a] = p;
        ai[p] = 0;
        av[p++] = 1.0;
        ai[p] = 1 + a;
        av[p++] = 1.0;
    }
    for (int64_t a = 0; a < arcs; a++) {
        as[arcs + a] = p;
        ai[p] = 1 + a;
        av[p++] = -2.0;
    }
    as[2 * arcs] = p;
    rl[0] = ru[0] = 7.0;
    for (int64_t a = 0; a < arcs; a++) {
        rl[1 + a] = -INFINITY;
        ru[1 + a] = 0.0;
    }
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2 * arcs, 1 + arcs, JAOS_MINIMIZE, 0.0, c, cl, cu, rl,
                     ru, p, as, ai, av));
    for (int64_t a = 0; a < arcs; a++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_col_integer(m, arcs + a, true));
    return m;
}

static void test_network_cut_rounds_start_at_fifty_linked_columns(void)
{
    for (int64_t arcs = 49; arcs <= 50; arcs++) {
        jaos_model *m = parallel_arcs(arcs);
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 4.0, obj);
        const bool said = strstr(g_log, "variable bound substitution") !=
                          nullptr;
        TEST_ASSERT_EQUAL(arcs == 50, said);
        jaos_model_free(m);
    }
}

typedef struct {
    int calls;
    jaos_incumbent last;
    double x[2];
    jaos_callback_action answer;
} seen_t;

static jaos_callback_action see_incumbent(const jaos_incumbent *inc, void *user)
{
    seen_t *s = user;
    s->calls++;
    s->last = *inc;
    s->x[0] = inc->col_value[0];
    s->x[1] = inc->col_value[1];
    return s->answer;
}


typedef struct {
    int calls, integral_calls, rejected;
    int64_t steer_to, solver_choice;
    int depth1_calls, depth1_integral;
    jaos_callback_action answer;
    jaos_status add_status;
    bool bad_row;
} node_seen;

static jaos_callback_action lazy_pair(jaos_node *ev, void *user)
{
    node_seen *s = user;
    s->calls++;
    if (ev->integral) {
        s->integral_calls++;
        if (ev->col_value[0] + ev->col_value[1] > 1.5) {
            const int64_t idx[2] = {0, 1};
            const double val[2] = {1.0, 1.0};
            s->add_status = jaos_node_add_row(ev, 2, idx, val, -INFINITY, 1.0);
            s->rejected++;
        }
    }
    return s->answer;
}

typedef struct {
    double z;
    int calls, incumbents;
    bool outside;
} mirror_seen;

static jaos_callback_action lazy_pair_mirrored(jaos_node *ev, void *user)
{
    mirror_seen *s = user;
    s->calls++;
    for (int64_t j = 0; j < 2; j++)
        if (s->z * ev->col_value[j] < -1e-9)
            s->outside = true;
    if (ev->integral &&
        s->z * (ev->col_value[0] + ev->col_value[1]) > 1.5) {
        const int64_t idx[2] = {0, 1};
        const double val[2] = {s->z, s->z};
        if (jaos_node_add_row(ev, 2, idx, val, -INFINITY, 1.0) != JAOS_OK)
            s->outside = true;
    }
    return JAOS_CALLBACK_CONTINUE;
}

static jaos_callback_action incumbent_mirrored(const jaos_incumbent *inc,
                                               void *user)
{
    mirror_seen *s = user;
    s->incumbents++;
    for (int64_t j = 0; j < 2; j++)
        if (s->z * inc->col_value[j] < -1e-9)
            s->outside = true;
    return JAOS_CALLBACK_CONTINUE;
}

static void test_the_callbacks_see_a_mirrored_column_in_its_own_sign(void)
{
    const double rl[1] = {-INFINITY}, ru[1] = {2.0};
    const int64_t as[4] = {0, 1, 2, 3}, ai[3] = {0, 0, 0};
    double obj[2], x[2][3];
    int64_t nodes[2];
    mirror_seen seen[2] = {{.z = 1.0}, {.z = -1.0}};
    for (int pass = 0; pass < 2; pass++) {
        const double z = seen[pass].z;
        const double c[3] = {-2.0 * z, -2.0 * z, -1.0};
        const double cl[3] = {z > 0 ? 0.0 : -1.0, z > 0 ? 0.0 : -1.0, 0.0};
        const double cu[3] = {z > 0 ? 1.0 : 0.0, z > 0 ? 1.0 : 0.0, 1.0};
        const double av[3] = {z, z, 1.0};
        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 3, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         3, as, ai, av));
        for (int64_t j = 0; j < 3; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_node_callback(m, lazy_pair_mirrored, &seen[pass]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_incumbent_callback(m, incumbent_mirrored, &seen[pass]));
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj[pass]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, x[pass], nullptr, nullptr, nullptr));
        jaos_mip_report rep = {0};
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[pass] = rep.nodes;
        if (pass == 1)
            TEST_ASSERT_NOT_NULL_MESSAGE(strstr(g_log, "MIP presolve: 2 columns"),
                "the presolve runs under the callbacks");
        TEST_ASSERT_FALSE_MESSAGE(seen[pass].outside,
            "a callback sees every column in the model's own sign");
        jaos_model_free(m);
    }
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -3.0, obj[0]);
    TEST_ASSERT_TRUE(obj[0] == obj[1]);
    TEST_ASSERT_EQUAL_INT64(nodes[0], nodes[1]);
    TEST_ASSERT_EQUAL_INT(seen[0].calls, seen[1].calls);
    TEST_ASSERT_EQUAL_INT(seen[0].incumbents, seen[1].incumbents);
    TEST_ASSERT_TRUE(seen[0].incumbents >= 1);
    for (int j = 0; j < 3; j++)
        TEST_ASSERT_TRUE(x[1][j] == (j < 2 ? 0.0 - x[0][j] : x[0][j]));
    TEST_ASSERT_TRUE(x[1][0] + x[1][1] >= -1.0 - 1e-9);
}

static void test_a_lazy_row_from_the_node_callback_rejects_the_point(void)
{
    const double c[3] = {-2.0, -2.0, -1.0};
    const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {1.0, 1.0, 1.0};
    const double rl[1] = {-INFINITY}, ru[1] = {2.0};
    const int64_t as[4] = {0, 1, 2, 3}, ai[3] = {0, 0, 0};
    const double av[3] = {1.0, 1.0, 1.0};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 3, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     3, as, ai, av));
    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    node_seen seen = { .answer = JAOS_CALLBACK_CONTINUE, .add_status = JAOS_OK };
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_node_callback(nullptr, lazy_pair, &seen));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_node_callback(m, lazy_pair, &seen));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -3.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_TRUE(x[0] + x[1] <= 1.0 + 1e-9);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[2]);
    TEST_ASSERT_TRUE(seen.calls >= 1);
    TEST_ASSERT_TRUE(seen.integral_calls >= 1);
    TEST_ASSERT_TRUE(seen.rejected >= 1);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, seen.add_status);

    seen.answer = JAOS_CALLBACK_STOP;
    seen.calls = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INTERRUPTED, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(1, seen.calls);

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_node_callback(m, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -4.0, obj);
    jaos_model_free(m);
}

typedef struct {
    int calls;
    double give[6];
    double last[6];
    jaos_status add_status;
    bool bad_input_taken;
} hand_seen;

static jaos_callback_action hand_incumbent(const jaos_incumbent *inc,
                                           void *user)
{
    hand_seen *s = user;
    memcpy(s->last, inc->col_value, sizeof s->last);
    return JAOS_CALLBACK_CONTINUE;
}

static jaos_callback_action hand_point(jaos_node *ev, void *user)
{
    hand_seen *s = user;
    s->calls++;
    if (s->calls == 1) {
        const double nan6[6] = {NAN, 0.0, 0.0, 0.0, 0.0, 0.0};
        if (jaos_node_add_solution(ev, 5, s->give) != JAOS_ERR_INVALID_INPUT ||
            jaos_node_add_solution(nullptr, 6, s->give) !=
                JAOS_ERR_INVALID_INPUT ||
            jaos_node_add_solution(ev, 6, nan6) != JAOS_ERR_INVALID_INPUT)
            s->bad_input_taken = true;
        s->add_status = jaos_node_add_solution(ev, 6, s->give);
    }
    return JAOS_CALLBACK_CONTINUE;
}

static void test_the_node_callback_hands_the_tree_a_solution(void)
{
    const double c[6] = {-10.0, -13.0, -7.0, -8.0, -11.0, -5.001};
    const double cl[6] = {0, 0, 0, 0, 0, 0}, cu[6] = {1, 1, 1, 1, 1, 1};
    const double rl[1] = {-INFINITY}, ru[1] = {12.0};
    const int64_t as[7] = {0, 1, 2, 3, 4, 5, 6}, ai[6] = {0, 0, 0, 0, 0, 0};
    const double av[6] = {4.0, 6.0, 3.0, 4.0, 5.0, 2.0};
    for (int arm = 0; arm < 2; arm++) {
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 6, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         6, as, ai, av));
        for (int64_t j = 0; j < 6; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
        hand_seen seen = { .add_status = JAOS_ERR_INVALID_INPUT };
        const double good[6] = {1.0, 0.0, 1.0, 0.0, 1.0, 0.0};
        const double heavy[6] = {1.0, 1.0, 1.0, 0.0, 0.0, 0.0};
        memcpy(seen.give, arm == 0 ? good : heavy, sizeof seen.give);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_node_callback(m, hand_point, &seen));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_incumbent_callback(m, hand_incumbent, &seen));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
        TEST_ASSERT_TRUE(seen.calls >= 1);
        TEST_ASSERT_FALSE(seen.bad_input_taken);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, seen.add_status);
        jaos_mip_report rep = {0};
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (arm == 0) {
            TEST_ASSERT_TRUE(rep.has_incumbent);
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, -28.0, rep.incumbent);
            for (int64_t j = 0; j < 6; j++)
                TEST_ASSERT_DOUBLE_WITHIN(1e-9, good[j], seen.last[j]);
        } else {
            TEST_ASSERT_TRUE(!rep.has_incumbent || rep.incumbent > -29.5);
        }
        jaos_model_free(m);
    }
}

static jaos_callback_action cover_cut(jaos_node *ev, void *user)
{
    node_seen *s = user;
    s->calls++;
    if (ev->node == 1 && !ev->integral && !s->bad_row) {
        const int64_t idx[3] = {0, 1, 2};
        const double val[3] = {1.0, 1.0, 1.0};
        s->add_status = jaos_node_add_row(ev, 3, idx, val, -INFINITY, 1.0);
    }
    if (s->bad_row) {
        const int64_t idx[1] = {7};
        const double val[1] = {1.0};
        if (jaos_node_add_row(ev, 1, idx, val, 0.0, 1.0) != JAOS_ERR_INVALID_INPUT ||
            jaos_node_add_row(ev, 1, idx, val, 2.0, 1.0) != JAOS_ERR_INVALID_INPUT ||
            jaos_node_add_row(nullptr, 0, nullptr, nullptr, 0.0, 1.0) != JAOS_ERR_INVALID_INPUT)
            return JAOS_CALLBACK_STOP;
    }
    return JAOS_CALLBACK_CONTINUE;
}

static jaos_model *cover_model(void)
{
    const double c[3] = {-3.0, -2.5, -2.0};
    const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {1.0, 1.0, 1.0};
    const double rl[1] = {-INFINITY}, ru[1] = {3.0};
    const int64_t as[4] = {0, 1, 2, 3}, ai[3] = {0, 0, 0};
    const double av[3] = {2.0, 2.0, 2.0};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 3, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     3, as, ai, av));
    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    return m;
}

static void test_a_user_cut_from_the_node_callback_closes_the_root(void)
{
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = cover_model();
        unreduced(m);
        node_seen seen = { .add_status = JAOS_OK };
        if (on)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_node_callback(m, cover_cut, &seen));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, -3.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        if (on) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, seen.add_status);
            TEST_ASSERT_TRUE(seen.calls >= 2);
        }
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[0] > 1);
    TEST_ASSERT_EQUAL_INT64(1, nodes[1]);

    jaos_model *m = cover_model();
    node_seen seen = { .bad_row = true };
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_node_callback(m, cover_cut, &seen));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_model_free(m);
}

static jaos_model *steer_model(void)
{
    const double c[3] = {-3.0, -1.0, -1.0};
    const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {1.0, 1.0, 1.0};
    const double rl[2] = {-INFINITY, -INFINITY}, ru[2] = {3.0, 3.0};
    const int64_t as[4] = {0, 2, 3, 4}, ai[4] = {0, 1, 0, 1};
    const double av[4] = {2.0, 2.0, 2.0, 2.0};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 3, 2, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     4, as, ai, av));
    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    return m;
}

static jaos_callback_action steer_branch(jaos_node *ev, void *user)
{
    node_seen *s = user;
    s->calls++;
    if (ev->depth == 0 && !ev->integral) {
        s->solver_choice = ev->branch_col;
        s->steer_to = ev->branch_col == 1 ? 2 : 1;
        ev->branch_col = s->steer_to;
    }
    if (ev->depth == 1) {
        s->depth1_calls++;
        const double v = ev->col_value[s->steer_to];
        if (fabs(v - floor(v + 0.5)) <= 1e-9)
            s->depth1_integral++;
    }
    return JAOS_CALLBACK_CONTINUE;
}

static void test_the_node_callback_chooses_the_branching_column(void)
{
    jaos_model *m = steer_model();
    node_seen seen = { .steer_to = -1, .solver_choice = -1 };
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_node_callback(m, steer_branch, &seen));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_TRUE(seen.solver_choice == 1 || seen.solver_choice == 2);
    TEST_ASSERT_TRUE(seen.steer_to != seen.solver_choice);
    TEST_ASSERT_TRUE(seen.depth1_calls >= 1);
    TEST_ASSERT_EQUAL_INT(seen.depth1_calls, seen.depth1_integral);
    jaos_model_free(m);
}

static jaos_model *neighbour_model(void)
{
    const double cost[2] = { 1.0, 1.0 }, cl[2] = { 0, 0 };
    const double cu[2] = { INFINITY, INFINITY };
    const double rl[3] = { -INFINITY, -INFINITY, -INFINITY };
    const double ru[3] = { 3.6, 2.2, 1.4 };
    const int64_t as[3] = { 0, 2, 4 }, ai[4] = { 0, 1, 0, 2 };
    const double av[4] = { 1.0, 1.0, 1.0, 1.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 3, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     4, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    return m;
}

typedef struct {
    int64_t calls, last_work, last_iters;
    bool work_never_went_back, iters_never_went_back;
    bool infeasibility_is_a_number;
    int64_t stop_at;
} tree_watch;

static jaos_callback_action watch_tree(const jaos_progress *p, void *user)
{
    tree_watch *w = user;
    if (p->work_units < w->last_work)
        w->work_never_went_back = false;
    if (p->iterations < w->last_iters)
        w->iters_never_went_back = false;
    if (!isfinite(p->primal_infeasibility) || p->primal_infeasibility < 0.0)
        w->infeasibility_is_a_number = false;
    w->last_work = p->work_units;
    w->last_iters = p->iterations;
    w->calls++;
    return w->stop_at > 0 && w->calls >= w->stop_at ? JAOS_CALLBACK_STOP
                                                     : JAOS_CALLBACK_CONTINUE;
}

static jaos_model *wide_model(void)
{
    enum { NC = 14, NR = 2 };
    double cost[NC], cl[NC], cu[NC], rl[NR], ru[NR];
    int64_t ap[NC + 1], ai[NC * NR];
    double av[NC * NR];
    int64_t nz = 0;
    double wsum = 0.0, vsum = 0.0;
    for (int64_t j = 0; j < NC; j++) {
        const double w = (double)((j * 7) % 13 + 2);
        const double v = w + (double)((j * 5) % 3);
        cost[j] = v;
        cl[j] = 0.0;
        cu[j] = 1.0;
        ap[j] = nz;
        ai[nz] = 0; av[nz] = w; nz++;
        ai[nz] = 1; av[nz] = v; nz++;
        wsum += w;
        vsum += v;
    }
    ap[NC] = nz;
    rl[0] = -INFINITY;
    ru[0] = floor(wsum / 2.0) + 0.5;
    rl[1] = floor(vsum / 3.0);
    ru[1] = INFINITY;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, NC, NR, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     nz, ap, ai, av));
    for (int64_t j = 0; j < NC; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    return m;
}

static void test_a_trees_progress_calls_carry_the_running_total(void)
{
    jaos_model *m = wide_model();
    tree_watch w = {.work_never_went_back = true,
                    .iters_never_went_back = true,
                    .infeasibility_is_a_number = true};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_progress_callback(m, watch_tree, &w));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_TRUE(w.calls >= 2);
    TEST_ASSERT_TRUE(w.work_never_went_back);
    TEST_ASSERT_TRUE(w.iters_never_went_back);
    TEST_ASSERT_TRUE(w.infeasibility_is_a_number);
    TEST_ASSERT_TRUE(w.last_work <= jaos_work_units(m));
    TEST_ASSERT_TRUE(w.last_iters <= jaos_iterations(m));
    TEST_ASSERT_TRUE(w.last_work > 0);
    double obj;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.lp_solves >= 2);

    jaos_model *again = wide_model();
    tree_watch v = {.stop_at = 2, .work_never_went_back = true,
                    .iters_never_went_back = true,
                    .infeasibility_is_a_number = true};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_progress_callback(again, watch_tree, &v));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(again));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INTERRUPTED, jaos_status_of(again));
    TEST_ASSERT_EQUAL_INT64(2, v.calls);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_objective(again, &obj));
    jaos_model_free(again);
    jaos_model_free(m);
}

typedef struct {
    int64_t calls, node_calls, last_nodes;
    bool nodes_never_went_back, bound_on_the_right_side, bound_never_worse;
    bool incumbent_never_worse, incumbent_stays;
    double last_bound, last_inc;
    bool had_inc;
} tree_state_watch;

static jaos_callback_action watch_tree_state(const jaos_progress *p,
                                             void *user)
{
    tree_state_watch *w = user;
    w->calls++;
    if (p->nodes < w->last_nodes)
        w->nodes_never_went_back = false;
    if (p->nodes > 0)
        w->node_calls++;
    if (p->has_incumbent &&
        p->incumbent > p->bound + 1e-9 * (1.0 + fabs(p->bound)))
        w->bound_on_the_right_side = false;
    if (p->nodes > 0 &&
        p->bound > w->last_bound + 1e-9 * (1.0 + fabs(w->last_bound)))
        w->bound_never_worse = false;
    if (w->had_inc && !p->has_incumbent)
        w->incumbent_stays = false;
    if (w->had_inc && p->has_incumbent && p->incumbent < w->last_inc)
        w->incumbent_never_worse = false;
    w->last_nodes = p->nodes;
    if (p->nodes > 0)
        w->last_bound = p->bound;
    if (p->has_incumbent) {
        w->had_inc = true;
        w->last_inc = p->incumbent;
    }
    return JAOS_CALLBACK_CONTINUE;
}

static void test_a_trees_progress_calls_carry_the_bound_and_the_incumbent(void)
{
    jaos_model *m = wide_model();
    tree_state_watch w = {.nodes_never_went_back = true,
                          .bound_on_the_right_side = true,
                          .bound_never_worse = true,
                          .incumbent_never_worse = true,
                          .incumbent_stays = true,
                          .last_bound = INFINITY};
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_set_progress_callback(m, watch_tree_state, &w));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(w.node_calls >= rep.nodes / 2);
    TEST_ASSERT_TRUE(w.last_nodes <= rep.nodes);
    TEST_ASSERT_TRUE(w.nodes_never_went_back);
    TEST_ASSERT_TRUE(w.bound_on_the_right_side);
    TEST_ASSERT_TRUE(w.bound_never_worse);
    TEST_ASSERT_TRUE(w.incumbent_never_worse);
    TEST_ASSERT_TRUE(w.incumbent_stays);
    TEST_ASSERT_TRUE(w.had_inc);
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_TRUE(w.last_inc <= obj + 1e-9);

    jaos_model *plain = wide_model();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(plain));
    TEST_ASSERT_EQUAL_INT64(jaos_work_units(plain), jaos_work_units(m));
    TEST_ASSERT_EQUAL_INT64(jaos_iterations(plain), jaos_iterations(m));
    jaos_mip_report prep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(plain, &prep));
    TEST_ASSERT_EQUAL_INT64(prep.nodes, rep.nodes);
    jaos_model_free(plain);
    jaos_model_free(m);
}

static void test_an_infeasible_relaxation_is_the_mips_certificate(void)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_read_mps(m, "tests/data/mip_infeasible_root.mps"));
    TEST_ASSERT_TRUE(jaos_model_has_integer(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    const int64_t nr = jaos_num_row(m);
    double *y = malloc((size_t)nr * sizeof *y);
    TEST_ASSERT_NOT_NULL(y);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_certificate(m, y));
    jaos_certificate_report cr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_certificate(m, y, 1e-9, &cr));
    TEST_ASSERT_TRUE(cr.certified);
    free(y);
    jaos_model_free(m);

    const double c[1] = {1.0}, cl[1] = {0.0}, cu[1] = {1.0};
    const double rl[1] = {1.0}, ru[1] = {1.0};
    const int64_t s[2] = {0, 1}, ix[1] = {0};
    const double v[1] = {2.0};
    jaos_model *parity = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(parity, 1, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     1, s, ix, v));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(parity, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(parity));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(parity));
    double none[1];
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_certificate(parity, none));
    jaos_model_free(parity);

    jaos_model *early = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_read_mps(early, "tests/data/mip_parity_root.mps"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(early));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(early));
    jaos_mip_report er;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(early, &er));
    TEST_ASSERT_EQUAL_INT64(0, er.nodes);
    const int64_t enr = jaos_num_row(early);
    double *ey = malloc((size_t)enr * sizeof *ey);
    TEST_ASSERT_NOT_NULL(ey);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_certificate(early, ey));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_certificate(early, ey, 1e-9,
                                                          &cr));
    TEST_ASSERT_TRUE(cr.certified);
    free(ey);
    jaos_model_free(early);
}

static void test_propagation_rounds_with_the_prune_window(void)
{
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_read_mps(m, "tests/data/mip_prop_window.mps"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double x[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr,
                                                 nullptr));
    TEST_ASSERT_EQUAL_DOUBLE(1.0, x[0]);
    TEST_ASSERT_EQUAL_DOUBLE(1.0, x[2]);
    jaos_model_free(m);
}

static void test_a_hull_cut_starts_from_an_empty_row(void)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_read_mps(m, "tests/data/mip_hull_stale.mps"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -62.0, obj);
    jaos_model_free(m);
}

static void test_a_tree_with_no_incumbent_propagates_from_node_1000(void)
{
    for (int set = 0; set < 2; set++) {
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_read_mps(m, "tests/data/mip_noinc_propagate.mps"));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1500));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_reliability(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 0));
        m->cfg.no_node_jump = true;
        if (set == 1)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_propagate(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (set == 0) {
            TEST_ASSERT_TRUE(rep.has_incumbent);
            TEST_ASSERT_TRUE(rep.first_incumbent_node > 1000);
            TEST_ASSERT_TRUE(rep.tightened > 0);
        } else {
            TEST_ASSERT_FALSE(rep.has_incumbent);
            TEST_ASSERT_EQUAL_INT64(0, rep.tightened);
        }
        jaos_model_free(m);
    }
}

static jaos_model *points_that_meet_every_line(int64_t dim)
{
    const int64_t np = ((int64_t)1 << dim) - 1;
    jaos_model *m = fresh();
    const double cost = 1.0, lo = 0.0, hi = 1.0, need = 1.0, none = INFINITY;
    const double one[3] = { 1.0, 1.0, 1.0 };
    const int64_t empty[2] = { 0, 0 }, start[2] = { 0, 3 };
    for (int64_t j = 0; j < np; j++) {
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_add_cols(m, 1, &cost, &lo, &hi, 0, empty, nullptr, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    }
    for (int64_t a = 1; a <= np; a++)
        for (int64_t b = a + 1; b <= np; b++)
            if ((a ^ b) > b) {
                const int64_t on[3] = { a - 1, b - 1, (a ^ b) - 1 };
                TEST_ASSERT_EQUAL_INT(JAOS_OK,
                    jaos_add_rows(m, 1, &need, &none, 3, start, on, one));
            }
    return m;
}

static void test_a_symmetric_tree_with_a_dear_root_propagates_at_each_node(void)
{
    for (int set = 0; set < 4; set++) {
        jaos_model *m = points_that_meet_every_line(4);
        if (set < 3)
            m->cfg.dear_root_work = 1;
        if (set == 1)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_propagate(m, 0));
        if (set == 2)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_orbital(m, 0));
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 7.0, obj);
        TEST_ASSERT_EQUAL_INT(set == 0,
            strstr(g_log, "each node propagates its bounds first") != nullptr);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_TRUE(rep.nodes > 1);
        if (set == 1)
            TEST_ASSERT_EQUAL_INT64(0, rep.tightened);
        TEST_ASSERT_EQUAL_INT64(0, m->cfg.node_propagate);
        jaos_model_free(m);
    }
}

static void test_a_node_limit_stops_with_the_incumbent_the_callback_saw(void)
{
    jaos_model *m = neighbour_model();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_cost(m, 1, 0.999));
    seen_t seen = { .answer = JAOS_CALLBACK_CONTINUE };
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_node_limit(m, -1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_incumbent_callback(m, see_incumbent, &seen));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
    TEST_ASSERT_EQUAL_STRING("node limit reached",
                             jaos_solve_status_str(JAOS_SOLVE_NODE_LIMIT));
    double x[2], obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_incumbent(m, x, &obj));
    TEST_ASSERT_TRUE(x[0] == 2.0 && x[1] == 1.0);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.999, obj);
    TEST_ASSERT_EQUAL_INT(1, seen.calls);
    TEST_ASSERT_EQUAL_INT64(1, seen.last.node);
    TEST_ASSERT_TRUE(seen.last.by_rounding);
    TEST_ASSERT_EQUAL_INT64(2, seen.last.num_col);
    TEST_ASSERT_TRUE(seen.x[0] == 2.0 && seen.x[1] == 1.0);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.999, seen.last.objective);
    TEST_ASSERT_TRUE(seen.last.bound >= 2.999);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_TRUE(rep.has_incumbent);

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 0));
    seen.answer = JAOS_CALLBACK_STOP;
    seen.calls = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INTERRUPTED, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(1, seen.calls);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.has_incumbent);

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_incumbent_callback(m, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.999, obj);
    jaos_model_free(m);
}

static void test_both_branching_rules_reach_the_same_optimum(void)
{
    const jaos_branching rules[2] = { JAOS_BRANCH_MOST_FRACTIONAL,
                                      JAOS_BRANCH_PSEUDOCOST };
    for (int r = 0; r < 2; r++) {
        jaos_model *m = knapsack();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_branching(m, rules[r]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[3];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        TEST_ASSERT_TRUE(x[0] == 1.0 && x[1] == 1.0 && x[2] == 0.0);
        jaos_model_free(m);

        m = neighbour_model();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_branching(m, rules[r]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        TEST_ASSERT_TRUE(x[0] == 2.0 && x[1] == 1.0);
        jaos_model_free(m);
    }
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_mip_branching(m, (jaos_branching)7));
    jaos_model_free(m);
}

static void test_a_fractional_bound_on_an_integer_column_is_rounded_inward(void)
{
    const double cost[1] = { -1.0 }, cl[1] = { 1.2 }, cu[1] = { 2.8 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 1, 0, JAOS_MINIMIZE, 0.0, cost, cl, cu, nullptr,
                     nullptr, 0, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[1];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -2.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_TRUE(x[0] == 2.0);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);

    double lo = 0.0, hi = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_bounds(m, 0, &lo, &hi));
    TEST_ASSERT_EQUAL_DOUBLE(1.2, lo);
    TEST_ASSERT_EQUAL_DOUBLE(2.8, hi);
    jaos_model_free(m);
}

static void test_strong_branching_probes_are_counted_and_change_no_answer(void)
{
    int64_t solves0 = 0, nodes0 = 0, work0 = 0;
    for (int pass = 0; pass < 2; pass++) {
        jaos_model *m = knapsack();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rins(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_reliability(m, pass == 0 ? 0 : 8));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[3];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        TEST_ASSERT_TRUE(x[0] == 1.0 && x[1] == 1.0 && x[2] == 0.0);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (pass == 0) {
            TEST_ASSERT_EQUAL_INT64(rep.nodes, rep.lp_solves);
            solves0 = rep.lp_solves;
            nodes0 = rep.nodes;
            work0 = jaos_work_units(m);
        } else {
            TEST_ASSERT_TRUE(rep.lp_solves > rep.nodes);
            TEST_ASSERT_TRUE(rep.lp_solves > solves0);
            TEST_ASSERT_TRUE(rep.nodes <= nodes0);
            TEST_ASSERT_TRUE(jaos_work_units(m) > work0 || rep.nodes < nodes0);
        }

        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_reliability(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_reliability_set);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
        jaos_model_free(m);
    }
}

static void test_a_capped_probe_reaches_the_same_optimum(void)
{
    const double caps[3] = { 0.5, 0.0, 4.0 };
    for (int c = 0; c < 3; c++) {
        jaos_model *m = knapsack();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_reliability(m, 8));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probe_cap(m, caps[c]));
        TEST_ASSERT_TRUE(m->cfg.mip_probe_cap_set);
        TEST_ASSERT_EQUAL_DOUBLE(caps[c], m->cfg.mip_probe_cap);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[3];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        TEST_ASSERT_TRUE(x[0] == 1.0 && x[1] == 1.0 && x[2] == 0.0);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_TRUE(rep.lp_solves > rep.nodes);
        jaos_model_free(m);
    }
    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probe_cap(m, -1.0));
    TEST_ASSERT_FALSE(m->cfg.mip_probe_cap_set);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_probe_cap(m, NAN));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_mip_probe_cap(m, INFINITY));
    TEST_ASSERT_FALSE(m->cfg.mip_probe_cap_set);
    jaos_model_free(m);
}

static uint64_t probe_lcg(uint64_t *s)
{
    *s = *s * 6364136223846793005ULL + 1442695040888963407ULL;
    return *s >> 33;
}

enum { PROBE_NC = 25, PROBE_NR = 11 };

static jaos_model *probe_lp(void)
{
    double cost[PROBE_NC], cl[PROBE_NC], cu[PROBE_NC];
    double rl[PROBE_NR], ru[PROBE_NR], sum[PROBE_NR] = { 0 };
    double av[PROBE_NC * PROBE_NR];
    int64_t as[PROBE_NC + 1], ai[PROBE_NC * PROBE_NR];
    uint64_t seed = 20261115;
    int64_t nz = 0;
    for (int64_t j = 0; j < PROBE_NC; j++) {
        as[j] = nz;
        cost[j] = (double)(1 + probe_lcg(&seed) % 20);
        cl[j] = j == PROBE_NC - 1 ? 1.0 : 0.0;
        cu[j] = 1.0;
        for (int64_t i = 0; i < PROBE_NR - 1; i++) {
            const double a = (double)(1 + probe_lcg(&seed) % 9);
            ai[nz] = i;
            av[nz] = a;
            nz++;
            sum[i] += a;
        }
        if (j == 0) {
            ai[nz] = PROBE_NR - 1;
            av[nz] = 1.0;
            nz++;
        }
    }
    as[PROBE_NC] = nz;
    for (int64_t i = 0; i < PROBE_NR - 1; i++) {
        rl[i] = -INFINITY;
        ru[i] = floor(sum[i] / 3.0);
    }
    rl[PROBE_NR - 1] = -INFINITY;
    ru[PROBE_NR - 1] = 0.75;
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, PROBE_NC, PROBE_NR, JAOS_MAXIMIZE, 0.0, cost, cl, cu,
                     rl, ru, nz, as, ai, av));
    return m;
}

static void test_a_probe_on_the_kept_node_matches_a_fresh_solve_of_its_child(void)
{
    for (int pre = 0; pre < 2; pre++) {
        jaos_model *lp = probe_lp();
        lp->cfg.node_solve = true;
        lp->cfg.node_keep = true;
        lp->cfg.no_presolve = pre == 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(lp));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(lp));
        TEST_ASSERT_NOT_NULL(lp->kept);
        if (pre == 1) {
            TEST_ASSERT_TRUE(lp->presolve_num_col < PROBE_NC);
            double b = 0.0;
            jaos_solve_status o = JAOS_SOLVE_OPTIMAL;
            int64_t w = 0, it = 0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_probe(lp, PROBE_NC - 1, 1.0, 1.0,
                                                    0, &b, &o, &w, &it));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NOT_RUN, o);
        } else {
            lp->cfg.work_limit = 1;
        }
        double x[PROBE_NC], after[PROBE_NC], obj = 0.0, again = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(lp, &obj));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_solution(lp, x, nullptr, nullptr, nullptr));
        int64_t solved = 0, infeasible = 0, stopped = 0;
        for (int64_t j = 0; j < PROBE_NC; j++) {
            if (x[j] - floor(x[j]) < 1e-6 || ceil(x[j]) - x[j] < 1e-6)
                continue;
            for (int d = 0; d < 2; d++) {
                const double lo = d == 0 ? lp->col_lower[j] : ceil(x[j]);
                const double hi = d == 0 ? floor(x[j]) : lp->col_upper[j];
                double bound = 0.0, rough = 0.0, best = 0.0;
                jaos_solve_status o = JAOS_SOLVE_NOT_RUN;
                jaos_solve_status ro = JAOS_SOLVE_NOT_RUN;
                int64_t w = 0, it = 0;
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_probe(lp, j, lo, hi, 0,
                                                        &bound, &o, &w, &it));
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_probe(lp, j, lo, hi, 1,
                                                        &rough, &ro, &w, &it));
                jaos_model *child = nullptr;
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(lp, &child));
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_work_limit(child, 0));
                TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                      jaos_set_col_bounds(child, j, lo, hi));
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(child));
                TEST_ASSERT_EQUAL_INT(jaos_status_of(child), o);
                if (o == JAOS_SOLVE_INFEASIBLE) {
                    infeasible++;
                    TEST_ASSERT_TRUE(ro == JAOS_SOLVE_INFEASIBLE ||
                                     ro == JAOS_SOLVE_WORK_LIMIT);
                } else {
                    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, o);
                    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(child, &best));
                    TEST_ASSERT_DOUBLE_WITHIN(1e-9 * (1.0 + fabs(best)), best,
                                              bound);
                    TEST_ASSERT_TRUE(best <= obj + 1e-9 * (1.0 + fabs(obj)));
                    solved++;
                }
                if (ro == JAOS_SOLVE_WORK_LIMIT) {
                    stopped++;
                    if (o == JAOS_SOLVE_OPTIMAL)
                        TEST_ASSERT_TRUE(rough >=
                                         best - 1e-9 * (1.0 + fabs(best)));
                }
                jaos_model_free(child);
            }
        }
        TEST_ASSERT_TRUE(solved >= 4);
        TEST_ASSERT_TRUE(infeasible >= 1);
        TEST_ASSERT_TRUE(stopped >= 1);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(lp, &again));
        TEST_ASSERT_EQUAL_DOUBLE(obj, again);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_solution(lp, after, nullptr, nullptr, nullptr));
        TEST_ASSERT_EQUAL_MEMORY(x, after, sizeof x);
        TEST_ASSERT_NOT_NULL(lp->kept);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(lp, 1, 0.0, 1.0));
        TEST_ASSERT_NULL(lp->kept);
        jaos_model_free(lp);
    }
}

static void same_probe(const jm_probe_task *a, const jm_probe_task *b)
{
    TEST_ASSERT_EQUAL_INT64(a->col, b->col);
    TEST_ASSERT_EQUAL_INT(a->st, b->st);
    TEST_ASSERT_EQUAL_INT(a->out, b->out);
    TEST_ASSERT_EQUAL_INT64(a->work, b->work);
    TEST_ASSERT_EQUAL_INT64(a->iters, b->iters);
    TEST_ASSERT_EQUAL_MEMORY(&a->bound, &b->bound, sizeof a->bound);
}

static void test_probes_on_lanes_give_what_one_probe_at_a_time_gives(void)
{
    for (int pre = 0; pre < 2; pre++) {
        jaos_model *lp = probe_lp();
        lp->cfg.node_solve = true;
        lp->cfg.node_keep = true;
        lp->cfg.no_presolve = pre == 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(lp));
        TEST_ASSERT_NOT_NULL(lp->kept);
        double x[PROBE_NC];
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_solution(lp, x, nullptr, nullptr, nullptr));
        enum { PROBE_TASKS = 4 * PROBE_NC + 1 };
        jm_probe_task task[PROBE_TASKS];
        int64_t n = 0;
        for (int64_t j = 0; j < PROBE_NC; j++) {
            if (x[j] - floor(x[j]) < 1e-6 || ceil(x[j]) - x[j] < 1e-6)
                continue;
            for (int d = 0; d < 2; d++)
                for (int64_t cap = 0; cap <= 1; cap++)
                    task[n++] = (jm_probe_task){
                        .col = j,
                        .lo = d == 0 ? lp->col_lower[j] : ceil(x[j]),
                        .hi = d == 0 ? floor(x[j]) : lp->col_upper[j],
                        .cap = cap };
        }
        if (pre == 1)
            task[n++] = (jm_probe_task){ .col = PROBE_NC - 1, .lo = 1.0,
                                         .hi = 1.0 };
        TEST_ASSERT_TRUE(n >= 16);
        jm_probe_task one[PROBE_TASKS], three[PROBE_TASKS], back[PROBE_TASKS];
        memcpy(one, task, (size_t)n * sizeof *task);
        memcpy(three, task, (size_t)n * sizeof *task);
        memcpy(back, task, (size_t)n * sizeof *task);
        jm_pool *pool = jm_pool_new(2);
        TEST_ASSERT_NOT_NULL(pool);
        TEST_ASSERT_EQUAL_INT64(2, jm_pool_workers(pool));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jm_probe_many(lp, one, n, 1, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_probe_many(lp, three, n, 3, pool));
        jm_pool_free(pool);
        for (int64_t i = n - 1; i >= 0; i--)
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jm_probe_many(lp, &back[i], 1, 1, nullptr));
        int64_t optimal = 0, stopped = 0, not_run = 0;
        for (int64_t i = 0; i < n; i++) {
            same_probe(&one[i], &three[i]);
            same_probe(&one[i], &back[i]);
            optimal += one[i].out == JAOS_SOLVE_OPTIMAL;
            stopped += one[i].out == JAOS_SOLVE_WORK_LIMIT;
            not_run += one[i].out == JAOS_SOLVE_NOT_RUN;
        }
        TEST_ASSERT_TRUE(optimal >= 4);
        TEST_ASSERT_TRUE(stopped >= 1);
        TEST_ASSERT_EQUAL_INT64(pre == 1 ? 1 : 0, not_run);
        TEST_ASSERT_NOT_NULL(lp->kept);
        jaos_model_free(lp);
    }
}

static int g_devex_lines;
static void count_devex(void *user, jaos_log_level level, const char *line)
{
    (void)user; (void)level;
    if (strstr(line, "pricing by dual Devex") != nullptr)
        g_devex_lines++;
}

static int g_flat_lines;

static void count_flat(void *user, jaos_log_level level, const char *line)
{
    (void)user;
    (void)level;
    if (strstr(line, "degenerate dual steps in a row") != nullptr)
        g_flat_lines++;
}

static void test_a_node_solve_perturbs_after_a_run_of_degenerate_steps(void)
{
    enum { JOBS = 30, MACH = 8, NC = JOBS * MACH + MACH, NR = JOBS + MACH };
    static double c[NC], cl[NC], cu[NC], av[2 * NC], x[NC], y[NR];
    static int64_t as[NC + 1], ai[2 * NC];
    double rl[NR], ru[NR];
    int64_t nz = 0;
    for (int64_t j = 0; j < JOBS; j++)
        rl[j] = ru[j] = 1.0;
    for (int64_t k = 0; k < MACH; k++) {
        rl[JOBS + k] = -INFINITY;
        ru[JOBS + k] = 20.0;
    }
    for (int64_t j = 0; j < JOBS; j++)
        for (int64_t k = 0; k < MACH; k++) {
            const int64_t v = j * MACH + k;
            as[v] = nz;
            c[v] = cl[v] = 0.0;
            cu[v] = 1.0;
            ai[nz] = j;
            av[nz++] = 1.0;
            ai[nz] = JOBS + k;
            av[nz++] = (double)(5 + (7 * j + 3 * (k / 2)) % 11);
        }
    for (int64_t k = 0; k < MACH; k++) {
        const int64_t v = JOBS * MACH + k;
        as[v] = nz;
        c[v] = 1.0;
        cl[v] = 0.0;
        cu[v] = INFINITY;
        ai[nz] = JOBS + k;
        av[nz++] = -1.0;
    }
    as[NC] = nz;
    double want = 0.0;
    for (int on = 0; on < 2; on++) {
        jaos_model *lp = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&lp));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(lp, NC, NR, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         nz, as, ai, av));
        lp->cfg.no_presolve = true;
        lp->cfg.node_solve = lp->cfg.node_devex = true;
        lp->cfg.perturb_node = on == 1;
        g_flat_lines = 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_callback(lp, count_flat, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_level(lp, JAOS_LOG_DETAIL));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(lp));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(lp));
        TEST_ASSERT_TRUE(on == 1 ? g_flat_lines > 0 : g_flat_lines == 0);
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(lp, &obj));
        if (on == 0)
            want = obj;
        TEST_ASSERT_DOUBLE_WITHIN(1e-7 * (1.0 + fabs(want)), want, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_solution(lp, x, nullptr, y, nullptr));
        jaos_check_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_check_solution(lp, x, y, 1e-7, &rep));
        TEST_ASSERT_TRUE(rep.primal_feasible && rep.dual_feasible);
        jaos_model_free(lp);
    }
}

static void test_a_node_solve_below_the_root_prices_by_dual_devex(void)
{
    jaos_model *lp = probe_lp();
    lp->cfg.node_solve = true;
    lp->cfg.no_presolve = true;
    g_devex_lines = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(lp, count_devex, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(lp, JAOS_LOG_DETAIL));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(lp));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(lp));
    TEST_ASSERT_EQUAL_INT(0, g_devex_lines);
    double x[PROBE_NC];
    jaos_basis_status cs[PROBE_NC], rs[PROBE_NR];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(lp, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_basis(lp, cs, rs));
    int64_t children = 0;
    for (int64_t j = 0; j < PROBE_NC; j++) {
        if (x[j] - floor(x[j]) < 1e-6 || ceil(x[j]) - x[j] < 1e-6)
            continue;
        const double lo0 = lp->col_lower[j], hi0 = lp->col_upper[j];
        for (int d = 0; d < 2; d++) {
            const double lo = d == 0 ? lo0 : ceil(x[j]);
            const double hi = d == 0 ? floor(x[j]) : hi0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(lp, j, lo, hi));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_basis(lp, cs, rs));
            lp->cfg.node_devex = true;
            const int before = g_devex_lines;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(lp));
            lp->cfg.node_devex = false;
            TEST_ASSERT_TRUE(g_devex_lines > before);
            jaos_model *cold = nullptr;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(lp, &cold));
            cold->cfg.node_solve = false;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(cold, nullptr, nullptr));
            jaos_clear_basis(cold);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(cold));
            TEST_ASSERT_EQUAL_INT(jaos_status_of(cold), jaos_status_of(lp));
            if (jaos_status_of(lp) == JAOS_SOLVE_OPTIMAL) {
                double a = 0.0, b = 0.0, y[PROBE_NR], z[PROBE_NC];
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(lp, &a));
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(cold, &b));
                TEST_ASSERT_DOUBLE_WITHIN(1e-9 * (1.0 + fabs(b)), b, a);
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(lp, z, nullptr, y, nullptr));
                jaos_check_report rep;
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(lp, z, y, 1e-9, &rep));
                TEST_ASSERT_TRUE(rep.primal_feasible && rep.dual_feasible);
                children++;
            }
            jaos_model_free(cold);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(lp, j, lo0, hi0));
        }
    }
    TEST_ASSERT_TRUE(children >= 4);
    jaos_model_free(lp);
}

static void test_every_dive_child_rule_reaches_the_same_optimum(void)
{
    const jaos_dive_child rules[4] = { JAOS_DIVE_NEARER, JAOS_DIVE_UP,
                                       JAOS_DIVE_DOWN, JAOS_DIVE_PSEUDOCOST };
    for (int r = 0; r < 4; r++) {
        jaos_model *m = knapsack();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_child(m, rules[r]));
        TEST_ASSERT_EQUAL_INT((int)rules[r], m->cfg.mip_dive_child);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[3];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        TEST_ASSERT_TRUE(x[0] == 1.0 && x[1] == 1.0 && x[2] == 0.0);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_TRUE(rep.nodes >= 2);
        if (r == 3) {
            TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                                  jaos_set_mip_dive_child(m, (jaos_dive_child)7));
            TEST_ASSERT_EQUAL_INT((int)JAOS_DIVE_PSEUDOCOST, m->cfg.mip_dive_child);
        }
        jaos_model_free(m);
    }
}

static void test_cuts_below_the_root_reach_the_same_optimum(void)
{
    const double cost[5] = { 10.0, 13.0, 7.0, 9.0, 5.0 };
    const double cl[5] = { 0, 0, 0, 0, 0 }, cu[5] = { 1, 1, 1, 1, 1 };
    const double rl[1] = { -INFINITY }, ru[1] = { 8.0 };
    const int64_t as[6] = { 0, 1, 2, 3, 4, 5 }, ai[5] = { 0, 0, 0, 0, 0 };
    const double av[5] = { 3.0, 5.0, 2.0, 4.0, 2.0 };
    const int64_t depths[3] = { 0, 1, 100 };
    for (int d = 0; d < 3; d++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0, cuts1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = fresh();
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_load_lp(m, 5, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                             5, as, ai, av));
            for (int64_t j = 0; j < 5; j++)
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, depths[d]));
            TEST_ASSERT_TRUE(m->cfg.mip_cut_depth_set);
            TEST_ASSERT_EQUAL_INT64(depths[d], m->cfg.mip_cut_depth);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            TEST_ASSERT_TRUE(rep.nodes >= 2);
            if (depths[d] == 0)
                TEST_ASSERT_EQUAL_INT64(0, rep.cuts);
            if (pass == 0) {
                nodes1 = rep.nodes;
                cuts1 = rep.cuts;
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(cuts1, rep.cuts);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0 && x1[2] == 0.0 &&
                         x1[3] == 0.0 && x1[4] == 0.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_cut_depth_set);
    jaos_model_free(m);
}

static jaos_model *knapsack5(void)
{
    const double cost[5] = { 10.0, 13.0, 7.0, 9.0, 5.0 };
    const double cl[5] = { 0, 0, 0, 0, 0 }, cu[5] = { 1, 1, 1, 1, 1 };
    const double rl[1] = { -INFINITY }, ru[1] = { 8.0 };
    const int64_t as[6] = { 0, 1, 2, 3, 4, 5 }, ai[5] = { 0, 0, 0, 0, 0 };
    const double av[5] = { 3.0, 5.0, 2.0, 4.0, 2.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 5, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     5, as, ai, av));
    for (int64_t j = 0; j < 5; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    return m;
}

static void test_dropping_slack_cuts_keeps_the_optimum(void)
{
    for (int drop = 0; drop < 2; drop++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 100));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_drop(m, drop == 1));
            TEST_ASSERT_EQUAL_INT(drop == 0, m->cfg.mip_no_cut_drop);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0)
                nodes1 = rep.nodes;
            else
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
}

static void test_probing_at_the_root_only_reaches_the_same_optimum(void)
{
    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_reliability(m, 8));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probe_depth(m, 0));
    TEST_ASSERT_TRUE(m->cfg.mip_probe_depth_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_TRUE(x[0] == 1.0 && x[1] == 1.0 && x[2] == 0.0);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.lp_solves > rep.nodes);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probe_depth(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_probe_depth_set);
    jaos_model_free(m);
}

static void test_the_solution_pool_holds_the_best_points_best_first(void)
{
    const double w[5] = { 3.0, 5.0, 2.0, 4.0, 2.0 }, c[5] = { 10, 13, 7, 9, 5 };
    for (int size = 3; size >= 1; size -= 2) {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pool_size(m, size));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        int64_t held = -1;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_count(m, &held));
        TEST_ASSERT_TRUE(held >= 1 && held <= size);
        double best[5], inc[5], incobj = 0.0, prev = INFINITY;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_incumbent(m, inc, &incobj));
        for (int64_t k = 0; k < held; k++) {
            double x[5], obj = 0.0, weight = 0.0, value = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_solution(m, k, x, &obj));
            for (int j = 0; j < 5; j++) {
                TEST_ASSERT_TRUE(x[j] == 0.0 || x[j] == 1.0);
                weight += w[j] * x[j];
                value += c[j] * x[j];
            }
            TEST_ASSERT_TRUE(weight <= 8.0);
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, value, obj);
            TEST_ASSERT_TRUE(obj <= prev);
            prev = obj;
            if (k == 0) {
                memcpy(best, x, sizeof best);
                TEST_ASSERT_EQUAL_MEMORY(inc, x, sizeof inc);
                TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            } else {
                bool held_twice = true;
                for (int j = 0; j < 5 && held_twice; j++)
                    if (best[j] != x[j])
                        held_twice = false;
                TEST_ASSERT_FALSE_MESSAGE(held_twice,
                    "two entries of the pool are the same point; comparing "
                    "them by their bytes calls a signed zero a difference");
            }
        }
        if (size == 1)
            TEST_ASSERT_EQUAL_INT64(1, held);
        TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                              jaos_mip_pool_solution(m, held, nullptr, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_pool_size(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pool_size(m, -1));
        TEST_ASSERT_EQUAL_INT64(0, m->cfg.mip_pool_size);
        jaos_model_free(m);
    }
}

static void test_the_pool_never_holds_one_point_twice(void)
{
    const double cost[5] = { -1.0, -5.0, -2.0, 3.0, 3.0 };
    const double cl[5] = { -1.0, -3.0, 0.0, 0.0, 0.0 };
    const double cu[5] = { 2.0, 1.0, 1.0, 1.0, 4.0 };
    const double rl[6] = { -INFINITY, 0.0, -5.0, -1.0, -INFINITY, -3.0 };
    const double ru[6] = { 3.0, 8.0, 0.0, 0.0, 10.0, 3.0 };
    const int64_t ap[6] = { 0, 2, 6, 10, 13, 15 };
    const int64_t ai[15] = { 1, 5,  0, 1, 2, 5,  1, 2, 3, 4,  1, 3, 4,  3, 5 };
    const double av[15] = { -1.0, -3.0,  -3.0, 2.0, 1.0, -2.0,
                            3.0, -2.0, -1.0, -2.0,  -2.0, -3.0, 2.0,
                            -2.0, 2.0 };

    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 5, 6, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     15, ap, ai, av));
    for (int64_t j = 0; j < 5; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 4, 3, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pool_size(m, 2));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));

    int64_t held = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_count(m, &held));
    for (int64_t k = 0; k < held; k++)
        for (int64_t p = k + 1; p < held; p++) {
            double a[5], b[5], oa = 0.0, ob = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_solution(m, k, a, &oa));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_solution(m, p, b, &ob));
            bool twice = true;
            for (int64_t j = 0; j < 5 && twice; j++)
                if (a[j] != b[j])
                    twice = false;
            TEST_ASSERT_FALSE_MESSAGE(twice,
                "the pool holds one point twice, and a signed zero is what "
                "told the two apart");
        }
    jaos_model_free(m);
}

static void test_the_pool_counts_integer_assignments_not_vertices(void)
{
    const double cost[4] = { 1.0, 0.0, 0.0, 0.0 };
    const double cl[4] = { 0.0, 0.0, 0.0, 0.0 };
    const double cu[4] = { 1.0, 1.0, 1.0, 1.0 };
    const double rl[2] = { -INFINITY, -INFINITY };
    const double ru[2] = { 2.0, 0.0 };
    const int64_t ap[5] = { 0, 1, 3, 5, 6 };
    const int64_t ai[6] = { 1,  0, 1,  0, 1,  0 };
    const double av[6] = { 1.0,  1.0, -1.0,  1.0, -1.0,  1.0 };

    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 4, 2, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     6, ap, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pool_size(m, 8));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));

    int64_t held = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_count(m, &held));
    TEST_ASSERT_TRUE(held >= 1 && held <= 2);
    double a[4], b[4], oa = 0.0, ob = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_solution(m, 0, a, &oa));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, a[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, oa);
    if (held == 2) {
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_solution(m, 1, b, &ob));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, b[0]);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, ob);
    }
    jaos_model_free(m);
}

static void test_a_cover_cut_closes_the_knapsack_at_the_root(void)
{
    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 1));
    TEST_ASSERT_TRUE(m->cfg.mip_cover_rounds_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0, x[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_TRUE(x[0] == 1.0 && x[1] == 1.0 && x[2] == 0.0);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_TRUE(rep.cuts >= 1);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.nodes >= 2);
    TEST_ASSERT_EQUAL_INT64(0, rep.cuts);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_cover_rounds_set);
    jaos_model_free(m);

    m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 2, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(0, rep.cuts);
    jaos_model_free(m);
}

static void test_a_cap_on_a_nodes_cuts_keeps_the_optimum(void)
{
    int64_t cuts_uncapped = -1;
    for (int cap = 0; cap < 2; cap++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0, cuts1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 100));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_cut_cap(m, cap));
            TEST_ASSERT_TRUE(m->cfg.mip_node_cut_cap_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                nodes1 = rep.nodes;
                cuts1 = rep.cuts;
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(cuts1, rep.cuts);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
        if (cap == 0)
            cuts_uncapped = cuts1;
        else
            TEST_ASSERT_TRUE(cuts1 <= cuts_uncapped);
    }
    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_cut_cap(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_node_cut_cap_set);
    jaos_model_free(m);
}

static void test_a_stalled_root_round_is_the_last(void)
{
    const double stall[3] = { 0.0, 1.0, 0.001 };
    int64_t cuts[3] = { 0 }, nodes[3] = { 0 };
    for (int arm = 0; arm < 3; arm++) {
        double x1[5], x2[5];
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 5));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_stall(m, stall[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_cut_stall_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                cuts[arm] = rep.cuts;
                nodes[arm] = rep.nodes;
            } else {
                TEST_ASSERT_EQUAL_INT64(cuts[arm], rep.cuts);
                TEST_ASSERT_EQUAL_INT64(nodes[arm], rep.nodes);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    TEST_ASSERT_EQUAL_INT64(2, cuts[0]);
    TEST_ASSERT_EQUAL_INT64(1, nodes[0]);
    TEST_ASSERT_EQUAL_INT64(1, cuts[1]);
    TEST_ASSERT_TRUE(nodes[1] > 1);
    TEST_ASSERT_EQUAL_INT64(2, cuts[2]);
    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_stall(m, -1.0));
    TEST_ASSERT_FALSE(m->cfg.mip_cut_stall_set);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_cut_stall(m, NAN));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_mip_cut_stall(m, INFINITY));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_mip_cut_stall(m, -INFINITY));
    jaos_model_free(m);
}

static void test_a_stalled_round_ends_the_cuts_under_it(void)
{
    int64_t cuts[2] = { 0 };
    for (int arm = 0; arm < 2; arm++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_cost(m, 4, 5.001));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 100));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_cut_cap(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_set_mip_node_cut_stall(m, arm == 0 ? 0.0 : 1.0));
            TEST_ASSERT_TRUE(m->cfg.mip_node_cut_stall_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                cuts[arm] = rep.cuts;
                nodes1 = rep.nodes;
            } else {
                TEST_ASSERT_EQUAL_INT64(cuts[arm], rep.cuts);
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    TEST_ASSERT_TRUE(cuts[1] < cuts[0]);
    jaos_model *m = knapsack5();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 100));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_cut_cap(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_cut_stall(m, 1.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.cuts > 0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_cut_stall(m, -1.0));
    TEST_ASSERT_FALSE(m->cfg.mip_node_cut_stall_set);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_mip_node_cut_stall(m, NAN));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_mip_node_cut_stall(m, INFINITY));
    jaos_model_free(m);
}

static void test_root_cuts_may_leave_below_a_node(void)
{
    for (int arm = 0; arm < 3; arm++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0, cuts1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 1));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 1));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_set_mip_cut_depth(m, arm == 1 ? 100 : 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_root_cut_drop(m, 1));
            TEST_ASSERT_TRUE(m->cfg.mip_root_cut_drop_set);
            TEST_ASSERT_TRUE(m->cfg.mip_root_cut_drop);
            if (arm == 2)
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_drop(m, false));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            TEST_ASSERT_TRUE(rep.cuts >= 1);
            if (pass == 0) {
                nodes1 = rep.nodes;
                cuts1 = rep.cuts;
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(cuts1, rep.cuts);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_root_cut_drop(m, 0));
    TEST_ASSERT_TRUE(m->cfg.mip_root_cut_drop_set);
    TEST_ASSERT_FALSE(m->cfg.mip_root_cut_drop);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_root_cut_drop(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_root_cut_drop_set);
    jaos_model_free(m);
}

static jaos_model *knapsack_lift(void)
{
    const double cost[4] = { 10.0, 10.0, 6.0, 15.001 };
    const double cl[4] = { 0, 0, 0, 0 }, cu[4] = { 1, 1, 1, 1 };
    const double rl[1] = { -INFINITY }, ru[1] = { 10.0 };
    const int64_t as[5] = { 0, 1, 2, 3, 4 }, ai[4] = { 0, 0, 0, 0 };
    const double av[4] = { 4.0, 4.0, 3.0, 8.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 4, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     4, as, ai, av));
    for (int64_t j = 0; j < 4; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    return m;
}

static void test_a_lifted_cover_closes_what_the_extended_cover_leaves(void)
{
    for (int lift = 0; lift < 2; lift++) {
        jaos_model *m = knapsack_lift();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_lift(m, lift));
        TEST_ASSERT_TRUE(m->cfg.mip_cover_lift_set);
        TEST_ASSERT_EQUAL_INT(lift == 1, m->cfg.mip_cover_lift);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[4];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 20.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        TEST_ASSERT_TRUE(x[0] == 1.0 && x[1] == 1.0 && x[2] == 0.0 && x[3] == 0.0);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_TRUE(rep.cuts >= 1);
        if (lift)
            TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
        else
            TEST_ASSERT_TRUE(rep.nodes >= 2);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_lift(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_cover_lift_set);
        jaos_model_free(m);
    }
}

static jaos_model *halved_row(void)
{
    const double cost[2] = { 1.0, 0.999 }, cl[2] = { 0, 0 };
    const double cu[2] = { INFINITY, INFINITY };
    const double rl[1] = { -INFINITY }, ru[1] = { 3.0 };
    const int64_t as[3] = { 0, 1, 2 }, ai[2] = { 0, 0 };
    const double av[2] = { 2.0, 2.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     2, as, ai, av));
    for (int64_t j = 0; j < 2; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    return m;
}

static void test_a_mir_cut_closes_the_halved_row_at_the_root(void)
{
    for (int rounds = 1; rounds >= 0; rounds--) {
        jaos_model *m = halved_row();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, rounds));
        TEST_ASSERT_TRUE(m->cfg.mip_mir_rounds_set);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (rounds == 1) {
            TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
            TEST_ASSERT_TRUE(rep.cuts >= 1);
        } else {
            TEST_ASSERT_TRUE(rep.nodes >= 2);
            TEST_ASSERT_EQUAL_INT64(0, rep.cuts);
        }
        jaos_model_free(m);
    }
    double x1[5], x2[5];
    int64_t nodes1 = 0, cuts1 = 0;
    for (int pass = 0; pass < 2; pass++) {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 2));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (pass == 0) {
            nodes1 = rep.nodes;
            cuts1 = rep.cuts;
        } else {
            TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
            TEST_ASSERT_EQUAL_INT64(cuts1, rep.cuts);
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_mir_rounds_set);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
    TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
}

static void test_a_backtracking_dive_reaches_the_same_optimum(void)
{
    const int64_t times[3] = { 0, 1, 1000 };
    for (int arm = 0; arm < 3; arm++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive(m, true));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_backtrack(m, times[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_dive_backtrack_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0)
                nodes1 = rep.nodes;
            else
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    for (int arm = 0; arm < 2; arm++) {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_backtrack(m, arm * 1000));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 2));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_TRUE(rep.bound <= 24.8 + 1e-9 && rep.bound >= 23.0 - 1e-9);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_backtrack(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_dive_backtrack_set);
        jaos_model_free(m);
    }
}

static void test_mir_cuts_at_the_nodes_keep_the_optimum(void)
{
    int64_t cuts_off = 0, cuts_on = 0;
    for (int on = 0; on < 2; on++) {
        jaos_model *m = halved_row();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 100));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_cut_cap(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, on));
        TEST_ASSERT_TRUE(m->cfg.mip_node_mir_set);
        TEST_ASSERT_EQUAL_INT(on == 1, m->cfg.mip_node_mir);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (on == 0)
            cuts_off = rep.cuts;
        else
            cuts_on = rep.cuts;
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(cuts_on >= cuts_off);
    double x1[5], x2[5];
    int64_t nodes1 = 0, cuts1 = 0;
    for (int pass = 0; pass < 2; pass++) {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 100));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (pass == 0) {
            nodes1 = rep.nodes;
            cuts1 = rep.cuts;
        } else {
            TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
            TEST_ASSERT_EQUAL_INT64(cuts1, rep.cuts);
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_node_mir_set);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
    TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
}

static void test_a_dive_bounded_by_the_gap_reaches_the_same_optimum(void)
{
    const double frac[3] = { 0.01, 1.0, 0.01 };
    const int64_t count[3] = { 0, 0, 2 };
    for (int arm = 0; arm < 3; arm++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive(m, true));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_backtrack(m, count[arm]));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_gap(m, frac[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_dive_gap_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0)
                nodes1 = rep.nodes;
            else
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }

    int64_t canary[2] = { 0, 0 };
    for (int arm = 0; arm < 2; arm++) {
        jaos_model *c = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(c, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive(c, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_backtrack(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_fix(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_mip_dive_gap(c, arm == 0 ? 1e-12 : 1e12));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(c));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(c));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(c, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(c, &rep));
        canary[arm] = rep.nodes;
        jaos_model_free(c);
    }
    TEST_ASSERT_TRUE(canary[0] != canary[1]);

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_dive_gap(m, NAN));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_dive_gap(m, INFINITY));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_dive_gap(m, -INFINITY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_gap(m, -1.0));
    TEST_ASSERT_FALSE(m->cfg.mip_dive_gap_set);
    jaos_model_free(m);
}

static jaos_model *aggregate_pair(void)
{
    const double cost[3] = { 3.0, 2.0, 0.0 };
    const double cl[3] = { 0, 0, 0 }, cu[3] = { 3.0, 3.0, 10.0 };
    const double rl[3] = { -INFINITY, -INFINITY, -INFINITY };
    const double ru[3] = { 0.0, 3.0, 4.0 };

    const int64_t as[4] = { 0, 2, 4, 6 };
    const int64_t ai[6] = { 0, 2, 1, 2, 0, 1 };
    const double av[6] = { 2.0, 1.0, 2.0, 1.0, -1.0, 1.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 3, 3, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     6, as, ai, av));
    for (int64_t j = 0; j < 2; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    return m;
}

static void test_an_aggregated_mir_cut_closes_what_one_row_leaves(void)
{
    int64_t nodes[2] = { 0, 0 }, cuts[2] = { 0, 0 };
    for (int arm = 0; arm < 2; arm++) {
        double x1[3], x2[3];
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = aggregate_pair();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 4));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_aggregate(m, arm));
            TEST_ASSERT_TRUE(m->cfg.mip_mir_aggregate_set);
            TEST_ASSERT_EQUAL_INT64(arm, m->cfg.mip_mir_aggregate);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                nodes[arm] = rep.nodes;
                cuts[arm] = rep.cuts;
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes[arm], rep.nodes);
                TEST_ASSERT_EQUAL_INT64(cuts[arm], rep.cuts);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    TEST_ASSERT_EQUAL_INT64(0, cuts[0]);
    TEST_ASSERT_TRUE(nodes[0] > 1);
    TEST_ASSERT_TRUE(cuts[1] >= 1);
    TEST_ASSERT_EQUAL_INT64(1, nodes[1]);

    jaos_model *m = aggregate_pair();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_aggregate(m, 3));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(0, rep.cuts);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_aggregate(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_mir_aggregate_set);
    jaos_model_free(m);
}

static void test_the_dive_heuristic_finds_the_first_incumbent(void)
{
    const int64_t solves[3] = { 0, 1, 5 };
    int64_t first[3] = { 0, 0, 0 }, points[3] = { 0, 0, 0 };
    for (int arm = 0; arm < 3; arm++) {
        double x1[2], x2[2];
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = neighbour_model();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_set_mip_dive_heuristic(m, solves[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_dive_heuristic_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                first[arm] = rep.first_incumbent_node;
                points[arm] = rep.heuristic_points;
            } else {
                TEST_ASSERT_EQUAL_INT64(first[arm], rep.first_incumbent_node);
                TEST_ASSERT_EQUAL_INT64(points[arm], rep.heuristic_points);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 2.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    TEST_ASSERT_EQUAL_INT64(0, points[0]);
    TEST_ASSERT_TRUE(first[0] > 1);
    TEST_ASSERT_EQUAL_INT64(points[1], points[0]);
    TEST_ASSERT_EQUAL_INT64(1, points[2]);
    TEST_ASSERT_EQUAL_INT64(1, first[2]);

    jaos_model *m = knapsack5();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 20));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_dive_heuristic_set);
    jaos_model_free(m);
}

static void test_the_dive_heuristic_runs_below_the_root(void)
{
    const int64_t depth[3] = { 0, 1, 20 };
    int64_t solves[3] = { 0, 0, 0 };
    for (int arm = 0; arm < 3; arm++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 20));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_set_mip_dive_heuristic_depth(m, depth[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_dive_heuristic_depth_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr,
                              nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                nodes1 = rep.nodes;
                solves[arm] = rep.lp_solves;
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(solves[arm], rep.lp_solves);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }

    TEST_ASSERT_TRUE(solves[2] > solves[0]);

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic_depth(m, 3));
    TEST_ASSERT_TRUE(m->cfg.mip_dive_heuristic_depth_set);
    TEST_ASSERT_EQUAL_INT64(3, m->cfg.mip_dive_heuristic_depth);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic_depth(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_dive_heuristic_depth_set);
    jaos_model_free(m);
}

static void test_rins_searches_the_incumbents_neighbourhood(void)
{
    const int64_t budget[2] = { 0, 30 };
    int64_t solves[2] = { 0, 0 };
    for (int arm = 0; arm < 2; arm++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rins(m, budget[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_rins_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr,
                              nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                nodes1 = rep.nodes;
                solves[arm] = rep.lp_solves;
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(solves[arm], rep.lp_solves);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }

    TEST_ASSERT_TRUE(solves[1] > solves[0]);

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rins(m, 5));
    TEST_ASSERT_TRUE(m->cfg.mip_rins_set);
    TEST_ASSERT_EQUAL_INT64(5, m->cfg.mip_rins);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rins(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_rins_set);
    jaos_model_free(m);
}

static uint64_t cover_draw(uint64_t *s)
{
    *s = *s * 6364136223846793005ull + 1442695040888963407ull;
    return *s >> 33;
}

static jaos_model *binary_cover(void)
{
    enum { NC = 200, NR = 100, PER = 20, NZ = NR * PER };
    static double c[NC], cl[NC], cu[NC], rl[NR], ru[NR], v[NZ];
    static int64_t start[NC + 1], index[NZ], rowof[NZ], colof[NZ];
    static double val[NZ];
    uint64_t s = 12345;
    int64_t nz = 0;
    memset(start, 0, sizeof start);
    for (int64_t i = 0; i < NR; i++) {
        double tot = 0.0;
        for (int64_t k = 0; k < PER; k++) {
            const int64_t j = k * (NC / PER) +
                              (int64_t)(cover_draw(&s) % (NC / PER));
            const double w = 1.0 + (double)(cover_draw(&s) % 100);
            rowof[nz] = i;
            colof[nz] = j;
            val[nz] = w;
            nz++;
            start[j + 1]++;
            tot += w;
        }
        rl[i] = floor(tot / 3.0);
        ru[i] = INFINITY;
    }
    for (int64_t j = 0; j < NC; j++) {
        c[j] = 1.0 + (double)(cover_draw(&s) % 100);
        cl[j] = 0.0;
        cu[j] = 1.0;
        start[j + 1] += start[j];
    }
    int64_t fill[NC];
    memcpy(fill, start, sizeof fill);
    for (int64_t k = 0; k < nz; k++) {
        index[fill[colof[k]]] = rowof[k];
        v[fill[colof[k]]] = val[k];
        fill[colof[k]]++;
    }
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, NC, NR, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, nz,
                     start, index, v));
    for (int64_t j = 0; j < NC; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
    return m;
}

static void test_a_time_limit_stops_the_root_between_its_solves(void)
{
    jaos_model *m = binary_cover();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
    jaos_mip_report full;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &full));
    const double whole = jaos_solve_time(m);
    jaos_model_free(m);
    TEST_ASSERT_TRUE(full.lp_solves > 20);

    m = binary_cover();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_time_limit(m, whole / 5.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_TIME_LIMIT, jaos_status_of(m));
    jaos_mip_report cut;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &cut));
    TEST_ASSERT_TRUE(cut.lp_solves < full.lp_solves);
    TEST_ASSERT_TRUE(jaos_solve_time(m) < 0.6 * whole);
    jaos_model_free(m);
}

static void test_a_spent_time_limit_stops_the_tree_before_its_root(void)
{
    jaos_model *m = binary_cover();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
    const int64_t whole = jaos_work_units(m);
    jaos_model_free(m);

    m = binary_cover();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_time_limit(m, DBL_MIN));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_TIME_LIMIT, jaos_status_of(m));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(0, rep.nodes);
    TEST_ASSERT_EQUAL_INT64(0, rep.lp_solves);
    TEST_ASSERT_EQUAL_INT64(0, rep.symmetry_generators);
    TEST_ASSERT_FALSE(rep.has_incumbent);
    TEST_ASSERT_TRUE(isinf(rep.bound) && rep.bound < 0.0);
    TEST_ASSERT_EQUAL_INT64(0, jaos_iterations(m));
    TEST_ASSERT_TRUE(jaos_work_units(m) < whole);
    jaos_model_free(m);
}

typedef struct {
    jaos_solve_status status;
    int64_t work, iters;
    jaos_mip_report rep;
    double x[256];
} far_run;

static void far_solve(jaos_model *(*make)(void), double limit, far_run *out)
{
    jaos_model *m = make();
    if (limit > 0.0)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_time_limit(m, limit));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    memset(out, 0, sizeof *out);
    out->status = jaos_status_of(m);
    out->work = jaos_work_units(m);
    out->iters = jaos_iterations(m);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &out->rep));
    TEST_ASSERT_TRUE(jaos_num_col(m) <= 256);
    if (out->rep.has_incumbent)
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_mip_incumbent(m, out->x, &out->rep.incumbent));
    jaos_model_free(m);
}

static void test_a_time_limit_never_reached_leaves_the_tree_as_it_was(void)
{
    jaos_model *(*const make[2])(void) = {pass_through_path, binary_cover};
    const jaos_solve_status want[2] = {JAOS_SOLVE_OPTIMAL,
                                       JAOS_SOLVE_NODE_LIMIT};
    const double now = jaos_clock();
    const double limits[2] = {1e6, now > 120.0 ? now / 2.0 : 60.0};
    for (int k = 0; k < 2; k++) {
        far_run plain, timed;
        far_solve(make[k], 0.0, &plain);
        TEST_ASSERT_EQUAL_INT(want[k], plain.status);
        for (int t = 0; t < 2; t++) {
            far_solve(make[k], limits[t], &timed);
            TEST_ASSERT_EQUAL_INT(plain.status, timed.status);
            TEST_ASSERT_EQUAL(plain.rep.has_incumbent, timed.rep.has_incumbent);
            TEST_ASSERT_EQUAL_INT64(plain.work, timed.work);
            TEST_ASSERT_EQUAL_INT64(plain.iters, timed.iters);
            TEST_ASSERT_EQUAL_INT64(plain.rep.nodes, timed.rep.nodes);
            TEST_ASSERT_EQUAL_INT64(plain.rep.lp_solves, timed.rep.lp_solves);
            TEST_ASSERT_EQUAL_INT64(plain.rep.cuts, timed.rep.cuts);
            TEST_ASSERT_EQUAL_INT64(plain.rep.fixed_cols, timed.rep.fixed_cols);
            TEST_ASSERT_EQUAL_MEMORY(&plain.rep.bound, &timed.rep.bound,
                                     sizeof plain.rep.bound);
            TEST_ASSERT_EQUAL_MEMORY(&plain.rep.incumbent, &timed.rep.incumbent,
                                     sizeof plain.rep.incumbent);
            TEST_ASSERT_EQUAL_MEMORY(plain.x, timed.x, sizeof plain.x);
        }
    }
}

static jaos_model *identical_bins(void)
{
    enum { K = 30, B = 30, NC = K * B, NR = K + B, NZ = 2 * NC };
    static double c[NC], cl[NC], cu[NC], rl[NR], ru[NR], v[NZ];
    static int64_t start[NC + 1], index[NZ];
    for (int64_t i = 0; i < K; i++)
        for (int64_t b = 0; b < B; b++) {
            const int64_t j = i * B + b;
            c[j] = 1.0;
            cl[j] = 0.0;
            cu[j] = 1.0;
            start[j] = 2 * j;
            index[2 * j] = i;
            index[2 * j + 1] = K + b;
            v[2 * j] = v[2 * j + 1] = 1.0;
        }
    start[NC] = NZ;
    for (int64_t i = 0; i < K; i++)
        rl[i] = ru[i] = 1.0;
    for (int64_t b = 0; b < B; b++) {
        rl[K + b] = -INFINITY;
        ru[K + b] = 2.0;
    }
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, NC, NR, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, NZ,
                     start, index, v));
    for (int64_t j = 0; j < NC; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_threads(m, 1));
    return m;
}

static void test_a_work_limit_holds_through_the_symmetry_search(void)
{
    jaos_model *m = identical_bins();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    const int64_t whole = jaos_work_units(m);
    const int64_t size = jaos_num_nz(m) + jaos_num_col(m) + jaos_num_row(m);
    jaos_model_free(m);
    TEST_ASSERT_TRUE(whole > 100 * size);

    const int64_t limits[3] = { 1, 10 * size, 30 * size };
    for (int k = 0; k < 3; k++) {
        m = identical_bins();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_work_limit(m, limits[k]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_WORK_LIMIT, jaos_status_of(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_EQUAL_INT64(0, rep.nodes);
        TEST_ASSERT_TRUE(jaos_work_units(m) >= limits[k]);
        TEST_ASSERT_TRUE(jaos_work_units(m) <= limits[k] + 2 * size);
        jaos_model_free(m);
    }
}

static void test_local_branching_searches_the_incumbents_neighbourhood(void)
{
    const int64_t size[2] = { 0, 3 };
    int64_t work[2] = { 0, 0 };
    for (int arm = 0; arm < 2; arm++) {
        double x1[5], x2[5];
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jaos_set_mip_local_branching(m, size[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_local_branching_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr,
                              nullptr));
            if (pass == 0)
                work[arm] = jaos_work_units(m);
            else
                TEST_ASSERT_EQUAL_INT64(work[arm], jaos_work_units(m));
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }

    TEST_ASSERT_TRUE(work[1] > work[0]);

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_local_branching(m, 5));
    TEST_ASSERT_TRUE(m->cfg.mip_local_branching_set);
    TEST_ASSERT_EQUAL_INT64(5, m->cfg.mip_local_branching);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_local_branching(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_local_branching_set);
    jaos_model_free(m);
}

static void test_estimate_order_keeps_the_optimum_and_repeats(void)
{
    for (int64_t rule = 0; rule < 2; rule++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0, work1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_select(m, rule));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr,
                              nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                nodes1 = rep.nodes;
                work1 = jaos_work_units(m);
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(work1, jaos_work_units(m));
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_node_select(m, 2));
    TEST_ASSERT_NOT_NULL(strstr(jaos_model_error(m), "node selection rule"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_select(m, 1));
    TEST_ASSERT_TRUE(m->cfg.mip_node_select_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_select(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_node_select_set);
    jaos_model_free(m);
}

static void test_a_restart_keeps_the_optimum_and_repeats(void)
{
    for (int on = 0; on < 2; on++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0, work1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_restart(m, on));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr,
                              nullptr));
            TEST_ASSERT_EQUAL_DOUBLE(0.0, m->col_lower[0]);
            TEST_ASSERT_EQUAL_DOUBLE(1.0, m->col_upper[0]);
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                nodes1 = rep.nodes;
                work1 = jaos_work_units(m);
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(work1, jaos_work_units(m));
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_restart(m, 1));
    TEST_ASSERT_TRUE(m->cfg.mip_restart_set && m->cfg.mip_restart);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_restart(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_restart_set);
    jaos_model_free(m);
}

static jaos_model *overflowing_down_branch(double gap)
{
    const double cost[2] = { -1.0, 1.2 };
    const double cl[2] = { -3.0, 0.0 }, cu[2] = { 4.0, INFINITY };
    const double rl[2] = { 1.5, -INFINITY }, ru[2] = { INFINITY, INFINITY };
    const int64_t as[3] = { 0, 2, 3 }, ai[3] = { 0, 1, 0 };
    const double av[3] = { -1.0, 1e308, 1.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 2, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     3, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_gap(m, gap));
    return m;
}

static void test_a_node_whose_relaxation_fails_is_set_aside(void)
{
    jaos_model *m = overflowing_down_branch(0.05);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_mip_report r;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &r));
    TEST_ASSERT_EQUAL_INT64(3, r.nodes);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.6, r.incumbent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.6, r.bound);
    jaos_model_free(m);

    m = overflowing_down_branch(1e-6);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NUMERICAL_ERROR, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &r));
    TEST_ASSERT_EQUAL_INT64(3, r.nodes);
    TEST_ASSERT_TRUE(r.has_incumbent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.6, r.incumbent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.5, r.bound);
    TEST_ASSERT_NOT_NULL(strstr(jaos_model_error(m), "node 2: "));
    jaos_model_free(m);
}

static jaos_model *two_knapsacks(void)
{
    double cost[20], cl[20], cu[20], av[40];
    int64_t as[21], ai[40];
    for (int64_t j = 0; j < 20; j++) {
        cost[j] = (double)(23 + (j * 37) % 29);
        cl[j] = 0.0;
        cu[j] = 1.0;
        as[j] = 2 * j;
        for (int64_t r = 0; r < 2; r++) {
            ai[2 * j + r] = r;
            av[2 * j + r] = (double)(11 + (j * (53 + 17 * r)) % 31);
        }
    }
    as[20] = 40;
    const double rl[2] = { -INFINITY, -INFINITY }, ru[2] = { 150.0, 150.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 20, 2, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     40, as, ai, av));
    for (int64_t j = 0; j < 20; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    return m;
}

static char g_rounds[1024];
static void capture_rounds(void *user, jaos_log_level level, const char *line)
{
    (void)level; (void)user;
    if (strstr(line, "rounds of up to") != nullptr)
        snprintf(g_rounds, sizeof g_rounds, "%s", line);
}

typedef struct {
    int64_t rounds, nodes, closed, closed_work, caught, again;
} round_counts;

static round_counts rounds_read(void)
{
    round_counts c = {0};
    long long n[7] = {0};
    if (sscanf(g_rounds,
               "branch and bound: %lld rounds of up to %lld nodes took %lld "
               "nodes; %lld closed after their lane by a newer incumbent, "
               "with %lld work units in them; a position caught up with the "
               "permanent rows %lld times, and %lld nodes",
               &n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &n[6]) == 7)
        c = (round_counts){ n[0], n[2], n[3], n[4], n[5], n[6] };
    return c;
}

typedef struct {
    double obj;
    double x[64];
    int64_t nodes, solves, work;
    jaos_solve_status status;
    double bound;
    round_counts rc;
} tree_run;

static tree_run tree_take(jaos_model *m, int64_t batch, int64_t threads)
{
    tree_run t = {0};
    TEST_ASSERT_TRUE(jaos_num_col(m) <= 64);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tree_batch(m, batch));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_threads(m, threads));
    m->cfg.probe_lane_work = 1;
    g_rounds[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_set_log_callback(m, capture_rounds, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    t.status = jaos_status_of(m);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    t.nodes = rep.nodes;
    t.solves = rep.lp_solves;
    t.bound = rep.bound;
    t.work = jaos_work_units(m);
    if (t.status == JAOS_SOLVE_OPTIMAL) {
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &t.obj));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, t.x, nullptr, nullptr, nullptr));
    } else if (rep.has_incumbent) {
        t.obj = rep.incumbent;
    }
    t.rc = rounds_read();
    return t;
}

static void tree_same(const tree_run *a, const tree_run *b, int64_t nc)
{
    TEST_ASSERT_EQUAL_INT(a->status, b->status);
    TEST_ASSERT_EQUAL_MEMORY(&a->obj, &b->obj, sizeof a->obj);
    TEST_ASSERT_EQUAL_MEMORY(&a->bound, &b->bound, sizeof a->bound);
    TEST_ASSERT_EQUAL_INT64(a->nodes, b->nodes);
    TEST_ASSERT_EQUAL_INT64(a->solves, b->solves);
    TEST_ASSERT_EQUAL_INT64(a->work, b->work);
    TEST_ASSERT_EQUAL_MEMORY(a->x, b->x, (size_t)nc * sizeof *a->x);
    TEST_ASSERT_EQUAL_MEMORY(&a->rc, &b->rc, sizeof a->rc);
}

static void test_a_round_of_nodes_is_the_same_on_any_thread_count(void)
{
    double best = 0.0;
    for (int64_t batch = 1; batch <= 8; batch += 7) {
        tree_run ref = {0};
        for (int64_t threads = 1; threads <= 3; threads++) {
            jaos_model *m = two_knapsacks();
            const tree_run t = tree_take(m, batch, threads);
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, t.status);
            if (batch == 1 && threads == 1)
                best = t.obj;
            else
                TEST_ASSERT_DOUBLE_WITHIN(1e-9, best, t.obj);
            if (batch > 1) {
                TEST_ASSERT_TRUE(t.nodes > batch);
                TEST_ASSERT_TRUE(t.rc.rounds > 0);
                TEST_ASSERT_TRUE(t.rc.nodes >= t.nodes / 2);
                TEST_ASSERT_TRUE(t.solves > t.nodes);
            } else {
                TEST_ASSERT_EQUAL_INT64(0, t.rc.rounds);
            }
            if (threads == 1)
                ref = t;
            else
                tree_same(&ref, &t, 20);
            jaos_model_free(m);
        }
    }
}

static void test_a_tree_of_dear_nodes_turns_to_rounds(void)
{
    tree_run ref = {0};
    for (int64_t threads = 1; threads <= 8; threads += threads == 1 ? 2 : 5) {
        jaos_model *m = two_knapsacks();
        m->cfg.round_trial_work = 1;
        const tree_run t = tree_take(m, 0, threads);
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, t.status);
        TEST_ASSERT_TRUE(t.rc.rounds > 0);
        TEST_ASSERT_TRUE(t.rc.nodes > t.rc.rounds);
        TEST_ASSERT_TRUE(t.rc.nodes <= 4 * t.rc.rounds);
        TEST_ASSERT_TRUE(t.rc.nodes + 20 <= t.nodes);
        if (threads == 1)
            ref = t;
        else
            tree_same(&ref, &t, 20);
        jaos_model_free(m);
    }
    jaos_model *cheap = two_knapsacks(), *one = two_knapsacks();
    const tree_run a = tree_take(cheap, 0, 1), b = tree_take(one, 1, 1);
    TEST_ASSERT_EQUAL_INT64(0, a.rc.rounds);
    tree_same(&a, &b, 20);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, a.obj, ref.obj);
    jaos_model_free(cheap);
    jaos_model_free(one);
}

static jaos_model *split_market(void)
{
    constexpr int64_t N = 18;
    constexpr int64_t M = 2;
    double cost[N], cl[N], cu[N], av[M * N], rl[M] = {0.0}, ru[M] = {0.0};
    int64_t as[N + 1], ai[M * N], nz = 0;
    for (int64_t j = 0; j < N; j++) {
        cost[j] = (double)(1 + (j * 29) % 13);
        cl[j] = 0.0;
        cu[j] = 1.0;
        as[j] = nz;
        for (int64_t i = 0; i < M; i++) {
            const double a = (double)(1 + (j * 37 + i * 53 + j * j * 11) % 47);
            ai[nz] = i;
            av[nz++] = a;
            if (j % 3 != 1) {
                rl[i] += a;
                ru[i] += a;
            }
        }
    }
    as[N] = nz;
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, M, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     nz, as, ai, av));
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_fix(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_conflicts(m, 1));
    return m;
}

static void test_conflicts_found_mid_round_reach_the_later_positions(void)
{
    jaos_model *m = split_market();
    const tree_run one = tree_take(m, 1, 1);
    jaos_model_free(m);
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, one.status);
    tree_run ref = {0};
    for (int64_t threads = 1; threads <= 3; threads++) {
        m = split_market();
        const tree_run t = tree_take(m, 8, threads);
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, t.status);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, one.obj, t.obj);
        TEST_ASSERT_TRUE(t.rc.rounds > 0);
        TEST_ASSERT_TRUE(t.rc.caught > 0);
        if (threads == 1)
            ref = t;
        else
            tree_same(&ref, &t, 18);
        jaos_model_free(m);
    }
}

typedef struct {
    int64_t cap;
    bool added;
    int calls;
} lazy_cap;

static jaos_callback_action lazy_count(jaos_node *ev, void *user)
{
    lazy_cap *s = user;
    s->calls++;
    double sum = 0.0;
    for (int64_t j = 0; j < ev->num_col; j++)
        sum += ev->col_value[j];
    if ((ev->integral && sum > (double)s->cap + 0.5) ||
        (!s->added && ev->node >= 2)) {
        int64_t idx[20];
        double val[20];
        for (int64_t j = 0; j < 20; j++) {
            idx[j] = j;
            val[j] = 1.0;
        }
        if (jaos_node_add_row(ev, 20, idx, val, -INFINITY, (double)s->cap) ==
            JAOS_OK)
            s->added = true;
    }
    return JAOS_CALLBACK_CONTINUE;
}

static jaos_model *knapsacks_without_points(void)
{
    jaos_model *m = two_knapsacks();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    return m;
}

static void test_a_lazy_row_added_mid_round_holds_at_the_later_nodes(void)
{
    jaos_model *m = knapsacks_without_points();
    {
        int64_t idx[20];
        double val[20];
        for (int64_t j = 0; j < 20; j++) {
            idx[j] = j;
            val[j] = 1.0;
        }
        const int64_t st[2] = {0, 20};
        const double lo = -INFINITY, up = 5.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_add_rows(m, 1, &lo, &up, 20, st, idx, val));
    }
    const tree_run plain = tree_take(m, 1, 1);
    jaos_model_free(m);
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, plain.status);
    tree_run ref = {0};
    for (int64_t threads = 1; threads <= 3; threads++) {
        lazy_cap seen = { .cap = 5 };
        m = knapsacks_without_points();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_node_callback(m, lazy_count, &seen));
        const tree_run t = tree_take(m, 8, threads);
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, t.status);
        TEST_ASSERT_TRUE(seen.added);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, plain.obj, t.obj);
        double sum = 0.0;
        for (int64_t j = 0; j < 20; j++)
            sum += t.x[j];
        TEST_ASSERT_TRUE(sum <= 5.0 + 1e-9);
        TEST_ASSERT_TRUE(t.rc.rounds > 0);
        TEST_ASSERT_TRUE(t.rc.again > 0);
        if (threads == 1)
            ref = t;
        else
            tree_same(&ref, &t, 20);
        jaos_model_free(m);
    }
}

static void test_a_callback_row_against_a_root_heuristics_point_keeps_the_answer(void)
{
    jaos_model *m = knapsacks_without_points();
    {
        int64_t idx[20];
        double val[20];
        for (int64_t j = 0; j < 20; j++) {
            idx[j] = j;
            val[j] = 1.0;
        }
        const int64_t st[2] = {0, 20};
        const double lo = -INFINITY, up = 5.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_add_rows(m, 1, &lo, &up, 20, st, idx, val));
    }
    const tree_run plain = tree_take(m, 1, 1);
    jaos_model_free(m);
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, plain.status);
    for (int variant = 0; variant < 4; variant++) {
        for (int64_t batch = 1; batch <= 8; batch += 7) {
            lazy_cap seen = { .cap = 5 };
            m = two_knapsacks();
            if (variant == 0)
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
            if (variant == 1)
                TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                      jaos_set_mip_dive_heuristic(m, 0));
            if (variant == 3)
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, true));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jaos_set_node_callback(m, lazy_count, &seen));
            const tree_run t = tree_take(m, batch, batch == 1 ? 1 : 3);
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, t.status);
            TEST_ASSERT_TRUE(seen.added);
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, plain.obj, t.obj);
            double sum = 0.0;
            for (int64_t j = 0; j < 20; j++)
                sum += t.x[j];
            TEST_ASSERT_TRUE(sum <= 5.0 + 1e-9);
            jaos_model_free(m);
        }
    }
}

static void test_a_work_limit_stops_a_round_with_its_bound(void)
{
    jaos_model *m = two_knapsacks();
    const tree_run full = tree_take(m, 8, 1);
    jaos_model_free(m);
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, full.status);
    tree_run ref = {0};
    for (int64_t threads = 1; threads <= 3; threads += 2) {
        m = two_knapsacks();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_work_limit(m, full.work / 2));
        const tree_run t = tree_take(m, 8, threads);
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_WORK_LIMIT, t.status);
        TEST_ASSERT_TRUE(t.bound >= full.obj - 1e-9);
        TEST_ASSERT_TRUE(t.nodes < full.nodes);
        TEST_ASSERT_TRUE(t.rc.rounds > 0);
        if (threads == 1)
            ref = t;
        else
            tree_same(&ref, &t, 20);
        jaos_model_free(m);
    }
}

static void test_strong_branching_on_threads_keeps_the_tree(void)
{
    for (int shape = 0; shape < 2; shape++) {
        double xref[PROBE_NC], objref = 0.0;
        int64_t nodes_ref = 0, work_ref = 0, solves_ref = 0;
        for (int64_t threads = 1; threads <= 3; threads += 2) {
            jaos_model *m = shape == 0 ? two_knapsacks() : probe_lp();
            const int64_t nc = jaos_num_col(m);
            for (int64_t j = 0; shape == 1 && j < nc; j++)
                TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                      jaos_set_col_integer(m, j, true));
            m->cfg.probe_lane_work = 1;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_threads(m, threads));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0, x[PROBE_NC];
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, x, nullptr, nullptr, nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            TEST_ASSERT_TRUE(rep.lp_solves > rep.nodes);
            if (threads == 1) {
                memcpy(xref, x, (size_t)nc * sizeof *x);
                objref = obj;
                nodes_ref = rep.nodes;
                solves_ref = rep.lp_solves;
                work_ref = jaos_work_units(m);
            } else {
                TEST_ASSERT_EQUAL_MEMORY(&objref, &obj, sizeof obj);
                TEST_ASSERT_EQUAL_INT64(nodes_ref, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(solves_ref, rep.lp_solves);
                TEST_ASSERT_EQUAL_INT64(work_ref, jaos_work_units(m));
                TEST_ASSERT_EQUAL_MEMORY(xref, x, (size_t)nc * sizeof *x);
            }
            jaos_model_free(m);
        }
    }
}

static thread_local int this_thread;

typedef struct {
    const int *caller;
    int64_t calls, elsewhere;
} thread_watch;

static jaos_callback_action watch_thread(const jaos_progress *p, void *user)
{
    (void)p;
    thread_watch *w = user;
    w->calls++;
    if (&this_thread != w->caller)
        w->elsewhere++;
    return JAOS_CALLBACK_CONTINUE;
}

static long long g_beside;
static void capture_beside(void *user, jaos_log_level level, const char *line)
{
    (void)level; (void)user;
    long long n = 0;
    if (sscanf(line, "branch and bound: %lld sub-MIPs ran beside", &n) == 1)
        g_beside = n;
}

static long long g_lane_cuts;

static void capture_lane_cuts(void *user, jaos_log_level level,
                              const char *line)
{
    (void)level; (void)user;
    long long n = 0;
    if (sscanf(line, "branch and bound: %lld node cuts were found on", &n) == 1)
        g_lane_cuts = n;
}

static jaos_model *lane_cut_model(void)
{
    enum { NC = 30, NR = 12 };
    double cost[NC], cl[NC], cu[NC], av[NR * NC], rl[NR], ru[NR] = {0.0};
    int64_t as[NC + 1], ai[NR * NC], nz = 0;
    uint64_t s = 20261223u;
    for (int64_t j = 0; j < NC; j++) {
        s = s * 6364136223846793005u + 1442695040888963407u;
        cost[j] = -(double)(20 + (s >> 33) % 41);
        cl[j] = 0.0;
        cu[j] = 1.0;
        as[j] = nz;
        for (int64_t i = 0; i < NR; i++) {
            s = s * 6364136223846793005u + 1442695040888963407u;
            if ((s >> 40) % 3 == 0)
                continue;
            ai[nz] = i;
            av[nz] = (double)(5 + (s >> 33) % 60);
            ru[i] += av[nz++];
        }
    }
    as[NC] = nz;
    for (int64_t i = 0; i < NR; i++) {
        rl[i] = -INFINITY;
        ru[i] = floor(0.4 * ru[i]);
    }
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, NC, NR, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     nz, as, ai, av));
    for (int64_t j = 0; j < NC; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    return m;
}

static void test_node_cuts_on_the_lanes_keep_the_tree(void)
{
    jaos_model *one = lane_cut_model();
    double want = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(one));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(one));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(one, &want));
    jaos_model_free(one);
    int64_t work = 0;
    jaos_mip_report first = {0};
    for (int t = 0; t < 4; t++) {
        jaos_model *m = lane_cut_model();
        jaos_mip_report rep;
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tree_batch(m, 8));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_threads(m, 1 + t * t));
        g_lane_cuts = 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_log_callback(m, capture_lane_cuts, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_DOUBLE_WITHIN(1e-6 * (1.0 + fabs(want)), want, obj);
        TEST_ASSERT_TRUE(g_lane_cuts > 0);
        if (t == 0) {
            first = rep;
            work = jaos_work_units(m);
        }
        TEST_ASSERT_EQUAL_INT64(work, jaos_work_units(m));
        TEST_ASSERT_EQUAL_INT64(first.nodes, rep.nodes);
        TEST_ASSERT_EQUAL_MEMORY(&first.bound, &rep.bound, sizeof rep.bound);
        jaos_model_free(m);
    }
}

static void test_sub_mips_beside_the_rounds_keep_the_tree(void)
{
    int64_t work = 0;
    jaos_mip_report first = {0};
    double x[2][64];
    for (int t = 0; t < 4; t++) {
        jaos_model *m = split_market();
        jaos_mip_report rep;
        double obj = 0.0;
        TEST_ASSERT_TRUE(jaos_num_col(m) <= 64);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 600));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tree_batch(m, 8));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_threads(m, 1 + t * t));
        g_beside = 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_log_callback(m, capture_beside, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_TRUE(rep.has_incumbent);
        TEST_ASSERT_TRUE(g_beside > 0);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_incumbent(m, x[t > 0], &obj));
        if (t == 0) {
            first = rep;
            work = jaos_work_units(m);
        }
        TEST_ASSERT_EQUAL_INT64(work, jaos_work_units(m));
        TEST_ASSERT_EQUAL_INT64(first.nodes, rep.nodes);
        TEST_ASSERT_EQUAL_MEMORY(&first.bound, &rep.bound, sizeof rep.bound);
        TEST_ASSERT_EQUAL_MEMORY(&first.incumbent, &rep.incumbent,
                                 sizeof rep.incumbent);
        TEST_ASSERT_EQUAL_MEMORY(x[0], x[t > 0],
                                 (size_t)jaos_num_col(m) * sizeof x[0][0]);
        jaos_model_free(m);
    }
}

static void test_a_tree_whose_bound_stays_does_not_turn_to_rounds(void)
{
    jaos_model *m = market_split(3, 30, 7);
    m->cfg.round_trial_work = 1;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 300));
    const tree_run t = tree_take(m, 0, 3);
    TEST_ASSERT_TRUE(t.nodes >= 300);
    TEST_ASSERT_EQUAL_INT64(0, t.rc.rounds);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 0.0, t.bound);
    jaos_model_free(m);
}

static void test_a_round_calls_progress_only_on_the_calling_thread(void)
{
    int64_t calls[2] = {0, 0}, work[2] = {0, 0};
    for (int t = 0; t < 2; t++) {
        thread_watch w = { .caller = &this_thread };
        jaos_model *m = two_knapsacks();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tree_batch(m, 8));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_threads(m, t == 0 ? 1 : 3));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_progress_callback(m, watch_thread, &w));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT64(0, w.elsewhere);
        calls[t] = w.calls;
        work[t] = jaos_work_units(m);
        jaos_model_free(m);
    }
    TEST_ASSERT_EQUAL_INT64(work[0], work[1]);
    TEST_ASSERT_TRUE(calls[0] > 0);
    TEST_ASSERT_EQUAL_INT64(calls[0], calls[1]);
}

static void test_a_dive_bounded_by_the_degradation_keeps_the_optimum(void)
{
    const double frac[3] = { 0.0, 0.01, 1.0 };
    for (int arm = 0; arm < 3; arm++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive(m, true));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_set_mip_dive_degrade(m, frac[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_dive_degrade_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr,
                              nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0)
                nodes1 = rep.nodes;
            else
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    int64_t canary[2] = { 0, 0 };
    for (int arm = 0; arm < 2; arm++) {
        jaos_model *c = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(c, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(c, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive(c, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_mip_dive_degrade(c, arm == 0 ? 1e-12 : 1e12));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(c));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(c));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(c, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(c, &rep));
        canary[arm] = rep.nodes;
        jaos_model_free(c);
    }
    TEST_ASSERT_TRUE(canary[0] != canary[1]);

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
        jaos_set_mip_dive_degrade(m, NAN));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
        jaos_set_mip_dive_degrade(m, INFINITY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_degrade(m, -1.0));
    TEST_ASSERT_FALSE(m->cfg.mip_dive_degrade_set);
    jaos_model_free(m);
}

static void test_the_root_pump_stops_at_its_share_of_the_root(void)
{
    int64_t work[2] = { 0, 0 };
    const int64_t rounds[2] = { 2000, 4000 };
    for (int k = 0; k < 2; k++) {
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_read_mps(m, "tests/data/mip_noinc_propagate.mps"));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, rounds[k]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
        jaos_mip_report rep = {0};
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_FALSE(rep.has_incumbent);
        work[k] = jaos_work_units(m);
        jaos_model_free(m);
    }
    TEST_ASSERT_EQUAL_INT64(work[0], work[1]);
}

static void test_the_feasibility_pump_finds_a_point_at_the_root(void)
{
    const int64_t rounds[3] = { 0, 5, 20 };
    int64_t first[3] = { 0, 0, 0 };
    for (int arm = 0; arm < 3; arm++) {
        double x1[5], x2[5];
        int64_t nodes1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = knapsack5();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, rounds[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_feaspump_set);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr,
                              nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                nodes1 = rep.nodes;
                first[arm] = rep.first_incumbent_node;
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(first[arm], rep.first_incumbent_node);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }

    TEST_ASSERT_TRUE(first[0] > 1);
    TEST_ASSERT_EQUAL_INT64(1, first[1]);
    TEST_ASSERT_EQUAL_INT64(1, first[2]);

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 7));
    TEST_ASSERT_TRUE(m->cfg.mip_feaspump_set);
    TEST_ASSERT_EQUAL_INT64(7, m->cfg.mip_feaspump);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_feaspump_set);
    jaos_model_free(m);
}

static jaos_model *interior_pair(void)
{
    const double cost[2] = { 1.0, 1.0 };
    const double cl[2] = { 0, 0 }, cu[2] = { 4, 4 };
    const double rl[4] = { 6.0, -INFINITY, -INFINITY, -INFINITY };
    const double ru[4] = { INFINITY, 8.0, 1.0, 1.0 };
    const int64_t as[3] = { 0, 4, 8 };
    const int64_t ai[8] = { 0, 1, 2, 3, 0, 1, 2, 3 };
    const double av[8] = { 4.0, 4.0, 1.0, -1.0, 4.0, 4.0, -1.0, 1.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 4, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     8, as, ai, av));
    for (int64_t j = 0; j < 2; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 20));

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pump_obj(m, 0.0));
    return m;
}

static void test_the_general_pump_reaches_a_general_integer_point(void)
{
    int64_t first[2] = { 0, 0 };
    for (int arm = 0; arm < 2; arm++) {
        double x1[2], x2[2];
        int64_t nodes1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = interior_pair();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pump_general(m, arm));
            TEST_ASSERT_TRUE(m->cfg.mip_pump_general_set);
            TEST_ASSERT_EQUAL_INT(arm == 1, m->cfg.mip_pump_general);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr,
                              nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0) {
                nodes1 = rep.nodes;
                first[arm] = rep.first_incumbent_node;
            } else {
                TEST_ASSERT_EQUAL_INT64(nodes1, rep.nodes);
                TEST_ASSERT_EQUAL_INT64(first[arm], rep.first_incumbent_node);
            }
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(x1[0] == 1.0 && x1[1] == 1.0);
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    TEST_ASSERT_TRUE(first[0] > 1);
    TEST_ASSERT_EQUAL_INT64(1, first[1]);

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pump_general(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_pump_general_set);
    jaos_model_free(m);
}

static jaos_callback_action first_incumbent_objective(const jaos_incumbent *inc,
                                                      void *user)
{
    double *first = user;
    if (isnan(*first))
        *first = inc->objective;
    return JAOS_CALLBACK_CONTINUE;
}

static void test_the_objective_pump_finds_a_better_root_point(void)
{
    const double decay[2] = { 0.0, 0.9 };
    double root[2] = { NAN, NAN };
    for (int arm = 0; arm < 2; arm++) {
        double x1[5], x2[5];
        for (int pass = 0; pass < 2; pass++) {
            const double cost[5] = { 10.0, 13.0, 7.0, 6.0, 4.0 };
            const double cl[5] = { 0, 0, 0, 0, 0 }, cu[5] = { 1, 1, 1, 1, 1 };
            const double rl[1] = { -INFINITY }, ru[1] = { 8.0 };
            const int64_t as[6] = { 0, 1, 2, 3, 4, 5 };
            const int64_t ai[5] = { 0, 0, 0, 0, 0 };
            const double av[5] = { 3.0, 5.0, 2.0, 4.0, 2.0 };
            jaos_model *m = fresh();
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_load_lp(m, 5, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl,
                             ru, 5, as, ai, av));
            for (int64_t j = 0; j < 5; j++)
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 20));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pump_obj(m, decay[arm]));
            TEST_ASSERT_TRUE(m->cfg.mip_pump_obj_set);
            double seen = NAN;
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_set_incumbent_callback(m, first_incumbent_objective,
                                            &seen));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, pass == 0 ? x1 : x2, nullptr, nullptr,
                              nullptr));
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            TEST_ASSERT_EQUAL_INT64(1, rep.first_incumbent_node);
            TEST_ASSERT_FALSE(isnan(seen));
            if (pass == 0)
                root[arm] = seen;
            else
                TEST_ASSERT_TRUE(root[arm] == seen);
            jaos_model_free(m);
        }
        TEST_ASSERT_EQUAL_MEMORY(x1, x2, sizeof x1);
    }
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 10.0, root[0]);
    TEST_ASSERT_TRUE(root[1] > root[0]);

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_pump_obj(m, 1.0));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_pump_obj(m, NAN));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pump_obj(m, 0.5));
    TEST_ASSERT_TRUE(m->cfg.mip_pump_obj_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pump_obj(m, -1.0));
    TEST_ASSERT_FALSE(m->cfg.mip_pump_obj_set);
    jaos_model_free(m);
}

static jaos_model *cycling_pair(void)
{
    const double cost[2] = { 1.0, 1.0 };
    const double cl[2] = { 0, 0 }, cu[2] = { 1, 1 };
    const double rl[1] = { -INFINITY }, ru[1] = { 3.0 };
    const int64_t as[3] = { 0, 1, 2 }, ai[2] = { 0, 0 };
    const double av[2] = { 2.0, 2.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     2, as, ai, av));
    for (int64_t j = 0; j < 2; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    return m;
}

static void test_the_pump_perturbs_a_rounding_that_repeats(void)
{
    const int64_t rounds[3] = { 1, 4, 20 };
    int64_t solves[3] = { 0, 0, 0 };
    for (int arm = 0; arm < 3; arm++) {
        for (int pass = 0; pass < 2; pass++) {
            jaos_model *m = cycling_pair();
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, rounds[arm]));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, obj);
            double x[2];
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, x, nullptr, nullptr, nullptr));

            TEST_ASSERT_TRUE(2.0 * x[0] + 2.0 * x[1] <= 3.0 + 1e-9);
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            if (pass == 0)
                solves[arm] = rep.lp_solves;
            else
                TEST_ASSERT_EQUAL_INT64(solves[arm], rep.lp_solves);
            jaos_model_free(m);
        }
    }

    TEST_ASSERT_TRUE(solves[1] > solves[0]);
    TEST_ASSERT_EQUAL_INT64(solves[1], solves[2]);
}

static jaos_model *propagation_model(void)
{
    const double cost[4] = { 3.0, 2.4, 2.0, 1.0 };
    const double cl[4] = { 0, 0, 0, 0 };
    const double cu[4] = { 10.0, 10.0, 10.0, 10.0 };
    const double rl[2] = { -INFINITY, -INFINITY }, ru[2] = { 3.0, 3.0 };
    const int64_t as[5] = { 0, 2, 4, 5, 6 };
    const int64_t ai[6] = { 0, 1, 0, 1, 0, 0 };
    const double av[6] = { 1.0, 2.0, 1.0, 1.0, 1.0, 1.0 };
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 4, 2, JAOS_MAXIMIZE, 0.0, cost, cl, cu, rl, ru,
                     6, as, ai, av));
    for (int64_t j = 0; j < 4; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    return m;
}

static void test_propagation_tightens_bounds_and_keeps_the_optimum(void)
{
    double obj[3] = { 0.0, 0.0, 0.0 };
    int64_t moved[3] = { -1, -1, -1 };
    double x[3][4];

    for (int arm = 0; arm < 3; arm++) {
        jaos_model *m = propagation_model();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_mip_propagate(m, arm == 0 ? 0 : 4));
        TEST_ASSERT_TRUE(m->cfg.mip_propagate_set);
        if (arm == 2) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_propagate_depth(m, 0));
            TEST_ASSERT_TRUE(m->cfg.mip_propagate_depth_set);
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj[arm]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, x[arm], nullptr, nullptr, nullptr));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        moved[arm] = rep.tightened;
        jaos_model_free(m);
    }

    TEST_ASSERT_EQUAL_INT64(0, moved[0]);
    TEST_ASSERT_TRUE(moved[1] >= 5);
    TEST_ASSERT_EQUAL_INT64(moved[1], moved[2]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 7.4, obj[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 7.4, obj[1]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 7.4, obj[2]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[1][0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[1][1]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[1][2]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, x[1][3]);
}

static void test_propagation_proves_a_row_infeasible(void)
{
    for (int arm = 0; arm < 2; arm++) {
        const double cost[2] = { 1.0, 1.0 }, cl[2] = { 0, 0 };
        const double cu[2] = { 2.0, 2.0 };
        const double rl[1] = { 5.0 }, ru[1] = { INFINITY };
        const int64_t as[3] = { 0, 1, 2 }, ai[2] = { 0, 0 };
        const double av[2] = { 1.0, 1.0 };
        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                         2, as, ai, av));
        for (int64_t j = 0; j < 2; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_mip_propagate(m, arm == 0 ? 0 : 2));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));

        TEST_ASSERT_EQUAL_INT64(arm == 0 ? 1 : 0, rep.lp_solves);
        jaos_model_free(m);
    }
}

static void test_reduced_cost_fixing_keeps_the_optimum(void)
{
    double obj[2] = { 0.0, 0.0 };
    int64_t fixed[2] = { -1, -1 };
    for (int arm = 0; arm < 2; arm++) {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rcfix(m, arm));
        TEST_ASSERT_TRUE(m->cfg.mip_rcfix_set);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj[arm]));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        fixed[arm] = rep.fixed_cols;
        jaos_model_free(m);
    }
    TEST_ASSERT_EQUAL_INT64(0, fixed[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, obj[0], obj[1]);

    jaos_model *m = knapsack();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rcfix(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_rcfix_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_propagate(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_propagate_set);
    char opt[64];
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_get_option(m, "mip_propagate", opt, 64));
    TEST_ASSERT_EQUAL_STRING("-1", opt);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_option(m, "mip_propagate", opt));
    TEST_ASSERT_FALSE(m->cfg.mip_propagate_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_propagate(m, 3));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_get_option(m, "mip_propagate", opt, 64));
    TEST_ASSERT_EQUAL_STRING("3", opt);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_propagate(m, -1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_propagate_depth(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_propagate_depth_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pump_always(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_pump_always_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pump_always(m, 1));
    TEST_ASSERT_TRUE(m->cfg.mip_pump_always_set);
    TEST_ASSERT_TRUE(m->cfg.mip_pump_always);
    jaos_model_free(m);
}

static void test_the_pump_may_run_where_an_incumbent_exists(void)
{
    double obj[2] = { 0.0, 0.0 };
    for (int arm = 0; arm < 2; arm++) {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 20));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_pump_always(m, arm));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj[arm]));
        jaos_model_free(m);
    }
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, obj[0], obj[1]);
}

static void test_a_starting_point_and_a_cutoff(void)
{
    double best = 0.0;
    int64_t plain_nodes = 0;
    {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &best));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        plain_nodes = rep.nodes;
        jaos_model_free(m);
    }

    {
        jaos_model *m = knapsack5();
        const double start[5] = { 1.0, 1.0, 0.0, 0.0, 0.0 };
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, start));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, best, obj);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_EQUAL_INT64(0, rep.first_incumbent_node);
        TEST_ASSERT_TRUE(rep.nodes <= plain_nodes);
        jaos_model_free(m);
    }

    {
        jaos_model *m = knapsack5();
        const double bad[5] = { 9.0, 9.0, 9.0, 9.0, 9.0 };
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, bad));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, best, obj);
        jaos_model_free(m);
    }

    for (int arm = 0; arm < 2; arm++) {
        jaos_model *m = knapsack5();
        const double start[5] = { 1.0, 1.0, 0.0, 0.0, 0.0 };
        if (arm == 1)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, start));

        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cutoff(m, best + 1000.0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
        jaos_model_free(m);
    }

    {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cutoff(m, best - 1.0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, best, obj);
        jaos_model_free(m);
    }

    jaos_model *m = knapsack5();
    const double inf_pt[5] = { 0.0, 0.0, INFINITY, 0.0, 0.0 };
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_mip_start(m, inf_pt));
    TEST_ASSERT_NULL(m->mip_start);
    const double nan_pt[5] = { 0.0, 0.0, NAN, 0.0, 0.0 };
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, nan_pt));
    TEST_ASSERT_NOT_NULL(m->mip_start);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, nullptr));
    const double ok_pt[5] = { 1.0, 0.0, 0.0, 0.0, 0.0 };
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, ok_pt));
    TEST_ASSERT_NOT_NULL(m->mip_start);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, nullptr));
    TEST_ASSERT_NULL(m->mip_start);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_mip_cutoff(m, NAN));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cutoff(m, 3.0));
    TEST_ASSERT_TRUE(m->cfg.mip_cutoff_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cutoff(m, INFINITY));
    TEST_ASSERT_FALSE(m->cfg.mip_cutoff_set);

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, ok_pt));
    jaos_model *c = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &c));
    TEST_ASSERT_NOT_NULL(c->mip_start);
    TEST_ASSERT_TRUE(c->mip_start != m->mip_start);
    TEST_ASSERT_EQUAL_MEMORY(m->mip_start, c->mip_start, sizeof ok_pt);
    jaos_model_free(c);
    jaos_model_free(m);
}

static void test_the_report_says_whether_the_start_was_taken(void)
{
    const double good[5] = { 1.0, 1.0, 0.0, 0.0, 0.0 };
    const double bad[5] = { 9.0, 9.0, 9.0, 9.0, 9.0 };
    const double *starts[3] = { good, bad, nullptr };
    const bool taken[3] = { true, false, false };
    for (int k = 0; k < 3; k++) {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, starts[k]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_EQUAL(taken[k], rep.start_accepted);
        jaos_model_free(m);
    }

    jaos_model *m = knapsack5();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, good));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cutoff(m, 30.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_FALSE_MESSAGE(rep.start_accepted,
        "a start the cutoff already beats is not taken");
    jaos_model_free(m);
}

static void test_a_partial_start_is_completed_over_the_columns_it_leaves(void)
{
    double best = 0.0;
    {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &best));
        jaos_model_free(m);
    }

    {
        jaos_model *m = knapsack5();
        const double part[5] = { 1.0, 1.0, NAN, NAN, NAN };
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, part));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_TRUE(rep.start_accepted);
        TEST_ASSERT_EQUAL_INT64(0, rep.first_incumbent_node);
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, best, obj);
        TEST_ASSERT_NOT_NULL(m->mip_start);
        TEST_ASSERT_TRUE_MESSAGE(isnan(m->mip_start[2]),
            "the solve leaves the caller's start as it was given");
        jaos_model_free(m);
    }

    {
        jaos_model *m = knapsack5();
        const double part[5] = { 1.0, 1.0, 1.0, NAN, NAN };
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, part));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_FALSE_MESSAGE(rep.start_accepted,
            "3 + 5 + 2 is past the row's 8, so no completion exists");
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, best, obj);
        jaos_model_free(m);
    }

    {
        jaos_model *m = knapsack5();
        const double part[5] = { 7.0, NAN, NAN, NAN, NAN };
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, part));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_FALSE_MESSAGE(rep.start_accepted,
            "a given value outside its column's box is no start");
        jaos_model_free(m);
    }
}

static void test_the_objective_the_incumbent_and_the_bound_agree(void)
{
    const double offsets[3] = { 0.0, 100.0, 100.1 };
    for (int k = 0; k < 3; k++) {
        jaos_model *m = wide_model();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_objective_offset(m, offsets[k]));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, inc = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        double x[14];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_incumbent(m, x, &inc));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_TRUE(obj == inc);
        TEST_ASSERT_TRUE(obj == rep.incumbent);
        TEST_ASSERT_TRUE(obj == rep.bound);
        double sol[14];
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, sol, nullptr, nullptr, nullptr));
        TEST_ASSERT_EQUAL_MEMORY(sol, x, sizeof x);
        double px[14], pobj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_solution(m, 0, px, &pobj));
        TEST_ASSERT_EQUAL_MEMORY(x, px, sizeof x);
        TEST_ASSERT_TRUE(pobj == obj);
        jaos_model_free(m);
    }

    jaos_model *m = wide_model();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_objective_offset(m, 100.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 3));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    if (rep.has_incumbent)
        TEST_ASSERT_TRUE_MESSAGE(rep.bound >= rep.incumbent,
            "a maximising tree stopped early never reports a bound below its "
            "incumbent");
    jaos_model_free(m);
}

static void test_a_gap_of_zero_is_zero_and_each_rule_holds_its_own_gap(void)
{
    double best = 0.0;
    {
        jaos_model *m = wide_model();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &best));
        jaos_model_free(m);
    }
    {
        jaos_model *m = wide_model();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_gap(m, 0.0));
        TEST_ASSERT_TRUE(m->cfg.mip_gap_set);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_EQUAL_DOUBLE(best, obj);
        jaos_model_free(m);
    }
    const double gap = 0.2;
    for (int r = 0; r < 2; r++) {
        jaos_model *m = wide_model();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_gap(m, gap));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_mip_gap_rule(m, r == 0 ? JAOS_GAP_SHIFTED
                                            : JAOS_GAP_RELATIVE));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        const double shift = r == 0 ? 1.0 : 0.0;
        TEST_ASSERT_TRUE(best - obj <= gap * (shift + fabs(obj)));
        jaos_model_free(m);
    }
}

static void test_a_starting_point_moves_with_the_columns_it_speaks_for(void)
{
    const double start[5] = { 1.0, 1.0, 0.0, 0.0, 0.0 };

    {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, start));

        const double cost[3] = { 0.0, 0.0, 0.0 };
        const double cl[3] = { 2.0, -INFINITY, -2.0 };
        const double cu[3] = { 5.0, -3.0, 4.0 };
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_add_cols(m, 3, cost, cl, cu, 0, nullptr, nullptr, nullptr));

        for (int64_t j = 0; j < 5; j++)
            TEST_ASSERT_EQUAL_DOUBLE(start[j], m->mip_start[j]);
        TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(2.0, m->mip_start[5],
            "a column that cannot reach zero starts at its lower bound");
        TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(-3.0, m->mip_start[6],
            "a column held below zero starts at its upper bound");
        TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0.0, m->mip_start[7],
            "a box that holds zero starts there");

        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 23.0, obj);
        jaos_model_free(m);
    }

    {
        jaos_model *m = knapsack5();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_start(m, start));
        const int64_t gone[1] = { 0 };
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_delete_cols(m, 1, gone));

        for (int64_t j = 0; j < 4; j++)
            TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(start[j + 1], m->mip_start[j],
                "every surviving column keeps its own value");

        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 21.0, obj);
        jaos_model_free(m);
    }
}

static void test_a_proved_incumbent_publishes_a_basis_of_the_model(void)
{
    for (int cuts = 1; cuts >= 0; cuts--) {
        jaos_model *m = knapsack5();
        if (cuts == 0) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));

        const int64_t nr = jaos_num_row(m), nc = jaos_num_col(m);
        jaos_basis_status *cs = calloc((size_t)(nc + 1), sizeof *cs);
        jaos_basis_status *rs = calloc((size_t)(nr + 1), sizeof *rs);
        TEST_ASSERT_NOT_NULL(cs);
        TEST_ASSERT_NOT_NULL(rs);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_basis(m, cs, rs));
        int64_t basic = 0;
        for (int64_t j = 0; j < nc; j++) basic += cs[j] == JAOS_BASIS_BASIC;
        for (int64_t i = 0; i < nr; i++) basic += rs[i] == JAOS_BASIS_BASIC;
        TEST_ASSERT_EQUAL_INT64(nr, basic);

        jaos_model *c = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &c));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_basis(c, cs, rs));
        jaos_model_free(c);

        free(cs);
        free(rs);
        jaos_model_free(m);
    }
}

static void test_a_semicontinuous_column_in_a_set_can_rest_at_zero(void)
{
    jaos_model *m = nullptr;
    double v = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_read_lp(m, "tests/data/sos_semi.lp"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &v));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, v);
    jaos_model_free(m);
}

static void test_a_semicontinuous_column_rests_at_zero_or_above_its_floor(void)
{
#if defined(JAOS_PRESOLVE_FAULT_OFFBYONE) || defined(JAOS_PRESOLVE_FAULT_WRONGDUAL)
    TEST_IGNORE_MESSAGE("positive test, skipped under either fault build");
#else
    const double cost[] = {1.0, 5.0};
    const double cl[]   = {2.0, 0.0};
    const double cu[]   = {10.0, 1.0};
    const double rl[]   = {1.0};
    const double ru[]   = {INFINITY};
    const int64_t as[]  = {0, 1, 2};
    const int64_t ai[]  = {0, 0};
    const double  av[]  = {1.0, 1.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     2, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_semicontinuous(m, 0, true));

    double obj = 0.0, x[2], y[1];
    jaos_check_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, y, nullptr));
    TEST_ASSERT_TRUE(x[0] == 2.0 && x[1] == 0.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, y, 1e-9, &rep));
    TEST_ASSERT_TRUE(rep.primal_feasible);

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_cost(m, 0, 10.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 5.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, y, nullptr));
    TEST_ASSERT_TRUE(x[0] == 0.0 && x[1] == 1.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, y, 1e-9, &rep));
    TEST_ASSERT_TRUE(rep.primal_feasible);
    TEST_ASSERT_EQUAL_DOUBLE(0.0, rep.max_col_violation);

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(m, 0, 0.0, 10.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_cost(m, 0, 1.0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, obj);

    jaos_model *c = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &c));
    bool semi = false;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_semicontinuous(c, 0, &semi));
    TEST_ASSERT_TRUE(semi);
    jaos_model_free(c);
    jaos_model_free(m);
#endif
}

[[maybe_unused]] static jaos_model *indicator_model(void)
{
    const double cost[] = {-1.0, 3.0};
    const double cl[]   = {0.0, 0.0};
    const double cu[]   = {10.0, 1.0};
    const double rl[]   = {-INFINITY};
    const double ru[]   = {2.0};
    const int64_t as[]  = {0, 1, 1};
    const int64_t ai[]  = {0};
    const double  av[]  = {1.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     1, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    return m;
}

static void test_an_indicator_row_holds_only_while_its_column_says_so(void)
{
#if defined(JAOS_PRESOLVE_FAULT_OFFBYONE) || defined(JAOS_PRESOLVE_FAULT_WRONGDUAL)
    TEST_IGNORE_MESSAGE("positive test, skipped under either fault build");
#else
    jaos_model *m = indicator_model();
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_row_indicator(m, 0, 0, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_row_indicator(m, 0, 1, 2));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_set_row_indicator(m, 3, 1, 1));
    int64_t zc = 5;
    int zv = 5;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_row_indicator(m, 0, &zc, &zv));
    TEST_ASSERT_TRUE(zc == -1 && zv == 0);

    const double want_obj[3] = {-10.0, -7.0, -2.0};
    const double want_x[3] = {10.0, 10.0, 2.0};
    const double want_z[3] = {0.0, 1.0, 0.0};
    for (int pass = 0; pass < 3; pass++) {
        if (pass < 2)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 0, 1, 1 - pass));
        else
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 0, -1, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[2], y[1];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, want_obj[pass], obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, y, nullptr));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, want_x[pass], x[0]);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, want_z[pass], x[1]);
        jaos_check_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, y, 1e-9, &rep));
        TEST_ASSERT_TRUE(rep.primal_feasible);
    }
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 0, 1, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_row_indicator(m, 0, &zc, &zv));
    TEST_ASSERT_TRUE(zc == 1 && zv == 1);
    jaos_model *c = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &c));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_row_indicator(c, 0, &zc, &zv));
    TEST_ASSERT_TRUE(zc == 1 && zv == 1);
    const int64_t del[] = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_delete_cols(c, 1, del));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_row_indicator(c, 0, &zc, &zv));
    TEST_ASSERT_TRUE(zc == 0 && zv == 1);
    jaos_model_free(c);
    jaos_model_free(m);
#endif
}

static void test_probing_fixes_a_binary_that_fits_one_way_only(void)
{
    const double c[3] = {-3.0, -1.0, -1.0};
    const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {1.0, 1.0, 1.0};
    const double rl[3] = {-INFINITY, -INFINITY, 1.0};
    const double ru[3] = {1.0, 1.0, INFINITY};
    const int64_t as[4] = {0, 2, 4, 6}, ai[6] = {0, 1, 0, 2, 1, 2};
    const double av[6] = {1.0, 1.0, 1.0, 1.0, 1.0, 1.0};

    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 3, 3, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     6, as, ai, av));
    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probing(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probing_cap(m, 0.0));
    TEST_ASSERT_TRUE(m->cfg.mip_probing_cap_set);
    TEST_ASSERT_EQUAL_DOUBLE(0.0, m->cfg.mip_probing_cap);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_mip_probing_cap(m, INFINITY));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -2.0, obj);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "probing: 3 of 3 fractional binaries "
                                       "probed, 1 fixed, 0 other bounds "
                                       "implied"));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    double x[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, x[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[1]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[2]);

    TEST_ASSERT_TRUE(m->cfg.mip_tighten_set);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probing(m, 0));
    TEST_ASSERT_TRUE(m->cfg.mip_probing_set);
    TEST_ASSERT_FALSE(m->cfg.mip_probing);
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_NULL(strstr(g_log, "probing:"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -2.0, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probing(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_probing_set);
    jaos_model_free(m);
}

static void test_probing_keeps_a_bound_both_settings_imply(void)
{
    const double c[2] = {-1.0, -1.0};
    const double cl[2] = {0.0, 0.0}, cu[2] = {1.0, 5.0};
    const double rl[2] = {-INFINITY, -INFINITY};
    const double ru[2] = {2.0, 5.0};
    const int64_t as[3] = {0, 2, 4}, ai[4] = {0, 1, 0, 1};
    const double av[4] = {-3.0, 3.0, 1.0, 1.0};

    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 2, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     4, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probing(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probing_cap(m, 0.0));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -3.0, obj);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "probing: 1 of 1 fractional binaries "
                                       "probed, 0 fixed, 1 other bounds "
                                       "implied"));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    jaos_model_free(m);
}

static void test_clique_fixing_at_a_node_shortens_the_tree(void)
{
    const double c[3] = {-4.0, -4.0, -1.0};
    const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {1.0, 1.0, 1.0};
    const double rl[1] = {-INFINITY}, ru[1] = {5.0};
    const int64_t as[4] = {0, 1, 2, 3}, ai[3] = {0, 0, 0};
    const double av[3] = {3.0, 3.0, 2.0};
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        unreduced(m);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 3, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         3, as, ai, av));
        for (int64_t j = 0; j < 3; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_fix(m, on));
        TEST_ASSERT_TRUE(m->cfg.mip_clique_fix_set);
        TEST_ASSERT_EQUAL_INT(on, m->cfg.mip_clique_fix);
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, -5.0, obj);
        if (on) {
            TEST_ASSERT_NOT_NULL(strstr(g_log, "clique table: 1 conflicts over 2 literals"));
            TEST_ASSERT_NULL(strstr(g_log, " 0 columns fixed by cliques"));
        } else {
            TEST_ASSERT_NOT_NULL(strstr(g_log, " 0 columns fixed by cliques"));
        }
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_fix(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_clique_fix_set);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[1] < nodes[0]);
}


static jaos_model *zero_half_model(bool cycle)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    if (cycle) {
        const double c[3] = {-1.0, -1.0, -1.0};
        const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {1.0, 1.0, 1.0};
        const double rl[3] = {-INFINITY, -INFINITY, -INFINITY};
        const double ru[3] = {1.0, 1.0, 1.0};
        const int64_t as[4] = {0, 2, 4, 6}, ai[6] = {0, 2, 0, 1, 1, 2};
        const double av[6] = {1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 3, 3, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         6, as, ai, av));
    } else {
        const double c[3] = {-1.0, -1.0, -1.0};
        const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {1.0, 1.0, 1.0};
        const double rl[1] = {-INFINITY}, ru[1] = {3.0};
        const int64_t as[4] = {0, 1, 2, 3}, ai[3] = {0, 0, 0};
        const double av[3] = {2.0, 2.0, 2.0};
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 3, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         3, as, ai, av));
    }
    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    return m;
}

static void test_zero_half_cuts_close_an_odd_row_and_an_odd_cycle_at_the_root(void)
{
    for (int cycle = 0; cycle < 2; cycle++) {
        int64_t nodes[2] = {0, 0};
        for (int on = 0; on < 2; on++) {
            jaos_model *m = zero_half_model(cycle);
            unreduced(m);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, on ? 1 : 0));
            TEST_ASSERT_TRUE(m->cfg.mip_zero_half_rounds_set);
            g_log[0] = '\0';
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, -1.0, obj);
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            nodes[on] = rep.nodes;
            if (on) {
                TEST_ASSERT_NOT_NULL(strstr(g_log, " 1 zero-half, "));
                TEST_ASSERT_EQUAL_INT64(1, rep.cuts);
            }
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, -1));
            TEST_ASSERT_FALSE(m->cfg.mip_zero_half_rounds_set);
            jaos_model_free(m);
        }
        TEST_ASSERT_TRUE(nodes[0] > 1);
        TEST_ASSERT_EQUAL_INT64(1, nodes[1]);
    }
}


static jaos_model *flow_model(void)
{
    const double c[4] = {-1.0, -1.0, 2.0, 2.0};
    const double cl[4] = {0.0, 0.0, 0.0, 0.0};
    const double cu[4] = {INFINITY, INFINITY, 1.0, 1.0};
    const double rl[3] = {-INFINITY, -INFINITY, -INFINITY};
    const double ru[3] = {5.0, 0.0, 0.0};
    const int64_t as[5] = {0, 2, 4, 5, 6}, ai[6] = {0, 1, 0, 2, 1, 2};
    const double av[6] = {1.0, 1.0, 1.0, 1.0, -4.0, -3.0};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 4, 3, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     6, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 2, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 3, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    return m;
}

static jaos_model *hull_model(void)
{
    const double c[2] = {2.0, 1.0};
    const double cl[2] = {0.0, 0.0};
    const double cu[2] = {2.0, 3.0};
    const double rl[1] = {-INFINITY};
    const double ru[1] = {100.0};
    const int64_t as[3] = {0, 1, 2}, ai[2] = {0, 0};
    const double av[2] = {36.0, 31.0};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MAXIMIZE, 0.0, c, cl, cu, rl, ru,
                     2, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
    return m;
}

static void test_hull_cuts_give_the_knapsack_row_its_integer_hull_at_the_root(void)
{
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = hull_model();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, on ? 5 : 0));
        TEST_ASSERT_TRUE(m->cfg.mip_hull_rounds_set);
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 4.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        if (on) {
            TEST_ASSERT_NULL(strstr(g_log, " 0 hull cuts and "));
            TEST_ASSERT_NOT_NULL(strstr(g_log, " hull cuts and "));
            TEST_ASSERT_TRUE(rep.cuts >= 1);
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_hull_rounds_set);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[0] > 1);
    TEST_ASSERT_EQUAL_INT64(1, nodes[1]);
}

static void test_a_mir_cut_on_a_mixed_row_measures_a_binary_from_its_far_bound(void)
{
    const double c[10] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1};
    const double cl[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const double cu[10] = {1, 1, 1, 1, 1, 1, 1, 1, INFINITY, INFINITY};
    const double rl[6] = {1, 1, 1, 1, -INFINITY, -INFINITY};
    const double ru[6] = {1, 1, 1, 1, 11.5, 8.5};
    const double size[4] = {3, 5, 8, 4};
    int64_t as[11], ai[18];
    double av[18];
    int64_t nz = 0;
    for (int64_t j = 0; j < 10; j++) {
        as[j] = nz;
        if (j < 8) {
            ai[nz] = j / 2;
            av[nz++] = 1.0;
            ai[nz] = 4 + j % 2;
            av[nz++] = size[j / 2];
        } else {
            ai[nz] = 4 + (j - 8);
            av[nz++] = -1.0;
        }
    }
    as[10] = nz;
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 10, 6, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, nz, as,
                     ai, av));
    for (int64_t j = 0; j < 8; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.5, obj);
    const char *root = strstr(g_log, "root: relaxation ");
    TEST_ASSERT_NOT_NULL(root);
    TEST_ASSERT_TRUE(strtod(root + strlen("root: relaxation "), nullptr) >
                     0.5 - 1e-6);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    jaos_model_free(m);
}

static jaos_model *node_mir_model(int64_t n, int64_t nr, jaos_obj_sense sense,
                                  const double *c, const double *w,
                                  const double *ru)
{
    double cl[16], cu[16], rl[4];
    int64_t as[17], ai[64];
    double av[64];
    int64_t nz = 0;
    for (int64_t j = 0; j < n; j++) {
        cl[j] = 0.0;
        cu[j] = 1.0;
        as[j] = nz;
        for (int64_t i = 0; i < nr; i++) {
            if (w[i * n + j] == 0.0)
                continue;
            ai[nz] = i;
            av[nz++] = w[i * n + j];
        }
    }
    as[n] = nz;
    for (int64_t i = 0; i < nr; i++)
        rl[i] = sense == JAOS_MAXIMIZE ? -INFINITY : ru[i];
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, n, nr, sense, 0.0, c, cl, cu, rl, ru, nz, as, ai,
                     av));
    for (int64_t j = 0; j < n; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_orbital(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_symmetry(m, 0));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    return m;
}

static void test_node_mir_cuts_below_the_cut_depth_close_a_knapsack_tree(void)
{
    const double c[10] = {36, 13, 29, 23, 8, 28, 34, 28, 28, 28};
    const double w[30] = {29, 17, 15, 10, 21, 14, 25, 12, 11, 20,
                          21, 14, 15, 12, 20, 28, 24, 16, 22, 22,
                          16, 27, 14, 13, 20, 11, 26, 15, 13, 20};
    const double ru[3] = {97.5, 108.0, 88.2};
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = node_mir_model(10, 3, JAOS_MAXIMIZE, c, w, ru);
        if (!on)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 155.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        if (on) {
            TEST_ASSERT_NOT_NULL(strstr(g_log, "branch and bound: MIR cuts over "));
            TEST_ASSERT_NOT_NULL(strstr(g_log, "still on at the end"));
            TEST_ASSERT_TRUE(rep.cuts >= 1);
        } else {
            TEST_ASSERT_NULL(strstr(g_log, "branch and bound: MIR cuts over "));
        }
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(4 * nodes[1] < nodes[0]);
}

static void test_node_mir_cuts_stop_when_they_lift_no_bound(void)
{
    const double c[12] = {0};
    const double w[24] = {5, 19, 28, 26, 25, 3, 9, 4, 16, 25, 15, 16,
                          21, 13, 26, 7, 4, 16, 1, 29, 27, 13, 14, 20};
    const double ru[2] = {95.0, 95.0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = node_mir_model(12, 2, JAOS_MINIMIZE, c, w, ru);
        if (!on)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
        if (on) {
            TEST_ASSERT_NOT_NULL(strstr(g_log, "off at the end"));
        }
        jaos_model_free(m);
    }
}

static void test_node_mir_cuts_skip_rows_of_whole_units(void)
{
    const double c[4] = {1, 2, 3, 1};
    const double w[8] = {1, 1, 0, 0, 0, 0, 1, 1};
    const double ru[2] = {1.0, 1.0};
    jaos_model *m = node_mir_model(4, 2, JAOS_MINIMIZE, c, w, ru);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, obj);
    TEST_ASSERT_NULL(strstr(g_log, "branch and bound: MIR cuts over "));
    jaos_model_free(m);
}

static const double slab_a[6] = {4046, 4520, 3642, 2564, 2511, 4740};

static jaos_model *slab_model(double cap, const double *c, const double *a,
                              double side)
{
    const double cl[6] = {0, 0, 0, 0, 0, 0};
    const double cu[6] = {cap, cap, cap, cap, cap, cap};
    const double rl[1] = {side - 0.5}, ru[1] = {side};
    const int64_t as[7] = {0, 1, 2, 3, 4, 5, 6};
    const int64_t ai[6] = {0, 0, 0, 0, 0, 0};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 6, 1, JAOS_MAXIMIZE, 0.0, c, cl, cu, rl, ru, 6, as,
                     ai, a));
    for (int64_t j = 0; j < 6; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    return m;
}

static jaos_model *wide_slab(double cap)
{
    const double c[6] = {3, 2, 5, 3, 6, 6};
    return slab_model(cap, c, slab_a, 354323.0);
}

static void assert_slab_point(const double *x, const double *a, double side)
{
    double act = 0.0;
    for (int64_t j = 0; j < 6; j++) {
        TEST_ASSERT_EQUAL_DOUBLE(round(x[j]), x[j]);
        TEST_ASSERT_TRUE(x[j] >= 0.0 && x[j] <= 20.0);
        act += a[j] * x[j];
    }
    TEST_ASSERT_EQUAL_DOUBLE(side, act);
}

static void test_lattice_branching_closes_a_thin_knapsack_slab(void)
{
    int64_t nodes[2] = {0, 0}, work[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = wide_slab(20.0);
        unreduced(m);
        m->cfg.no_aim = m->cfg.no_node_jump = true;
        if (!on) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_lattice(m, 0));
            TEST_ASSERT_TRUE(m->cfg.mip_lattice_set);
            TEST_ASSERT_FALSE(m->cfg.mip_lattice);
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[6], r[1];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 426.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, r, nullptr, nullptr));
        assert_slab_point(x, slab_a, 354323.0);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 426.0, rep.incumbent);
        nodes[on] = rep.nodes;
        work[on] = jaos_work_units(m);
        if (on)
            TEST_ASSERT_NOT_NULL(strstr(g_log, "lattice: after 1985 nodes the "
                                               "tree starts again on 6 integer "
                                               "combinations of the columns"));
        else
            TEST_ASSERT_NULL(strstr(g_log, "lattice:"));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_lattice(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_lattice_set);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[1] < nodes[0]);
    TEST_ASSERT_TRUE(work[1] < work[0]);
}

static void test_a_search_at_the_bound_runs_and_keeps_the_optimum(void)
{
    for (int on = 0; on < 2; on++) {
        jaos_model *m = wide_slab(20.0);
        unreduced(m);
        m->cfg.no_aim = !on;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[6];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 426.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
        assert_slab_point(x, slab_a, 354323.0);
        const char *ran = strstr(g_log, "a search for a point at the bound ran");
        TEST_ASSERT_TRUE((ran != nullptr) == (on == 1));
        jaos_model_free(m);
    }
}

static void test_lattice_branching_publishes_its_point_at_a_node_limit(void)
{
    jaos_model *m = wide_slab(20.0);
    unreduced(m);
    m->cfg.no_aim = m->cfg.no_node_jump = true;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 2001));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
    TEST_ASSERT_NOT_NULL(strstr(g_log, "lattice: after 1985 nodes the tree "
                                       "starts again on 6 integer combinations "
                                       "of the columns, a reduced basis of the "
                                       "improving region at the incumbent 380,"));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.has_incumbent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 426.0, rep.incumbent);
    TEST_ASSERT_EQUAL_INT64(2001, rep.nodes);
    TEST_ASSERT_TRUE(rep.bound >= rep.incumbent);
    double x[6], obj = 0.0, px[6], pobj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_incumbent(m, x, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, rep.incumbent, obj);
    const double c[6] = {3, 2, 5, 3, 6, 6};
    double own = 0.0;
    for (int64_t j = 0; j < 6; j++)
        own += c[j] * x[j];
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, obj, own);
    assert_slab_point(x, slab_a, 354323.0);
    jaos_check_report ck;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, nullptr, 1e-7, &ck));
    TEST_ASSERT_TRUE(ck.primal_feasible);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_pool_solution(m, 0, px, &pobj));
    TEST_ASSERT_EQUAL_MEMORY(x, px, sizeof x);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, obj, pobj);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_solution(m, px, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_objective(m, &pobj));
    jaos_model_free(m);
}

static void test_a_tree_stops_at_its_work_mark_unless_its_bound_has_passed(void)
{
    int64_t nodes[2] = {0, 0};
    for (int pass = 0; pass < 2; pass++) {
        jaos_model *m = wide_slab(20.0);
        unreduced(m);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_lattice(m, 0));
        m->mip_soft_work = 1000000;
        m->mip_soft_bound = pass == 0 ? 426.0 : 1e9;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT64(0, m->mip_soft_work);
        TEST_ASSERT_TRUE(m->mip_soft_bound >= 426.0);
        TEST_ASSERT_TRUE(m->mip_soft_bound < 1e9);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[pass] = rep.nodes;
        if (pass == 0) {
            TEST_ASSERT_TRUE(m->mip_soft_lost);
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
            TEST_ASSERT_TRUE(jaos_work_units(m) >= 1000000);
            TEST_ASSERT_TRUE(rep.bound >= 426.0);
        } else {
            TEST_ASSERT_FALSE(m->mip_soft_lost);
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double obj = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 426.0, obj);
        }
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[0] < nodes[1]);
}

static void test_lattice_branching_leaves_binaries_and_short_trees_alone(void)
{
    jaos_model *m = wide_slab(1.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_NULL(strstr(g_log, "lattice:"));
    jaos_model_free(m);
    m = wide_slab(20.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 1000));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
    TEST_ASSERT_NULL(strstr(g_log, "lattice:"));
    jaos_model_free(m);
    const double c[6] = {5, 6, 6, 8, 2, 1};
    const double a[6] = {702, 535, 651, 752, 550, 565};
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        m = slab_model(15.0, c, a, 33638.0);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_lattice(m, on));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 314.0, obj);
        TEST_ASSERT_NULL(strstr(g_log, "lattice:"));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        jaos_model_free(m);
    }
    TEST_ASSERT_EQUAL_INT64(nodes[0], nodes[1]);
}

static jaos_model *deviation_model(double pcoef)
{
    const double cost[6] = {0, 0, 0, 0, 0, 1};
    const double cl[6] = {0, 0, 0, 0, 0, 0};
    const double cu[6] = {1, 1, 1, INFINITY, INFINITY, INFINITY};
    const double rl[4] = {3.0, 0.0, 0.0, -INFINITY};
    const double ru[4] = {3.0, INFINITY, INFINITY, 5.0};
    const int64_t as[7] = {0, 2, 4, 6, 8, 10, 12};
    const int64_t ai[12] = {0, 3, 0, 3, 0, 3, 0, 1, 0, 2, 1, 2};
    const double av[12] = {2, 4, 2, 4, 2, 4, pcoef, -1, -1, -1, 1, 1};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 6, 4, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru, 12, as,
                     ai, av));
    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    return m;
}

static void test_a_continuous_objective_held_by_differences_rounds_its_bound(void)
{
    jaos_model *m = deviation_model(1.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, obj);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_NOT_NULL(strstr(g_log, "root: relaxation 0.5 after"));
    TEST_ASSERT_NOT_NULL(strstr(g_log, "3 continuous columns share rows"));
    jaos_model_free(m);

    m = deviation_model(2.0);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.5, obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.nodes > 1);
    TEST_ASSERT_NULL(strstr(g_log, "continuous columns share rows"));
    jaos_model_free(m);
}

static void test_a_node_relaxation_stops_once_its_bound_reaches_the_incumbent(void)
{
    const double c[10] = {36, 13, 29, 23, 8, 28, 34, 28, 28, 28};
    const double w[30] = {29, 17, 15, 10, 21, 14, 25, 12, 11, 20,
                          21, 14, 15, 12, 20, 28, 24, 16, 22, 22,
                          16, 27, 14, 13, 20, 11, 26, 15, 13, 20};
    const double ru[3] = {97.5, 108.0, 88.2};
    int64_t nodes[2] = {0, 0}, work[2] = {0, 0};
    for (int k = 0; k < 2; k++) {
        jaos_model *m = node_mir_model(10, 3, JAOS_MAXIMIZE, c, w, ru);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 155.0, obj);
        TEST_ASSERT_NOT_NULL(strstr(g_log, " node relaxations stopped once "
                                           "their bound reached the incumbent"));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[k] = rep.nodes;
        work[k] = jaos_work_units(m);
        jaos_model_free(m);
    }
    TEST_ASSERT_EQUAL_INT64(nodes[0], nodes[1]);
    TEST_ASSERT_EQUAL_INT64(work[0], work[1]);
}

static void test_reduced_costs_tighten_bounds_at_the_nodes(void)
{
    const double c[10] = {10, 19, 23, 25, 30, 23, 26, 16, 10, 21};
    const double w[30] = {16, 28, 15, 26, 29, 27, 21, 16, 14, 12,
                          28, 18, 25, 12, 10, 11, 19, 23, 19, 20,
                          27, 28, 19, 26, 14, 26, 14, 23, 22, 24};
    const double ru[3] = {112.2, 103.6, 91.4};
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = node_mir_model(10, 3, JAOS_MAXIMIZE, c, w, ru);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rcfix(m, on));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 104.0, obj);
        const char *line = strstr(g_log, " column bounds tightened at the "
                                         "nodes by their reduced costs");
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        if (on)
            TEST_ASSERT_NOT_NULL(line);
        else
            TEST_ASSERT_NULL(line);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[1] < nodes[0]);
}

static void test_reduced_costs_tighten_general_integer_bounds_at_the_nodes(void)
{
    const double c[8] = {7, 5, 9, 4, 6, 8, 3, 5};
    const double w[16] = {3, 2, 5, 2, 3, 4, 1, 3,
                          4, 3, 2, 5, 2, 3, 2, 1};
    const double ru[2] = {23.5, 19.3};
    double obj[2] = {0.0, 0.0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = node_mir_model(8, 2, JAOS_MAXIMIZE, c, w, ru);
        for (int64_t j = 0; j < 8; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(m, j, 0.0, 4.0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_rcfix(m, on));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj[on]));
        const char *line = strstr(g_log, " column bounds tightened at the "
                                         "nodes by their reduced costs");
        if (on)
            TEST_ASSERT_NOT_NULL(line);
        else
            TEST_ASSERT_NULL(line);
        jaos_model_free(m);
    }
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, obj[0], obj[1]);
}

static void test_a_flow_cover_cut_closes_the_fixed_charge_row_at_the_root(void)
{
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = flow_model();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, on ? 1 : 0));
        TEST_ASSERT_TRUE(m->cfg.mip_flow_cover_rounds_set);
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, -2.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        if (on) {
            TEST_ASSERT_NOT_NULL(strstr(g_log, " 1 flow covers, "));
            TEST_ASSERT_TRUE(rep.cuts >= 1);
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_flow_cover_rounds_set);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[0] > 1);
    TEST_ASSERT_EQUAL_INT64(1, nodes[1]);
}


static void test_a_conflict_row_shortens_an_infeasible_tree(void)
{
    const double c[3] = {-1.0, -1.0, -1.0};
    const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {1.0, 1.0, 1.0};
    const double rl[4] = {-INFINITY, -INFINITY, -INFINITY, 1.5};
    const double ru[4] = {1.0, 1.0, 1.0, INFINITY};
    const int64_t as[4] = {0, 3, 6, 9};
    const int64_t ai[9] = {0, 2, 3, 0, 1, 3, 1, 2, 3};
    const double av[9] = {1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 3, 4, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         9, as, ai, av));
        for (int64_t j = 0; j < 3; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_flow_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_orbital(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_fix(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_conflicts(m, on));
        TEST_ASSERT_TRUE(m->cfg.mip_conflicts_set);
        TEST_ASSERT_EQUAL_INT(on, m->cfg.mip_conflicts);
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        if (on)
            TEST_ASSERT_NOT_NULL(strstr(g_log, " 2 conflicts over 2 binaries"));
        else
            TEST_ASSERT_NOT_NULL(strstr(g_log, " 0 conflicts over 0 binaries"));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_conflicts(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_conflicts_set);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[1] <= nodes[0]);
}

static void test_dual_proofs_shrink_a_parity_covering_tree(void)
{
    enum { N = 31, NZ = 31 * 16 };
    double c[N], cl[N], cu[N], rl[N], ru[N], av[NZ];
    int64_t as[N + 1], ai[NZ];
    int64_t nz = 0;
    for (int64_t t = 1; t <= N; t++) {
        c[t - 1] = 1.0;
        cl[t - 1] = 0.0;
        cu[t - 1] = 1.0;
        as[t - 1] = nz;
        for (int64_t s = 1; s <= N; s++)
            if (__builtin_popcountll((unsigned long long)(s & t)) % 2 == 1) {
                ai[nz] = s - 1;
                av[nz] = 1.0;
                nz++;
            }
    }
    as[N] = nz;
    TEST_ASSERT_EQUAL_INT64(NZ, nz);
    for (int64_t s = 1; s <= N; s++) {
        rl[s - 1] = 5.0 - (double)__builtin_popcountll((unsigned long long)s);
        ru[s - 1] = INFINITY;
    }
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, N, N, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, nz,
                         as, ai, av));
        for (int64_t j = 0; j < N; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_zero_half_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_orbital(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dual_proofs(m, on ? 50 : 0));
        TEST_ASSERT_TRUE(m->cfg.mip_dual_proofs_set);
        char opt[64];
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_get_option(m, "mip_dual_proofs", opt, 64));
        TEST_ASSERT_EQUAL_STRING(on ? "50" : "0", opt);
        g_log[0] = '\0';
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 8.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        if (on)
            TEST_ASSERT_NOT_NULL(strstr(g_log, " dual proofs from them"));
        else
            TEST_ASSERT_NULL(strstr(g_log, " dual proofs from them"));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dual_proofs(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_dual_proofs_set);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_get_option(m, "mip_dual_proofs", opt, 64));
        TEST_ASSERT_EQUAL_STRING("600", opt);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[1] < nodes[0]);
}

static void test_coefficient_tightening_is_a_switch(void)
{
    jaos_model *m = knapsack();
    TEST_ASSERT_TRUE(m->cfg.mip_tighten_set);
    TEST_ASSERT_FALSE(m->cfg.mip_tighten);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, 1));
    TEST_ASSERT_TRUE(m->cfg.mip_tighten);
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, obj);
    TEST_ASSERT_NOT_NULL(strstr(g_log,
        "coefficient tightening: 2 coefficients on 1 rows"));
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
    TEST_ASSERT_EQUAL_INT64(0, rep.cuts);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_tighten(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_tighten_set);
    jaos_model_free(m);
}

static void test_coefficient_tightening_closes_a_loose_binary_row(void)
{
    const double c[2] = {-1.0, -1.1};
    const double cl[2] = {0.0, 0.0}, cu[2] = {1.0, 1.0};
    const double rl[1] = {-INFINITY}, ru[1] = {4.0};
    const int64_t as[3] = {0, 1, 2}, ai[2] = {0, 0};
    const double av[2] = {3.0, 3.0};

    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    unreduced(m);
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     2, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_probing(m, 0));
    g_log[0] = '\0';
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture_log, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -1.1, obj);
    TEST_ASSERT_NOT_NULL(strstr(g_log,
        "coefficient tightening: 2 coefficients on 1 rows"));

    double x[2];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, nullptr, nullptr));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, x[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, x[1]);
    jaos_model_free(m);
}

static void test_clique_cuts_close_a_pairwise_conflict_at_the_root(void)
{
#if defined(JAOS_PRESOLVE_FAULT_OFFBYONE) || defined(JAOS_PRESOLVE_FAULT_WRONGDUAL)
    TEST_IGNORE_MESSAGE("positive test, skipped under either fault build");
#else
    const double cost[] = {-1.0, -1.0, -1.0};
    const double cl[]   = {0.0, 0.0, 0.0};
    const double cu[]   = {1.0, 1.0, 1.0};
    const double rl[]   = {-INFINITY, -INFINITY, -INFINITY};
    const double ru[]   = {1.0, 1.0, 1.0};
    const int64_t as[]  = {0, 2, 4, 6};
    const int64_t ai[]  = {0, 2, 0, 1, 1, 2};
    const double  av[]  = {1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
    for (int pass = 0; pass < 2; pass++) {
        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 3, 3, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                         6, as, ai, av));
        for (int64_t j = 0; j < 3; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_dive_heuristic(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_feaspump(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, pass == 0 ? 1 : 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, -1.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (pass == 0) {
            TEST_ASSERT_EQUAL_INT64(1, rep.nodes);
            TEST_ASSERT_TRUE(rep.cuts >= 1);
        } else {
            TEST_ASSERT_TRUE(rep.nodes > 1);
        }
        jaos_model_free(m);
    }
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, 2));
    TEST_ASSERT_TRUE(m->cfg.mip_clique_rounds_set && m->cfg.mip_clique_rounds == 2);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_clique_rounds(m, -1));
    TEST_ASSERT_FALSE(m->cfg.mip_clique_rounds_set);
    jaos_model_free(m);
#endif
}

[[maybe_unused]] static jaos_model *three_unit_columns(void)
{
    const double cost[] = {-1.0, -1.0, -1.0};
    const double cl[]   = {0.0, 0.0, 0.0};
    const double cu[]   = {1.0, 1.0, 1.0};
    const double rl[]   = {-INFINITY};
    const double ru[]   = {10.0};
    const int64_t as[]  = {0, 1, 2, 3};
    const int64_t ai[]  = {0, 0, 0};
    const double  av[]  = {1.0, 1.0, 1.0};
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 3, 1, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     3, as, ai, av));
    return m;
}

static void test_an_sos_member_that_cannot_be_zero(void)
{
    const double cost[2] = {-2.0, 1.0};
    const double cl[2]   = { 0.0, 2.0};
    const double cu[2]   = { 6.0, 6.0};
    const double rl[1]   = { 1.0};
    const double ru[1]   = { INFINITY};
    const int64_t as[3]  = {0, 1, 1};
    const int64_t ai[1]  = {0};
    const double  av[1]  = {1.0};
    const int64_t cols[2] = {0, 1};
    const double  w[2]    = {1.0, 2.0};

    for (int type = 1; type <= 2; type++) {
        jaos_model *m = fresh();
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                         1, as, ai, av));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 0, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_sos(m, type, 2, cols, w));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        if (type == 1) {
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
        } else {
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            double x[2];
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_solution(m, x, nullptr, nullptr, nullptr));
            TEST_ASSERT_TRUE_MESSAGE(x[1] >= 2.0 - 1e-9,
                                     "column 1 may not leave its own box");
        }
        jaos_model_free(m);
    }
}

static void test_special_ordered_sets_branch_to_their_optimum(void)
{
#if defined(JAOS_PRESOLVE_FAULT_OFFBYONE) || defined(JAOS_PRESOLVE_FAULT_WRONGDUAL)
    TEST_IGNORE_MESSAGE("positive test, skipped under either fault build");
#else
    const int64_t cols[] = {2, 0, 1};
    const double w[] = {3.0, 1.0, 2.0};
    for (int type = 1; type <= 2; type++) {
        jaos_model *m = three_unit_columns();
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_sos(m, type, 3, cols, w));
        TEST_ASSERT_EQUAL_INT64(1, jaos_num_sos(m));
        int t = 0;
        int64_t n = 0, got[3];
        double gw[3];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_sos(m, 0, &t, &n, got, gw));
        TEST_ASSERT_EQUAL_INT(type, t);
        TEST_ASSERT_EQUAL_INT64(3, n);
        TEST_ASSERT_TRUE(got[0] == 0 && got[1] == 1 && got[2] == 2);
        TEST_ASSERT_TRUE(gw[0] == 1.0 && gw[1] == 2.0 && gw[2] == 3.0);

        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[3], y[1];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, type == 1 ? -1.0 : -2.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, y, nullptr));
        int nz = 0, first = -1, last = -1;
        for (int k = 0; k < 3; k++)
            if (x[k] != 0.0) {
                if (nz == 0)
                    first = k;
                last = k;
                nz++;
            }
        TEST_ASSERT_EQUAL_INT(type, nz);
        if (type == 2)
            TEST_ASSERT_EQUAL_INT(1, last - first);
        jaos_check_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, y, 1e-9, &rep));
        TEST_ASSERT_TRUE(rep.primal_feasible);
        TEST_ASSERT_EQUAL_DOUBLE(0.0, rep.max_integrality_violation);

        jaos_model *c = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &c));
        TEST_ASSERT_EQUAL_INT64(1, jaos_num_sos(c));
        const int64_t del[] = {1};
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_delete_cols(c, 1, del));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_sos(c, 0, &t, &n, got, gw));
        TEST_ASSERT_EQUAL_INT64(2, n);
        TEST_ASSERT_TRUE(got[0] == 0 && got[1] == 1);
        TEST_ASSERT_TRUE(gw[0] == 1.0 && gw[1] == 3.0);
        jaos_model_free(c);
        jaos_model_free(m);
    }
    jaos_model *m = three_unit_columns();
    const int64_t bad[] = {0, 7};
    const int64_t dup[] = {0, 0};
    const double dw[] = {1.0, 1.0};
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_add_sos(m, 1, 2, bad, w));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_add_sos(m, 1, 2, dup, w));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_add_sos(m, 1, 2, cols, dw));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_add_sos(m, 3, 2, cols, w));
    TEST_ASSERT_NOT_NULL(strstr(jaos_model_error(m), "type 1 or 2, not 3"));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_add_sos(m, 1, 0, cols, w));
    TEST_ASSERT_NOT_NULL(strstr(jaos_model_error(m), "at least one member"));
    TEST_ASSERT_EQUAL_INT64(0, jaos_num_sos(m));
    double x[3] = {1.0, 0.0, 1.0}, y[1] = {0.0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_sos(m, 1, 3, cols, w));
    jaos_check_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, y, 1e-9, &rep));
    TEST_ASSERT_EQUAL_DOUBLE(1.0, rep.max_integrality_violation);
    jaos_model_free(m);
#endif
}

static jaos_callback_action wide_row(jaos_node *ev, void *user)
{
    int64_t *calls = user;
    (*calls)++;
    const int64_t idx[5] = {0, 1, 2, 3, 4};
    const double val[5] = {1.0, 1.0, 1.0, 1.0, 1.0};
    const int64_t n = ev->num_col < 5 ? ev->num_col : 5;
    double room = 0.0;
    for (int64_t j = 0; j < n; j++)
        room += 100.0;
    (void)jaos_node_add_row(ev, n, idx, val, -INFINITY, room);
    return JAOS_CALLBACK_CONTINUE;
}

static void test_a_node_whose_tableau_cannot_be_read_skips_its_cuts(void)
{
    const double c[6] = {-2.0, -4.0, -5.0, -2.0, -1.0, 0.0};
    const double cl[6] = {0.0, -2.0, 0.0, 2.0, 0.0, -INFINITY};
    const double cu[6] = {3.0, 3.0, 1.0, 4.0, 1.0, INFINITY};
    const double rl[2] = {3.0, 3.0}, ru[2] = {3.0, 5.0};
    const int64_t as[7] = {0, 2, 4, 6, 8, 9, 9};
    const int64_t ai[9] = {0, 1, 0, 1, 0, 1, 0, 1, 1};
    const double av[9] = {1.0, -1.0, 1.0, 3.0, -3.0, -1.0, 1.0, 3.0, 2.0};

    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 6, 2, JAOS_MAXIMIZE, 0.0, c, cl, cu, rl, ru,
                     9, as, ai, av));
    for (int64_t j = 0; j < 6; j++)
        if (j != 3 && j != 5)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(m, 1, 2, 0));

    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_solve(m),
        "the Gomory round is optional, so a node it cannot read a tableau "
        "from skips its cuts instead of ending the search");
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    jaos_model_free(m);
}

static void test_a_maximisation_pumps_like_its_negated_minimisation(void)
{
    jaos_model *a = fresh(), *b = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_read_mps(a, "tests/data/miqp_max_pump.mps"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(a, &b));
    const int64_t n = jaos_num_col(a), nq = jaos_quadratic_nz(a);
    TEST_ASSERT_TRUE(n <= 8 && nq <= 8);
    for (int64_t j = 0; j < n; j++) {
        double c = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_cost(a, j, &c));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_cost(b, j, -c));
    }
    int64_t qr[8], qc[8];
    double qv[8];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_quadratic(a, qr, qc, qv));
    for (int64_t p = 0; p < nq; p++)
        qv[p] = -qv[p];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_quadratic(b, nq, qr, qc, qv));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_objective_sense(b, JAOS_MINIMIZE));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(a));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(b));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(a));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(b));
    double oa = 0.0, ob = 0.0, xa[8], xb[8];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(a, &oa));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(b, &ob));
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, 1.5, oa);
    TEST_ASSERT_TRUE(oa == -ob);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(a, xa, nullptr, nullptr, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(b, xb, nullptr, nullptr, nullptr));
    for (int64_t j = 0; j < n; j++)
        TEST_ASSERT_TRUE(xa[j] == xb[j]);
    jaos_model_free(a);
    jaos_model_free(b);
}

static void test_a_maximisation_searches_the_symmetry_as_its_minimisation(void)
{
    constexpr int64_t N = 21;
    const int64_t size[4] = {6, 3, 6, 6};
    const double gc[4] = {7.0, 5.0, 11.0, 12.0}, gu[4] = {1.0, 3.0, 1.0, 3.0};
    const double g0[4] = {1.0, 9.0, 7.0, 1.0}, g1[4] = {9.0, 1.0, 3.0, 7.0};
    double cost[N], neg[N], lo[N], hi[N], av[2 * N];
    int64_t as[N + 1], ai[2 * N];
    int64_t j = 0;
    for (int64_t k = 0; k < 4; k++)
        for (int64_t t = 0; t < size[k]; t++, j++) {
            cost[j] = gc[k];
            neg[j] = -gc[k];
            lo[j] = 0.0;
            hi[j] = gu[k];
            as[j] = 2 * j;
            ai[2 * j] = 0;
            ai[2 * j + 1] = 1;
            av[2 * j] = g0[k];
            av[2 * j + 1] = g1[k];
        }
    as[N] = 2 * N;
    const double rl[2] = {36.0, 41.0}, ru[2] = {INFINITY, INFINITY};

    jaos_model *a = fresh(), *b = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(a, N, 2, JAOS_MINIMIZE, 0.0, cost, lo, hi, rl, ru, 2 * N,
                     as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(b, N, 2, JAOS_MAXIMIZE, 0.0, neg, lo, hi, rl, ru, 2 * N,
                     as, ai, av));
    for (j = 0; j < N; j++) {
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(a, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(b, j, true));
    }
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(a));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(b));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(a));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(b));
    double oa = 0.0, ob = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(a, &oa));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(b, &ob));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 53.0, oa);
    TEST_ASSERT_TRUE(oa == -ob);
    jaos_mip_report ra, rb;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(a, &ra));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(b, &rb));
    TEST_ASSERT_TRUE(ra.symmetry_generators > 0);
    TEST_ASSERT_EQUAL_INT64(ra.symmetry_generators, rb.symmetry_generators);
    TEST_ASSERT_EQUAL_INT64(ra.nodes, rb.nodes);
    TEST_ASSERT_EQUAL_INT64(jaos_iterations(a), jaos_iterations(b));
    TEST_ASSERT_EQUAL_INT64_MESSAGE(jaos_work_units(a), jaos_work_units(b),
        "the symmetry search colours columns by their cost in the "
        "minimisation's sign, so a model and its negated maximisation take "
        "the same search");
    jaos_model_free(a);
    jaos_model_free(b);
}

static void test_tightening_leaves_no_coefficient_its_slack_hides(void)
{
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_read_mps(m, "tests/data/miqp_tighten_dust.mps"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -11.0, obj);
    jaos_model_free(m);
}

static void test_a_node_row_that_cuts_nothing_off_leaves_the_answer(void)
{
    {
        const double c[2] = {-1.0, -1.0};
        const double cl[2] = {0.0, 0.0}, cu[2] = {1.0, 1.0};
        const double rl[1] = {-INFINITY}, ru[1] = {1.0};
        const int64_t as[3] = {0, 1, 2}, ai[2] = {0, 0};
        const double av[2] = {1.0, 1.0};
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         2, as, ai, av));
        for (int64_t j = 0; j < 2; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        int64_t calls = 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_node_callback(m, wide_row, &calls));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[2];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, -1.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, x, nullptr, nullptr, nullptr));
        TEST_ASSERT_TRUE(x[0] + x[1] <= 1.0 + 1e-9);
        TEST_ASSERT_TRUE(calls > 0);
        jaos_model_free(m);
    }
    {
        const double c[5] = {-2.0, 0.0, 6.0, -6.0, -6.0};
        const double cl[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
        const double cu[5] = {2.0, 1.0, 1.0, 1.0, 2.0};
        const double rl[2] = {-INFINITY, -INFINITY}, ru[2] = {1.0, 1.0};
        const int64_t as[6] = {0, 1, 3, 5, 7, 9};
        const int64_t ai[9] = {1, 0, 1, 0, 1, 0, 1, 0, 1};
        const double av[9] = {-2.0, 1.0, 1.0, 1.0, -2.0,
                              -1.0, 3.0, 1.0, 3.0};
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 5, 2, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         9, as, ai, av));
        for (int64_t j = 0; j < 5; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        int64_t calls = 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_node_callback(m, wide_row, &calls));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0, x[5];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, -10.0, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, x, nullptr, nullptr, nullptr));
        const double r0 = x[1] + x[2] - x[3] + x[4];
        const double r1 = -2.0 * x[0] + x[1] - 2.0 * x[2] + 3.0 * x[3]
                          + 3.0 * x[4];
        TEST_ASSERT_TRUE(r0 <= 1.0 + 1e-9);
        TEST_ASSERT_TRUE(r1 <= 1.0 + 1e-9);
        jaos_model_free(m);
    }
}

static void test_has_integer_is_the_one_rule_the_tree_reads(void)
{
    TEST_ASSERT_FALSE(jaos_model_has_integer(nullptr));
    jaos_model *m = three_unit_columns();
    jaos_model_stats st;
    TEST_ASSERT_FALSE(jaos_model_has_integer(m));

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_TRUE(jaos_model_has_integer(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, false));
    TEST_ASSERT_FALSE(jaos_model_has_integer(m));

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_semicontinuous(m, 2, true));
    TEST_ASSERT_FALSE(jaos_model_has_integer(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_statistics(m, &st));
    TEST_ASSERT_EQUAL_INT64(1, st.semicontinuous_col);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(m, 2, 0.5, 1.0));
    TEST_ASSERT_TRUE(jaos_model_has_integer(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(m, 2, 0.0, 1.0));
    TEST_ASSERT_FALSE(jaos_model_has_integer(m));

    const int64_t cols[] = {0, 1};
    const double w[] = {1.0, 2.0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_sos(m, 1, 2, cols, w));
    TEST_ASSERT_TRUE(jaos_model_has_integer(m));
    jaos_model_free(m);
}

int main(void)
{
    UNITY_BEGIN();

#if defined(JAOS_PRESOLVE_FAULT_OFFBYONE) || defined(JAOS_PRESOLVE_FAULT_WRONGDUAL)
    return UNITY_END();
#endif
    RUN_TEST(test_a_proved_incumbent_publishes_a_basis_of_the_model);
    RUN_TEST(test_the_knapsack_finds_the_integer_optimum);
    RUN_TEST(test_a_fractional_root_branches_to_the_integer_answer);
    RUN_TEST(test_an_integer_model_with_no_integer_point_is_infeasible);
    RUN_TEST(test_an_unbounded_relaxation_with_no_integer_point_is_infeasible);
    RUN_TEST(test_an_unbounded_relaxation_splits_on_sos_sets_and_indicators);
    RUN_TEST(test_a_work_limit_stops_the_tree_and_keeps_the_incumbent);
    RUN_TEST(test_a_work_limit_on_a_tree_lands_near_the_limit);
    RUN_TEST(test_the_marks_ride_with_their_columns_and_copy);
    RUN_TEST(test_the_readers_and_writers_carry_the_marks);
    RUN_TEST(test_without_cuts_or_dive_the_tree_branches_to_the_same_answer);
    RUN_TEST(test_a_cut_over_continuous_columns_keeps_the_integer_optimum);
    RUN_TEST(test_the_rounding_heuristic_takes_the_relaxations_neighbour);
    RUN_TEST(test_an_infeasible_rounding_is_not_taken);
    RUN_TEST(test_the_tree_logs_its_start_root_and_end);
    RUN_TEST(test_a_costed_continuous_column_bounded_by_whole_rows_rounds_the_bound);
    RUN_TEST(test_a_cost_defined_by_whole_columns_rounds_the_bound);
    RUN_TEST(test_gomory_cuts_read_a_column_whole_at_an_optimum_as_integer);
    RUN_TEST(test_gomory_rounds_go_past_the_first_while_they_lift);
    RUN_TEST(test_a_feasibility_jump_finds_a_point_on_an_equality_row);
    RUN_TEST(test_a_jump_under_the_objective_row_reaches_the_bound);
    RUN_TEST(test_exchanges_between_assignment_rows_find_a_permutation);
    RUN_TEST(test_threshold_accepting_over_items_balances_the_groups);
    RUN_TEST(test_threshold_accepting_with_an_lp_over_linking_columns);
    RUN_TEST(test_zi_rounding_moves_columns_within_their_rows_slack);
    RUN_TEST(test_zi_rounding_stops_after_500_runs_without_an_incumbent);
    RUN_TEST(test_crossover_fixes_what_the_pool_agrees_on);
    RUN_TEST(test_a_sub_mip_that_ran_out_of_search_widens_the_next);
    RUN_TEST(test_mutation_fixes_a_seeded_share_of_the_incumbent);
    RUN_TEST(test_dins_boxes_each_column_by_its_distance);
    RUN_TEST(test_the_columns_most_rows_hang_on_are_held);
    RUN_TEST(test_a_dive_propagates_its_roundings);
    RUN_TEST(test_search_over_starts_schedules_the_jobs_on_the_profile);
    RUN_TEST(test_moves_over_big_m_disjunctions_order_one_machine);
    RUN_TEST(test_parity_rows_fix_every_press_of_a_lights_out_board);
    RUN_TEST(test_parity_rows_that_contradict_end_infeasible);
    RUN_TEST(test_the_mip_presolve_substitutes_flow_through_a_node);
    RUN_TEST(test_the_mip_presolve_merges_rows_that_exclude_each_other);
    RUN_TEST(test_a_wider_row_that_drops_none_is_given_back);
    RUN_TEST(test_the_mip_presolve_joins_lowers_and_replaces);
    RUN_TEST(test_the_mip_presolve_merges_rows_that_are_alike);
    RUN_TEST(test_a_mip_start_crosses_the_mip_presolve);
    RUN_TEST(test_a_mirrored_column_gives_the_same_tree);
    RUN_TEST(test_a_mirrored_column_gives_the_same_miqp_tree);
    RUN_TEST(test_propagation_rounds_with_the_prune_window);
    RUN_TEST(test_a_hull_cut_starts_from_an_empty_row);
    RUN_TEST(test_a_tree_with_no_incumbent_propagates_from_node_1000);
    RUN_TEST(test_a_symmetric_tree_with_a_dear_root_propagates_at_each_node);
    RUN_TEST(test_a_node_limit_stops_with_the_incumbent_the_callback_saw);
    RUN_TEST(test_an_infeasible_relaxation_is_the_mips_certificate);
    RUN_TEST(test_a_trees_progress_calls_carry_the_running_total);
    RUN_TEST(test_a_trees_progress_calls_carry_the_bound_and_the_incumbent);
    RUN_TEST(test_the_report_says_whether_the_start_was_taken);
    RUN_TEST(test_a_partial_start_is_completed_over_the_columns_it_leaves);
    RUN_TEST(test_the_objective_the_incumbent_and_the_bound_agree);
    RUN_TEST(test_a_gap_of_zero_is_zero_and_each_rule_holds_its_own_gap);
    RUN_TEST(test_a_lazy_row_from_the_node_callback_rejects_the_point);
    RUN_TEST(test_the_callbacks_see_a_mirrored_column_in_its_own_sign);
    RUN_TEST(test_the_node_callback_hands_the_tree_a_solution);
    RUN_TEST(test_a_user_cut_from_the_node_callback_closes_the_root);
    RUN_TEST(test_the_node_callback_chooses_the_branching_column);
    RUN_TEST(test_both_branching_rules_reach_the_same_optimum);
    RUN_TEST(test_a_fractional_bound_on_an_integer_column_is_rounded_inward);
    RUN_TEST(test_strong_branching_probes_are_counted_and_change_no_answer);
    RUN_TEST(test_a_capped_probe_reaches_the_same_optimum);
    RUN_TEST(test_a_probe_on_the_kept_node_matches_a_fresh_solve_of_its_child);
    RUN_TEST(test_probes_on_lanes_give_what_one_probe_at_a_time_gives);
    RUN_TEST(test_a_node_solve_below_the_root_prices_by_dual_devex);
    RUN_TEST(test_a_node_solve_perturbs_after_a_run_of_degenerate_steps);
    RUN_TEST(test_every_dive_child_rule_reaches_the_same_optimum);
    RUN_TEST(test_cuts_below_the_root_reach_the_same_optimum);
    RUN_TEST(test_dropping_slack_cuts_keeps_the_optimum);
    RUN_TEST(test_probing_at_the_root_only_reaches_the_same_optimum);
    RUN_TEST(test_the_solution_pool_holds_the_best_points_best_first);
    RUN_TEST(test_the_pool_never_holds_one_point_twice);
    RUN_TEST(test_the_pool_counts_integer_assignments_not_vertices);
    RUN_TEST(test_a_cover_cut_closes_the_knapsack_at_the_root);
    RUN_TEST(test_a_cap_on_a_nodes_cuts_keeps_the_optimum);
    RUN_TEST(test_a_stalled_root_round_is_the_last);
    RUN_TEST(test_a_stalled_round_ends_the_cuts_under_it);
    RUN_TEST(test_root_cuts_may_leave_below_a_node);
    RUN_TEST(test_a_lifted_cover_closes_what_the_extended_cover_leaves);
    RUN_TEST(test_a_mir_cut_closes_the_halved_row_at_the_root);
    RUN_TEST(test_a_backtracking_dive_reaches_the_same_optimum);
    RUN_TEST(test_mir_cuts_at_the_nodes_keep_the_optimum);
    RUN_TEST(test_a_dive_bounded_by_the_gap_reaches_the_same_optimum);
    RUN_TEST(test_an_aggregated_mir_cut_closes_what_one_row_leaves);
    RUN_TEST(test_the_dive_heuristic_finds_the_first_incumbent);
    RUN_TEST(test_the_dive_heuristic_runs_below_the_root);
    RUN_TEST(test_the_feasibility_pump_finds_a_point_at_the_root);
    RUN_TEST(test_the_root_pump_stops_at_its_share_of_the_root);
    RUN_TEST(test_the_general_pump_reaches_a_general_integer_point);
    RUN_TEST(test_the_objective_pump_finds_a_better_root_point);
    RUN_TEST(test_the_pump_perturbs_a_rounding_that_repeats);
    RUN_TEST(test_rins_searches_the_incumbents_neighbourhood);
    RUN_TEST(test_a_time_limit_stops_the_root_between_its_solves);
    RUN_TEST(test_a_spent_time_limit_stops_the_tree_before_its_root);
    RUN_TEST(test_a_time_limit_never_reached_leaves_the_tree_as_it_was);
    RUN_TEST(test_a_work_limit_holds_through_the_symmetry_search);
    RUN_TEST(test_local_branching_searches_the_incumbents_neighbourhood);
    RUN_TEST(test_estimate_order_keeps_the_optimum_and_repeats);
    RUN_TEST(test_a_restart_keeps_the_optimum_and_repeats);
    RUN_TEST(test_a_node_whose_relaxation_fails_is_set_aside);
    RUN_TEST(test_a_round_of_nodes_is_the_same_on_any_thread_count);
    RUN_TEST(test_a_tree_of_dear_nodes_turns_to_rounds);
    RUN_TEST(test_a_tree_whose_bound_stays_does_not_turn_to_rounds);
    RUN_TEST(test_strong_branching_on_threads_keeps_the_tree);
    RUN_TEST(test_sub_mips_beside_the_rounds_keep_the_tree);
    RUN_TEST(test_node_cuts_on_the_lanes_keep_the_tree);
    RUN_TEST(test_a_round_calls_progress_only_on_the_calling_thread);
    RUN_TEST(test_conflicts_found_mid_round_reach_the_later_positions);
    RUN_TEST(test_a_lazy_row_added_mid_round_holds_at_the_later_nodes);
    RUN_TEST(test_a_callback_row_against_a_root_heuristics_point_keeps_the_answer);
    RUN_TEST(test_a_work_limit_stops_a_round_with_its_bound);
    RUN_TEST(test_a_dive_bounded_by_the_degradation_keeps_the_optimum);
    RUN_TEST(test_propagation_tightens_bounds_and_keeps_the_optimum);
    RUN_TEST(test_propagation_proves_a_row_infeasible);
    RUN_TEST(test_reduced_cost_fixing_keeps_the_optimum);
    RUN_TEST(test_the_pump_may_run_where_an_incumbent_exists);
    RUN_TEST(test_a_starting_point_and_a_cutoff);
    RUN_TEST(test_a_starting_point_moves_with_the_columns_it_speaks_for);
    RUN_TEST(test_a_semicontinuous_column_rests_at_zero_or_above_its_floor);
    RUN_TEST(test_a_semicontinuous_column_in_a_set_can_rest_at_zero);
    RUN_TEST(test_special_ordered_sets_branch_to_their_optimum);
    RUN_TEST(test_an_sos_member_that_cannot_be_zero);
    RUN_TEST(test_an_indicator_row_holds_only_while_its_column_says_so);
    RUN_TEST(test_clique_cuts_close_a_pairwise_conflict_at_the_root);
    RUN_TEST(test_coefficient_tightening_closes_a_loose_binary_row);
    RUN_TEST(test_coefficient_tightening_is_a_switch);
    RUN_TEST(test_probing_fixes_a_binary_that_fits_one_way_only);
    RUN_TEST(test_probing_keeps_a_bound_both_settings_imply);
    RUN_TEST(test_clique_fixing_at_a_node_shortens_the_tree);
    RUN_TEST(test_zero_half_cuts_close_an_odd_row_and_an_odd_cycle_at_the_root);
    RUN_TEST(test_node_mir_cuts_below_the_cut_depth_close_a_knapsack_tree);
    RUN_TEST(test_node_mir_cuts_stop_when_they_lift_no_bound);
    RUN_TEST(test_a_continuous_objective_held_by_differences_rounds_its_bound);
    RUN_TEST(test_a_node_relaxation_stops_once_its_bound_reaches_the_incumbent);
    RUN_TEST(test_reduced_costs_tighten_bounds_at_the_nodes);
    RUN_TEST(test_reduced_costs_tighten_general_integer_bounds_at_the_nodes);
    RUN_TEST(test_node_mir_cuts_skip_rows_of_whole_units);
    RUN_TEST(test_lattice_branching_closes_a_thin_knapsack_slab);
    RUN_TEST(test_a_search_at_the_bound_runs_and_keeps_the_optimum);
    RUN_TEST(test_lattice_branching_publishes_its_point_at_a_node_limit);
    RUN_TEST(test_lattice_branching_leaves_binaries_and_short_trees_alone);
    RUN_TEST(test_a_tree_stops_at_its_work_mark_unless_its_bound_has_passed);
    RUN_TEST(test_a_flow_cover_cut_closes_the_fixed_charge_row_at_the_root);
    RUN_TEST(test_hull_cuts_give_the_knapsack_row_its_integer_hull_at_the_root);
    RUN_TEST(test_a_mir_cut_on_a_mixed_row_measures_a_binary_from_its_far_bound);
    RUN_TEST(test_a_conflict_row_shortens_an_infeasible_tree);
    RUN_TEST(test_dual_proofs_shrink_a_parity_covering_tree);
    RUN_TEST(test_a_quadratic_objective_branches_on_barrier_relaxations);
    RUN_TEST(test_a_quadratic_objective_matches_enumeration);
    RUN_TEST(test_symmetry_does_not_swap_a_column_an_indicator_reads);
    RUN_TEST(test_an_indicator_column_wider_than_a_binary_still_branches);
    RUN_TEST(test_has_integer_is_the_one_rule_the_tree_reads);
    RUN_TEST(test_propagation_that_fixes_an_indicator_column_wakes_its_row);
    RUN_TEST(test_coefficient_tightening_shrinks_a_variable_upper_bound);
    RUN_TEST(test_coefficient_tightening_leaves_an_indicator_row_alone);
    RUN_TEST(test_a_whole_number_objective_rounds_the_bound_up);
    RUN_TEST(test_an_objective_on_a_step_from_an_offset_rounds_to_it);
    RUN_TEST(test_a_cost_on_a_continuous_column_keeps_the_bound_as_is);
    RUN_TEST(test_implied_bounds_fix_the_binary_a_flow_needs);
    RUN_TEST(test_rounding_away_from_the_locks_finds_a_first_point);
    RUN_TEST(test_network_cut_rounds_start_at_fifty_linked_columns);
    RUN_TEST(test_a_quadratic_node_without_an_interior_still_solves);
    RUN_TEST(test_a_quadratic_objective_breaks_the_symmetry);
    RUN_TEST(test_the_symmetry_search_finds_the_groups_of_a_partition_with_twins);
    RUN_TEST(test_an_infeasible_quadratic_model_says_so);
    RUN_TEST(test_a_cut_never_shuts_out_every_point);
    RUN_TEST(test_a_conflict_rests_only_on_rows_that_always_hold);
    RUN_TEST(test_a_node_whose_tableau_cannot_be_read_skips_its_cuts);
    RUN_TEST(test_a_node_row_that_cuts_nothing_off_leaves_the_answer);
    RUN_TEST(test_a_maximisation_pumps_like_its_negated_minimisation);
    RUN_TEST(test_a_maximisation_searches_the_symmetry_as_its_minimisation);
    RUN_TEST(test_tightening_leaves_no_coefficient_its_slack_hides);
    return UNITY_END();
}
