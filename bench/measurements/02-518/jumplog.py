# jumplog.py TREE — logs each root jump's counts and CPU seconds, and how many of its evaluations repeat one whose rows have not changed since; JAOS_FJ_ONLY ends the solve after the jumps
import io, sys
p = sys.argv[1] + '/src/mip.c'
s = io.open(p, encoding='utf-8').read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a
    s = s.replace(a, b)
count = len(sys.argv) > 2
rep("static int fj_for_point(const jaos_model *m,", """#include <time.h>
static double jl_cpu(void)
{
    struct timespec t;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}
static int fj_for_point(const jaos_model *m,""")
rep("""    int64_t stamp = 0;
    while (nv > 0 && ops < budget_ops && !budget_gone(m, *work + ops)) {
        stamp++;
""", """    int64_t stamp = 0;
    int64_t jl_eval = 0, jl_hit = 0, jl_look = 0, jl_bump = 0;
    int64_t *jl_r = calloc((size_t)nr + 1, sizeof *jl_r);
    int64_t *jl_c = calloc((size_t)nc + 1, sizeof *jl_c);
    const double jl_t0 = jl_cpu();
    while (nv > 0 && ops < budget_ops && !budget_gone(m, *work + ops)) {
        stamp++;
""")
if count:
    rep("""                seen[j] = stamp;
                double sc = 0.0;
""", """                seen[j] = stamp;
                jl_eval++;
                if (jl_c[j] > 0) {
                    int64_t k = m->a_start[j];
                    while (k < m->a_start[j + 1] && jl_r[m->a_index[k]] < jl_c[j])
                        k++;
                    jl_look += k - m->a_start[j];
                    jl_hit += k == m->a_start[j + 1];
                }
                jl_c[j] = stamp;
                double sc = 0.0;
""")
    rep("""                w[vio[t]] += 1.0;
            ops += nv;
""", """                w[vio[t]] += 1.0, jl_r[vio[t]] = stamp;
            jl_bump++;
            ops += nv;
""")
    rep("""            r[i] += m->a_value[k] * d;
            if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
                continue;
            const double sc = tol""", """            r[i] += m->a_value[k] * d;
            jl_r[i] = stamp;
            if (m->row_ind_col != nullptr && m->row_ind_col[i] >= 0)
                continue;
            const double sc = tol""")
rep("""        ops += m->a_start[bj + 1] - m->a_start[bj];
    }
    *work += ops;
""", """        ops += m->a_start[bj + 1] - m->a_start[bj];
    }
    jm_log((jaos_model *)m, JAOS_LOG_SUMMARY,
           "jump: start %s left %lld ops %lld steps %lld secs %.3f evals %lld "
           "repeats %lld look %lld bumps %lld", xs != nullptr ? "lp" : "zero",
           (long long)nv, (long long)ops, (long long)stamp, jl_cpu() - jl_t0,
           (long long)jl_eval, (long long)jl_hit, (long long)jl_look,
           (long long)jl_bump);
    free(jl_r);
    free(jl_c);
    *work += ops;
""")
a = s.index(': "feasibility jump");')
b = s.index("\n        }\n", a) + len("\n        }\n")
s = s[:b] + """        if (nodes == 1 && getenv("JAOS_FJ_ONLY") != nullptr) {
            outcome = JAOS_SOLVE_INTERRUPTED;
            break;
        }
""" + s[b:]
io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
