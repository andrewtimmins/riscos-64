#!/bin/sh
# pislot.sh: Doc.Plans.GPUCompositor 14.13's measurement run on the Pi:
# Filer drags of 50 steps, opaque (WimpEffects Drags Off), on the CPU, the
# V3D per piece (Windows On) and the V3D with Frame On, each with Check On
# once; then GLGears the same way.  Present is NOT switched on here (it
# changes what the monitor shows: Andy watches; see presentcheck.sh).
# Needs PerfTest in Scratch.tgpupi.  Everything back to Default at the end.
S=$(cd "$(dirname "$0")" && pwd)
export GPUHOST=192.168.0.76
RD="$S/../rd $GPUHOST cmd"
cd $S
F='Engine copies\|Composition'
$RD 'RMLoad ADFS::HardDisc.$.Scratch.tgpupi.PerfTest'
$RD 'WimpEffects Drags Off'
python3 meas.py "CPU" "WimpCompose Engine Default Windows Off Frame Off Present Off Check Off" | head -1
python3 meas.py "V3D per piece check" "WimpCompose Windows On Check On" | grep -v "$F"
python3 meas.py "V3D per piece" "WimpCompose Check Off" | head -1
python3 meas.py "V3D frame check" "WimpCompose Frame On Check On" | grep -v "$F"
python3 meas.py "V3D frame" "WimpCompose Check Off" | grep -v "$F\|Check"
python3 meas.py "CPU again" "WimpCompose Windows Off Frame Off" | head -1
$RD 'V3DEngine'
$RD 'WimpEffects Drags On'
$RD "WimpCompose Engine Default Windows Off Frame Off Present Off Check Off"
$RD "RMKill PerfTest"
