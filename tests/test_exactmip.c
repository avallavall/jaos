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

static uint64_t rng;

static int64_t pick(int64_t lo, int64_t hi)
{
    rng ^= rng >> 12;
    rng ^= rng << 25;
    rng ^= rng >> 27;
    return lo + (int64_t)((rng * 0x2545f4914f6cdd1du >> 33) %
                          (uint64_t)(hi - lo + 1));
}

static jaos_model *load(const char *path)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_read_mps(m, path));
    return m;
}

static jaos_model *build(int64_t nc, int64_t nr, const double *cost,
                         const double *lo, const double *hi, const double *rlo,
                         const double *rhi, const double *dense,
                         const bool *integer, bool maximise)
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
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, nc, nr, maximise ? JAOS_MAXIMIZE : JAOS_MINIMIZE, 0.5,
                     cost, lo, hi, rlo, rhi, nz, start, index, value));
    for (int64_t j = 0; j < nc; j++)
        if (integer[j])
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    return m;
}

static double value_of(const jaos_model *m)
{
    double v = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &v));
    return v;
}

static const char *const TREE = "build/tx_tmp.tree";

static void the_proof_holds(jaos_model *m)
{
    jaos_proof_report r;
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_write_proof(m, TREE),
                                  jaos_model_error(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_proof(m, TREE, &r));
    TEST_ASSERT_TRUE(r.certified);
    TEST_ASSERT_EQUAL_INT64(0, r.at_line);
    const jaos_solve_status s = jaos_status_of(m);
    TEST_ASSERT_EQUAL_INT(s == JAOS_SOLVE_OPTIMAL ? JAOS_PROOF_FILE_OPTIMAL
                          : s == JAOS_SOLVE_INFEASIBLE
                              ? JAOS_PROOF_FILE_INFEASIBLE
                              : JAOS_PROOF_FILE_UNBOUNDED, r.kind);
    TEST_ASSERT_EQUAL_INT(0, remove(TREE));
}

static bool every_point(const jaos_model *m, const bool *integer, int64_t nc,
                        bool maximise, jm_rational *best)
{
    double at[8];
    bool have = false;
    for (int64_t j = 0; j < nc; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_col_bounds(m, j, &at[j], nullptr));
    for (;;) {
        jaos_model *lp = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &lp));
        for (int64_t j = 0; j < nc; j++)
            if (integer[j]) {
                TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                      jaos_set_col_integer(lp, j, false));
                TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                      jaos_set_col_bounds(lp, j, at[j], at[j]));
            }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(lp));
        const jaos_solve_status s = jaos_status_of(lp);
        TEST_ASSERT_TRUE(s == JAOS_SOLVE_OPTIMAL || s == JAOS_SOLVE_INFEASIBLE);
        if (s == JAOS_SOLVE_OPTIMAL) {
            const char *t = nullptr;
            jm_rational v = {0};
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_objective(lp, &t));
            TEST_ASSERT_TRUE(jm_rational_from_decimal(&v, t));
            const int c = have ? jm_rational_cmp(&v, best) : 0;
            if (!have || (maximise ? c > 0 : c < 0))
                jm_rational_swap(best, &v);
            have = true;
            jm_rational_free(&v);
        }
        jaos_model_free(lp);
        int64_t j = 0;
        for (; j < nc; j++) {
            double lo = 0.0, hi = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_bounds(m, j, &lo, &hi));
            if (!integer[j])
                continue;
            if (at[j] < hi) {
                at[j] += 1.0;
                break;
            }
            at[j] = lo;
        }
        if (j == nc)
            return have;
    }
}

static void test_the_tree_agrees_with_every_integer_point(void)
{
    rng = 0x9e3779b97f4a7c15u;
    int64_t solved = 0, infeasible = 0, split = 0, stopped = 0;
    for (int trial = 0; trial < 400; trial++) {
        const int64_t nc = pick(2, 5), nr = pick(1, 4);
        const bool maximise = pick(0, 1) == 1, decimal = pick(0, 1) == 1;
        double cost[8], lo[8], hi[8], rlo[8], rhi[8], dense[32];
        bool integer[8];
        for (int64_t j = 0; j < nc; j++) {
            integer[j] = j == 0 || pick(0, 3) > 0;
            lo[j] = (double)pick(-2, 0);
            hi[j] = lo[j] + (double)pick(1, 3);
            cost[j] = (double)pick(-9, 9) / 10.0;
        }
        for (int64_t i = 0; i < nr; i++) {
            double mid = 0.0;
            for (int64_t j = 0; j < nc; j++) {
                dense[i * nc + j] = pick(0, 3) == 0 ? 0.0
                                                    : (double)pick(-9, 9) / 10.0;
                mid += dense[i * nc + j] * (double)pick(-1, 1);
            }
            const int64_t kind = pick(0, 4);
            const double b = floor(mid * 10.0 + 0.5) / 10.0;
            rlo[i] = kind == 1 ? -INFINITY : b;
            rhi[i] = kind == 2 ? INFINITY : kind == 0 ? b : b + 0.1 * (double)pick(0, 6);
        }
        jaos_model *m = build(nc, nr, cost, lo, hi, rlo, rhi, dense, integer,
                              maximise);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_decimal(m, decimal));
        jm_rational best = {0}, got = {0};
        const bool have = every_point(m, integer, nc, maximise, &best);
        TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_solve(m), jaos_model_error(m));
        TEST_ASSERT_EQUAL_INT_MESSAGE(have ? JAOS_SOLVE_OPTIMAL
                                           : JAOS_SOLVE_INFEASIBLE,
                                      jaos_status_of(m), jaos_model_error(m));
        the_proof_holds(m);
        const char *t = nullptr;
        if (have) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_objective(m, &t));
            TEST_ASSERT_TRUE(jm_rational_from_decimal(&got, t));
            TEST_ASSERT_EQUAL_INT(0, jm_rational_cmp(&got, &best));
            for (int64_t j = 0; j < nc; j++) {
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_col_value(m, j, &t));
                if (integer[j])
                    TEST_ASSERT_NULL(strchr(t, '/'));
            }
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            split += rep.nodes > 3;
            solved++;
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_set_mip_node_limit(m, rep.nodes > 1 ? rep.nodes - 1 : 1));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            if (jaos_status_of(m) == JAOS_SOLVE_NODE_LIMIT) {
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
                if (isfinite(rep.bound)) {
                    TEST_ASSERT_TRUE(jm_rational_from_double(&got, rep.bound));
                    const int c = jm_rational_cmp(&got, &best);
                    TEST_ASSERT_TRUE(maximise ? c >= 0 : c <= 0);
                    stopped++;
                }
            }
        } else {
            TEST_ASSERT_NOT_EQUAL_INT(JAOS_OK, jaos_exact_objective(m, &t));
            infeasible++;
        }
        jm_rational_free(&best);
        jm_rational_free(&got);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(solved > 50);
    TEST_ASSERT_TRUE(infeasible > 50);
    TEST_ASSERT_TRUE(split > 10);
    TEST_ASSERT_TRUE(stopped > 10);
}

