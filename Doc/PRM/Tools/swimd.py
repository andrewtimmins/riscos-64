#!/usr/bin/env python3
"""Make the PRM's kernel SWI entries (Doc/PRM/1-Kernel chapters 11 and 12, and the
table chapter 10 is made from) from Sources/Kernel/SWIs, the swigen input.

usage: python3 -I Doc/PRM/Tools/swimd.py <tree> <11-SWIs-New.md> <12-SWIs-Existing.md> <table.md>

Each chapter's introduction (the text before its first "### " entry) is kept from the
file being replaced, so only the entries are regenerated.  Copyright 2026 RISC OS
Developments Ltd; licensed under the Apache License, Version 2.0.
"""
import os, re, sys

tree, out_new, out_old, out_tab = sys.argv[1:5]
src = os.path.join(tree, "Sources/Kernel/SWIs")
cdir = os.path.join(tree, "Sources/Kernel/c")

# Index of handlers: swi_xxx( defined in c/*
handlers = {}
for f in sorted(os.listdir(cdir)):
    if f.startswith("test"):
        continue
    with open(os.path.join(cdir, f), errors="replace") as fh:
        for line in fh:
            m = re.match(r"(?:const\s+)?os_error_t\s*\*\s*(swi_[a-z0-9_]+)\s*\(\s*swi_t", line)
            if m:
                handlers.setdefault(m.group(1).replace("_", ""), []).append(f)

swis, withdrawn, planned = [], [], []
cur = reason = None
section_notes = []

def add_text(target, key, text):
    target.setdefault(key, []).append(text)

with open(src) as fh:
    for raw in fh:
        line = raw.rstrip("\n")
        s = line.split("#", 1)[0].rstrip() if not line.lstrip().startswith(("note", "summary")) else line.rstrip()
        if not s.strip():
            continue
        st = s.strip()
        word = st.split()[0]
        rest = st[len(word):].strip()
        indent = len(s) - len(s.lstrip())
        if word == "swi":
            num, name = rest.split()[:2]
            cur = {"num": num, "name": name, "reasons": [], "in": [], "out": [], "note": [], "error": [],
                   "summary": [], "safety": "", "interrupts": "", "range": None, "handler": None,
                   "dispatcher": False, "reasonreg": None}
            swis.append(cur); reason = None
        elif word == "withdrawn":
            num, name, why = rest.split(None, 2)
            withdrawn.append((num, name, why)); cur = None; reason = None
        elif word == "planned":
            num, name = rest.split()[:2]
            planned.append((num, name)); cur = None; reason = None
        elif cur is None:
            continue
        elif word == "reason":
            parts = rest.split(None, 4)
            reason = {"num": parts[0], "name": parts[1], "safety": parts[2], "interrupts": parts[3],
                      "summary": parts[4] if len(parts) > 4 else "", "in": [], "out": [], "note": [], "error": []}
            cur["reasons"].append(reason)
        elif word in ("in", "out"):
            p = rest.split(None, 2)
            reg, width = p[0], p[1]
            text = p[2] if len(p) > 2 else ""
            text = re.sub(r"^\{[^}]*\}\s*", "", text)
            (reason or cur)[word].append((reg, width, text))
        elif word == "note":
            (reason or cur)["note"].append(rest)
        elif word == "error":
            p = rest.split(None, 2)
            num, ename = p[0], p[1]
            text = p[2] if len(p) > 2 else ""
            errno = ""
            m = re.match(r"(E[A-Z0-9]+)\s+(.*)", text)
            if m:
                errno, text = m.group(1), m.group(2)
            (reason or cur)["error"].append((num, ename, errno, text))
        elif word == "summary":
            cur["summary"].append(rest)
        elif word == "safety":
            cur["safety"] = rest
        elif word == "interrupts":
            cur["interrupts"] = rest
        elif word == "range":
            cur["range"] = int(rest, 0)
        elif word == "handler":
            cur["handler"] = rest
        elif word == "dispatcher":
            cur["dispatcher"] = True
        elif word == "reasons":
            cur["reasonreg"] = rest
        # c, cdecl: OSLib names, not documented here

def h(num):
    return int(num.replace("&", ""), 16)

def snake_key(name):
    return ("swi" + name).lower()

