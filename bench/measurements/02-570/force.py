import sys
f=sys.argv[1]
s=open(f).read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a[:80])
    s=s.replace(a,b)
rep("if (late.live && work - late.work >= late.cap &&","late.cap = 1000000000;\n                    if (late.live &&")
rep("                                          late.key >= tree_at;","                                          true;")
rep("late.key >= tree_at","true",0)
rep("""            if (*key - window <= MIP_LATE_STALL * (*key - l->first) ||
                *key + MIP_LATE_PACE * (*key - window) < l->goal)
                break;
""","""            if (*key - window <= MIP_LATE_STALL * (*key - l->first))
                break;
""")
open(f,'w').write(s)
