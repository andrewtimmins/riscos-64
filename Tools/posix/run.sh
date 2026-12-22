#!/bin/bash
# Tools/posix/run.sh OUT AREA [AREA...]: one board session (under board.lock,
# for at most ${MINUTES:-18} minutes) running the tests of the given areas
# (batch names, OUT/batches/<name>.list, made by areas.sh then batches.sh) with posixrun.  Results are
# appended to OUT/results/<area>.txt and the tests' own output to
# OUT/results/<area>.log.  No area is started in the last ${TAIL:-3} minutes;
# a running one is told to stop (posixrun's .stop file) at the deadline.
# Programs go to $.Scratch.POSIX.run.<area> on the card and are wiped after.
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=$(cd "$1" && pwd); shift
RD="timeout 120 $HERE/../pi/rd ${BOARD:-192.168.0.76}"
# The board's lock and ledger (the DesktopPort rules), outside the tree:
# SDD_DIR, default RISCOS64_HOME/.sdd/DesktopPort (Tools/build/home.sh).
. "$HERE/../../Tools/build/home.sh"
SDD=${SDD_DIR:-$(riscos64_home "$HERE/../..")/.sdd/DesktopPort}
LEDGER=$SDD/progress.md
R='FatFS::HardDisc.$.Scratch.POSIX'; P=/FatFS/HardDisc/Scratch/POSIX
TIMEOUT=${TIMEOUT:-30}
mkdir -p "$OUT/results"
exec 9>"$SDD/board.lock"; flock 9
t0=$(date +%s); deadline=$((t0 + ${MINUTES:-18}*60)); startlimit=$((deadline - ${TAIL:-3}*60))
say() { echo "$(date '+%H:%M %d/%m'): tposix1: $*" >> "$LEDGER"; }
say "session started: $*"
for d in "" .run .work; do $RD cmd "CDir $R$d" >/dev/null 2>&1; done
$RD put "$OUT/posixrun" "$R.posixrun" E1F >/dev/null 2>&1
for area in "$@"; do
	[ $(date +%s) -ge $startlimit ] && { say "no time left for batch $area"; continue; }
	list=$OUT/batches/$area.list; res=$OUT/results/$area.txt
	[ -f "$list" ] || { echo "no list $list"; continue; }
	$RD cmd "CDir $R.run.$area" >/dev/null 2>&1
	touch "$res"
	$RD put "$res" "$R.res_$area" FFD >/dev/null 2>&1
	u0=$(date +%s)
	while read id path; do
		grep -q "^$id " "$res" && continue
		$RD put "$OUT/bin/$id" "$R.run.$area.$id" E1F >/dev/null 2>&1 || echo "put $id failed"
	done < "$list"
	$RD put "$list" "$R.list_$area" FFD >/dev/null 2>&1
	up=$(( $(date +%s) - u0 ))
	$RD cmd "Delete $R.res_$area.stop" >/dev/null 2>&1
	$RD cmd "WimpTask $R.posixrun $P/list_$area $P/res_$area $TIMEOUT $P/log_$area $P/work" >/dev/null 2>&1
	a0=$(date +%s); fin=0
	while [ $(date +%s) -lt $deadline ]; do
		sleep 5
		$RD get "$R.res_$area" "$res.new" >/dev/null 2>&1 || continue
		cp "$res.new" "$res"
		grep -q '^posixrun-\(finished\|stopped\)' "$res" && { fin=1; break; }
	done
	if [ $fin = 0 ]; then
		echo stop > "$OUT/stopfile"; $RD put "$OUT/stopfile" "$R.res_$area.stop" FFD >/dev/null 2>&1
		for i in $(seq 1 14); do
			sleep 10; $RD get "$R.res_$area" "$res.new" >/dev/null 2>&1 && cp "$res.new" "$res"
			grep -q '^posixrun-\(finished\|stopped\)' "$res" && break
		done
	fi
	$RD get "$R.log_$area" "$OUT/results/$area.log.new" >/dev/null 2>&1 && cat "$OUT/results/$area.log.new" >> "$OUT/results/$area.log"; rm -f "$OUT/results/$area.log.new"
	grep -v '^posixrun-' "$res" > "$res.t"; mv "$res.t" "$res"; rm -f "$res.new"
	$RD cmd "Delete $R.log_$area" >/dev/null 2>&1
	$RD cmd "Wipe $R.run.$area ~CFR~V" >/dev/null 2>&1
	$RD cmd "Delete $R.res_$area" >/dev/null 2>&1
	if [ $fin = 1 ]; then
		say "batch $area: $(awk '{c[$2]++} END{for(k in c) printf "%s %d, ", k, c[k]}' "$res")upload $up s, run $(( $(date +%s) - a0 )) s"
	else
		say "batch $area: cut short at the deadline, $(wc -l < "$res") results so far"
	fi
done
say "session ended after $(( ($(date +%s) - t0)/60 )) min"
