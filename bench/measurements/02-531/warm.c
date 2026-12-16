/* usage: wrm MODEL BASIS [flags]: solve MODEL from the statuses in BASIS; flags as four 0/1 digits override the file's */
#include "jaos.h"
#include "jaos_internal.h"
#include <stdio.h>
#include <stdlib.h>
static void lg(void *u, jaos_log_level l, const char *t) { (void)u; (void)l; fprintf(stderr, "  %.220s\n", t); }
int main(int c, char **v)
{
    jaos_model *m = nullptr; int f[4], t;
    if (jaos_model_new(&m) != JAOS_OK || jaos_read_mps(m, v[1]) != JAOS_OK) return 1;
    FILE *b = fopen(v[2], "r"); if (fscanf(b, "%d %d %d %d", f, f + 1, f + 2, f + 3) != 4) return 2;
    if (c > 3) for (int k = 0; k < 4; k++) f[k] = v[3][k] - '0';
    jaos_basis_status *cs = malloc(sizeof *cs * (size_t)m->num_col), *rs = malloc(sizeof *rs * (size_t)m->num_row); bool ok = true;
    for (int64_t j = 0; j < m->num_col; j++) { ok = ok && fscanf(b, "%d", &t) == 1; cs[j] = (jaos_basis_status)t; }
    for (int64_t i = 0; i < m->num_row; i++) { ok = ok && fscanf(b, "%d", &t) == 1; rs[i] = (jaos_basis_status)t; }
    fclose(b);
    printf("%s basis, flags cut_resolve %d perturb %d devex %d node %d\n", ok ? "with" : "no", f[0], f[1], f[2], f[3]);
    if (ok && jaos_set_basis(m, cs, rs) != JAOS_OK) printf("basis refused: %s\n", jaos_model_error(m));
    m->cfg.cut_resolve = f[0]; m->cfg.perturb_degenerate = f[1]; m->cfg.node_devex = f[2]; m->cfg.node_solve = f[3];
    if (c > 4) { (void)!jaos_set_log_level(m, JAOS_LOG_DETAIL); (void)!jaos_set_log_callback(m, lg, nullptr); }
    (void)!jaos_set_work_limit(m, 4000000000);
    jaos_status st = jaos_solve(m); double o = 0; (void)!jaos_objective(m, &o);
    double *x = malloc(8 * (size_t)m->num_col), *y = malloc(8 * (size_t)m->num_row); jaos_check_report r = {0};
    if (jaos_solution(m, x, nullptr, y, nullptr) == JAOS_OK) (void)!jaos_check_solution(m, x, y, 1e-7, &r);
    printf("st %d status %d iters %lld work %.3g obj %.9g  colv %g rowv %g dual %g pf %d df %d %s\n", (int)st, (int)jaos_status_of(m), (long long)jaos_iterations(m), (double)jaos_work_units(m), o, r.max_col_violation, r.max_row_violation, r.max_dual_violation, r.primal_feasible, r.dual_feasible, jaos_model_error(m));
    return 0;
}
