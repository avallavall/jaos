# 02-526: the exact LP solves its large blocks by lifting

J19, after 02-485: `d2q06c`, `pilot` and `pilot87` stopped on the work budget
of a dense fraction-free elimination after 370 to 450 seconds, and `dfl001`
took 36 minutes, most of it sweeping a table of 3129 rows once for every solve
of every exact pivot.

## The change

A block of 24 rows or more is factored once modulo 2^61 - 1 and solved by
Dixon's lifting (`src/dixon.c`, `docs/methods.md`), and the same factors serve
every solve of one basis. With the blocks fast, the time was in the sums: a
profile of `maros-r7` had 94 of 100 seconds in greatest common divisors, one
for each term of each residual and reduced cost. Those sums now keep a common
denominator and reduce once, in the solve and in the proof checker.

`jaos_set_exact_limbs` (`--opt exact_limbs=N`) sets the largest number at run
time. It was a compile-time constant.

The proof reader took lines of at most 4096 bytes, so the proof of a model
whose numbers pass that many digits did not read back (`pilot87`'s reach
10,367). It now reads the file whole. Its comparisons also gave "equal" when a
product outgrew the budget, which could only pass a broken proof; they now end
the check.

## The 94 of Netlib

`read.sh` with `--exact --exact-decimal`, one at a time (`netlib.txt`, and
`netlib-before.txt` with the tool of 02-525 and 300 seconds each, while other
jobs shared the machine):

| | proved | seconds in all |
|---|---|---|
| before | 89 in 300 s each | 2097 |
| after | 94 | 47 |

The 89 give the same exact objective, digit for digit. The five that did not
end before:

| model | largest block | before (02-485) | after |
|---|---|---|---|
| `pilot-ja` | 544 | 730.9 s | 0.5 s |
| `pilot` | 1103 | work budget, 433.6 s | 2.8 s |
| `d2q06c` | 892 | work budget, 449.6 s | 2.3 s |
| `dfl001` | 3129 | 2177.2 s | 6.9 s |
| `pilot87` | 1487 | work budget, 371.7 s | 14.8 s |

`dfl001`'s 6.9 seconds are 6.5 of floating-point solve and 0.3 of proof, with
its exact pivots. `maros-r7` is the longest proof of the rest, 11.6 seconds
where it took 195.9: its block has 104 rows, and its time is in the fractions
of its long triangular part.

`tests/test_dixon.c` solves random systems both ways, with entries up to 200
bits and right sides up to 2000, and checks each answer over the integers.

