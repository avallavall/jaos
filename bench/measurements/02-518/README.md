# 02-518: the feasibility jump keeps what it computed for a column

J36. Of 02-516's 17 instances that stayed at the root at 300 s, 02-517
leaves ten (`list10.txt`). This folder splits their roots by piece, and
stops the feasibility jump from computing the same jump twice.

## The ten roots by piece

`root10.sh` runs 02-514's split build on them with one node and 1200 s,
three at a time; `root10-read.txt` holds the seconds. All ten end their
root, in 315 to 590 s. Strong branching takes 1 to 28 s on eight of them,
84 s on `k1mushroom` and 129 s on `neos-3402294-bobin`. The jump is the
largest piece on four, `rd-rplusc-21` (214 s of 331), `ex9` (171 of 422),
`radiationm40-10-02` (130 of 425) and `triptim1` (97 of 410), and 49 to
109 s on four more.

## The change

A step of the jump draws 25 violated rows and computes, for each of their
columns, the best value and its score. Both follow from the activities and
weights of the column's rows alone. `fj_for_point` now keeps, per column,
the value, the score, the work it charged and the step it was computed at,
and per row the step it last changed at. A column none of whose rows
changed since gives what it kept, and charges the same work, so the moves,
the work and the tree are the same and only the seconds change.

`jumplog.py TREE count` counts the repeats on the code before
(`jumpcount.txt`): 0.12 of the evaluations on `ex9`, 0.23 and 0.27 on
`bab6`, 0.20 and 0.002 on `neos-4413714-turia`.

On `neos-4413714-turia`'s second start 0.97 of the steps find no move and
raise the weight of every violated row. No column kept from before such a
step stands: a column is looked at because one of its rows is violated
now, and that row either had its weight raised then or changed after. One
comparison with the step of the last raise tells it, with no walk of the
column. Without it that instance reads 104.7 s against 95.0 before
(`jumprows5.txt`); with it, 86.2 against 84.3 (`jumpbump.txt`).

Two more changes to the same loop, with the same results: a row's bounds,
activity, weight and tolerance sit in one struct, and the costs of a
column at its value and at the two roundings come from one walk and not
four. `jumpparts.txt`, seconds of the jumps:

| instance | without the struct | without the single walk | both |
|---|---|---|---|
| splice1k1 | 19.51 | 20.82 | 18.91 |
| physiciansched6-2 | 9.78 | 9.84 | 9.54 |
| atlanta-ip | 6.82 | 6.93 | 6.46 |
| neos-2987310-joes | 3.39 | 3.17 | 2.81 |
| mzzv11 | 2.17 | 2.36 | 2.18 |

The legs `cache`, `cbump` and `nofuse` of these files were copies edited
by hand, and are not kept.

## The jump alone

`jumprun.sh` runs HEAD against the change on 18 instances, the root ended
after the jumps (`jumpfinal.txt`). Both starts summed; the violated rows
left, the operations and the steps agree on every jump. `l152lav`,
`misc07` and `bell5` take 0.02 s or less in both.

| instance | before, s | after, s | |
|---|---|---|---|
| atlanta-ip | 30.1 | 6.5 | 4.60x |
| mzzv11 | 7.8 | 2.0 | 3.90x |
| physiciansched6-2 | 35.1 | 9.1 | 3.87x |
| neos-2987310-joes | 6.4 | 2.6 | 2.43x |
| rd-rplusc-21 | 190.3 | 103.5 | 1.84x |
| uccase9 | 94.9 | 54.9 | 1.73x |
| triptim1 | 77.9 | 49.7 | 1.57x |
| neos-3988577-wolgan | 37.6 | 25.2 | 1.50x |
| splice1k1 | 26.8 | 19.8 | 1.35x |
| k1mushroom | 15.8 | 11.8 | 1.35x |
| bab6 | 88.8 | 73.5 | 1.21x |
| snp-02-004-104 | 35.3 | 30.2 | 1.17x |
| ex9 | 128.7 | 112.7 | 1.14x |
| radiationm40-10-02 | 118.8 | 104.4 | 1.14x |
| neos-4413714-turia | 83.7 | 84.0 | 1.00x |

## At 300 s

`pair.sh`, HEAD against the change, three solves at once, on 02-516's 17
(`pair17-record.txt`) and 02-491's 20 (`pair20-record.txt`).

`rd-rplusc-21` leaves the root and reaches 8 nodes, and
`neos-3988577-wolgan` reaches 2. Nine of the 17 now leave it. Eight stay:
`ex9`, `triptim1`, `uccase9`, `radiationm40-10-02`, `snp-02-004-104`,
`k1mushroom`, `neos-4413714-turia` and `neos-3402294-bobin`. In the same
300 s `square41` does 1.36x the work, `rd-rplusc-21` 1.33x, `triptim1` and
`uccase9` 1.24x, and none of the 17 less.

Of the 20, the 19 that HEAD solves are solved with the same nodes,
objective and work. `swath1` is open in both legs.

## Gates

`make test`, `make sanitize` and `make python-test` pass. `make netlib
netlib-infeas J=12`, `make netlib-kennington J=2` and `make miplib J=2`
read 0 regressed and 0 at other nodes, and `make miplib2017` writes the
same `bench/results/miplib2017.txt`.
