#!/bin/bash
# Tools.pi.starts.suite.sh <host> <prefix> [apps]: for each app a cold start
# (after *DropCaches) and two warm ones; one line each, also appended to
# $STARTS_OUT/table.txt.  apps: gcalc mpad chr npp (Galculator, Mousepad,
# Chromium, Notepad++ under Wine).  MODE=env:NAME=VALUE passes to t.sh.
# Setup on a board: rd HOST cmd 'CDir ADFS::HardDisc.$.Scratch.starts', then
# rd HOST put t.sh ...Scratch.starts.t/sh and rd HOST put <tstamp> 
# ...Scratch.starts.tstamp E1F (tstamp.c built static for AArch64).
here=$(cd "$(dirname "$0")" && pwd)
RD=$here/../rd; H=$1; P=$2; APPS=${3:-"gcalc mpad chr npp"}
OUTD=${STARTS_OUT:-/tmp/starts-$USER}; mkdir -p $OUTD
killwine() { for id in $($RD $H cmd Tasks | awk '$2 ~ /^wine/ {print $1}'); do $RD $H cmd "Kill $id" >/dev/null 2>&1; done; }
one() {
  out=$($here/slot.sh $H "$@" ${MODE:-sys} 2>&1)
  printf '%-28s %8s ms   %s\n' "$1" "$(echo "$out" | awk '/first window shown/ {print $5}')" \
    "$(echo "$out" | awk '/disk sd0:/ {print $3,$4,$5,$6,$7,$8}' | head -1)" | tee -a $OUTD/table.txt
}
for a in $APPS; do
  case $a in
    gcalc) args=("Apps/Linux/!Galculator" Galculator galculator 20) ;;
    mpad) args=("Apps/Linux/!Mousepad" Mousepad mousepad 25) ;;
    chr) args=("Apps/Linux/!Chromium" Chromium chromium 70) ;;
    npp) args=("Apps/Windows/!NotepadPP" NotepadPP winapp 60) ;;
  esac
  killwine; $RD $H cmd DropCaches >/dev/null 2>&1; sleep 2
  one $P-$a-cold "${args[@]}"; killwine; sleep 2
  one $P-$a-warm1 "${args[@]}"; killwine; sleep 2
  one $P-$a-warm2 "${args[@]}"; killwine; sleep 2
done
