#!/usr/bin/env python3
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
"""udpecho.py PORT [SECONDS]: udpsweep's other end.  Each datagram's first
four bytes (its sequence number) come back at the front of a reply as long
as its next four bytes (little-endian) say, at most 65507."""
import socket
import struct
import sys

port = int(sys.argv[1])
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 << 20)
s.setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, 4 << 20)
s.bind(("0.0.0.0", port))
s.settimeout(float(sys.argv[2]) if len(sys.argv) > 2 else 600.0)
fill = bytes((i * 7 + 3) & 255 for i in range(65536))
try:
    while True:
        data, peer = s.recvfrom(65536)
        if len(data) < 8:
            continue
        want = min(max(struct.unpack("<I", data[4:8])[0], 8), 65507)
        s.sendto(data[:4] + fill[4:want], peer)
except socket.timeout:
    pass
