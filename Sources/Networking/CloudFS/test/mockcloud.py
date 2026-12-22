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
# mockcloud.py: stand-ins for the parts of Microsoft Graph (OneDrive),
# the Dropbox API v2, the Google Drive API v3, pCloud's API and Box's
# Content API 2.0 that CloudFS uses, and
# their OAuth token endpoints, in Python's standard library alone, so that
# (with each service's upload session, Google's own documents exported,
# and conditional writes where the service has them)
# the whole module can be proved on a board (Doc.Plans.CloudDrives 8)
# without client IDs or real accounts.  Written from the services'
# published API references; it is a test double, not the services, and
# passing against it proves CloudFS's half only.
#
#   mockcloud.py ROOT PORT [--bind ADDR]
#
# ROOT/onedrive, dropbox, gdrive, pcloud and box are the drives.  Plain
# http (the module's -Test address).  Tokens: the device flow answers
# "authorization_pending" once, then gives an access token valid for 130 s
# and a refresh token; every renewal gives a new access token and a NEW
# refresh token, the old one refused from then on (as Box and Microsoft
# do).  GET /mock/expire makes every access token refused once (a 401),
# to prove renewal; GET /mock/stats says what happened.  OneDrive listings
# are paged five at a time (@odata.nextLink), downloads redirected (302).
#
# For OnlineAccounts (Doc.Plans.OnlineAccounts 3): the authorisation code
# flow too.  GET on any service's authorize path answers 302 to the
# redirect_uri with a code and the state (as if the person had signed in
# and allowed it); the code is good once, for that redirect_uri and, with
# PKCE, only with the verifier whose S256 is the challenge.  A refresh's
# scope is recorded (/mock/stats "last_scope", Microsoft's per-resource
# tokens); the token reply carries an unsigned id_token with
# mock@example.com.  /.well-known/openid-configuration describes this
# server (OIDC discovery); the revoke paths forget a refresh token.

import email.utils
import hashlib
import json
import os
import secrets
import shutil
import sys
import threading
import time
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = None
LOCK = threading.Lock()
ACCESS = {}          # token -> expiry time
REFRESH = set()      # refresh tokens still good
GRANTED = {}         # refresh token -> the scope it was granted
DEVICE = {}          # device_code -> polls so far
DEVICE_SCOPE = {}    # device_code -> the scope asked for
DEVICE_POLLS = [2]   # polls before the person has signed in (GET /mock/devicewait?n=)
CODES = {}           # authorisation code -> (redirect_uri, code_challenge)
DOWNLOADS = {}       # one-time download id -> local path
GIDS = {}            # google id -> local path
BUSY = [0]          # the next requests answered 429 (GET /mock/busy?n=)
STATS = {"codes": 0, "pkce_ok": 0, "pkce_bad": 0, "revoked": 0, "last_scope": "", "busy": 0, "renewals": 0, "refused_refresh": 0, "401": 0, "redirects": 0, "requests": 0,
         "sessions": 0, "pieces": 0, "drops": 0, "conflicts": 0, "exports": 0}
DROP = [0]           # the next upload pieces dropped unanswered (GET /mock/drop?n=)
SESS = {}            # upload session id -> {"path", "length", "data", "parts", ...}
PAGE = 5


def iso(t):
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(t))


def b64u(b):
    import base64
    return base64.urlsafe_b64encode(b).decode().rstrip("=")


def new_tokens(scope=None):
    # the scope granted is the scope asked for (RFC 6749 5.1); a refresh
    # may name fewer than its token has (6), never more
    a = "AT-" + secrets.token_hex(8)
    r = "RT-" + secrets.token_hex(8)
    ACCESS[a] = time.time() + 130
    REFRESH.add(r)
    GRANTED[r] = scope if scope is not None else "x"
    idt = b64u(b'{"alg":"none"}') + "." + b64u(b'{"email":"mock@example.com","sub":"1"}') + "."
    return {"token_type": "Bearer", "access_token": a, "refresh_token": r, "expires_in": 130,
            "scope": GRANTED[r], "id_token": idt}


def gid_of(path):
    for k, v in GIDS.items():
        if v == path:
            return k
    k = "g" + hashlib.sha1(path.encode()).hexdigest()[:16]
    GIDS[k] = path
    return k


