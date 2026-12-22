/* SPDX-License-Identifier: Apache-2.0 */
#include "jaos_sys.h"
#include "unity.h"

#include <stdatomic.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

constexpr int64_t MOST = 32;

typedef struct {
    atomic_int hits[MOST];
    int64_t sum[MOST];
} lanes_seen;

static void lane_count(void *arg, int64_t id)
{
    lanes_seen *s = arg;
    atomic_fetch_add_explicit(&s->hits[id], 1, memory_order_relaxed);
    int64_t sum = 0;
    for (int64_t k = 0; k <= 200 * id; k++)
        sum += k;
    s->sum[id] = sum;
}

static void every_lane_once(jm_pool *p, int64_t lanes)
{
    lanes_seen s;
    memset(&s, 0, sizeof s);
    jm_pool_run(p, lanes, lane_count, &s);
    for (int64_t k = 0; k < MOST; k++) {
        TEST_ASSERT_EQUAL_INT(k < lanes, atomic_load(&s.hits[k]));
        if (k < lanes)
            TEST_ASSERT_EQUAL_INT64(100 * k * (200 * k + 1), s.sum[k]);
    }
}

static void test_every_lane_runs_once_at_any_size(void)
{
    every_lane_once(nullptr, 5);
    for (int64_t workers = 0; workers <= 5; workers++) {
        jm_pool *p = jm_pool_new(workers);
        TEST_ASSERT_NOT_NULL(p);
        TEST_ASSERT_EQUAL_INT64(workers, jm_pool_workers(p));
        for (int64_t round = 0; round < 200; round++)
            every_lane_once(p, 1 + round % MOST);
        jm_pool_free(p);
    }
}

typedef struct {
    jm_job job;
    int64_t in, out;
    int runs;
} square;

static void square_run(void *arg)
{
    square *s = arg;
    s->out = s->in * s->in;
    s->runs++;
}

static void test_jobs_and_lanes_share_the_threads(void)
{
    for (int64_t workers = 0; workers <= 4; workers++) {
        jm_pool *p = jm_pool_new(workers);
        TEST_ASSERT_NOT_NULL(p);
        square s[3] = {0};
        int64_t live[3] = {0};
        for (int64_t round = 0; round < 300; round++) {
            for (int k = 0; k < 3; k++) {
                if (live[k] > 0 && round >= live[k]) {
                    jm_pool_finish(p, &s[k].job);
                    TEST_ASSERT_EQUAL_INT64(s[k].in * s[k].in, s[k].out);
                    TEST_ASSERT_EQUAL_INT(1, s[k].runs);
                    live[k] = 0;
                }
                if (live[k] == 0 && round % (k + 2) == 0) {
                    s[k].in = round + k;
                    s[k].runs = 0;
                    s[k].job.fn = square_run;
                    s[k].job.arg = &s[k];
                    jm_pool_push(p, &s[k].job);
                    live[k] = round + 1 + k;
                }
            }
            every_lane_once(p, 1 + round % 9);
        }
        for (int k = 0; k < 3; k++)
            if (live[k] > 0)
                jm_pool_finish(p, &s[k].job);
        jm_pool_free(p);
    }
}

static void test_a_dropped_job_does_not_run(void)
{
    jm_pool *p = jm_pool_new(0);
    TEST_ASSERT_NOT_NULL(p);
    square s[4] = {0};
    for (int k = 0; k < 4; k++) {
        s[k].in = k + 1;
        s[k].job.fn = square_run;
        s[k].job.arg = &s[k];
        jm_pool_push(p, &s[k].job);
    }
    TEST_ASSERT_TRUE(jm_pool_drop(p, &s[1].job));
    TEST_ASSERT_TRUE(jm_pool_drop(p, &s[3].job));
    TEST_ASSERT_FALSE(jm_pool_drop(p, &s[3].job));
    jm_pool_push(p, &s[3].job);
    jm_pool_finish(p, &s[3].job);
    jm_pool_finish(p, &s[0].job);
    jm_pool_finish(p, &s[2].job);
    TEST_ASSERT_EQUAL_INT64(1, s[0].out);
    TEST_ASSERT_EQUAL_INT(0, s[1].runs);
    TEST_ASSERT_EQUAL_INT64(9, s[2].out);
    TEST_ASSERT_EQUAL_INT64(16, s[3].out);
    jm_pool_free(p);

    square alone = { .in = 7 };
    alone.job.fn = square_run;
    alone.job.arg = &alone;
    jm_pool_push(nullptr, &alone.job);
    jm_pool_finish(nullptr, &alone.job);
    TEST_ASSERT_EQUAL_INT64(49, alone.out);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_every_lane_runs_once_at_any_size);
    RUN_TEST(test_jobs_and_lanes_share_the_threads);
    RUN_TEST(test_a_dropped_job_does_not_run);
    return UNITY_END();
}
