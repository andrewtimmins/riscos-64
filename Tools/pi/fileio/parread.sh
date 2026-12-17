#!/bin/sh
# parread.sh HOST LABEL [FILES] [MB] [SECONDS]: readers of different files
# on one ADFS disc at once (parread.c), on the kernel the board runs now,
# into parread-LABEL.txt here (17/12/2026, tfslocks).  HOST 192.168.0.82
# is the Pinebook Pro.  FILES readers (default 8) of MB each (default 64),
# each phase SECONDS long (default 20).
#
# The files ($.Scratch.parread.pr0 ...) are made by the first run and kept,
# so the run on the other kernel reads the very same bytes; parread.sh
# HOST clean removes them.  Check *Free ADFS::HardDisc first: FILES x MB
# must fit with room to spare (the card filled once, 12/12/2026).
#
# For a before and after:
#   1. parread.sh HOST LABEL-before          (the installed kernel)
#   2. *TryBoot the tfslocks image, wait for rd, screenshot
#   3. parread.sh HOST LABEL-after
#   4. *Reboot, then parread.sh HOST clean
# The md5 lines of the two runs must be the same, and both end "ok".
set -e
H=$1; L=$2; N=${3:-8}; MB=${4:-64}; S=${5:-20}
HERE=$(cd "$(dirname "$0")" && pwd)
RDT=${RD_TOOL:-$HERE/../rd}
[ -x "$RDT" ] || RDT=/projects/riscos-64/RiscOS-64/Tools/pi/rd
RD="$RDT $H"
[ -n "$H" ] && [ -n "$L" ] || { echo "parread.sh HOST LABEL [FILES] [MB] [SECONDS] | HOST clean"; exit 2; }
if [ "$L" = clean ]; then
  $RD cmd 'Wipe ADFS::HardDisc.$.Scratch.parread ~CFR~V' || true
  exit 0
fi
[ -x "$HERE/parread" ] || {
  SDK="$HERE/../../../Sources/Lib/CLib/work/sdk"
  [ -d "$SDK" ] || SDK=/projects/riscos-64/RiscOS-64/Sources/Lib/CLib/work/sdk
  PATH=/opt/aarch64-elf/bin:$PATH aarch64-elf-gcc -B"$SDK/" -specs=riscos64.specs -std=gnu17 \
    -O2 -Wall -Wextra -o "$HERE/parread" "$HERE/parread.c" -lpthread
}
OUT='ADFS::HardDisc.$.Scratch.parread-out'
$RD cmd 'CDir ADFS::HardDisc.$.Scratch.parread' >/dev/null 2>&1 || true
$RD put "$HERE/parread" 'ADFS::HardDisc.$.Scratch.parreadx' E1F
$RD cmd "Delete $OUT" >/dev/null 2>&1 || true
$RD cmd "WimpTask ADFS::HardDisc.\$.Scratch.parreadx /ADFS/HardDisc/Scratch/parread $N $MB $S 2 /ADFS/HardDisc/Scratch/parread-out"
i=0
while :; do
  sleep 10
  i=$((i + 10))
  if $RD get "$OUT" "$HERE/parread-$L.txt" >/dev/null 2>&1 &&
     tr -d '\r' < "$HERE/parread-$L.txt" | grep -q "^parread: \(ok\|FAILED\)$"; then
    break
  fi
  [ $i -lt 1800 ] || { echo "parread.sh: no last line after 30 minutes"; break; }
done
cat "$HERE/parread-$L.txt"
$RD cmd "Delete $OUT" >/dev/null 2>&1 || true
$RD cmd 'Delete ADFS::HardDisc.$.Scratch.parreadx' >/dev/null 2>&1 || true
