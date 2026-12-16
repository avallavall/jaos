/* walkfuzz.c — fj_walk against fj_walk_sorted on random columns: infinite bounds, ties, signed zeros, whole and fractional coefficients, weights that grow, activities that overflow; a value equal to the column's own counts as it, as fj_jump takes it; prints how many walks differ */
#include "../../../src/mip.c"
#include <stdio.h>
static uint64_t g = 88172645463325252u;
static uint64_t rnd(uint64_t n) { g ^= g << 13; g ^= g >> 7; g ^= g << 17; return (g >> 11) % n; }
static double pick(int kind)
{
    static const double frac[8] = {0.1, 0.3, 1.7, 0.25, 2.5, 1.0 / 3.0, 1e-3, 12345.678};
    const double s = rnd(2) ? 1.0 : -1.0;
    return kind == 0 ? s * (double)(1 + rnd(3)) : kind == 1 ? s * frac[rnd(8)] : s * (rnd(2) ? frac[rnd(8)] : (double)rnd(5));
}
int main(void)
{
    enum { M = 40 };
    int64_t start[2] = {0, 0}, index[M];
    double value[M];
    fjrow row[M];
    fjbreak bp[4 * M + 4];
    long long n = 0, diff = 0;
    for (long long it = 0; it < 20000000; it++) {
        const int len = (int)rnd(M), kind = (int)rnd(3);
        start[1] = len;
        bool whole = true;
        for (int k = 0; k < len; k++) {
            index[k] = k;
            value[k] = pick(kind);
            whole = whole && floor(value[k]) == value[k];
            const double b = rnd(3) ? (double)rnd(6) - 2.0 : pick(1);
            const int shape = (int)rnd(4);
            row[k] = (fjrow){ .lo = shape == 0 ? -INFINITY : b, .hi = shape == 1 ? INFINITY : shape == 2 ? b : b + (double)rnd(4),
                              .r = rnd(400) == 0 ? (rnd(2) ? INFINITY : 1e308) : rnd(3) ? (double)rnd(9) - 4.0 : pick(1) * 3.0,
                              .w = 1.0 + (double)rnd(rnd(5) ? 4 : 1000000) };
        }
        jaos_model m = {0};
        m.a_start = start; m.a_index = index; m.a_value = value; m.num_col = 1; m.num_row = M;
        const double lo = rnd(6) == 0 ? -INFINITY : rnd(3) ? 0.0 : -(double)rnd(4);
        const double hi = rnd(5) == 0 ? INFINITY : (isfinite(lo) ? lo : 0.0) + (double)(1 + rnd(5));
        const double x = isfinite(lo) && rnd(2) ? lo : isfinite(hi) && rnd(2) ? hi : rnd(8) == 0 ? -0.0 : 0.5;
        int64_t ops = 0;
        double a = fj_walk(&m, &x, row, &lo, &hi, 0, whole, bp, &ops);
        double b = fj_walk_sorted(&m, &x, row, &lo, 0, bp);
        a = a < lo ? lo : a; a = a > hi ? hi : a;
        b = b < lo ? lo : b; b = b > hi ? hi : b;
        a = a == x ? x : a;
        b = b == x ? x : b;
        n++;
        if (memcmp(&a, &b, sizeof a) != 0 && !(isnan(a) && isnan(b))) {
            if (diff++ < 5)
                printf("differs: %a against %a, len %d kind %d lo %g hi %g x %g\n", a, b, len, kind, lo, hi, x);
        }
    }
    printf("walks %lld different %lld\n", n, diff);
    return diff != 0;
}
