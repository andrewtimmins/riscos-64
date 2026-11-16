#!/bin/sh
# zreload.sh <ModuleTitle> <local module file> [<after command>]: ZMODEM the
# module to the Pi's RAM disc, *RMKill/*RMLoad it, print what the Pi said.
S=${PI_WORK:-/tmp/pi}
LOG=${PI_LOG:-$S/pi-serial.log}
title=$1; file=$2; after=$3
$(dirname "$0")/zsend.sh "$file" "RAM::RamDisc0.\$.$title" FFA | head -1
n=$(wc -c < $LOG)
printf 'RMKill %s\r' "$title" > /dev/ttyUSB0; sleep 3
printf 'RMLoad RAM::RamDisc0.$.%s\r' "$title" > /dev/ttyUSB0; sleep 14
if [ -n "$after" ]; then printf '%s\r' "$after" > /dev/ttyUSB0; sleep 8; fi
tail -c +$((n+1)) "$LOG" | tr -d '\r' | grep -av '^$' | grep -avE 'Kernel: (memory|processes)' | cut -c1-220
