import glob, os, re, sys
K = [25, 50, 100, 200, 400, 800, 1600, 3200]
J = []
for f in sorted(glob.glob(sys.argv[1] + '/*.out')):
    n = os.path.basename(f)[:-4]
    L = open(f).read().split('\n')
    for i, l in enumerate(L):
        m = re.match(r'fj: start (\w+) left (\d+) ops (\d+) size (\d+) budget (\d+) limit (\d+)', l)
        if not m or i + 1 >= len(L):
            continue
        q = re.match(r'fjstall: first (\d+) best (\d+) last (\d+) gap (\d+) stops (.*)', L[i + 1])
        if not q:
            continue
        got = i + 2 < len(L) and L[i + 2].startswith('fj: fixed and solved 1')
        J.append((n, m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4)), got, int(q.group(1)), int(q.group(2)), int(q.group(3)), int(q.group(4)), [int(v) for v in q.group(5).split()]))
print('# each jump: its violated rows at the start, the fewest it reached, the operations at that minimum and the longest run with no new minimum, in sizes')
print('%-28s %-5s %-5s %8s %8s %8s %10s %10s %10s' % ('instance', 'start', 'point', 'first', 'best', 'left', 'ops/size', 'last/size', 'gap/size'))
for n, s, left, ops, size, got, first, best, last, gap, stops in J:
    print('%-28s %-5s %-5s %8d %8d %8d %10.1f %10.1f %10.1f' % (n, s, 'yes' if got else ('row' if left == 0 else 'no'), first, best, left, ops / size, last / size, gap / size))
print()
print('# a jump stopped once it runs K sizes with no new minimum of its violated rows')
print('%6s %8s %8s %14s %s' % ('K', 'points', 'lost', 'failed ops', 'the points lost'))
zero = [j for j in J if j[2] == 0]
fail = [j for j in J if j[2] > 0]
tot = sum(j[3] / j[4] for j in fail)
for k, kk in enumerate(K):
    lost = [j[0] for j in zero if j[10][k] >= 0]
    kept = sum((j[10][k] if j[10][k] >= 0 else j[3]) / j[4] for j in fail)
    print('%6d %8d %8d %13.3fx %s' % (kk, len(zero), len(lost), kept / tot if tot else 0, ' '.join(lost)))
print('# %d jumps, %d reach no violated row, %d do not; the failed ones spend %.0f sizes in all' % (len(J), len(zero), len(fail), tot))
