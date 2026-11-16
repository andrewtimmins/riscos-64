#!/usr/bin/env python3
"""clock.py: the 32-bit !Clock (Diversions, the same files on both machines)
running for a minute on the board and on RPCEmu's 5.30 at once, then both
photographed at the same moment.

  python3 clock.py <outdir> [<seconds>]

Each machine's clock is its own (the board by NetTime, RPCEmu from the
host), so the hands agree only when both are read at the same second; and
each !Clock redraws on its own one-second timer, whose phase differs between
the machines.  So three pairs are taken, 0.2, 0.5 and 0.8 s after a
wall-clock second, each pair at once (one thread a machine), and the pair
that differs least is the one compared: a hand left behind (not erased by
the EOR redraw) differs in every pair.  Saves <outdir>/<machine>/clock-*.png
and adds 'clock' to each result.json.
"""
import os
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
import rig  # noqa: E402
import scenes  # noqa: E402


def main(argv):
    if len(argv) < 2:
        sys.stderr.write(__doc__)
        return 2
    secs = int(argv[2]) if len(argv) > 2 else 60
    runs = [scenes.Run(rig.Emu(), argv[1]), scenes.Run(rig.Board(), argv[1])]
    for r in runs:
        r.note("clock", quit_before=scenes.quit_task(r.m, "Clock"))
    befores = [r.shot() for r in runs]
    for r in runs:
        r.m.cmd("Filer_Run %s.!Clock" % scenes.APPS[r.m.name])
    t_start = time.time()
    time.sleep(8)
    wins = []
    for r, b in zip(runs, befores):
        a = r.shot()
        w = r.window_at_change(b, a)
        if not w:
            r.keep_full("clock", "after", a)
            r.note("clock", error="no window appeared")
            return 1
        r.m.mouse_to(*scenes.PARK)
        wins.append(w)
        r.note("clock", handle=w["handle"], outline=w["outline"], visible=w["visible"])
    time.sleep(max(0, secs - (time.time() - t_start)))
    best = None
    for phase in (0.2, 0.5, 0.8):
        now = time.time()
        time.sleep((1 - (now % 1)) + phase)
        shots = [None, None]

        def take(i):
            shots[i] = runs[i].m.shot()
        th = [threading.Thread(target=take, args=(i,)) for i in (0, 1)]
        for t in th:
            t.start()
        for t in th:
            t.join()
        crops = [runs[i].m.crop(shots[i], wins[i]["outline"]) for i in (0, 1)]
        n = rig.compare(crops[0], crops[1])[0]
        print("clock phase %.1f: %d differing" % (phase, n), flush=True)
        if best is None or n < best[0]:
            best = (n, phase, shots, crops)
    n, phase, shots, crops = best
    for i, r in enumerate(runs):
        r.keep_full("clock", "minute", shots[i])
        crops[i].save(os.path.join(r.out, "clock-window.png"))
        r.note("clock", phase=phase, ran_s=round(time.time() - t_start))
    for r in runs:
        r.note("clock", quit_after=scenes.quit_task(r.m, "Clock"))
    for r in runs:
        r.m.mouse_to(*scenes.PARK)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
