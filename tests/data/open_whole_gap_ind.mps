NAME f
OBJSENSE
    MIN
ROWS
 N obj
 G r0
 E r1
 L r2
COLUMNS
    M0 'MARKER' 'INTORG'
    x0 obj 3.765625
    M0 'MARKER' 'INTEND'
    M1 'MARKER' 'INTORG'
    x1 obj -6.53125
    x1 r0 -4.0
    x1 r1 -4.0
    M1 'MARKER' 'INTEND'
    M2 'MARKER' 'INTORG'
    x2 obj -5.0
    x2 r0 4.0
    x2 r1 -2.0
    x2 r2 5.0
    M2 'MARKER' 'INTEND'
    M3 'MARKER' 'INTORG'
    x3 obj -3.0
    x3 r1 4.0
    x3 r2 7.671875
    M3 'MARKER' 'INTEND'
    M4 'MARKER' 'INTORG'
    x4 obj 1.0
    x4 r0 0.265625
    x4 r1 6.0
    M4 'MARKER' 'INTEND'
    M5 'MARKER' 'INTORG'
    x5 obj 6.0
    x5 r2 -7.6640625
    M5 'MARKER' 'INTEND'
    M6 'MARKER' 'INTORG'
    x6 obj 3.2109375
    x6 r0 6.0
    x6 r1 -4.0625
    M6 'MARKER' 'INTEND'
RHS
    rhs r0 -2.0
    rhs r1 3.390625
    rhs r2 -2.0
BOUNDS
 BV b x0
 BV b x1
 LO b x2 -1
 UP b x2 5
 MI b x3
 UP b x3 4
 PL b x4
 MI b x5
 UP b x5 7
 PL b x6
INDICATORS
 IF r0 x0 0
 IF r2 x0 0
ENDATA
