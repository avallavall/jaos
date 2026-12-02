import io, sys
p = sys.argv[1] + '/src/mip.c'
s = io.open(p, encoding='utf-8').read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a
    s = s.replace(a, b)
rep("""        ops += m->a_start[bj + 1] - m->a_start[bj];
    }
    *work += ops;
""", """        ops += m->a_start[bj + 1] - m->a_start[bj];
    }
    jm_log((jaos_model *)m, JAOS_LOG_SUMMARY,
           "fj: start %s left %lld ops %lld size %lld budget %lld limit %lld",
           xs != nullptr ? "lp" : "zero", (long long)nv, (long long)ops,
           (long long)(m->num_nz + nc + nr), (long long)budget_ops,
           (long long)limit);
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
rep("""    if (have) {
        memcpy(out, w.best, (size_t)nc * sizeof *out);
        rc = 1;
    }
out:
    *work += ops;
    sw_free(&w);
""", """    jm_log((jaos_model *)m, JAOS_LOG_SUMMARY,
           "swap: ops %lld size %lld budget %lld have %d", (long long)ops,
           (long long)(m->num_nz + nc + nr), (long long)budget_ops, (int)have);
    if (have) {
        memcpy(out, w.best, (size_t)nc * sizeof *out);
        rc = 1;
    }
out:
    *work += ops;
    sw_free(&w);
""")
io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
