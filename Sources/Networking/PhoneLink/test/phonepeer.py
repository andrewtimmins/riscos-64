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
# phonepeer.py: a pretend phone for PhoneLink's payloads (Doc.Plans.
# PhoneLink 4.5), both ways, against work/payloadhost (c.payload, the
# module's transfer code, on this computer).  The phone behaves as the
# KDE Connect app does (protocol facts only): offering a file it listens
# and is the TLS server, with its certificate, and checks ours; taking
# one it connects and is the TLS client.  Besides the good cases it
# plays a phone that gives no client certificate (as Andy's HONOR phone
# does), one with another certificate, one that stops part way and one
# that never comes.  Python's ssl module and the cryptography package.

import datetime
import hashlib
import json
import os
import socket
import ssl
import subprocess
import sys
import threading

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.x509.oid import NameOID

HERE = os.path.dirname(os.path.abspath(__file__))
WORK = os.path.join(HERE, "work", "payload")
HOST = os.path.join(HERE, "work", "payloadhost")
US = os.path.join(WORK, "us")

checks = 0
failed = 0


def check(ok, what):
    global checks, failed
    checks += 1
    if not ok:
        failed += 1
        print("FAIL", what)
    else:
        print("ok  ", what)


def make_cert(name, cn):
    """A phone's certificate as the app makes one: EC P-256, self-signed,
    CN=<id>, OU=KDE Connect, O=KDE."""
    key = ec.generate_private_key(ec.SECP256R1())
    subject = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, cn),
                         x509.NameAttribute(NameOID.ORGANIZATIONAL_UNIT_NAME, "KDE Connect"),
                         x509.NameAttribute(NameOID.ORGANIZATION_NAME, "KDE")])
    now = datetime.datetime.now(datetime.timezone.utc)
    cert = (x509.CertificateBuilder().subject_name(subject).issuer_name(subject)
            .public_key(key.public_key()).serial_number(x509.random_serial_number())
            .not_valid_before(now - datetime.timedelta(days=1))
            .not_valid_after(now + datetime.timedelta(days=3650))
            .sign(key, hashes.SHA256()))
    cpath = os.path.join(WORK, name + ".crt")
    kpath = os.path.join(WORK, name + ".key")
    with open(cpath, "wb") as f:
        f.write(cert.public_bytes(serialization.Encoding.PEM))
    with open(kpath, "wb") as f:
        f.write(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                  serialization.NoEncryption()))
    fp = hashlib.sha256(cert.public_bytes(serialization.Encoding.DER)).hexdigest()
    return cpath, kpath, fp


def our_cert_pem():
    with open(os.path.join(US, "cert.pem"), "r") as f:
        return f.read()


def run_host(args, timeout=60):
    """payloadhost's lines and its RESULT (number, bytes moved)."""
    p = subprocess.run([HOST, US] + args, capture_output=True, text=True, timeout=timeout)
    lines = p.stdout.splitlines()
    result = [l for l in lines if l.startswith("RESULT ")]
    if not result:
        print(p.stdout, p.stderr)
        return lines, (-1, 0)
    w = result[-1].split()
    return lines, (int(w[1]), int(w[2]))


# --- the phone's file: the phone the TLS server -------------------------------

def phone_server(cert, key, data, drop_at=None):
    """Listens on a free port; serves data to one connection; returns the
    port and a thread whose .client holds the certificate it was shown."""
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(cert, key)
    # The app checks the desktop's certificate against the one it paired:
    # ours, the only one trusted.
    ctx.verify_mode = ssl.CERT_REQUIRED
    ctx.load_verify_locations(cadata=our_cert_pem())
    ls = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ls.bind(("127.0.0.1", 0))
    ls.listen(1)
    port = ls.getsockname()[1]

    def serve():
        ls.settimeout(20)
        try:
            s, _ = ls.accept()
            t = ctx.wrap_socket(s, server_side=True)
            th.client = t.getpeercert(binary_form=True)
            if drop_at is None:
                t.sendall(data)
                t.unwrap()
            else:
                t.sendall(data[:drop_at])
            t.close()
        except Exception as e:  # the refusals end here
            th.error = str(e)
        ls.close()

    th = threading.Thread(target=serve)
    th.client = None
    th.error = None
    th.start()
    return port, th


def fetch_case(title, size, phone, paired_fp, drop_at=None, want=0):
    data = os.urandom(size)
    out = os.path.join(WORK, "got-%d" % size)
    if os.path.exists(out):
        os.remove(out)
    port, th = phone_server(phone[0], phone[1], data, drop_at)
    lines, (r, moved) = run_host(["fetch", str(port), str(size), out, paired_fp])
    th.join(30)
    if want == 0:
        check(r == 0 and moved == size, "%s: RESULT ok, %d bytes (%d %d)" % (title, size, r, moved))
        ok = os.path.exists(out) and hashlib.sha256(open(out, "rb").read()).digest() == hashlib.sha256(data).digest()
        check(ok, "%s: the file's SHA-256 is the phone's" % title)
        check(th.client is not None and hashlib.sha256(th.client).hexdigest() == US_FP,
              "%s: the phone was shown our certificate" % title)
        check(any(l.startswith("PROGRESS %d %d" % (size, size)) for l in lines), "%s: progress to the end" % title)
    else:
        check(r in want, "%s: refused or failed (result %d, %d bytes)" % (title, r, moved))
        check(not os.path.exists(out), "%s: nothing left in Downloads" % title)