class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        sys.stderr.write("%s\n" % (fmt % args))

    def body(self):
        n = int(self.headers.get("Content-Length") or 0)
        data = b""
        while len(data) < n:
            c = self.rfile.read(min(65536, n - len(data)))
            if not c:
                break
            data += c
        return data

    def send(self, code, data=b"", ctype="application/json", extra=None):
        if isinstance(data, (dict, list)):
            data = json.dumps(data).encode()
        self.send_response(code)
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        if data:
            self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if data and self.command != "HEAD":
            self.wfile.write(data)

    def dropped(self):
        """An upload piece answered by closing the connection (GET /mock/drop)."""
        with LOCK:
            d = DROP[0] > 0
            if d:
                DROP[0] -= 1
                STATS["drops"] += 1
        if d:
            self.close_connection = True
        return d

    def new_session(self, **kw):
        sid = "S" + secrets.token_hex(8)
        with LOCK:
            SESS[sid] = dict(data=bytearray(), **kw)
            STATS["sessions"] += 1
        return sid

    def take_piece(self, sess, start, data):
        """Bytes at start: kept if they follow on; False if out of order."""
        if start != len(sess["data"]):
            return False
        sess["data"] += data
        STATS["pieces"] += 1
        return True

    @staticmethod
    def write_file(full, data):
        with open(full + ".tmp", "wb") as f:
            f.write(data)
        os.replace(full + ".tmp", full)

    def authorised(self):
        with LOCK:
            busy = BUSY[0] > 0
            if busy:
                BUSY[0] -= 1
                STATS["busy"] += 1
        if busy:
            self.send(429, {"error": "too many requests"}, extra={"Retry-After": "1"})
            return False
        h = self.headers.get("Authorization", "")
        tok = h[7:] if h.startswith("Bearer ") else ""
        with LOCK:
            ok = tok in ACCESS and ACCESS[tok] > time.time()
        if not ok:
            STATS["401"] += 1
            self.send(401, {"error": {"code": "InvalidAuthenticationToken"}})
        return ok

    # --- OAuth ---------------------------------------------------------------
    def token(self, form):
        g = form.get("grant_type", [""])[0]
        with LOCK:
            if g.endswith("device_code"):
                dc = form.get("device_code", [""])[0]
                if dc not in DEVICE:
                    return self.send(400, {"error": "expired_token"})
                DEVICE[dc] += 1
                if DEVICE[dc] < DEVICE_POLLS[0]:
                    return self.send(400, {"error": "authorization_pending"})
                sc = DEVICE_SCOPE.pop(dc, None)
                del DEVICE[dc]
                return self.send(200, new_tokens(sc))
            if g == "refresh_token":
                STATS["last_scope"] = form.get("scope", [""])[0]
                rt = form.get("refresh_token", [""])[0]
                if rt not in REFRESH:
                    STATS["refused_refresh"] += 1
                    return self.send(400, {"error": "invalid_grant"})
                REFRESH.discard(rt)
                had = GRANTED.pop(rt, "x")
                want = form.get("scope", [""])[0]
                if want and had != "x" and not set(want.split()) <= set(had.split()):
                    STATS["refused_scope"] = STATS.get("refused_scope", 0) + 1
                    return self.send(400, {"error": "invalid_scope"})
                STATS["renewals"] += 1
                t = new_tokens(had)
                if want and had != "x":
                    t["scope"] = want
                return self.send(200, t)
            if g == "authorization_code":
                c = form.get("code", [""])[0]
                if c not in CODES:
                    return self.send(400, {"error": "invalid_grant"})
                red, ch, sc = CODES.pop(c)
                if red and form.get("redirect_uri", [""])[0] != red:
                    return self.send(400, {"error": "invalid_grant", "error_description": "redirect_uri"})
                if ch:
                    v = form.get("code_verifier", [""])[0]
                    if b64u(hashlib.sha256(v.encode()).digest()) != ch:
                        STATS["pkce_bad"] += 1
                        return self.send(400, {"error": "invalid_grant", "error_description": "PKCE"})
                    STATS["pkce_ok"] += 1
                return self.send(200, new_tokens(sc))
        return self.send(400, {"error": "unsupported_grant_type"})

    def do_POST(self):
        STATS["requests"] += 1
        u = urllib.parse.urlsplit(self.path)
        data = self.body()
        if u.path in ("/common/oauth2/v2.0/token", "/oauth2/token", "/token"):
            return self.token(urllib.parse.parse_qs(data.decode()))
        if u.path in ("/revoke", "/oauth2/revoke", "/2/auth/token/revoke"):
            t = urllib.parse.parse_qs(data.decode()).get("token", [""])[0]
            with LOCK:
                REFRESH.discard(t)
                ACCESS.pop(t, None)
                STATS["revoked"] += 1
            return self.send(200, {})
        if u.path == "/common/oauth2/v2.0/devicecode":
            dc = secrets.token_hex(8)
            with LOCK:
                DEVICE[dc] = 0
                DEVICE_SCOPE[dc] = urllib.parse.parse_qs(data.decode()).get("scope", [None])[0]
                STATS["last_device_scope"] = DEVICE_SCOPE[dc] or ""
            return self.send(200, {"device_code": dc, "user_code": "MOCK-CODE",
                                   "verification_uri": "https://microsoft.com/devicelogin",
                                   "expires_in": 900, "interval": 1})
        if not self.authorised():
            return
        if u.path.startswith("/2/"):
            return self.dropbox(u.path, data)
        if u.path.startswith("/v1.0/"):
            return self.onedrive("POST", u, data)
        if u.path.startswith("/upload/drive/v3/files") or u.path.startswith("/drive/v3/files"):
            return self.gdrive("POST", u, data)
        if u.path.startswith("/2.0/") or u.path.startswith("/api/2.0/"):
            return self.box("POST", u, data)
        self.send(404, {"error": "no such call"})

    def do_GET(self):
        STATS["requests"] += 1
        u = urllib.parse.urlsplit(self.path)
        if u.path == "/mock/expire":
            with LOCK:
                ACCESS.clear()
            return self.send(200, {"ok": True})
        if u.path == "/mock/busy":
            with LOCK:
                BUSY[0] = int(urllib.parse.parse_qs(u.query).get("n", ["1"])[0])
            return self.send(200, {"ok": True})
        if u.path == "/mock/grant":
            with LOCK:
                return self.send(200, new_tokens())
        if u.path == "/mock/stats":
            return self.send(200, STATS)
        if u.path in ("/o/oauth2/v2/auth", "/common/oauth2/v2.0/authorize", "/oauth2/authorize",
                      "/api/oauth2/authorize", "/authorize"):
            q = urllib.parse.parse_qs(u.query)
            red = q.get("redirect_uri", [""])[0]
            if not red:
                return self.send(400, {"error": "invalid_request"})
            c = "CODE-" + secrets.token_hex(8)
            with LOCK:
                CODES[c] = (red, q.get("code_challenge", [""])[0], q.get("scope", [None])[0])
                STATS["codes"] += 1
                STATS["last_auth_scope"] = q.get("scope", [""])[0]
            sep = "&" if "?" in red else "?"
            loc = red + sep + urllib.parse.urlencode({"code": c, "state": q.get("state", [""])[0]})
            return self.send(302, b"", extra={"Location": loc})
        if u.path == "/.well-known/openid-configuration":
            me = "http://" + self.headers.get("Host", "127.0.0.1")
            return self.send(200, {"issuer": me, "authorization_endpoint": me + "/authorize",
                                   "token_endpoint": me + "/token", "revocation_endpoint": me + "/revoke",
                                   "device_authorization_endpoint": me + "/common/oauth2/v2.0/devicecode"})
        if u.path == "/mock/devicewait":
            with LOCK:
                DEVICE_POLLS[0] = int(urllib.parse.parse_qs(u.query).get("n", ["2"])[0])
            return self.send(200, {"ok": True})
        if u.path == "/mock/drop":
            with LOCK:
                DROP[0] = int(urllib.parse.parse_qs(u.query).get("n", ["1"])[0])
            return self.send(200, {"ok": True})
        if u.path.startswith("/mocksession/"):
            return self.session_url("GET", u, b"")
        if u.path.startswith("/pcdl/"):
            with LOCK:
                p = DOWNLOADS.pop(u.path[6:], None)
            if p is None or not os.path.isfile(p):
                return self.send(404, {"error": "gone"})
            return self.file(p)
        if u.path.startswith("/mockdl/"):
            with LOCK:
                p = DOWNLOADS.pop(u.path[8:], None)
            if p is None or not os.path.isfile(p):
                return self.send(404, {"error": "gone"})
            return self.file(p)
        if not self.authorised():
            return
        if u.path.startswith("/v1.0/"):
            return self.onedrive("GET", u, b"")
        if u.path.startswith("/drive/v3/"):
            return self.gdrive("GET", u, b"")
        if u.path.startswith("/2.0/"):
            return self.box("GET", u, b"")
        return self.pcloud("GET", u, b"")

    def session_url(self, method, u, data):
        """OneDrive's uploadUrl and Google's session URI: no token there."""
        sid = u.path.rsplit("/", 1)[1]
        sess = SESS.get(sid)
        if sess is None:
            return self.send(404, {"error": {"code": "itemNotFound"}})
        cr = self.headers.get("Content-Range", "")
        if "/" in cr and cr.rsplit("/", 1)[1].isdigit():
            sess["length"] = int(cr.rsplit("/", 1)[1])
        have = len(sess["data"])
        if method == "PUT" and data:
            if self.dropped():
                return
            a, _, rest = cr[6:].partition("-")
            if not self.take_piece(sess, int(a), data):
                return self.send(416 if sess["kind"] == "od" else 400, {"error": {"code": "invalidRange"}})
            have = len(sess["data"])
        if have >= sess["length"]:
            full = sess["path"]
            self.write_file(full, bytes(sess["data"]))
            with LOCK:
                SESS.pop(sid, None)
            if sess["kind"] == "od":
                return self.send(201, self.od_item(full))
            return self.send(200, self.g_meta(full))
        if sess["kind"] == "od":
            return self.send(202 if method == "PUT" else 200, {"nextExpectedRanges": ["%d-" % have]})
        extra = {"Range": "bytes=0-%d" % (have - 1)} if have > 0 else {}
        return self.send(308, b"", extra=extra)

    def do_PUT(self):
        STATS["requests"] += 1
        u = urllib.parse.urlsplit(self.path)
        data = self.body()
        if u.path.startswith("/mocksession/"):
            return self.session_url("PUT", u, data)
        if not self.authorised():
            return
        if u.path.startswith("/2.0/") or u.path.startswith("/api/2.0/"):
            return self.box("PUT", u, data)
        if u.path in ("/uploadfile", "/upload_write"):
            return self.pcloud("PUT", u, data)
        return self.onedrive("PUT", u, data)

    def do_PATCH(self):
        STATS["requests"] += 1
        u = urllib.parse.urlsplit(self.path)
        data = self.body()
        if not self.authorised():
            return
        if u.path.startswith("/v1.0/"):
            return self.onedrive("PATCH", u, data)
        return self.gdrive("PATCH", u, data)

    def do_DELETE(self):
        STATS["requests"] += 1
        u = urllib.parse.urlsplit(self.path)
        self.body()
        if not self.authorised():
            return
        if u.path.startswith("/2.0/"):
            return self.box("DELETE", u, b"")
        return self.onedrive("DELETE", u, b"")

    def file(self, p):
        with open(p, "rb") as f:
            data = f.read()
        rng = self.headers.get("Range")
        if rng and rng.startswith("bytes="):
            a, _, b = rng[6:].partition("-")
            a = int(a)
            b = min(int(b) if b else len(data) - 1, len(data) - 1)
            if a >= len(data):
                return self.send(416, b"", "application/octet-stream")
            return self.send(206, data[a:b + 1], "application/octet-stream",
                             {"Content-Range": "bytes %d-%d/%d" % (a, b, len(data))})
        self.send(200, data, "application/octet-stream")

    # --- OneDrive (Microsoft Graph) -------------------------------------------
    def od_local(self, p):
        p = urllib.parse.unquote(p)
        parts = [x for x in p.split("/") if x]
        if ".." in parts:
            return None
        return os.path.join(ROOT, "onedrive", *parts)

    def od_item(self, full, name=None):
        st = os.stat(full)
        it = {"id": hashlib.sha1(full.encode()).hexdigest()[:12],
              "name": name or os.path.basename(full),
              "lastModifiedDateTime": iso(st.st_mtime), "eTag": '"e%x"' % st.st_mtime_ns,
              "size": st.st_size if os.path.isfile(full) else 0}
        if os.path.isdir(full):
            it["folder"] = {"childCount": len(os.listdir(full))}
        else:
            it["cTag"] = '"c%x-%x"' % (st.st_mtime_ns, st.st_size)
            it["file"] = {"mimeType": "application/octet-stream"}
        return it

    def onedrive(self, method, u, data):
        path = u.path[len("/v1.0"):]
        q = urllib.parse.parse_qs(u.query)
        if path == "/me/drive":
            du = shutil.disk_usage(ROOT)
            return self.send(200, {"quota": {"total": du.total, "used": du.total - du.free,
                                             "remaining": du.free}})
        # /me/drive/root[:/a/b:][/children|/content]
        if not path.startswith("/me/drive/root"):
            return self.send(404, {"error": {"code": "itemNotFound"}})
        rest = path[len("/me/drive/root"):]
        item, tail = "", rest
        if rest.startswith(":"):
            end = rest.find(":", 1)
            item, tail = rest[1:end], rest[end + 1:]
        full = self.od_local(item)
        if full is None:
            return self.send(400, {"error": {"code": "invalidRequest"}})
        if tail == "/children" and method == "GET":
            if not os.path.isdir(full):
                return self.send(404, {"error": {"code": "itemNotFound"}})
            names = sorted(os.listdir(full))
            skip = int(q.get("$skiptoken", ["0"])[0])
            page = names[skip:skip + PAGE]
            out = {"value": [self.od_item(os.path.join(full, n)) for n in page]}
            if skip + PAGE < len(names):
                out["@odata.nextLink"] = "http://%s%s?$skiptoken=%d" % (
                    self.headers.get("Host"), u.path, skip + PAGE)
            return self.send(200, out)
        if tail == "/createUploadSession" and method == "POST":
            if not os.path.isdir(os.path.dirname(full)):
                return self.send(404, {"error": {"code": "itemNotFound"}})
            sid = self.new_session(kind="od", path=full, length=None)
            # the length comes with the first piece's Content-Range
            SESS[sid]["length"] = 1 << 62
            return self.send(200, {"uploadUrl": "http://%s/mocksession/%s" % (self.headers.get("Host"), sid),
                                   "expirationDateTime": iso(time.time() + 3600),
                                   "nextExpectedRanges": ["0-"]})
        if tail == "/children" and method == "POST":
            req = json.loads(data or b"{}")
            new = os.path.join(full, req.get("name", ""))
            if os.path.exists(new):
                return self.send(409, {"error": {"code": "nameAlreadyExists"}})
            if not os.path.isdir(full):
                return self.send(404, {"error": {"code": "itemNotFound"}})
            os.mkdir(new)
            return self.send(201, self.od_item(new))
        if tail == "/content" and method == "GET":
            if not os.path.isfile(full):
                return self.send(404, {"error": {"code": "itemNotFound"}})
            k = secrets.token_hex(8)
            with LOCK:
                DOWNLOADS[k] = full
            STATS["redirects"] += 1
            return self.send(302, b"", extra={"Location": "http://%s/mockdl/%s" %
                                              (self.headers.get("Host"), k)})
        if tail == "/content" and method == "PUT":
            if not os.path.isdir(os.path.dirname(full)):
                return self.send(404, {"error": {"code": "itemNotFound"}})
            existed = os.path.exists(full)
            with open(full + ".tmp", "wb") as f:
                f.write(data)
            os.replace(full + ".tmp", full)
            return self.send(200 if existed else 201, self.od_item(full))
        if tail == "" and method == "GET":
            if not os.path.exists(full):
                return self.send(404, {"error": {"code": "itemNotFound"}})
            return self.send(200, self.od_item(full))
        if tail == "" and method == "DELETE":
            if not os.path.exists(full):
                return self.send(404, {"error": {"code": "itemNotFound"}})
            shutil.rmtree(full) if os.path.isdir(full) else os.remove(full)
            return self.send(204)
        if tail == "" and method == "PATCH":
            req = json.loads(data or b"{}")
            parent = os.path.dirname(full)
            pr = req.get("parentReference", {}).get("path")
            if pr is not None:
                parent = self.od_local(pr.split(":", 1)[1] if ":" in pr else "")
            new = os.path.join(parent, req.get("name", os.path.basename(full)))
            if not os.path.exists(full):
                return self.send(404, {"error": {"code": "itemNotFound"}})
            if os.path.exists(new):
                return self.send(409, {"error": {"code": "nameAlreadyExists"}})
            os.rename(full, new)
            return self.send(200, self.od_item(new))
        return self.send(400, {"error": {"code": "invalidRequest"}})

    # --- Dropbox ---------------------------------------------------------------
    def db_local(self, p):
        parts = [x for x in p.split("/") if x]
        if ".." in parts:
            return None
        return os.path.join(ROOT, "dropbox", *parts)

    def db_meta(self, full):
        st = os.stat(full)
        if os.path.isdir(full):
            return {".tag": "folder", "name": os.path.basename(full), "id": "id:" + full[-8:]}
        return {".tag": "file", "name": os.path.basename(full), "id": "id:" + full[-8:],
                "size": st.st_size, "server_modified": iso(st.st_mtime),
                "rev": "%x" % st.st_mtime_ns}

    def db_err(self, summary):
        return self.send(409, {"error_summary": summary, "error": {}})

    def dropbox(self, path, data):
        arg = self.headers.get("Dropbox-API-Arg")
        req = json.loads(arg) if arg else json.loads(data or b"null")
        if path == "/2/users/get_space_usage":
            du = shutil.disk_usage(ROOT)
            return self.send(200, {"used": du.total - du.free,
                                   "allocation": {".tag": "individual", "allocated": du.total}})
        if path == "/2/files/list_folder":
            full = self.db_local(req["path"])
            if full is None or not os.path.isdir(full):
                return self.db_err("path/not_found/..")
            ents = [self.db_meta(os.path.join(full, n)) for n in sorted(os.listdir(full))]
            return self.send(200, {"entries": ents, "cursor": "C", "has_more": False})
        if path == "/2/files/download":
            full = self.db_local(req["path"])
            if full is None or not os.path.isfile(full):
                return self.db_err("path/not_found/..")
            return self.file(full)
        if path == "/2/files/upload_session/start":
            sid = self.new_session(kind="db", path=None, length=None)
            SESS[sid]["data"] += data
            return self.send(200, {"session_id": sid})
        if path == "/2/files/upload_session/append_v2":
            sess = SESS.get(req["cursor"]["session_id"])
            if sess is None:
                return self.db_err("not_found/..")
            if self.dropped():
                return
            if not self.take_piece(sess, req["cursor"]["offset"], data):
                return self.send(409, {"error_summary": "incorrect_offset/..",
                                       "error": {".tag": "incorrect_offset",
                                                 "correct_offset": len(sess["data"])}})
            return self.send(200, b"null")
        if path in ("/2/files/upload", "/2/files/upload_session/finish"):
            if path.endswith("finish"):
                sess = SESS.pop(req["cursor"]["session_id"], None)
                if sess is None or len(sess["data"]) != req["cursor"]["offset"]:
                    return self.db_err("lookup_failed/incorrect_offset/..")
                data, req = bytes(sess["data"]), req["commit"]
            full = self.db_local(req["path"])
            if full is None or not os.path.isdir(os.path.dirname(full)):
                return self.db_err("path/not_found/..")
            mode = req.get("mode", "add")
            if isinstance(mode, dict) and mode.get(".tag") == "update" and os.path.isfile(full) \
                    and self.db_meta(full)["rev"] != mode["update"]:
                STATS["conflicts"] += 1
                return self.db_err("path/conflict/file/..")
            self.write_file(full, data)
            m = self.db_meta(full)
            del m[".tag"]
            return self.send(200, m)
        if path == "/2/files/create_folder_v2":
            full = self.db_local(req["path"])
            if os.path.exists(full):
                return self.db_err("path/conflict/folder/..")
            if not os.path.isdir(os.path.dirname(full)):
                return self.db_err("path/not_found/..")
            os.mkdir(full)
            return self.send(200, {"metadata": {"name": os.path.basename(full), "id": "id:x"}})
        if path == "/2/files/delete_v2":
            full = self.db_local(req["path"])
            if not os.path.exists(full):
                return self.db_err("path_lookup/not_found/..")
            m = self.db_meta(full)
            shutil.rmtree(full) if os.path.isdir(full) else os.remove(full)
            return self.send(200, {"metadata": m})
        if path == "/2/files/move_v2":
            a, b = self.db_local(req["from_path"]), self.db_local(req["to_path"])
            if not os.path.exists(a):
                return self.db_err("from_lookup/not_found/..")
            if os.path.exists(b):
                return self.db_err("to/conflict/file/..")
            os.rename(a, b)
            return self.send(200, {"metadata": self.db_meta(b)})
        return self.send(400, {"error_summary": "unknown call"})

    # --- Google Drive ------------------------------------------------------------
    def g_root(self):
        r = os.path.join(ROOT, "gdrive")
        GIDS["root"] = r
        return r

    def g_meta(self, full):
        st = os.stat(full)
        m = {"id": gid_of(full), "name": os.path.basename(full), "modifiedTime": iso(st.st_mtime),
             "version": str(st.st_mtime_ns)}
        kind = os.path.basename(full).rpartition(".gapp-")
        if kind[1] and os.path.isfile(full):
            # a Google document: "Plan.gapp-document" here is "Plan", with no bytes
            m["name"] = kind[0]
            m["mimeType"] = "application/vnd.google-apps." + kind[2]
            return m
        if os.path.isdir(full):
            m["mimeType"] = "application/vnd.google-apps.folder"
        else:
            m["mimeType"] = "application/octet-stream"
            m["size"] = str(st.st_size)
            m["md5Checksum"] = hashlib.md5(open(full, "rb").read()).hexdigest()
        return m

    def gdrive(self, method, u, data):
        self.g_root()
        q = urllib.parse.parse_qs(u.query)
        path = u.path
        if path == "/drive/v3/about":
            du = shutil.disk_usage(ROOT)
            return self.send(200, {"storageQuota": {"limit": str(du.total),
                                                    "usage": str(du.total - du.free)}})
        if path == "/drive/v3/files" and method == "GET":
            query = q.get("q", [""])[0]
            pid = query.split("'")[1] if "'" in query else "root"
            parent = GIDS.get(pid)
            if parent is None or not os.path.isdir(parent):
                return self.send(404, {"error": {"code": 404}})
            return self.send(200, {"files": [self.g_meta(os.path.join(parent, n))
                                             for n in sorted(os.listdir(parent))]})
        if path == "/drive/v3/files" and method == "POST":
            req = json.loads(data)
            parent = GIDS.get(req["parents"][0])
            new = os.path.join(parent, req["name"])
            os.mkdir(new)
            return self.send(200, self.g_meta(new))
        if path.startswith("/drive/v3/files/") and path.endswith("/export") and method == "GET":
            full = GIDS.get(path.split("/")[4])
            if full is None or ".gapp-" not in full:
                return self.send(403, {"error": {"code": 403, "errors": [{"reason": "fileNotExportable"}]}})
            STATS["exports"] += 1
            mime = q.get("mimeType", [""])[0]
            return self.send(200, b"EXPORT:" + mime.encode() + b"\n" + open(full, "rb").read(), mime)
        if path.startswith("/drive/v3/files/") and method == "GET":
            full = GIDS.get(path.rsplit("/", 1)[1])
            if full is None or not os.path.isfile(full):
                return self.send(404, {"error": {"code": 404}})
            return self.file(full)
        if path.startswith("/drive/v3/files/") and method == "PATCH":
            full = GIDS.get(path.rsplit("/", 1)[1])
            if full is None or not os.path.exists(full):
                return self.send(404, {"error": {"code": 404}})
            req = json.loads(data or b"{}")
            if req.get("trashed"):
                shutil.rmtree(full) if os.path.isdir(full) else os.remove(full)
                return self.send(200, {"id": path.rsplit("/", 1)[1]})
            parent = os.path.dirname(full)
            if "addParents" in q:
                parent = GIDS[q["addParents"][0]]
            new = os.path.join(parent, req.get("name", os.path.basename(full)))
            os.rename(full, new)
            GIDS[path.rsplit("/", 1)[1]] = new
            return self.send(200, self.g_meta(new))
        if path.startswith("/upload/drive/v3/files") and q.get("uploadType") == ["resumable"]:
            if path == "/upload/drive/v3/files":
                meta = json.loads(data)
                full = os.path.join(GIDS.get(meta["parents"][0]), meta["name"])
            else:
                full = GIDS.get(path.rsplit("/", 1)[1])
                if full is None:
                    return self.send(404, {"error": {"code": 404}})
            n = int(self.headers.get("X-Upload-Content-Length", "0"))
            sid = self.new_session(kind="gd", path=full, length=n)
            return self.send(200, b"", extra={"Location": "http://%s/mocksession/%s" %
                                              (self.headers.get("Host"), sid)})
        if path == "/upload/drive/v3/files" and method == "POST":
            boundary = self.headers.get("Content-Type", "").split("boundary=")[1].encode()
            parts = data.split(b"--" + boundary)
            meta = json.loads(parts[1].split(b"\r\n\r\n", 1)[1].rsplit(b"\r\n", 1)[0])
            content = parts[2].split(b"\r\n\r\n", 1)[1][:-2]
            parent = GIDS.get(meta["parents"][0])
            new = os.path.join(parent, meta["name"])
            with open(new, "wb") as f:
                f.write(content)
            return self.send(200, self.g_meta(new))
        if path.startswith("/upload/drive/v3/files/") and method == "PATCH":
            full = GIDS.get(path.rsplit("/", 1)[1])
            with open(full, "wb") as f:
                f.write(data)
            return self.send(200, self.g_meta(full))
        return self.send(400, {"error": {"code": 400}})


