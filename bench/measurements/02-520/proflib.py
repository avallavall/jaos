# proflib.py BINARY STACKS [N] — the samples whose innermost frame is outside the program (libc, libm), in seconds by the function and source line that called it, the N largest
import bisect, collections, subprocess, sys
sym = []
for l in subprocess.run(['nm', '-n', sys.argv[1]], capture_output=True, text=True).stdout.splitlines():
    f = l.split()
    if len(f) == 3 and f[1] in 'tT':
        sym.append((int(f[0], 16), f[2].split('.')[0]))
adr = [a for a, _ in sym]
top = adr[-1] + (1 << 16)
who = collections.Counter()
for l in open(sys.argv[2]):
    s = [int(x, 16) for x in l.split()]
    if not s or adr[0] <= s[0] < top:
        continue
    q = next((a for a in s if adr[0] <= a < top), None)
    who[q] += 1
key = [a for a in who if a is not None]
p = subprocess.run(['addr2line', '-f', '-e', sys.argv[1]], input='\n'.join('%x' % (a - 1) for a in key), capture_output=True, text=True).stdout.splitlines()
line = collections.Counter()
for k, a in enumerate(key):
    line[p[2 * k], p[2 * k + 1].split('/')[-1].split(' ')[0]] += who[a]
print('outside %.1f s, with no frame of the program %.1f' % (sum(who.values()) / 100, who[None] / 100))
for (f, at), n in line.most_common(int(sys.argv[3]) if len(sys.argv) > 3 else 14):
    print('    %-28s %-20s %8.2f' % (f, at, n / 100))
