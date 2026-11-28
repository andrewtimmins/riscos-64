#!/bin/sh
# vopplanes.sh: the Pinebook's VOP window plane (Doc.Plans.GPUCompositor
# 6.2, 14.13) proved by read-back after a TryBoot of a tgpupb build:
# *WimpPlanes On with shadows off, a Filer window opened and dragged, the
# per-frame check on (it reads window 1's registers back through HAL_VideoHVS
# 15 and samples the window's pixels), *WimpPlanes Verify (every pixel of
# the screen against the compositor), a VNC picture (VNCServer composes the
# planes from reason 6), then everything back off.  Recovery if the panel
# goes wrong: rd reboot (the installed kernel comes back).
S=$(cd "$(dirname "$0")" && pwd)
RD="$S/../rd 192.168.0.82 cmd"
OUT=${OUT:-/tmp}
$RD BatteryInfo | head -1
$RD 'WimpPlanes' | head -3; $RD WimpEffects | head -4
python3 "$S/../vncshot.py" 192.168.0.82 "$VNCPW" "$OUT/vop-before.png" 2>&1 | tail -1
$RD 'WimpEffects Shadows Off'
$RD 'Filer_OpenDir Resources:$.Apps 300 1000 900 500'; sleep 2
$RD 'WimpPlanes On'; sleep 1
$RD 'WimpPlanes Check On'; sleep 3
$RD 'WimpPlanes'
python3 "$S/../vncshot.py" 192.168.0.82 "$VNCPW" "$OUT/vop-plane.png" 2>&1 | tail -1
$RD 'WimpPlanes Verify'
$RD 'RMEnsure PerfTest 0 RMLoad ADFS::HardDisc.$.Scratch.tgpu3.PerfTest'
$RD 'PerfTest Drag 600 1020 400 -200 30'; sleep 2
$RD 'WimpPlanes'
$RD 'WimpPlanes Verify'
python3 "$S/../vncshot.py" 192.168.0.82 "$VNCPW" "$OUT/vop-moved.png" 2>&1 | tail -1
$RD 'WimpPlanes Check Off'
$RD 'WimpPlanes Off'; sleep 1
$RD 'Filer_CloseDir Resources:$.Apps'
$RD "WimpEffects Shadows ${SHADOWS:-On}"
$RD 'WimpPlanes' | head -3; $RD WimpEffects | head -4
$RD BatteryInfo | head -1
