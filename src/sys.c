/* SPDX-License-Identifier: Apache-2.0 */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif

#include "jaos_sys.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <locale.h>
#include <sys/stat.h>

bool jm_locale_c_enter(jm_locale *l)
{
    l->cloc = nullptr;
    l->prev = nullptr;
    l->saved = nullptr;
    l->active = false;
    _configthreadlocale(_ENABLE_PER_THREAD_LOCALE);
    const char *cur = setlocale(LC_ALL, nullptr);
    if (cur == nullptr)
        return false;
    l->saved = _strdup(cur);
    if (l->saved == nullptr)
        return false;
    if (setlocale(LC_ALL, "C") == nullptr) {
        free(l->saved);
        l->saved = nullptr;
        return false;
    }
    l->active = true;
    return true;
}

void jm_locale_leave(jm_locale *l)
{
    if (!l->active)
        return;
    setlocale(LC_ALL, l->saved);
    free(l->saved);
    l->saved = nullptr;
    l->active = false;
}

static FILE *scratch_file(void)
{
    char dir[MAX_PATH + 1], name[MAX_PATH + 1];
    const DWORD n = GetTempPathA(sizeof dir, dir);
    if (n == 0 || n > MAX_PATH)
        return nullptr;
    if (GetTempFileNameA(dir, "jms", 0, name) == 0)
        return nullptr;
    const int fd = _open(name, _O_RDWR | _O_BINARY | _O_TRUNC |
                               _O_TEMPORARY | _O_SHORT_LIVED,
                         _S_IREAD | _S_IWRITE);
    if (fd < 0) {
        DeleteFileA(name);
        return nullptr;
    }
    FILE *f = _fdopen(fd, "w+b");
    if (f == nullptr)
        _close(fd);
    return f;
}

bool jm_memstream_open(jm_memstream *ms)
{
    ms->buf = nullptr;
    ms->len = 0;
    ms->f = scratch_file();
    return ms->f != nullptr;
}

bool jm_memstream_close(jm_memstream *ms)
{
    FILE *f = ms->f;
    ms->f = nullptr;
    if (f == nullptr)
        return false;
    bool ok = fflush(f) == 0 && fseek(f, 0, SEEK_END) == 0;
    long end = ok ? ftell(f) : -1L;
    ok = ok && end >= 0 && fseek(f, 0, SEEK_SET) == 0;
    if (ok) {
        ms->buf = malloc((size_t)end + 1);
        ok = ms->buf != nullptr;
    }
    if (ok && end > 0)
        ok = fread(ms->buf, 1, (size_t)end, f) == (size_t)end;
    if (ok) {
        ms->buf[end] = '\0';
        ms->len = (size_t)end;
    } else {
        free(ms->buf);
        ms->buf = nullptr;
        ms->len = 0;
    }
    if (fclose(f) != 0)
        ok = false;
    return ok;
}

int jm_strcasecmp(const char *a, const char *b)
{
    return _stricmp(a, b);
}

double jm_monotonic_seconds(void)
{
    LARGE_INTEGER freq, now;
    if (!QueryPerformanceFrequency(&freq) || !QueryPerformanceCounter(&now) ||
        freq.QuadPart == 0)
        return 0.0;
    return (double)now.QuadPart / (double)freq.QuadPart;
}

static DWORD WINAPI thread_body(LPVOID p)
{
    jm_thread *t = p;
    t->fn(t->arg);
    return 0;
}

bool jm_thread_start(jm_thread *t, void (*fn)(void *), void *arg)
{
    t->handle = nullptr;
    t->fn = fn;
    t->arg = arg;
    t->started = false;
    HANDLE h = CreateThread(nullptr, 0, thread_body, t, 0, nullptr);
    if (h == nullptr)
        return false;
    t->handle = h;
    t->started = true;
    return true;
}

void jm_thread_join(jm_thread *t)
{
    if (!t->started)
        return;
    WaitForSingleObject((HANDLE)t->handle, INFINITE);
    CloseHandle((HANDLE)t->handle);
    t->handle = nullptr;
    t->started = false;
}

int64_t jm_cpu_count(void)
{
    const DWORD n = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    return n > 0 ? (int64_t)n : 1;
}

typedef SRWLOCK pool_mutex;
typedef CONDITION_VARIABLE pool_cond;

