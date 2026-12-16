* Quadratic objectives and equations, with and without integer variables
option optcr = 0;
variable z, x, y; integer variable k; k.up = 5;
equation o1, r1, o2, r2, o3, r3;
o1.. z =e= sqr(x) + sqr(y) + x*y - 3*x;
r1.. x + y =g= 1;
model q1 /o1, r1/;
solve q1 using qcp minimizing z;
abort$(abs(z.l + 3) > 1e-5 or abs(x.l - 2) > 1e-4) 'quadratic objective', z.l, x.l, y.l;
o2.. z =e= x + 2*y;
r2.. sqr(x) + 2*sqr(y) + x*y =l= 4;
model q2 /o2, r2/;
solve q2 using qcp maximizing z;
abort$(abs(z.l - sqrt(64/7*1)) > 1e-4) 'quadratic equation', z.l, x.l, y.l;
o3.. z =e= x + k;
r3.. sqr(x) + sqr(k) =l= 10;
model q3 /o3, r3/;
solve q3 using miqcp maximizing z;
abort$(abs(z.l - (2 + sqrt(6))) > 1e-4) 'integers and a quadratic equation', z.l, x.l, k.l;
