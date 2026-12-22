"""fuzz.py JAOS DIR SEEDS: random periodic timetables, solved with and without the cycle cuts"""
import sys, random, subprocess, os
jaos, out, seeds = sys.argv[1], sys.argv[2], int(sys.argv[3])
def model(s):
    r = random.Random(s); n = r.randint(4, 9); T = r.choice([5, 10, 12, 60]); a = n + r.randint(1, 8); form = r.random() < .5; sc = r.choice([1, 1, 2, .5])
    pi = [r.uniform(0, T - .01) if r.random() < .3 else r.randrange(T) for _ in range(n)]
    rows, cols, bnd, cost = [], {}, [], {}
    for v in range(n): bnd.append(' UP B x%d %r' % (v, T - 1 if r.random() < .8 else T + 5)); cols['x%d' % v] = []
    for e in range(a):
        u, w = (e, (e + 1) % n) if e < n else r.sample(range(n), 2)
        l = r.randint(0, T - 1); span = r.randint(0, T - 1) if r.random() < .9 else T + r.randint(0, 5)
        if r.random() < .85:
            d = (pi[w] - pi[u] - l) % T
            if d > span: l = int((pi[w] - pi[u]) // 1) % T; span = max(span, 1)
        c = r.randint(0, 9); z = 'z%d' % e; cols.setdefault(z, []); bnd.append(' UP B %s %d' % (z, r.choice([2, 3])))
        if form:
            y = 'y%d' % e; cols[y] = []; bnd += [' LO B %s %d' % (y, l), ' UP B %s %d' % (y, l + span)]
            rows.append(('E', 'r%d' % e, 0)); cols[y].append(('r%d' % e, sc)); cost[y] = c
            cols['x%d' % w].append(('r%d' % e, -sc)); cols['x%d' % u].append(('r%d' % e, sc)); cols[z].append(('r%d' % e, -sc * T))
        else:
            for k, (ty, b) in enumerate((('G', l), ('L', l + span))):
                q = 'r%d_%d' % (e, k); rows.append((ty, q, b * sc))
                cols['x%d' % w].append((q, sc)); cols['x%d' % u].append((q, -sc)); cols[z].append((q, sc * T))
            for v, g in (('x%d' % w, c), ('x%d' % u, -c), (z, c * T)): cost[v] = cost.get(v, 0) + g
    L = ['NAME f%d' % s, 'ROWS', ' N OBJ'] + [' %s %s' % (t, q) for t, q, _ in rows] + ['COLUMNS']
    for want in (False, True):
        if want: L.append(" M1 'MARKER' 'INTORG'")
        for c, e in cols.items():
            if (c[0] == 'z') == want:
                L += [' %s OBJ %r' % (c, cost.get(c, 0))] + [' %s %s %r' % (c, q, v) for q, v in e]
        if want: L.append(" M2 'MARKER' 'INTEND'")
    return '\n'.join(L + ['RHS'] + [' R %s %r' % (q, b) for _, q, b in rows if b] + ['BOUNDS'] + bnd + ['ENDATA', ''])
def run(f, *a):
    t = subprocess.run([jaos, 'solve', f, '--threads', '1', '--work-limit', '3000000000', '--log', 'summary', *a], capture_output=True, text=True); d = {}
    for l in t.stdout.splitlines():
        w = l.split(None, 1)
        if len(w) == 2: d.setdefault(w[0], w[1])
    txt = t.stdout + t.stderr; i = txt.find('cuts from cycles of the period')
    return d.get('status'), float(d.get('objective', 'nan')), int(txt[:i].split()[-1]) if i >= 0 else 0, int(d.get('nodes', 0))
os.makedirs(out, exist_ok=True); bad = cut = opt = inf = 0; n0 = n1 = 0
for s in range(seeds):
    f = '%s/f%d.mps' % (out, s); open(f, 'w').write(model(s))
    x, y = run(f, '--period-rounds', '0'), run(f); cut += y[2] > 0; opt += x[0] == 'optimal'; inf += x[0] == 'infeasible'; n0 += x[3]; n1 += y[3]
    if x[0] != y[0] or (x[0] == 'optimal' and abs(x[1] - y[1]) > 1e-6 * (1 + abs(x[1]))): bad += 1; print('MISMATCH', s, x, y)
    else: os.remove(f)
print('models %d, optimal %d, infeasible %d, with cuts %d, mismatches %d, nodes %d without and %d with' % (seeds, opt, inf, cut, bad, n0, n1))