static bool pool_sync_init(pool_mutex *m, pool_cond *a, pool_cond *b)
{
    InitializeSRWLock(m);
    InitializeConditionVariable(a);
    InitializeConditionVariable(b);
    return true;
}

static void pool_sync_free(pool_mutex *m, pool_cond *a, pool_cond *b)
{
    (void)m;
    (void)a;
    (void)b;
}

static void pool_lock(pool_mutex *m) { AcquireSRWLockExclusive(m); }
static void pool_unlock(pool_mutex *m) { ReleaseSRWLockExclusive(m); }
static void pool_wait(pool_cond *c, pool_mutex *m)
{
    SleepConditionVariableSRW(c, m, INFINITE, 0);
}
static void pool_wake_all(pool_cond *c) { WakeAllConditionVariable(c); }

#else

#include <locale.h>
#include <pthread.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

bool jm_locale_c_enter(jm_locale *l)
{
    l->saved = nullptr;
    l->active = false;
    locale_t cloc = newlocale(LC_ALL_MASK, "C", (locale_t)0);
    if (cloc == (locale_t)0) {
        l->cloc = nullptr;
        l->prev = nullptr;
        return false;
    }
    locale_t prev = uselocale(cloc);
    if (prev == (locale_t)0) {
        freelocale(cloc);
        l->cloc = nullptr;
        l->prev = nullptr;
        return false;
    }
    l->cloc = (void *)cloc;
    l->prev = (void *)prev;
    l->active = true;
    return true;
}

void jm_locale_leave(jm_locale *l)
{
    if (!l->active)
        return;
    uselocale((locale_t)l->prev);
    freelocale((locale_t)l->cloc);
    l->cloc = nullptr;
    l->prev = nullptr;
    l->active = false;
}

bool jm_memstream_open(jm_memstream *ms)
{
    ms->buf = nullptr;
    ms->len = 0;
    ms->f = open_memstream(&ms->buf, &ms->len);
    return ms->f != nullptr;
}

bool jm_memstream_close(jm_memstream *ms)
{
    FILE *f = ms->f;
    ms->f = nullptr;
    if (f == nullptr)
        return false;
    return fclose(f) == 0;
}

int jm_strcasecmp(const char *a, const char *b)
{
    return strcasecmp(a, b);
}

double jm_monotonic_seconds(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return 0.0;
    return (double)ts.tv_sec + 1e-9 * (double)ts.tv_nsec;
}

static void *thread_body(void *p)
{
    jm_thread *t = p;
    t->fn(t->arg);
    return nullptr;
}

bool jm_thread_start(jm_thread *t, void (*fn)(void *), void *arg)
{
    t->handle = nullptr;
    t->fn = fn;
    t->arg = arg;
    t->started = false;
    pthread_t *h = malloc(sizeof *h);
    if (h == nullptr)
        return false;
    if (pthread_create(h, nullptr, thread_body, t) != 0) {
        free(h);
        return false;
    }
    t->handle = h;
    t->started = true;
    return true;
}

void jm_thread_join(jm_thread *t)
{
    if (!t->started)
        return;
    pthread_join(*(pthread_t *)t->handle, nullptr);
    free(t->handle);
    t->handle = nullptr;
    t->started = false;
}

int64_t jm_cpu_count(void)
{
    const long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (int64_t)n : 1;
}

typedef pthread_mutex_t pool_mutex;
typedef pthread_cond_t pool_cond;

static bool pool_sync_init(pool_mutex *m, pool_cond *a, pool_cond *b)
{
    if (pthread_mutex_init(m, nullptr) != 0)
        return false;
    if (pthread_cond_init(a, nullptr) != 0) {
        pthread_mutex_destroy(m);
        return false;
    }
    if (pthread_cond_init(b, nullptr) != 0) {
        pthread_cond_destroy(a);
        pthread_mutex_destroy(m);
        return false;
    }
    return true;
}

static void pool_sync_free(pool_mutex *m, pool_cond *a, pool_cond *b)
{
    pthread_cond_destroy(b);
    pthread_cond_destroy(a);
    pthread_mutex_destroy(m);
}

