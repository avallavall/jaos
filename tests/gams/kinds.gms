* Integer, binary, SOS, semi-continuous and semi-integer variables
option optcr = 0;
variable z; integer variable n; binary variable b; positive variable p;
n.up = 10;
equation obj, r1, r2;
obj.. z =e= 5*n + 4*b - p;
r1..  2*n + 3*b - p =l= 7.5;
r2..  p =l= 2;
model mi /obj, r1, r2/;
solve mi using mip maximizing z;
abort$(abs(z.l - 19.5) > 1e-6 or mi.modelstat <> 1) 'mip', z.l, mi.modelstat;

set k /1*4/;
sos1 variable s1(k); sos2 variable s2(k); variable w;
s1.up(k) = ord(k); s2.up(k) = 2;
equation os, rs, rt;
os.. w =e= sum(k, ord(k)*s1(k)) + sum(k, (5 - ord(k))*s2(k));
rs.. sum(k, s1(k)) =l= 3.5;
rt.. sum(k, s2(k)) =l= 3;
model so /os, rs, rt/;
solve so using mip maximizing w;
abort$(abs(w.l - 25) > 1e-6) 'sos', w.l, s1.l, s2.l;

semicont variable c; semiint variable q; variable v;
c.lo = 2; c.up = 8; q.lo = 3; q.up = 9;
equation oc, rc, rq;
oc.. v =e= c + 2*q;
rc.. c =g= 0.5;
rq.. q =g= 0.2;
model sc /oc, rc, rq/;
solve sc using mip minimizing v;
abort$(abs(v.l - 8) > 1e-6) 'semi-continuous', v.l, c.l, q.l;

solve mi using rmip maximizing z;
abort$(abs(z.l - 21.75) > 1e-6 or abs(r1.m - 2.5) > 1e-6) 'the relaxation', z.l, r1.m;
solve so using rmip maximizing w;
solve sc using rmip minimizing v;
