# natfuzz.py NATCHECK SEED COUNT BITS — COUNT products, divisions, exact divisions, greatest common divisors and rational reconstructions on numbers of up to BITS bits, each against Python's integers
import math, random, subprocess, sys
sys.set_int_max_str_digits(0)
tool, seed, count, most = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
r = random.Random(seed)
def number(bits):
    k = r.randrange(8)
    if k == 0: return (1 << bits) - 1
    if k == 1: return 1 << (bits - 1)
    if k == 2: return ((1 << bits) - 1) ^ ((1 << r.randrange(bits)) - 1) | 1 << (bits - 1)
    if k == 3: return (1 << (bits - 1)) + r.getrandbits(min(bits - 1, 40) or 1) if bits > 1 else 1
    if k == 4:
        v = 0
        while v.bit_length() < bits: n = r.randrange(1, 200); v = v << n | (r.choice((0, (1 << n) - 1)))
        return v or 1
    return r.getrandbits(bits) | 1 << (bits - 1)
def size(): return max(1, int(math.exp(r.uniform(0, math.log(most)))))
ask, want = [], []
for _ in range(count):
    op = r.choice("*/egr")
    a, b = number(size()), number(size())
    if op == "e": a, b = a * b, b
    if op == "/" and r.random() < 0.4:
        b = number(size()); q = number(size()); a = q * b + r.choice((0, b - 1, r.randrange(b)))
    if op == "g" and r.random() < 0.7: g = number(size()); a, b = a * g, b * g
    if op == "r":
        n, d = number(size()), number(size()) | 1
        g = math.gcd(n, d); n //= g; d //= g
        m = r.getrandbits(n.bit_length() + d.bit_length() + 140) | 1
        while math.gcd(m, d) != 1 or m <= n: m = (r.getrandbits(n.bit_length() + d.bit_length() + 140) | 1)
        s = r.choice((1, -1))
        a, b = s * n * pow(d, -1, m) % m, m
        want.append("%s%d %d" % ("-" if s < 0 else "", n, d))
    elif op == "*": want.append("%d 0" % (a * b))
    elif op == "/": want.append("%d %d" % divmod(a, b))
    elif op == "e": want.append("%d 0" % (a // b))
    else: want.append("%d 0" % math.gcd(a, b))
    ask.append("%s %d %d" % (op, a, b))
got = subprocess.run([tool], input="\n".join(ask) + "\n", capture_output=True, text=True)
lines = got.stdout.split("\n")[:-1]
bad = [k for k in range(count) if k >= len(lines) or lines[k] != want[k]]
print("seed", seed, "count", count, "bits", most, "exit", got.returncode, "wrong", len(bad))
for k in bad[:3]: print("  ", ask[k][:120], "\n   got ", (lines[k] if k < len(lines) else "-")[:100], "\n   want", want[k][:100])
sys.exit(bool(bad))
