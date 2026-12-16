#include "jaos.h"
#include "jaos_internal.h"
#include <stdio.h>
#include <stdlib.h>
static void lg(void *u, jaos_log_level l, const char *t) { (void)u; (void)l; if (getenv("V")) fprintf(stderr, "  %.200s\n", t); }
int main(int c, char **v)
{
    for (int k = 2; k < c; k++) {
        jaos_model *m = nullptr; if (jaos_model_new(&m) != JAOS_OK || jaos_read_mps(m, v[k]) != JAOS_OK) return 1;
        (void)!jaos_set_option(m, "algorithm", "pdlp"); m->cfg.barrier_no_crossover = v[1][0] == '1';
        (void)!jaos_set_log_level(m, JAOS_LOG_SUMMARY); (void)!jaos_set_log_callback(m, lg, nullptr); (void)!jaos_set_work_limit(m, 20000000000);
        jaos_status st = jaos_solve(m); double o = 0; (void)!jaos_objective(m, &o);
        double *x = malloc(8 * (size_t)m->num_col + 8), *y = malloc(8 * (size_t)m->num_row + 8); jaos_check_report r = {0};
        if (jaos_solution(m, x, nullptr, y, nullptr) == JAOS_OK) (void)!jaos_check_solution(m, x, y, 1e-6, &r);
        const char *b = strrchr(v[k], '/');
        printf("%-14s st %d status %d iters %lld + %lld work %.3g obj %.9g colv %.1e rowv %.1e dual %.1e gap %.1e pf %d df %d\n", b ? b + 1 : v[k], (int)st, (int)jaos_status_of(m), (long long)m->solve_barrier_iters, (long long)jaos_iterations(m), (double)jaos_work_units(m), o, r.max_col_violation, r.max_row_violation, r.max_dual_violation, r.objective_gap, r.primal_feasible, r.dual_feasible);
        jaos_model_free(m); free(x); free(y);
    }
}
