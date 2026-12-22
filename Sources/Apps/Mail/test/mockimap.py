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

  mockimap.py [port] [--no-move] [--second] [--dump dir]

Answers CAPABILITY (with MOVE unless --no-move), LOGIN (user "test",
password "secret"; anything else is refused), LIST, SELECT of any of its
mailboxes (INBOX, Drafts, Sent, Spam (\\Junk), Trash, Projects,
Projects/RISC OS), FETCH n:m (UID FLAGS BODY.PEEK[HEADER.FIELDS (...)]),
UID FETCH (BODY[] marks it \\Seen), UID STORE +/-FLAGS, UID COPY, UID MOVE,
EXPUNGE, CREATE, RENAME, DELETE, SUBSCRIBE, UNSUBSCRIBE, NOOP and LOGOUT.
--second serves another account's mailboxes instead (user "test2",
password "secret2"), nested two deep, the delimiter ".".  The INBOX's messages are plain, quoted-printable
Latin-1, multipart/alternative with base64 UTF-8, an HTML-only one and RFC
2047 encoded subjects.  Changes are kept while it runs.  --dump writes
each INBOX message as a file (for test.mimetest) and stops."""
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

# The mailboxes: each a list of [uid, message, flags], in sequence order.
SENT = crlf("""From: Test Person <test@example.org>
To: Alice Example <alice@example.org>
Date: Sat, 19 Dec 2026 08:05:00 +0000
Subject: Re: First message, plain text

Thanks Alice, it arrived.
""")
PROJECT = crlf("""From: Dave <dave@example.org>
To: test@example.org
Date: Sat, 19 Dec 2026 11:20:00 +0000
Subject: Build notes for the weekend

The image is on the server.  Nothing else to report.
""")
FOLDERS = [("\\HasNoChildren", "INBOX"), ("\\HasNoChildren \\Drafts", "Drafts"), ("\\HasNoChildren \\Sent", "Sent"),
           ("\\HasNoChildren \\Junk", "Spam"), ("\\HasNoChildren \\Trash", "Trash"), ("\\HasChildren", "Projects"),
           ("\\HasNoChildren", "Projects/RISC OS")]
BOXES = {"INBOX": [[101 + i, m, {"\\Seen"} if i < 2 else set()] for i, m in enumerate(MESSAGES)],
         "Drafts": [], "Sent": [[1, SENT, {"\\Seen"}]], "Spam": [], "Trash": [], "Projects": [],
         "Projects/RISC OS": [[1, PROJECT, set()]]}
DELIM = "/"

def second_server():
    """--second: another account's server, its hierarchy delimiter ".",
    other folders and messages, nested two deep."""
    global FOLDERS, BOXES, DELIM
    DELIM = "."
    work = crlf("""From: Erin Office <erin@work.example>
To: test2@work.example
Date: Sat, 19 Dec 2026 16:45:00 +0000
Subject: Quarterly figures

The figures are in the shared folder.
""")
    plan = crlf("""From: Frank <frank@work.example>
To: test2@work.example
Date: Sun, 20 Dec 2026 07:10:00 +0000
Subject: Plan for 2027

