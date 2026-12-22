/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr int MOST = 32;

void setUp(void) {}
void tearDown(void) {}

static jaos_model *fresh(void)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    return m;
}

static int64_t column(jaos_model *m, double cost, double lo, double up)
{
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_add_cols(m, 1, &cost, &lo, &up, 0, nullptr, nullptr, nullptr));
    return jaos_num_col(m) - 1;
}

static void row(jaos_model *m, double lo, double up, int64_t n,
                const int64_t *cols, const double *vals)
{
    const int64_t start[2] = {0, n};
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_add_rows(m, 1, &lo, &up, n, start, cols, vals));
}

static void expcone(jaos_model *m, int64_t u, int64_t v, int64_t w)
{
    const int64_t c[3] = {u, v, w};
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_add_cone(m, JAOS_CONE_EXPONENTIAL, 3, c));
}

static jaos_solve_status solved(jaos_model *m, double *obj)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_solve(m), jaos_model_error(m));
    const jaos_solve_status st = jaos_status_of(m);
    if (st == JAOS_SOLVE_OPTIMAL)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, obj));
    return st;
}

static void checks(jaos_model *m)
{
    double x[MOST], y[MOST], z[MOST] = {0.0};
    TEST_ASSERT_TRUE(jaos_num_col(m) <= MOST && jaos_num_row(m) <= MOST);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, y, nullptr));
    int64_t at = 0;
    for (int64_t k = 0; k < jaos_num_cones(m); k++) {
        int64_t n = 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_cone(m, k, nullptr, &n, nullptr));
        TEST_ASSERT_TRUE(at + n <= MOST);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_cone_dual(m, k, z + at));
        at += n;
    }
    jaos_check_report r;
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_check_conic_solution(m, x, y, z, 1e-9, &r));
    TEST_ASSERT_TRUE(r.primal_feasible);
    TEST_ASSERT_TRUE(r.dual_feasible);
    z[0] = -z[0] - 1.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_check_conic_solution(m, x, y, z, 1e-6, &r));
    TEST_ASSERT_FALSE(r.dual_feasible);
}

static void test_the_logarithm_and_the_exponential(void)
{
    for (int i = -3000; i <= 3000; i++) {
        const double x = 0.23 * i + 0.0137;
        TEST_ASSERT_DOUBLE_WITHIN(6e-16 * exp(x), exp(x), jm_exp(x));
        const double t = exp(0.1 * x);
        TEST_ASSERT_DOUBLE_WITHIN(4e-16 * (fabs(log(t)) + 1e-300), log(t),
                                  jm_ln(t));
        const double s = 0.0001 * i * 0.33;
        TEST_ASSERT_DOUBLE_WITHIN(4e-16 * fabs(log1p(s)), log1p(s), jm_ln1p(s));
    }
    TEST_ASSERT_TRUE(jm_exp(800.0) == INFINITY);
    TEST_ASSERT_TRUE(jm_exp(-800.0) == 0.0);
    TEST_ASSERT_TRUE(jm_exp(0.0) == 1.0);
    TEST_ASSERT_TRUE(jm_ln(1.0) == 0.0);
    TEST_ASSERT_TRUE(jm_ln(0.0) == -INFINITY);
    TEST_ASSERT_TRUE(isnan(jm_ln(-1.0)));
}

static void test_two_exponentials_meet_at_four(void)
{
    for (int side = 0; side < 2; side++) {
        jaos_model *m = fresh();
        const double sg = side == 0 ? 1.0 : -1.0;
        if (side == 1)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_objective_sense(m, JAOS_MAXIMIZE));
        const int64_t x = column(m, 0.0, -INFINITY, INFINITY);
        const int64_t one = column(m, 0.0, 1.0, 1.0);
        for (int k = 0; k < 2; k++) {
            const int64_t u = column(m, sg, -INFINITY, INFINITY);
            const int64_t w = column(m, 0.0, -INFINITY, INFINITY);
            const double b = k == 0 ? 0.0 : log(4.0);
            row(m, b, b, 2, (int64_t[]){w, x}, (double[]){1.0, k == 0 ? -1.0 : 1.0});
            expcone(m, u, one, w);
        }
        double obj = 0.0, v[MOST];
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, solved(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-12, 4.0 * sg, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, v, nullptr, nullptr, nullptr));
        TEST_ASSERT_DOUBLE_WITHIN(1e-8, log(2.0), v[x]);
        checks(m);
        jaos_model_free(m);
    }
}

