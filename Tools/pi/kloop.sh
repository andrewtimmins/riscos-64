#!/bin/sh
# kloop.sh <kernel image>: wait for the Pi's prompt, send the kernel to RAM at
# 921600, verify the receiver's own CRC-32 line against the file (the line's
# start is sometimes lost as the port changes rate back, so the CRC and the
# file name are what is matched),
# back up the card's kernel, copy the new one over, *Reboot, wait for the
# desktop.  Exit 0 only when the new kernel is at the desktop.
S=${PI_WORK:-/tmp/pi}
LOG=${PI_LOG:-$S/pi-serial.log}
HERE=$(dirname "$0")
L=$LOG; K=$1
bytes=$(wc -c < "$K"); crc=$(python3 -c "import zlib,sys;print('%08X'%(zlib.crc32(open(sys.argv[1],'rb').read())&0xFFFFFFFF))" "$K")
for i in $(seq 1 30); do n=$(wc -c < $L); printf 'Echo alive %s\r' "$i" > /dev/ttyUSB0; sleep 4; tail -c +$((n+1)) $L | grep -aq "alive $i" && break; done
tail -c +$((n+1)) $L | grep -aq "alive $i" || { echo "NO ANSWER from the Pi"; exit 1; }
t0=$(date +%s); n0=$(wc -c < $L); $HERE/zsend.sh "$K" 'RAM::RamDisc0.$.K' FFD 921600 | head -1 | tee $S/zsend.last; szrc=$(grep -q 'sz exit 0' $S/zsend.last && echo 0 || echo 1)
sleep 3
verified=0
if { tr -d '\r' < $S/pi-during.log; tail -c +$((n0+1)) $L | tr -d '\r'; } | grep -aq "bytes to RAM::RamDisc0.\$.K, type &FFD, CRC-32 &$crc"; then verified=1; fi
# The receiver's line is sometimes lost in the change of rate; sz's exit 0 is
# ZMODEM's own word that every subpacket's CRC-32 was acknowledged, so with it
# the file's size on the Pi is enough.
if [ $verified = 0 ] && [ $szrc = 0 ]; then
  k=$(wc -c < $L); printf 'FileInfo RAM::RamDisc0.$.K\r' > /dev/ttyUSB0; sleep 3
  tail -c +$((k+1)) $L | tr -d '\r' | grep -av FileInfo | grep -aq "$bytes\|$(printf '%X' $bytes)" && verified=1
fi
if [ $verified = 0 ]; then
  echo "RECEIVE NOT VERIFIED: $({ tr -d '\r' < $S/pi-during.log; tail -c +$((n0+1)) $L | tr -d '\r'; } | grep -a 'Receive:' | tail -1 | cut -c1-160)"; exit 1; fi
echo "verified $bytes bytes, CRC $crc, in $(( $(date +%s) - t0 )) s"
m=$(wc -c < $L); printf 'Copy FatFS::HardDisc.$.KERNEL8/IMG FatFS::HardDisc.$.KERNEL8/OLD ~CF\r' > /dev/ttyUSB0
for i in $(seq 1 60); do sleep 2; tail -c +$((m+1)) $L | tr -d '\r' | grep -aq '^\*$\|could not' && break; done
m=$(wc -c < $L); printf 'Copy RAM::RamDisc0.$.K FatFS::HardDisc.$.KERNEL8/IMG ~CF\r' > /dev/ttyUSB0
for i in $(seq 1 150); do sleep 2; tail -c +$((m+1)) $L | tr -d '\r' | grep -aq '^\*$\|could not' && break; done
tail -c +$((m+1)) $L | tr -d '\r' | grep -aqiE 'could not|failed|full|no room|not found|error' && { echo "COPY FAILED: $(tail -c +$((m+1)) $L | tr -d '\r' | grep -aiE 'could not|failed|full|no room|not found|error|SD:' | head -2)"; exit 1; }
# The file on the card must be the whole kernel: a card that was full (27/10,
# three screenshots on a 48 MB partition) took a kernel cut short, and the
# board did not boot.
k=$(wc -c < $L); printf 'FileInfo FatFS::HardDisc.$.KERNEL8/IMG\r' > /dev/ttyUSB0; sleep 3
tail -c +$((k+1)) $L | tr -d '\r' | grep -av FileInfo | grep -aq "$(printf '%08X' $bytes)" || { echo "COPY NOT THE WHOLE KERNEL: $(tail -c +$((k+1)) $L | tr -d '\r' | grep -a 'KERNEL8' | head -1 | cut -c1-120)"; exit 1; }
m=$(wc -c < $L); printf 'Reboot\r' > /dev/ttyUSB0
until tail -c +$((m+1)) $L | grep -aq 'HAL_Init: USB power'; do sleep 2; done
until tail -c +$((m+1)) $L | grep -aqE 'ResFiler: in the background'; do sleep 2; done
echo "desktop at $(date +%T)"; exit 0
