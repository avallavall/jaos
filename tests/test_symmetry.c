/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "jaos_internal.h"
#include "jaos_sys.h"
#include <math.h>
#include <string.h>
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static jaos_model *covering(const double *cost)
{
    const double cl[3] = {0.0, 0.0, 0.0}, cu[3] = {1.0, 1.0, 1.0};
    const double rl[1] = {1.0}, ru[1] = {INFINITY};
    const int64_t as[4] = {0, 1, 2, 3}, ai[3] = {0, 0, 0};
    const double av[3] = {1.0, 1.0, 1.0};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 3, 1, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     3, as, ai, av));
    for (int64_t j = 0; j < 3; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    return m;
}

static void test_three_alike_columns_are_one_orbit(void)
{
    const double c[3] = {1.0, 1.0, 1.0};
    jaos_model *m = covering(c);
    jm_symmetry s;
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_symmetry_find(m, 100000, 0.0, &s, &work));
    TEST_ASSERT_TRUE(s.ngen >= 1);
    TEST_ASSERT_EQUAL_INT64(1, s.norbit);
    TEST_ASSERT_EQUAL_INT64(3, s.largest);
    TEST_ASSERT_TRUE(work > 0);
    for (int64_t k = 0; k < s.ngen; k++) {
        bool seen[3] = {false, false, false};
        for (int64_t j = 0; j < 3; j++) {
            TEST_ASSERT_TRUE(s.gen[k * 3 + j] >= 0 && s.gen[k * 3 + j] < 3);
            seen[s.gen[k * 3 + j]] = true;
        }
        TEST_ASSERT_TRUE(seen[0] && seen[1] && seen[2]);
    }
    TEST_ASSERT_EQUAL_INT64(s.orbit[0], s.orbit[1]);
    TEST_ASSERT_EQUAL_INT64(s.orbit[0], s.orbit[2]);
    jm_symmetry_free(&s);
    jaos_model_free(m);
}

static void test_the_conjugates_exchange_every_pair_of_alike_columns(void)
{
    enum { N = 6 };
    double c[N], cl[N], cu[N], av[N];
    int64_t as[N + 1], ai[N];
    const double rl[1] = {2.5}, ru[1] = {INFINITY};
    for (int64_t j = 0; j < N; j++) {
        c[j] = cu[j] = av[j] = 1.0;
        cl[j] = 0.0;
        as[j] = j;
        ai[j] = 0;
    }
    as[N] = N;
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, N, as,
                     ai, av));
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    jm_symmetry s;
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
                          jm_symmetry_find(m, 1000000, 0.0, &s, &work));
    TEST_ASSERT_TRUE(s.found >= 1 && s.ngen == s.found);
    TEST_ASSERT_TRUE(jm_symmetry_close(&s, 0, &work));
    TEST_ASSERT_EQUAL_INT64(s.found, s.ngen);
    TEST_ASSERT_TRUE(jm_symmetry_close(&s, 1000000, &work));
    TEST_ASSERT_TRUE(s.ngen > s.found);
    for (int64_t a = 0; a < s.ngen; a++)
        for (int64_t b = 0; b < a; b++)
            TEST_ASSERT_TRUE(memcmp(s.gen + a * N, s.gen + b * N,
                                    N * sizeof *s.gen) != 0);
    for (int64_t keep = 0; keep < N; keep++) {
        int64_t reach[N];
        for (int64_t j = 0; j < N; j++)
            reach[j] = j;
        for (int64_t pass = 0; pass < N; pass++)
            for (int64_t k = 0; k < s.ngen; k++) {
                const int64_t *const p = s.gen + k * N;
                if (p[keep] != keep)
                    continue;
                for (int64_t j = 0; j < N; j++) {
                    const int64_t least = reach[j] < reach[p[j]] ? reach[j]
                                                                 : reach[p[j]];
                    reach[j] = reach[p[j]] = least;
                }
            }
        for (int64_t j = 0; j < N; j++)
            TEST_ASSERT_EQUAL_INT64_MESSAGE(
                j == keep ? keep : keep == 0 ? 1 : 0, reach[j],
                "the columns left are one orbit with any one held");
    }
    const int64_t found = s.found;
    jm_symmetry_free(&s);
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.0, obj);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.symmetry_generators <= found);
    jaos_model_free(m);
}

