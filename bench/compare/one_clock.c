/* SPDX-License-Identifier: Apache-2.0 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <sys/time.h>
#include <time.h>

typedef int (*clock_fn)(clockid_t, struct timespec *);

static clock_fn real_clock;
static struct timespec base;

__attribute__((constructor)) static void start(void)
{
    struct timespec wall, mono;
    real_clock = (clock_fn)dlsym(RTLD_NEXT, "clock_gettime");
    real_clock(CLOCK_REALTIME, &wall);
    real_clock(CLOCK_MONOTONIC, &mono);
    base.tv_sec = wall.tv_sec - mono.tv_sec;
    base.tv_nsec = wall.tv_nsec - mono.tv_nsec;
}

int clock_gettime(clockid_t id, struct timespec *t)
{
    if (real_clock == NULL)
        start();
    if (id != CLOCK_REALTIME && id != CLOCK_REALTIME_COARSE)
        return real_clock(id, t);
    const int r = real_clock(CLOCK_MONOTONIC, t);
    t->tv_sec += base.tv_sec;
    t->tv_nsec += base.tv_nsec;
    if (t->tv_nsec >= 1000000000L) {
        t->tv_nsec -= 1000000000L;
        t->tv_sec++;
    } else if (t->tv_nsec < 0) {
        t->tv_nsec += 1000000000L;
        t->tv_sec--;
    }
    return r;
}

int gettimeofday(struct timeval *restrict tv, void *restrict zone)
{
    struct timespec t;
    (void)zone;
    const int r = clock_gettime(CLOCK_REALTIME, &t);
    tv->tv_sec = t.tv_sec;
    tv->tv_usec = t.tv_nsec / 1000;
    return r;
}

time_t time(time_t *out)
{
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    if (out != NULL)
        *out = t.tv_sec;
    return t.tv_sec;
}
