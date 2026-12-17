/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

static uint64_t rng;

static int64_t pick(int64_t lo, int64_t hi)
{
    rng ^= rng >> 12;
    rng ^= rng << 25;
    rng ^= rng >> 27;
    return lo + (int64_t)((rng * 0x2545f4914f6cdd1du >> 33) %
                          (uint64_t)(hi - lo + 1));
}

static void random_int(jm_bigint *v, int64_t bits)
{
    jm_nat part = {0};
    jm_bigint_set_i64(v, pick(1, 0x7fffffff));
    for (int64_t have = 31; have < bits; have += 31) {
        jm_nat_set_u64(&part, (uint64_t)pick(0, 0x7fffffff));
        TEST_ASSERT_TRUE(jm_nat_shl(&v->mag, &v->mag, 31));
        TEST_ASSERT_TRUE(jm_nat_add(&v->mag, &v->mag, &part));
    }
    v->sign = pick(0, 1) == 1 ? 1 : -1;
    jm_nat_free(&part);
}

typedef struct {
    int64_t k, *start, *row;
    jm_bigint *value;
    const jm_bigint **at;
} square;

static square square_new(int64_t k, int64_t extra, int64_t bits)
{
    square A = { .k = k };
    const int64_t most = k * (extra + 1);
    A.start = calloc((size_t)k + 1, sizeof *A.start);
    A.row = calloc((size_t)most, sizeof *A.row);
    A.value = calloc((size_t)most, sizeof *A.value);
    A.at = calloc((size_t)most, sizeof *A.at);
    bool *used = calloc((size_t)k, sizeof *used);
    int64_t *perm = calloc((size_t)k, sizeof *perm);
    TEST_ASSERT_TRUE(A.start && A.row && A.value && A.at && used && perm);
    for (int64_t i = 0; i < k; i++)
        perm[i] = i;
    for (int64_t i = k - 1; i > 0; i--) {
        const int64_t j = pick(0, i), t = perm[i];
        perm[i] = perm[j];
        perm[j] = t;
    }
    int64_t n = 0;
    for (int64_t c = 0; c < k; c++) {
        memset(used, 0, (size_t)k * sizeof *used);
        for (int64_t e = 0; e <= extra; e++) {
            const int64_t i = e == 0 ? perm[c] : pick(0, k - 1);
            if (used[i])
                continue;
            used[i] = true;
            A.row[n] = i;
            random_int(&A.value[n], pick(1, bits));
            A.at[n] = &A.value[n];
            n++;
        }
        A.start[c + 1] = n;
    }
    free(used);
    free(perm);
    return A;
}

static void square_free(square *A)
{
    for (int64_t e = 0; e < A->start[A->k]; e++)
        jm_bigint_free(&A->value[e]);
    free(A->start);
    free(A->row);
    free(A->value);
    free(A->at);
}

static void holds(const square *A, bool transpose, const jm_bigint *b,
                  const jm_bigint *num, const jm_nat *den)
{
    jm_bigint *sum = calloc((size_t)A->k, sizeof *sum);
    jm_bigint t = {0}, d = {0};
    TEST_ASSERT_NOT_NULL(sum);
    TEST_ASSERT_TRUE(jm_nat_copy(&d.mag, den));
    d.sign = 1;
    TEST_ASSERT_FALSE(jm_nat_is_zero(den));
    for (int64_t c = 0; c < A->k; c++)
        for (int64_t e = A->start[c]; e < A->start[c + 1]; e++) {
            const int64_t eq = transpose ? c : A->row[e];
            const int64_t un = transpose ? A->row[e] : c;
            TEST_ASSERT_TRUE(jm_bigint_mul(&t, &A->value[e], &num[un]));
            TEST_ASSERT_TRUE(jm_bigint_add(&sum[eq], &sum[eq], &t));
        }
    for (int64_t i = 0; i < A->k; i++) {
        TEST_ASSERT_TRUE(jm_bigint_mul(&t, &b[i], &d));
        TEST_ASSERT_EQUAL_INT(0, jm_bigint_cmp(&t, &sum[i]));
        jm_bigint_free(&sum[i]);
    }
    free(sum);
    jm_bigint_free(&t);
    jm_bigint_free(&d);
}

