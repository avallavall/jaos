NAME f
OBJSENSE
    MIN
ROWS
 N obj
 E r0
 G r1
 G r2
COLUMNS
    M0 'MARKER' 'INTORG'
    x0 obj -3.6640625
    x0 r0 5.0
    M0 'MARKER' 'INTEND'
    M1 'MARKER' 'INTORG'
    x1 obj -7.1328125
    x1 r0 -5.0
    x1 r1 -3.765625
    M1 'MARKER' 'INTEND'
    x2 obj -4.0
    x2 r0 6.0
    x2 r2 -4.0
    M3 'MARKER' 'INTORG'
    x3 obj 6.0
    x3 r0 4.0
    x3 r2 3.0
    M3 'MARKER' 'INTEND'
    M4 'MARKER' 'INTORG'
    x4 obj 1.0
    x4 r0 4.0
    x4 r2 7.0625
    M4 'MARKER' 'INTEND'
    M5 'MARKER' 'INTORG'
    x5 obj -7.6796875
    x5 r0 -3.0
    x5 r1 3.0
    x5 r2 -7.78125
    M5 'MARKER' 'INTEND'
RHS
    rhs r0 -8.0
    rhs r1 10.0
    rhs r2 6.0
BOUNDS
 BV b x0
 PL b x1
 FR b x2
 PL b x3
 LO b x4 -1
 UP b x4 4
 PL b x5
SOS
 S2 s s0
    x5 1
    x3 2
    x4 3
 S1 s s1
    x0 1
    x3 2
    x1 3
    x5 4
ENDATA
