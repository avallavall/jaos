# nulloffset.py TREE K — 02-474's null offset: K times the model's size added to the root's work
import sys
root, k = sys.argv[1], sys.argv[2]
p = root + '/src/mip.c'
s = open(p).read()
a = """        if (nodes == 1) {
            best_bound = key;
"""
b = """        if (nodes == 1) {
            best_bound = key;
            work += %s * (m->num_nz + nc + nr);
""" % k
assert s.count(a) == 1
open(p, 'w').write(s.replace(a, b))
