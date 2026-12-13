# Copyright 2026 RISC OS Developments Ltd
# Licensed under the Apache License, Version 2.0 (see LICENSE).
#
# Reads t_cipher's printed lines and checks them against Python's
# cryptography (AES-XTS, AES-ECB for CBC-CTS, HKDF-SHA512) and a small model
# of ChaCha12 written here from RFC 8439 (the rounds halved).
import sys
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives import hashes

lines = dict(l.split(" ", 1) for l in sys.stdin.read().split("\n") if " " in l)
key = bytes.fromhex(lines["key"].strip()); buf = bytes.fromhex(lines["buf"].strip())
bad = 0
def ok(name, good):
    global bad
    print(("ok   " if good else "FAIL ") + name)
    bad += 0 if good else 1

tweak = (0x123456789).to_bytes(16, "little")
e = Cipher(algorithms.AES(key), modes.XTS(tweak)).encryptor()
ok("XTS against cryptography", e.update(buf) + e.finalize() == bytes.fromhex(lines["xts512"].strip()))

h = HKDF(algorithm=hashes.SHA512(), length=64, salt=b"salt", info=b"fscrypt").derive(key)
ok("HKDF-SHA512 against cryptography", h == bytes.fromhex(lines["hkdf"].strip()))

def ecb(k, b):
    c = Cipher(algorithms.AES(k), modes.ECB()).encryptor(); return c.update(b) + c.finalize()
def cts(k, iv, p):
    n = len(p); blocks = (n + 15) // 16; d = n - 16 * (blocks - 1)
    out = b""; chain = iv
    for i in range(blocks - 2):
        c = ecb(k, bytes(a ^ b for a, b in zip(p[16*i:16*i+16], chain))); out += c; chain = c
    p1 = p[16*(blocks-2):16*(blocks-1)]; p2 = p[16*(blocks-1):]
    e1 = ecb(k, bytes(a ^ b for a, b in zip(p1, chain)))
    cn = ecb(k, bytes(a ^ b for a, b in zip(p2 + bytes(16 - d), e1)))
    return out + cn + e1[:d]
for n in (17, 32, 47):
    got = bytes.fromhex(lines["cts%d" % n].strip())
    ok("CBC-CTS %d (CS3)" % n, got == cts(key[:32], bytes([0x5a]) * 16, buf[:n]))

M = 0xffffffff
def rotl(v, c): return ((v << c) & M) | (v >> (32 - c))
def qr(x, a, b, c, d):
    x[a] = (x[a] + x[b]) & M; x[d] = rotl(x[d] ^ x[a], 16)
    x[c] = (x[c] + x[d]) & M; x[b] = rotl(x[b] ^ x[c], 12)
    x[a] = (x[a] + x[b]) & M; x[d] = rotl(x[d] ^ x[a], 8)
    x[c] = (x[c] + x[d]) & M; x[b] = rotl(x[b] ^ x[c], 7)
def rounds(x):
    for _ in range(6):
        qr(x,0,4,8,12); qr(x,1,5,9,13); qr(x,2,6,10,14); qr(x,3,7,11,15)
        qr(x,0,5,10,15); qr(x,1,6,11,12); qr(x,2,7,8,13); qr(x,3,4,9,14)
def words(b): return [int.from_bytes(b[i:i+4], "little") for i in range(0, len(b), 4)]
C = [0x61707865, 0x3320646e, 0x79622d32, 0x6b206574]
def hchacha(k, n):
    x = C + words(k) + words(n); rounds(x)
    return b"".join(v.to_bytes(4, "little") for v in x[0:4] + x[12:16])
def xchacha(k, n, data):
    sub = hchacha(k, n[:16]); out = b""; ctr = 0
    while len(out) < len(data):
        s = C + words(sub) + [ctr & M, ctr >> 32] + words(n[16:24]); x = list(s); rounds(x)
        out += b"".join(((a + b) & M).to_bytes(4, "little") for a, b in zip(x, s)); ctr += 1
    return bytes(a ^ b for a, b in zip(data, out))
ok("XChaCha12 against the model", xchacha(key[:32], bytes(range(24)), buf[:300]) == bytes.fromhex(lines["xchacha12"].strip()))
print("failures %d" % (bad + int(lines["failures"])))
sys.exit(1 if bad or int(lines["failures"]) else 0)