static void pool_lock(pool_mutex *m) { pthread_mutex_lock(m); }
static void pool_unlock(pool_mutex *m) { pthread_mutex_unlock(m); }
static void pool_wait(pool_cond *c, pool_mutex *m) { pthread_cond_wait(c, m); }
static void pool_wake_all(pool_cond *c) { pthread_cond_broadcast(c); }

#endif

constexpr int64_t POOL_SPINS = 30000;

typedef struct {
    jm_pool *p;
    jm_thread th;
} pool_worker;

struct jm_pool {
    pool_mutex mu;
    pool_cond go, done;
    atomic_uint_fast64_t post;
    atomic_int_fast64_t running;
    int64_t lanes, next, workers, spins;
    bool quit;
    void (*fn)(void *, int64_t);
    void *arg;
    jm_job *first, *last;
    pool_worker *w;
};

enum { JOB_WAITING, JOB_RUNNING, JOB_DONE };

static inline void pool_pause(void)
{
#if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    __asm__ volatile("yield");
#endif
}

static bool pool_lane(jm_pool *p, bool caller)
{
    if (p->next >= p->lanes)
        return false;
    const int64_t id = p->next++;
    void (*fn)(void *, int64_t) = p->fn;
    void *arg = p->arg;
    if (!caller)
        atomic_fetch_add_explicit(&p->running, 1, memory_order_relaxed);
    pool_unlock(&p->mu);
    fn(arg, id);
    pool_lock(&p->mu);
    if (!caller && atomic_fetch_sub_explicit(&p->running, 1,
                                             memory_order_release) == 1)
        pool_wake_all(&p->done);
    return true;
}

static bool pool_job(jm_pool *p)
{
    jm_job *job = p->first;
    if (job == nullptr)
        return false;
    p->first = job->next;
    if (p->first == nullptr)
        p->last = nullptr;
    atomic_store_explicit(&job->state, JOB_RUNNING, memory_order_relaxed);
    pool_unlock(&p->mu);
    job->fn(job->arg);
    pool_lock(&p->mu);
    atomic_store_explicit(&job->state, JOB_DONE, memory_order_release);
    pool_wake_all(&p->done);
    return true;
}

static void pool_body(void *arg)
{
    pool_worker *w = arg;
    jm_pool *p = w->p;
    pool_lock(&p->mu);
    while (!p->quit) {
        if (pool_lane(p, false) || pool_job(p))
            continue;
        const uint64_t seen = atomic_load_explicit(&p->post,
                                                   memory_order_relaxed);
        pool_unlock(&p->mu);
        for (int64_t k = 0;
             k < p->spins && atomic_load_explicit(&p->post,
                                                  memory_order_relaxed) == seen;
             k++)
            pool_pause();
        pool_lock(&p->mu);
        while (!p->quit && atomic_load_explicit(&p->post,
                                                memory_order_relaxed) == seen)
            pool_wait(&p->go, &p->mu);
    }
    pool_unlock(&p->mu);
}

static void pool_post(jm_pool *p)
{
    atomic_fetch_add_explicit(&p->post, 1, memory_order_relaxed);
    pool_wake_all(&p->go);
}

jm_pool *jm_pool_new(int64_t workers)
{
    jm_pool *p = calloc(1, sizeof *p);
    if (p == nullptr)
        return nullptr;
    if (!pool_sync_init(&p->mu, &p->go, &p->done)) {
        free(p);
        return nullptr;
    }
    atomic_init(&p->post, 0);
    atomic_init(&p->running, 0);
    p->spins = workers < jm_cpu_count() ? POOL_SPINS : 0;
    if (workers > 0) {
        p->w = calloc((size_t)workers, sizeof *p->w);
        if (p->w == nullptr)
            workers = 0;
    }
    for (int64_t k = 0; k < workers; k++) {
        p->w[k].p = p;
        if (!jm_thread_start(&p->w[k].th, pool_body, &p->w[k]))
            break;
        p->workers = k + 1;
    }
    return p;
}

int64_t jm_pool_workers(const jm_pool *p)
{
    return p != nullptr ? p->workers : 0;
}

