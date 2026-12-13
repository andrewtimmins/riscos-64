#!/bin/bash
# Tools.pi.starts.slot.sh <host> <tag> <dir/!App> <App> <program> <secs> [mode]
# One timed start through t.sh on the board (as andy, in the desktop),
# waits for its files, fetches them, ends the program's tasks and prints
# the summary (sum.py).  <dir/!App> is under ADFS::HardDisc.$, e.g.
# Apps/Linux/!Galculator or Apps/Windows/!NotepadPP.  Results in $STARTS_OUT.
here=$(cd "$(dirname "$0")" && pwd)
RD=$here/../rd
H=$1 TAG=$2 AD=$3 APP=$4 PROG=$5 SECS=$6 MODE=${7:-sys}
OUT=${STARTS_OUT:-/tmp/starts-$USER}/$H/$TAG; mkdir -p $OUT
P="ADFS::HardDisc.\$.Scratch.starts.r-$TAG"
timeout 30 $RD $H cmd "RunAs andy WimpTask Sh /ADFS/HardDisc/Scratch/starts/t.sh /ADFS/HardDisc/$AD $APP $PROG $TAG $SECS $MODE" > $OUT/rd.txt 2>&1
for i in $(seq 1 $((SECS + 40))); do
  sleep 1
  case "$($RD $H stat "$P-app/txt" 2>/dev/null)" in 1\ *) break ;; esac
done
sleep 1
for f in pre post wl app; do
  rm -f $OUT/$f.txt
  $RD $H get "$P-$f/txt" $OUT/$f.txt >/dev/null 2>&1
  $RD $H cmd "*Delete $P-$f/txt" >/dev/null 2>&1
done
# The program's tasks (Wine's are all wine*).
case $PROG in winapp) short=wine ;; *) short=${PROG:0:4} ;; esac
for id in $($RD $H cmd "*Tasks" 2>/dev/null | awk -v p="$short" 'index($2, p) == 1 {print $1}'); do
  $RD $H cmd "*Kill $id" >/dev/null 2>&1
done
python3 $here/sum.py $OUT | tee $OUT/sum.txt
