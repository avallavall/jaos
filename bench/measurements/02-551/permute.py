import sys,random
src,dst,seed=sys.argv[1],sys.argv[2],int(sys.argv[3])
R=random.Random(seed); sec=None; S={}; order=[]
for l in open(src):
    if l.startswith('*') or not l.strip(): continue
    if l[0] not in ' \t':
        sec=l.split()[0]; order.append((sec,l)); S[sec]=[]
    else: S[sec].append(l)
rows=S['ROWS']; obj=[l for l in rows if l.split()[0]=='N']; rest=[l for l in rows if l.split()[0]!='N']; R.shuffle(rest); S['ROWS']=obj+rest
cols=[]; idx={}; integer=False
for l in S['COLUMNS']:
    t=l.split()
    if "'MARKER'" in l: integer="'INTORG'" in l; continue
    if t[0] not in idx: idx[t[0]]=len(cols); cols.append((integer,[]))
    cols[idx[t[0]]][1].append(l)
R.shuffle(cols); out=[]; k=0
for i,ls in cols:
    if i: out.append("    M%d  'MARKER'  'INTORG'\n"%k)
    out+=ls
    if i: out.append("    N%d  'MARKER'  'INTEND'\n"%k)
    k+=1
S['COLUMNS']=out
with open(dst,'w') as f:
    for s,h in order: f.write(h); f.writelines(S[s])
