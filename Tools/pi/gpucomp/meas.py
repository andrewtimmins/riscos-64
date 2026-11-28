import subprocess, re, sys, time
import os
RD = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "rd")
H = os.environ.get("GPUHOST", "192.168.0.82")
def cmd(c):
    return subprocess.run([RD, H, "cmd", c], capture_output=True, text=True).stdout
def snap():
    t = cmd("TaskInfo")
    m1 = re.search(r"put together (\d+) times", t); m2 = re.search(r"\n  (\d+) ms of it, (\d+) thousand pixels put down", t)
    m3 = re.search(r"(\d+) thousand pixels copied to the hidden page in (\d+) us", t)
    return [int(m1.group(1)), int(m2.group(1)), int(m2.group(2)), int(m3.group(1)), int(m3.group(2))]
def drag(label, setup):
    for c in setup: cmd(c)
    cmd("Filer_CloseDir Resources:$.Apps"); time.sleep(1)
    cmd("Filer_OpenDir Resources:$.Apps 200 1100 700 400"); time.sleep(2)
    a = snap()
    out = cmd("PerfTest Drag 500 1120 600 -300 50")
    b = snap()
    cmd("Filer_CloseDir Resources:$.Apps")
    d = [y - x for x, y in zip(a, b)]
    n = max(d[0], 1)
    print(f"{label}: {d[0]} composites, {d[1]*1000/n:.0f} us composite a frame ({d[2]} kpx), copy to shown {d[4]/n:.0f} us a frame ({d[3]} kpx); {out.strip().splitlines()[-1] if out.strip() else ''}")
    print("  " + cmd("WimpCompose").replace("\n", "\n  ").strip())
if __name__ == "__main__":
    drag(sys.argv[1], sys.argv[2:])
