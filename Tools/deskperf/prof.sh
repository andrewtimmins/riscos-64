#!/bin/sh
# prof.sh HOST LABEL start|stop: *Profile around an interaction; stop
# fetches the report and the raw listing and names it (profsym.py).
H=$1; L=$2; HERE=$(dirname "$0"); OUT=${OUT:-/projects/riscos-64/Backups/deskperf-1812/pinebook}
RD="timeout 120 /projects/riscos-64/RiscOS-64/Tools/pi/rd $H cmd"
case $3 in
  start) $RD "Profile Start ${4:-2000}" ;;
  stop) $RD "Profile Stop" >/dev/null; $RD "Profile Report" > "$OUT/$L.prof.report"
        $RD "Profile Report -Raw" > "$OUT/$L.prof.raw"
        python3 "$HERE/../pi/profsym.py" "$OUT/$L.prof.raw" --tree "$HERE/../.." --top 40 > "$OUT/$L.prof.named" 2>&1
        sed -n '1,8p;/By task/,/By image/p' "$OUT/$L.prof.report" | head -30; sed -n '/Busiest functions/,/^$/p' "$OUT/$L.prof.named" | head -42 ;;
esac