static void test_a_bound_past_the_tolerance_moves_the_optimum(void)
{
    const double cost[] = {1.0}, lo[] = {0.0}, hi[] = {10.0}, a[] = {3.0};
    const double rlo[] = {3.0 + 1e-10}, rhi[] = {INFINITY};
    const bool integer[] = {true};
    jaos_model *m = build(1, 1, cost, lo, hi, rlo, rhi, a, integer, false);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_DOUBLE(1.5, value_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_DOUBLE(2.5, value_of(m));
    const char *t = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_objective(m, &t));
    TEST_ASSERT_EQUAL_STRING("5/2", t);
    jaos_model_free(m);
}

static void test_a_tenth_and_a_fifth_of_whole_columns(void)
{
    const double cost[] = {1.0, 1.0, 1.0}, lo[] = {1.0, 1.0, 0.0};
    const double hi[] = {1.0, 1.0, 5.0}, a[] = {0.1, 0.2, -0.3};
    const double rlo[] = {0.0}, rhi[] = {0.0};
    const bool integer[] = {true, true, true};
    jaos_model *m = build(3, 1, cost, lo, hi, rlo, rhi, a, integer, false);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_decimal(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    TEST_ASSERT_EQUAL_DOUBLE(3.5, value_of(m));
    jaos_model_free(m);
}

static void test_an_unbounded_relaxation(void)
{
    const double cost[] = {-1.0, 0.0}, lo[] = {0.0, 0.0};
    const double hi[] = {INFINITY, 1.0}, rlo[] = {1.0}, rhi[] = {1.0};
    const bool integer[] = {true, true};
    const double even[] = {0.0, 2.0}, one[] = {0.0, 1.0};
    jaos_model *m = build(2, 1, cost, lo, hi, rlo, rhi, one, integer, false);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_UNBOUNDED, jaos_status_of(m));
    jaos_model_free(m);
    m = build(2, 1, cost, lo, hi, rlo, rhi, even, integer, false);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(m));
    jaos_model_free(m);
}

static void test_a_node_limit_keeps_an_exact_bound(void)
{
    jaos_model *m = load("tests/data/mip_hull_stale.mps");
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_SOLVE_OPTIMAL, jaos_status_of(m),
                                  jaos_model_error(m));
    const double best = value_of(m);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    const int64_t all = rep.nodes;
    TEST_ASSERT_TRUE(all > 4);
    for (int64_t cap = all - 1; cap > 0; cap--) {
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, cap));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_NODE_LIMIT, jaos_status_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        jaos_obj_sense sense = JAOS_MINIMIZE;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective_sense(m, &sense));
        const double s = sense == JAOS_MAXIMIZE ? -1.0 : 1.0;
        TEST_ASSERT_TRUE(s * rep.bound <= s * best);
    }
    jaos_model_free(m);
}

static jaos_callback_action go_on(jaos_node *ev, void *user)
{
    (void)ev;
    (void)user;
    return JAOS_CALLBACK_CONTINUE;
}

static void test_a_node_callback_is_refused_by_name(void)
{
    jaos_model *m = load("tests/data/mip_hull_stale.mps");
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_set_node_callback(m, go_on, nullptr));
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT, jaos_solve(m));
    TEST_ASSERT_NOT_NULL(strstr(jaos_model_error(m), "callback"));
    jaos_model_free(m);
}

typedef struct {
    int64_t semi, set[3], members, row, switch_col;
    int type, value;
} structure;

static jaos_model *one_choice(const jaos_model *m, const bool *integer,
                              int64_t nc, const structure *q, const double *at,
                              bool on, int64_t place)
{
    jaos_model *lp = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &lp));
    lp->num_sos = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_row_indicator(lp, q->row, -1, 0));
    if (at[q->switch_col] != (double)q->value)
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_row_bounds(lp, q->row, -INFINITY, INFINITY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_set_col_semicontinuous(lp, q->semi, false));
    for (int64_t j = 0; j < nc; j++) {
        double lo = 0.0, hi = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_bounds(m, j, &lo, &hi));
        if (integer[j]) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(lp, j, false));
            lo = hi = at[j];
        }
        if (j == q->semi && !on)
            lo = hi = 0.0;
        for (int64_t t = 0; t < q->members; t++)
            if (q->set[t] == j && (t < place || t >= place + q->type)) {
                const bool held = integer[j] && j != q->semi && at[j] != 0.0;
                if (lo > 0.0 || hi < 0.0 || held) {
                    jaos_model_free(lp);
                    return nullptr;
                }
                lo = hi = 0.0;
            }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(lp, j, lo, hi));
    }
    return lp;
}

