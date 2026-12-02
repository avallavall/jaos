import io, sys
p = sys.argv[1] + '/src/mip.c'
s = io.open(p, encoding='utf-8').read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a
    s = s.replace(a, b)
CHECK = """        if (nv < st_best) {
            if (ops - st_last > st_gap)
                st_gap = ops - st_last;
            st_best = nv;
            st_last = ops;
        }
        for (int q = 0; q < 8; q++)
            if (st_stop[q] < 0 && ops - st_last > st_k[q] * st_size)
                st_stop[q] = ops;
"""
rep("""    int64_t stamp = 0;
    while (nv > 0 && ops < budget_ops && !budget_gone(m, *work + ops)) {
        stamp++;
""", """    int64_t stamp = 0;
    const int64_t st_size = m->num_nz + nc + nr;
    const int64_t st_k[8] = {25, 50, 100, 200, 400, 800, 1600, 3200};
    int64_t st_stop[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
    const int64_t st_nv0 = nv;
    int64_t st_best = nv, st_last = ops, st_gap = 0;
    while (nv > 0 && ops < budget_ops && !budget_gone(m, *work + ops)) {
        stamp++;
""" + CHECK)
rep("""        ops += m->a_start[bj + 1] - m->a_start[bj];
    }
    *work += ops;
""", """        ops += m->a_start[bj + 1] - m->a_start[bj];
    }
    {
""" + CHECK + """    }
    jm_log((jaos_model *)m, JAOS_LOG_SUMMARY,
           "fj: start %s left %lld ops %lld size %lld budget %lld limit %lld",
           xs != nullptr ? "lp" : "zero", (long long)nv, (long long)ops,
           (long long)st_size, (long long)budget_ops, (long long)limit);
    jm_log((jaos_model *)m, JAOS_LOG_SUMMARY,
           "fjstall: first %lld best %lld last %lld gap %lld stops %lld %lld "
           "%lld %lld %lld %lld %lld %lld", (long long)st_nv0,
           (long long)st_best, (long long)st_last, (long long)st_gap,
           (long long)st_stop[0], (long long)st_stop[1],
           (long long)st_stop[2], (long long)st_stop[3],
           (long long)st_stop[4], (long long)st_stop[5],
           (long long)st_stop[6], (long long)st_stop[7]);
    *work += ops;
""")
rep("""        rc = fix_and_solve(m, hv, x, out, work, solves_done);
        jaos_model_free(hv);
    }
out:
    free(x); free(lo); free(hi); free(r); free(w); free(vio); free(pos);
""", """        rc = fix_and_solve(m, hv, x, out, work, solves_done);
        jaos_model_free(hv);
        jm_log((jaos_model *)m, JAOS_LOG_SUMMARY, "fj: fixed and solved %d",
               rc);
    }
out:
    free(x); free(lo); free(hi); free(r); free(w); free(vio); free(pos);
""")
a = s.index(': "feasibility jump");')
b = s.index("\n        }\n", a) + len("\n        }\n")
s = s[:b] + """        if (nodes == 1 && getenv("JAOS_FJ_ONLY") != nullptr) {
            outcome = JAOS_SOLVE_INTERRUPTED;
            break;
        }
""" + s[b:]
io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