static void solve_both(const square *A, int64_t rhs_bits, int64_t kind)
{
    const int64_t k = A->k;
    jm_dixon *const D = jm_dixon_new(k, A->start, A->row, A->at);
    TEST_ASSERT_NOT_NULL(D);
    jm_bigint *b = calloc((size_t)k, sizeof *b), *num = calloc((size_t)k, sizeof *num);
    TEST_ASSERT_TRUE(b && num);
    for (int turn = 0; turn < 2; turn++) {
        jm_nat den = {0};
        int64_t work = 0;
        for (int64_t i = 0; i < k; i++) {
            if (kind == 0 ? i != k / 2 : pick(0, 3) == 0)
                jm_bigint_set_zero(&b[i]);
            else
                random_int(&b[i], pick(1, rhs_bits));
        }
        TEST_ASSERT_EQUAL_INT(JM_DIXON_DONE,
            jm_dixon_solve(D, turn == 1, b, INT64_MAX, INT64_MAX, num, &den, &work));
        TEST_ASSERT_TRUE(work > 0);
        holds(A, turn == 1, b, num, &den);
        jm_nat_free(&den);
    }
    for (int64_t i = 0; i < k; i++) {
        jm_bigint_free(&b[i]);
        jm_bigint_free(&num[i]);
    }
    free(b);
    free(num);
    jm_dixon_free(D);
}

static void test_the_solution_holds_over_the_integers(void)
{
    rng = 0x9e3779b97f4a7c15u;
    for (int trial = 0; trial < 300; trial++) {
        const int64_t k = pick(1, 40);
        square A = square_new(k, pick(1, 6), trial % 3 == 0 ? 200 : 40);
        solve_both(&A, trial % 5 == 0 ? 2000 : 50, trial % 4);
        square_free(&A);
    }
}

static void test_a_dense_rest_and_a_wide_matrix(void)
{
    rng = 0xd1b54a32d192ed03u;
    square A = square_new(120, 60, 30);
    solve_both(&A, 30, 1);
    square_free(&A);
    A = square_new(400, 3, 60);
    solve_both(&A, 60, 0);
    square_free(&A);
}

static void test_a_singular_matrix_gives_no_factor(void)
{
    jm_bigint one = {0}, two = {0}, four = {0};
    jm_bigint_set_i64(&one, 1);
    jm_bigint_set_i64(&two, 2);
    jm_bigint_set_i64(&four, 4);
    const int64_t start[] = {0, 2, 4}, row[] = {0, 1, 0, 1};
    const jm_bigint *const value[] = {&one, &two, &two, &four};
    TEST_ASSERT_NULL(jm_dixon_new(2, start, row, value));
    const int64_t empty[] = {0, 2, 2};
    TEST_ASSERT_NULL(jm_dixon_new(2, empty, row, value));
    jm_bigint_free(&one);
    jm_bigint_free(&two);
    jm_bigint_free(&four);
}

static void test_the_budgets_stop_a_solve(void)
{
    rng = 0xa0761d6478bd642fu;
    square A = square_new(60, 4, 60);
    jm_dixon *const D = jm_dixon_new(60, A.start, A.row, A.at);
    TEST_ASSERT_NOT_NULL(D);
    jm_bigint *b = calloc(60, sizeof *b), *num = calloc(60, sizeof *num);
    TEST_ASSERT_TRUE(b && num);
    for (int64_t i = 0; i < 60; i++)
        jm_bigint_set_i64(&b[i], i + 1);
    jm_nat den = {0};
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JM_DIXON_WORK,
        jm_dixon_solve(D, false, b, 1000, INT64_MAX, num, &den, &work));
    TEST_ASSERT_EQUAL_INT(JM_DIXON_BYTES,
        jm_dixon_solve(D, false, b, INT64_MAX, 10000, num, &den, &work));
    for (int64_t i = 0; i < 60; i++) {
        jm_bigint_free(&b[i]);
        jm_bigint_free(&num[i]);
    }
    free(b);
    free(num);
    jm_nat_free(&den);
    jm_dixon_free(D);
    square_free(&A);
}

