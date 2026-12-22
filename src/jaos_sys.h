/* SPDX-License-Identifier: Apache-2.0 */
#ifndef JAOS_SYS_H
#define JAOS_SYS_H

#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#if __has_include(<stdckdint.h>)
#include <stdckdint.h>
#else
#define ckd_add(r, a, b) __builtin_add_overflow((a), (b), (r))
#define ckd_sub(r, a, b) __builtin_sub_overflow((a), (b), (r))
#define ckd_mul(r, a, b) __builtin_mul_overflow((a), (b), (r))
#endif

typedef struct {
    void *cloc;
    void *prev;
    char *saved;
    bool active;
} jm_locale;

bool jm_locale_c_enter(jm_locale *l);
void jm_locale_leave(jm_locale *l);

int64_t jm_getline(char **line, size_t *cap, FILE *f);

int64_t jm_memline(const char *src, int64_t len, int64_t *at, char **line,
                   size_t *cap);

typedef struct {
    FILE *f;
    char *buf;
    size_t len;
} jm_memstream;

bool jm_memstream_open(jm_memstream *ms);
bool jm_memstream_close(jm_memstream *ms);

int jm_strcasecmp(const char *a, const char *b);

double jm_monotonic_seconds(void);

typedef struct {
    void *handle;
    void (*fn)(void *);
    void *arg;
    bool started;
} jm_thread;

bool jm_thread_start(jm_thread *t, void (*fn)(void *), void *arg);
void jm_thread_join(jm_thread *t);

typedef struct jm_pool jm_pool;

typedef struct jm_job {
    void (*fn)(void *);
    void *arg;
    struct jm_job *next;
    atomic_int state;
} jm_job;

jm_pool *jm_pool_new(int64_t workers);
void jm_pool_free(jm_pool *p);
int64_t jm_pool_workers(const jm_pool *p);
void jm_pool_run(jm_pool *p, int64_t lanes, void (*fn)(void *, int64_t),
                 void *arg);
void jm_pool_push(jm_pool *p, jm_job *job);
bool jm_pool_drop(jm_pool *p, jm_job *job);
void jm_pool_finish(jm_pool *p, jm_job *job);

int64_t jm_cpu_count(void);

#endif
