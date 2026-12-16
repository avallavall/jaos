# walkcheck.py TREE — a copy whose jump also runs the full sort at every evaluation, aborts on a value that differs in a bit, and prints at exit the breakpoints, those sorted and the walks sent back to the full sort
import sys
p = sys.argv[1] + '/src/mip.c'
t = open(p).read()
def rep(a, b):
    global t
    assert t.count(a) == 1, a
    t = t.replace(a, b)
rep('static double fj_walk_sorted(', '''static long long WC[8];
__attribute__((destructor)) static void wc_out(void)
{
    fprintf(stderr, "walks %lld breakpoints %lld below %lld above %lld between %lld no-descent %lld sent-back %lld%c", WC[0], WC[1], WC[2], WC[3], WC[4], WC[5], WC[6], 10);
}
static double fj_walk_sorted(''')
rep('''    if (odd)
        return fj_walk_sorted(''', '''    WC[0]++; WC[1] += nb; WC[2] += below; WC[3] += above; WC[4] += n; WC[5] += !(slope < 0.0);
    WC[6]++;
    if (odd)
        return fj_walk_sorted(''')
rep('''    if (!(slope < 0.0))
        return v;
''', '''    if (!(slope < 0.0)) {
        WC[6]--;
        return v;
    }
''')
rep('''    return slope < 0.0 && above > 0 ? h : v;
''', '''    WC[6]--;
    return slope < 0.0 && above > 0 ? h : v;
''')
rep('''    double v = fj_walk(m, x, row, lo, hi, j, whole, bp, ops);
''', '''    double v = fj_walk(m, x, row, lo, hi, j, whole, bp, ops);
    {
        double o = fj_walk_sorted(m, x, row, lo, j, bp), n = v;
        o = o < lo[j] ? lo[j] : o; o = o > hi[j] ? hi[j] : o;
        n = n < lo[j] ? lo[j] : n; n = n > hi[j] ? hi[j] : n;
        if (memcmp(&o, &n, sizeof o) != 0) {
            fprintf(stderr, "WALK DIFFERS %a %a%c", o, n, 10);
            abort();
        }
    }
''')
if '#include <stdio.h>' not in t:
    t = t.replace('#include <string.h>\n', '#include <string.h>\n#include <stdio.h>\n', 1)
open(p, 'w').write(t)
