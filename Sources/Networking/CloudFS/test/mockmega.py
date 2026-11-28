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
# mockmega.py: a stand-in for the parts of MEGA's API that CloudFS uses
# (Doc.Plans.CloudDrives 11), so that the MEGA provider can be proved on
# this computer (test/c/megahost) and on a board (test/board) without a
# MEGA account.  Written from reading MEGA's SDK (BSD 2-clause) for the
# protocol; a test double, not MEGA, and passing against it proves
# CloudFS's half only.
#
# Its cryptography is written here again in Python, independently of
# c.megacrypto, on the "cryptography" package's AES and Python's own
# PBKDF2 and big integers: the accounts' keys, the session ID encrypted to
# an RSA key, the files it starts with (encrypted here), and a check of
# every file CloudFS uploads (decrypted here with the master key and its
# meta-MAC worked out again).  So a pass means two implementations agree.
#
#   mockmega.py PORT [--bind ADDR]
#
# Accounts (e-mail, password):
#   v2@example.com    "correct horse battery"   v2 (PBKDF2), the files
#   v1@example.com    "pässwörd\U0001F600"  v1 (MEGA's AES rounds; a surrogate pair)
#   mfa@example.com   "two steps"  v2, two-step code 123456
#   norsa@example.com "plain"      v1, no RSA key (tsid)
# Plain http.  /mock/stats says what happened; /mock/eagain?n= answers the
# next n API requests -3 (try again); /mock/drop?n= drops the next n upload
# pieces unanswered; /mock/change adds a file as if made elsewhere (so
# "sc" reports a change); /mock/plain/<path> gives a file's bytes as
# decrypted here.

import base64
import hashlib
import json
import os
import secrets
import sys
import threading
import time
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from cryptography.hazmat.primitives.asymmetric import rsa
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

LOCK = threading.Lock()
STATS = {"requests": 0, "eagain": 0, "signins": 0, "refused": 0, "mfa_asked": 0, "fetches": 0,
         "sc": 0, "downloads": 0, "pieces": 0, "drops": 0, "crc_bad": 0, "uploads": 0,
         "mac_ok": 0, "mac_bad": 0, "attr_ok": 0, "attr_bad": 0, "moves": 0, "renames": 0,
         "deletes": 0, "folders": 0, "versions": 0, "bad_sid": 0}
EAGAIN = [0]
DROP = [0]
SN = [1]
ACCOUNTS = {}
SESSIONS = {}        # sid (base64) -> e-mail
DL = {}              # download token -> (e-mail, handle)
UL = {}              # upload id -> {"size", "data"}
TOKENS = {}          # upload token (base64) -> ciphertext


# --- MEGA's cryptography, again -------------------------------------------------------

def b64e(b):
    return base64.urlsafe_b64encode(b).decode().rstrip("=")


def b64d(s):
    s = s.replace("+", "-").replace("/", "_")
    return base64.urlsafe_b64decode(s + "=" * (-len(s) % 4))


def ecb(k, data, enc=True):
    c = Cipher(algorithms.AES(k), modes.ECB())
    x = c.encryptor() if enc else c.decryptor()
    return x.update(data) + x.finalize()


def cbc(k, data, enc=True):
    c = Cipher(algorithms.AES(k), modes.CBC(bytes(16)))
    x = c.encryptor() if enc else c.decryptor()
    return x.update(data) + x.finalize()