static void test_a_fraction_is_read_back_from_its_residue(void)
{
    rng = 0x2545f4914f6cdd1du;
    jm_nat m = {0}, y = {0}, g = {0};
    jm_bigint n = {0}, d = {0}, p = {0}, q = {0};
    for (int trial = 0; trial < 2000; trial++) {
        const int64_t bits = pick(80, 900);
        random_int(&p, bits);
        jm_nat_swap(&m, &p.mag);
        random_int(&n, pick(1, (bits - 70) / 2));
        random_int(&d, pick(1, (bits - 70) / 2));
        d.sign = 1;
        TEST_ASSERT_TRUE(jm_nat_gcd(&g, &m, &d.mag));
        TEST_ASSERT_TRUE(jm_nat_gcd(&y, &n.mag, &d.mag));
        if (!jm_nat_is_one(&g) || !jm_nat_is_one(&y))
            continue;
        jm_nat inv = {0}, x = {0}, num = {0}, den = {0};
        int32_t sign = 0;
        bool found = false;
        TEST_ASSERT_TRUE(jm_nat_reconstruct(&d.mag, &m, 0, &num, &den, &sign, &found));
        jm_nat s0 = {0}, s1 = {0}, r0 = {0}, r1 = {0}, t = {0}, u = {0};
        int32_t flip = 1;
        TEST_ASSERT_TRUE(jm_nat_copy(&r0, &m) && jm_nat_copy(&r1, &d.mag));
        jm_nat_set_u64(&s1, 1);
        while (!jm_nat_is_one(&r1)) {
            TEST_ASSERT_TRUE(jm_nat_divmod(&t, &u, &r0, &r1));
            jm_nat_swap(&r0, &r1);
            jm_nat_swap(&r1, &u);
            TEST_ASSERT_TRUE(jm_nat_mul(&t, &t, &s1) && jm_nat_add(&t, &t, &s0));
            jm_nat_swap(&s0, &s1);
            jm_nat_swap(&s1, &t);
            flip = -flip;
        }
        TEST_ASSERT_TRUE(jm_nat_mul(&x, &s1, &n.mag) &&
                         jm_nat_divmod(nullptr, &x, &x, &m));
        if (flip * n.sign < 0)
            TEST_ASSERT_TRUE(jm_nat_sub(&x, &m, &x));
        TEST_ASSERT_TRUE(jm_nat_reconstruct(&x, &m, 64, &num, &den, &sign, &found));
        if (jm_nat_bits(&n.mag) + jm_nat_bits(&d.mag) + 66 <= jm_nat_bits(&m)) {
            TEST_ASSERT_TRUE(found);
            TEST_ASSERT_EQUAL_INT(0, jm_nat_cmp(&num, &n.mag));
            TEST_ASSERT_EQUAL_INT(0, jm_nat_cmp(&den, &d.mag));
            TEST_ASSERT_EQUAL_INT32(n.sign, sign);
        }
        jm_nat *const all[] = {&inv, &x, &num, &den, &s0, &s1, &r0, &r1, &t, &u};
        for (size_t k = 0; k < sizeof all / sizeof *all; k++)
            jm_nat_free(all[k]);
    }
    jm_nat_free(&m);
    jm_nat_free(&y);
    jm_nat_free(&g);
    jm_bigint *const ints[] = {&n, &d, &p, &q};
    for (size_t k = 0; k < sizeof ints / sizeof *ints; k++)
        jm_bigint_free(ints[k]);
}

static void test_cancelled_entries_do_not_turn_a_sparse_rank_dense(void)
{
    constexpr int64_t PAIRS = 150000;
    constexpr int64_t K = 2 * PAIRS;
    int64_t *const start = calloc((size_t)K + 1, sizeof *start);
    int64_t *const row = calloc((size_t)(2 * K), sizeof *row);
    const jm_bigint **const value = calloc((size_t)(2 * K), sizeof *value);
    bool *const keep = calloc((size_t)K, sizeof *keep);
    TEST_ASSERT_TRUE(start && row && value && keep);
    jm_bigint one = {0};
    jm_bigint_set_i64(&one, 1);
    for (int64_t c = 0; c < K; c++) {
        start[c + 1] = 2 * (c + 1);
        for (int64_t t = 0; t < 2; t++) {
            row[2 * c + t] = c / 2 * 2 + t;
            value[2 * c + t] = &one;
        }
    }
    TEST_ASSERT_TRUE(jm_dixon_independent(K, start, row, value, keep));
    for (int64_t p = 0; p < PAIRS; p++)
        TEST_ASSERT_TRUE(keep[2 * p] != keep[2 * p + 1]);
    jm_bigint_free(&one);
    free(start);
    free(row);
    free(value);
    free(keep);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_cancelled_entries_do_not_turn_a_sparse_rank_dense);
    RUN_TEST(test_the_solution_holds_over_the_integers);
    RUN_TEST(test_a_dense_rest_and_a_wide_matrix);
    RUN_TEST(test_a_singular_matrix_gives_no_factor);
    RUN_TEST(test_the_budgets_stop_a_solve);
    RUN_TEST(test_a_fraction_is_read_back_from_its_residue);
    return UNITY_END();
}
