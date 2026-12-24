/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_internal.h"
#include "unity.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

typedef struct {
    int64_t runs, found, back, off;
} seen;

static void watch(void *user, jaos_log_level level, const char *line)
{
    (void)level;
    seen *const s = user;
    const char *const at = strstr(line, "hold in the whole tree, ");
    long long found = 0, rounds = 0, back = 0;
    if (at == nullptr ||
        sscanf(at, "hold in the whole tree, %lld found in %lld rounds and "
                   "%lld taken back", &found, &rounds, &back) != 3)
        return;
    s->runs++;
    s->found += found;
    s->back += back;
    s->off += strstr(line, "off at the end") != nullptr;
}

static uint64_t rng;

static int64_t draw(int64_t lo, int64_t hi)
{
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return lo + (int64_t)(rng % (uint64_t)(hi - lo + 1));
}

enum { PLANTS = 24, CLIENTS = 14, ARCS = PLANTS * CLIENTS,
       NC = ARCS + 2 * PLANTS, NR = CLIENTS + 2 * PLANTS,
       NZ = 2 * ARCS + 5 * PLANTS };

typedef struct {
    double c[NC], cl[NC], cu[NC], rl[NR], ru[NR], v[NZ];
    int64_t st[NC + 1], ix[NZ];
} network;

static void put(network *q, int64_t *nz, int64_t row, double val)
{
    q->ix[*nz] = row;
    q->v[(*nz)++] = val;
}

static void network_draw(network *q)
{
    int64_t nz = 0;
    for (int64_t k = 0; k < CLIENTS; k++) {
        q->rl[k] = (double)draw(8, 31) + 0.5;
        q->ru[k] = INFINITY;
    }
    for (int64_t p = 0; p < 2 * PLANTS; p++) {
        q->rl[CLIENTS + p] = -INFINITY;
        q->ru[CLIENTS + p] = 0.0;
    }
    for (int64_t j = 0; j < ARCS; j++) {
        q->c[j] = (double)draw(1, 9);
        q->cl[j] = 0.0;
        q->cu[j] = (double)draw(6, 20);
        q->st[j] = nz;
        put(q, &nz, j % CLIENTS, 1.0);
        put(q, &nz, CLIENTS + j / CLIENTS, 1.0);
    }
    for (int64_t p = 0; p < PLANTS; p++) {
        const double size = (double)draw(17, 43);
        const int64_t j = ARCS + p, more = ARCS + PLANTS + p;
        q->c[j] = (double)draw(40, 90);
        q->c[more] = (double)draw(15, 35);
        q->cl[j] = q->cl[more] = 0.0;
        q->cu[j] = 1.0;
        q->cu[more] = 3.0;
        q->st[j] = nz;
        put(q, &nz, CLIENTS + p, -size);
        put(q, &nz, CLIENTS + PLANTS + p, -3.0);
    }
    for (int64_t p = 0; p < PLANTS; p++) {
        q->st[ARCS + PLANTS + p] = nz;
        put(q, &nz, CLIENTS + p, -(double)draw(5, 13));
        put(q, &nz, CLIENTS + PLANTS + p, 1.0);
    }
    q->st[NC] = nz;
}

static double network_solve(const network *q, int64_t threads, int mir,
                            seen *s, int64_t *work)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, NC, NR, JAOS_MINIMIZE, 0.0, q->c, q->cl, q->cu, q->rl,
                     q->ru, q->st[NC], q->st, q->ix, q->v));
    for (int64_t j = ARCS; j < NC; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_threads(m, threads));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_node_mir(m, mir));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_gap(m, 0.0));
    m->cfg.node_pool_work = 1;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_depth(m, 40));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, watch, s));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    *work = jaos_work_units(m);
    jaos_model_free(m);
    return obj;
}

static void test_a_cut_of_the_pool_holds_in_the_whole_tree(void)
{
    static const int seeds[] = {3, 37, 78, 110, 152};
    static network q;
    seen with = {0}, wide = {0}, none = {0};
    for (size_t n = 0; n < sizeof seeds / sizeof *seeds; n++) {
        const int seed = seeds[n];
        rng = (uint64_t)seed * 0x9e3779b97f4a7c15u + 29;
        network_draw(&q);
        int64_t w1 = 0, w2 = 0, w3 = 0;
        const double a = network_solve(&q, 1, 1, &with, &w1);
        const double b = network_solve(&q, 3, 1, &wide, &w2);
        const double plain = network_solve(&q, 1, 0, &none, &w3);
        char what[80];
        (void)snprintf(what, sizeof what, "seed %d: %.17g against %.17g", seed,
                       a, plain);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-6 * (1.0 + fabs(plain)), plain, a,
                                          what);
        TEST_ASSERT_TRUE_MESSAGE(a == b && w1 == w2, what);
    }
    char count[120];
    (void)snprintf(count, sizeof count,
                   "%d runs, %d found, %d back, %d off; %d without node cuts",
                   (int)with.runs, (int)with.found, (int)with.back,
                   (int)with.off, (int)none.runs);
    TEST_ASSERT_TRUE_MESSAGE(with.runs == 5 && with.found > 0 &&
                             with.back > 0 && none.runs == 0, count);
    TEST_ASSERT_TRUE_MESSAGE(wide.found == with.found &&
                             wide.back == with.back, count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_cut_of_the_pool_holds_in_the_whole_tree);
    return UNITY_END();
}
