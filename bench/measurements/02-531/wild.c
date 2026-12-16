/* usage: badfz SEED COUNT: random badly scaled LPs; prints those whose published optimum leaves a column bound or a scaled row by a lot */
#include "jaos.h"
#include "jaos_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static uint64_t g; static uint64_t nx(void) { g ^= g << 13; g ^= g >> 7; g ^= g << 17; return g; }
static int64_t dr(int64_t a, int64_t b) { return a + (int64_t)(nx() % (uint64_t)(b - a + 1)); }
int main(int c, char **v)
{
    (void)c; long hits = 0, opt = 0;
    for (long s = atol(v[1]); s < atol(v[1]) + atol(v[2]); s++) {
        g = (uint64_t)s * 0x9e3779b97f4a7c15ull + 1; enum { N = 40, M = 30 };
        const int64_t nc = dr(6, N), nr = dr(4, M); static double co[N], lo[N], hi[N], rl[M], ru[M], av[N * M]; static int64_t as[N + 1], ai[N * M]; double act[M] = {0}, sc[M]; int64_t nz = 0;
        const int wild = (int)dr(4, 14);
        for (int64_t i = 0; i < nr; i++) sc[i] = pow(10.0, (double)dr(-2, wild));
        for (int64_t j = 0; j < nc; j++) {
            as[j] = nz; co[j] = (double)dr(-20, 60) * (dr(0, 2) ? 1 : 100); lo[j] = 0; hi[j] = dr(0, 2) ? INFINITY : (double)dr(1, 50); const double x = isfinite(hi[j]) ? (double)dr(0, (int64_t)hi[j]) : (double)dr(0, 30);
            for (int64_t i = 0; i < nr; i++) if (dr(0, 3) == 0) { const double a = sc[i] * ((double)dr(-999, 999) / 100.0) * pow(10.0, (double)dr(-5, 0)); if (a != 0.0) { ai[nz] = i; av[nz++] = a; act[i] += a * x; } }
        }
        as[nc] = nz;
        for (int64_t i = 0; i < nr; i++) { const int k = (int)dr(0, 2); rl[i] = k == 1 ? -INFINITY : act[i]; ru[i] = k == 2 ? INFINITY : act[i]; }
        jaos_model *m = nullptr; if (jaos_model_new(&m) != JAOS_OK || jaos_load_lp(m, nc, nr, JAOS_MINIMIZE, 0, co, lo, hi, rl, ru, nz, as, ai, av) != JAOS_OK) { jaos_model_free(m); continue; }
        (void)!jaos_set_work_limit(m, 200000000);
        (void)!jaos_solve(m);
        if (jaos_status_of(m) == JAOS_SOLVE_OPTIMAL) {
            opt++; double x[N], y[M]; jaos_check_report r; if (jaos_solution(m, x, nullptr, y, nullptr) == JAOS_OK && jaos_check_solution(m, x, y, 1e-6, &r) == JAOS_OK && (r.max_col_violation > 1e-2 || r.max_row_violation_relative > 1e-4)) { hits++; if (hits < 12) printf("seed %ld %lldx%lld wild %d colv %g rowrel %g it %lld\n", s, (long long)nr, (long long)nc, wild, r.max_col_violation, r.max_row_violation_relative, (long long)jaos_iterations(m)); }
        }
        jaos_model_free(m);
    }
    printf("optimal %ld hits %ld\n", opt, hits);
}
