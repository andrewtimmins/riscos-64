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
"""A plain-text IMAP server for testing !Mail (Apps.Mail), no TLS.

  mockimap.py [port] [--dump dir]

Answers CAPABILITY, LOGIN (user "test", password "secret"; anything else
is refused), SELECT INBOX, FETCH n:m (UID BODY.PEEK[HEADER.FIELDS (...)]),
UID FETCH u (BODY.PEEK[]), NOOP and LOGOUT, over a few fake messages:
plain, quoted-printable Latin-1, multipart/alternative with base64 UTF-8,
an HTML-only one and RFC 2047 encoded subjects.  --dump writes each
message as a file (for test.mimetest) and stops."""
import base64, os, re, socket, sys, threading

def crlf(s):
    return s.replace("\r\n", "\n").replace("\n", "\r\n").encode("latin-1")

MESSAGES = [
    crlf("""From: Alice Example <alice@example.org>
To: Andy <andy@example.org>
Date: Mon, 14 Dec 2026 09:12:00 +0000
Subject: First message, plain text
Content-Type: text/plain; charset=us-ascii

Hello Andy,

This is a plain text message from the mock IMAP server.

Alice
"""),
    crlf("""From: =?iso-8859-1?Q?Ren=E9e_Fran=E7ois?= <renee@example.fr>
To: andy@example.org
Date: Tue, 15 Dec 2026 10:30:00 +0100
Subject: =?iso-8859-1?Q?Caf=E9_cr=E8me_=E0_la_carte?=
MIME-Version: 1.0
Content-Type: text/plain; charset=iso-8859-1
Content-Transfer-Encoding: quoted-printable

Bonjour Andy,

Le caf=E9 co=FBte 3,50 =A3 aujourd'hui. Ceci est une ligne tr=E8s longue qui =
est coup=E9e en quoted-printable et doit =EAtre rejointe.

=C0 bient=F4t,
Ren=E9e
"""),
    None,   # multipart, below (UTF-8 bytes)
    crlf("""From: News <news@example.com>
To: andy@example.org
Date: Thu, 17 Dec 2026 18:00:00 +0000
Subject: =?UTF-8?B?SFRNTCBvbmx5IOKAkyBuZXdzbGV0dGVy?=
MIME-Version: 1.0
Content-Type: text/html; charset=utf-8

<html><head><style>p {color: red}</style></head><body><h1>Newsletter</h1><p>This message is <b>HTML</b> only &amp; has no text part.</p><ul><li>One</li><li>Two</li></ul></body></html>
"""),
    crlf("""From: Bob <bob@example.net>
To: andy@example.org
Date: Fri, 18 Dec 2026 23:59:00 +0000
Subject: Newest: the long one
Content-Type: text/plain

""" + "\n".join("Line %d of a long message, to show that the reading window scrolls." % i for i in range(1, 121)) + "\n"),
]

_body = "Hi Andy,\n\nThis is the plain part of a multipart message – with “smart quotes”, €5 and é.\n\nCarol\n"
MESSAGES[2] = ("""From: =?utf-8?B?Q2Fyb2wg4oCcQ+KAnQ==?= <carol@example.com>\r
To: andy@example.org\r
Date: Wed, 16 Dec 2026 14:00:00 +0000\r
Subject: =?utf-8?Q?Multipart_=E2=80=93_alternative?=\r
MIME-Version: 1.0\r
Content-Type: multipart/alternative; boundary="b1_xyz"\r
\r
This is a multi-part message in MIME format.\r
--b1_xyz\r
Content-Type: text/plain; charset=utf-8\r
Content-Transfer-Encoding: base64\r
\r
""" + base64.encodebytes(_body.replace("\n", "\r\n").encode("utf-8")).decode().replace("\n", "\r\n") + """\r
--b1_xyz\r
Content-Type: text/html; charset=utf-8\r
\r
<p>HTML part: should not be shown</p>\r
--b1_xyz--\r
""").encode("latin-1")

UIDS = [101, 102, 103, 104, 105]
SEEN = {101, 102}
DELETED = set()
FOLDERS = [("\\HasNoChildren", "INBOX"), ("\\HasNoChildren \\Drafts", "Drafts"), ("\\HasNoChildren \\Sent", "Sent"),
           ("\\HasNoChildren \\Junk", "Spam"), ("\\HasNoChildren \\Trash", "Trash"), ("\\HasChildren", "Projects"),
           ("\\HasNoChildren", "Projects/RISC OS")]

def headers_of(m, fields):
    head = m.split(b"\r\n\r\n", 1)[0] + b"\r\n"
    out = b""
    lines = re.split(rb"\r\n(?![ \t])", head)
    for l in lines:
        name = l.split(b":", 1)[0].decode().upper()
        if name in fields:
            out += l + b"\r\n"
    return out + b"\r\n"