static bool every_choice(const jaos_model *m, const bool *integer, int64_t nc,
                         const structure *q, bool maximise, jm_rational *best)
{
    double at[8] = {0};
    bool have = false;
    for (int64_t j = 0; j < nc; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_bounds(m, j, &at[j], nullptr));
    for (;;) {
        for (int on = 0; on < 2; on++)
            for (int64_t place = 0; place < q->members; place++) {
                jaos_model *lp = one_choice(m, integer, nc, q, at, on == 1,
                                            place);
                if (lp == nullptr)
                    continue;
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(lp));
                if (jaos_status_of(lp) == JAOS_SOLVE_OPTIMAL) {
                    const char *t = nullptr;
                    jm_rational v = {0};
                    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_objective(lp, &t));
                    TEST_ASSERT_TRUE(jm_rational_from_decimal(&v, t));
                    const int c = have ? jm_rational_cmp(&v, best) : 0;
                    if (!have || (maximise ? c > 0 : c < 0))
                        jm_rational_swap(best, &v);
                    have = true;
                    jm_rational_free(&v);
                } else {
                    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE,
                                          jaos_status_of(lp));
                }
                jaos_model_free(lp);
            }
        int64_t j = 0;
        for (; j < nc; j++) {
            double lo = 0.0, hi = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_bounds(m, j, &lo, &hi));
            if (!integer[j])
                continue;
            if (at[j] < hi) {
                at[j] += 1.0;
                break;
            }
            at[j] = lo;
        }
        if (j == nc)
            return have;
    }
}

static void test_the_tree_agrees_with_every_choice_of_the_structure(void)
{
    rng = 0xd1b54a32d192ed03u;
    int64_t solved = 0, infeasible = 0;
    for (int trial = 0; trial < 300; trial++) {
        const int64_t nc = pick(4, 6), nr = pick(2, 4);
        const bool maximise = pick(0, 1) == 1;
        double cost[8], lo[8], hi[8], rlo[8], rhi[8], dense[32];
        bool integer[8];
        for (int64_t j = 0; j < nc; j++) {
            integer[j] = j == 0 || pick(0, 4) == 0;
            lo[j] = integer[j] ? 0.0 : (double)pick(-1, 0);
            hi[j] = lo[j] + (double)(integer[j] ? pick(1, 2) : pick(1, 4));
            cost[j] = (double)pick(-9, 9) / 10.0;
        }
        structure q = { .semi = pick(1, nc - 1), .row = pick(0, nr - 1),
                        .switch_col = 0, .value = (int)pick(0, 1),
                        .type = (int)pick(1, 2), .members = 3 };
        lo[q.semi] = (double)pick(3, 12) / 10.0;
        hi[q.semi] = 2.0;
        if (integer[q.semi]) {
            lo[q.semi] = 2.0;
            hi[q.semi] = 3.0;
        }
        const int64_t from = pick(0, nc - 3);
        double weight[3];
        for (int64_t t = 0; t < 3; t++) {
            q.set[t] = from + t;
            weight[t] = (double)(t + 1);
        }
        for (int64_t i = 0; i < nr; i++) {
            for (int64_t j = 0; j < nc; j++)
                dense[i * nc + j] = pick(0, 3) == 0 ? 0.0
                                                    : (double)pick(-9, 9) / 10.0;
            const int64_t kind = pick(0, 3);
            const double b = (double)pick(-12, 12) / 10.0;
            rlo[i] = kind == 1 ? -INFINITY : b;
            rhi[i] = kind == 2 ? INFINITY : kind == 0 ? b : b + 0.1 * (double)pick(1, 9);
        }
        jaos_model *m = build(nc, nr, cost, lo, hi, rlo, rhi, dense, integer,
                              maximise);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_semicontinuous(m, q.semi, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_sos(m, q.type, 3, q.set, weight));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_set_row_indicator(m, q.row, q.switch_col, q.value));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_decimal(m, pick(0, 1) == 1));
        jm_rational best = {0}, got = {0};
        bool grid[8];
        for (int64_t j = 0; j < nc; j++)
            grid[j] = integer[j];
        const bool have = every_choice(m, grid, nc, &q, maximise, &best);
        TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_solve(m), jaos_model_error(m));
        TEST_ASSERT_EQUAL_INT_MESSAGE(have ? JAOS_SOLVE_OPTIMAL
                                           : JAOS_SOLVE_INFEASIBLE,
                                      jaos_status_of(m), jaos_model_error(m));
        the_proof_holds(m);
        if (have) {
            const char *t = nullptr;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_objective(m, &t));
            TEST_ASSERT_TRUE(jm_rational_from_decimal(&got, t));
            TEST_ASSERT_EQUAL_INT(0, jm_rational_cmp(&got, &best));
            solved++;
        } else {
            infeasible++;
        }
        jm_rational_free(&best);
        jm_rational_free(&got);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(solved > 50);
    TEST_ASSERT_TRUE(infeasible > 20);
}

static bool next_point(const jaos_model *m, const bool *integer, int64_t nc,
                       double *at)
{
    for (int64_t j = 0; j < nc; j++) {
        double lo = 0.0, hi = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_bounds(m, j, &lo, &hi));
        if (!integer[j])
            continue;
        if (at[j] < hi) {
            at[j] += 1.0;
            return true;
        }
        at[j] = lo;
    }
    return false;
}

