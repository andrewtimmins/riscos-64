# Copyright 2026 RISC OS Developments Ltd
# Licensed under the Apache License, Version 2.0 (see LICENSE).
#
# Reads t_fscrypt's printed lines and works the same out as Linux's fscrypt
# does (fs/crypto: keysetup.c's HKDF-SHA512 per-file keys, fname.c's zero
# padding and CBC-CTS with IV 0, crypto.c's XTS IVs), with Python's
# cryptography.
import sys
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives import hashes

lines = {}
for l in sys.stdin.read().split("\n"):
    if " " in l:
        k, v = l.split(" ", 1)
        lines.setdefault(k, []).append(v)
def one(k): return bytes.fromhex(lines[k][-1].strip())
bad = 0
def ok(name, good):
    global bad
    print(("ok   " if good else "FAIL ") + name)
    bad += 0 if good else 1

master = one("master"); nonce = one("nonce")
def derive(ctx, more, n):
    return HKDF(algorithm=hashes.SHA512(), length=n, salt=None, info=b"fscrypt\0" + bytes([ctx]) + more).derive(master)
ok("key identifier (HKDF context 1)", derive(1, b"", 16) == one("identifier"))

def ecb(k, b):
    c = Cipher(algorithms.AES(k), modes.ECB()).encryptor(); return c.update(b) + c.finalize()
def cts(k, iv, p):
    n = len(p); blocks = (n + 15) // 16; d = n - 16 * (blocks - 1)
    if blocks == 1:
        return ecb(k, bytes(a ^ b for a, b in zip(p, iv)))
    out = b""; chain = iv
    for i in range(blocks - 2):
        c = ecb(k, bytes(a ^ b for a, b in zip(p[16*i:16*i+16], chain))); out += c; chain = c
    p1 = p[16*(blocks-2):16*(blocks-1)]; p2 = p[16*(blocks-1):]
    e1 = ecb(k, bytes(a ^ b for a, b in zip(p1, chain)))
    cn = ecb(k, bytes(a ^ b for a, b in zip(p2 + bytes(16 - d), e1)))
    return out + cn + e1[:d]

namekey = derive(2, nonce, 32)
for i in range(4):
    plain, got = lines["ctsname%d" % i]
    plain = plain.encode(); got = bytes.fromhex(got.strip())
    padded = plain + bytes(len(got) - len(plain))
    ok("name %r as fscrypt encrypts it (%d bytes)" % (plain.decode(), len(got)), cts(namekey, bytes(16), padded) == got)

key = derive(2, nonce, 64)
plain = bytes((i * 13 + 5) & 255 for i in range(2048)); out = b""
for u in range(4):
    e = Cipher(algorithms.AES(key), modes.XTS((3 + u).to_bytes(16, "little"))).encryptor()
    out += e.update(plain[512*u:512*u+512]) + e.finalize()
ok("contents as fscrypt encrypts them (AES-256-XTS, 512-byte units from 3)", out == one("xts"))
sys.exit(1 if bad else 0)