def ctr(k, nonce, data, at=0):
    start = at - at % 16
    block = nonce + (start // 16).to_bytes(8, "big")
    x = Cipher(algorithms.AES(k), modes.CTR(block)).encryptor()
    pad = bytes(at - start)
    return (x.update(pad + data) + x.finalize())[len(pad):]


def chunks(size):
    """MEGA's chunk boundaries: 128K, 256K, ... 1M, then 1M each."""
    out, p, i = [], 0, 1
    while p < size:
        n = i * 131072 if i <= 8 else 1048576
        out.append((p, min(p + n, size)))
        p += n
        i += 1
    return out


def meta_mac(k, nonce, plain):
    fm = bytes(16)
    for a, b in chunks(len(plain)):
        m = nonce + nonce
        piece = plain[a:b]
        piece += bytes(-len(piece) % 16)
        for i in range(0, len(piece), 16):
            m = ecb(k, bytes(x ^ y for x, y in zip(m, piece[i:i + 16])))
        fm = ecb(k, bytes(x ^ y for x, y in zip(fm, m)))
    return bytes(fm[i] ^ fm[i + 4] for i in range(4)) + bytes(fm[8 + i] ^ fm[12 + i] for i in range(4))


def file_key(aes, nonce, mac):
    tail = nonce + mac
    return bytes(a ^ b for a, b in zip(aes, tail)) + tail


def split_key(k):
    return bytes(k[i] ^ k[16 + i] for i in range(16)), k[16:24], k[24:32]


def attr_enc(k, obj):
    raw = b"MEGA" + json.dumps(obj, separators=(",", ":"), ensure_ascii=False).encode()
    raw += bytes(-len(raw) % 16)
    return b64e(cbc(k, raw))


def attr_dec(k, s):
    raw = cbc(k, b64d(s), False).rstrip(b"\0")
    if not raw.startswith(b'MEGA{"'):
        return None
    return json.loads(raw[4:].decode())


def js_pack(pw):
    """A string as MEGA's web client packs it: UTF-16 units ORed into words."""
    units = [int.from_bytes(pw.encode("utf-16-be")[i:i + 2], "big")
             for i in range(0, len(pw.encode("utf-16-be")), 2)]
    words = [0] * ((len(units) + 3) // 4 + 1)
    for j, u in enumerate(units):
        words[j >> 2] |= (u << (24 - (j & 3) * 8)) & 0xFFFFFFFF
    return b"".join(w.to_bytes(4, "big") for w in words), len(units)


def prepare_key(pw):
    packed, t = js_pack(pw)
    keys = []
    for i in range((t + 15) // 16):
        valid = 16 if i != (t + 15) // 16 - 1 else t - 16 * i
        keys.append(packed[i * 16:i * 16 + valid] + bytes(16 - valid))
    k = bytes.fromhex("93C467E37DB0C7A4D1BE3F810152CB56")
    ciphers = [Cipher(algorithms.AES(x), modes.ECB()).encryptor() for x in keys]
    for _ in range(65536):
        for c in ciphers:
            k = c.update(k)
    return k


def string_hash(s, key):
    h = bytearray(16)
    for i, c in enumerate(s.encode()):
        h[i % 16] ^= c
    e = Cipher(algorithms.AES(key), modes.ECB()).encryptor()
    h = bytes(h)
    for _ in range(16384):
        h = e.update(h)
    return h[0:4] + h[8:12]


def mpi(n):
    b = n.to_bytes((n.bit_length() + 7) // 8, "big")
    return n.bit_length().to_bytes(2, "big") + b


def handle():
    return b64e(secrets.token_bytes(6))


# --- accounts ------------------------------------------------------------------------------

def make_account(email, password, version, code=None, with_rsa=True):
    a = {"email": email, "v": version, "mfa": code, "mk": secrets.token_bytes(16),
         "uh": b64e(secrets.token_bytes(8)), "nodes": {}, "ok": [], "rsa": None}
    if version == 2:
        a["salt"] = secrets.token_bytes(32)
        dk = hashlib.pbkdf2_hmac("sha512", password.encode(), a["salt"], 100000, 32)
        a["pwkey"], a["auth"] = dk[:16], b64e(dk[16:])
    else:
        a["pwkey"] = prepare_key(password)
        a["auth"] = b64e(string_hash(email.lower(), a["pwkey"]))
    if with_rsa:
        k = rsa.generate_private_key(public_exponent=65537, key_size=2048).private_numbers()
        p, q, d = k.p, k.q, k.d
        a["rsa"] = {"p": p, "q": q, "d": d, "n": p * q, "e": 65537}
    root, inbox, rubbish = handle(), handle(), handle()
    a["root"], a["rubbish"] = root, rubbish
    for h, t in ((root, 2), (inbox, 3), (rubbish, 4)):
        a["nodes"][h] = {"h": h, "p": "", "t": t, "a": "", "k": "", "ts": int(time.time()), "s": 0}
    ACCOUNTS[email] = a
    return a


def add_folder(a, parent, name, sharekey=None):
    h, key = handle(), secrets.token_bytes(16)
    with_key = sharekey if sharekey else a["mk"]
    owner = sharekey and sharekey_handle(a, sharekey) or a["uh"]
    a["nodes"][h] = {"h": h, "p": parent, "t": 1, "a": attr_enc(key, {"n": name}),
                     "k": "%s:%s" % (owner, b64e(ecb(with_key, key))), "ts": int(time.time()), "s": 0,
                     "key": key}
    return h


def sharekey_handle(a, k):
    for s in a["ok"]:
        if s["key"] == k:
            return s["h"]
    return None


def add_file(a, parent, name, plain, sharekey=None):
    h = handle()
    aes, nonce = secrets.token_bytes(16), secrets.token_bytes(8)
    fk = file_key(aes, nonce, meta_mac(aes, nonce, plain))
    with_key = sharekey if sharekey else a["mk"]
    owner = sharekey and sharekey_handle(a, sharekey) or a["uh"]
    a["nodes"][h] = {"h": h, "p": parent, "t": 0, "a": attr_enc(aes, {"n": name, "c": "keepme"}),
                     "k": "%s:%s" % (owner, b64e(ecb(with_key, fk))), "ts": int(time.time()),
                     "s": len(plain), "data": ctr(aes, nonce, plain), "key": fk}
    return h


def seed():
    a = make_account("v2@example.com", "correct horse battery", 2)
    docs = add_folder(a, a["root"], "Docs")
    add_file(a, docs, "hello.txt", b"Hello from MEGA's stand-in.\n")
    rnd = bytearray()
    x = hashlib.sha256(b"big").digest()
    while len(rnd) < 3 * 1048576 + 12345:
        x = hashlib.sha256(x).digest()
        rnd += x
    add_file(a, a["root"], "big.bin", bytes(rnd[:3 * 1048576 + 12345]))
    add_file(a, a["root"], "Twin.txt", b"first twin\n")
    add_file(a, a["root"], "Twin.txt", b"second twin\n")
    add_file(a, a["root"], "empty", b"")
    add_file(a, a["root"], "café.txt", b"accented\n")
    # an outgoing share: its folder's key is a share key ("ok"), a file in
    # it keyed by the share's handle only, as one a contact put there
    shared = add_folder(a, a["root"], "Shared")
    sk = a["nodes"][shared]["key"]
    a["ok"].append({"h": shared, "key": sk})
    add_file(a, shared, "from a contact.txt", b"keyed by the share\n", sharekey=sk)
    make_account("v1@example.com", "pässwörd\U0001F600", 1)
    make_account("mfa@example.com", "two steps", 2, code="123456")
    make_account("norsa@example.com", "plain", 1, with_rsa=False)


def node_json(n):
    return {k: n[k] for k in ("h", "p", "t", "a", "k", "s", "ts") if k in n}


def changed():
    SN[0] += 1


def path_node(a, path):
    cur = a["root"]
    for part in [p for p in path.split("/") if p]:
        kids = [n for n in a["nodes"].values() if n["p"] == cur and n["t"] in (0, 1)]
        hit = None
        for n in kids:
            key = n["key"][:16] if n["t"] == 1 else split_key(n["key"])[0]
            if attr_dec(key, n["a"]).get("n") == part:
                hit = n
                break
        if hit is None:
            return None
        cur = hit["h"]
    return a["nodes"][cur]


# --- the server -------------------------------------------------------------------------------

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

    def send(self, code, data=b"", ctype="application/json"):
        if isinstance(data, (dict, list, int)):
            data = json.dumps(data).encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if data:
            self.wfile.write(data)

    def base(self):
        return "http://%s" % self.headers.get("Host")

    def do_GET(self):
        u = urllib.parse.urlsplit(self.path)
        q = urllib.parse.parse_qs(u.query)
        with LOCK:
            STATS["requests"] += 1
            if u.path == "/mock/stats":
                return self.send(200, STATS)
            if u.path == "/mock/eagain":
                EAGAIN[0] = int(q.get("n", ["1"])[0])
                return self.send(200, {"ok": True})
            if u.path == "/mock/drop":
                DROP[0] = int(q.get("n", ["1"])[0])
                return self.send(200, {"ok": True})
            if u.path == "/mock/change":
                a = ACCOUNTS["v2@example.com"]
                add_file(a, a["root"], "Made elsewhere.txt", b"made by another client\n")
                changed()
                return self.send(200, {"ok": True})
            if u.path.startswith("/mock/plain/"):
                a = ACCOUNTS["v2@example.com"]
                n = path_node(a, urllib.parse.unquote(u.path[12:]))
                if n is None or n["t"] != 0:
                    return self.send(404, {"error": "no such file"})
                aes, nonce, _ = split_key(n["key"])
                return self.send(200, ctr(aes, nonce, n["data"]), "application/octet-stream")
            if u.path.startswith("/dl/"):
                tok, rng = u.path[4:].split("/", 1)
                if tok not in DL:
                    return self.send(404, b"")
                email, h = DL[tok]
                n = ACCOUNTS[email]["nodes"].get(h)
                f, t = (int(x) for x in rng.split("-"))
                STATS["downloads"] += 1
                if n is None or f > t or t >= n["s"]:
                    return self.send(416, b"")
                return self.send(200, n["data"][f:t + 1], "application/octet-stream")
        self.send(404, {"error": "no such thing"})

    def do_POST(self):
        u = urllib.parse.urlsplit(self.path)
        q = urllib.parse.parse_qs(u.query)
        data = self.body()
        with LOCK:
            STATS["requests"] += 1
            if u.path.startswith("/ul/"):
                return self.upload(u, q, data)
            if u.path == "/sc":
                STATS["sc"] += 1
                if q.get("sid", [""])[0] not in SESSIONS:
                    return self.send(200, -15)
                if q.get("sn", [""])[0] != str(SN[0]):
                    return self.send(200, {"a": [{"a": "t"}], "sn": str(SN[0])})
                return self.send(200, {"w": self.base() + "/wait", "sn": str(SN[0])})
            if u.path != "/cs":
                return self.send(404, {"error": "no such call"})
            if EAGAIN[0] > 0:
                EAGAIN[0] -= 1
                STATS["eagain"] += 1
                return self.send(200, -3)
            try:
                cmds = json.loads(data)
            except ValueError:
                return self.send(400, b"")
            sid = q.get("sid", [None])[0]
            email = SESSIONS.get(sid) if sid else None
            out = []
            for c in cmds:
                a = c.get("a")
                if a in ("us0", "us"):
                    out.append(getattr(self, "c_" + a)(c))
                    continue
                if email is None:
                    STATS["bad_sid"] += 1
                    return self.send(200, -15)
                out.append(getattr(self, "c_" + a, lambda c, e: -2)(c, email))
            return self.send(200, out)

    # --- signing in -------------------------------------------------------------------------

    def c_us0(self, c):
        a = ACCOUNTS.get(c.get("user", ""))
        if a and a["v"] == 2:
            return {"v": 2, "s": b64e(a["salt"])}
        return {"v": 1}

    def c_us(self, c):
        a = ACCOUNTS.get(c.get("user", ""))
        if a is None or c.get("uh") != a["auth"]:
            STATS["refused"] += 1
            return -9
        if a["mfa"] and c.get("mfa") != a["mfa"]:
            STATS["mfa_asked"] += 1
            return -26
        STATS["signins"] += 1
        r = {"k": b64e(ecb(a["pwkey"], a["mk"])), "u": a["uh"]}
        if a["rsa"] is None:
            rnd = secrets.token_bytes(16)
            sid = rnd + a["uh"].encode() + ecb(a["mk"], rnd)
            r["tsid"] = b64e(sid)
        else:
            k = a["rsa"]
            sid = secrets.token_bytes(16) + a["uh"].encode() + secrets.token_bytes(16)
            width = (k["p"].bit_length() + 7) // 8 + (k["q"].bit_length() + 7) // 8 - 2
            m = int.from_bytes(sid + secrets.token_bytes(width - len(sid)), "big")
            r["csid"] = b64e(mpi(pow(m, k["e"], k["n"])))
            pk = mpi(k["p"]) + mpi(k["q"]) + mpi(k["d"]) + mpi(pow(k["p"], -1, k["q"]))
            pk += bytes(-len(pk) % 16)
            r["privk"] = b64e(ecb(a["mk"], pk))
        SESSIONS[b64e(sid)] = a["email"]
        return r

    # --- the tree and files ---------------------------------------------------------------

    def c_f(self, c, email):
        a = ACCOUNTS[email]
        STATS["fetches"] += 1
        return {"f": [node_json(n) for n in a["nodes"].values()],
                "ok": [{"h": s["h"], "ha": "x", "k": b64e(ecb(a["mk"], s["key"]))} for s in a["ok"]],
                "s": [], "sn": str(SN[0])}

    def c_g(self, c, email):
        n = ACCOUNTS[email]["nodes"].get(c.get("n"))
        if n is None or n["t"] != 0:
            return -9
        tok = secrets.token_hex(8)
        DL[tok] = (email, n["h"])
        return {"s": n["s"], "at": n["a"], "g": self.base() + "/dl/" + tok}

    def c_u(self, c, email):
        uid = secrets.token_hex(8)
        UL[uid] = {"size": int(c.get("s", 0)), "data": bytearray(int(c.get("s", 0))), "got": set()}
        return {"p": self.base() + "/ul/" + uid}

    def upload(self, u, q, data):
        parts = u.path.split("/")
        uid, pos = parts[2], int(parts[3])
        up = UL.get(uid)
        if up is None:
            return self.send(200, b"-9", "text/plain")
        if DROP[0] > 0:
            DROP[0] -= 1
            STATS["drops"] += 1
            self.close_connection = True
            return
        crc = bytearray(12)
        for i, b in enumerate(data):
            crc[i % 12] ^= b
        if q.get("d", [""])[0] != b64e(bytes(crc)):
            STATS["crc_bad"] += 1
            return self.send(200, b"-5", "text/plain")
        if pos + len(data) > up["size"]:
            return self.send(200, b"-2", "text/plain")
        up["data"][pos:pos + len(data)] = data
        up["got"].add((pos, len(data)))
        STATS["pieces"] += 1
        if sum(n for _, n in up["got"]) >= up["size"]:
            tok = secrets.token_bytes(36)
            TOKENS[b64e(tok)] = bytes(up["data"])
            del UL[uid]
            return self.send(200, tok, "application/octet-stream")
        return self.send(200, b"", "text/plain")

    def c_p(self, c, email):
        a = ACCOUNTS[email]
        parent = a["nodes"].get(c.get("t"))
        if parent is None or parent["t"] == 0:
            return -9
        made = []
        for n in c.get("n", []):
            h = handle()
            key = ecb(a["mk"], b64d(n["k"]), False)
            node = {"h": h, "p": parent["h"], "t": n["t"], "a": n["a"], "k": "%s:%s" % (a["uh"], n["k"]),
                    "ts": int(time.time()), "s": 0, "key": key}
            akey = key if n["t"] == 1 else split_key(key)[0]
            at = attr_dec(akey, n["a"])
            STATS["attr_ok" if at and "n" in at else "attr_bad"] += 1
            if n["t"] == 0:
                ct = TOKENS.pop(n["h"], None)
                if ct is None:
                    return -9
                aes, nonce, mac = split_key(key)
                plain = ctr(aes, nonce, ct)
                ok = meta_mac(aes, nonce, plain) == mac
                STATS["mac_ok" if ok else "mac_bad"] += 1
                STATS["uploads"] += 1
                node["s"], node["data"] = len(ct), ct
                old = a["nodes"].get(n.get("ov", ""))
                if old is not None:
                    old["p"] = h            # the old one is now a version of the new
                    STATS["versions"] += 1
            else:
                STATS["folders"] += 1
            a["nodes"][h] = node
            made.append(node_json(node))
        changed()
        return {"f": made}

    def c_m(self, c, email):
        a = ACCOUNTS[email]
        n, t = a["nodes"].get(c.get("n")), a["nodes"].get(c.get("t"))
        if n is None or t is None or t["t"] == 0:
            return -9
        n["p"] = t["h"]
        STATS["deletes" if t["h"] == a["rubbish"] else "moves"] += 1
        changed()
        return 0

    def c_d(self, c, email):
        a = ACCOUNTS[email]
        if a["nodes"].pop(c.get("n"), None) is None:
            return -9
        STATS["deletes"] += 1
        changed()
        return 0

    def c_a(self, c, email):
        a = ACCOUNTS[email]
        n = a["nodes"].get(c.get("n"))
        if n is None:
            return -9
        akey = n["key"][:16] if n["t"] == 1 else split_key(n["key"])[0]
        at = attr_dec(akey, c.get("at", ""))
        if not at or "n" not in at:
            STATS["attr_bad"] += 1
            return -2
        if n["t"] == 0 and at.get("c") != attr_dec(akey, n["a"]).get("c"):
            STATS["attr_bad"] += 1      # a rename must keep the other attributes
        n["a"] = c["at"]
        STATS["renames"] += 1
        changed()
        return 0

    def c_uq(self, c, email):
        used = sum(n["s"] for n in ACCOUNTS[email]["nodes"].values())
        return {"cstrg": used, "mstrg": 20 * 1024 ** 3}


def main():
    args = sys.argv[1:]
    bind = "0.0.0.0"
    if "--bind" in args:
        i = args.index("--bind")
        bind = args[i + 1]
        del args[i:i + 2]
    seed()
    srv = ThreadingHTTPServer((bind, int(args[0])), H)
    srv.daemon_threads = True
    sys.stderr.write("mockmega: on http://%s:%s/\n" % (bind, args[0]))
    srv.serve_forever()


if __name__ == "__main__":
    main()
