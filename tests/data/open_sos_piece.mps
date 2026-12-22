NAME f
OBJSENSE
    MIN
ROWS
 N obj
 E r0
 E r1
 G r2
COLUMNS
    M0 'MARKER' 'INTORG'
    x0 obj 4.0
    x0 r0 7.40625
    x0 r1 -1.0
    M0 'MARKER' 'INTEND'
    M1 'MARKER' 'INTORG'
    x1 obj 1.0
    x1 r1 -4.1171875
    M1 'MARKER' 'INTEND'
    M2 'MARKER' 'INTORG'
    x2 obj -2.2265625
    x2 r0 -5.75
    x2 r1 4.0
    x2 r2 6.0
    M2 'MARKER' 'INTEND'
    M3 'MARKER' 'INTORG'
    x3 obj 5.3359375
    x3 r0 -2.0
    x3 r1 4.0
    x3 r2 1.8046875
    M3 'MARKER' 'INTEND'
    M4 'MARKER' 'INTORG'
    x4 obj 5.90625
    x4 r0 6.09375
    x4 r2 2.0
    M4 'MARKER' 'INTEND'
    x5 obj -2.0
    x5 r0 -1.0
    x5 r1 -3.578125
    M6 'MARKER' 'INTORG'
    x6 obj -5.5
    x6 r0 1.0
    x6 r1 2.1875
    M6 'MARKER' 'INTEND'
RHS
    rhs r0 0.0
    rhs r1 8.0
    rhs r2 0.0
BOUNDS
 LO b x0 -3
 UP b x0 5
 MI b x1
 UP b x1 8
 PL b x2
 PL b x3
 PL b x4
 PL b x5
 UP b x6 5
SOS
 S2 s s0
    x6 1
    x5 2
    x1 3
    x0 4
 S2 s s1
    x6 1
    x1 2
    x5 3
    x2 4
ENDATA
