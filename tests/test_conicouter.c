/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

constexpr int64_t N = 8;
constexpr int64_t INTS = 3;

typedef struct {
    double cost[8], lo[8], hi[8], rlo[3], rhi[3], value[24], quad[8];
    int64_t start[9], index[24], rows;
    int64_t cone[6], members;
    int type;
    bool ball, paired;
    jaos_obj_sense sense;
} shape;

static shape drawn(uint64_t seed)
{
    rng = seed * 0x9e3779b97f4a7c15ull;
    shape s = { .sense = seed % 3 == 0 ? JAOS_MAXIMIZE : JAOS_MINIMIZE };
    const double sign = s.sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    s.type = draw(0, 1) == 1 ? JAOS_CONE_ROTATED : JAOS_CONE_QUADRATIC;
    s.members = draw(4, 6);
    const int64_t heads = s.type == JAOS_CONE_ROTATED ? 2 : 1;
    for (int64_t t = 0; t < s.members; t++)
        s.cone[t] = t < heads ? N - 1 - t : t - heads;
    s.ball = draw(0, 1) == 1;
    s.paired = draw(0, 1) == 1;
    s.rows = 3;
    int64_t nz = 0;
    for (int64_t j = 0; j < N; j++) {
        const bool head = j >= N - heads;
        s.cost[j] = sign * (head ? (double)draw(1, 4) : (double)draw(-6, 6) / 2.0);
        s.lo[j] = head ? 0.0 : (double)draw(-2, 0);
        s.hi[j] = head ? 40.0 : s.lo[j] + (double)draw(1, 3);
        s.quad[j] = (double)draw(1, 3);
        for (int64_t i = 0; i < 2; i++)
            if (draw(0, 1) == 1) {
                s.index[nz] = i;
                s.value[nz++] = (double)draw(-2, 3) + 0.5;
            }
        s.start[j + 1] = nz;
    }
    s.rlo[0] = -INFINITY;
    s.rhi[0] = (double)draw(2, 9);
    s.rlo[1] = (double)draw(-9, 1);
    s.rhi[1] = INFINITY;
    s.rlo[2] = -INFINITY;
    s.rhi[2] = s.ball ? (double)draw(40, 400) : INFINITY;
    return s;
}

static jaos_model *built(const shape *s)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, s->rows, s->sense, 0.0, s->cost, s->lo, s->hi, s->rlo,
                     s->rhi, s->start[N], s->start, s->index, s->value));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cone(m, s->type, s->members, s->cone));
    if (s->ball) {
        int64_t a[9], b[9];
        double v[9];
        int64_t n = 0;
        for (int64_t j = 0; j < N; j++) {
            a[n] = b[n] = j;
            v[n++] = s->quad[j];
        }
        if (s->paired) {
            a[n] = 0;
            b[n] = 1;
            v[n++] = -0.5;
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_quadratic(m, 2, n, a, b, v));
    }
    return m;
}

static void listen(void *user, jaos_log_level level, const char *text)
{
    (void)level;
    *(int64_t *)user += strstr(text, "the linear tree ends") != nullptr;
}

static double by_hand(const shape *s, bool *feasible)
{
    double best = INFINITY;
    const double sign = s->sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
    int64_t at[3] = {0, 0, 0};
    for (;;) {
        jaos_model *m = built(s);
        bool inside = true;
        for (int64_t j = 0; j < INTS; j++) {
            const double v = s->lo[j] + (double)at[j];
            inside = inside && v <= s->hi[j];
            if (inside)
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(m, j, v, v));
        }
        if (inside) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            double obj = 0.0;
            if (jaos_status_of(m) == JAOS_SOLVE_OPTIMAL) {
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
                best = fmin(best, sign * obj);
            }
        }
        jaos_model_free(m);
        int64_t j = 0;
        while (j < INTS && ++at[j] > 3)
            at[j++] = 0;
        if (j == INTS)
            break;
    }
    *feasible = best < INFINITY;
    return sign * best;
}