static void cut_holds_everywhere(jaos_model *m, jaos_model *with, int64_t row,
                                 const bool *integer, int64_t nc, bool decimal)
{
    double at[8] = {0}, value[8] = {0}, p[8] = {0}, lo = 0.0, hi = 0.0;
    int64_t index[8] = {0}, n = 0;
    jm_rational rhs = {0}, v = {0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_row_entries(with, row, &n, index, value));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_row_bounds(with, row, &lo, &hi));
    TEST_ASSERT_TRUE(jm_rational_from_value(&rhs, lo, decimal));
    for (int64_t k = 0; k < n; k++)
        p[index[k]] = value[k];
    for (int64_t j = 0; j < nc; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_col_bounds(m, j, &at[j], nullptr));
    do {
        jaos_model *lp = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &lp));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_objective_offset(lp, 0.0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_objective_sense(lp, JAOS_MINIMIZE));
        for (int64_t j = 0; j < nc; j++) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_cost(lp, j, p[j]));
            if (!integer[j])
                continue;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(lp, j, false));
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jaos_set_col_bounds(lp, j, at[j], at[j]));
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(lp));
        if (jaos_status_of(lp) == JAOS_SOLVE_OPTIMAL) {
            const char *t = nullptr;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_objective(lp, &t));
            TEST_ASSERT_TRUE(jm_rational_from_decimal(&v, t));
            TEST_ASSERT_TRUE(jm_rational_cmp(&v, &rhs) >= 0);
        } else {
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, jaos_status_of(lp));
        }
        jaos_model_free(lp);
    } while (next_point(m, integer, nc, at));
    jm_rational_free(&rhs);
    jm_rational_free(&v);
}

static void test_no_root_cut_leaves_out_an_integer_point(void)
{
    rng = 0xa0761d6478bd642fu;
    int64_t cuts = 0, implied = 0;
    for (int trial = 0; trial < 200; trial++) {
        const int64_t nc = pick(3, 5), nr = pick(1, 3);
        const bool decimal = pick(0, 1) == 1;
        double cost[8], lo[8], hi[8], rlo[8], rhi[8], dense[32];
        bool integer[8];
        for (int64_t j = 0; j < nc; j++) {
            integer[j] = j < 2 || pick(0, 2) > 0;
            lo[j] = (double)pick(-1, 0);
            hi[j] = lo[j] + (double)pick(1, 3);
            cost[j] = (double)pick(-9, 9) / 10.0;
            if (!integer[j])
                hi[j] += 0.1 * (double)pick(0, 9);
        }
        for (int64_t i = 0; i < nr; i++) {
            for (int64_t j = 0; j < nc; j++)
                dense[i * nc + j] = (double)pick(-30, 30) / 10.0;
            rlo[i] = pick(0, 1) == 1 ? -INFINITY : (double)pick(-20, 0) / 10.0;
            rhi[i] = (double)pick(0, 30) / 10.0;
        }
        jaos_model *m = build(nc, nr, cost, lo, hi, rlo, rhi, dense, integer,
                              pick(0, 1) == 1);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_decimal(m, decimal));
        jaos_model *with = nullptr, *open = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_exact_root_cuts(m, &with));
        for (int64_t i = nr; i < jaos_num_row(with); i++) {
            cut_holds_everywhere(m, with, i, integer, nc, decimal);
            cuts++;
        }
        jaos_model_free(with);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_copy(m, &open));
        const int64_t from[] = {0, 1}, first = 0;
        const double two = 2.0, low = 2.0 * lo[0] - 1.0, high = 2.0 * hi[0] + 1.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_add_rows(open, 1, &low, &high, 1, from, &first, &two));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_col_bounds(open, 0, -INFINITY, INFINITY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_exact_root_cuts(open, &with));
        for (int64_t i = nr + 1; i < jaos_num_row(with); i++) {
            cut_holds_everywhere(m, with, i, integer, nc, decimal);
            implied++;
        }
        jaos_model_free(with);
        jaos_model_free(open);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(cuts > 100);
    TEST_ASSERT_TRUE(implied > 100);
}

static jaos_model *network(bool *integer, int64_t *nc)
{
    const int64_t arcs = pick(2, 3);
    double cost[8] = {0}, lo[8] = {0}, hi[8], rlo[8], rhi[8], dense[64] = {0};
    const double unit = pick(0, 1) == 1 ? 1.0 : 0.5;
    const double need = unit * (double)pick(2, 9);
    const int64_t nr = arcs + 1;
    *nc = 2 * arcs + 1;
    for (int64_t k = 0; k < arcs; k++) {
        const double cap = unit * (double)pick(1, 12);
        cost[k] = (double)pick(0, 3);
        hi[k] = pick(0, 1) == 1 ? 20.0 : INFINITY;
        integer[k] = false;
        cost[arcs + k] = (double)pick(1, 20);
        hi[arcs + k] = 1.0;
        integer[arcs + k] = true;
        dense[k * *nc + k] = 1.0;
        dense[k * *nc + arcs + k] = -cap;
        rlo[k] = -INFINITY;
        rhi[k] = 0.0;
        dense[arcs * *nc + k] = 1.0;
    }
    cost[2 * arcs] = 9.0;
    hi[2 * arcs] = 20.0;
    integer[2 * arcs] = false;
    dense[arcs * *nc + 2 * arcs] = 1.0;
    rlo[arcs] = need;
    rhi[arcs] = pick(0, 1) == 1 ? need : INFINITY;
    return build(*nc, nr, cost, lo, hi, rlo, rhi, dense, integer, false);
}

static jaos_model *parity(bool *integer, int64_t *nc)
{
    const int64_t n = pick(2, 3), nr = pick(1, 2);
    double cost[8], lo[8] = {0}, hi[8], rlo[8], rhi[8], dense[64] = {0};
    static const double even[] = {2.0, -2.0, 4.0};
    static const double odd[] = {1.0, 1.0, -1.0, 3.0};
    *nc = n + nr;
    for (int64_t j = 0; j < *nc; j++) {
        cost[j] = (double)pick(-3, 3);
        hi[j] = j < n ? 1.0 : (double)pick(2, 3);
        integer[j] = true;
    }
    for (int64_t i = 0; i < nr; i++) {
        for (int64_t j = 0; j < n; j++)
            dense[i * *nc + j] = pick(0, 2) > 0 ? odd[pick(0, 3)] : 0.0;
        dense[i * *nc + n + i] = even[pick(0, 2)];
        rlo[i] = rhi[i] = (double)pick(0, 5);
    }
    return build(*nc, nr, cost, lo, hi, rlo, rhi, dense, integer, false);
}

