\ The optimum is 9 at x0 = 6 with every other column at 0. The column x4 is
\ semi-continuous and a member of SOS1, and a branch on the set holds it at 0.
Maximize
 obj: 1.5 x0 - 3 x1 + x2 + 2.546875 x3 - 6 x4
Subject To
 r0: x1 = 0 -> 5.7 x2 + 2.7 x3 + 0.3 x4 <= 4
 r1: x1 = 0 -> 4 x2 + 0.5 x3 + 1.7734375 x4 >= -12
Bounds
 -1 <= x0 <= 6
 0 <= x1 <= 1
 -3 <= x2 <= 4
 0 <= x3 <= 1.5
 1 <= x4 <= 5
General
 x0
 x1
 x2
Semi-continuous
 x4
SOS
 s1: S2:: x0:1 x1:2 x4:3 x2:4 x3:5
 s2: S1:: x0:1 x2:2 x1:3
End