static void test_a_negated_row_is_coloured_as_its_twin(void)
{
    const double c[2] = {1.0, 1.0};
    const double cl[2] = {0.0, 0.0}, cu[2] = {1.0, 1.0};
    const int64_t as[3] = {0, 2, 4}, ai[4] = {0, 1, 0, 1};
    for (int pass = 0; pass < 2; pass++) {
        const double z = pass == 0 ? 1.0 : -1.0;
        const double rl[2] = {-INFINITY, pass == 0 ? -INFINITY : -3.0};
        const double ru[2] = {3.0, pass == 0 ? 3.0 : INFINITY};
        const double av[4] = {1.0, 2.0 * z, 2.0, 1.0 * z};
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 2, 2, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         4, as, ai, av));
        for (int64_t j = 0; j < 2; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        jm_symmetry s;
        int64_t work = 0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_symmetry_find(m, 100000, 0.0, &s, &work));
        TEST_ASSERT_EQUAL_INT64_MESSAGE(1, s.norbit,
            "x0 + 2 x1 <= 3 and -2 x0 - x1 >= -3 swap with their columns");
        TEST_ASSERT_EQUAL_INT64(2, s.largest);
        jm_symmetry_free(&s);
        jaos_model_free(m);
    }
}

static void test_different_costs_leave_no_symmetry(void)
{
    const double c[3] = {1.0, 2.0, 3.0};
    jaos_model *m = covering(c);
    jm_symmetry s;
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_symmetry_find(m, 100000, 0.0, &s, &work));
    TEST_ASSERT_EQUAL_INT64(0, s.ngen);
    TEST_ASSERT_EQUAL_INT64(0, s.norbit);
    TEST_ASSERT_NULL(s.orbit);
    jm_symmetry_free(&s);
    jaos_model_free(m);
}

static void test_two_alike_columns_beside_a_third(void)
{
    const double c[3] = {1.0, 2.0, 1.0};
    jaos_model *m = covering(c);
    jm_symmetry s;
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_symmetry_find(m, 100000, 0.0, &s, &work));
    TEST_ASSERT_EQUAL_INT64(1, s.ngen);
    TEST_ASSERT_EQUAL_INT64(1, s.norbit);
    TEST_ASSERT_EQUAL_INT64(2, s.largest);
    TEST_ASSERT_EQUAL_INT64(2, s.gen[0]);
    TEST_ASSERT_EQUAL_INT64(1, s.gen[1]);
    TEST_ASSERT_EQUAL_INT64(0, s.gen[2]);
    jm_symmetry_free(&s);
    jaos_model_free(m);
}

static void test_the_tree_reports_the_orbits_and_the_switch_holds(void)
{
    const double c[3] = {1.0, 1.0, 1.0};
    for (int on = 1; on >= 0; on--) {
        jaos_model *m = covering(c);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_symmetry(m, on));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_orbital(m, on));
        TEST_ASSERT_TRUE(m->cfg.mip_symmetry_set);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        if (on) {
            TEST_ASSERT_TRUE(rep.symmetry_generators >= 1);
            TEST_ASSERT_EQUAL_INT64(1, rep.symmetry_orbits);
        } else {
            TEST_ASSERT_EQUAL_INT64(0, rep.symmetry_generators);
            TEST_ASSERT_EQUAL_INT64(0, rep.symmetry_orbits);
        }
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_symmetry(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_symmetry_set);
        jaos_model_free(m);
    }
}

static void test_a_six_cycle_is_one_orbit_with_a_rotation_and_a_reflection(void)
{
    const double c[6] = {1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
    const double cl[6] = {0, 0, 0, 0, 0, 0}, cu[6] = {1, 1, 1, 1, 1, 1};
    const double rl[6] = {-INFINITY, -INFINITY, -INFINITY, -INFINITY,
                          -INFINITY, -INFINITY};
    const double ru[6] = {1, 1, 1, 1, 1, 1};
    const int64_t as[7] = {0, 2, 4, 6, 8, 10, 12};
    const int64_t ai[12] = {5, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5};
    const double av[12] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 6, 6, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     12, as, ai, av));
    for (int64_t j = 0; j < 6; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    jm_symmetry s;
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_symmetry_find(m, 1000000, 0.0, &s, &work));
    TEST_ASSERT_TRUE(s.ngen >= 2);
    TEST_ASSERT_EQUAL_INT64(1, s.norbit);
    TEST_ASSERT_EQUAL_INT64(6, s.largest);
    for (int64_t k = 0; k < s.ngen; k++) {
        const int64_t *g = s.gen + k * 6;
        bool moves = false;
        for (int64_t j = 0; j < 6; j++) {
            const int64_t d = (g[(j + 1) % 6] - g[j] + 12) % 6;
            TEST_ASSERT_TRUE(d == 1 || d == 5);
            moves = moves || g[j] != j;
        }
        TEST_ASSERT_TRUE(moves);
    }
    jm_symmetry_free(&s);
    jaos_model_free(m);
}

