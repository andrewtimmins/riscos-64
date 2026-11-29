#!/bin/sh
# Tools.pi.starts.t/sh, on the board in $.Scratch.starts: one timed start of
# an application through !UnixGUI's launcher, as a double-click makes it.
#   t.sh <app dir> <App> <program> <tag> <seconds> <mode> [args...]
# mode: sys (as it is) or env:NAME=VALUE (the same with one variable set).
# Writes r-<tag>-pre/post/wl/app: the monotonic clock (tstamp) and
# /proc/diskstats before and after, the WaylandServer's lines (its "a
# window shown ... at <s>" is the end of the start) and the program's log.
D=/ADFS/HardDisc/Scratch/starts
A=$1 APP=$2 PROG=$3 TAG=$4 SECS=${5:-30} MODE=${6:-sys}
shift 6 2>/dev/null || shift $#
case $APP in LibreOffice) SETTLE=30 ;; Chromium) SETTLE=3 ;; GIMP) SETTLE=4 ;; esac
O=$D/r-$TAG
RT=${XDG_RUNTIME_DIR:-/dev/shm/run/$(id -u)}
wl=$(wc -l < $RT/wayland.log 2>/dev/null || echo 0)
{ echo "t0 $($D/tstamp)"; cat /proc/diskstats; } > $O-pre.txt 2>&1
case $MODE in
  sys) UNIXGUI_LAUNCHED=1 sh /opt/unixgui/launch "$A" $APP $PROG "$@" & ;;
  env:*) env "${MODE#env:}" UNIXGUI_LAUNCHED=1 sh /opt/unixgui/launch "$A" $APP $PROG "$@" & ;;
esac
# Until the first window is shown, then SETTLE seconds more (at most SECS).
i=0; seen=
while [ $i -lt $((SECS*2)) ]; do
  sleep 0.5; i=$((i+1))
  if [ -z "$seen" ] && tail -n +$((wl+1)) $RT/wayland.log 2>/dev/null | grep -q "a window shown"; then
    seen=$i; i=$((SECS*2 - ${SETTLE:-2}*2))
    [ $i -lt $seen ] && i=$seen
  fi
done
{ echo "t1 $($D/tstamp)"; cat /proc/diskstats; head -3 /proc/meminfo; } > $O-post.txt 2>&1
tail -n +$((wl+1)) $RT/wayland.log > $O-wl.txt 2>&1
cp $RT/$APP.log $O-app.txt 2>/dev/null || cp $HOME/.cache/appsunix/$APP.log $O-app.txt
kill %1 2>/dev/null
