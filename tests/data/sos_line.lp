\ x = y and SOS1 {x, y}, so both are 0, though the relaxation is
\ unbounded along x = y.
Minimize
 obj: - x - y
Subject To
 c: x - y = 0
Bounds
 x >= 0
 y >= 0
SOS
 s: S1:: x:1 y:2
End
