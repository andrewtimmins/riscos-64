#!/bin/sh
# run.sh HOST LABEL [MB]: file I/O as a POSIX program sees it, on the kernel
# the board is running now, into fileio-LABEL.txt here (Tools.pi.fileio;
# 26/11/2026, tfileio).  HOST is 192.168.0.76 (Pi) or 192.168.0.95
# (Pinebook Pro); MB the big file's size (default 64).
#
# What it does: puts fileio (this directory's, built by build.sh) on the
# card as $.Scratch.fileio (&E1F), runs it with *WimpTask, its output to
# $.Scratch.fileio-out (no screen output: Andy's desktop stays as it is),
# waits for its last line, fetches it, then deletes both.  fileio makes and
# removes $.Scratch.fileio-big and $.Scratch.fileio-small itself.
#
# Then the self-tests, once, as *SelfTest gives them, into
# selftest-LABEL.txt (they take about 100 s; rd's own limit is 120).
#
# The figures: write and write+fsync MB/s (64 KB write()s), read and
# read-again MB/s (64 KB read()s, the second from memory), pread and
# pread4k microseconds (512 and 4096 bytes at random, 20000 each), small
# files a second (500 of 1 to 8 KB in one directory, POSIX close, no
# fsync), and "ok" when every byte and every length read back.
#
# The whole comparison, under board.lock, with a REBOOT line in the ledger
# before each reboot (Doc: .sdd/DesktopPort/briefs/board-common.md):
#   1. comb27, as installed:     run.sh HOST LABEL-comb27
#   2. *TryBoot the tfileio image, wait for rd to answer, screenshot
#      (Pinboard, a Filer window), then
#                                run.sh HOST LABEL-tfileio
#      The images (26/11/2026, in the shared scratchpad's tfileio/):
#        pi-tfileio-kernel8.img    Pi, everything
#        pbp-tfileio-Image         Pinebook Pro, everything
#        *-noreadcache-*           the same without reads through the page
#                                  cache (VFS_READ_CACHE 0), if the first
#                                  misbehaves: the ADFS half alone
#      Pi: rd HOST put pi-tfileio-kernel8.img ADFS::HardDisc.$.Scratch.ktfileio,
#      rd HOST cmd "TryBoot ADFS::HardDisc.$.Scratch.ktfileio".  Pinebook:
#      the same with pbp-tfileio-Image (TryBootRK takes the same command).
#   3. *Reboot: the Loader's kernel (comb27) again.  Delete $.Scratch.ktfileio.
#   4. compare.sh fileio-LABEL-comb27.txt fileio-LABEL-tfileio.txt
set -e
H=$1; L=$2; MB=${3:-64}
HERE=$(cd "$(dirname "$0")" && pwd)
RDT=${RD_TOOL:-$HERE/../rd}
[ -x "$RDT" ] || RDT=/projects/riscos-64/RiscOS-64/Tools/pi/rd
RD="$RDT $H"
[ -n "$H" ] && [ -n "$L" ] || { echo "run.sh HOST LABEL [MB]"; exit 2; }
[ -x "$HERE/fileio" ] || sh "$HERE/build.sh"
OUT='ADFS::HardDisc.$.Scratch.fileio-out'
$RD put "$HERE/fileio" 'ADFS::HardDisc.$.Scratch.fileio' E1F
$RD cmd "Delete $OUT" >/dev/null 2>&1 || true
$RD cmd "WimpTask ADFS::HardDisc.\$.Scratch.fileio /ADFS/HardDisc/Scratch $MB { > $OUT }"
# Its last line is "fileio: ok" or "fileio: FAILED"; a 64 MB run takes
# under a minute on comb27's 2 MB/s writes, a 256 MB one about three.
i=0
while :; do
  sleep 5
  i=$((i + 5))
  if $RD get "$OUT" "$HERE/fileio-$L.txt" >/dev/null 2>&1 &&
     grep -q "^fileio: \(ok\|FAILED\)$" "$HERE/fileio-$L.txt"; then
    break
  fi
  [ $i -lt 900 ] || { echo "run.sh: no last line after 15 minutes"; break; }
done
cat "$HERE/fileio-$L.txt"
$RD cmd "Delete $OUT" >/dev/null 2>&1 || true
$RD cmd 'Delete ADFS::HardDisc.$.Scratch.fileio' >/dev/null 2>&1 || true
# The self-tests, once (the boot ran them already: see the serial log).
$RD cmd "SelfTest" > "$HERE/selftest-$L.txt" 2>&1 || true
tail -3 "$HERE/selftest-$L.txt"
