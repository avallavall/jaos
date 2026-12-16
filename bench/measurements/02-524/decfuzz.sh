# decfuzz.sh COUNT — jm_rational_from_double_decimal with its path for short decimals against the general one alone, on COUNT random doubles of five kinds; prints how many differ and the ns a call takes in each
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
W=$(mktemp -d ~/j522/dec-XXXXXX)
sed 's/    if (short_decimal(r, d))/    if (false \&\& short_decimal(r, d))/; s/\bjm_\([a-z0-9_]*\)/old_\1/g' $R/src/exact.c > $W/old.c
sed 's/\bjm_\([a-z0-9_]*\)/old_\1/g' $R/src/jaos_internal.h > $W/old_internal.h
sed -i 's/jaos_internal.h/old_internal.h/' $W/old.c
cat > $W/main.c <<'C'
#include "jaos.h"
#include "jaos_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
bool old_rational_from_double_decimal(jm_rational *r, double d);
void *old_realloc_array(void *p, int64_t n, size_t e) { return jm_realloc_array(p, n, e); }
void *old_alloc_array(int64_t n, size_t e) { return jm_alloc_array(n, e); }
jaos_status old_model_ensure_rowwise(jaos_model *m) { return jm_model_ensure_rowwise(m); }
static uint64_t s = 0x9e3779b97f4a7c15u;
static uint64_t nx(void) { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return s * 0x2545f4914f6cdd1du; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec; }
int main(int argc, char **argv)
{
    const int64_t n = argc > 1 ? atoll(argv[1]) : 100000;
    double *v = malloc((size_t)n * sizeof *v);
    for (int64_t i = 0; i < n; i++) {
        char b[64];
        const int k = (int)(nx() % 5), e = (int)(nx() % 40) - 20;
        const long long m = (long long)(nx() % 1000000007);
        if (k == 0) snprintf(b, sizeof b, "%llde%d", m % 10000, e);
        else if (k == 1) snprintf(b, sizeof b, "%lld.%06lld", m % 100000, (long long)(nx() % 1000000));
        else if (k == 2) snprintf(b, sizeof b, "%llu.%llu", (unsigned long long)(nx() % 10000000), (unsigned long long)(nx() % 1000000000));
        else snprintf(b, sizeof b, "%lld", m - 500000003);
        v[i] = strtod(b, nullptr);
        if (k == 3) { const uint64_t q = nx(); memcpy(&v[i], &q, 8); if (!isfinite(v[i])) v[i] = 0.5; }
        if (k == 4 && nx() % 2) v[i] = scalbn((double)(int64_t)(nx() % 16384) - 8192.0, -(int)(nx() % 30));
    }
    int64_t bad = 0;
    jm_rational a = {0}, b = {0};
    for (int64_t i = 0; i < n; i++) {
        const bool p = jm_rational_from_double_decimal(&a, v[i]), q = old_rational_from_double_decimal(&b, v[i]);
        if (p != q || (p && jm_rational_cmp(&a, &b) != 0) || (p && (a.num.sign != b.num.sign || jm_nat_cmp(&a.den, &b.den) != 0))) { if (bad++ < 5) printf("%.17g\n", v[i]); }
    }
    double t0 = now(); for (int64_t i = 0; i < n; i++) (void)!jm_rational_from_double_decimal(&a, v[i]);
    double t1 = now(); for (int64_t i = 0; i < n; i++) (void)!old_rational_from_double_decimal(&b, v[i]);
    double t2 = now();
    printf("%lld values, %lld differ, %.0f ns a call against %.0f\n", (long long)n, (long long)bad, 1e9 * (t1 - t0) / (double)n, 1e9 * (t2 - t1) / (double)n);
    return bad != 0;
}
C
(cd $R && make -s build/release/libjaos.a) || exit 1
gcc-14 -std=gnu23 -O2 -ffp-contract=off -DNDEBUG -I$R/include -I$R/src -I$W -o $W/f $W/main.c $W/old.c $R/build/release/libjaos.a -lm 2>&1 | grep -E 'error|undefined' | head
$W/f ${1:-100000}
