import sys, collections, math
path = sys.argv[1]
rows = {}; rtype = {}; obj = None; cols = collections.OrderedDict(); ints = set()
rhs = collections.defaultdict(float); rng = {}
bnd = {}
sec = None; intmark = False
for line in open(path):
    if not line.strip() or line.startswith('*'): continue
    if not line[0].isspace():
        sec = line.split()[0]; continue
    f = line.split()
    if sec == 'ROWS':
        t, n = f[0], f[1]
        if t == 'N':
            if obj is None: obj = n
            continue
        rtype[n] = t; rows[n] = []
    elif sec == 'COLUMNS':
        if len(f) >= 3 and f[1] == "'MARKER'":
            intmark = f[2] == "'INTORG'"; continue
        c = f[0]
        if c not in cols: cols[c] = []
        if intmark: ints.add(c)
        for k in range(1, len(f), 2):
            r, v = f[k], float(f[k+1])
            if r == obj: continue
            rows[r].append((c, v)); cols[c].append((r, v))
    elif sec == 'RHS':
        for k in range(1 if len(f) % 2 == 1 else 0, len(f), 2):
            if f[k] in rows: rhs[f[k]] = float(f[k+1])
            elif k + 1 < len(f): pass
    elif sec == 'BOUNDS':
        pass
lens = collections.Counter(len(v) for v in rows.values())
print('rows', len(rows), 'cols', len(cols), 'ints', len(ints))
print('row types', collections.Counter(rtype.values()))
print('row lengths', sorted(lens.items())[:12], '... max', max(lens))
def key(r):
    e = sorted(rows[r])
    if not e: return None
    s = e[0][1]
    return tuple((c, round(v / s, 12)) for c, v in e)
groups = collections.defaultdict(list)
for r in rows:
    k = key(r)
    if k is not None: groups[k].append(r)
dup = sum(len(g) - 1 for g in groups.values() if len(g) > 1)
print('parallel rows removable', dup, 'in', sum(1 for g in groups.values() if len(g) > 1), 'groups')
eq2 = [r for r in rows if rtype[r] == 'E' and len(rows[r]) == 2]
print('doubleton equations', len(eq2), 'with an integer column', sum(1 for r in eq2 if any(c in ints for c, _ in rows[r])))
colen = collections.Counter(len(v) for v in cols.values())
print('col lengths', sorted(colen.items())[:10], '... max', max(colen))
sing = [r for r in rows if len(rows[r]) == 1]
print('singleton rows', len(sing))