static void test_orbital_branching_shortens_a_symmetric_tree(void)
{
#if defined(JAOS_PRESOLVE_FAULT_OFFBYONE) || defined(JAOS_PRESOLVE_FAULT_WRONGDUAL)
    TEST_IGNORE_MESSAGE("positive test — skipped under either fault build");
#else
    const double c[6] = {1, 1, 1, 1, 1, 1};
    const double cl[6] = {0, 0, 0, 0, 0, 0}, cu[6] = {1, 1, 1, 1, 1, 1};
    const double rl[1] = {2.5}, ru[1] = {INFINITY};
    const int64_t as[7] = {0, 1, 2, 3, 4, 5, 6}, ai[6] = {0, 0, 0, 0, 0, 0};
    const double av[6] = {1, 1, 1, 1, 1, 1};
    int64_t nodes[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, 6, 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                         6, as, ai, av));
        for (int64_t j = 0; j < 6; j++)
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
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_conflicts(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_hull_rounds(m, 0));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_orbital(m, on));
        TEST_ASSERT_TRUE(m->cfg.mip_orbital_set);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.0, obj);
        jaos_mip_report rep;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
        nodes[on] = rep.nodes;
        if (on)
            TEST_ASSERT_EQUAL_INT64(1, rep.symmetry_orbits);
        else
            TEST_ASSERT_EQUAL_INT64(0, rep.symmetry_orbits);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_orbital(m, -1));
        TEST_ASSERT_FALSE(m->cfg.mip_orbital_set);
        jaos_model_free(m);
    }
    TEST_ASSERT_TRUE(nodes[1] < nodes[0]);
#endif
}

static void test_a_work_cap_of_nothing_finds_nothing_and_says_so(void)
{
    const double c[3] = {1.0, 1.0, 1.0};
    jaos_model *m = covering(c);
    jm_symmetry s;
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jm_symmetry_find(m, 0, 0.0, &s, &work));
    TEST_ASSERT_EQUAL_INT64(0, s.ngen);
    jm_symmetry_free(&s);
    jaos_model_free(m);
}

static void test_a_deadline_already_past_ends_the_search_at_once(void)
{
    const double c[3] = {1.0, 1.0, 1.0};
    jaos_model *m = covering(c);
    jm_symmetry s;
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jm_symmetry_find(m, 100000, jm_monotonic_seconds(), &s, &work));
    TEST_ASSERT_EQUAL_INT64(0, s.ngen);
    TEST_ASSERT_EQUAL_INT64(0, work);
    jm_symmetry_free(&s);
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jm_symmetry_find(m, 100000, jm_monotonic_seconds() + 3600.0, &s,
                         &work));
    TEST_ASSERT_TRUE(s.ngen >= 1);
    TEST_ASSERT_TRUE(work > 0);
    jm_symmetry_free(&s);
    jaos_model_free(m);
}

