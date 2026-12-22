import re,sys,math
def rd(f):
    d={}
    for l in open(f):
        m=re.match(r'(\S+)\s+(\w+)\s+rows',l)
        if m:
            b=re.search(r'rsub=([-\d.e+]+)',l)
            o=re.search(r' obj=(\S+)',l); r=re.search(r' ref=([-\d.e+]+)',l)
            d[m[1]]=(float(b[1]) if b else None,float(o[1]),float(r[1]) if r else None)
    return d
F=[rd(f) for f in sys.argv[1:]]
g=[[] for _ in F]
for k in F[0]:
    row=[]
    for i,d in enumerate(F):
        b,o,r=d[k]; b=max(b or 1e-16,1e-13); row.append(b); g[i].append(math.log(row[-1]/row[0]))
    if max(row)>1.5*min(row): print('%-22s'%k,' '.join('%.1e'%x for x in row))
print('geo vs first',' '.join('%.2f'%math.exp(sum(x)/len(x)) for x in g),' better/worse 1.5x',' '.join('%d/%d'%(sum(v<-.405 for v in x),sum(v>.405 for v in x)) for x in g))
