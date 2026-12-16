* A transport LP, then one demand moved and solved again from the basis
set i /a,b/, j /n,c,t/;
parameter cap(i) /a 350, b 600/, dem(j) /n 325, c 300, t 275/;
table dist(i,j)
     n   c   t
a   2.5 1.7 1.8
b   2.5 1.8 1.4;
variable z; positive variable x(i,j);
equation cost, supply(i), demand(j);
cost.. z =e= 12 + sum((i,j), 0.09*dist(i,j)*x(i,j));
supply(i).. sum(j, x(i,j)) =l= cap(i);
demand(j).. sum(i, x(i,j)) =g= dem(j);
model tr /all/;
solve tr using lp minimizing z;
abort$(abs(z.l - 165.675) > 1e-6 or tr.modelstat <> 1 or tr.solvestat <> 1) 'transport', z.l;
abort$(abs(demand.m('n') - 0.225) > 1e-6 or abs(x.m('b','c') - 0.009) > 1e-6) 'marginals', demand.m, x.m;
dem('t') = 280;
solve tr using lp minimizing z;
abort$(abs(z.l - 166.305) > 1e-6) 'transport again', z.l;
solve tr using lp maximizing z;
abort$(abs(z.l - 189.21) > 1e-4) 'transport maximised', z.l;