static void test_the_largest_box_of_a_given_surface(void)
{
    const double area = 6.0 * 6.25;
    jaos_model *m = fresh();
    int64_t x[3], u[3];
    for (int k = 0; k < 3; k++)
        x[k] = column(m, -1.0, -INFINITY, INFINITY);
    const int64_t one = column(m, 0.0, 1.0, 1.0);
    for (int k = 0; k < 3; k++) {
        u[k] = column(m, 0.0, -INFINITY, INFINITY);
        const int64_t w = column(m, 0.0, -INFINITY, INFINITY);
        row(m, 0.0, 0.0, 3, (int64_t[]){w, x[k], x[(k + 1) % 3]},
            (double[]){1.0, -1.0, -1.0});
        expcone(m, u[k], one, w);
    }
    row(m, -INFINITY, area / 2.0, 3, u, (double[]){1.0, 1.0, 1.0});
    double obj = 0.0, v[MOST];
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, solved(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, -3.0 * log(2.5), obj);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, v, nullptr, nullptr, nullptr));
    for (int k = 0; k < 3; k++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-10, log(2.5), v[x[k]]);
    checks(m);
    jaos_model_free(m);
}

static void test_the_logarithm_of_a_sum_of_exponentials(void)
{
    const double a[5] = {3.0, -1.0, 0.5, 2.5, -40.0};
    jaos_model *m = fresh();
    const int64_t t = column(m, 1.0, -INFINITY, INFINITY);
    const int64_t one = column(m, 0.0, 1.0, 1.0);
    int64_t u[5];
    double sum = 0.0;
    for (int k = 0; k < 5; k++) {
        u[k] = column(m, 0.0, -INFINITY, INFINITY);
        const int64_t w = column(m, 0.0, -INFINITY, INFINITY);
        row(m, a[k], a[k], 2, (int64_t[]){w, t}, (double[]){1.0, 1.0});
        expcone(m, u[k], one, w);
        sum += exp(a[k]);
    }
    row(m, -INFINITY, 1.0, 5, u, (double[]){1.0, 1.0, 1.0, 1.0, 1.0});
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, solved(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, log(sum), obj);
    checks(m);
    jaos_model_free(m);
}

static void test_the_entropy_and_the_relative_entropy(void)
{
    jaos_model *m = fresh();
    double ones[7], obj = 0.0, v[MOST];
    int64_t p[7];
    const int64_t one = column(m, 0.0, 1.0, 1.0);
    for (int k = 0; k < 7; k++) {
        ones[k] = 1.0;
        p[k] = column(m, 0.0, 0.0, INFINITY);
        const int64_t w = column(m, 1.0, -INFINITY, INFINITY);
        expcone(m, one, p[k], w);
    }
    row(m, 1.0, 1.0, 7, p, ones);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_objective_sense(m, JAOS_MAXIMIZE));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, solved(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, log(7.0), obj);
    checks(m);
    jaos_model_free(m);

    const double q[4] = {0.1, 0.2, 0.3, 0.4}, held = 0.55;
    for (int bound = 0; bound < 2; bound++) {
        m = fresh();
        for (int k = 0; k < 4; k++) {
            const int64_t u = column(m, 0.0, q[k], q[k]);
            const double lo = bound == 1 && k == 0 ? held : 0.0;
            p[k] = column(m, 0.0, lo, INFINITY);
            const int64_t w = column(m, -1.0, -INFINITY, INFINITY);
            expcone(m, u, p[k], w);
        }
        row(m, 1.0, 1.0, 4, p, (double[]){1.0, 1.0, 1.0, 1.0});
        const double want = bound == 0 ? 0.0
            : held * log(held / q[0]) + (1.0 - held) *
              log((1.0 - held) / (1.0 - q[0]));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, solved(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-10, want, obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_solution(m, v, nullptr, nullptr, nullptr));
        for (int k = 1; k < 4; k++)
            TEST_ASSERT_DOUBLE_WITHIN(1e-6,
                bound == 0 ? q[k] : q[k] * (1.0 - held) / (1.0 - q[0]), v[p[k]]);
        checks(m);
        jaos_model_free(m);
    }
}

