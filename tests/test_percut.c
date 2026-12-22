/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

constexpr int64_t T = 10;
constexpr int64_t MOST = 40;

static uint64_t rng = 0x2545f4914f6cdd1du;

static int64_t pick(int64_t lo, int64_t hi)
{
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return lo + (int64_t)(rng % (uint64_t)(hi - lo + 1));
}

typedef struct {
    int64_t nc, nr, ny;
    double cost[MOST], cl[MOST], cu[MOST], rl[MOST], ru[MOST];
    double a[MOST][MOST];
} table;

static jaos_model *table_model(const table *t, bool whole)
{
    int64_t as[MOST + 1], ai[MOST * MOST], nz = 0;
    double av[MOST * MOST];
    for (int64_t j = 0; j < t->nc; j++) {
        as[j] = nz;
        for (int64_t i = 0; i < t->nr; i++)
            if (t->a[i][j] != 0.0) {
                ai[nz] = i;
                av[nz++] = t->a[i][j];
            }
    }
    as[t->nc] = nz;
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, t->nc, t->nr, JAOS_MINIMIZE, 0.0, t->cost, t->cl,
                     t->cu, t->rl, t->ru, nz, as, ai, av));
    for (int64_t j = t->ny; whole && j < t->nc; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    return m;
}

static void network(table *t, int64_t nodes, int64_t arcs, bool split)
{
    memset(t, 0, sizeof *t);
    t->ny = nodes;
    t->nc = nodes + arcs;
    for (int64_t j = 0; j < nodes; j++)
        t->cu[j] = (double)(T - 1);
    for (int64_t k = 0; k < arcs; k++) {
        const int64_t from = k < nodes ? k : pick(0, nodes - 1);
        const int64_t to = k < nodes ? (k + 1) % nodes
                                     : (from + pick(1, nodes - 1)) % nodes;
        const int64_t z = nodes + k;
        const double lo = (double)pick(0, T - 1);
        const double hi = lo + (double)pick(1, 4);
        t->cu[z] = 2.0;
        t->cost[to] += 1.0;
        t->cost[from] -= 1.0;
        t->cost[z] = (double)T;
        for (int part = 0; part < (split ? 2 : 1); part++) {
            const int64_t i = t->nr++;
            t->a[i][to] = 1.0;
            t->a[i][from] = -1.0;
            t->a[i][z] = (double)T;
            t->rl[i] = split && part == 1 ? -INFINITY : lo;
            t->ru[i] = split && part == 0 ? INFINITY : hi;
        }
    }
}

static void cycles(table *t, int64_t tensions, int64_t rows)
{
    memset(t, 0, sizeof *t);
    t->ny = tensions;
    t->nc = tensions + rows;
    t->nr = rows;
    for (int64_t j = 0; j < tensions; j++) {
        t->cl[j] = (double)pick(0, 5);
        t->cu[j] = t->cl[j] + (double)pick(1, 4);
        t->cost[j] = (double)pick(1, 3);
    }
    for (int64_t i = 0; i < rows; i++) {
        double lo = 0.0;
        for (int64_t j = 0; j < tensions; j++) {
            const int64_t s = j % rows == i ? 1 : pick(-1, 1);
            t->a[i][j] = (double)s;
            lo += s < 0 ? -t->cu[j] : s > 0 ? t->cl[j] : 0.0;
        }
        t->a[i][tensions + i] = -(double)T;
        t->rl[i] = t->ru[i] = (double)pick(0, T - 1);
        t->cl[tensions + i] = floor((lo - t->ru[i]) / (double)T);
        t->cu[tensions + i] = t->cl[tensions + i] + 6.0;
    }
}

