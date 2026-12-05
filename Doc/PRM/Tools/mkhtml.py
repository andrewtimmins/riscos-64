#!/usr/bin/env python3
"""Build a single-page PRM site from Doc/PRM Markdown."""
import html, os, re, sys
import markdown

SRC = sys.argv[1]
OUT = sys.argv[2]

VOLS = [
    ("1-Kernel", "1", "The kernel"),
    ("2-Translation", "2", "Translation"),
    ("3-Desktop", "3", "The desktop"),
    ("4-FilingSystems-Devices", "4", "Filing systems and devices"),
    ("5-Networking", "5", "Networking"),
    ("6-POSIX-Linux-Windows", "6", "POSIX, Linux and Windows"),
]

def slug(vol, fname):
    base = os.path.splitext(fname)[0].lower()
    base = re.sub(r"[^a-z0-9]+", "-", base).strip("-")
    return f"v{vol}-{base}"

pages = []          # (id, vol, title, html)
idmap = {}          # relpath -> id
for d, v, vt in VOLS:
    path = os.path.join(SRC, d)
    if not os.path.isdir(path):
        continue
    files = sorted(f for f in os.listdir(path) if f.endswith(".md"))
    files.sort(key=lambda f: (f != "README.md", f))
    for f in files:
        idmap[f"{d}/{f}"] = slug(v, f)
idmap["README.md"] = "home"

def title_of(text, fallback):
    m = re.search(r"^#\s+(.+)$", text, re.M)
    return m.group(1).strip() if m else fallback

def fix_links(htmltext, cur_dir):
    def rep(m):
        href = m.group(1)
        if re.match(r"^[a-z]+:", href) or href.startswith("#"):
            return m.group(0)
        target, _, anchor = href.partition("#")
        rel = os.path.normpath(os.path.join(cur_dir, target)) if target else None
        if rel and rel in idmap:
            return f'href="#{idmap[rel]}"'
        if rel and rel.endswith("/") is False and rel + "/README.md" in idmap:
            return f'href="#{idmap[rel + "/README.md"]}"'
        # source file links: show as plain text-ish (no target in the site)
        return f'href="#" data-src="{html.escape(href)}" class="srclink"'
    return re.sub(r'href="([^"]+)"', rep, htmltext)

md = markdown.Markdown(extensions=["tables", "fenced_code", "toc", "sane_lists"])

def render(text, cur_dir):
    # mermaid fences -> <pre class="mermaid">
    blocks = []
    def keep(m):
        blocks.append(m.group(1))
        return f"\n\nMERMAIDBLOCK{len(blocks)-1}\n\n"
    text = re.sub(r"```mermaid\n(.*?)```", keep, text, flags=re.S)
    md.reset()
    out = md.convert(text)
    for i, b in enumerate(blocks):
        out = out.replace(f"<p>MERMAIDBLOCK{i}</p>", f'<pre class="mermaid">{html.escape(b)}</pre>')
    return fix_links(out, cur_dir)

home_src = open(os.path.join(SRC, "README.md")).read()
pages.append(("home", "0", title_of(home_src, "Contents"), render(home_src, "")))
for d, v, vt in VOLS:
    path = os.path.join(SRC, d)
    if not os.path.isdir(path):
        continue
    files = sorted(f for f in os.listdir(path) if f.endswith(".md"))
    files.sort(key=lambda f: (f != "README.md", f))
    for f in files:
        t = open(os.path.join(path, f)).read()
        pages.append((idmap[f"{d}/{f}"], v, title_of(t, f), render(t, d)))

nav = []
nav.append('<a class="nav-home" href="#home">Contents</a>')
for d, v, vt in VOLS:
    items = [p for p in pages if p[1] == v]
    if not items:
        continue
    nav.append(f'<details class="vol" data-vol="{v}"><summary><span class="vnum">{v}</span>{html.escape(vt)}</summary><ul>')
    for pid, _, t, _ in items:
        nav.append(f'<li><a href="#{pid}" data-id="{pid}">{html.escape(t)}</a></li>')
    nav.append("</ul></details>")

sections = "\n".join(
    f'<article class="page" id="p-{pid}" data-vol="{v}" hidden>{h}</article>' for pid, v, t, h in pages
)

tmpl = open(os.path.join(os.path.dirname(__file__), "template.html")).read()
outhtml = tmpl.replace("%%NAV%%", "\n".join(nav)).replace("%%PAGES%%", sections)
for a,b in [("Andy's ruling","design ruling"),("Andy's rule","design rule"),("Andy's threads rule","the threads rule"),("ruled by Andy","decided"),("(Andy, ","(design decision, "),("The two libraries ruling (Andy, ","The two libraries ruling ("),("No: native applications are self-contained static ELF (Andy, ","No: native applications are self-contained static ELF ("),("in the coordinator's report","in the project's test report")]:
    outhtml = outhtml.replace(a, b)
open(OUT, "w").write(outhtml)
print(f"{len(pages)} pages, {len(outhtml)//1024} KB")
