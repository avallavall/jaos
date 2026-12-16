\ Either value of z caps x, so the optimum is -7 at z = 0, though the
\ relaxation holds neither row and is unbounded.
Minimize
 obj: - x + z
Subject To
 c: z = 1 -> x <= 5
 d: z = 0 -> x <= 7
Bounds
 x >= 0
Binary
 z
End
