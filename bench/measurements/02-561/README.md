# 02-561: a presolve over the rationals for the exact tree

The two drayage models of MIPLIB 2017 had their optimum and no proof. Their
rows are `t_j >= t_i + a - M x_ij` with an `M` far larger than the bounds need,
and the exact tree worked on the file's rows: its root held 11,714 where the
optimum is 103,334. The floating-point tree closes them because the MIP
presolve lowers each `M` and finds the pairs of trips that exclude each other,
but nothing it does carries a proof.

The exact tree now does those steps itself before its cuts
(`docs/methods.md`). Each is a line of the proof: a moved side, a rounding of a
row, or `join`, a new kind of line in format 3 (`docs/format-support.md`). A
`join` states what a group of binaries that exclude each other forces on one
continuous column. Both checkers read it from the model alone.

| one thread, with the proof | before | now |
|---|---|---|
| `drayage-100-23` | no proof in 300 s | **1 node, 3.2 s** |
| `drayage-25-23`, decimal data | no proof in 300 s | **185 nodes, 111 s** |
| `drayage-25-23`, binary data | no proof in 300 s | **61 nodes, 92 s** |

`jaos check --proof` and `tools/proofcheck.py` accept all of them. The presolve
of `drayage-25-23` moves 3,445 sides, lowers 4,107 coefficients, adds 106 rows
of exclusions and leaves out 6,943 rows the bounds imply.

## What it took

- **The parts of a lowered coefficient.** Rounded up to parts of 2^-20 they
  left the root 4e-8 short of the optimum, and no node closed. They take the
  finest parts a double holds.
- **When to solve a node exactly.** A node 1e-6 from the incumbent was solved
  over the rationals, 0.2 s each, when one more branching closed it.
  `EXACT_MIP_CLOSE` is 1e-9.
- **When the cut rounds stop.** 02-552's rule for `qap10` stops them at a round
  dearer than the root when the root's program is a heavy one, and it read that
  from the incumbent's basis. On the drayage that basis is a bad start: 1e9
  work units and no end, against 0.6e8 and 1.0e8 from none. The rounds stopped
  after two, at 101,208.41 of 101,282.65. The rule now reads the start from
  none, 3.0e9 on `qap10`, whose proof does not change.
- **When to undo it.** On `bell5` it lowered nothing and moved 15 sides, and
  the tree went from 9,237 nodes past 170,000. A presolve that lowers no
  coefficient and finds no exclusion is taken back whole.

## A false cut, older than this change

Under `--exact-decimal` a column's own bound is read as a decimal and a bound
derived from rows as a double. When the two were the same double, the cut
separator took the column as fixed. They are not the same number, and a
rounding turned the 1e-16 between them into a false cut. On `egout` the exact
tree then refused its own proof, so no false answer came out. The error was
there before; only this presolve derives such bounds often enough to show it.
Now a column counts as fixed only when both its sides are read the same way.
`tests/data/exact_two_readings.lp` holds the smallest model.

## Checks

- `sewer.py`, small sewer networks with decimal data: 161 of 400 broke before
  that fix. 1,400 after it: none.
- `exactpack.py`, 02-542's `packfuzz.py` under `--exact`, half of it with
  decimal data: 1,000 models, no answer differs, and both checkers accept every
  proof.
- 02-539's `cutfuzz.py` and 02-556's `openfuzz.py`: no difference in 1,000.

MIPLIB 3 and 02-541's models of MIPLIB 2017 again, 300 s, three at a time,
decimal data, on a machine with other work on it:

| | proved before | now | proof nodes, sum | seconds, geometric |
|---|---|---|---|---|
| MIPLIB 3, 24 | 24 | 24 | 119,206 to 119,200 | 0.82x |
| MIPLIB 2017, the 24 both prove | 24 | 24 | 1,467,316 to 1,481,368 | 1.10x |

Same optimum on every one, and both checkers accept every proof. The two
columns ran one after the other, so their seconds say little: models whose tree
did not change by one node moved by up to 1.5x. `app1-1` is the one that gets
worse, 87 nodes to 173.

Two that proved before end at the limit with either program, in the
floating-point tree, before the exact one starts. `neos859080` is the one
02-551 lost and explains. `neos-860300` takes 28,159 nodes and 267 s there
(`02-551/solved41.txt`) where it took 3,103 and 44 s in `02-542/`. With the two
drayage models in and these two out the count stays at 27 of 33. The other four
were not read again: `neos8`, `ns1116954`, `cod105` and `neos5`.