def source_of(sw):
    if sw["dispatcher"]:
        return "Sources/Kernel/c/swi (the dispatcher's own)"
    key = ("swi" + (sw["handler"] or sw["name"])).lower().replace("_", "")
    if sw["handler"]:
        key = sw["handler"].replace("_", "").lower()
    files = handlers.get(key)
    if not files and sw["name"].startswith("Convert"):
        return "Sources/Kernel/c/convert (one routine and a table, made by a macro)"
    if not files:
        return None
    return ", ".join("Sources/Kernel/c/" + f for f in files)

SAFETY = {
    "SAFE": "SAFE: runs without the RISC OS lock, and may run on several CPUs at once",
    "UNSAFE": "UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once",
    "PER-RESOURCE": "PER-RESOURCE: the dispatcher takes the RISC OS lock (Sources/Kernel/c/swi treats every level below SAFE alike)",
    "PRIMARY": "PRIMARY: the dispatcher takes the RISC OS lock; it is not confined to the boot CPU (Sources/Kernel/c/swi treats every level below SAFE alike)",
}
INTS = {"off": "interrupts off on the calling CPU while it runs",
        "caller": "interrupts as the caller had them",
        "on": "interrupts on while it runs"}

def esc(t):
    return t.replace("|", "\\|").replace("<", "&lt;").replace(">", "&gt;")

def regtable(ins, outs):
    lines = []
    if ins or outs:
        lines.append("| | Register | Width | Meaning |")
        lines.append("|---|---|---|---|")
        for reg, w, t in ins:
            lines.append(f"| On entry | {reg} (X{reg[1:]}) | {w} | {esc(t)} |")
        for reg, w, t in outs:
            lines.append(f"| On exit | {reg} (X{reg[1:]}) | {w} | {esc(t)} |")
    return lines

def errtable(errs):
    if not errs:
        return []
    out = ["| Error | Name | errno | Message |", "|---|---|---|---|"]
    for num, name, errno, text in errs:
        out.append(f"| {num} | {name} | {errno or '-'} | {esc(text)} |")
    return out

def para(notes):
    # notes are wrapped lines of prose; join into paragraphs
    text = " ".join(n.strip() for n in notes)
    text = re.sub(r",? and (?:this )?needs registering with RISC OS Open(?: as it does)?", "", text)
    text = re.sub(r"\s*This bit is unallocated[^.]*\.[^.]*RISC OS Open\.", "", text)
    return esc(text)

CALLER_ERRS = ("NotProgram", "NotPrivileged", "NotModule", "TimerNotProgram", "WorkerNotModule")

def callers(sw):
    msgs = []
    for e in sw["error"] + [e for r in sw["reasons"] for e in r["error"]]:
        if e[1] in CALLER_ERRS:
            msgs.append(f"{e[1]} ({e[0]}): \"{esc(e[3])}\"")
    return sorted(set(msgs))

def title(sw):
    n = h(sw["num"])
    if sw["range"]:
        return f"OS_{sw['name']} (SWI &{n:X} to &{n + sw['range'] - 1:X})"
    return f"OS_{sw['name']} (SWI &{n:02X})"

def anchor(sw):
    return "os_" + sw["name"].lower()

def entry(sw, status):
    L = [f"### {title(sw)}", ""]
    L.append(f"*{esc(' '.join(sw['summary']))}*")
    L.append("")
    L.append(f"**Status:** {status}")
    L.append("")
    L.append(f"**Safety:** {SAFETY.get(sw['safety'], sw['safety'])}; {INTS.get(sw['interrupts'], sw['interrupts'])}.")
    if sw["reasons"]:
        L.append("Each reason has its own level, given in its heading.")
    L.append("")
    c = callers(sw)
    if c:
        L.append("**Callers:** restricted; a caller of the wrong kind gets " + "; ".join(c) + ".")
        L.append("")
    if sw["in"] or sw["out"]:
        L += regtable(sw["in"], sw["out"])
        L.append("")
    elif not sw["reasons"]:
        L.append("No registers are read or written; all are preserved.")
        L.append("")
    if sw["note"]:
        L.append(para(sw["note"]))
        L.append("")
    if sw["error"]:
        L.append("**Errors:**")
        L.append("")
        L += errtable(sw["error"])
        L.append("")
    if sw["reasons"]:
        L.append(f"**Reason codes** (in {sw['reasonreg']}):")
        L.append("")
        L.append("| Reason | Name | Safety | Interrupts | Summary |")
        L.append("|---|---|---|---|---|")
        for r in sw["reasons"]:
            L.append(f"| {r['num']} | {r['name']} | {r['safety']} | {r['interrupts']} | {esc(r['summary'])} |")
        L.append("")
        for r in sw["reasons"]:
            L.append(f"#### OS_{sw['name']} {r['num']}: {r['name']}")
            L.append("")
            L.append(f"*{esc(r['summary'])}* {r['safety']}; {INTS.get(r['interrupts'], r['interrupts'])}.")
            L.append("")
            ins = [(sw["reasonreg"].split()[0], "uint32", f"{r['num']}")] + r["in"]
            L += regtable(ins, r["out"])
            L.append("")
            if r["note"]:
                L.append(para(r["note"]))
                L.append("")
            if r["error"]:
                L += errtable(r["error"])
                L.append("")
    s = source_of(sw)
    L.append(f"**Source:** Sources/Kernel/SWIs (definition); " + (s if s else "handler not found by name in Sources/Kernel/c (a vector or module claims it; see the notes)") + ".")
    L.append("")
    return L

