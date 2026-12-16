# profread.py BINARY STACKS [UNDER] — seconds by function, its own and with what it calls, of the samples that have UNDER in their stack (all of them without it)
import bisect, collections, subprocess, sys
sym = []
for l in subprocess.run(['nm', '-n', sys.argv[1]], capture_output=True, text=True).stdout.splitlines():
    f = l.split()
    if len(f) == 3 and f[1] in 'tT':
        sym.append((int(f[0], 16), f[2].split('.')[0]))
adr = [a for a, _ in sym]
top = adr[-1] + (1 << 16)
def name(a):
    k = bisect.bisect_right(adr, a) - 1
    return sym[k][1] if 0 <= k and a < top else '[lib]'
own, all_ = collections.Counter(), collections.Counter()
n = 0
for l in open(sys.argv[2]):
    s = [name(int(x, 16)) for x in l.split()]
    if not s or (len(sys.argv) > 3 and sys.argv[3] not in s):
        continue
    n += 1
    own[s[0]] += 1
    for q in set(s):
        all_[q] += 1
print('samples %d, %.1f s' % (n, n / 100))
print('%-34s %9s' % ('own', 's') + '    %-34s %9s' % ('with its calls', 's'))
for (a, x), (b, y) in zip(own.most_common(28), all_.most_common(28)):
    print('%-34s %9.1f    %-34s %9.1f' % (a, x / 100, b, y / 100))