static void test_no_cut_of_a_network_or_a_parity_row_leaves_out_a_point(void)
{
    rng = 0x9e3779b97f4a7c15u;
    int64_t cuts = 0, solved = 0;
    for (int trial = 0; trial < 240; trial++) {
        bool integer[8];
        int64_t nc = 0;
        jaos_model *m = trial % 2 == 0 ? network(integer, &nc)
                                       : parity(integer, &nc);
        const int64_t nr = jaos_num_row(m);
        jaos_model *with = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_exact_root_cuts(m, &with));
        for (int64_t i = nr; i < jaos_num_row(with); i++) {
            cut_holds_everywhere(m, with, i, integer, nc, false);
            cuts++;
        }
        jaos_model_free(with);
        jm_rational best = {0}, got = {0};
        const bool have = every_point(m, integer, nc, false, &best);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(have ? JAOS_SOLVE_OPTIMAL : JAOS_SOLVE_INFEASIBLE,
                              jaos_status_of(m));
        if (have) {
            const char *t = nullptr;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_exact_objective(m, &t));
            TEST_ASSERT_TRUE(jm_rational_from_decimal(&got, t));
            TEST_ASSERT_EQUAL_INT(0, jm_rational_cmp(&got, &best));
            solved++;
        }
        the_proof_holds(m);
        jm_rational_free(&best);
        jm_rational_free(&got);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(cuts > 100);
    TEST_ASSERT_TRUE(solved > 60);
}

static jaos_model *load_lp(const char *path)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_read_lp(m, path));
    return m;
}

static void test_an_unbounded_relaxation_under_a_structure(void)
{
    static const struct {
        const char *path;
        jaos_solve_status status;
        double value;
    } cases[] = {
        {"tests/data/sos_line.lp", JAOS_SOLVE_OPTIMAL, 0.0},
        {"tests/data/g_sos_ray.lp", JAOS_SOLVE_OPTIMAL, -1.0},
        {"tests/data/ind_both_caps.lp", JAOS_SOLVE_OPTIMAL, -7.0},
        {"tests/data/ind_one_cap.lp", JAOS_SOLVE_UNBOUNDED, 0.0},
    };
    for (size_t k = 0; k < sizeof cases / sizeof *cases; k++) {
        jaos_model *m = load_lp(cases[k].path);
        for (int exact = 0; exact < 2; exact++) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, exact == 1));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, exact == 1));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT_MESSAGE(cases[k].status, jaos_status_of(m),
                                          cases[k].path);
            if (cases[k].status == JAOS_SOLVE_OPTIMAL)
                TEST_ASSERT_EQUAL_DOUBLE(cases[k].value, value_of(m));
        }
        the_proof_holds(m);
        jaos_model_free(m);
    }
}

static jaos_model *load_mps(const char *path)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_read_mps(m, path));
    return m;
}

static void test_integer_columns_with_no_bound_end(void)
{
    static const struct {
        const char *path;
        jaos_solve_status status;
        double value;
    } cases[] = {
        {"tests/data/open_whole_gap.mps", JAOS_SOLVE_INFEASIBLE, 0.0},
        {"tests/data/open_whole_gap_ind.mps", JAOS_SOLVE_INFEASIBLE, 0.0},
        {"tests/data/open_sos_first.mps", JAOS_SOLVE_INFEASIBLE, 0.0},
        {"tests/data/open_no_point.mps", JAOS_SOLVE_INFEASIBLE, 0.0},
        {"tests/data/open_far_point.mps", JAOS_SOLVE_UNBOUNDED, 0.0},
        {"tests/data/open_sos_piece.mps", JAOS_SOLVE_UNBOUNDED, 0.0},
        {"tests/data/int_dive_vertex.mps", JAOS_SOLVE_OPTIMAL, -2.6640625},
    };
    for (size_t k = 0; k < sizeof cases / sizeof *cases; k++) {
        jaos_model *m = load_mps(cases[k].path);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_limit(m, 5000));
        for (int exact = 0; exact < 2; exact++) {
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, exact == 1));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, exact == 1));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT_MESSAGE(cases[k].status, jaos_status_of(m),
                                          cases[k].path);
            if (cases[k].status == JAOS_SOLVE_OPTIMAL)
                TEST_ASSERT_EQUAL_DOUBLE(cases[k].value, value_of(m));
        }
        the_proof_holds(m);
        jaos_model_free(m);
    }
}

static void test_the_combinations_that_have_a_bound(void)
{
    jaos_model *m = load_mps("tests/data/open_whole_gap.mps");
    const jm_open_view V = { .m = m, .nr = m->num_row, .integer = m->col_integer,
                             .lo = m->col_lower, .hi = m->col_upper };
    int64_t *form = nullptr, held = 0, work = 0;
    TEST_ASSERT_EQUAL_INT64(1, jm_open_forms(&V, &form, &held, &work));
    TEST_ASSERT_EQUAL_INT64(1, held);
    static const int64_t want[5] = {0, 2, 0, 0, -1};
    for (int64_t j = 0; j < 5; j++)
        TEST_ASSERT_EQUAL_INT64(want[j], form[j]);
    free(form);
    jaos_model_free(m);
}

static char *file_text(const char *path)
{
    FILE *f = fopen(path, "rb");
    TEST_ASSERT_NOT_NULL(f);
    char *s = calloc(1, 1 << 20);
    TEST_ASSERT_NOT_NULL(s);
    TEST_ASSERT_TRUE(fread(s, 1, (1 << 20) - 1, f) > 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(f));
    return s;
}

static void write_with(const char *path, const char *text, const char *from,
                       const char *to)
{
    const char *const at = strstr(text, from);
    TEST_ASSERT_NOT_NULL_MESSAGE(at, from);
    FILE *f = fopen(path, "wb");
    TEST_ASSERT_NOT_NULL(f);
    const size_t head = (size_t)(at - text);
    TEST_ASSERT_EQUAL_size_t(head, fwrite(text, 1, head, f));
    TEST_ASSERT_TRUE(fputs(to, f) >= 0);
    TEST_ASSERT_TRUE(fputs(at + strlen(from), f) >= 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(f));
}

