# SPDX-License-Identifier: Apache-2.0
import gzip


def tokens(path):
    opener = gzip.open if path.endswith(".gz") else open
    with opener(path, "rt") as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if line:
                yield line.split()


def read_cbf(path):
    it = tokens(path)
    cbf = {"sense": "MIN", "var": [], "con": [], "int": [], "obja": [],
           "objb": 0.0, "a": [], "b": []}
    for t in it:
        key = t[0]
        if key == "OBJSENSE":
            cbf["sense"] = next(it)[0]
        elif key in ("VAR", "CON"):
            _, k = map(int, next(it))
            cbf[key.lower()] = [(d[0], int(d[1])) for d in (next(it) for _ in range(k))]
        elif key == "INT":
            n = int(next(it)[0])
            cbf["int"] = [int(next(it)[0]) for _ in range(n)]
        elif key == "OBJACOORD":
            n = int(next(it)[0])
            cbf["obja"] = [(int(r[0]), float(r[1])) for r in (next(it) for _ in range(n))]
        elif key == "OBJBCOORD":
            cbf["objb"] = float(next(it)[0])
        elif key == "ACOORD":
            n = int(next(it)[0])
            cbf["a"] = [(int(r[0]), int(r[1]), float(r[2])) for r in (next(it) for _ in range(n))]
        elif key == "BCOORD":
            n = int(next(it)[0])
            cbf["b"] = [(int(r[0]), float(r[1])) for r in (next(it) for _ in range(n))]
        elif key == "VER":
            next(it)
        else:
            raise ValueError(f"CBF section {key} is not read here")
    return cbf
