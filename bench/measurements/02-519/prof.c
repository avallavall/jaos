/* prof.c — a sampler for LD_PRELOAD: every 10 ms of CPU it keeps the call stack, and at exit writes the stacks to PROF_OUT as offsets into the program, innermost first */
#define _GNU_SOURCE
#include <execinfo.h>
#include <link.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#define DEPTH 24
#define MOST 200000
static void *(*stk)[DEPTH];
static int len[MOST], count;
static unsigned long base;
static int first(struct dl_phdr_info *i, size_t n, void *p)
{
    (void)n; (void)p;
    base = i->dlpi_addr;
    return 1;
}
static void hit(int s)
{
    (void)s;
    const int k = __atomic_fetch_add(&count, 1, __ATOMIC_RELAXED);
    if (k < MOST)
        len[k] = backtrace(stk[k], DEPTH);
}
static void done(void)
{
    struct itimerval z = {0};
    setitimer(ITIMER_PROF, &z, NULL);
    FILE *f = fopen(getenv("PROF_OUT") ? getenv("PROF_OUT") : "prof.out", "w");
    for (int k = 0; f && k < count && k < MOST; k++) {
        for (int d = 2; d < len[k]; d++)
            fprintf(f, "%lx ", (unsigned long)stk[k][d] - base);
        fputc('\n', f);
    }
    if (f)
        fclose(f);
}
__attribute__((constructor)) static void start(void)
{
    void *warm[4];
    backtrace(warm, 4);
    stk = calloc(MOST, sizeof *stk);
    dl_iterate_phdr(first, NULL);
    struct sigaction a = {0};
    a.sa_handler = hit;
    a.sa_flags = SA_RESTART;
    sigaction(SIGPROF, &a, NULL);
    struct itimerval t = {{0, 10000}, {0, 10000}};
    setitimer(ITIMER_PROF, &t, NULL);
    atexit(done);
}
