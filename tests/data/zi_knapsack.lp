\ The two knapsack rows of tests/test_mip.c's ZI test (knapsack_rows(2, 15, 3)):
\ fifteen general integers in small boxes. ZI rounding finds the optimum, -767,
\ at node 2.
Minimize
 COST: -66 C1 - 10 C2 - 34 C3 - 39 C4 - 44 C5 - 42 C6 - 64 C7 - 28 C8 - 40 C9
    - 42 C10 - 49 C11 - 41 C12 - 49 C13 - 38 C14 - 38 C15
Subject To
 R1: 21 C1 + 2 C2 + 28 C3 + 13 C4 + 19 C5 + 12 C6 + 26 C7 + 7 C8 + 2 C9 + 15 C10
    + 27 C11 + 10 C12 + 17 C13 + 27 C14 + 2 C15 <= 264
 R2: 29 C1 + 4 C2 + 3 C3 + 22 C4 + 14 C5 + 15 C6 + 20 C7 + 11 C8 + 30 C9
    + 24 C10 + 3 C11 + 17 C12 + 18 C13 + 5 C14 + 21 C15 <= 245
Bounds
 0 <= C1 <= 4
 0 <= C2 <= 2
 0 <= C3 <= 6
 0 <= C4 <= 2
 0 <= C5 <= 1
 0 <= C6 <= 1
 0 <= C7 <= 4
 0 <= C8 <= 4
 0 <= C9 <= 4
 0 <= C10 <= 4
 0 <= C11 <= 5
 0 <= C12 <= 3
 0 <= C13 <= 5
 0 <= C14 <= 1
 0 <= C15 <= 1
General
 C1
 C2
 C3
 C4
 C5
 C6
 C7
 C8
 C9
 C10
 C11
 C12
 C13
 C14
 C15
End
