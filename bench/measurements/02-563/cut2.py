"""cut2.py MPS JAOS WORK ROUNDS [NEST] [EXTRA]: cut-set cuts, nested, from both ends, few arcs"""
import collections, os, re, subprocess, sys
src = open(sys.argv[0].replace("cut2.py", "cutset.py")).read()
head = src[:src.index("cuts = []")]
exec(head)
nest = int(sys.argv[5]) if len(sys.argv) > 5 else 4
exec(src[src.index("def write_lp"):src.index("def maxflow_cut")].replace("cuts):", "pool):"))
pool = []
root = [i for i in range(n) if dem[i] < 0][0]
sinks = [i for i in range(n) if dem[i] > 0]
A = [(t if t is not None else n, h if h is not None else n, names[y], names[c], u) for c, t, h, y, u in arcs]

def flow(cap, t):
    adj = collections.defaultdict(list); to = []; cp = []
    for a, (u, v, *_ ) in enumerate(A):
        adj[u].append(2 * a); adj[v].append(2 * a + 1); to += [v, u]; cp += [cap[a], 0.0]
    def reach(s, back):
        seen = {s}; q = [s]
        for u in q:
            for e in adj[u]:
                if (cp[e ^ 1] if back else cp[e]) > 1e-9 and to[e] not in seen:
                    seen.add(to[e]); q.append(to[e])
        return seen
    total = 0.0
    while total < 1 - 1e-6:
        par = {root: -1}; q = collections.deque([root])
        while q and t not in par:
            u = q.popleft()
            for e in adj[u]:
                if cp[e] > 1e-9 and to[e] not in par:
                    par[to[e]] = e; q.append(to[e])
        if t not in par:
            break
        f = 1e9; v = t
        while v != root:
            f = min(f, cp[par[v]]); v = to[par[v] ^ 1]
        v = t
        while v != root:
            cp[par[v]] -= f; cp[par[v] ^ 1] += f; v = to[par[v] ^ 1]
        total += f
    if total >= 1 - 1e-6:
        return None
    r = reach(root, False); b = reach(t, True)
    return [frozenset(i for i in range(n) if i not in r), frozenset(b)]

last = None
for it in range(int(sys.argv[4])):
    write_lp(work + '/e.lp')
    out = subprocess.run([jaos, 'solve', work + '/e.lp', '--write-point', work + '/e.pt'], capture_output=True, text=True).stdout
    obj_v = float([l for l in out.splitlines() if l.startswith('objective')][0].split()[1])
    xv = {}
    for l in open(work + '/e.pt'):
        if l.strip() and l[0] != '#':
            a, b = l.split(); xv[a] = float(b)
    pool = [c for c in pool if sum(f * xv[v if v in xv else v] for v, f in [(names[q], g) for q, g in c[0]]) < c[1] + 0.5]
    print('round', it, '%.4f' % obj_v, 'rows', len(pool), 'frac', sum(1e-6 < xv[a[2]] < 1 - 1e-6 for a in A), flush=True)
    new = 0; seen = set()
    back = {names[c]: c for c in cols}
    for t in sinks:
        cap = [xv[a[2]] + 1e-5 for a in A]
        for k in range(nest):
            got = flow(cap, t)
            if got is None:
                break
            for S in got:
                hit = [a for a in range(len(A)) if A[a][1] in S and A[a][0] not in S]
                if S not in seen and sum(xv[A[a][2]] for a in hit) < 1 - 1e-4:
                    seen.add(S); new += 1
                    pool.append(([(back[A[a][2]], 1.0) for a in hit], 1.0))
                for a in hit:
                    cap[a] = 1.0
    if new == 0:
        break
