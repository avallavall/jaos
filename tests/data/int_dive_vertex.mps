NAME f
OBJSENSE
    MAX
ROWS
 N obj
 L r0
 E r1
 L r2
 G r3
 L r4
COLUMNS
    M0 'MARKER' 'INTORG'
    x0 obj 3.0078125
    x0 r2 2.9609375
    x0 r3 6.953125
    x0 r4 1.0
    M0 'MARKER' 'INTEND'
    x1 obj -5.0
    x1 r1 -6.0
    x1 r3 -5.0
    M2 'MARKER' 'INTORG'
    x2 obj -1.0
    M2 'MARKER' 'INTEND'
    M3 'MARKER' 'INTORG'
    x3 obj -3.234375
    x3 r0 -0.671875
    x3 r1 1.109375
    x3 r2 -4.0
    x3 r4 4.0
    M3 'MARKER' 'INTEND'
    M4 'MARKER' 'INTORG'
    x4 obj 1.265625
    x4 r1 5.0
    x4 r3 5.0703125
    M4 'MARKER' 'INTEND'
    M5 'MARKER' 'INTORG'
    x5 obj -3.5234375
    x5 r0 6.0
    x5 r1 -6.671875
    M5 'MARKER' 'INTEND'
RHS
    rhs obj -6.09375
    rhs r0 -8.0
    rhs r1 -4.0
    rhs r2 -6.0
    rhs r3 -6.0
    rhs r4 -2.0
BOUNDS
 PL b x0
 PL b x1
 BV b x2
 LO b x3 -3
 UP b x3 5
 BV b x4
 LO b x5 -1
 UP b x5 1
INDICATORS
 IF r0 x2 0
 IF r4 x4 1
ENDATA
