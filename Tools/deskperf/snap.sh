#!/bin/sh
# snap.sh HOST OUT: the Window Manager's and the RISC OS lock's counters
# now (the summary lines of *TaskInfo, *LockStats), to OUT, for delta.py.
H=$1; O=$2; RD="/projects/riscos-64/RiscOS-64/Tools/pi/rd"
{ date +%s.%N; timeout 30 $RD $H cmd "TaskInfo $3" | grep -E "^  (the screen|[0-9]+ ms of it|screen banks|furniture|Font_Paint|polls|lock:|back store|vblank)"
  timeout 30 $RD $H cmd "LockStats" | head -3; } > "$O"
