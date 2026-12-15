#!/usr/bin/env python3
"""Make PRM entries for a module's SWIs from its OSLib-style definition
(Sources/Lib/OSLib-upstream/riscos64/swi/<Module>.swi, written from the
module's SWI handler).

usage: python3 -I Doc/PRM/Tools/swi2md.py <file.swi> [<heading level>]

Writes Markdown to standard output: one entry for each SWI, with its number,
summary and the registers on entry and exit.  Copyright 2026 RISC OS
Developments Ltd; licensed under the Apache License, Version 2.0.
"""
import re, sys

src = open(sys.argv[1], encoding="utf-8", errors="replace").read()
level = int(sys.argv[2]) if len(sys.argv) > 2 else 4
src = re.sub(r"//[^\n]*", "", src)

def skip_ws(s, i):
    while i < len(s) and s[i] in " \t\r\n":
        i += 1
    return i

def balanced(s, i):
    """s[i] is '('; return the index after its matching ')'."""
    depth = 0
    instr = False
    while i < len(s):
        c = s[i]
        if instr:
            if c == '"':
                instr = False
        elif c == '"':
            instr = True
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return i + 1
        i += 1
    raise ValueError("unbalanced")

def split_top(s, sep=","):
    out, depth, instr, cur = [], 0, False, ""
    for c in s:
        if instr:
            cur += c
            if c == '"':
                instr = False
            continue
        if c == '"':
            instr = True
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        if c == sep and depth == 0:
            out.append(cur)
            cur = ""
        else:
            cur += c
    if cur.strip():
        out.append(cur)
    return out

def regs(block):
    rows = []
    for part in split_top(block):
        part = " ".join(part.split())
        if not part:
            continue
        m = re.match(r"(R\d+|FLAGS)\s*!?\s*(#|=|->|\|)\s*(.*)", part)
        if not m:
            continue
        reg, op, rest = m.groups()
        desc = ""
        d = re.search(r'"([^"]*)"', rest)
        if d:
            desc = d.group(1)
            rest = rest[:d.start()].strip()
        if op == "#":
            rows.append((reg, "", rest.rstrip(","), "value " + rest.rstrip(",")))
            continue
        tname = rest.split(":")
        typ = tname[0].strip().lstrip(".")
        name = tname[1].strip() if len(tname) > 1 else ""
        if op == "->":
            typ = "pointer to " + typ
        rows.append((reg, typ, name, desc))
    return rows

def table(kind, rows):
    out = []
    for reg, typ, name, desc in rows:
        meaning = desc if desc else name
        if typ:
            out.append(f"| {kind} | {reg} | {typ} | {meaning} |")
        else:
            out.append(f"| {kind} | {reg} | | {meaning} |")
    return out

i = 0
entries = []
pos = 0
while True:
    m = re.search(r"\bSWI\s+", src[pos:])
    if not m:
        break
    pos += m.end()
    # a list of Name = ( ... ) separated by commas, ended by ';'
    while True:
        pos = skip_ws(src, pos)
        n = re.match(r"([A-Za-z_][A-Za-z0-9_]*)\s*=\s*", src[pos:])
        if not n:
            break
        name = n.group(1)
        pos += n.end()
        if src[pos] != "(":
            break
        end = balanced(src, pos)
        body = src[pos + 1:end - 1]
        pos = end
        entries.append((name, body))
        pos = skip_ws(src, pos)
        if pos < len(src) and src[pos] == ",":
            pos += 1
            continue
        break

h = "#" * level
for name, body in entries:
    num = re.search(r"NUMBER\s+(0x[0-9A-Fa-f]+)(?:\s*,\s*(0x[0-9A-Fa-f]+))?\s*(\"[^\"]*\")?", body)
    number = num.group(1) if num else "?"
    reason = num.group(2) if num and num.group(2) else None
    summary = num.group(3).strip('"') if num and num.group(3) else ""
    ent = re.search(r"\bENTRY\s*\(", body)
    ext = re.search(r"\bEXIT\s*\(", body)
    rows = []
    if ent:
        s = ent.end() - 1
        rows += table("On entry", regs(body[s + 1:balanced(body, s) - 1]))
    if ext:
        s = ext.end() - 1
        rows += table("On exit", regs(body[s + 1:balanced(body, s) - 1]))
    nhex = "&" + number[2:].upper().lstrip("0") if number != "?" else "?"
    title = f"{h} {name} (SWI {nhex}" + (f", reason {int(reason, 16)}" if reason else "") + ")"
    print(title)
    print()
    if summary:
        print(f"*{summary}.*" if not summary.endswith(".") else f"*{summary}*")
        print()
    if rows:
        print("| | Register | Type | Meaning |")
        print("|---|---|---|---|")
        print("\n".join(rows))
    else:
        print("No registers are used.")
    print()
