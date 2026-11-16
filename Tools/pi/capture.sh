#!/bin/sh
# Keep reading the Pi's serial line into the log, reopening the port
# whenever the adapter re-enumerates (it does when the Pi power-cycles).
LOG=$1
while true; do
  if [ -r /dev/ttyUSB0 ]; then
    stty -F /dev/ttyUSB0 115200 cs8 -cstopb -parenb raw -echo -echoe -echok -crtscts 2>/dev/null
    printf '\n=== port opened %s ===\n' "$(date '+%H:%M:%S')" >> "$LOG"
    cat /dev/ttyUSB0 >> "$LOG"
  fi
  sleep 1
done