def _pc_local(p):
    parts = [x for x in p.split("/") if x]
    if ".." in parts:
        return None
    return os.path.join(ROOT, "pcloud", *parts)


def _pc_meta(full):
    st = os.stat(full)
    m = {"name": os.path.basename(full) or "/", "isfolder": os.path.isdir(full),
         "modified": email.utils.formatdate(st.st_mtime, usegmt=False).replace("-0000", "+0000")}
    if os.path.isdir(full):
        m["folderid"] = st.st_ino
    else:
        m.update(fileid=st.st_ino, size=st.st_size, hash=st.st_mtime_ns,
                 contenttype="application/octet-stream")
    return m


def _pcloud(self, method, u, data):
    """pCloud: every answer 200 with "result"."""
    q = urllib.parse.parse_qs(u.query)
    arg = lambda k: q.get(k, [""])[0]
    err = lambda n: self.send(200, {"result": n, "error": "mock error %d" % n})
    if u.path == "/userinfo":
        du = shutil.disk_usage(ROOT)
        return self.send(200, {"result": 0, "quota": du.total, "usedquota": du.total - du.free})
    if u.path == "/listfolder":
        full = _pc_local(arg("path"))
        if full is None or not os.path.isdir(full):
            return err(2005)
        meta = _pc_meta(full)
        meta["contents"] = [_pc_meta(os.path.join(full, n)) for n in sorted(os.listdir(full))]
        return self.send(200, {"result": 0, "metadata": meta})
    if u.path == "/getfilelink":
        full = _pc_local(arg("path"))
        if full is None or not os.path.isfile(full):
            return err(2009)
        k = secrets.token_hex(8)
        with LOCK:
            DOWNLOADS[k] = full
        STATS["redirects"] += 1
        return self.send(200, {"result": 0, "path": "/pcdl/" + k, "hosts": [self.headers.get("Host")]})
    if u.path == "/upload_create":
        sid = str(int(secrets.token_hex(4), 16))
        with LOCK:
            SESS[sid] = dict(data=bytearray(), kind="pc")
            STATS["sessions"] += 1
        return self.send(200, {"result": 0, "uploadid": int(sid)})
    if u.path == "/upload_write" and method == "PUT":
        sess = SESS.get(arg("uploadid"))
        if sess is None:
            return err(1900)
        if self.dropped():
            return
        if not self.take_piece(sess, int(arg("uploadoffset")), data):
            return err(1901)
        return self.send(200, {"result": 0})
    if u.path == "/upload_info":
        sess = SESS.get(arg("uploadid"))
        if sess is None:
            return err(1900)
        return self.send(200, {"result": 0, "size": len(sess["data"])})
    if u.path == "/upload_save":
        sess = SESS.pop(arg("uploadid"), None)
        parent = _pc_local(arg("path"))
        if sess is None or parent is None or not os.path.isdir(parent):
            return err(2005)
        full = os.path.join(parent, arg("name"))
        self.write_file(full, bytes(sess["data"]))
        return self.send(200, {"result": 0, "metadata": _pc_meta(full)})
    if u.path == "/uploadfile" and method == "PUT":
        parent = _pc_local(arg("path"))
        if parent is None or not os.path.isdir(parent):
            return err(2005)
        full = os.path.join(parent, arg("filename"))
        with open(full + ".tmp", "wb") as f:
            f.write(data)
        os.replace(full + ".tmp", full)
        return self.send(200, {"result": 0, "metadata": [_pc_meta(full)], "fileids": [1]})
    if u.path == "/createfolder":
        full = _pc_local(arg("path"))
        if os.path.exists(full):
            return err(2004)
        if not os.path.isdir(os.path.dirname(full)):
            return err(2002)
        os.mkdir(full)
        return self.send(200, {"result": 0, "metadata": _pc_meta(full)})
    if u.path in ("/deletefile", "/deletefolderrecursive"):
        full = _pc_local(arg("path"))
        if full is None or not os.path.exists(full):
            return err(2009 if u.path == "/deletefile" else 2005)
        shutil.rmtree(full) if os.path.isdir(full) else os.remove(full)
        return self.send(200, {"result": 0})
    if u.path in ("/renamefile", "/renamefolder"):
        a, b = _pc_local(arg("path")), _pc_local(arg("topath"))
        if a is None or not os.path.exists(a):
            return err(2009)
        if os.path.exists(b):
            return err(2004)
        os.rename(a, b)
        return self.send(200, {"result": 0, "metadata": _pc_meta(b)})
    return err(1000 if not u.path else 2000)