CHANGE_WORDS = re.compile(r"Not yet|not yet|RiscOS-64|here |here,|here\.|instead|refus|[Oo]nly a module|EL0|EL1|thread|CPU|RISC OS lock|translator|32-bit code|withdrawn|is not|does not|no longer|cannot|64-bit|widen|bit 31 of R0|VduV|Passed to|8 bytes|64 bits|OS_VM")
FORCE_CHANGED = {"IntOff", "EnterOS", "Hardware", "ReleaseDeviceVector"}

def status_of(sw):
    n = h(sw["num"])
    if 0x80 <= n <= 0xBF:
        return "new"
    text = " ".join(sw["note"] + [x for r in sw["reasons"] for x in r["note"]])
    if sw["name"] in FORCE_CHANGED or CHANGE_WORDS.search(text) or sw["reasons"] and any(r["note"] for r in sw["reasons"]):
        return "changed"
    return "same"

STATUS_TEXT = {
    "new": "New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).",
    "changed": "Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).",
    "same": "As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.",
}

new = [s for s in swis if status_of(s) == "new"]
old = [s for s in swis if status_of(s) != "new"]
new.sort(key=lambda s: h(s["num"]))
old.sort(key=lambda s: h(s["num"]))

def intro_of(path):
    """The hand-written introduction of an existing chapter: after the generated note,
    before the first entry."""
    if not os.path.exists(path):
        return ""
    text = open(path).read()
    start = text.find("-->\n\n")
    end = text.find("\n### ")
    if start < 0 or end < 0:
        return ""
    return text[start + 5:end + 1]

def write(path, header, items):
    with open(path, "w") as f:
        f.write(header)
        for sw in items:
            f.write("\n".join(entry(sw, STATUS_TEXT[status_of(sw)])) + "\n")

gen_note = ("<!-- Generated from Sources/Kernel/SWIs by Doc/PRM/Tools/swimd.py, then checked by hand. "
            "Regenerate rather than edit the entries. -->\n\n")

write(out_new, "# 11. SWI reference: SWIs new in RiscOS-64\n\n" + gen_note +
      intro_of(out_new), new)
write(out_old, "# 12. SWI reference: RISC OS SWIs as RiscOS-64 has them\n\n" + gen_note +
      intro_of(out_old), old)

with open(out_tab, "w") as f:
    f.write("| SWI | Name | Status | Safety | Interrupts | Source |\n|---|---|---|---|---|---|\n")
    for sw in sorted(swis, key=lambda s: h(s["num"])):
        st = status_of(sw)
        file = "12-SWIs-Existing.md" if st != "new" else "11-SWIs-New.md"
        link = f"[OS_{sw['name']}]({file}#{re.sub(r'[^a-z0-9 _-]', '', title(sw).lower()).replace(' ', '-')})"
        src_ = source_of(sw) or "vector / module"
        src_ = src_.replace("Sources/Kernel/c/", "c/")
        rng = f"&{h(sw['num']):02X}" + (f"-&{h(sw['num']) + sw['range'] - 1:X}" if sw["range"] else "")
        f.write(f"| {rng} | {link} | {st} | {sw['safety']} | {sw['interrupts']} | {src_} |\n")
    for num, name, why in withdrawn:
        f.write(f"| {num} | OS_{name} | withdrawn | - | - | gives \"SWI not known\" |\n")

print(len(swis), "swis;", len(new), "new;", len(old), "existing;",
      sum(1 for s in old if status_of(s) == "changed"), "changed;", len(withdrawn), "withdrawn;", len(planned), "planned")
missing = [s["name"] for s in swis if not source_of(s)]
print("no handler found:", missing)
