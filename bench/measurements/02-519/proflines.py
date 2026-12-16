# proflines.py BINARY STACKS FUNCTION [N] — the samples whose innermost frame is in FUNCTION, in seconds by source line, the inlined function named, the N largest
import bisect, collections, subprocess, sys
sym = []
for l in subprocess.run(['nm', '-n', sys.argv[1]], capture_output=True, text=True).stdout.splitlines():
    f = l.split()
    if len(f) == 3 and f[1] in 'tT':
        sym.append((int(f[0], 16), f[2].split('.')[0]))
adr = [a for a, _ in sym]
leaf = collections.Counter()
for l in open(sys.argv[2]):
    s = l.split()
    if not s:
        continue
    a = int(s[0], 16)
    k = bisect.bisect_right(adr, a) - 1
    if k >= 0 and a < adr[-1] + (1 << 16) and sym[k][1] == sys.argv[3]:
        leaf[a] += 1
p = subprocess.run(['addr2line', '-f', '-e', sys.argv[1]], input='\n'.join('%x' % a for a in leaf), capture_output=True, text=True).stdout.splitlines()
line, fun = collections.Counter(), collections.Counter()
for k, (a, n) in enumerate(leaf.items()):
    f, at = p[2 * k], p[2 * k + 1].split('/')[-1].split(' ')[0]
    line[f, at] += n
    fun[f] += n
print('%s %.1f s' % (sys.argv[3], sum(leaf.values()) / 100))
for f, n in fun.most_common(8):
    print('  %-28s %8.1f' % (f, n / 100))
for (f, at), n in line.most_common(int(sys.argv[4]) if len(sys.argv) > 4 else 24):
    print('    %-28s %-18s %8.2f' % (f, at, n / 100))
