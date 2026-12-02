#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Checks two things docs-check.sh cannot read with grep.

The value each row of docs/tolerances.md and docs/work-units.md gives a
constant is the value src/ gives it, where both read as numbers or as on
and off. The prototype docs/api.md prints for a function is the one
include/jaos.h declares. Run from the repository root; exits 1 on any
disagreement.
"""
import glob
import io
import re
import sys


def read(path):
    return io.open(path, encoding="utf-8", errors="replace").read()


def number(text):
    t = text.strip().strip("`").replace(",", "")
    t = re.sub(r"\b(?:U?INT(?:32|64)_C)\(([^)]*)\)", r"\1", t)
    t = re.sub(r"^\((?:u?int(?:32|64)_t|double|int)\)", "", t)
    if re.fullmatch(r"[0-9.]+\^-?[0-9]+", t):
        t = t.replace("^", "**")
    if re.fullmatch(r"0x[0-9a-fA-F.]+p[-+]?[0-9]+", t):
        return float.fromhex(t)
    if not re.fullmatch(r"[-+*/() 0-9.eE<]+", t):
        return None
    try:
        return float(eval(t, {"__builtins__": {}}))
    except Exception:
        return None


def constants():
    code, defines = {}, {}
    for path in sorted(glob.glob("src/*.c") + glob.glob("src/*.h")):
        s = read(path)
        for m in re.finditer(
                r"^[ \t]*(?:static )?constexpr[ \t]+[a-z0-9_ \t]+?[ \t]+"
                r"([A-Z][A-Z0-9_]*)[ \t]*=[ \t]*([^;]+);", s, re.M):
            code.setdefault(m.group(1), m.group(2).strip())
        for m in re.finditer(
                r"^[ \t]*#[ \t]*define[ \t]+([A-Z][A-Z0-9_]*)[ \t]+"
                r"([^\n(][^\n]*)$", s, re.M):
            defines[m.group(1)] = m.group(2).strip()
    for name in list(code):
        v = code[name]
        for _ in range(3):
            v = defines.get(v, code.get(v, v))
        code[name] = v
    for name, v in defines.items():
        code.setdefault(re.sub(r"^JAOS_", "", name), v)
    return code


def check_values(code):
    bad = 0
    words = {"true": "on", "false": "off", "1": "on", "0": "off"}
    for doc in ("docs/tolerances.md", "docs/work-units.md"):
        for line in read(doc).split("\n"):
            m = re.match(r"^\| `([A-Z][A-Z0-9_]*)` \| ([^|]*) \|", line)
            if not m or m.group(1) not in code:
                continue
            name, said = m.group(1), m.group(2).strip()
            has = code[name]
            if said in ("on", "off"):
                if words.get(has, has) != said:
                    print("docs-values: %s gives %s as %s and src/ has %s"
                          % (doc, name, said, has))
                    bad = 1
                continue
            a, b = number(said.split(" ")[0]), number(has)
            if a is None or b is None:
                continue
            if abs(a - b) > 1e-12 * max(abs(a), abs(b)):
                print("docs-values: %s gives %s as %s and src/ has %s"
                      % (doc, name, said, has))
                bad = 1
    return bad


def squeeze(text):
    t = re.sub(r"\b(?:JAOS_NODISCARD|JAOS_API)\b", "", text)
    t = re.sub(r"\s+", " ", t).strip()
    t = t.replace("( ", "(").replace(" )", ")")
    return t.replace("* ", "*").replace(" *", "*")


def check_prototypes():
    header = re.sub(r"/\*.*?\*/", "", read("include/jaos.h"), flags=re.S)
    declared = {}
    for m in re.finditer(
            r"((?:const\s+)?[a-z_0-9]+(?:\s+[a-z_0-9]+)?\s*\**)\s*"
            r"(jaos_[a-z0-9_]+)\s*\(([^;{]*?)\)\s*;", header):
        ret, fn, args = m.groups()
        if ret.strip() in ("return", "typedef"):
            continue
        declared[fn] = squeeze("%s %s(%s)" % (ret, fn, args))
    api = read("docs/api.md")
    printed = {}
    for m in re.finditer(
            r"`([a-z_0-9 ]+\**\s*\**(jaos_[a-z0-9_]+)\([^`]*\))`\\?\n", api):
        printed[m.group(2)] = m.group(1)
    for block in re.findall(r"```c\n(.*?)```", api, re.S):
        for piece in block.split(";"):
            m = re.search(
                r"([a-z_0-9 ]+\**\s*\**(jaos_[a-z0-9_]+)\s*\(.*\))",
                piece, re.S)
            if m:
                printed[m.group(2)] = m.group(1)
    bad = 0
    for fn in sorted(declared):
        if fn in printed and squeeze(printed[fn]) != declared[fn]:
            print("docs-values: docs/api.md prints %s as\n    %s\n"
                  "  and include/jaos.h declares\n    %s"
                  % (fn, squeeze(printed[fn]), declared[fn]))
            bad = 1
    return bad


sys.exit(check_values(constants()) | check_prototypes())
