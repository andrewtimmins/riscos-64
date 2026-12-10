#!/bin/bash
# mutexstorm.sh pi|pinebook KERNEL [ROUNDS]: the board check for tmutex
# (10/12/2026): kernel mutexes and the RISC OS lock against stray wakes, and a
# task's end left to the SWI's return after a fault on its memory inside it.
#
# KERNEL is the tmutex kernel8.img (Pi) or the Pinebook's kernel file.  It is
# tried by *TryBoot only (the Loader is never written), under the board lock,
# released at the end; the board comes back on its installed kernel at the next
# reboot, as after any *TryBoot.
#
# After the boot:
#   1. *SelfTest, spawned (a task of its own, so rd's limit does not end it),
#      its testmutex lines read back from the boot log: 19 checks, 0 failed;
#   2. ROUNDS (default 15) rounds of desktop file work whose rd connections are
#      dropped on purpose, so RemoteDebug ends each command with *Kill -Force
#      mid-way: a *Copy, two Filer windows opened (Filer_Boot of every
#      application in them), a *Cat and a *Count; then the windows closed;
#   3. after each round rd must answer, and a Filer command (Wimp messages, the
#      Wimp's lock) must come back, both within 40 s; else it is a HANG;
#   4. the boot log fetched and searched for "mutex:", "riscoslock: thread"
#      and "inside a SWI" (stray wakes absorbed, a mutex re-entered, a lock
#      held at a task's end, a fault's end deferred), and a screenshot.
# Board rules: /projects/riscos-64/Backups/agent-rules-*.txt.
set -u
b=${1:-}; K=${2:-}; ROUNDS=${3:-15}
case $b in pi) H=192.168.0.76;; pinebook) H=192.168.0.82;; *) echo "mutexstorm.sh pi|pinebook KERNEL [ROUNDS]"; exit 2;; esac
[ -f "$K" ] || { echo "no kernel $K"; exit 2; }
HERE=$(cd "$(dirname "$0")" && pwd)
T=$HERE/rd
O=${OUT:-/tmp}/mutexstorm-$b-$(date +%H%M); mkdir -p "$O"
D='ADFS::HardDisc.$'
say() { echo "$(date +%T) $*" | tee -a "$O/run.log"; }
rdc() { timeout "$1" "$T" "$H" cmd "$2" >/dev/null 2>&1; }
alive() { timeout 40 "$T" "$H" cmd 'Echo alive' 2>/dev/null | grep -q alive; }

/projects/riscos-64/boardlock.sh take "$b" tmutex 60 || exit 1
trap '/projects/riscos-64/boardlock.sh release "$b" tmutex' EXIT
say "kernel $K to $D.Scratch.kmutex"
timeout 900 "$T" "$H" put "$K" "$D.Scratch.kmutex" FFD 2>&1 | tail -1
rdc 120 "RMLoad $D.Scratch.TryBootMod"
timeout 120 "$T" "$H" cmd "TryBoot $D.Scratch.kmutex" 2>&1 | tail -1
sleep 90
for i in $(seq 1 30); do alive && break; sleep 10; done
alive || { say "RESULT no answer after the TryBoot"; exit 1; }
sleep 30
say "*SelfTest, spawned"
rdc 30 "Spawn SelfTest { > $D.Scratch.mutexstorm-st }"
sleep 240
hung=0
rdc 30 "CDir $D.Scratch.mstorm"
for i in $(seq 1 "$ROUNDS"); do
  rdc 3 "Copy $D.!Boot.Resources $D.Scratch.mstorm.c$i ~C~V RF" &
  rdc 4 "Filer_OpenDir $D.!Boot.Resources" &
  rdc 2 "Cat $D.!Boot.Resources.!System" &
  rdc 3 "Count $D.!Boot" &
  rdc 2 "Filer_OpenDir $D.Apps" &
  wait
  sleep 1
  rdc 10 "Filer_CloseDir $D.!Boot.Resources" &
  rdc 10 "Filer_CloseDir $D.Apps" &
  wait
  if ! alive; then say "round $i: rd does not answer"; hung=1; break; fi
  if ! rdc 40 "Filer_CloseDir $D.Nothing"; then say "round $i: the Filer command did not come back in 40 s"; hung=1; break; fi
done
rdc 60 "Wipe $D.Scratch.mstorm ~C~V RF"
timeout 120 "$T" "$H" get "$D.!Boot.Loader.BOOTLOG/TXT" "$O/bootlog.txt" 2>&1 | tail -1
timeout 120 "$T" "$H" shot "$O/after.png" 2>&1 | tail -1
if [ -f "$O/bootlog.txt" ]; then
  sed -n '/kernel mutexes and the RISC OS/,/ checks, .* failed/p' "$O/bootlog.txt" | tail -1 | tee -a "$O/run.log"
  grep -a "mutex:\|riscoslock: thread\|inside a SWI" "$O/bootlog.txt" | tee -a "$O/run.log" | head -20
fi
if [ $hung = 1 ]; then say "RESULT HANG after $i rounds"; else say "RESULT ok, $ROUNDS rounds"; fi
say "results in $O; the board stays on the tried kernel until its next reboot"
