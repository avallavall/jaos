import glob, os, re, sys
rows = []
for f in sorted(glob.glob(sys.argv[1] + '/*.out')):
    n = os.path.basename(f)[:-4]
    L = open(f).read().split('\n')
    st = next((l.split()[1] for l in L if l.startswith('status')), 'none')
    js = []
    for i, l in enumerate(L):
        m = re.match(r'fj: start (\w+) left (\d+) ops (\d+) size (\d+) budget (\d+) limit (\d+)', l)
        if m:
            got = i + 1 < len(L) and L[i + 1].startswith('fj: fixed and solved 1')
            js.append((m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4)), int(m.group(5)), int(m.group(6)), got))
    sw = [re.match(r'swap: ops (\d+) size (\d+) budget (\d+) have (\d)', l) for l in L]
    sw = [m for m in sw if m]
    rows.append((n, st, js, sw))
print('# jumps at the root: ops in units of the size (nonzeros + columns + rows), and as a share of the limit, which is MIP_FJ_ROOT of the work before it')
print('%-28s %-10s %-5s %8s %10s %8s %7s %s' % ('instance', 'status', 'start', 'left', 'ops/size', 'ops/lim', 'cap', 'point'))
ran = won = 0
for n, st, js, sw in rows:
    for s, left, ops, size, bud, lim, got in js:
        ran += 1; won += got
        cap = 'size' if bud < lim else 'root'
        print('%-28s %-10s %-5s %8d %10.1f %8.3f %7s %s' % (n, st, s, left, ops / size, ops / lim if lim else 0, cap if ops >= bud else '-', 'yes' if got else ('feasible, no point' if left == 0 else 'no')))
    for m in sw:
        print('%-28s %-10s %-5s %8s %10.1f %8.3f %7s %s' % (n, st, 'swap', '', int(m.group(1)) / int(m.group(2)), int(m.group(1)) / int(m.group(3)), '', 'yes' if m.group(4) == '1' else 'no'))
print('# %d instances, %d with a jump, %d jumps, %d points' % (len(rows), sum(1 for r in rows if r[2]), ran, won))
