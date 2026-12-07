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
#
# sink.py: a Miracast sink for testing Cast without a TV: MS-MICE's side
# ([MS-MICE] 3.1: port 7250, Source Ready read), then the sink's side of
# the WFD RTSP exchange (M1 to M7, an M13 IDR request part way), the RTP
# received and its transport stream written to a file, then TEARDOWN.
# GStreamer then decodes the stream and the frames are counted.
#
#   sink.py [--seconds N] [--out cast.ts] [--name Name] [--publish]
#           [--want 1280x720] [--png frames-%d.png]
#
# --publish advertises _display._tcp with avahi-publish, so the board's
# browse finds it as it would a Windows PC.

import argparse
import os
import re
import socket
import struct
import subprocess
import sys
import time


def log(*a):
    print("sink:", *a, flush=True)


def read_mice(conn):
    head = conn.recv(4, socket.MSG_WAITALL)
    if len(head) < 4:
        return None
    size, version, command = struct.unpack(">HBB", head)
    body = conn.recv(size - 4, socket.MSG_WAITALL) if size > 4 else b""
    tlvs = {}
    i = 0
    while i + 3 <= len(body):
        t, l = body[i], struct.unpack(">H", body[i + 1:i + 3])[0]
        tlvs[t] = body[i + 3:i + 3 + l]
        i += 3 + l
    return version, command, tlvs


