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
    int64_t kept, dropped;
} seen;

static void watch(void *user, jaos_log_level level, const char *line)
{
    (void)level;
    seen *const s = user;
    if (strstr(line, "root: MIR over every row and cut") == nullptr)
        return;
    s->kept += strstr(line, "; kept") != nullptr;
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

static void test_a_kept_or_dropped_trial_leaves_the_optimum(void)
{
    enum { NC = 12, NR = 3 };
    seen all = {0};
    for (uint64_t seed = 1; seed <= 400; seed++) {
        rng = seed * 0x9e3779b97f4a7c15u + 13;
        double c[NC], cl[NC], cu[NC], rl[NR], ru[NR], v[NR * NC];
        double a[NR][NC];
        int64_t st[NC + 1] = {0}, ix[NR * NC], nz = 0;
        for (int64_t j = 0; j < NC; j++) {
            c[j] = (double)draw(5, 60);
            cl[j] = 0.0;
            cu[j] = 1.0;
        }
        for (int64_t i = 0; i < NR; i++) {
            double sum = 0.0;
            for (int64_t j = 0; j < NC; j++) {
                a[i][j] = draw(0, 3) == 0 ? 0.0 : (double)draw(5, 90);
                sum += a[i][j];
            }
            rl[i] = floor(sum * (double)draw(3, 7) / 10.0);
            ru[i] = INFINITY;
        }
        for (int64_t j = 0; j < NC; j++) {
            for (int64_t i = 0; i < NR; i++)
                if (a[i][j] != 0.0) {
                    ix[nz] = i;
                    v[nz++] = a[i][j];
                }
            st[j + 1] = nz;
        }
        double best = INFINITY;
        for (int64_t set = 0; set < (int64_t)1 << NC; set++) {
            double cost = 0.0, act[NR] = {0};
            for (int64_t j = 0; j < NC; j++)
                if (set >> j & 1) {
                    cost += c[j];
                    for (int64_t i = 0; i < NR; i++)
                        act[i] += a[i][j];
                }
            if (cost < best && act[0] >= rl[0] && act[1] >= rl[1] &&
                act[2] >= rl[2])
                best = cost;
        }
        jaos_model *m = nullptr;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_model_new(&m));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
            jaos_load_lp(m, NC, NR, JAOS_MINIMIZE, 0.0, c, cl, cu, rl, ru, nz,
                         st, ix, v));
        for (int64_t j = 0; j < NC; j++)
            TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_col_integer(m, j, true));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_set_log_callback(m, watch, &all));
        TEST_ASSERT_EQUAL_INT(JAOS_OK,
                              jaos_set_log_level(m, JAOS_LOG_SUMMARY));
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_solve(m));
        char what[40];
        (void)snprintf(what, sizeof what, "seed %d", (int)seed);
        TEST_ASSERT_EQUAL_INT_MESSAGE(JAOS_SOLVE_OPTIMAL, jaos_status_of(m), what);
        double obj = 0.0;
        TEST_ASSERT_EQUAL_INT(JAOS_OK, jaos_objective(m, &obj));
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-6, best, obj, what);
        jaos_model_free(m);
    }
    char count[80];
    (void)snprintf(count, sizeof count, "%d kept, %d dropped", (int)all.kept,
                   (int)all.dropped);
    TEST_ASSERT_TRUE_MESSAGE(all.kept >= 20 && all.dropped >= 20, count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_kept_or_dropped_trial_leaves_the_optimum);
    return UNITY_END();
}
