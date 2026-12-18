#!/bin/bash
# run.sh HOST IMAGE TAG [ROUNDS]: comb28's hang case, repeated safely on the
# Pi (Tools.pi.lockrace; 26/11/2026, thang).  HOST is 192.168.0.76, IMAGE a
# kernel8.img to try (Images.BCM2837 work.kernel8/img of the thang branch),
# TAG the name of the results directory, made here as results-TAG.
#
# The case (comb28, 09:07): two "*FontPaintTest race 95" painters, each
# painting and checking its own font state, beside a *SelfTest re-run that
# rd killed (*Kill -Force) when its 100 s ran out.  On comb28 round 2 hung:
# every CPU went quiet one at a time and nothing restarted the machine.
#
# Here, ROUNDS times (default 3):
#   - the two painters, through rd cmd as before (each round takes 95 s);
#   - 3 s later *SelfTest, started with *Spawn (a task of its own, so rd's
#     command limit does not end it), its output to $.Scratch.lockrace-st
#     (none of it on the screen: the self-test's own lines are the kernel's
#     log, which no redirection takes; TestProg's printf goes to the file);
#   - at 100 s from its start, *Kill -Force of the self-test's task, as rd
#     did to the rd command's;
#   - then rd must answer within 20 s, and the painters must have said
#     "pass" (or at least ended).  If rd does not answer, the round is a
#     HANG: the script waits up to 4 minutes for the watchdog's restart
#     into the Loader's kernel (the try keeps the watchdog armed now, even
#     on a card with BOOTLOG.TXT) and fetches BOOTLOG/TXT, whose
#     "lastwords" lines hold the hung boot's last log, each CPU's last SWIs
#     and now its spin reports (spinlock:, riscoslock:, watchdog:).
# After the rounds, a screenshot (black and white pixels counted: the
# Pinboard and Filer must still be drawn).  It does not *Reboot: the board
# stays on the tried kernel until whoever holds it reboots (the Loader's
# kernel comes back at the next reboot, as after any *TryBoot).
#
# Board rules (Doc: .sdd/DesktopPort/briefs/board-common.md): run under
# board.lock (taken here, 30 minutes at most), with the REBOOT line in the
# ledger 60 s before the *TryBoot (written here).  The Loader is never
# written.  Real board only: never QEMU.
set -u
H=${1:-}; IMG=${2:-}; T=${3:-}; ROUNDS=${4:-3}
[ -n "$H" ] && [ -f "$IMG" ] && [ -n "$T" ] || { echo "run.sh HOST IMAGE TAG [ROUNDS]"; exit 2; }
HERE=$(cd "$(dirname "$0")" && pwd)
RD=${RD_TOOL:-$HERE/../rd}
O=$HERE/results-$T; mkdir -p "$O"
# The board's lock and ledger (the DesktopPort rules), outside the tree:
# SDD_DIR, default RISCOS64_HOME/.sdd/DesktopPort (Tools/build/home.sh).
. "$HERE/../../../Tools/build/home.sh"
SDD=${SDD_DIR:-$(riscos64_home "$HERE/../../..")/.sdd/DesktopPort}
LEDGER=$SDD/progress.md
STAGE='ADFS::HardDisc.$.Scratch.klockrace'
STOUT='ADFS::HardDisc.$.Scratch.lockrace-st'
say() { echo "$(date +%T) $*" | tee -a "$O/run.log"; }
alive() { timeout 20 "$RD" "$H" cmd 'Echo alive' 2>/dev/null | grep -q alive; }

exec 9>"$SDD/board.lock"
flock -w 1800 9 || { echo "board.lock not had in 30 minutes"; exit 1; }

# The image, staged and read back.
"$RD" "$H" put "$IMG" "$STAGE" FFD >/dev/null 2>&1 || { say "put failed"; exit 1; }
"$RD" "$H" get "$STAGE" "$O/back.img" >/dev/null 2>&1
cmp -s "$IMG" "$O/back.img" || { say "the staged image does not read back the same"; exit 1; }
rm -f "$O/back.img"
timeout 30 "$RD" "$H" cmd 'RMLoad ADFS::HardDisc.$.Scratch.TryBootMod' >/dev/null 2>&1 ||
  timeout 30 "$RD" "$H" cmd 'RMLoad ADFS::HardDisc.$.Scratch.TryBoot' >/dev/null 2>&1

echo "$(date +%H:%M) $(date +%d/%m): thang: REBOOT at $(date +%H:%M): *TryBoot of $(basename "$IMG") ($(md5sum "$IMG" | cut -c1-8)) for the lockrace run (two painters and a killed *SelfTest, $ROUNDS rounds); Loader untouched. Rebooting in 60 s." >> "$LEDGER"
say "ledger written; *TryBoot in 60 s"
sleep 60
timeout 30 "$RD" "$H" cmd "TryBoot $STAGE" >/dev/null 2>&1
for i in $(seq 120); do
  sleep 5
  timeout 20 "$RD" "$H" cmd 'Help FontPaintTest' 2>/dev/null | grep -q race && break
