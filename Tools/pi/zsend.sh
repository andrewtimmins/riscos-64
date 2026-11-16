#!/bin/bash
# zsend.sh <local file> <remote path> [<type hex>]: send a file to the Pi's
# *Receive (ZMODEM) with sz, pausing the capture while sz owns the port.
S=${PI_WORK:-/tmp/pi}
LOG=${PI_LOG:-$S/pi-serial.log}
file=$1; remote=$2; type=${3:-FFD}; baud=${4:-}
me=$$; for p in $(pgrep -f "capture[.]sh"); do [ "$p" != "$me" ] && [ "$p" != "$PPID" ] && kill $p 2>/dev/null; done; pkill -x cat; sleep 1
stty -F /dev/ttyUSB0 115200 cs8 -cstopb -parenb raw -echo -echoe -echok -crtscts
printf '\r' > /dev/ttyUSB0; sleep 0.5
printf 'Receive %s %s %s\r' "$remote" "$type" "$baud" > /dev/ttyUSB0; sleep 1.5
[ -n "$baud" ] && stty -F /dev/ttyUSB0 $baud
t0=$(date +%s)
# sz reads the port through a pipe (its own open of the port made the
# receiver see cancels), from a process substitution rather than a pipeline:
# a pipeline only ends when the port\'s cat ends, which it never does if the
# Pi says nothing after the transfer (it hung once, 27/10), so the cat is
# killed as soon as sz is done.
timeout 1500 sz -b -vv "$file" < <(stdbuf -o0 cat /dev/ttyUSB0 | tee $S/pi-during.log) > /dev/ttyUSB0 2> $S/sz.err; rc=$?; pkill -x cat
[ -n "$baud" ] && sleep 0.5 && stty -F /dev/ttyUSB0 115200
t1=$(date +%s)
sleep 1; nohup sh $(dirname "$0")/capture.sh $LOG > /dev/null 2>&1 &
sleep 2
echo "sz exit $rc in $((t1-t0)) s; $(wc -c < "$file") bytes; crc $(python3 -c "import zlib,sys;print('%08X'%(zlib.crc32(open(sys.argv[1],'rb').read())&0xFFFFFFFF))" "$file")"
tail -c 2000 $LOG | tr -d '\r' | grep -a 'Receive:' | tail -2 | cut -c1-200