static void test_it_stands_beside_the_other_cones_and_quadratics(void)
{
    const double omega = 0.56714329040978387;
    for (int kind = 0; kind < 3; kind++) {
        jaos_model *m = fresh();
        const int64_t u = column(m, kind == 2 ? 0.0 : 1.0, -INFINITY, INFINITY);
        const int64_t one = column(m, 0.0, 1.0, 1.0);
        const int64_t w = column(m, kind == 2 ? -1.0 : 0.0, -INFINITY, INFINITY);
        double want = 0.5 * omega * omega + omega;
        if (kind == 0) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_quadratic(m, w, 1.0));
        } else if (kind == 1) {
            const int64_t t = column(m, 1.0, -INFINITY, INFINITY);
            const int64_t d = column(m, 0.0, -INFINITY, INFINITY);
            row(m, 1.0, 1.0, 2, (int64_t[]){d, w}, (double[]){1.0, 1.0});
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_add_cone(m, JAOS_CONE_QUADRATIC, 2, (int64_t[]){t, d}));
            want = 2.0;
        } else {
            row(m, -INFINITY, 4.0, 0, nullptr, nullptr);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_set_row_quadratic(m, 0, 1, &u, &u, (double[]){2.0}));
            want = -log(2.0);
        }
        expcone(m, u, one, w);
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, solved(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, want, obj);
        jaos_model_free(m);
    }
}

static void test_a_cone_with_no_room_is_certified_infeasible(void)
{
    jaos_model *m = fresh();
    const int64_t u = column(m, 0.0, -INFINITY, 2.0);
    const int64_t v = column(m, 0.0, 1.0, 1.0);
    const int64_t w = column(m, 1.0, 0.7, INFINITY);
    expcone(m, u, v, w);
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, solved(m, &obj));
    double z[3];
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_cone_dual(m, 0, z));
    jaos_certificate_report r;
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_check_conic_certificate(m, nullptr, z, 1e-7, &r));
    TEST_ASSERT_TRUE(r.certified);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(m, w, 0.69, INFINITY));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, solved(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.69, obj);
    jaos_model_free(m);
}

static void test_a_direction_inside_the_cone_is_a_ray(void)
{
    jaos_model *m = fresh();
    const int64_t u = column(m, -1.0, -INFINITY, INFINITY);
    const int64_t v = column(m, 0.0, 0.0, INFINITY);
    const int64_t w = column(m, 0.0, -1.0, INFINITY);
    expcone(m, u, v, w);
    double obj = 0.0, d[3];
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_UNBOUNDED, solved(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_unbounded_ray(m, d));
    jaos_ray_report r;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_ray(m, d, 1e-7, &r));
    TEST_ASSERT_TRUE(r.certified);
    jaos_model_free(m);
}

static jaos_model *monomials(double cost, int n, const double *slope,
                             const double *shift, double most)
{
    jaos_model *m = fresh();
    const int64_t x = column(m, cost, -INFINITY, INFINITY);
    const int64_t one = column(m, 0.0, 1.0, 1.0);
    for (int k = 0; k < n; k++) {
        const int64_t u = column(m, 0.0, -INFINITY, INFINITY);
        const int64_t w = column(m, 0.0, -INFINITY, INFINITY);
        row(m, shift[k], shift[k], 2, (int64_t[]){w, x},
            (double[]){1.0, -slope[k]});
        row(m, -INFINITY, most, 1, &u, (double[]){1.0});
        expcone(m, u, one, w);
    }
    return m;
}

static void test_two_monomials_that_no_point_meets(void)
{
    for (double gap = 1e-3; gap < 200.0; gap *= 5.0) {
        jaos_model *m = monomials(0.0, 3, (double[]){1.0, -1.0, 0.5},
                                  (double[]){0.3, gap - 0.3, -2.0}, 1.0);
        double obj = 0.0, y[MOST], z[MOST];
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, solved(m, &obj));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_certificate(m, y));
        for (int64_t k = 0; k < 3; k++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_cone_dual(m, k, z + 3 * k));
        jaos_certificate_report r;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_check_conic_certificate(m, y, z, 1e-7, &r));
        TEST_ASSERT_TRUE(r.certified);
        jaos_model_free(m);
    }
}

