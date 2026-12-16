# symlog.py TREE — the root's first symmetry search runs under MIP_SYMMETRY_MORE's cap, logs its generators, orbits, work, a hash of both and its CPU seconds, and ends the solve
import io, sys
p = sys.argv[1] + '/src/mip.c'
s = io.open(p, encoding='utf-8').read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a
    s = s.replace(a, b)
rep("""        const int64_t cap = MIP_SYMMETRY_WORK * (m->num_nz + nc + nr + 1);
        const int64_t before = work;
""", """        const int64_t cap = MIP_SYMMETRY_MORE * (m->num_nz + nc + nr + 1);
        const int64_t before = work;
        struct timespec sy0, sy1;
        clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &sy0);
""")
rep("""        sym_short = work - before >= cap;
""", """        sym_short = work - before >= cap;
        clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &sy1);
        uint64_t h = 1469598103934665603u;
        for (int64_t k = 0; k < sym.ngen * nc; k++)
            h = (h ^ (uint64_t)sym.gen[k]) * 1099511628211u;
        for (int64_t k = 0; sym.orbit != nullptr && k < nc; k++)
            h = (h ^ (uint64_t)sym.orbit[k]) * 1099511628211u;
        jm_log(m, JAOS_LOG_SUMMARY, "sym: size %lld gens %lld orbits %lld "
               "work %lld hash %016llx secs %.3f",
               (long long)(m->num_nz + nc + nr + 1), (long long)sym.ngen,
               (long long)sym.norbit, (long long)(work - before),
               (unsigned long long)h, (double)(sy1.tv_sec - sy0.tv_sec) +
               1e-9 * (double)(sy1.tv_nsec - sy0.tv_nsec));
        outcome = JAOS_SOLVE_INTERRUPTED;
""")
rep("#include <string.h>\n", "#include <string.h>\n#include <time.h>\n")
io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