# --- our file: the phone the TLS client -----------------------------------------

def offer_case(title, size, client, extra=(), drop_at=None, come=True, want=0):
    path = os.path.join(WORK, "Holiday photo.jpg")
    data = os.urandom(size)
    with open(path, "wb") as f:
        f.write(data)
    p = subprocess.Popen([HOST, US, "offer", path, PHONE_FP, "3" if not come else "10"] + list(extra),
                         stdout=subprocess.PIPE, text=True)
    packet = None
    lines = []
    for line in p.stdout:
        lines.append(line.rstrip("\n"))
        if line.startswith("PACKET "):
            packet = json.loads(line[7:])
            break
    check(packet is not None and packet.get("type") == "kdeconnect.share.request",
          "%s: a kdeconnect.share.request was sent" % title)
    got = b""
    if packet is not None and come:
        body = packet.get("body", {})
        check(body.get("filename") == "Holiday photo.jpg" and packet.get("payloadSize") == size,
              "%s: filename and payloadSize %d" % (title, size))
        port = packet.get("payloadTransferInfo", {}).get("port", 0)
        check(1739 <= port <= 1764, "%s: the payload port %d is 1739-1764" % (title, port))
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        ctx.check_hostname = False
        ctx.verify_mode = ssl.CERT_REQUIRED
        ctx.load_verify_locations(cadata=our_cert_pem())   # the paired desktop's, pinned
        if client is not None:
            ctx.load_cert_chain(client[0], client[1])
        try:
            s = socket.create_connection(("127.0.0.1", port), timeout=20)
            t = ctx.wrap_socket(s)
            while True:
                if drop_at is not None and len(got) >= drop_at:
                    break
                b = t.recv(65536)
                if not b:
                    break
                got += b
            t.close()
        except (ssl.SSLError, OSError):
            pass
    lines += [l.rstrip("\n") for l in p.stdout]
    p.wait(60)
    result = [l for l in lines if l.startswith("RESULT ")]
    r = int(result[-1].split()[1]) if result else -1
    if want == 0:
        check(r == 0, "%s: RESULT ok (%d)" % (title, r))
        check(hashlib.sha256(got).digest() == hashlib.sha256(data).digest(),
              "%s: the phone has every byte (%d), SHA-256 equal" % (title, len(got)))
    else:
        check(r in want, "%s: refused or failed (result %d)" % (title, r))
        if drop_at is None:
            check(len(got) == 0, "%s: the phone got nothing" % title)
    return lines


def main():
    global PHONE_FP, US_FP
    os.makedirs(US, exist_ok=True)
    subprocess.run([HOST, US, "setup"], check=True)
    with open(os.path.join(US, "cert.pem"), "rb") as f:
        US_FP = hashlib.sha256(ssl.PEM_cert_to_DER_cert(f.read().decode())).hexdigest()
    phone = make_cert("phone", "phone_0123456789abcdef0123456789ab")
    other = make_cert("other", "phone_0123456789abcdef0123456789ab")
    PHONE_FP = phone[2]
    # h.payload's results
    OK, CONNECT, TLS, NO_CERT, WRONG_CERT, NOT_TAKEN, SHORT, NET = range(8)

    # the phone's files (three, as "Send files" with several chosen sends them)
    for size in (1, 200000, 1048576 + 17):
        fetch_case("phone to us, %d bytes" % size, size, phone, PHONE_FP)
    fetch_case("phone to us, it stops half way", 600000, phone, PHONE_FP, drop_at=300000, want=(SHORT, NET))
    fetch_case("phone to us, another certificate", 1000, other, PHONE_FP, want=(WRONG_CERT,))
    fetch_case("phone to us, not paired", 1000, phone, "", want=(WRONG_CERT,))

    # our files
    offer_case("us to phone, its certificate", 300000, phone)
    lines = offer_case("us to phone, no client certificate (HONOR)", 300000, None)
    check(any("no certificate" in l for l in lines), "no client certificate: said in the log")
    offer_case("us to phone, no certificate, another address", 1000, None, extra=("other",), want=(NO_CERT,))
    offer_case("us to phone, another certificate", 1000, other, want=(WRONG_CERT,))
    offer_case("us to phone, it stops half way", 8 * 1048576, phone, drop_at=1048576, want=(SHORT, NET))
    offer_case("us to phone, it never comes", 1000, phone, come=False, want=(NOT_TAKEN,))

    print("phonepeer: %d checks, %d failed" % (checks, failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
