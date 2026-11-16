#!/bin/bash
# zget.sh <remote path> <local file> [<baud>]: fetch a file from the Pi's
# *Send (ZMODEM) with rz, pausing the capture while rz owns the port, as
# zsend.sh does for sz.  rz writes the file under the leaf name the Pi
# sends, in a directory of its own, and it is moved to <local file> after.
S=${PI_WORK:-/tmp/pi}
LOG=${PI_LOG:-$S/pi-serial.log}
remote=$1; file=$2; baud=${3:-}
me=$$; for p in $(pgrep -f "capture[.]sh"); do [ "$p" != "$me" ] && [ "$p" != "$PPID" ] && kill $p 2>/dev/null; done; pkill -x cat; sleep 1
stty -F /dev/ttyUSB0 115200 cs8 -cstopb -parenb raw -echo -echoe -echok -crtscts
printf '\r' > /dev/ttyUSB0; sleep 0.5
printf 'Send %s %s\r' "$remote" "$baud" > /dev/ttyUSB0; sleep 1.5
[ -n "$baud" ] && stty -F /dev/ttyUSB0 $baud
rm -rf $S/rx; mkdir -p $S/rx
t0=$(date +%s)
(cd $S/rx && timeout 1500 rz -b -y -vv < <(stdbuf -o0 cat /dev/ttyUSB0 | tee $S/pi-during.log) > /dev/ttyUSB0 2> $S/rz.err); rc=$?; pkill -x cat
[ -n "$baud" ] && sleep 0.5 && stty -F /dev/ttyUSB0 115200
t1=$(date +%s)
sleep 1; nohup sh $(dirname "$0")/capture.sh $LOG > /dev/null 2>&1 &
sleep 2
got=$(ls $S/rx 2>/dev/null | head -1)
if [ -n "$got" ]; then
  mv "$S/rx/$got" "$file"
  # Fetched, so gone from the Pi: three screenshots left behind filled the
  # card's 48 MB partition and a kernel copied after them was cut short.
  printf 'Delete %s\r' "$remote" > /dev/ttyUSB0; sleep 2
  echo "rz exit $rc in $((t1-t0)) s; $(wc -c < "$file") bytes to $file; crc $(python3 -c "import zlib,sys;print('%08X'%(zlib.crc32(open(sys.argv[1],'rb').read())&0xFFFFFFFF))" "$file")"
else
  echo "rz exit $rc in $((t1-t0)) s; nothing received"
fi
tail -c 2000 $LOG | tr -d '\r' | grep -a 'Send:' | tail -2 | cut -c1-200