static void test_a_tree_takes_cuts_and_fixings_at_its_nodes(void)
{
    rng = 0xd1b54a32d192ed03u;
    int64_t cuts = 0, fixes = 0, hulls = 0;
    for (int trial = 0; trial < 12; trial++) {
        jaos_model *m = nullptr;
        constexpr int64_t n = 14;
        constexpr int64_t rows = 4;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_objective_sense(m, JAOS_MAXIMIZE));
        for (int64_t j = 0; j < n; j++) {
            const int64_t from[] = {0, 0};
            const double c = (double)pick(5, 40), lo = 0.0;
            const double hi = (double)pick(1, 3);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cols(m, 1, &c, &lo, &hi, 0,
                                                         from, nullptr, nullptr));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        }
        for (int64_t i = 0; i < rows; i++) {
            int64_t index[n];
            double value[n], sum = 0.0;
            const int64_t from[] = {0, i == 0 ? 4 : n};
            for (int64_t j = 0; j < from[1]; j++) {
                index[j] = j;
                value[j] = (double)pick(11, 60);
                sum += value[j];
            }
            const double lo = -INFINITY, hi = floor(sum / 2.0);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_rows(m, 1, &lo, &hi, from[1],
                                                         from, index, value));
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        const double want = value_of(m);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        TEST_ASSERT_EQUAL_DOUBLE(want, value_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_write_proof(m, TREE));
        char *const text = file_text(TREE);
        const char *const tree = strstr(text, "\nsplit ");
        hulls += strstr(text, "\nhull ") != nullptr;
        cuts += tree != nullptr && strstr(tree, "\ncut ") != nullptr;
        fixes += tree != nullptr && strstr(tree, "\nfix ") != nullptr;
        free(text);
        the_proof_holds(m);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(cuts > 0);
    TEST_ASSERT_TRUE(fixes > 0);
    TEST_ASSERT_TRUE(hulls > 0);
}

static void judge(jaos_model *m, const char *text, jaos_status st, bool holds)
{
    jaos_proof_report r = {0};
    FILE *f = fopen(TREE, "wb");
    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_TRUE(fputs(text, f) >= 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(f));
    TEST_ASSERT_EQUAL_INT_MESSAGE(st, jaos_check_proof(m, TREE, &r), text);
    TEST_ASSERT_EQUAL_INT_MESSAGE(holds, r.certified, text);
    TEST_ASSERT_EQUAL_INT(0, remove(TREE));
}

static void test_the_records_of_format_2(void)
{
    static const double cost[] = {0.0, 0.0}, lo[] = {0.0, 0.0}, hi[] = {9.0, 9.0};
    static const double side[] = {7.0}, dense[] = {2.0, 2.0};
    static const bool integer[] = {true, true};
#define HEAD "claims infeasible\nsense min\ncolumns 2\nrows 1\ncol C1\ncol C2\nrow R1\n"
    static const struct {
        const char *text;
        jaos_status st;
        bool holds;
    } cases[] = {
        {"proof tree 2\n" HEAD "form 0:1 1:1\nsplit r 1 3 d\nfarkas 0 0:1 1:-2\n"
         "farkas 0 0:-1 1:2\nend\n", JAOS_OK, true},
        {"proof tree 2\n" HEAD "form 0:1 1:1\nsplit r 1 4 d\nfarkas 0 0:1 1:-2\n"
         "farkas 0 0:-1 1:2\nend\n", JAOS_OK, false},
        {"proof tree 2\n" HEAD "form 0:1/2 1:1\nsplit r 1 3 d\nfarkas 0 0:1 1:-2\n"
         "farkas 0 0:-1 1:2\nend\n", JAOS_OK, false},
        {"proof tree\n" HEAD "form 0:1 1:1\nsplit r 1 3 d\nfarkas 0 0:1 1:-2\n"
         "farkas 0 0:-1 1:2\nend\n", JAOS_ERR_INVALID_INPUT, false},
        {"proof tree 4\n" HEAD "split c 0 3 d\nend\n", JAOS_ERR_INVALID_INPUT, false},
        {"proof tree 2\n" HEAD "hull 0 100 0:1\nbound 0 1:1\nend\n", JAOS_OK, false},
        {"proof tree 2\n" HEAD "hull 0 100 0:1\nfarkas 0 1:1\nend\n", JAOS_OK, true},
        {"proof tree\n" HEAD "hull 0 100 0:1\nfarkas 0 1:1\nend\n",
         JAOS_ERR_INVALID_INPUT, false},
        {"proof tree 2\n" HEAD "cut 1/4 1 1 = z0 = 1 0:1\nfarkas 0 1:1\nend\n",
         JAOS_OK, true},
        {"proof tree 2\n" HEAD "cut 1/4 2 1 = z0 = 1 0:1\nfarkas 0 1:1\nend\n",
         JAOS_OK, false},
        {"proof tree 2\n" HEAD "cut 1/4 1 1 = z1 = 1 0:1\nfarkas 0 1:1\nend\n",
         JAOS_ERR_INVALID_INPUT, false},
        {"proof tree 2\n" HEAD "split c 0 3 d\ncut 1/4 1 1 = z0 = 1 0:1\n"
         "farkas 0 1:1\nfarkas 0 1:1\nend\n", JAOS_ERR_INVALID_INPUT, false},
        {"proof tree 2\n" HEAD "split c 0 3 d\ncut 1/4 1 1 = z0 = 1 0:1\n"
         "farkas 0 1:1\ncut 1/4 1 1 = z0 = 1 0:1\nfarkas 0 1:1\nend\n",
         JAOS_OK, true},
    };
#undef HEAD
    jaos_model *m = build(2, 1, cost, lo, hi, side, side, dense, integer, false);
    for (size_t k = 0; k < sizeof cases / sizeof *cases; k++)
        judge(m, cases[k].text, cases[k].st, cases[k].holds);
    jaos_model_free(m);
}

