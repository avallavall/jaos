/* natbench.c — nanoseconds of one product, one 2n by n division, one exact division and one greatest common divisor of n-limb numbers (32 bits a limb), best of five. Build it against libjaos.a with -Isrc -Iinclude */
#include "jaos_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static uint64_t seed = 88172645463325252u;

static void fill(jm_nat *a, int64_t limbs)
{
    uint64_t *const w = malloc((size_t)(limbs / 2) * sizeof *w);
    for (int64_t i = 0; i < limbs / 2; i++) {
        seed ^= seed << 13;
        seed ^= seed >> 7;
        seed ^= seed << 17;
        w[i] = seed | 1;
    }
    w[limbs / 2 - 1] |= (uint64_t)1 << 63;
    if (!jm_nat_from_limbs64(a, w, limbs / 2))
        exit(1);
    free(w);
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

int main(void)
{
    (void)jm_exact_limbs_set(INT32_MAX);
    printf("%8s %10s %10s %10s %10s\n", "limbs", "product", "division", "exact", "gcd");
    for (int64_t n = 8; n <= 16384; n += n < 128 ? 8 : n) {
        jm_nat a = {0}, b = {0}, p = {0}, q = {0}, r = {0};
        fill(&a, n);
        fill(&b, n);
        double best[4] = {1e300, 1e300, 1e300, 1e300};
        const int64_t times = 1 + 40000000 / (n * n * 20 + 4000);
        for (int k = 0; k < 5; k++) {
            bool ok = true;
            double t[5];
            t[0] = now();
            for (int64_t i = 0; i < times; i++) ok &= jm_nat_mul(&p, &a, &b);
            t[1] = now();
            for (int64_t i = 0; i < times; i++) ok &= jm_nat_divmod(&q, &r, &p, &a);
            t[2] = now();
            for (int64_t i = 0; i < times; i++) ok &= jm_nat_divexact(&q, &p, &a);
            t[3] = now();
            const int64_t few = 1 + times / 8;
            for (int64_t i = 0; i < few; i++) ok &= jm_nat_gcd(&r, &a, &b);
            t[4] = now();
            if (!ok) return 2;
            for (int o = 0; o < 4; o++) {
                const double each = (t[o + 1] - t[o]) / (double)(o < 3 ? times : few);
                if (each < best[o]) best[o] = each;
            }
        }
        printf("%8lld %10.0f %10.0f %10.0f %10.0f\n", (long long)n, best[0], best[1], best[2], best[3]);
        jm_nat_free(&a); jm_nat_free(&b); jm_nat_free(&p); jm_nat_free(&q); jm_nat_free(&r);
    }
    return 0;
}