void jm_pool_run(jm_pool *p, int64_t lanes, void (*fn)(void *, int64_t),
                 void *arg)
{
    if (p == nullptr || lanes < 2 || p->workers < 1) {
        for (int64_t l = 0; l < (lanes > 1 ? lanes : 1); l++)
            fn(arg, l);
        return;
    }
    pool_lock(&p->mu);
    p->fn = fn;
    p->arg = arg;
    p->lanes = lanes;
    p->next = 0;
    pool_post(p);
    while (pool_lane(p, true)) {
    }
    pool_unlock(&p->mu);
    for (int64_t k = 0;
         k < p->spins &&
         atomic_load_explicit(&p->running, memory_order_acquire) > 0; k++)
        pool_pause();
    pool_lock(&p->mu);
    while (atomic_load_explicit(&p->running, memory_order_acquire) > 0)
        pool_wait(&p->done, &p->mu);
    pool_unlock(&p->mu);
}

void jm_pool_push(jm_pool *p, jm_job *job)
{
    job->next = nullptr;
    atomic_store_explicit(&job->state, JOB_WAITING, memory_order_relaxed);
    if (p == nullptr)
        return;
    pool_lock(&p->mu);
    if (p->last != nullptr)
        p->last->next = job;
    else
        p->first = job;
    p->last = job;
    pool_post(p);
    pool_unlock(&p->mu);
}

bool jm_pool_drop(jm_pool *p, jm_job *job)
{
    if (p == nullptr)
        return true;
    pool_lock(&p->mu);
    jm_job *before = nullptr, *at = p->first;
    while (at != nullptr && at != job) {
        before = at;
        at = at->next;
    }
    if (at != nullptr) {
        if (before != nullptr)
            before->next = job->next;
        else
            p->first = job->next;
        if (p->last == job)
            p->last = before;
    }
    pool_unlock(&p->mu);
    return at != nullptr;
}

void jm_pool_finish(jm_pool *p, jm_job *job)
{
    if (jm_pool_drop(p, job)) {
        job->fn(job->arg);
        return;
    }
    for (int64_t k = 0;
         k < p->spins && atomic_load_explicit(&job->state,
                                              memory_order_acquire) != JOB_DONE;
         k++)
        pool_pause();
    pool_lock(&p->mu);
    while (atomic_load_explicit(&job->state, memory_order_acquire) != JOB_DONE)
        pool_wait(&p->done, &p->mu);
    pool_unlock(&p->mu);
}

void jm_pool_free(jm_pool *p)
{
    if (p == nullptr)
        return;
    pool_lock(&p->mu);
    p->quit = true;
    pool_post(p);
    pool_unlock(&p->mu);
    for (int64_t k = 0; k < p->workers; k++)
        jm_thread_join(&p->w[k].th);
    pool_sync_free(&p->mu, &p->go, &p->done);
    free(p->w);
    free(p);
}

int64_t jm_getline(char **line, size_t *cap, FILE *f)
{
    if (line == nullptr || cap == nullptr || f == nullptr)
        return -1;
    if (*line == nullptr || *cap == 0) {
        char *fresh = realloc(*line, 128);
        if (fresh == nullptr)
            return -1;
        *line = fresh;
        *cap = 128;
    }
    size_t n = 0;
    for (;;) {
        int ch = fgetc(f);
        if (ch == EOF) {
            if (n == 0)
                return -1;
            break;
        }
        if (n + 2 > *cap) {
            size_t want = *cap * 2;
            char *fresh = realloc(*line, want);
            if (fresh == nullptr)
                return -1;
            *line = fresh;
            *cap = want;
        }
        (*line)[n++] = (char)ch;
        if (ch == '\n')
            break;
    }
    (*line)[n] = '\0';
    return (int64_t)n;
}

int64_t jm_memline(const char *src, int64_t len, int64_t *at, char **line,
                   size_t *cap)
{
    if (src == nullptr || at == nullptr || line == nullptr || cap == nullptr ||
        *at < 0 || *at >= len)
        return -1;
    int64_t end = *at;
    while (end < len && src[end] != '\n')
        end++;
    if (end < len)
        end++;
    const size_t n = (size_t)(end - *at);
    if (*line == nullptr || *cap < n + 1) {
        size_t want = *cap > 0 ? *cap : 128;
        while (want < n + 1)
            want *= 2;
        char *fresh = realloc(*line, want);
        if (fresh == nullptr)
            return -1;
        *line = fresh;
        *cap = want;
    }
    memcpy(*line, src + *at, n);
    (*line)[n] = '\0';
    *at = end;
    return (int64_t)n;
}
