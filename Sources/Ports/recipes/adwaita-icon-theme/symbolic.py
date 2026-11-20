#!/usr/bin/python3
"""symbolic.py <out icons dir> <size>... -- <svg>...: each symbolic SVG
drawn as a plain PNG of its own name (<name>-symbolic.png) in
<out>/<size>x<size>/<context>, by the build machine's gdk-pixbuf (librsvg).
A plain PNG, not GTK's encoded .symbolic.png: GTK takes that one from the
file whatever the icon cache holds, so it would need the files on the
machine; a plain one comes from the cache (in its own colour, Adwaita's
dark grey, not recoloured to the text's).  recipes/adwaita-icon-theme."""
import os, sys
import gi
gi.require_version("GdkPixbuf", "2.0")
from gi.repository import GdkPixbuf
out = sys.argv[1]
i = sys.argv.index("--")
sizes, svgs = [int(s) for s in sys.argv[2:i]], sys.argv[i + 1:]
n = 0
for svg in svgs:
    ctx = os.path.basename(os.path.dirname(svg))
    name = os.path.basename(svg)[:-len(".svg")]
    for s in sizes:
        d = os.path.join(out, "%dx%d" % (s, s), ctx)
        os.makedirs(d, exist_ok=True)
        GdkPixbuf.Pixbuf.new_from_file_at_size(svg, s, s).savev(os.path.join(d, name + ".png"), "png", [], [])
        n += 1
print("symbolic.py: %d images" % n)