class Rtsp:
    def __init__(self, sock):
        self.s = sock
        self.buf = b""
        self.cseq = 1

    def read(self, timeout=10.0):
        self.s.settimeout(timeout)
        while True:
            m = self.take()
            if m is not None:
                return m
            data = self.s.recv(65536)
            if not data:
                return None
            self.buf += data

    def take(self):
        end = self.buf.find(b"\r\n\r\n")
        if end < 0:
            return None
        head = self.buf[:end].decode("latin-1")
        lines = head.split("\r\n")
        hdrs = {}
        for l in lines[1:]:
            if ":" in l:
                k, v = l.split(":", 1)
                hdrs[k.strip().lower()] = v.strip()
        n = int(hdrs.get("content-length", "0"))
        if len(self.buf) < end + 4 + n:
            return None
        body = self.buf[end + 4:end + 4 + n].decode("latin-1")
        self.buf = self.buf[end + 4 + n:]
        return lines[0], hdrs, body

    def send(self, text):
        self.s.sendall(text.encode("latin-1"))

    def reply(self, cseq, extra="", body=""):
        t = "RTSP/1.0 200 OK\r\nCSeq: %s\r\n%s" % (cseq, extra)
        if body:
            t += "Content-Type: text/parameters\r\nContent-Length: %d\r\n" % len(body)
        self.send(t + "\r\n" + body)

    def request(self, method, uri, extra="", body=""):
        self.cseq += 1
        t = "%s %s RTSP/1.0\r\nCSeq: %d\r\n%s" % (method, uri, self.cseq, extra)
        if body:
            t += "Content-Type: text/parameters\r\nContent-Length: %d\r\n" % len(body)
        self.send(t + "\r\n" + body)
        return self.cseq


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seconds", type=float, default=15)
    ap.add_argument("--out", default="cast.ts")
    ap.add_argument("--name", default="Test sink")
    ap.add_argument("--publish", action="store_true")
    ap.add_argument("--rtp", type=int, default=15550)
    ap.add_argument("--port", type=int, default=7250)
    ap.add_argument("--png", default="")
    ap.add_argument("--wait", type=float, default=600)
    a = ap.parse_args()

    pub = None
    if a.publish:
        pub = subprocess.Popen(["avahi-publish", "-s", a.name, "_display._tcp", str(a.port),
                                "container_id={8F3D2E1A-0000-4000-8000-0000CA570001}"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        log("advertised _display._tcp as", repr(a.name))
    ls = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ls.bind(("", a.port))
    ls.listen(1)
    ls.settimeout(a.wait)
    log("listening on %d" % a.port)
    try:
        mice, peer = ls.accept()
    except socket.timeout:
        log("no source came")
        return 2
    log("MS-MICE connection from", peer[0])
    m = read_mice(mice)
    if m is None or m[1] != 1:
        log("FAIL: no Source Ready:", m)
        return 1
    name = m[2].get(0, b"").decode("utf-16-le", "replace")
    port = struct.unpack(">H", m[2].get(2, b"\x1c\x44"))[0]
    log("Source Ready: name %r, RTSP port %d, source id %s" % (name, port, m[2].get(3, b"").hex()))

    s = socket.create_connection((peer[0], port), timeout=10)
    r = Rtsp(s)
    local_ip = s.getsockname()[0]
    us = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    us.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 << 20)
    us.bind(("", a.rtp))

    session = None
    m2_sent = setup_sent = play_sent = None
    t_play = None
    out = open(a.out, "wb")
    packets = bytes_ = 0
    seen = set()
    idr_sent = False
    stop_at = None
    ok = False
    s.setblocking(True)
    while True:
        # RTSP from the source, or the stream.
        import select
        rd, _, _ = select.select([s, us], [], [], 0.5)
        if us in rd:
            while True:
                try:
                    pkt = us.recv(2048, socket.MSG_DONTWAIT)
                except BlockingIOError:
                    break
                packets += 1
                bytes_ += len(pkt)
                out.write(pkt[12:])
        if s in rd:
            msg = r.read()
            if msg is None:
                log("source closed RTSP")
                break
            first, h, body = msg
            cseq = h.get("cseq", "0")
            if first.startswith("RTSP/1.0"):
                seen.add("reply %s" % cseq)
                if setup_sent and cseq == str(setup_sent):
                    session = h.get("session", "").split(";")[0]
                    log("M6 reply: Session %s, %s" % (session, h.get("transport")))
                    play_sent = r.request("PLAY", "rtsp://%s/wfd1.0/streamid=0" % peer[0], "Session: %s\r\n" % session)
                    log("M7 PLAY sent")
                elif play_sent and cseq == str(play_sent):
                    log("M7 reply: %s; streaming" % first)
                    t_play = time.time()
                    stop_at = t_play + a.seconds
                continue
            method = first.split(" ")[0]
            if method == "OPTIONS":
                log("M1 OPTIONS from the source:", h.get("require"))
                r.reply(cseq, "Public: org.wfa.wfd1.0, GET_PARAMETER, SET_PARAMETER\r\n")
                m2_sent = r.request("OPTIONS", "*", "Require: org.wfa.wfd1.0\r\n")
            elif method == "GET_PARAMETER":
                if body.strip():
                    log("M3 GET_PARAMETER:", ", ".join(body.split()))
                    rep = ("wfd_content_protection: none\r\n"
                           "wfd_video_formats: 00 00 03 10 0001ffff 1fffffff 00001fff 00 0000 0000 10 none none\r\n"
                           "wfd_audio_codecs: LPCM 00000003 00, AAC 00000001 00\r\n"
                           "wfd_client_rtp_ports: RTP/AVP/UDP;unicast %d 0 mode=play\r\n"
                           "wfd_uibc_capability: none\r\nwfd_standby_resume_capability: none\r\n" % a.rtp)
                    r.reply(cseq, "", rep)
                else:
                    r.reply(cseq)
                    seen.add("M16")
            elif method == "SET_PARAMETER":
                r.reply(cseq)
                if "wfd_trigger_method" in body:
                    trig = re.search(r"wfd_trigger_method:\s*(\S+)", body).group(1)
                    log("M5 trigger:", trig)
                    if trig == "SETUP":
                        setup_sent = r.request("SETUP", "rtsp://%s/wfd1.0/streamid=0" % peer[0],
                                               "Transport: RTP/AVP/UDP;unicast;client_port=%d\r\n" % a.rtp)
                        log("M6 SETUP sent")
                    elif trig == "TEARDOWN":
                        r.request("TEARDOWN", "rtsp://%s/wfd1.0/streamid=0" % peer[0], "Session: %s\r\n" % session)
                        log("source asked for TEARDOWN")
                        ok = True
                        break
                else:
                    log("M4 SET_PARAMETER:", "; ".join(l for l in body.split("\r\n") if l))
            else:
                log("request", method)
                r.reply(cseq)
        if t_play and not idr_sent and time.time() - t_play > 3:
            r.request("SET_PARAMETER", "rtsp://localhost/wfd1.0", "", "wfd_idr_request\r\n")
            idr_sent = True
            log("M13 IDR request sent")
        if stop_at and time.time() > stop_at:
            r.request("TEARDOWN", "rtsp://%s/wfd1.0/streamid=0" % peer[0], "Session: %s\r\n" % session)
            log("TEARDOWN sent after %.0f s" % a.seconds)
            ok = True
            try:
                r.read(2)
            except Exception:
                pass
            break
    out.close()
    secs = (time.time() - t_play) if t_play else 0
    log("received %d RTP packets, %d bytes in %.1f s (%.2f Mbit/s)" %
        (packets, bytes_, secs, bytes_ * 8 / secs / 1e6 if secs else 0))
    try:
        mice.close()
    except Exception:
        pass
    if pub:
        pub.terminate()
    if packets == 0:
        log("FAIL: no stream")
        return 1
    # Decode it: every frame counted.
    p = subprocess.run(["gst-launch-1.0", "-v", "filesrc", "location=" + a.out, "!", "tsdemux", "name=d",
                        "d.", "!", "queue", "!", "h264parse", "!", "avdec_h264", "!", "fakesink", "silent=false",
                        "d.", "!", "queue", "!", "fakesink"],
                       capture_output=True, text=True, timeout=300)
    frames = len(re.findall(r"fakesink0.*chain", p.stdout + p.stderr))
    caps = re.findall(r"video/x-raw, format=\(string\)\w+, width=\(int\)(\d+), height=\(int\)(\d+)", p.stdout)
    log("decoded %d frames%s; %.1f fps over the cast" %
        (frames, " at %sx%s" % caps[-1] if caps else "", frames / secs if secs else 0))
    if a.png:
        subprocess.run(["gst-launch-1.0", "-q", "filesrc", "location=" + a.out, "!", "tsdemux", "!", "h264parse",
                        "!", "avdec_h264", "!", "videoconvert", "!", "videorate", "!",
                        "video/x-raw,framerate=1/2", "!", "pngenc", "!", "multifilesink", "location=" + a.png],
                       capture_output=True, timeout=300)
        log("frames written to", a.png)
    return 0 if ok and frames > 0 else 1


if __name__ == "__main__":
    sys.exit(main())
