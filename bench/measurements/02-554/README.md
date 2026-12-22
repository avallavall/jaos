# 02-554: QPs whose optimum lies far out, by pivoting in doubled precision

TODO row J24 held twelve of 02-365's circulations that end `numerical_error`,
three of them after two walks that converge on a point the checker refuses. The
arcs' curvatures go down to 1e-11 and the flows up to 1e13.

## What was missing

`reference.py` solves such a model to 160 digits by principal pivoting. Rounded
to doubles, the optimum passes the checker on all three, with the rows at 7e-17
of their traffic and no dual violation. The least reduced cost on a pinned arc
is 58, so the active set is clear. The points exist; the arithmetic could not
reach them:

- The push adds a proximal term of 1e-6 to each column, a hundred thousand
  times the flattest curvature.
- Without it, an arc's flow is its price over 1e-11, and a price's last bit
  moves the flow by 0.1.
- In doubles the factor loses the groups of free arcs that only steep arcs tie
  to the rest.

## The change

`src/qppivot.c` runs when the barrier's walks end with no answer on a QP with a
diagonal `Q`, a curvature on every column that can move, and at most 200 rows.
It works in pairs of doubles. Every column starts free. A round solves the rows
with the pinned columns at their bounds and finds the variables on the wrong
side. All of them change at once while that keeps lowering their count, and one
at a time after ten rounds that do not, which is Murty's rule. Its point counts
only if the checker passes it; if not, the conic interior point runs as before.

## Readings

All twelve end optimal and checked, and agree with `reference.py` to the last
digits (`twelve.txt`). The dearest takes 769 rounds, 9.7e6 work units and 17 ms.

| 02-365's circulations | no answer before | now | work on the rest |
|---|---|---|---|
| 12 nodes, seeds 1 to 400 | 3 | 0 | 1.0000x |
| 12 nodes, seeds 1001 to 1800 | 8 | 0 | 1.0000x |
| 40 nodes, seeds 1001 to 1200 | 1 | 0 | 1.0000x |

`tests/test_qppivot.c` runs the pivoting alone on 500 random QPs with
inequality rows, in both senses, against the barrier's optimum.

    python3 -I reference.py MODEL.mps OUT
    python3 ../02-365/netqp_read.py BASE_JAOS NEW_JAOS DIR 12 30 1 400
