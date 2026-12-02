# root17.py DIR — the root of 02-515 long17.sh by piece, in seconds; the last column is strong branching work over the root LP work
import glob, os, re, sys
P = ['root_lp', 'cut_lp', 'h_fj_swap', 'h_dive', 'h_pump', 'h_submip', 'h_rins', 'strong_branch']
print('%-22s %-11s %7s %-13s' % ('instance', 'status', 'secs', 'stop') + ''.join('%10s' % p[:9] for p in P) + '   sep  other   sb_work/root_lp_work')
for f in sorted(glob.glob(sys.argv[1] + "/*.out")):
    L = open(f).read().split('\n')
    st = next((l.split()[1] for l in L if l.startswith('status')), 'none')
    m = next((re.match(r'root split: total (\d+) work ([0-9.]+) s; stop ([a-z_]+)', l) for l in L if l.startswith('root split: total')), None)
    sec = {}; wk = {}
    for l in L:
        q = re.match(r'root piece: (\S+) (\d+) ([0-9.]+)', l)
        if q:
            sec[q.group(1)] = float(q.group(3)); wk[q.group(1)] = int(q.group(2))
    tot = float(m.group(2)) if m else 0
    sep = sum(v for k, v in sec.items() if k.startswith('cut_') and k != 'cut_lp')
    oth = tot - sep - sum(sec.get(p, 0) for p in P)
    print('%-22s %-11s %7.0f %-13s' % (os.path.basename(f)[:-4], st, tot, m.group(3) if m else '-') + ''.join('%10.0f' % sec.get(p, 0) for p in P) + '%6.0f %6.0f   %.1f' % (sep, oth, wk.get('strong_branch', 0) / max(1, wk.get('root_lp', 1))))
