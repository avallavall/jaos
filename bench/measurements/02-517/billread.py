# billread.py DIR — per jump: what it charges, what it does not, and its work per CPU second against the root's before it
import glob, os, re, sys
rows = []
for f in sorted(glob.glob(sys.argv[1] + '/*.out')):
    n = os.path.basename(f)[:-4]
    for l in open(f):
        m = re.match(r'fjbill: start (\w+) left (\d+) ops (\d+) scan (\d+) sort (\d+) steps (\d+) jumps (\d+) size (\d+) secs ([0-9.]+) before_work (\d+) before_secs ([0-9.]+)', l)
        if m:
            g = m.groups()
            rows.append((n, g[0], int(g[1]), int(g[2]), int(g[3]), int(g[4]), int(g[5]), int(g[6]), int(g[7]), float(g[8]), int(g[9]), float(g[10])))
print('# ops: charged; scan, sort: not charged, as multiples of ops; rate: million work units per CPU second, of the root before the jump, of the jump as charged, and of the jump with scan and sort charged')
print('%-28s %-5s %-5s %9s %7s %7s %8s %9s %9s %9s %7s' % ('instance', 'start', 'point', 'ops/size', 'scan/', 'sort/', 'secs', 'root', 'jump', 'jump+', 'slower'))
for n, st, left, ops, scan, sort, steps, jumps, size, secs, bw, bs in rows:
    r0 = bw / bs / 1e6 if bs > 0 else 0
    r1 = ops / secs / 1e6 if secs > 0.05 else 0
    r2 = (ops + scan + sort) / secs / 1e6 if secs > 0.05 else 0
    print('%-28s %-5s %-5s %9.1f %7.2f %7.2f %8.2f %9.1f %9.1f %9.1f %7.2f' % (n, st, 'no' if left else 'yes', ops / size, scan / ops, sort / ops, secs, r0, r1, r2, r0 / r1 if r1 > 0 else 0))
