#!/bin/sh
# pt.sh HOST LABEL <PerfTest args...>: one PerfTest operation with the
# Window Manager's counters either side (snap.sh, delta.py), all kept in
# $OUT/LABEL.* ; prints the PerfTest line and the delta.
H=$1; L=$2; shift 2; HERE=$(dirname "$0"); OUT=${OUT:-/projects/riscos-64/Backups/deskperf-1812/pinebook}
mkdir -p "$OUT"
"$HERE/snap.sh" $H "$OUT/$L.a" -reset
timeout 120 /projects/riscos-64/RiscOS-64/Tools/pi/rd $H cmd "PerfTest $*" | tee "$OUT/$L.pt"
"$HERE/snap.sh" $H "$OUT/$L.b"
python3 "$HERE/delta.py" "$OUT/$L.a" "$OUT/$L.b" | tee "$OUT/$L.delta"
