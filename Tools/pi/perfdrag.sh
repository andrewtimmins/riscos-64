#!/bin/sh
# perfdrag.sh HOST [n]: the Apps directory display opened at a fixed place,
# its title bar (found from *TaskInfo, the Filer's window) dragged 7 pixels a
# step (14 OS units: an odd number of pixels at 2 OS units a pixel) 50 times,
# then closed; n times (3 if not given).
H=$1; N=${2:-3}; R="$(dirname "$0")/rd $H cmd"
for i in $(seq 1 $N); do
  $R "Filer_CloseDir Resources:\$.Apps" >/dev/null 2>&1; sleep 1
  $R "Filer_OpenDir Resources:\$.Apps 200 1100 700 400" >/dev/null; sleep 2
  set -- $($R "TaskInfo" | sed -n '/^ *[0-9]* *Filer /,/window/p' | sed -n 's/.*visible \(-*[0-9]*\),\(-*[0-9]*\) to \(-*[0-9]*\),\(-*[0-9]*\);.*/\1 \2 \3 \4/p' | head -1)
  x=$(( $1 + 150 )); y=$(( $4 + 20 ))
  $R "PerfTest Drag $x $y 700 -350 50" | grep PerfTest
done
$R "Filer_CloseDir Resources:\$.Apps" >/dev/null 2>&1
