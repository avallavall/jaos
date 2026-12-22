/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

constexpr int64_t MOST = 200;
constexpr int ROUNDS = 400;

static uint64_t state;

static uint64_t draw(void)
{
    state += UINT64_C(0x9e3779b97f4a7c15);
    uint64_t z = state;
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}

static double value(void)
{
    switch (draw() % 10) {
    case 0: return 0.0;
    case 1: return -0.0;
    case 2: return 1e-10;
    case 3: return -1e-9;
    case 4: return (double)(int64_t)(draw() % 5) - 2.0;
    default: return ((double)(draw() >> 11) * 0x1p-53 - 0.5) * 8.0;
    }
}

static double positive(void)
{
    const double v = fabs(value());
    return v > 0.0 ? v : 0.5;
}

typedef struct {
    int64_t n;
    jm_var_status status[MOST];
    double alpha[MOST], lo[MOST], up[MOST], d[MOST], cost[MOST], shift[MOST];
} vars;

static vars drawn(int64_t n)
{
    vars v = {.n = n};
    for (int64_t j = 0; j < n; j++) {
        v.status[j] = (jm_var_status)(draw() % 4);
        v.alpha[j] = value();
        v.d[j] = value();
        v.cost[j] = value();
        v.shift[j] = value();
        v.lo[j] = draw() % 4 == 0 ? -INFINITY : value();
        v.up[j] = draw() % 4 == 0 ? INFINITY
                  : draw() % 3 == 0 ? v.lo[j] : v.lo[j] + positive();
    }
    return v;
}

static jm_vec_vars view(vars *v)
{
    return (jm_vec_vars){.n = v->n, .status = v->status, .lo = v->lo,
                         .up = v->up, .d = v->d, .cost = v->cost,
                         .shift = v->shift};
}

static void same(const void *a, const void *b, int64_t n, size_t size)
{
    if (n > 0)
        TEST_ASSERT_EQUAL_MEMORY(a, b, (size_t)n * size);
}

static bool skip(void)
{
    if (jm_vec_wide())
        return false;
    TEST_IGNORE_MESSAGE("this machine has no AVX2");
    return true;
}

static void test_the_wide_ratio_test_admits_what_the_plain_one_does(void)
{
    if (skip())
        return;
    state = 1;
    for (int r = 0; r < ROUNDS; r++) {
        vars v = drawn((int64_t)(draw() % (uint64_t)(MOST + 1)));
        const jm_vec_vars x = view(&v);
        int64_t ca[MOST], cb[MOST];
        double na[MOST], nb[MOST], da[MOST], db[MOST], ra[MOST], rb[MOST];
        const jm_vec_cands a = {ca, na, da, ra}, b = {cb, nb, db, rb};
        const int64_t k = jm_vec_admit_plain(&x, v.alpha, 1e-9, r % 2, &a);
        TEST_ASSERT_EQUAL_INT64(
            k, jm_vec_admit_wide(&x, v.alpha, 1e-9, r % 2, &b));
        same(ca, cb, k, sizeof *ca);
        same(na, nb, k, sizeof *na);
        same(da, db, k, sizeof *da);
        same(ra, rb, k, sizeof *ra);
    }
}

static void test_the_wide_dual_step_moves_the_same_bits(void)
{
    if (skip())
        return;
    state = 2;
    for (int r = 0; r < ROUNDS; r++) {
        vars a = drawn((int64_t)(draw() % (uint64_t)(MOST + 1)));
        vars b = a;
        const jm_vec_vars xa = view(&a), xb = view(&b);
        const double step = value();
        jm_vec_duals_plain(&xa, a.alpha, step, r % 3 != 0);
        jm_vec_duals_wide(&xb, b.alpha, step, r % 3 != 0);
        same(a.d, b.d, a.n, sizeof *a.d);
        same(a.cost, b.cost, a.n, sizeof *a.cost);
        same(a.shift, b.shift, a.n, sizeof *a.shift);
    }
}

static void test_the_wide_pick_takes_the_same_candidate(void)
{
    if (skip())
        return;
    state = 3;
    for (int r = 0; r < ROUNDS; r++) {
        const int64_t n = 1 + (int64_t)(draw() % (uint64_t)MOST);
        double num[MOST], den[MOST], a[MOST], b[MOST];
        for (int64_t k = 0; k < n; k++) {
            num[k] = fabs(value());
            den[k] = draw() % 3 == 0 ? 1.0 : positive();
        }
        const double wa = jm_vec_window_plain(n, num, den, 1e-7);
        const double wb = jm_vec_window_wide(n, num, den, 1e-7);
        same(&wa, &wb, 1, sizeof wa);
        TEST_ASSERT_EQUAL_INT64(jm_vec_widest_plain(n, num, den, wa),
                                jm_vec_widest_wide(n, num, den, wa));
        TEST_ASSERT_EQUAL_INT64(jm_vec_widest_plain(n, num, den, -1.0),
                                jm_vec_widest_wide(n, num, den, -1.0));
        jm_vec_ratios_plain(n, num, den, a);
        jm_vec_ratios_wide(n, num, den, b);
        same(a, b, n, sizeof *a);
        TEST_ASSERT_EQUAL_INT64(jm_vec_least_plain(n, a),
                                jm_vec_least_wide(n, a));
        for (int64_t k = 0; k < n; k++)
            a[k] = INFINITY;
        TEST_ASSERT_EQUAL_INT64(-1, jm_vec_least_wide(n, a));
        if (n > 2) {
            a[n - 1] = a[n / 2] = 3.0;
            TEST_ASSERT_EQUAL_INT64(jm_vec_least_plain(n, a),
                                    jm_vec_least_wide(n, a));
        }
    }
}

