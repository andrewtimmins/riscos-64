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
# lpd.py PORT OUTDIR RAWPORT: a printer for test/run, written from RFC 1179:
# one LPR job received on PORT (its control file and data file saved in
# OUTDIR, each subcommand acknowledged with a zero byte), and one raw job
# on RAWPORT (port 9100's way: the bytes until the close).

import os
import socket
import sys
import threading


def line(c):
    b = b""
    while not b.endswith(b"\n"):
        ch = c.recv(1)
        if not ch:
            break
        b += ch
    return b


def exact(c, n):
    b = b""
    while len(b) < n:
        ch = c.recv(n - len(b))
        if not ch:
            break
        b += ch
    return b


def lpr(port, out):
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("127.0.0.1", port))
    s.listen(1)
    c, _ = s.accept()
    first = line(c)
    open(os.path.join(out, "queue"), "wb").write(first[1:-1])
    c.send(b"\0")
    while True:
        sub = line(c)
        if not sub:
            break
        size, name = sub[1:-1].split(b" ", 1)
        c.send(b"\0")
        data = exact(c, int(size))
        exact(c, 1)
        open(os.path.join(out, name.decode()), "wb").write(data)
        c.send(b"\0")
    c.close()


def raw(port, out):
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("127.0.0.1", port))
    s.listen(1)
    c, _ = s.accept()
    data = b""
    while True:
        b = c.recv(65536)
        if not b:
            break
        data += b
    open(os.path.join(out, "raw"), "wb").write(data)
    c.close()


t1 = threading.Thread(target=lpr, args=(int(sys.argv[1]), sys.argv[2]))
t2 = threading.Thread(target=raw, args=(int(sys.argv[3]), sys.argv[2]))
t1.start()
t2.start()
t1.join()
t2.join()