BIDS = {}


def _bid(full):
    for k, v in BIDS.items():
        if v == full:
            return k
    k = str(100000 + len(BIDS))
    BIDS[k] = full
    return k


def _box_meta(full):
    st = os.stat(full)
    m = {"type": "folder" if os.path.isdir(full) else "file", "id": _bid(full),
         "name": os.path.basename(full), "modified_at": iso(st.st_mtime), "etag": str(st.st_mtime_ns)}
    if not os.path.isdir(full):
        m.update(size=st.st_size, content_modified_at=iso(st.st_mtime),
                 sha1=hashlib.sha1(open(full, "rb").read()).hexdigest())
    return m


def _box(self, method, u, data):
    BIDS["0"] = os.path.join(ROOT, "box")
    q = urllib.parse.parse_qs(u.query)
    parts = [x for x in u.path.split("/") if x]
    berr = lambda st, code: self.send(st, {"type": "error", "status": st, "code": code})
    if u.path == "/2.0/users/me":
        du = shutil.disk_usage(ROOT)
        return self.send(200, {"space_amount": du.total, "space_used": du.total - du.free})
    if parts[:2] == ["2.0", "folders"] and len(parts) == 4 and parts[3] == "items":
        full = BIDS.get(parts[2])
        if full is None or not os.path.isdir(full):
            return berr(404, "not_found")
        names = sorted(os.listdir(full))
        off, lim = int(q.get("offset", ["0"])[0]), min(int(q.get("limit", ["100"])[0]), 3)
        return self.send(200, {"total_count": len(names), "offset": off, "limit": lim,
                               "entries": [_box_meta(os.path.join(full, n))
                                           for n in names[off:off + lim]]})
    if parts[:2] == ["2.0", "files"] and len(parts) == 4 and parts[3] == "content" and method == "GET":
        full = BIDS.get(parts[2])
        if full is None or not os.path.isfile(full):
            return berr(404, "not_found")
        k = secrets.token_hex(8)
        with LOCK:
            DOWNLOADS[k] = full
        STATS["redirects"] += 1
        return self.send(302, b"", extra={"Location": "http://%s/mockdl/%s" % (self.headers.get("Host"), k)})
    if parts[:3] == ["api", "2.0", "files"] and "upload_sessions" in parts:
        import base64
        if parts[-1] == "upload_sessions" and method == "POST":          # create
            req = json.loads(data)
            if len(parts) == 5:
                full = BIDS.get(parts[3])
            else:
                parent = BIDS.get(req["folder_id"])
                full = os.path.join(parent, req["file_name"])
                if os.path.exists(full):
                    return berr(409, "item_name_in_use")
            sid = self.new_session(kind="bx", path=full, length=req["file_size"])
            return self.send(201, {"id": sid, "part_size": 1310720, "total_parts":
                                   -(-req["file_size"] // 1310720)})
        sess = SESS.get(parts[4])
        if sess is None:
            return berr(404, "not_found")
        if method == "PUT":                                               # a part
            if self.dropped():
                return
            sha = base64.b64encode(hashlib.sha1(data).digest()).decode()
            if self.headers.get("Digest", "") != "sha=" + sha:
                return berr(412, "sha1_mismatch")
            a = int(self.headers.get("Content-Range", "bytes 0-")[6:].split("-")[0])
            if a != len(sess["data"]):
                if a < len(sess["data"]):                                  # sent again
                    return self.send(200, {"part": {"part_id": "%08X" % a, "offset": a,
                                                    "size": len(data), "sha1": sha}})
                return berr(416, "range_not_satisfiable")
            self.take_piece(sess, a, data)
            return self.send(200, {"part": {"part_id": "%08X" % a, "offset": a, "size": len(data),
                                            "sha1": sha}})
        if parts[-1] == "commit" and method == "POST":
            whole = base64.b64encode(hashlib.sha1(bytes(sess["data"])).digest()).decode()
            req = json.loads(data)
            if self.headers.get("Digest", "") != "sha=" + whole or len(sess["data"]) != sess["length"] \
                    or sum(p["size"] for p in req["parts"]) != sess["length"]:
                return berr(412, "sha1_mismatch")
            SESS.pop(parts[4], None)
            self.write_file(sess["path"], bytes(sess["data"]))
            return self.send(201, {"total_count": 1, "entries": [_box_meta(sess["path"])]})
        return berr(400, "bad_request")
    if parts[:3] == ["api", "2.0", "files"] and method == "POST":
        boundary = self.headers.get("Content-Type", "").split("boundary=")[1].encode()
        segs = data.split(b"--" + boundary)
        attrs = json.loads(segs[1].split(b"\r\n\r\n", 1)[1].rsplit(b"\r\n", 1)[0])
        content = segs[2].split(b"\r\n\r\n", 1)[1][:-2]
        if len(parts) == 5:                      # a new version of files/{id}
            full = BIDS.get(parts[3])
            if full is None:
                return berr(404, "not_found")
        else:
            parent = BIDS.get(attrs["parent"]["id"])
            full = os.path.join(parent, attrs["name"])
            if os.path.exists(full):
                return berr(409, "item_name_in_use")
        with open(full, "wb") as f:
            f.write(content)
        return self.send(201, {"total_count": 1, "entries": [_box_meta(full)]})
    if u.path == "/2.0/folders" and method == "POST":
        req = json.loads(data)
        parent = BIDS.get(req["parent"]["id"])
        full = os.path.join(parent, req["name"])
        if os.path.exists(full):
            return berr(409, "item_name_in_use")
        os.mkdir(full)
        return self.send(201, _box_meta(full))
    if parts[:2] in (["2.0", "files"], ["2.0", "folders"]) and len(parts) == 3:
        full = BIDS.get(parts[2])
        if full is None or not os.path.exists(full):
            return berr(404, "not_found")
        if method == "DELETE":
            shutil.rmtree(full) if os.path.isdir(full) else os.remove(full)
            return self.send(204)
        if method == "PUT":
            req = json.loads(data)
            parent = BIDS.get(req.get("parent", {}).get("id"), os.path.dirname(full))
            new = os.path.join(parent, req.get("name", os.path.basename(full)))
            if os.path.exists(new):
                return berr(409, "item_name_in_use")
            os.rename(full, new)
            BIDS[parts[2]] = new
            return self.send(200, _box_meta(new))
    return berr(400, "bad_request")


H.pcloud = _pcloud
H.box = _box


def main():
    global ROOT
    args = sys.argv[1:]
    bind = "0.0.0.0"
    if "--bind" in args:
        i = args.index("--bind")
        bind = args[i + 1]
        del args[i:i + 2]
    ROOT = os.path.abspath(args[0])
    for d in ("onedrive", "dropbox", "gdrive", "pcloud", "box"):
        os.makedirs(os.path.join(ROOT, d), exist_ok=True)
    srv = ThreadingHTTPServer((bind, int(args[1])), H)
    srv.daemon_threads = True
    sys.stderr.write("mockcloud: %s on http://%s:%s/\n" % (ROOT, bind, args[1]))
    srv.serve_forever()


if __name__ == "__main__":
    main()
