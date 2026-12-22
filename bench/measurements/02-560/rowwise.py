# cw.py DIR : the plain refinement judged row by row, macros RCUT (halving) RNEAR RGOAL
import sys
D=sys.argv[1]
p=D+'/src/conic.c'; s=open(p,newline='').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(a[:90],s.count(a)); s=s.replace(a,b)
sub('''        double worst = 0.0, scale = 1.0;
        for (int64_t j = 0; j < n; j++) {
            res[j] = rhs_x[j] - c->t1[j] - c->t2[j];
''','''        double worst = 0.0, scale = 1.0, rel = 0.0;
        for (int64_t j = 0; j < n; j++) {
            res[j] = rhs_x[j] - c->t1[j] - c->t2[j];
            const double size = fmax(RONE, fabs(rhs_x[j]) + fabs(c->t1[j]) + fabs(c->t2[j]));
            rel = fmax(rel, fabs(res[j]) / size);
''')
sub('''            res[n + i] = rhs_z[i] - c->t3[i] + c->t1[i];
''','''            res[n + i] = rhs_z[i] - c->t3[i] + c->t1[i];
            const double size = fmax(RONE, fabs(rhs_z[i]) + fabs(c->t3[i]) + fabs(c->t1[i]));
            rel = fmax(rel, fabs(res[n + i]) / size);
''')
sub('''        const bool rose = large && worst > last;
        const bool stalled''','''        if (large) {
            if (rel > last) {
                memcpy(sol, was, (size_t)(n + m) * sizeof *sol);
                if (last <= RRISE)
                    break;
            } else if (rel <= RGOAL || (rel > RCUT * last && rel <= RNEAR)) {
                break;
            } else {
                memcpy(was, sol, (size_t)(n + m) * sizeof *was);
                last = rel;
            }
            for (int64_t k = n + m; k < kn; k++)
                res[k] = 0.0;
            jm_ldlt_solve(&c->ldl, res, &c->work);
            for (int64_t k = 0; k < kn; k++)
                sol[k] += res[k];
            continue;
        }
        const bool rose = large && worst > last;
        const bool stalled''')
sub('static void kkt_solve(ck *c, const double *rhs_x','''#ifndef RCUT
#define RCUT 0.5
#endif
#ifndef RNEAR
#define RNEAR 1e-12
#endif
#ifndef RGOAL
#define RGOAL 1e-15
#endif
#ifndef RRISE
#define RRISE 1e300
#endif
#ifndef RONE
#define RONE 1e-300
#endif
static void kkt_solve(ck *c, const double *rhs_x''')
open(p,'w',newline='').write(s)
