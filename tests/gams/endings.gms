* Infeasible, unbounded, a cutoff, a node limit and an option file
option optcr = 0;
variable z; positive variable x, y;
equation o, a, b, c;
o.. z =e= x - y;
a.. x + y =l= 1;
b.. x + y =g= 2;
c.. x - y =g= -5;
model none /o, a, b/;
solve none using lp minimizing z;
abort$(none.modelstat <> 19 or none.solvestat <> 1) 'infeasible', none.modelstat;
model unb /o/;
solve unb using lp minimizing z;
abort$(unb.modelstat <> 18) 'unbounded', unb.modelstat;
model small /o, c/;
small.optfile = 1;
$onecho > jaos.opt
algorithm primal
$offecho
solve small using lp minimizing z;
abort$(abs(z.l + 5) > 1e-7) 'with an option file', z.l;

set j /1*30/, i /1*3/; binary variable u(j); variable w;
parameter g(i,j); g(i,j) = 10 + mod(7*ord(j)*ord(i) + 3*sqr(ord(j)), 41);
equation ow, rw(i);
ow.. w =e= sum(j, (12 + mod(11*ord(j), 37))*u(j));
rw(i).. sum(j, g(i,j)*u(j)) =l= 300;
model ks /ow, rw/;
ks.nodlim = 3;
solve ks using mip maximizing w;
abort$(ks.solvestat <> 4 and ks.modelstat <> 1) 'a node limit', ks.solvestat, ks.modelstat;
scalar best; ks.nodlim = 0;
solve ks using mip maximizing w;
best = w.l;
abort$(ks.modelstat <> 1) 'knapsacks', ks.modelstat;
ks.cutoff = best + 5;
solve ks using mip maximizing w;
abort$(ks.modelstat <> 19 and ks.modelstat <> 10 and ks.modelstat <> 14) 'a cutoff past the optimum', ks.modelstat;


variable q, t; t.lo = -2; t.up = 3;
equation oq; oq.. q =e= -sqr(t);
model dent /oq/;
solve dent using qcp minimizing q;
abort$(dent.solvestat <> 6) 'a quadratic that is not convex', dent.solvestat, q.l;
