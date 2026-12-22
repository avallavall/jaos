/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

typedef struct {
    int64_t from, to;
    double cost;
} arc;

static uint64_t rng = 0x9e3779b97f4a7c15u;

static int64_t pick(int64_t lo, int64_t hi)
{
    rng ^= rng >> 12;
    rng ^= rng << 25;
    rng ^= rng >> 27;
    return lo + (int64_t)((rng * 0x2545f4914f6cdd1du >> 33) %
                          (uint64_t)(hi - lo + 1));
}

static jaos_model *network(int64_t nodes, const double *need, int64_t arcs,
                           const arc *a, double cap, const double *scale)
{
    jaos_model *m = nullptr;
    const int64_t nc = 2 * arcs, nr = nodes + arcs;
    double *const c = jm_calloc_array(nc, sizeof *c);
    double *const lo = jm_calloc_array(nc, sizeof *lo);
    double *const hi = jm_calloc_array(nc, sizeof *hi);
    double *const rl = jm_calloc_array(nr, sizeof *rl);
    double *const ru = jm_calloc_array(nr, sizeof *ru);
    double *const v = jm_calloc_array(4 * arcs, sizeof *v);
    int64_t *const start = jm_calloc_array(nc + 1, sizeof *start);
    int64_t *const index = jm_calloc_array(4 * arcs, sizeof *index);
    int64_t p = 0;
    for (int64_t i = 0; i < nodes; i++)
        rl[i] = ru[i] = need[i] * (scale != nullptr ? scale[i] : 1.0);
    for (int64_t k = 0; k < arcs; k++) {
        const int64_t ends[] = {a[k].from, a[k].to};
        for (int t = 0; t < 2; t++) {
            const int64_t i = a[k].from < a[k].to ? ends[t] : ends[1 - t];
            index[p] = i;
            v[p++] = (i == a[k].to ? 1.0 : -1.0) *
                     (scale != nullptr ? scale[i] : 1.0);
        }
        index[p] = nodes + k;
        v[p++] = 1.0;
        start[k + 1] = p;
        hi[k] = INFINITY;
        rl[nodes + k] = -INFINITY;
    }
    for (int64_t k = 0; k < arcs; k++) {
        c[arcs + k] = a[k].cost;
        hi[arcs + k] = 1.0;
        index[p] = nodes + k;
        v[p++] = -cap;
        start[arcs + k + 1] = p;
    }
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_load_lp(m, nc, nr, JAOS_MINIMIZE, 0.0, c, lo,
                                                hi, rl, ru, p, start, index, v));
    for (int64_t k = 0; k < arcs; k++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, arcs + k, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_model_ensure_rowwise(m));
    free(c); free(lo); free(hi); free(rl); free(ru); free(v); free(start); free(index);
    return m;
}

static const arc DIAMOND[] = {{0, 1, 1.0}, {0, 2, 1.0}, {1, 3, 1.0}, {2, 3, 1.0},
                              {3, 4, 1.0}};
static const double DIAMOND_NEED[] = {-2.0, 0.0, 0.0, 1.0, 1.0};

static void the_diamond(const double *scale)
{
    jaos_model *m = network(5, DIAMOND_NEED, 5, DIAMOND, 2.0, scale);
    jm_netcut *g = nullptr;
    int64_t work = 0;
    TEST_ASSERT_TRUE(jm_netcut_new(m, m->col_lower, m->col_upper, &g, &work));
    TEST_ASSERT_NOT_NULL(g);
    double x[10] = {1.0, 1.0, 1.0, 1.0, 1.0, 0.5, 0.5, 0.5, 0.5, 0.5};
    TEST_ASSERT_TRUE(jm_netcut_round(g, x, INT64_MAX / 4, &work));
    bool found = false;
    TEST_ASSERT_TRUE(jm_netcut_sets(g) > 0);
    for (int64_t k = 0; k < jm_netcut_sets(g); k++) {
        const int64_t *row = nullptr;
        const double *times = nullptr;
        const int64_t n = jm_netcut_set(g, k, &row, &times);
        double agg[10] = {0.0}, need = 0.0, held = 0.0;
        for (int64_t q = 0; q < n; q++) {
            need += times[q] * m->row_lower[row[q]];
            for (int64_t p = m->ar_start[row[q]]; p < m->ar_start[row[q] + 1]; p++)
                agg[m->ar_index[p]] += times[q] * m->ar_value[p];
        }
        for (int64_t j = 0; j < 5; j++)
            held += agg[j] > 0.0 ? agg[j] * x[5 + j] * need : 0.0;
        TEST_ASSERT_TRUE(need > 0.0);
        TEST_ASSERT_TRUE(held < need);
        found = found || (n == 1 && row[0] == 4 && need == 1.0);
    }
    TEST_ASSERT_TRUE(found);
    for (int64_t j = 5; j < 10; j++)
        x[j] = 1.0;
    TEST_ASSERT_TRUE(jm_netcut_round(g, x, INT64_MAX / 4, &work));
    TEST_ASSERT_EQUAL_INT64(0, jm_netcut_sets(g));
    TEST_ASSERT_TRUE(work > 0);
    jm_netcut_free(g);
    jaos_model_free(m);
}