static bool point_fill(const table *t, double *x)
{
    for (int64_t j = t->ny; j < t->nc; j++) {
        bool found = false;
        for (double z = t->cl[j]; z <= t->cu[j] && !found; z += 1.0) {
            x[j] = z;
            found = true;
            for (int64_t i = 0; i < t->nr && found; i++) {
                if (t->a[i][j] == 0.0)
                    continue;
                double v = 0.0;
                for (int64_t k = 0; k < t->nc; k++)
                    v += t->a[i][k] * (k < t->ny || k == j ? x[k] : 0.0);
                found = v >= t->rl[i] && v <= t->ru[i];
            }
        }
        if (!found)
            return false;
    }
    return true;
}

static bool point_next(const table *t, double *x)
{
    for (int64_t j = 0; j < t->ny; j++) {
        x[j] += 1.0;
        if (x[j] <= t->cu[j])
            return true;
        x[j] = t->cl[j];
    }
    return false;
}

static double best_point(const table *t, int64_t *points)
{
    double x[MOST], best = INFINITY;
    memcpy(x, t->cl, sizeof x);
    *points = 0;
    do {
        if (!point_fill(t, x))
            continue;
        double v = 0.0;
        for (int64_t j = 0; j < t->nc; j++)
            v += t->cost[j] * x[j];
        best = fmin(best, v);
        ++*points;
    } while (point_next(t, x));
    return best;
}

static int64_t cuts_hold(const table *t, double *lift)
{
    jaos_model *whole = table_model(t, true), *lp = table_model(t, false);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_model_ensure_rowwise(whole));
    jm_percut *g = nullptr;
    int64_t work = 0, total = 0;
    TEST_ASSERT_TRUE(jm_percut_new(whole, whole->col_lower, whole->col_upper,
                                   &g, &work));
    TEST_ASSERT_NOT_NULL(g);
    double first = 0.0, last = 0.0;
    for (int round = 0; round < 4; round++) {
        double p[MOST];
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(lp));
        if (jaos_status_of(lp) != JAOS_SOLVE_OPTIMAL)
            break;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(lp, &last));
        first = round == 0 ? last : first;
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_solution(lp, p, nullptr, nullptr, nullptr));
        const int64_t n = jm_percut_round(g, whole, p, 1000000, &work);
        TEST_ASSERT_TRUE(n >= 0);
        for (int64_t k = 0; k < n; k++) {
            double cut[MOST] = {0}, x[MOST], at = 0.0, size = 1.0;
            const double lo = jm_percut_get(g, whole, k, cut);
            for (int64_t j = 0; j < t->nc; j++) {
                at += cut[j] * p[j];
                size += fabs(cut[j]);
            }
            TEST_ASSERT_TRUE_MESSAGE(at < lo, "the cut leaves the point out");
            memcpy(x, t->cl, sizeof x);
            do {
                if (!point_fill(t, x))
                    continue;
                double v = 0.0;
                for (int64_t j = 0; j < t->nc; j++)
                    v += cut[j] * x[j];
                TEST_ASSERT_TRUE_MESSAGE(v >= lo - 1e-9 * size,
                                         "the cut keeps every timetable");
            } while (point_next(t, x));
            int64_t idx[MOST], nz = 0;
            double val[MOST];
            for (int64_t j = 0; j < t->nc; j++)
                if (cut[j] != 0.0) {
                    idx[nz] = j;
                    val[nz++] = cut[j];
                }
            const int64_t start[2] = {0, nz};
            const double hi = INFINITY;
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                jaos_add_rows(lp, 1, &lo, &hi, nz, start, idx, val));
        }
        total += n;
        if (n == 0)
            break;
    }
    *lift += last - first;
    jm_percut_free(g);
    jaos_model_free(whole);
    jaos_model_free(lp);
    return total;
}

static void test_the_cuts_of_a_network_keep_every_timetable(void)
{
    int64_t cuts = 0;
    double lift = 0.0;
    for (int trial = 0; trial < 24; trial++) {
        table t;
        network(&t, 4, pick(5, 8), trial % 2 == 1);
        cuts += cuts_hold(&t, &lift);
    }
    TEST_ASSERT_TRUE(cuts > 100);
    TEST_ASSERT_TRUE(lift > 1.0);
}

