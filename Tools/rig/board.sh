#!/bin/sh
# board.sh <outdir> [<scene>..]: every scene on the board, then !Clock on
# both machines (or only the scenes named),
# under board.lock (DesktopPort rules), and only on the Loader kernel
# kmerge18 (the firmware driving the display: *HVS says so; the ledger's
# last REBOOT line not a TryBoot).  If the board
# is on another kernel (an agent's TryBoot), the lock is let go and the
# check is made again a minute later.
R=$(dirname "$0")
# The board's lock and ledger (the DesktopPort rules), outside the tree:
# SDD_DIR, default RISCOS64_HOME/.sdd/DesktopPort (Tools/build/home.sh).
. "$R/../../Tools/build/home.sh"
SDD=${SDD_DIR:-$(riscos64_home "$R/../..")/.sdd/DesktopPort}
while :; do
  exec 9>"$SDD/board.lock"
  flock 9
  # The last reboot in the ledger must not have been into a TryBoot kernel
  # (the lock is let go only once an agent is back on Loader, but say so).
  last=$(grep "REBOOT at" "$SDD/progress.md" | tail -1)
  if ! echo "$last" | grep -q "TryBoot of" &&
     "$R/../pi/rd" 192.168.0.76 cmd HVS 2>/dev/null | grep -q "the firmware has the display"; then
    date
    out=$1; shift
    if [ $# -eq 0 ]; then
      rm -rf "$out/board"
      timeout 1000 python3 -u "$R/scenes.py" board "$out"
      date
      timeout 300 python3 -u "$R/clock.py" "$out"
    else
      timeout 1000 python3 -u "$R/scenes.py" board "$out" "$@"
    fi
    date
    exec 9>&-
    exit 0
  fi
  exec 9>&-
  echo "$(date +%H:%M:%S) board not on the firmware-display kernel; waiting"
  sleep 60
done
