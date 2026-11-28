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
# davserver.py: a small WebDAV server (RFC 4918 class 1) in Python's
# standard library alone, for testing the WebDAV and CloudFS modules from
# the boards (Doc.Plans.CloudDrives 8).  Not for real use.
#
#   davserver.py ROOT PORT USER PASSWORDFILE [--bind ADDR]
#
# Serves ROOT at http://ADDR:PORT/ with Digest authentication (RFC 7616,
# MD5, qop=auth), which the module uses over plain http (it never sends
# Basic unprotected).  PROPFIND (depth 0 and 1, with RFC 4331 quota), GET
# and HEAD (with Range), PUT, MKCOL, DELETE, MOVE and COPY (Overwrite),
# OPTIONS.  HTTP/1.1 keep-alive.  Each request is logged on stderr.

import email.utils
import hashlib
import html
import os
import secrets
import shutil
import sys
import threading
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = USER = PASSWORD = None
REALM = "davserver"
NONCES = set()
LOCK = threading.Lock()


def md5(s):
    return hashlib.md5(s.encode()).hexdigest()


def etag_of(st):
    return '"%x-%x"' % (st.st_mtime_ns, st.st_size)


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    server_version = "davserver/1"

    def log_message(self, fmt, *args):
        sys.stderr.write("%s %s\n" % (self.address_string(), fmt % args))

    # --- helpers ---------------------------------------------------------
    def local(self, path=None):
        p = urllib.parse.urlsplit(path if path is not None else self.path).path
        p = urllib.parse.unquote(p)
        parts = [x for x in p.split("/") if x not in ("", ".")]
        if ".." in parts:
            return None
        return os.path.join(ROOT, *parts)

    def body(self):
        n = int(self.headers.get("Content-Length") or 0)
        data = b""
        while len(data) < n:
            chunk = self.rfile.read(min(65536, n - len(data)))
            if not chunk:
                break
            data += chunk
        return data

    def reply(self, code, data=b"", ctype=None, extra=None):
        self.send_response(code)
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        if ctype:
            self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if data and self.command != "HEAD":
            self.wfile.write(data)

    def authorised(self):
        h = self.headers.get("Authorization", "")
        if h.startswith("Digest "):
            f = {}
            for part in _split(h[7:]):
                k, _, v = part.partition("=")
                f[k.strip()] = v.strip().strip('"')
            with LOCK:
                known = f.get("nonce") in NONCES
            if known and f.get("username") == USER:
                ha1 = md5("%s:%s:%s" % (USER, REALM, PASSWORD))
                ha2 = md5("%s:%s" % (self.command, f.get("uri", "")))
                if f.get("qop") == "auth":
                    want = md5("%s:%s:%s:%s:auth:%s" % (ha1, f["nonce"], f.get("nc", ""),
                                                        f.get("cnonce", ""), ha2))
                else:
                    want = md5("%s:%s:%s" % (ha1, f["nonce"], ha2))
                if secrets.compare_digest(want, f.get("response", "")):
                    return True
        nonce = secrets.token_hex(16)
        with LOCK:
            NONCES.add(nonce)
        self.body()
        self.reply(401, b"", None, {"WWW-Authenticate":
                   'Digest realm="%s", qop="auth", algorithm=MD5, nonce="%s"' % (REALM, nonce)})
        return False

    def prop_xml(self, href, path):
        st = os.stat(path)
        isdir = os.path.isdir(path)
        props = ["<D:resourcetype>%s</D:resourcetype>" % ("<D:collection/>" if isdir else ""),
                 "<D:getlastmodified>%s</D:getlastmodified>" %
                 email.utils.formatdate(st.st_mtime, usegmt=True),
                 "<D:getetag>%s</D:getetag>" % etag_of(st)]
        if not isdir:
            props.append("<D:getcontentlength>%d</D:getcontentlength>" % st.st_size)
        else:
            du = shutil.disk_usage(ROOT)
            props.append("<D:quota-available-bytes>%d</D:quota-available-bytes>" % du.free)
            props.append("<D:quota-used-bytes>%d</D:quota-used-bytes>" % (du.total - du.free))
        return ("<D:response><D:href>%s</D:href><D:propstat><D:prop>%s</D:prop>"
                "<D:status>HTTP/1.1 200 OK</D:status></D:propstat></D:response>" %
                (html.escape(href), "".join(props)))

    # --- methods ---------------------------------------------------------
    def do_OPTIONS(self):
        if not self.authorised():
            return
        self.reply(200, b"", None, {"DAV": "1", "Allow":
                   "OPTIONS, GET, HEAD, PUT, DELETE, PROPFIND, MKCOL, MOVE, COPY"})

    def do_PROPFIND(self):
        if not self.authorised():
            return
        self.body()
        p = self.local()
        if p is None or not os.path.exists(p):
            return self.reply(404)
        depth = self.headers.get("Depth", "1")
        href = urllib.parse.urlsplit(self.path).path
        out = [self.prop_xml(href, p)]
        if os.path.isdir(p) and depth != "0":
            base = href if href.endswith("/") else href + "/"
            for name in sorted(os.listdir(p)):
                full = os.path.join(p, name)
                h = base + urllib.parse.quote(name) + ("/" if os.path.isdir(full) else "")
                out.append(self.prop_xml(h, full))
        data = ('<?xml version="1.0" encoding="utf-8"?>\n<D:multistatus xmlns:D="DAV:">%s'
                '</D:multistatus>\n' % "".join(out)).encode()
        self.reply(207, data, 'application/xml; charset="utf-8"')

    def do_GET(self):
        if not self.authorised():
            return
        p = self.local()
        if p is None or not os.path.isfile(p):
            return self.reply(404)
        st = os.stat(p)
        with open(p, "rb") as f:
            data = f.read()
        rng = self.headers.get("Range")
        if rng and rng.startswith("bytes="):
            a, _, b = rng[6:].partition("-")
            a = int(a)
            b = min(int(b) if b else len(data) - 1, len(data) - 1)
            if a >= len(data):
                return self.reply(416, b"", None, {"Content-Range": "bytes */%d" % len(data)})
            return self.reply(206, data[a:b + 1], "application/octet-stream",
                              {"ETag": etag_of(st),
                               "Content-Range": "bytes %d-%d/%d" % (a, b, len(data))})
        self.reply(200, data, "application/octet-stream", {"ETag": etag_of(st)})

    do_HEAD = do_GET

    def do_PUT(self):
        if not self.authorised():
            return
        p = self.local()
        data = self.body()
        if p is None or os.path.isdir(p):
            return self.reply(405)
        if not os.path.isdir(os.path.dirname(p)):
            return self.reply(409)
        existed = os.path.exists(p)
        tmp = p + ".davserver-tmp"
        with open(tmp, "wb") as f:
            f.write(data)
        os.replace(tmp, p)
        self.reply(204 if existed else 201, b"", None, {"ETag": etag_of(os.stat(p))})

    def do_MKCOL(self):
        if not self.authorised():
            return
        self.body()
        p = self.local()
        if p is None or os.path.exists(p):
            return self.reply(405)
        if not os.path.isdir(os.path.dirname(p.rstrip("/"))):
            return self.reply(409)
        os.mkdir(p)
        self.reply(201)

    def do_DELETE(self):
        if not self.authorised():
            return
        self.body()
        p = self.local()
        if p is None or p.rstrip("/") == ROOT.rstrip("/"):
            return self.reply(403)
        if not os.path.exists(p):
            return self.reply(404)
        if os.path.isdir(p):
            shutil.rmtree(p)
        else:
            os.remove(p)
        self.reply(204)

    def move_or_copy(self, move):
        if not self.authorised():
            return
        self.body()
        p = self.local()
        dest = self.headers.get("Destination", "")
        q = self.local(dest) if dest else None
        if p is None or q is None or not os.path.exists(p):
            return self.reply(404 if p is not None and q is not None else 400)
        if not os.path.isdir(os.path.dirname(q.rstrip("/"))):
            return self.reply(409)
        existed = os.path.exists(q)
        if existed and self.headers.get("Overwrite", "T").upper() == "F":
            return self.reply(412)
        if existed:
            shutil.rmtree(q) if os.path.isdir(q) else os.remove(q)
        if move:
            os.rename(p, q)
        elif os.path.isdir(p):
            shutil.copytree(p, q)
        else:
            shutil.copy2(p, q)
        self.reply(204 if existed else 201)

    def do_MOVE(self):
        self.move_or_copy(True)

    def do_COPY(self):
        self.move_or_copy(False)


def _split(s):
    """Comma-separated key=value pairs, commas inside quotes kept."""
    out, cur, q = [], "", False
    for ch in s:
        if ch == '"':
            q = not q
        if ch == "," and not q:
            out.append(cur)
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur)
    return out


def main():
    global ROOT, USER, PASSWORD
    args = sys.argv[1:]
    bind = "0.0.0.0"
    if "--bind" in args:
        i = args.index("--bind")
        bind = args[i + 1]
        del args[i:i + 2]
    if len(args) != 4:
        sys.exit("usage: davserver.py ROOT PORT USER PASSWORDFILE [--bind ADDR]")
    ROOT = os.path.abspath(args[0])
    USER = args[2]
    with open(args[3]) as f:
        PASSWORD = f.read().strip()
    os.makedirs(ROOT, exist_ok=True)
    srv = ThreadingHTTPServer((bind, int(args[1])), Handler)
    srv.daemon_threads = True
    sys.stderr.write("davserver: %s on http://%s:%s/\n" % (ROOT, bind, args[1]))
    srv.serve_forever()


if __name__ == "__main__":
    main()
