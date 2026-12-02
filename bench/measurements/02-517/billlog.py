# billlog.py TREE — logs, per root jump, the operations it charges, those it does not (row entries scanned in the sampled rows, sorts of breakpoints) and its CPU seconds, with the CPU seconds and the work before it; JAOS_FJ_ONLY ends the solve after the jumps
import io, sys
p = sys.argv[1] + '/src/mip.c'
s = io.open(p, encoding='utf-8').read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a
    s = s.replace(a, b)
rep("""static double fj_jump(const jaos_model *m, const double *x, const double *r,
""", """#include <time.h>
static int64_t bl_sort, bl_scan, bl_steps, bl_jumps;
static double bl_cpu(void)
{
    struct timespec t;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}
static double fj_jump(const jaos_model *m, const double *x, const double *r,
""")
rep("""    *ops += 2 * nb + 1;
    qsort(bp, (size_t)nb, sizeof *bp, fjbreak_cmp);
""", """    *ops += 2 * nb + 1;
    bl_jumps++;
    for (int64_t q = nb; q > 1; q >>= 1)
        bl_sort += nb;
    qsort(bp, (size_t)nb, sizeof *bp, fjbreak_cmp);
""")
rep("""    int64_t stamp = 0;
    while (nv > 0 && ops < budget_ops && !budget_gone(m, *work + ops)) {
        stamp++;
""", """    int64_t stamp = 0;
    bl_sort = bl_scan = bl_steps = bl_jumps = 0;
    const double bl_t0 = bl_cpu();
    while (nv > 0 && ops < budget_ops && !budget_gone(m, *work + ops)) {
        stamp++;
        bl_steps++;
""")
rep("""            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
                const int64_t j = m->ar_index[p];
                if (seen[j] == stamp || lo[j] == hi[j])
                    continue;
                seen[j] = stamp;
                double sc = 0.0;
                const double v = fj_jump(m, x, r, w, lo, hi, j, bp, &sc, &ops);
""", """            bl_scan += m->ar_start[i + 1] - m->ar_start[i];
            for (int64_t p = m->ar_start[i]; p < m->ar_start[i + 1]; p++) {
                const int64_t j = m->ar_index[p];
                if (seen[j] == stamp || lo[j] == hi[j])
                    continue;
                seen[j] = stamp;
                double sc = 0.0;
                const double v = fj_jump(m, x, r, w, lo, hi, j, bp, &sc, &ops);
""")
rep("""        ops += m->a_start[bj + 1] - m->a_start[bj];
    }
    *work += ops;
""", """        ops += m->a_start[bj + 1] - m->a_start[bj];
    }
    jm_log((jaos_model *)m, JAOS_LOG_SUMMARY,
           "fjbill: start %s left %lld ops %lld scan %lld sort %lld steps "
           "%lld jumps %lld size %lld secs %.3f before_work %lld before_secs "
           "%.3f", xs != nullptr ? "lp" : "zero", (long long)nv,
           (long long)ops, (long long)bl_scan, (long long)bl_sort,
           (long long)bl_steps, (long long)bl_jumps,
           (long long)(m->num_nz + nc + nr), bl_cpu() - bl_t0,
           (long long)*work, bl_t0);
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