static void test_an_off_diagonal_q_pair_is_an_edge(void)
{
    const double cost[5] = {-1.0, -1.0, -1.0, -1.0, -3.0};
    const double cl[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
    const double cu[5] = {1.0, 1.0, 1.0, 1.0, 1.0};
    const double rl[1] = {-INFINITY}, ru[1] = {1.0};
    const int64_t as[6] = {0, 1, 2, 3, 4, 4}, ai[4] = {0, 0, 0, 0};
    const double av[4] = {1.0, 1.0, 1.0, 1.0};
    const int64_t qr[6] = {0, 1, 2, 3, 4, 4};
    const int64_t qc[6] = {0, 1, 2, 3, 3, 4};
    const double qv[6] = {1.0, 1.0, 1.0, 1.0, -2.0, 5.0};

    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, 5, 1, JAOS_MINIMIZE, 0.0, cost, cl, cu, rl, ru,
                     4, as, ai, av));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_quadratic(m, 6, qr, qc, qv));
    for (int64_t j = 0; j < 5; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));

    jm_symmetry s;
    int64_t work = 0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jm_symmetry_find(m, 1000000, 0.0, &s, &work));
    TEST_ASSERT_TRUE(s.ngen >= 1);
    TEST_ASSERT_EQUAL_INT64(s.orbit[0], s.orbit[1]);
    TEST_ASSERT_EQUAL_INT64(s.orbit[0], s.orbit[2]);
    TEST_ASSERT_TRUE(s.orbit[3] != s.orbit[0]);
    TEST_ASSERT_TRUE(s.orbit[4] != s.orbit[0]);
    for (int64_t k = 0; k < s.ngen; k++) {
        TEST_ASSERT_EQUAL_INT64(3, s.gen[k * 5 + 3]);
        TEST_ASSERT_EQUAL_INT64(4, s.gen[k * 5 + 4]);
    }
    jm_symmetry_free(&s);

    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_symmetry(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -3.0, obj);
    jaos_mip_report rep;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(m, &rep));
    TEST_ASSERT_TRUE(rep.symmetry_generators >= 1);
    jaos_model_free(m);
}

static jaos_model *grouped(void)
{
    enum { G = 4, W = 10, N = G * W };
    double c[N], cl[N], cu[N], av[2 * N];
    int64_t as[N + 1], ai[2 * N];
    const double rl[G + 1] = {5.5, 5.5, 5.5, 5.5, -INFINITY};
    const double ru[G + 1] = {INFINITY, INFINITY, INFINITY, INFINITY, 30.0};
    for (int j = 0; j < N; j++) {
        c[j] = 1.0 + j / W;
        cl[j] = 0.0;
        cu[j] = 1.0;
        as[j] = 2 * j;
        ai[2 * j] = j / W;
        av[2 * j] = 1.0;
        ai[2 * j + 1] = G;
        av[2 * j + 1] = 1.0;
    }
    as[N] = 2 * N;
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, N, G + 1, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru,
                     2 * N, as, ai, av));
    for (int64_t j = 0; j < N; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_symmetry(m, 1));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_orbital(m, 1));
    return m;
}

typedef struct {
    jaos_model *m;
    jaos_status st;
    jm_thread th;
} par_job;

static void par_solve(void *p)
{
    par_job *j = p;
    j->st = jaos_solve(j->m);
}

static void test_trees_in_parallel_threads_find_what_one_thread_finds(void)
{
    enum { T = 8 };
    jaos_model *ref = grouped();
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(ref));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(ref));
    jaos_mip_report want;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(ref, &want));
    TEST_ASSERT_TRUE(want.symmetry_generators > 0);
    const int64_t work = jaos_work_units(ref);
    for (int pass = 0; pass < 5; pass++) {
        par_job job[T];
        for (int k = 0; k < T; k++) {
            job[k].m = grouped();
            job[k].st = JAOS_ERR_IO;
            if (!jm_thread_start(&job[k].th, par_solve, &job[k]))
                par_solve(&job[k]);
        }
        for (int k = 0; k < T; k++) {
            jm_thread_join(&job[k].th);
            TEST_ASSERT_EQUAL_INT(JAOS_OK, job[k].st);
            jaos_mip_report got;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_mip_result(job[k].m, &got));
            TEST_ASSERT_EQUAL_INT64(work, jaos_work_units(job[k].m));
            TEST_ASSERT_EQUAL_INT64(want.nodes, got.nodes);
            TEST_ASSERT_EQUAL_INT64(want.symmetry_generators,
                                    got.symmetry_generators);
            TEST_ASSERT_EQUAL_INT64(want.symmetry_orbits, got.symmetry_orbits);
            jaos_model_free(job[k].m);
        }
    }
    jaos_model_free(ref);
}

static uint64_t draws;

static int64_t draw(int64_t lo, int64_t hi)
{
    draws ^= draws << 13;
    draws ^= draws >> 7;
    draws ^= draws << 17;
    return lo + (int64_t)(draws % (uint64_t)(hi - lo + 1));
}

