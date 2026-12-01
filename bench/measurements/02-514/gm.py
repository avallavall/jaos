# gm.py TREE [COLS] — the root's Gomory rounds go on past MIP_CUT_ROUNDS while they lift, on models with implied integers or at least COLS columns
import sys
root = sys.argv[1]
cols = sys.argv[2] if len(sys.argv) > 2 else '1000'
p = root + '/src/mip.c'
s = open(p).read()
pairs = [
("""constexpr double MIP_GOMORY_MORE_NZ = 10.0;
""", """constexpr double MIP_GOMORY_MORE_NZ = 10.0;
constexpr int64_t MIP_GOMORY_MORE_COLS = %s;
""" % cols),
("""    const bool gomory_more = og.implied > 0 && !m->cfg.mip_cut_rounds_set &&""",
 """    const bool gomory_more = (og.implied > 0 || nc >= MIP_GOMORY_MORE_COLS) &&
                             !m->cfg.mip_cut_rounds_set &&"""),
]
for a, b in pairs:
    assert s.count(a) == 1, a
    s = s.replace(a, b, 1)
open(p, 'w').write(s)
print('gm applied', cols)
