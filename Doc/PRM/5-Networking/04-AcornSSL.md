# AcornSSL (TLS on mbedTLS)

**Changed from RISC OS 5.30.** AcornSSL 2.00 is 5.30's AcornSSL 1.09
ported to RiscOS-64 and to **mbedTLS 3.6.8** (`Sources/Lib/mbedTLS`),
with server-side additions. RiscOS-64 modules that need TLS use
AcornSSL rather than a private TLS stack: the WebDAV and CloudFS
clients, and the IPP printers. The module's own interface document is
`Sources/Networking/AcornSSL/doc/SWIs`, and this chapter summarises it.

| | |
|---|---|
| Chunk | &50F80 (**5.30**) |
| Errors | &813F20-&813F2C (5.30's E00-E09 unchanged; E10-E12 new) |
| Services | Service_URLModule &83E02 (R0 0 Started, 1 Dying), as 5.30 |
| Source | `Sources/Networking/AcornSSL/` |

## What is kept from 5.30

- The sixteen SWIs Creat to Send (&50F80-&50F8F). The numbers are
  5.30's cmhg numbers; 5.30's `hdr.AcornSSL` was wrong for Read and
  Send. `Version` returns 200.
- `SO_ACORNSSL_HOSTNAME` (&11E0) and `SO_ACORNSSL_PROMPTTIME` (&11E1).
- `UpCall_CertificateConfirm` (26) and `UpCall_CertificateConfirmEnd`
  (27).
- `Choices:WWW.AcornSSL.CertExcept`.
- Lazy handshakes, `MSG_PEEK`, `MSG_DONTWAIT` and `MSG_WAITALL`.

## What differs

| Area | RiscOS-64 |
|---|---|
| Handles | 32-bit opaque numbers (`&4xxxxxxx`), not pointers, so they fit translated 26/32-bit programs' registers |
| Option lengths | A host name is an 8-byte pointer; 4 is accepted from 32-bit callers |
| Protocols | TLS 1.2 and 1.3 only, 1.3 preferred |
| Cipher suites | AEAD with ephemeral key exchange only. AES-GCM first when the CPU has AES and PMULL (RK3399); ChaCha20-Poly1305 first otherwise (Pi 3). Cryptography Extension used inside a SIMD claim per SWI. |
| Waiting | A blocking socket waits at most a minute per read or write (change with `SO_RCVTIMEO`/`SO_SNDTIMEO`), then gives ETIMEDOUT |
| Desktop | No Wimp task, no certificate dialogue, no `*Desktop_AcornSSL`. Claim the UpCall to prompt. |
| Trust store | `Certs:CABundle` (`!Boot.Resources.!Certs`), else 5.30's `InetDBase:CertData`; then each file in `Certs:Trusted`. `AcornSSL$TestCA` adds one PEM file for testing only, and every use is logged. |

## New SWIs

| SWI | No. | Entry | Exit |
|---|---|---|---|
| AcornSSL_Bind | &50F90 | R0 handle, R1 address, R2 length | R0 0 |
| AcornSSL_Listen | &50F91 | R0 handle, R1 backlog | R0 0. Makes the handle a TLS listener using its certificates or the machine certificate. Session tickets (keys rotated daily), ALPN, client certificates if asked for. |
| AcornSSL_Accept | &50F92 | R0 listener, R1 address block, R2 pointer to its length | R0 new handle (handshake on first Recv, Send or Handshake) |
| AcornSSL_Certificate | &50F93 | R0 handle (before Listen), R1 PEM chain, R2 length, R3 PEM key, R4 length, R5 SNI host name or 0 for the default | R0 0. Up to 8 per listener. The key is copied. |
| AcornSSL_Handshake | &50F94 | R0 handle | R0 0, ENOTCONN (non-blocking, not finished), or the error |
| AcornSSL_Info | &50F95 | R0 handle, R1 reason, R2 buffer, R3 size | reasons: 0 version string, 1 cipher suite, 2 ALPN, 3 peer certificate as text, 4 (R0 verify flags, R1 handshake time in cs, R2 bytes read, R3 bytes written), 5 checked host name, 6 (R0 socket number) |
| AcornSSL_SelfTest | &50F96 | | R0 failed checks |

New socket options (Setsockopt at SOL_SOCKET, before the handshake):

| Option | Value | Meaning |
|---|---|---|
| `SO_ACORNSSL_ALPN` | &11E8 | String such as "h2,http/1.1", optlen 8 |
| `SO_ACORNSSL_MINVERSION` | &11E9 | &0303 (TLS 1.2, default) or &0304 (TLS 1.3 only) |
| `SO_ACORNSSL_VERIFY` | &11EA | Listener: 0 no client certificate, 1 asked for, 2 required |

**Machine certificate.** A listener with no certificate uses
`<Certs$Dir>.Machine.Cert` and `.Key`. These are made on first use: a
P-256 key with a self-signed certificate for `Inet$HostName`, valid
for ten years, the key readable by its owner only.

**New errors:**

| Number | Token | Meaning |
|---|---|---|
| &813F2A | E10 | Refused: the certificate failed (with the reason) |
| &813F2B | E11 | Not listening |
| &813F2C | E12 | No certificate |

Socket errors are the Internet module's (`&20E00` + errno).

## * Commands (New)

| Command | Meaning |
|---|---|
| `*SSLInfo [<handle>]` | The trust store and every open handle; with a handle, its peer certificate. Keys are never shown. |
| `*SSLTest` | Self-test: a TLS 1.3 handshake over 127.0.0.1 with an in-memory CA, then 64 KB each way, then a wrong name and an untrusted issuer, both refused |
| `*SSLTest <host> [<port> [<path>]]` | One verified GET, with time and rate |
| `*SSLTest Serve [<port>]` | Answers one https request on 8443 using the machine certificate |

## Related

[Programmer notes](09-Programmer-Notes.md). See the RISC OS 5.30 PRM
and `doc.AcornSSL` for the compatible part.