static void test_the_cuts_of_a_cycle_basis_keep_every_timetable(void)
{
    int64_t cuts = 0;
    double lift = 0.0;
    for (int trial = 0; trial < 24; trial++) {
        table t;
        cycles(&t, 6, 3);
        cuts += cuts_hold(&t, &lift);
    }
    TEST_ASSERT_TRUE(cuts > 50);
    TEST_ASSERT_TRUE(lift > 1.0);
}

static void test_the_tree_ends_at_the_best_timetable_with_and_without(void)
{
    int64_t nodes[2] = {0, 0}, met = 0;
    for (int trial = 0; trial < 30; trial++) {
        table t;
        if (trial % 2 == 0)
            network(&t, 4, pick(5, 8), trial % 4 == 0);
        else
            cycles(&t, 6, 3);
        int64_t points = 0;
        const double whole = best_point(&t, &points);
        double best = whole;
        for (int on = 0; on < 2; on++) {
            jaos_model *m = table_model(&t, true);
            TEST_ASSERT_EQUAL_INT(JAOS_OK,
                                  jaos_set_mip_period_rounds(m, on ? -1 : 0));
            TEST_ASSERT_TRUE(m->cfg.mip_period_rounds_set == (on == 0));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_heuristics(m, false));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
            const jaos_solve_status ended = jaos_status_of(m);
            if (points > 0)
                TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, ended);
            double obj = INFINITY;
            if (ended == JAOS_SOLVE_OPTIMAL)
                TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
            else
                TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_INFEASIBLE, ended);
            if (on == 0 && trial % 2 == 1) {
                TEST_ASSERT_TRUE(!(obj > whole + 1e-6 * (1.0 + fabs(whole))));
                best = obj;
            }
            TEST_ASSERT_TRUE(isfinite(best) == isfinite(obj));
            if (isfinite(best)) {
                TEST_ASSERT_DOUBLE_WITHIN(1e-6 * (1.0 + fabs(best)), best,
                                          obj);
                met += on;
            }
            jaos_mip_report rep;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
            nodes[on] += rep.nodes;
            jaos_model_free(m);
        }
    }
    TEST_ASSERT_TRUE(met > 10);
    TEST_ASSERT_TRUE(nodes[1] < nodes[0]);
    TEST_ASSERT_EQUAL_INT(JAOS_ERR_INVALID_INPUT,
                          jaos_set_mip_period_rounds(nullptr, 1));
}

static void test_a_model_without_a_period_gives_nothing(void)
{
    table t;
    for (int kind = 0; kind < 4; kind++) {
        network(&t, 4, 6, false);
        if (kind == 0)
            for (int64_t i = 0; i < t.nr; i++)
                t.a[i][t.ny + i] = 1.0;
        if (kind == 1)
            for (int64_t i = 0; i < t.nr; i++)
                t.a[i][t.ny + i] = (double)(T + i);
        if (kind == 2)
            for (int64_t j = 0; j < t.ny; j++)
                t.cu[j] = INFINITY;
        if (kind == 3)
            for (int64_t i = 0; i < t.nr; i++)
                t.ru[i] = INFINITY;
        jaos_model *m = table_model(&t, true);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_model_ensure_rowwise(m));
        jm_percut *g = nullptr;
        int64_t work = 0;
        TEST_ASSERT_TRUE(jm_percut_new(m, m->col_lower, m->col_upper, &g,
                                       &work));
        TEST_ASSERT_NULL(g);
        jaos_model_free(m);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_cuts_of_a_network_keep_every_timetable);
    RUN_TEST(test_the_cuts_of_a_cycle_basis_keep_every_timetable);
    RUN_TEST(test_the_tree_ends_at_the_best_timetable_with_and_without);
    RUN_TEST(test_a_model_without_a_period_gives_nothing);
    return UNITY_END();
}
