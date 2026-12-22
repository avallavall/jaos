* minimise u over the exponential cone u >= v exp(w / v), with v = 1 and
* w = 2: the optimum is e^2, and the cone's dual is (1, e^2, -e^2).
NAME          GEXPCONE
ROWS
 N  obj
COLUMNS
    u         obj       1
    v         obj       0
    w         obj       0
RHS
BOUNDS
 FR bnd       u
 FX bnd       v         1
 FX bnd       w         2
CSECTION      K1        0.0       PEXP
    u
    v
    w
ENDATA