static void test_a_short_sink_gives_its_node_set(void)
{
    the_diamond(nullptr);
}

static void test_the_signs_and_sizes_of_the_rows_do_not_matter(void)
{
    static const double scale[] = {-2.0, 0.5, -4.0, -1.0, 8.0};
    the_diamond(scale);
}

static void test_the_tightest_variable_bound_is_picked(void)
{
    jaos_model *m = network(5, DIAMOND_NEED, 5, DIAMOND, 2.0, nullptr);
    const int64_t from[] = {0, 2}, index[] = {0, 6};
    const double value[] = {1.0, -7.0}, lo = -INFINITY, up = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_add_rows(m, 1, &lo, &up, 2, from, index, value));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_model_ensure_rowwise(m));
    jm_netcut *g = nullptr;
    int64_t work = 0, y = -1;
    double u = 0.0, c = -1.0;
    TEST_ASSERT_TRUE(jm_netcut_new(m, m->col_lower, m->col_upper, &g, &work));
    double x[10] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.25, 0.0, 0.0, 0.0};
    TEST_ASSERT_TRUE(jm_netcut_vub(g, 0, x, 0.0, 1.0, &y, &u, &c));
    TEST_ASSERT_EQUAL_INT64(6, y);
    TEST_ASSERT_EQUAL_DOUBLE(7.0, u);
    TEST_ASSERT_EQUAL_DOUBLE(0.0, c);
    TEST_ASSERT_TRUE(jm_netcut_vub(g, 0, x, 0.0, 100.0, &y, &u, &c));
    TEST_ASSERT_EQUAL_INT64(5, y);
    TEST_ASSERT_FALSE(jm_netcut_vub(g, 7, x, 0.0, 1.0, &y, &u, &c));
    jm_netcut_free(g);
    jaos_model_free(m);
}

static void test_a_model_with_no_node_rows_has_no_network(void)
{
    static const double cost[] = {1.0, 1.0}, lo[] = {0.0, 0.0}, hi[] = {4.0, 1.0};
    static const double rl[] = {1.0}, ru[] = {INFINITY}, v[] = {1.0, 3.0};
    static const int64_t start[] = {0, 1, 2}, index[] = {0, 0};
    jaos_model *m = nullptr;
    jm_netcut *g = nullptr;
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_load_lp(m, 2, 1, JAOS_MINIMIZE, 0.0, cost, lo,
                                                hi, rl, ru, 2, start, index, v));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, 1, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_model_ensure_rowwise(m));
    TEST_ASSERT_TRUE(jm_netcut_new(m, m->col_lower, m->col_upper, &g, &work));
    TEST_ASSERT_NULL(g);
    jaos_model_free(m);
}

static char g_log[1 << 16];

static void capture(void *user, jaos_log_level level, const char *text)
{
    (void)level;
    (void)user;
    const size_t at = strlen(g_log);
    snprintf(g_log + at, sizeof g_log - at, "%s\n", text);
}

static void test_the_cuts_leave_the_optimum_of_steiner_trees_alone(void)
{
    int helped = 0;
    for (int turn = 0; turn < 12; turn++) {
        arc a[96];
        double need[14] = {0.0};
        const int64_t nodes = 14, ends = 3 + turn % 3;
        int64_t arcs = 0;
        for (int64_t i = 1; i < nodes; i++) {
            const double cost = (double)pick(1, 9);
            const int64_t j = pick(0, i - 1);
            a[arcs++] = (arc){i, j, cost};
            a[arcs++] = (arc){j, i, cost};
        }
        while (arcs < 60) {
            const int64_t i = pick(1, nodes - 1), j = pick(0, i - 1);
            const double cost = (double)pick(1, 9);
            a[arcs++] = (arc){i, j, cost};
            a[arcs++] = (arc){j, i, cost};
        }
        for (int64_t k = 0; k < ends; k++) {
            need[nodes - 1 - 2 * k] = 1.0;
            need[0] -= 1.0;
        }
        double value[2] = {0.0, 0.0};
        for (int with = 0; with < 2; with++) {
            jaos_model *m = network(nodes, need, arcs, a, (double)ends, nullptr);
            g_log[0] = '\0';
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, capture, nullptr));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
            if (with == 0)
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_mir_rounds(m, 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &value[with]));
            const bool said = strstr(g_log, "cuts from sets of the network's nodes") !=
                              nullptr;
            TEST_ASSERT_TRUE(with == 1 || !said);
            helped += said;
            jaos_model_free(m);
        }
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, value[0], value[1]);
    }
    TEST_ASSERT_TRUE(helped > 6);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_short_sink_gives_its_node_set);
    RUN_TEST(test_the_signs_and_sizes_of_the_rows_do_not_matter);
    RUN_TEST(test_the_tightest_variable_bound_is_picked);
    RUN_TEST(test_a_model_with_no_node_rows_has_no_network);
    RUN_TEST(test_the_cuts_leave_the_optimum_of_steiner_trees_alone);
    return UNITY_END();
}