Draft attached next week.
""")
    FOLDERS = [("\\HasChildren", "INBOX"), ("\\HasNoChildren \\Sent", "INBOX.Sent"),
               ("\\HasNoChildren \\Trash", "INBOX.Trash"), ("\\HasChildren", "Clients"),
               ("\\HasChildren", "Clients.Acme"), ("\\HasNoChildren", "Clients.Acme.2026")]
    BOXES = {"INBOX": [[1, work, set()], [2, plan, set()]], "INBOX.Sent": [], "INBOX.Trash": [], "Clients": [],
             "Clients.Acme": [[1, plan, {"\\Seen"}]], "Clients.Acme.2026": []}

NEXT = {}
LOCK = threading.Lock()

def headers_of(m, fields):
    head = m.split(b"\r\n\r\n", 1)[0] + b"\r\n"
    out = b""
    lines = re.split(rb"\r\n(?![ \t])", head)
    for l in lines:
        name = l.split(b":", 1)[0].decode().upper()
        if name in fields:
            out += l + b"\r\n"
    return out + b"\r\n"

def mailbox(arg):
    """A quoted or atom mailbox name, INBOX in any case as INBOX."""
    m = re.match(r'"((?:[^"\\]|\\.)*)"', arg)
    name = re.sub(r"\\(.)", r"\1", m.group(1)) if m else arg.split(" ")[0]
    return "INBOX" if name.upper() == "INBOX" else name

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
        if cmd == "UID" and " " in arg:
            sub, arg = arg.split(" ", 1)
            cmd = "UID " + sub.upper()
        with LOCK:
            box = BOXES.get(folder) if folder else None
            if cmd == "CAPABILITY":
                send("* CAPABILITY IMAP4rev1 AUTH=PLAIN%s\r\n%s OK done\r\n" % ("" if NOMOVE else " MOVE", tag))
            elif cmd == "LOGIN":
                words = [re.sub(r"\\(.)", r"\1", q) if q or not a else a
                         for q, a in re.findall(r'"((?:[^"\\]|\\.)*)"|(\S+)', arg)]
                if words == (["test2", "secret2"] if DELIM == "." else ["test", "secret"]):
                    authed = True
                    send("%s OK LOGIN completed\r\n" % tag)
                else:
                    send("%s NO [AUTHENTICATIONFAILED] Invalid credentials\r\n" % tag)
            elif cmd == "LIST" and authed:
                for a, n in FOLDERS:
                    send('* LIST (%s) "%s" "%s"\r\n' % (a, DELIM, n))
                send("%s OK LIST completed\r\n" % tag)
            elif cmd == "SELECT" and authed:
                name = mailbox(arg)
                if name not in BOXES:
                    send("%s NO no such mailbox\r\n" % tag)
                    continue
                folder = name
                send("* FLAGS (\\Seen \\Deleted)\r\n* %d EXISTS\r\n* 0 RECENT\r\n* OK [UIDVALIDITY 1] ok\r\n"
                     "%s OK [READ-WRITE] SELECT completed\r\n" % (len(BOXES[name]), tag))
            elif cmd == "FETCH" and authed and box is not None:
                rng = arg.split(" ", 1)[0]
                lo, hi = (rng.split(":") + [rng])[:2]
                hf = re.search(r"HEADER\.FIELDS \(([^)]*)\)", arg)
                fields = set(hf.group(1).upper().split()) if hf else set()
                for n in range(int(lo), min(int(hi), len(box)) + 1):
                    uid, msg, fl = box[n - 1]
                    if not hf:
                        send("* %d FETCH (UID %d FLAGS (%s))\r\n" % (n, uid, " ".join(sorted(fl))))
                        continue
                    h = headers_of(msg, fields)
                    send(b"* %d FETCH (UID %d FLAGS (%s) BODY[HEADER.FIELDS (%s)] {%d}\r\n"
                         % (n, uid, " ".join(sorted(fl)).encode(), " ".join(sorted(fields)).encode(), len(h)) + h + b")\r\n")
                send("%s OK FETCH completed\r\n" % tag)
            elif cmd == "UID FETCH" and authed and box is not None:
                uid = int(arg.split(" ")[0])
                for n, (u, msg, fl) in enumerate(box, 1):
                    if u == uid:
                        if "PEEK" not in arg.upper():
                            fl.add("\\Seen")
                        send(b"* %d FETCH (UID %d BODY[] {%d}\r\n" % (n, uid, len(msg)) + msg + b")\r\n")
                send("%s OK UID FETCH completed\r\n" % tag)
            elif cmd == "UID STORE" and authed and box is not None:
                rng = arg.split(" ")[0]
                lo, hi = (rng.split(":") + [rng])[:2]
                lo, hi = int(lo), (10 ** 9 if hi == "*" else int(hi))
                flags = re.findall(r"\\\w+", arg.split("(", 1)[1]) if "(" in arg else []
                for u, msg, fl in box:
                    if lo <= u <= hi:
                        for x in flags:
                            (fl.discard if "-FLAGS" in arg.upper() else fl.add)(x)
                send("%s OK STORE completed\r\n" % tag)
            elif cmd in ("UID COPY", "UID MOVE") and authed and box is not None and (cmd == "UID COPY" or not NOMOVE):
                uid_s, rest = arg.split(" ", 1)
                dest = mailbox(rest)
                if dest not in BOXES:
                    send("%s NO [TRYCREATE] no such mailbox\r\n" % tag)
                    continue
                for n, item in enumerate(box, 1):
                    if item[0] == int(uid_s):
                        BOXES[dest].append([NEXT.setdefault(dest, 200), item[1], set(item[2]) - {"\\Deleted"}])
                        NEXT[dest] += 1
                        if cmd == "UID MOVE":
                            del box[n - 1]
                            send("* %d EXPUNGE\r\n" % n)
                        break
                send("%s OK %s completed\r\n" % (tag, cmd[4:]))
            elif cmd == "EXPUNGE" and authed and box is not None:
                n = 1
                while n <= len(box):
                    if "\\Deleted" in box[n - 1][2]:
                        del box[n - 1]
                        send("* %d EXPUNGE\r\n" % n)
                    else:
                        n += 1
                send("%s OK EXPUNGE completed\r\n" % tag)
            elif cmd in ("CREATE", "DELETE", "SUBSCRIBE", "UNSUBSCRIBE") and authed:
                name = mailbox(arg)
                if cmd == "CREATE":
                    if name in BOXES:
                        send("%s NO [ALREADYEXISTS] Mailbox exists\r\n" % tag)
                        continue
                    BOXES[name] = []
                    FOLDERS.append(("\\HasNoChildren", name))
                elif cmd == "DELETE":
                    if name not in BOXES or name == "INBOX":
                        send("%s NO [NONEXISTENT] No such mailbox\r\n" % tag)
                        continue
                    del BOXES[name]
                    FOLDERS[:] = [(a, n) for a, n in FOLDERS if n != name]
                send("%s OK %s completed\r\n" % (tag, cmd))
            elif cmd == "RENAME" and authed:
                old = mailbox(arg)
                rest = arg[len(arg) - len(arg.lstrip()):]
                m = re.match(r'("(?:[^"\\]|\\.)*"|\S+) (.*)', arg)
                new = mailbox(m.group(2)) if m else ""
                if old not in BOXES or not new or new in BOXES:
                    send("%s NO cannot rename\r\n" % tag)
                    continue
                for n in [n for n in list(BOXES) if n == old or n.startswith(old + DELIM)]:
                    BOXES[new + n[len(old):]] = BOXES.pop(n)
                FOLDERS[:] = [(a, new + n[len(old):] if n == old or n.startswith(old + DELIM) else n) for a, n in FOLDERS]
                send("%s OK RENAME completed\r\n" % tag)
            elif cmd == "NOOP":
                send("%s OK NOOP\r\n" % tag)
            elif cmd == "LOGOUT":
                send("* BYE bye\r\n%s OK LOGOUT\r\n" % tag)
                return
            else:
                send("%s BAD unknown or not allowed\r\n" % tag)

NOMOVE = False

def main():
    args = sys.argv[1:]
    if "--dump" in args:
        d = args[args.index("--dump") + 1]
        os.makedirs(d, exist_ok=True)
        for i, m in enumerate(MESSAGES):
            open(os.path.join(d, "m%d" % (i + 1)), "wb").write(m)
        return
    global NOMOVE
    NOMOVE = "--no-move" in args
    args = [a for a in args if a != "--no-move"]
    if "--second" in args:
        second_server()
        args = [a for a in args if a != "--second"]
    NEXT.update({name: 200 for name in BOXES})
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