static void test_the_join_record(void)
{
    static const double cost[] = {0.0, 0.0, 0.0}, lo[] = {0.0, 0.0, 0.0};
    static const double hi[] = {10.0, 1.0, 1.0};
    static const double low[] = {0.0, 0.0, 1.0, -INFINITY, -INFINITY};
    static const double up[] = {INFINITY, INFINITY, 1.0, 3.0, 2.0};
    static const double dense[] = {1.0, -4.0, 0.0,  1.0, 0.0, -5.0,  0.0, 1.0, 1.0,
                                   1.0, 0.0, 0.0,  0.0, 1.0, 1.0};
    static const bool integer[] = {false, true, true};
#define HEAD "claims infeasible\nsense min\ncolumns 3\nrows 5\ncol C1\ncol C2\n" \
             "col C3\nrow R1\nrow R2\nrow R3\nrow R4\nrow R5\n"
#define TAIL "farkas 0 2:4 3:-1 5:1\nend\n"
    static const struct {
        const char *text;
        jaos_status st;
        bool holds;
    } cases[] = {
        {"proof tree 3\n" HEAD "join 0 l 0 4 = 1:0:l 2:1:l = 2 u\n" TAIL, JAOS_OK, true},
        {"proof tree 3\n" HEAD "join 0 l -1 5 = 1:0:l 2:1:l = 2 u\n"
         "farkas 0 2:5 3:-1 5:1\nend\n", JAOS_OK, true},
        {"proof tree 3\n" HEAD "join 0 l 0 5 = 1:0:l 2:1:l = 2 u\n" TAIL, JAOS_OK, false},
        {"proof tree 3\n" HEAD "join 0 l 1 3 = 1:0:l 2:1:l = 2 u\n" TAIL, JAOS_OK, false},
        {"proof tree 3\n" HEAD "join 0 u 10 4 = 1:0:l 2:1:l = 2 u\n" TAIL, JAOS_OK, false},
        {"proof tree 3\n" HEAD "join 0 l 0 4 = 1:0:l 2:1:l = 2 l\n" TAIL, JAOS_OK, false},
        {"proof tree 3\n" HEAD "join 0 l 0 4 = 1:0:l 2:1:l = 3 u\n" TAIL, JAOS_OK, false},
        {"proof tree 3\n" HEAD "join 0 l 0 4 = 1:0:l 2:1:l = 4 u\n" TAIL, JAOS_OK, false},
        {"proof tree 3\n" HEAD "join 0 l 0 4 = 1:1:l 2:0:l = 2 u\n" TAIL, JAOS_OK, false},
        {"proof tree 3\n" HEAD "join 1 l 0 1 = 0:0:l\n" TAIL, JAOS_OK, false},
        {"proof tree 3\n" HEAD "join 0 l 0 4 = 1:0:l 2:1:l\n" TAIL,
         JAOS_ERR_INVALID_INPUT, false},
        {"proof tree 3\n" HEAD "join 0 l 0 4 = 1:0:l 1:0:l = 2 u\n" TAIL,
         JAOS_ERR_INVALID_INPUT, false},
        {"proof tree 3\n" HEAD "join 0 l 0 -4 = 1:0:l 2:1:l = 2 u\n" TAIL,
         JAOS_ERR_INVALID_INPUT, false},
        {"proof tree 3\n" HEAD "join 0 l 0 4 = 1:9:l 2:1:l = 2 u\n" TAIL,
         JAOS_ERR_INVALID_INPUT, false},
        {"proof tree 2\n" HEAD "join 0 l 0 4 = 1:0:l 2:1:l = 2 u\n" TAIL,
         JAOS_ERR_INVALID_INPUT, false},
    };
#undef TAIL
#undef HEAD
    jaos_model *m = build(3, 5, cost, lo, hi, low, up, dense, integer, false);
    for (size_t k = 0; k < sizeof cases / sizeof *cases; k++)
        judge(m, cases[k].text, cases[k].st, cases[k].holds);
    jaos_model_free(m);
}

static void add_row(jaos_model *m, double lo, double up, int64_t n,
                    const int64_t *index, const double *value)
{
    const int64_t from[] = {0, n};
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_add_rows(m, 1, &lo, &up, n, from, index, value));
}

static jaos_model *routes(int64_t n, double part)
{
    jaos_model *m = nullptr;
    const int64_t size = n + 2, from[] = {0, 0};
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    for (int64_t j = 0; j < size * size + n; j++) {
        const bool arc = j < size * size;
        const double lo = 0.0, hi = arc ? 1.0 : INFINITY;
        const double c = arc ? (double)pick(1, 60) : 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_cols(m, 1, &c, &lo, &hi, 0, from,
                                                     nullptr, nullptr));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, arc));
    }
    for (int64_t i = 0; i < size; i++) {
        int64_t out[16], in[16];
        double one[16];
        for (int64_t j = 0; j < size; j++) {
            out[j] = i * size + j;
            in[j] = j * size + i;
            one[j] = 1.0;
        }
        add_row(m, 1.0, 1.0, size, out, one);
        add_row(m, 1.0, 1.0, size, in, one);
    }
    for (int64_t i = 0; i < n; i++) {
        const int64_t t = size * size + i;
        const double one = 1.0, open = (double)pick(0, 40) + part;
        add_row(m, open, INFINITY, 1, &t, &one);
        add_row(m, -INFINITY, open + (double)pick(3, 25), 1, &t, &one);
    }
    for (int64_t i = 0; i < n; i++)
        for (int64_t j = 0; j < n; j++) {
            if (i == j)
                continue;
            const double a = (double)pick(1, 30) + part, big = 400.0;
            const int64_t index[] = {(i + 2) * size + i + 2, (i + 2) * size + j + 2,
                                     size * size + i, size * size + j};
            const double value[] = {a, -big, -1.0, 1.0};
            add_row(m, a - big, INFINITY, 4, index, value);
        }
    return m;
}