static void test_the_wide_violations_and_weights_hold_the_same_bits(void)
{
    if (skip())
        return;
    state = 4;
    for (int r = 0; r < ROUNDS; r++) {
        vars v = drawn((int64_t)(draw() % (uint64_t)(MOST + 1)));
        double a[MOST], b[MOST];
        uint64_t ba[MOST / 64 + 1] = {0}, bb[MOST / 64 + 1] = {0};
        jm_vec_violations_plain(v.n, v.lo, v.up, v.d, 1e-9, a, ba);
        jm_vec_violations_wide(v.n, v.lo, v.up, v.d, 1e-9, b, bb);
        same(a, b, v.n, sizeof *a);
        same(ba, bb, (v.n + 63) / 64, sizeof *ba);

        const uint64_t in[MOST / 64 + 1] = {draw(), draw(), draw() & draw()};
        const double start = r % 2;
        const double sa = jm_vec_squares_plain(v.n, v.alpha, in, start);
        const double sb = jm_vec_squares_wide(v.n, v.alpha, in, start);
        same(&sa, &sb, 1, sizeof sa);

        for (int64_t k = 0; k < v.n; k++)
            a[k] = b[k] = positive();
        const double pivot = positive(), wr = positive();
        jm_vec_weights_plain(v.n, a, v.alpha, v.d, pivot, wr, 1e-4);
        jm_vec_weights_wide(v.n, b, v.alpha, v.d, pivot, wr, 1e-4);
        same(a, b, v.n, sizeof *a);
        jm_vec_raise_plain(v.n, a, v.alpha, pivot, wr);
        jm_vec_raise_wide(v.n, b, v.alpha, pivot, wr);
        same(a, b, v.n, sizeof *a);
    }
}

static void test_the_plain_ratio_test_keeps_the_sides_that_block(void)
{
    double alpha[5] = {1.0, -1.0, 1.0, 1e-12, 2.0};
    jm_var_status status[5] = {JM_AT_LOWER, JM_AT_LOWER, JM_AT_UPPER,
                               JM_AT_LOWER, JM_FREE};
    double lo[5] = {0.0, 0.0, 0.0, 0.0, -INFINITY};
    double up[5] = {1.0, 2.0, 1.0, 1.0, INFINITY};
    double d[5] = {3.0, 4.0, -5.0, 1.0, 7.0}, cost[5] = {0}, shift[5] = {0};
    const jm_vec_vars x = {5, status, lo, up, d, cost, shift};
    int64_t cand[5];
    double num[5], den[5], range[5];
    const jm_vec_cands out = {cand, num, den, range};
    TEST_ASSERT_EQUAL_INT64(2, jm_vec_admit(&x, alpha, 1e-9, false, &out));
    TEST_ASSERT_EQUAL_INT64(0, cand[0]);
    TEST_ASSERT_EQUAL_DOUBLE(3.0, num[0]);
    TEST_ASSERT_EQUAL_DOUBLE(1.0, range[0]);
    TEST_ASSERT_EQUAL_INT64(4, cand[1]);
    TEST_ASSERT_EQUAL_DOUBLE(0.0, num[1]);
    TEST_ASSERT_EQUAL_INT64(3, jm_vec_admit(&x, alpha, 1e-9, true, &out));
    TEST_ASSERT_EQUAL_INT64(1, cand[0]);
    TEST_ASSERT_EQUAL_INT64(2, cand[1]);
    TEST_ASSERT_EQUAL_DOUBLE(5.0, num[1]);
}

static void test_the_wide_block_loops_sum_the_same_bits(void)
{
    enum { ROWS = 37, COLS = 11 };
    static double a[COLS][ROWS + 3], x[ROWS], by[4 * COLS];
    static double one[4 * ROWS], two[4 * ROWS];
    state = 77;
    for (int round = 0; round < ROUNDS; round++) {
        const int64_t n = (int64_t)(draw() % (ROWS + 1));
        const int64_t k = (int64_t)(draw() % (COLS + 1));
        const double *col[COLS];
        for (int64_t i = 0; i < COLS; i++) {
            col[i] = a[i] + draw() % 4;
            for (int64_t r = 0; r < ROWS + 3; r++)
                a[i][r] = value();
        }
        for (int64_t r = 0; r < ROWS; r++)
            x[r] = value();
        for (int64_t i = 0; i < 4 * COLS; i++)
            by[i] = value();
        memset(one, 0, sizeof one);
        memset(two, 0, sizeof two);
        jm_vec_four_plain(n, k, col, by, one);
        jm_vec_four_wide(n, k, col, by, two);
        TEST_ASSERT_EQUAL_MEMORY(one, two, sizeof one);
        jm_vec_sum_plain(n, k, col, by, one);
        jm_vec_sum_wide(n, k, col, by, two);
        TEST_ASSERT_EQUAL_MEMORY(one, two, sizeof one);
        jm_vec_dots_plain(n, k, col, x, one);
        jm_vec_dots_wide(n, k, col, x, two);
        TEST_ASSERT_EQUAL_MEMORY(one, two, sizeof one);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_wide_ratio_test_admits_what_the_plain_one_does);
    RUN_TEST(test_the_wide_dual_step_moves_the_same_bits);
    RUN_TEST(test_the_wide_pick_takes_the_same_candidate);
    RUN_TEST(test_the_wide_violations_and_weights_hold_the_same_bits);
    RUN_TEST(test_the_plain_ratio_test_keeps_the_sides_that_block);
    RUN_TEST(test_the_wide_block_loops_sum_the_same_bits);
    return UNITY_END();
}
