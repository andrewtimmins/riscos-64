#!/bin/sh
# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# run.sh BOARD HOSTIP LABEL [COUNT] [IFACE]: UDP round trips, 1 to 60 KB
# each way, between a board and this host (Tools.pi.udpsweep, 15/12/2026).
#
# udpecho.py answers on port 47999 here, with the host's capture of the
# board's UDP (tcpdump on IFACE, sudo) in udpsweep-LABEL.pcap; udpsweep
# (built by build.sh) is put on the card as $.Scratch.udpsweep, run with
# *WimpTask, its results written to $.Scratch.udpsweep-out, fetched into
# udpsweep-LABEL.txt here, then both deleted.  *EtherGEMInfo (where the
# board has it) before and after, into the same file.
set -e
B=$1; H=$2; L=$3; N=${4:-200}; IF=${5:-enx5c857e3f6fef}
[ -n "$B" ] && [ -n "$H" ] && [ -n "$L" ] || { echo "run.sh BOARD HOSTIP LABEL [COUNT] [IFACE]"; exit 2; }
HERE=$(cd "$(dirname "$0")" && pwd)
RDT=${RD_TOOL:-$HERE/../rd}
RD="$RDT $B"
OUT='ADFS::HardDisc.$.Scratch.udpsweep-out'
TXT="$HERE/udpsweep-$L.txt"
[ -x "$HERE/udpsweep" ] || sh "$HERE/build.sh"
sudo -n tcpdump -i "$IF" -n -s 96 -w "$HERE/udpsweep-$L.pcap" "host $B and udp" 2>/dev/null &
TD=$!
python3 -I "$HERE/udpecho.py" 47999 60 &
EP=$!
trap 'kill $EP 2>/dev/null; sudo -n kill $TD 2>/dev/null || true' EXIT
sleep 1
$RD put "$HERE/udpsweep" 'ADFS::HardDisc.$.Scratch.udpsweep' E1F
$RD cmd "Delete $OUT" >/dev/null 2>&1 || true
$RD cmd "EtherGEMInfo" > "$HERE/udpsweep-$L.gem-before" 2>&1 || true
$RD cmd "WimpTask ADFS::HardDisc.\$.Scratch.udpsweep $H 47999 $N /ADFS/HardDisc/Scratch/udpsweep-out"
i=0
while :; do
  sleep 3
  i=$((i + 3))
  if $RD get "$OUT" "$TXT" >/dev/null 2>&1 && grep -q "^udpsweep: done" "$TXT"; then
    break
  fi
  [ $i -lt 600 ] || { echo "run.sh: no last line after 10 minutes"; break; }
done
$RD cmd "EtherGEMInfo" > "$HERE/udpsweep-$L.gem-after" 2>&1 || true
cat "$TXT"
$RD cmd "Delete $OUT" >/dev/null 2>&1 || true
$RD cmd 'Delete ADFS::HardDisc.$.Scratch.udpsweep' >/dev/null 2>&1 || true