static void test_a_variable_that_grows_for_ever(void)
{
    jaos_model *m = monomials(-1.0, 3, (double[]){-1.0, -2.0, -0.5},
                              (double[]){0.3, 1.0, -2.0}, 0.5);
    double obj = 0.0, d[MOST];
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_UNBOUNDED, solved(m, &obj));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_unbounded_ray(m, d));
    jaos_ray_report r;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_ray(m, d, 1e-7, &r));
    TEST_ASSERT_TRUE(r.certified);
    jaos_model_free(m);
}

static jaos_model *plain(void)
{
    jaos_model *m = fresh();
    const int64_t u = column(m, 1.0, -INFINITY, INFINITY);
    const int64_t v = column(m, 0.0, 1.0, 1.0);
    const int64_t w = column(m, 0.0, 2.0, 2.0);
    expcone(m, u, v, w);
    return m;
}

static void says(jaos_model *m, const char *want)
{
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(jaos_model_error(m), want),
                                 jaos_model_error(m));
}

static void test_what_it_does_not_take_is_refused_by_name(void)
{
    jaos_model *m = plain();
    const int64_t c[4] = {0, 1, 2, 3};
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
        jaos_add_cone(m, JAOS_CONE_EXPONENTIAL, 2, c));
    says(m, "three columns");
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
        jaos_add_cone(m, (jaos_cone_type)4, 3, c));
    says(m, "exponential");
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_solve(m));
    says(m, "exponential cones");
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, false));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 2, true));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_solve(m));
    says(m, "exponential cones");
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 2, false));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
        jaos_write_nl(m, "build/te_no.nl"));
    says(m, "exponential cones");
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
        jaos_write_lp(m, "build/te_no.lp"));
    says(m, "cones");
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
        jaos_read_mps(m, "tests/data/e_expcone_short.mps"));
    says(m, "holds three");
    jaos_model_free(m);
}

static void test_the_formats_and_a_copy_carry_it(void)
{
    jaos_model *m = plain();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_write_cbf(m, "build/te_exp.cbf"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_write_mps(m, "build/te_exp.mps"));
    for (int way = 0; way < 3; way++) {
        jaos_model *q = nullptr;
        if (way == 2) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &q));
        } else {
            q = fresh();
            TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK,
                way == 0 ? jaos_read_cbf(q, "build/te_exp.cbf")
                         : jaos_read_mps(q, "build/te_exp.mps"),
                jaos_model_error(q));
        }
        jaos_cone_type t = JAOS_CONE_QUADRATIC;
        int64_t n = 0, c[3];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_cone(q, 0, &t, &n, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_CONE_EXPONENTIAL, t);
        TEST_ASSERT_EQUAL_INT(3, n);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_cone(q, 0, nullptr, nullptr, c));
        double obj = 0.0, z[3];
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, solved(q, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-13, exp(2.0), obj);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_cone_dual(q, 0, z));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, z[0]);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, exp(2.0), z[1]);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, -exp(2.0), z[2]);
        jaos_model_free(q);
    }
    remove("build/te_exp.cbf");
    remove("build/te_exp.mps");
    jaos_model_free(m);
}

static void test_a_geometric_program_of_cblib_s_shape_reads(void)
{
    jaos_model *m = fresh();
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK,
        jaos_read_cbf(m, "tests/data/g_cbf_exp.cbf"), jaos_model_error(m));
    TEST_ASSERT_EQUAL_INT(3, jaos_num_cones(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, solved(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-11, 3.0 * log(2.0), obj);
    checks(m);
    jaos_model_free(m);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_logarithm_and_the_exponential);
    RUN_TEST(test_two_exponentials_meet_at_four);
    RUN_TEST(test_the_largest_box_of_a_given_surface);
    RUN_TEST(test_the_logarithm_of_a_sum_of_exponentials);
    RUN_TEST(test_the_entropy_and_the_relative_entropy);
    RUN_TEST(test_it_stands_beside_the_other_cones_and_quadratics);
    RUN_TEST(test_a_cone_with_no_room_is_certified_infeasible);
    RUN_TEST(test_a_direction_inside_the_cone_is_a_ray);
    RUN_TEST(test_two_monomials_that_no_point_meets);
    RUN_TEST(test_a_variable_that_grows_for_ever);
    RUN_TEST(test_what_it_does_not_take_is_refused_by_name);
    RUN_TEST(test_the_formats_and_a_copy_carry_it);
    RUN_TEST(test_a_geometric_program_of_cblib_s_shape_reads);
    return UNITY_END();
}
