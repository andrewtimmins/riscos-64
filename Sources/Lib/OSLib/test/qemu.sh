#!/bin/bash
# qemu.sh: runs OSLib's tests and the two OSLib examples in QEMU (Doc/Testing/
# QEMU.md; the real boards stay the final proof).
#
#   RQ_HOME=<a folder for the QEMU instances> Sources/Lib/OSLib/test/qemu.sh [N]
#
# needs: the OSLib library built (gmake -C Sources/Lib/OSLib-upstream), the
# SDK built (Sources/Lib/CLib: gmake sdk), Images/BCM2837 built (gmake), and an
# instance N (default 3) started with "rq start N --wait".  It builds the
# programs with the SDK's compiler, puts them on the card, runs oslibtest,
# starts OSLibTour (which writes its Report) and takes a screenshot of each
# window into $OUT.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
TREE=$(cd "$HERE/../../../.." && pwd)
N=${1:-3}
OUT=${OUT:-$RQ_HOME/oslib-test}
RQ=$TREE/Tools/qemu/rq
CC=${CROSS:-aarch64-elf-}gcc
SDK=$TREE/Sources/Lib/CLib/work/sdk
INC=$TREE/Sources/Lib/OSLib-upstream/work
CF="-B$SDK/ -specs=riscos64.specs -std=gnu17 -O2 -Wall -I$INC/include"
mkdir -p "$OUT"
D=${DISC:-'FatFS::HardDisc.$.Scratch'}.OSLib

build() {   # build <source> <output>
  $CC $CF -x c "$1" -o "$2" -L$INC -loslib || exit 1
}
build "$HERE/oslibtest.c" "$OUT/oslibtest"
build "$TREE/Examples/OSLibDemo/c/oslibdemo" "$OUT/OSLibDemo"
build "$TREE/Examples/OSLibTour/c/oslibtour" "$OUT/OSLibTour"

rd() { "$RQ" rd "$N" "$@"; }
rd cmd "CDir $D" >/dev/null
rd cmd "CDir $D.!OSLibTour" >/dev/null
rd cmd "CDir $D.!OSLibDemo" >/dev/null
rd put "$OUT/oslibtest" "$D.oslibtest" E1F
for a in OSLibTour OSLibDemo; do
  rd put "$OUT/$a" "$D.!$a.!RunImage" E1F
  rd put "$TREE/Examples/$a/!$a/!Run,feb" "$D.!$a.!Run" FEB
  rd put "$TREE/Examples/$a/!$a/!Boot,feb" "$D.!$a.!Boot" FEB
  rd put "$TREE/Examples/$a/!$a/!Help" "$D.!$a.!Help" FFF
done
rd put "$TREE/Examples/OSLibTour/!OSLibTour/Messages" "$D.!OSLibTour.Messages" FFF

echo "== oslibtest (writes the log in Scratch\$Dir)"
rd cmd "Set Scratch\$Dir $D"
rd cmd "WimpTask $D.oslibtest"
sleep 8
rd get "$D.log" "$OUT/oslibtest.log"
cat "$OUT/oslibtest.log"
echo "== OSLibTour"
rd cmd "Set OSLibTour\$Dir $D.!OSLibTour"     # what !Boot sets (rd does not start programs: *Obey is refused)
rd cmd "WimpTask $D.!OSLibTour.!RunImage -open"
sleep 15
"$RQ" shot "$N" "$OUT/oslibtour.png"
rd get "$D.!OSLibTour.Report" "$OUT/Report"
cat "$OUT/Report"
echo "== OSLibDemo"
rd cmd "Set OSLibDemo\$Dir $D.!OSLibDemo"
rd cmd "WimpTask $D.!OSLibDemo.!RunImage -open"
sleep 15
"$RQ" shot "$N" "$OUT/oslibdemo.png"

# Drive them (the 1024 by 768 desktop rq builds; rd's pointer is in OS units,
# two to a pixel, y up): the Count button three times, then Menu over the
# tour's window.
echo "== driving the windows"
rd mouseto 508 510; rd click; rd click; rd click
sleep 2
"$RQ" shot "$N" "$OUT/oslibdemo-click.png"
rd mouseto 800 256; rd click Menu
sleep 3
"$RQ" shot "$N" "$OUT/oslibtour-menu.png"
