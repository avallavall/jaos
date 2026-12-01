import sys
root, v = sys.argv[1], sys.argv[2]
p = root + '/src/mip.c'
s = open(p).read()
if v == 'gb2':
    a = 'constexpr double MIP_GOMORY_ROUND_NZ = 1.0;'; b = 'constexpr double MIP_GOMORY_ROUND_NZ = 2.0;'
elif v == 'gbinf':
    a = 'constexpr double MIP_GOMORY_ROUND_NZ = 1.0;'; b = 'constexpr double MIP_GOMORY_ROUND_NZ = 1e30;'
elif v == 'nodx':
    a = """            lp->cfg.cut_resolve = true;
            lp->cfg.perturb_degenerate = true;
            lp->cfg.node_devex = !quadratic;"""
    b = """            lp->cfg.cut_resolve = true;
            lp->cfg.perturb_degenerate = true;
            lp->cfg.node_devex = false;"""
assert s.count(a) == 1, v
open(p, 'w').write(s.replace(a, b))
print(v, 'applied')
if v == 'nodx':
    p2 = root + '/src/simplex.c'
    s2 = open(p2).read()
    a2 = """            } else if (!s->m->cfg.node_solve || s->cold) {"""
    b2 = """            } else if (!s->m->cfg.node_solve || s->cold ||
                       s->m->cfg.cut_resolve) {"""
    import os
    if os.environ.get('DXSX'):
        assert s2.count(a2) == 1
        open(p2, 'w').write(s2.replace(a2, b2))
        print('dx simplex applied')
