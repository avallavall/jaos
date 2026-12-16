# JAOS under GAMS

`gams/gmsjaos.c` is a solver link: GAMS writes its model, runs `gmsjaos`, and
reads the answer back, marginals and basis included. It takes LP, RMIP, MIP,
QCP, RMIQCP and MIQCP models on Linux.

## Installing it

```
make gams
build/gams/gmsjaos --config > ~/.config/GAMS/gamsconfig.yaml
```

The second line writes the entry that tells GAMS about JAOS, with the path of
the program it came from. When the file already exists, add the `- jaos:`
block to its `solverConfig` instead. Then:

```
gams model.gms lp=jaos mip=jaos
```

or `option mip = jaos;` in the model.

The link needs no GAMS headers and no GAMS library at build time. It loads
`libjoatdclib64.so` from the GAMS system directory its control file names, and
works with any GAMS that has that library.

## What goes across

| GAMS | JAOS |
|---|---|
| `=e=`, `=g=`, `=l=`, `=n=` equations | rows |
| positive, negative, free variables | columns |
| binary, integer, semicont, semiint variables | the same kinds of column |
| SOS1 and SOS2 variables | SOS sets, with the weights GAMS gives |
| quadratic objective and equations | the quadratic objective and quadratic rows, convex only |
| `reslim` | the time limit |
| `nodlim` | the node limit |
| `optcr` | the MIP gap, relative to the best point; `optca` is not read |
| `cutoff` | the MIP cutoff |
| `threads` | the thread count |
| the basis of the last solve | the starting basis of an LP |
| `optfile` | `jaos.opt`, one `name value` per line, the names of `jaos options` |

`iterlim` is not read. An interrupt from GAMS Studio or Ctrl-C stops the solve
and keeps the best point of a MIP.

## What comes back

| JAOS | solver status | model status |
|---|---|---|
| optimal | 1 | 1, or 8 for a MIP whose bound is not its point |
| infeasible | 1 | 19 |
| unbounded | 1 | 18 |
| time limit | 3 | 8 with a point, 14 without |
| node or work limit | 4 | the same |
| interrupted | 8 | the same |
| a function that is neither linear nor quadratic, or not convex | 6 | 14 |
| numerical failure | 10 | 13 |

A MIP returns levels and no marginals. An LP or a convex QCP returns both, and
an LP its basis.

## Testing it

`make gams-test GAMS=/path/to/gams` solves the models of `tests/gams/` with
JAOS; each aborts when an answer is wrong. The `gamspy_base` package on PyPI
holds a GAMS with a demonstration licence that is enough for them.
