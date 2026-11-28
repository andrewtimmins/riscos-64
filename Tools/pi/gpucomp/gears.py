import subprocess, re, sys, time
sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
from meas import cmd, snap
def fd():
    return int(re.search(r"(\d+) FrameDone", cmd("WimpSurfaces")).group(1))
def run(label, setup, secs=8):
    for c in setup: cmd(c)
    time.sleep(1)
    a = snap(); f0 = fd(); cmd("Profile Start 1000"); t0 = time.time()
    time.sleep(secs)
    p = cmd("Profile Stop"); b = snap(); f1 = fd(); t = time.time() - t0
    rep = cmd("Profile Report")
    d = [y - x for x, y in zip(a, b)]; n = max(d[0], 1)
    print(f"{label}: {(f1-f0)/t:.0f} frames/s, {d[0]} composites, {d[1]*1000/n:.0f} us composite a frame, copy to shown {d[4]/n:.0f} us a frame")
    for l in rep.splitlines()[:6]: print("   ", l)
    print("  " + cmd("WimpCompose").replace("\n", "\n  ").strip())
run(sys.argv[1], sys.argv[2:])
