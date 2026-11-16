#!/usr/bin/env python3
"""compare.py: every crop scenes.py and clock.py saved for both machines,
compared pixel for pixel.

  python3 compare.py <outdir>

For each <outdir>/emu/<name>.png (not the whole screens, *-full-*) with a
<outdir>/board/<name>.png beside it: the number of differing pixels, out of
how many, how many by more than 16 in some channel (not texture
noise), how many would match if red and blue were swapped (a TBGR/TRGB
mix-up), where they are, and <outdir>/diff/<name>.png (RPCEmu 5.30, the
board, and the differences in red on a pale copy of 5.30's).  Crops of
different sizes are compared over their common top left part and the sizes
are given.  The table goes to standard output and <outdir>/table.md, with
each machine's own checks from result.json (geometry, residue) after it.
"""
import json
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
import rig  # noqa: E402


def main(argv):
    if len(argv) != 2:
        sys.stderr.write(__doc__)
        return 2
    top = argv[1]
    e, b, d = (os.path.join(top, x) for x in ("emu", "board", "diff"))
    os.makedirs(d, exist_ok=True)
    rows = ["| crop | 5.30 size | board size | differing | of | % | by >16 | red/blue swapped | where (x0,y0,x1,y1 px) |",
            "|---|---|---|---|---|---|---|---|---|"]
    for name in sorted(os.listdir(e)):
        if not name.endswith(".png") or "-full-" in name:
            continue
        if not os.path.exists(os.path.join(b, name)):
            rows.append("| %s | | (none) | | | | |" % name[:-4])
            continue
        a = Image.open(os.path.join(e, name)).convert("RGB")
        c = Image.open(os.path.join(b, name)).convert("RGB")
        n, tot, bbox, note = rig.compare(a, c, os.path.join(d, name))
        big, swapped = rig.kinds(a, c)
        rows.append("| %s | %dx%d | %dx%d | %d | %d | %.1f | %d | %d | %s |" % (
            name[:-4], a.width, a.height, c.width, c.height, n, tot, 100.0 * n / tot if tot else 0,
            big, swapped, bbox or "-"))
    text = "\n".join(rows) + "\n"
    for m in ("emu", "board"):
        p = os.path.join(top, m, "result.json")
        if os.path.exists(p):
            text += "\n%s result.json:\n" % m
            for k, v in sorted(json.load(open(p)).items()):
                text += "  %s: %s\n" % (k, json.dumps(v))
    open(os.path.join(top, "table.md"), "w").write(text)
    sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
