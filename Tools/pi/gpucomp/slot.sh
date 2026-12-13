#!/bin/sh
# slot.sh: Doc.Plans.GPUCompositor's measurement run on the Pinebook (14.12):
# Filer drags of 50 steps, opaque and translucent, and GLGears, on the CPU,
# the RGA and the Mali (Frame, then Frame and Present), each with Check On
# once; *PanfrostLog's self-test and rate lines first; everything back to
# Default at the end.  Before it: a TryBoot of a tgpu3 build (Images.RK3399
# work/Image put to ADFS::HardDisc.$.Scratch.tgpu3, then *TryBoot of it),
# and PerfTest in Scratch.tgpu3 (Sources.Utilities.PerfTest work/PerfTest).
# meas.py and gears.py beside it read *TaskInfo, *WimpSurfaces and *Profile.
S=$(cd "$(dirname "$0")" && pwd)
D=${SCRATCH:-ADFS::HardDisc.$.Scratch.tgpu3}   # where PerfTest is
RD="$S/../rd 192.168.0.82 cmd"
cd $S
F='Engine copies\|Composition'
$RD "RMLoad $D.PerfTest"
$RD 'PanfrostLog' | grep -E 'PanEngine: (blend|fill|1920|self-test: ([0-9]+ passed|variant|FAIL))|Panfrost: self-test: [0-9]'
for drags in Off On; do
  $RD "WimpEffects Drags $drags"
  python3 meas.py "CPU drags=$drags" "WimpCompose Engine Default Windows Off Frame Off Present Off Check Off" | head -1
  python3 meas.py "Mali frame drags=$drags check" "WimpCompose Engine Mali Windows On Frame On Check On" | grep -v "$F"
  python3 meas.py "Mali frame drags=$drags" "WimpCompose Check Off" | grep -v "$F\|Check"
  python3 meas.py "Mali frame+present drags=$drags check" "WimpCompose Present On Check On" | grep -v "$F"
  python3 meas.py "Mali frame+present drags=$drags" "WimpCompose Check Off" | grep -v "$F\|Check"
done
$RD "WimpEffects Drags On"
$RD 'Filer_Run ADFS::HardDisc.$.Apps.Linux.!GLGears'; sleep 6
python3 gears.py "GLGears Mali frame+present check" "WimpCompose Check On" | grep -v 'Composition\|Windows'
python3 gears.py "GLGears Mali frame+present" "WimpCompose Check Off" | grep -v 'Composition\|Windows\|Profile:\|CPU  Samp'
python3 gears.py "GLGears RGA" "WimpCompose Engine Default Windows Off Frame Off Present Off" | grep -v 'Composition\|Windows\|Profile:\|CPU  Samp\|Frame\|Present'
id=$($RD Tasks | awk '/glgears/{print $1}'); [ -n "$id" ] && $RD "Kill $id"
$RD "WimpCompose Engine Default Windows Off Frame Off Present Off Check Off"
$RD "RMKill PerfTest"
$RD WimpCompose | head -1