static void test_the_presolve_over_the_rationals(void)
{
    int joins = 0, sides = 0;
    rng = 2718;
    for (int turn = 0; turn < 24; turn++) {
        jaos_model *m = routes(3 + turn % 3, turn % 2 == 0 ? 0.0 : 0.3);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        const jaos_solve_status st = jaos_status_of(m);
        const double want = st == JAOS_SOLVE_OPTIMAL ? value_of(m) : 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_decimal(m, turn % 4 == 1));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, true));
        TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_OK, jaos_solve(m), jaos_model_error(m));
        TEST_ASSERT_EQUAL_INT(st, jaos_status_of(m));
        if (st == JAOS_SOLVE_OPTIMAL)
            TEST_ASSERT_DOUBLE_WITHIN(1e-6, want, value_of(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_write_proof(m, TREE));
        char *const text = file_text(TREE);
        joins += strstr(text, "\njoin ") != nullptr;
        sides += strstr(text, "\nside ") != nullptr;
        free(text);
        the_proof_holds(m);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(joins > 0);
    TEST_ASSERT_TRUE(sides > 0);
}

static void test_a_column_with_two_readings_of_one_number_is_not_fixed(void)
{
    jaos_model *m = load_lp("tests/data/exact_two_readings.lp");
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_decimal(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    the_proof_holds(m);
    jaos_model_free(m);
}

static void test_a_tree_proof_that_is_changed_does_not_hold(void)
{
    jaos_model *m = load_lp("tests/data/tree_proof.lp");
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_NOT_EQUAL_INT(JAOS_OK, jaos_write_proof(m, TREE));
    TEST_ASSERT_NOT_NULL(strstr(jaos_model_error(m), "exact_proof"));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_exact_proof(m, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    the_proof_holds(m);
    char *const text = file_text("tests/data/tree_proof.tree");
    jaos_proof_report r;
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jaos_check_proof(m, "tests/data/tree_proof.tree", &r));
    TEST_ASSERT_TRUE(r.certified && r.primal && r.dual && r.objective);
    TEST_ASSERT_TRUE(r.nodes > 1);

    static const struct {
        const char *from, *to;
        bool file;
    } edits[] = {
        {"objective 49\n", "objective 50\n", false},
        {"objective 49\n", "objective 48\n", false},
        {"cut 1/256 -95325/1024", "cut 1/256 -95324/1024", false},
        {"cut 1/256", "cut 1/255", false},
        {" = 2:0:0\n", " = 0:0:0\n", false},
        {"bound 30 9:", "bound 30 8:", false},
        {"point 0:1", "point 0:2", false},
        {"point 0:1", "point 0:1/2", false},
        {"split c", "split z", false},
        {"\nbound 30", "\nbound 0\nbound 30", false},
        {"\nend\n", "\nbound 0\nend\n", true},
        {"\nend\n", "\n", true},
        {"claims optimal", "claims infeasible", true},
        {"sense max", "sense min", true},
        {"columns 4", "columns 5", true},
        {"col b\n", "col a\n", true},
        {"col b\n", "col zz\n", true},
        {"row second\n", "", true},
        {"split c 1", "split c 9", true},
        {"split c 1", "spilt c 1", true},
    };
    for (size_t k = 0; k < sizeof edits / sizeof *edits; k++) {
        write_with(TREE, text, edits[k].from, edits[k].to);
        const jaos_status st = jaos_check_proof(m, TREE, &r);
        TEST_ASSERT_EQUAL_INT_MESSAGE(edits[k].file ? JAOS_ERR_INVALID_INPUT
                                                    : JAOS_OK, st, edits[k].to);
        TEST_ASSERT_FALSE_MESSAGE(r.certified, edits[k].to);
        if (st == JAOS_OK)
            TEST_ASSERT_TRUE(r.at_line > 0);
    }
    free(text);
    static const char *const packed = "build/tx_tmp.tree.gz";
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_write_proof(m, packed));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_check_proof(m, packed, &r));
    TEST_ASSERT_TRUE(r.certified);
    TEST_ASSERT_EQUAL_INT(0, remove(packed));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_bounds(m, 0, 0.0, 9.0));
    TEST_ASSERT_NOT_EQUAL_INT(JAOS_OK, jaos_write_proof(m, TREE));
    TEST_ASSERT_EQUAL_INT(0, remove(TREE));
    jaos_model_free(m);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_tree_agrees_with_every_integer_point);
    RUN_TEST(test_no_root_cut_leaves_out_an_integer_point);
    RUN_TEST(test_a_bound_past_the_tolerance_moves_the_optimum);
    RUN_TEST(test_a_tenth_and_a_fifth_of_whole_columns);
    RUN_TEST(test_an_unbounded_relaxation);
    RUN_TEST(test_an_unbounded_relaxation_under_a_structure);
    RUN_TEST(test_integer_columns_with_no_bound_end);
    RUN_TEST(test_the_combinations_that_have_a_bound);
    RUN_TEST(test_no_cut_of_a_network_or_a_parity_row_leaves_out_a_point);
    RUN_TEST(test_a_tree_takes_cuts_and_fixings_at_its_nodes);
    RUN_TEST(test_the_records_of_format_2);
    RUN_TEST(test_the_join_record);
    RUN_TEST(test_the_presolve_over_the_rationals);
    RUN_TEST(test_a_column_with_two_readings_of_one_number_is_not_fixed);
    RUN_TEST(test_a_tree_proof_that_is_changed_does_not_hold);
    RUN_TEST(test_a_node_limit_keeps_an_exact_bound);
    RUN_TEST(test_a_node_callback_is_refused_by_name);
    RUN_TEST(test_the_tree_agrees_with_every_choice_of_the_structure);
    return UNITY_END();
}
