"""clar.py FILE.cbf... : each continuous CBF model with exponential cones
through Clarabel, one line a model: status, objective,
iterations, seconds."""
import gzip, sys, clarabel, numpy as np
from scipy import sparse
def rd(f):
    L=[l.split() for l in (gzip.open(f,'rt') if f.endswith('gz') else open(f)) if l.strip() and l[0]!='#']; i=0; d={'A':[],'b':{},'c':{},'c0':0.,'max':False}
    while i<len(L):
        k=L[i][0]; i+=1
        if k=='VER': i+=1
        elif k=='OBJSENSE': d['max']=L[i][0]=='MAX'; i+=1
        elif k in('VAR','CON'):
            n,b=map(int,L[i]); i+=1; d[k]=[(L[i+t][0],int(L[i+t][1])) for t in range(b)]; i+=b; d['n'+k]=n
        elif k=='OBJACOORD':
            n=int(L[i][0]); i+=1
            for t in range(n): d['c'][int(L[i+t][0])]=float(L[i+t][1])
            i+=n
        elif k=='OBJBCOORD': d['c0']=float(L[i][0]); i+=1
        elif k=='ACOORD':
            n=int(L[i][0]); i+=1; d['A']=[(int(a),int(b),float(v)) for a,b,v in L[i:i+n]]; i+=n
        elif k=='BCOORD':
            n=int(L[i][0]); i+=1
            for t in range(n): d['b'][int(L[i+t][0])]=float(L[i+t][1])
            i+=n
        else: raise SystemExit(k)
    return d
def solve(f):
    d=rd(f); n=d['nVAR']; m=d.get('nCON',0); A=sparse.csr_matrix((np.array([v for _,_,v in d['A']]),([i for i,_,_ in d['A']],[j for _,j,_ in d['A']])),shape=(m,n)); b=np.zeros(m)
    for i,v in d['b'].items(): b[i]=v
    c=np.zeros(n)
    for j,v in d['c'].items(): c[j]=v
    parts=[(0,k,s,at) for k,s,at in [(k,s,sum(x for _,x in d['VAR'][:q])) for q,(k,s) in enumerate(d['VAR'])]]+[(1,k,s,sum(x for _,x in d.get('CON',[])[:q])) for q,(k,s) in enumerate(d.get('CON',[]))]
    rows=[];rb=[];cones=[];I=sparse.identity(n,format='csr')
    for w,k,s,at in parts:
        M=(I if w==0 else A)[at:at+s]; h=np.zeros(s) if w==0 else b[at:at+s]
        if k=='F': continue
        if k=='L-': M,h=-M,-h
        if k=='EXP': M,h=M[[2,1,0]],h[[2,1,0]]
        rows.append(-M);rb.append(h);cones.append({'L+':clarabel.NonnegativeConeT,'L-':clarabel.NonnegativeConeT,'L=':clarabel.ZeroConeT,'Q':clarabel.SecondOrderConeT}[k](s) if k!='EXP' else clarabel.ExponentialConeT())
    s=clarabel.DefaultSettings(); s.verbose=False; s.max_threads=1 if hasattr(s,'max_threads') else 0
    sg=-1 if d['max'] else 1
    r=clarabel.DefaultSolver(sparse.csc_matrix((n,n)),sg*c,sparse.vstack(rows,format='csc'),np.concatenate(rb),cones,s).solve()
    return str(r.status), sg*r.obj_val+d["c0"], r.iterations, r.solve_time

if __name__ == "__main__":
    for f in sys.argv[1:]:
        st, v, k, t = solve(f)
        print(f.split("/")[-1].replace(".cbf.gz", ""), st, repr(v), k, "%.4f" % t)