def serve(conn):
    f = conn.makefile("rb")
    def send(b):
        conn.sendall(b if isinstance(b, bytes) else b.encode())
    send("* OK [CAPABILITY IMAP4rev1 AUTH=PLAIN] Mock IMAP ready\r\n")
    authed = False
    folder = None
    while True:
        line = f.readline()
        if not line:
            return
        text = line.decode("latin-1").rstrip("\r\n")
        print("C:", re.sub(r'(LOGIN \S+) .*', r'\1 ****', text), flush=True)
        parts = text.split(" ", 2)
        tag = parts[0]
        cmd = parts[1].upper() if len(parts) > 1 else ""
        arg = parts[2] if len(parts) > 2 else ""
        if cmd == "CAPABILITY":
            send("* CAPABILITY IMAP4rev1 AUTH=PLAIN\r\n%s OK done\r\n" % tag)
        elif cmd == "LOGIN":
            m = re.match(r'"((?:[^"\\]|\\.)*)" "((?:[^"\\]|\\.)*)"', arg) or re.match(r'(\S+) (\S+)', arg)
            if m and m.group(1) == "test" and m.group(2) == "secret":
                authed = True
                send("%s OK LOGIN completed\r\n" % tag)
            else:
                send("%s NO [AUTHENTICATIONFAILED] Invalid credentials\r\n" % tag)
        elif cmd == "LIST" and authed:
            for a, n in FOLDERS:
                send('* LIST (%s) "/" "%s"\r\n' % (a, n))
            send("%s OK LIST completed\r\n" % tag)
        elif cmd == "SELECT" and authed and arg.strip('"').upper() != "INBOX":
            folder = arg.strip('"')
            send("* 0 EXISTS\r\n%s OK [READ-WRITE] SELECT completed\r\n" % tag)
        elif cmd == "SELECT" and authed:
            folder = "INBOX"
            send("* FLAGS (\\Seen)\r\n* %d EXISTS\r\n* 0 RECENT\r\n* OK [UIDVALIDITY 1] ok\r\n%s OK [READ-WRITE] SELECT completed\r\n"
                 % (len(MESSAGES), tag))
        elif cmd == "FETCH" and authed:
            rng = arg.split(" ", 1)[0]
            lo, hi = (rng.split(":") + [rng])[:2]
            fields = set(re.search(r"HEADER\.FIELDS \(([^)]*)\)", arg).group(1).upper().split())
            for n in range(int(lo), int(hi) + 1):
                h = headers_of(MESSAGES[n - 1], fields)
                fl = b"\\Seen" if UIDS[n - 1] in SEEN else b""
                send(b"* %d FETCH (UID %d FLAGS (%s) BODY[HEADER.FIELDS (%s)] {%d}\r\n" % (n, UIDS[n - 1], fl, " ".join(sorted(fields)).encode(), len(h)) + h + b")\r\n")
            send("%s OK FETCH completed\r\n" % tag)
        elif cmd == "UID" and authed and arg.upper().startswith("STORE"):
            uid = int(arg.split(" ")[1])
            if "\\Seen" in arg:
                (SEEN.add if "+FLAGS" in arg else SEEN.discard)(uid)
            if "\\Deleted" in arg:
                DELETED.add(uid)
            send("%s OK STORE completed\r\n" % tag)
        elif cmd == "UID" and authed and arg.upper().startswith("COPY"):
            send("%s OK COPY completed\r\n" % tag)
        elif cmd == "EXPUNGE" and authed:
            for uid in sorted(DELETED, reverse=True):
                if uid in UIDS:
                    i = UIDS.index(uid)
                    send("* %d EXPUNGE\r\n" % (i + 1))
                    del UIDS[i]; del MESSAGES[i]
            DELETED.clear()
            send("%s OK EXPUNGE completed\r\n" % tag)
        elif cmd == "UID" and authed and arg.upper().startswith("FETCH"):
            uid = int(arg.split(" ")[1])
            if uid in UIDS:
                n = UIDS.index(uid) + 1
                m = MESSAGES[n - 1]
                if "PEEK" not in arg.upper():
                    SEEN.add(uid)
                send(b"* %d FETCH (UID %d BODY[] {%d}\r\n" % (n, uid, len(m)) + m + b")\r\n")
            send("%s OK UID FETCH completed\r\n" % tag)
        elif cmd == "NOOP":
            send("%s OK NOOP\r\n" % tag)
        elif cmd == "LOGOUT":
            send("* BYE bye\r\n%s OK LOGOUT\r\n" % tag)
            return
        else:
            send("%s BAD unknown or not allowed\r\n" % tag)

def main():
    args = sys.argv[1:]
    if "--dump" in args:
        d = args[args.index("--dump") + 1]
        os.makedirs(d, exist_ok=True)
        for i, m in enumerate(MESSAGES):
            open(os.path.join(d, "m%d" % (i + 1)), "wb").write(m)
        return
    port = int(args[0]) if args else 1143
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("0.0.0.0", port))
    s.listen(5)
    print("mockimap on", port, flush=True)
    while True:
        c, a = s.accept()
        print("connection from", a, flush=True)
        threading.Thread(target=lambda: (serve(c), c.close()), daemon=True).start()

main()
