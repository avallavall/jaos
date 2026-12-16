# symcheck.py TREE OLDSRC — every refinement of TREE's symmetry search runs OLDSRC's sg_refine first on a copy of the colours; "REFINE DIFFERS" and an abort where the colours, the result or the budget do, and one line with the calls at the end of a search
import sys
p = sys.argv[1] + '/src/symmetry.c'
s = open(p).read()
o = open(sys.argv[2]).read()
a = o.index('static bool sg_refine(sg *g, int64_t *color)\n{')
old = o[a:o.index('static int64_t sg_first_cell(')].replace('static bool sg_refine(', 'static bool sg_refine_old(')
k = 'static bool sg_refine(sg *g, int64_t *color, int64_t alone)\n{'
assert s.count(k) == 1
s = s.replace(k, 'static bool sg_refine_new(sg *g, int64_t *color, int64_t alone)\n{')
wrap = old + '''
static long long chk_calls, chk_near;
static bool sg_refine(sg *g, int64_t *color, int64_t alone)
{
    int64_t *c = malloc((size_t)g->n * sizeof *c);
    memcpy(c, color, (size_t)g->n * sizeof *c);
    const int64_t b0 = g->budget;
    const bool r = sg_refine_old(g, c);
    const int64_t b1 = g->budget;
    g->budget = b0;
    const bool q = sg_refine_new(g, color, alone);
    chk_calls++;
    chk_near += alone >= 0;
    if (r != q || b1 != g->budget || (r && memcmp(c, color, (size_t)g->n * sizeof *c) != 0)) {
        fprintf(stderr, "REFINE DIFFERS at call %lld, ended %d %d, budget %lld %lld, past the deadline %d\\n", chk_calls, r, q, (long long)b1, (long long)g->budget, jm_past(g->deadline));
        abort();
    }
    free(c);
    return q;
}

'''
k = 'static int64_t sg_first_cell('
s = s.replace(k, wrap + k, 1)
k = '''    *work += work_cap - (g.budget > 0 ? g.budget : 0);
'''
assert s.count(k) == 1
s = s.replace(k, k + '''    fprintf(stderr, "refinements %lld after one vertex alone %lld\\n", chk_calls, chk_near);
''')
s = s.replace('#include <stdlib.h>\n', '#include <stdio.h>\n#include <stdlib.h>\n', 1)
open(p, 'w').write(s)