static void test_the_linear_tree_finds_what_enumeration_finds(void)
{
    int64_t ends = 0, optimal = 0;
    for (uint64_t seed = 1; seed <= 60; seed++) {
        const shape s = drawn(seed);
        bool feasible = false;
        const double want = by_hand(&s, &feasible);
        jaos_model *m = built(&s);
        for (int64_t j = 0; j < INTS; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        m->cfg.conic_outer_after = 1;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, listen, &ends));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        char what[32];
        (void)snprintf(what, sizeof what, "seed %d", (int)seed);
        TEST_ASSERT_EQUAL_INT_MESSAGE(
            feasible ? JAOS_SOLVE_OPTIMAL : JAOS_SOLVE_INFEASIBLE, jaos_status_of(m),
            what);
        if (feasible) {
            double obj = 0.0, x[8];
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-5 * (1.0 + fabs(want)), want, obj,
                                              what);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jaos_solution(m, x, nullptr, nullptr, nullptr));
            jaos_check_report r;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, nullptr, 1e-6, &r));
            TEST_ASSERT_TRUE_MESSAGE(r.primal_feasible, what);
            optimal++;
        }
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(optimal >= 20);
    TEST_ASSERT_TRUE(ends >= 20);
}

static jaos_model *wide(int64_t n, bool chain, double *objective)
{
    double *cost = calloc((size_t)n, sizeof *cost);
    double *lo = calloc((size_t)n, sizeof *lo), *hi = calloc((size_t)n, sizeof *hi);
    double *one = calloc((size_t)n, sizeof *one);
    double *v = calloc(2 * (size_t)n, sizeof *v);
    int64_t *start = calloc((size_t)n + 1, sizeof *start);
    int64_t *index = calloc((size_t)n, sizeof *index);
    int64_t *a = calloc(2 * (size_t)n, sizeof *a), *b = calloc(2 * (size_t)n, sizeof *b);
    TEST_ASSERT_TRUE(cost && lo && hi && one && v && start && index && a && b);
    double sum = 0.0;
    int64_t nz = 0;
    for (int64_t j = 0; j < n; j++) {
        cost[j] = -(double)(1 + j % 5);
        lo[j] = -INFINITY;
        hi[j] = INFINITY;
        start[j + 1] = j + 1;
        index[j] = 1;
        one[j] = 1.0;
        const double q = (double)(2 + j % 3);
        a[nz] = b[nz] = j;
        v[nz++] = q;
        sum += cost[j] * cost[j] / q;
        if (chain && j + 1 < n) {
            a[nz] = j;
            b[nz] = j + 1;
            v[nz++] = -0.5;
        }
    }
    const double rlo[2] = {-INFINITY, -1e7}, rhi[2] = {(double)n, INFINITY};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_load_lp(m, n, 2, JAOS_MINIMIZE, 0.0, cost, lo, hi,
                                                rlo, rhi, n, start, index, one));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_quadratic(m, 0, nz, a, b, v));
    *objective = -sqrt(2.0 * (double)n * sum);
    free(cost); free(lo); free(hi); free(one); free(v);
    free(start); free(index); free(a); free(b);
    return m;
}

static void test_a_row_of_squares_over_many_columns_is_split(void)
{
    for (int64_t n = 400; n <= 4000; n += 3600) {
        double want = 0.0, got = 0.0, dual[2];
        jaos_model *m = wide(n, false, &want);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &got));
        TEST_ASSERT_DOUBLE_WITHIN(1e-5 * fabs(want), want, got);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, nullptr, nullptr, dual, nullptr));
        TEST_ASSERT_DOUBLE_WITHIN(1e-5, want / (2.0 * (double)n), dual[0]);
        jaos_model_free(m);
    }
}

static void test_a_linked_row_over_many_columns_is_split_by_its_factor(void)
{
    for (int64_t n = 320; n <= 3200; n *= 10) {
        double unused = 0.0;
        jaos_model *m = wide(n, true, &unused);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double *x = calloc((size_t)n, sizeof *x), y[2];
        TEST_ASSERT_NOT_NULL(x);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solution(m, x, nullptr, y, nullptr));
        jaos_check_report r;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_solution(m, x, y, 1e-6, &r));
        TEST_ASSERT_TRUE(r.primal_feasible && r.dual_feasible);
        free(x);
        jaos_model_free(m);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_linear_tree_finds_what_enumeration_finds);
    RUN_TEST(test_a_row_of_squares_over_many_columns_is_split);
    RUN_TEST(test_a_linked_row_over_many_columns_is_split_by_its_factor);
    return UNITY_END();
}