done
say "booted (FontPaintTest answers); the desktop given 40 s to settle"
sleep 40
"$RD" "$H" shot "$O/boot.png" >/dev/null 2>&1

hang=0
for round in $(seq "$ROUNDS"); do
  say "round $round: two painters"
  timeout 130 "$RD" "$H" cmd 'FontPaintTest race 95' > "$O/race$round-a.txt" 2>&1 &
  pa=$!
  timeout 130 "$RD" "$H" cmd 'FontPaintTest race 95' > "$O/race$round-b.txt" 2>&1 &
  pb=$!
  sleep 3
  timeout 20 "$RD" "$H" cmd "Delete $STOUT" >/dev/null 2>&1
  start=$(date +%s)
  timeout 30 "$RD" "$H" cmd "Spawn SelfTest { > $STOUT }" > "$O/spawn$round.txt" 2>&1
  id=$(grep -o 'Task [0-9]*' "$O/spawn$round.txt" | head -1 | cut -d' ' -f2)
  if [ -z "$id" ]; then
    timeout 20 "$RD" "$H" cmd 'Tasks' > "$O/tasks$round.txt" 2>&1
    id=$(awk '$2 == "SelfTest" && $3 != "ended" { print $1 }' "$O/tasks$round.txt" | tail -1)
  fi
  say "round $round: *SelfTest is task ${id:-unknown}"
  while [ $(( $(date +%s) - start )) -lt 100 ]; do sleep 2; done
  if [ -n "$id" ]; then
    timeout 20 "$RD" "$H" cmd "Kill -Force $id" > "$O/kill$round.txt" 2>&1
    say "round $round: *Kill -Force $id: $(tr -d '\r' < "$O/kill$round.txt" | head -1)"
  fi
  wait $pa $pb
  if ! alive; then
    say "round $round: HANG: rd does not answer"
    hang=1
    break
  fi
  for f in "$O/race$round-a.txt" "$O/race$round-b.txt"; do
    say "round $round: $(basename "$f"): $(tr -d '\r' < "$f" | grep -E 'pass|FAIL|wrong' | tail -1)"
  done
  timeout 30 "$RD" "$H" get "$STOUT" "$O/selftest$round.txt" >/dev/null 2>&1
  # Let the killed self-test's task finish leaving before the next round.
  sleep 20
done

if [ "$hang" = 1 ]; then
  echo "$(date +%H:%M) $(date +%d/%m): thang: the board stopped answering in the lockrace run; waiting for the watchdog's restart into the Loader's kernel" >> "$LEDGER"
  for i in $(seq 48); do
    sleep 5
    alive && break
  done
  if alive; then
    say "the board is back (the watchdog restarted it); fetching BOOTLOG/TXT"
    timeout 60 "$RD" "$H" get 'FatFS::Loader.$.BOOTLOG/TXT' "$O/bootlog-after-hang.txt" >/dev/null 2>&1 ||
      timeout 60 "$RD" "$H" get 'ADFS::HardDisc.$.!Boot.Loader.BOOTLOG/TXT' "$O/bootlog-after-hang.txt" >/dev/null 2>&1
    grep -a "lastwords" "$O/bootlog-after-hang.txt" 2>/dev/null |
      grep -a -E "spinlock:|riscoslock:|watchdog:|exception|CPU [0-9]:" | cut -c1-220 | tee -a "$O/run.log"
  else
    say "the board did not come back in 4 minutes: it needs the power taken away"
    echo "$(date +%H:%M) $(date +%d/%m): thang: the board did not come back after the lockrace hang; Andy to power-cycle it" >> "$LEDGER"
  fi
  exit 1
fi

"$RD" "$H" shot "$O/end.png" >/dev/null 2>&1 && python3 - "$O/end.png" <<'EOF' | tee -a "$O/run.log"
import sys
from PIL import Image
i = Image.open(sys.argv[1]).convert('RGB'); px = i.getdata(); n = len(px)
b = sum(1 for p in px if p == (0, 0, 0)); w = sum(1 for p in px if p == (255, 255, 255))
print('end screen: black %.2f%%, white %.2f%%' % (100 * b / n, 100 * w / n))
EOF
timeout 20 "$RD" "$H" cmd "Delete $STOUT" >/dev/null 2>&1
say "$ROUNDS rounds survived; the board is still on the tried kernel (*Reboot gives back the Loader's)"
