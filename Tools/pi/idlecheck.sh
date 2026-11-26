#!/bin/sh
# idlecheck.sh HOST [label] [seconds]: what an idle desktop costs (26/11/2026,
# the idle work).  Leave the machine alone at the desktop; this takes *CPUs
# (interrupts by device and CPU, ticks), *Threads (CPU ms per thread) and
# *CPUSpeed, waits (30 s by default), takes them again, and prints the
# interrupts and ticks a second each CPU and device took meanwhile and the
# threads that used CPU time.  Then *SelfTest, twice (the checks must pass
# whatever the load and on a second run).  Everything raw goes to
# idle-<label>-*.txt.  Works on either board (Pi or Pinebook Pro).
H=$1; L=${2:-run}; S=${3:-30}; HERE=$(dirname "$0"); RD="$HERE/rd $H cmd"
[ -n "$H" ] || { echo "usage: idlecheck.sh HOST [label] [seconds]" >&2; exit 2; }
$RD "CPUSpeed" > "idle-$L-speed.txt"
$RD "CPUs" > "idle-$L-cpus0.txt"
$RD "Threads" > "idle-$L-threads0.txt"
sleep "$S"
$RD "CPUs" > "idle-$L-cpus1.txt"
$RD "Threads" > "idle-$L-threads1.txt"
$RD "CPUSpeed" >> "idle-$L-speed.txt"
echo "== *CPUSpeed"; cat "idle-$L-speed.txt"
# Every number that moved between the two *CPUs, per second, by line: the
# lines are matched by their text with the numbers taken out.
echo "== *CPUs: what moved, a second, over $S s"
python3 -I - "idle-$L-cpus0.txt" "idle-$L-cpus1.txt" "$S" <<'PY'
import re, sys
def read(p):
    out = {}
    for line in open(p, errors="replace"):
        key = re.sub(r"\d+", "#", line.rstrip())
        out.setdefault(key, []).append([int(x) for x in re.findall(r"\d+", line)])
    return out
a, b, s = read(sys.argv[1]), read(sys.argv[2]), float(sys.argv[3])
for key, rows in b.items():
    for i, nums in enumerate(rows):
        old = a.get(key, [])
        if i >= len(old) or len(old[i]) != len(nums):
            continue
        d = [round((n - o) / s, 1) for n, o in zip(nums, old[i])]
        if any(x for x in d):
            print(key.replace("{", "{{").replace("}", "}}").replace("#", "{}").format(*["%s(+%s/s)" % (n, x) if x else str(n)
                                                  for n, x in zip(nums, d)]))
PY
echo "== *Threads: CPU ms each thread used over $S s (those that used any)"
python3 -I - "idle-$L-threads0.txt" "idle-$L-threads1.txt" "$S" <<'PY'
import re, sys
# "%3u %-24s %-14s %-7s %4u %9lu %8lu": id, name, state, CPU, priority,
# switches, CPU ms; matched by id and name.
def read(p):
    out = {}
    for l in open(p, errors="replace"):
        m = re.match(r"\s*(\d+) (.{24}) .*?(\d+)\s+(\d+)\s*$", l.rstrip("\n"))
        if m:
            out[(m.group(1), m.group(2))] = (int(m.group(3)), int(m.group(4)))
    return out
a, b, s = read(sys.argv[1]), read(sys.argv[2]), float(sys.argv[3])
rows = []
for k, (sw, ms) in b.items():
    if k in a and (ms - a[k][1] or sw - a[k][0]):
        rows.append((ms - a[k][1], (sw - a[k][0]) / s, k))
for ms, sw, k in sorted(rows, reverse=True):
    print("%4s %s %6d ms %8.1f switches/s" % (k[0], k[1], ms, sw))
PY
for n in 1 2; do
  echo "== *SelfTest, run $n"
  $RD "SelfTest" > "idle-$L-selftest$n.txt" 2>&1
  tail -3 "idle-$L-selftest$n.txt"
  grep -i "FAILED" "idle-$L-selftest$n.txt" | head -20
done
