/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos.h"
#include "unity.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

typedef struct {
    int64_t kept, dropped, dived;
} seen;

static void watch(void *user, jaos_log_level level, const char *line)
{
    (void)level;
    seen *const s = user;
    s->dived += strstr(line, "a dive that propagates its roundings ran") !=
                nullptr;
    if (strstr(line, "more rounds of cuts at the root") == nullptr)
        return;
    s->kept += strstr(line, "the tree starts again from it") != nullptr;
    s->dropped += strstr(line, "; dropped") != nullptr;
}

static uint64_t rng;

static int64_t draw(int64_t lo, int64_t hi)
{
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return lo + (int64_t)(rng % (uint64_t)(hi - lo + 1));
}

enum { ITEMS = 4, DAYS = 10, CELLS = ITEMS * DAYS, NC = 5 * CELLS,
       NR = 2 * CELLS + DAYS, NZ = 10 * CELLS };
enum { MAKE, SETUP, STOCK, OWED, LOST };

typedef struct {
    double c[NC], cl[NC], cu[NC], rl[NR], ru[NR], v[NZ];
    int64_t st[NC + 1], ix[NZ];
} lots;

static void put(lots *q, int64_t *nz, int64_t row, double val)
{
    q->ix[*nz] = row;
    q->v[(*nz)++] = val;
}

static void lots_draw(lots *q)
{
    static const int64_t low[5] = {0, 30, 1, 3, 12};
    static const int64_t high[5] = {3, 90, 3, 6, 20};
    int64_t nz = 0;
    for (int64_t k = 0; k < CELLS; k++) {
        q->rl[k] = q->ru[k] = (double)draw(0, 24);
        q->rl[CELLS + k] = -INFINITY;
        q->ru[CELLS + k] = 0.0;
    }
    for (int64_t t = 0; t < DAYS; t++) {
        q->rl[2 * CELLS + t] = -INFINITY;
        q->ru[2 * CELLS + t] = 70.0;
    }
    for (int64_t kind = MAKE; kind <= LOST; kind++)
        for (int64_t k = 0; k < CELLS; k++) {
            const int64_t j = kind * CELLS + k, t = k % DAYS;
            const bool on = kind == SETUP, next = t + 1 < DAYS;
            q->cl[j] = 0.0;
            q->cu[j] = on ? 1.0 : INFINITY;
            q->c[j] = (double)draw(low[kind], high[kind]);
            q->st[j] = nz;
            if (!on)
                put(q, &nz, k, kind == STOCK ? -1.0 : 1.0);
            if (next && (kind == STOCK || kind == OWED))
                put(q, &nz, k + 1, kind == STOCK ? 1.0 : -1.0);
            if (on || kind == MAKE) {
                put(q, &nz, CELLS + k, on ? -70.0 : 1.0);
                put(q, &nz, 2 * CELLS + t, on ? (double)draw(3, 9) : 1.0);
            }
        }
    q->st[NC] = nz;
}

static double lots_solve(const lots *q, int64_t threads, bool cuts, seen *s,
                         int64_t *work)
{
    jaos_model *m = nullptr;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
    TEST_ASSERT_EQUAL_INT(JAOS_OK,
        jaos_load_lp(m, NC, NR, JAOS_MINIMIZE, 0.0, q->c, q->cl, q->cu, q->rl,
                     q->ru, q->st[NC], q->st, q->ix, q->v));
    for (int64_t j = SETUP * CELLS; j < STOCK * CELLS; j++)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_threads(m, threads));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, watch, s));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_level(m, JAOS_LOG_SUMMARY));
    if (!cuts)
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_mip_cut_rounds(m, 0));
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
    TEST_ASSERT_EQUAL_INT(JAOS_SOLVE_OPTIMAL, jaos_status_of(m));
    double obj = 0.0;
    TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
    *work = jaos_work_units(m);
    jaos_model_free(m);
    return obj;
}

static void test_the_tree_from_a_new_root_keeps_the_optimum(void)
{
    static const uint64_t seeds[] = {4, 22, 26, 45, 91, 98};
    static lots q;
    seen all = {0}, none = {0}, again = {0};
    for (size_t n = 0; n < sizeof seeds / sizeof *seeds; n++) {
        rng = seeds[n] * 0x9e3779b97f4a7c15u + 29;
        lots_draw(&q);
        int64_t w1 = 0, w2 = 0, w3 = 0;
        const double with = lots_solve(&q, 1, true, &all, &w1);
        const double wide = lots_solve(&q, 3, true, &again, &w2);
        const double plain = lots_solve(&q, 1, false, &none, &w3);
        char what[40];
        (void)snprintf(what, sizeof what, "seed %d", (int)seeds[n]);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-6 * (1.0 + fabs(plain)), plain,
                                          with, what);
        TEST_ASSERT_TRUE_MESSAGE(with == wide && w1 == w2, what);
    }
    char count[80];
    (void)snprintf(count, sizeof count,
                   "%d kept, %d dropped, %d without cuts, %d dived",
                   (int)all.kept, (int)all.dropped,
                   (int)(none.kept + none.dropped), (int)all.dived);
    TEST_ASSERT_TRUE_MESSAGE(all.kept >= 1 && all.dropped >= 1 &&
                             all.dived >= all.kept &&
                             none.kept + none.dropped == 0, count);
    TEST_ASSERT_TRUE(again.kept == all.kept && again.dropped == all.dropped &&
                     again.dived == all.dived);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_tree_from_a_new_root_keeps_the_optimum);
    return UNITY_END();
}