static jaos_model *alike_bins(uint64_t seed, bool orbital)
{
    draws = seed * UINT64_C(0x9e3779b97f4a7c15) + 29;
    enum { MOST = 5 * 4 + 4, ROWS = 5 + 4 + 8 };
    const int64_t items = draw(3, 5), bins = draw(3, 4), pairs = draw(0, 2);
    const int64_t nc = items * bins + bins, nr = items + bins + pairs * bins;
    double a[ROWS][MOST] = {0}, c[MOST], cl[MOST] = {0}, cu[MOST];
    double rl[ROWS], ru[ROWS], av[ROWS * MOST];
    int64_t as[MOST + 1] = {0}, ai[ROWS * MOST], nz = 0;
    for (int64_t j = 0; j < nc; j++) {
        c[j] = j < items * bins ? 0.0 : 1.0;
        cu[j] = 1.0;
    }
    const double room = (double)draw(9, 14);
    for (int64_t i = 0; i < items; i++) {
        const double w = (double)draw(3, 8), side = (double)draw(0, 2);
        rl[i] = ru[i] = 1.0;
        for (int64_t b = 0; b < bins; b++) {
            a[i][i * bins + b] = 1.0;
            a[items + b][i * bins + b] = w;
            c[i * bins + b] = side / 8.0;
        }
    }
    for (int64_t b = 0; b < bins; b++) {
        a[items + b][items * bins + b] = -room;
        rl[items + b] = -INFINITY;
        ru[items + b] = 0.0;
    }
    for (int64_t p = 0; p < pairs; p++) {
        const int64_t i = draw(0, items - 1), k = (i + draw(1, items - 1)) % items;
        for (int64_t b = 0; b < bins; b++) {
            const int64_t at = items + bins + p * bins + b;
            a[at][i * bins + b] = a[at][k * bins + b] = 1.0;
            a[at][items * bins + b] = -1.0;
            rl[at] = -INFINITY;
            ru[at] = 0.0;
        }
    }
    for (int64_t j = 0; j < nc; j++) {
        for (int64_t i = 0; i < nr; i++)
            if (a[i][j] != 0.0) {
                ai[nz] = i;
                av[nz++] = a[i][j];
            }
        as[j + 1] = nz;
    }
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, nc, nr, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, nz, as,
                     ai, av));
    for (int64_t j = 0; j < nc; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_orbital(m, orbital));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_presolve(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cover_rounds(m, 0));
    return m;
}

static void test_bins_all_alike_keep_their_answer(void)
{
    int64_t optimal = 0, by_rows = 0;
    for (uint64_t seed = 1; seed <= 300; seed++) {
        jaos_model *m = alike_bins(seed, true), *plain = alike_bins(seed, false);
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(plain));
        TEST_ASSERT_EQUAL_INT(jaos_status_of(plain), jaos_status_of(m));
        TEST_ASSERT_FALSE(plain->mip_ties_by_rows);
        by_rows += m->mip_ties_by_rows;
        if (jaos_status_of(m) == JAOS_SOLVE_OPTIMAL) {
            double want = 0.0, got = 0.0;
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(plain, &want));
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &got));
            TEST_ASSERT_DOUBLE_WITHIN(1e-6, want, got);
            optimal++;
        }
        jaos_model_free(m);
        jaos_model_free(plain);
    }
    TEST_ASSERT_TRUE(optimal >= 100);
    TEST_ASSERT_TRUE(by_rows >= 40);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_three_alike_columns_are_one_orbit);
    RUN_TEST(test_different_costs_leave_no_symmetry);
    RUN_TEST(test_two_alike_columns_beside_a_third);
    RUN_TEST(test_the_tree_reports_the_orbits_and_the_switch_holds);
    RUN_TEST(test_a_six_cycle_is_one_orbit_with_a_rotation_and_a_reflection);
    RUN_TEST(test_orbital_branching_shortens_a_symmetric_tree);
    RUN_TEST(test_a_work_cap_of_nothing_finds_nothing_and_says_so);
    RUN_TEST(test_a_deadline_already_past_ends_the_search_at_once);
    RUN_TEST(test_an_off_diagonal_q_pair_is_an_edge);
    RUN_TEST(test_a_negated_row_is_coloured_as_its_twin);
    RUN_TEST(test_the_conjugates_exchange_every_pair_of_alike_columns);
    RUN_TEST(test_trees_in_parallel_threads_find_what_one_thread_finds);
    RUN_TEST(test_bins_all_alike_keep_their_answer);
    return UNITY_END();
}
