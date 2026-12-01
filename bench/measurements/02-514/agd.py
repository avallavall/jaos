# agd.py TREE — a two-entry equality's substitution passes the fill cap: it never adds a nonzero
import sys
root = sys.argv[1]
p = root + '/src/aggregate.c'
s = open(p).read()
a = """                const int64_t mark = (a.clen[j] - 1) * (deg - 1);
                if (mark > AGG_FILL_MAX || mark >= best_mark)
                    continue;"""
b = """                const int64_t mark = (a.clen[j] - 1) * (deg - 1);
                if ((mark > AGG_FILL_MAX && deg > 2) || mark >= best_mark)
                    continue;"""
assert s.count(a) == 1
open(p, 'w').write(s.replace(a, b))
print('agd applied')
