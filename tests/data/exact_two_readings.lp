\ Two nodes of a sewer: x1 has a lower bound read in decimal and an upper one derived in binary.
Minimize
 obj: 0.027 x0 + 8.7 y0_0 + 3.7 y0_1 + 8.7 y0_2 + 0.002 x1 + 6.0 y1_0 + 7.5 y1_1 + 5.7 y1_2
Subject To
 n0: x0 - f0 - x1 = 0
 u0_0: z0_0 - 41.05 y0_0 <= 0
 u0_1: z0_1 - 350.25 y0_1 <= 0
 u0_2: z0_2 - 350.25 y0_2 <= 0
 s0: x0 - z0_0 - z0_1 - z0_2 = 0
 n1: x1 - f1 = 0
 u1_0: z1_0 - 117.04 y1_0 <= 0
 u1_1: z1_1 - 350.25 y1_1 <= 0
 u1_2: z1_2 - 350.25 y1_2 <= 0
 s1: x1 - z1_0 - z1_1 - z1_2 = 0
Bounds
 f0 = 1.43
 f1 = 1.36
Binary
 y0_0 y0_1 y0_2 y1_0 y1_1 y1_2
End
