# Programmer notes: writing network software and network modules

## Choosing an interface

| You are writing | Use |
|---|---|
| A native application | CLib's BSD sockets (`socket`, `connect`, `poll`, `getaddrinfo`). They are built on the Socket SWIs and attach sockets as descriptors, so `poll` and `select` work across sockets, pipes, timers and the terminal together. |
| A 26/32-bit application | The **5.30** Socket SWIs, unchanged, through the translator. AcornSSL handles are 32-bit so they fit. |
| A module | The Socket SWIs from a **worker** (`OS_Worker`), never from a ticker or an interrupt handler |
| TLS (client or server) | AcornSSL (&50F80): `Creat`, `Connect`, `Send`/`Recv`; for a server, `Bind`, `Listen`, `Accept`, `Certificate`. Do not link a TLS library into a module. |
| Name lookup | `Resolver_GetHostByName` (blocking) or `Resolver_GetHost` (poll with EINPROGRESS). R0 = 28 gives AAAA records. |
| A network driver | DCI 4, as changed below |

## Rules for network modules

These come from the headers of the modules in `Sources/Networking/`.

1. **Mark the module SMP-safe** and protect your own state with your
   own locks. The Internet module runs without the RISC OS lock.
2. **Never call the Internet module from a ticker.** While holding its
   own lock, the Internet module may be waiting for the RISC OS lock
   that a ticker holds (`Sources/Networking/SSHServer/c/module`). Let
   the ticker wake a worker, and make socket calls from the worker.
   ShareFS, NFS, SMB, WireGuard, SSHServer and DHCP's socket work all
   follow this pattern.
3. **Wait in `Socket_Select`.** Blocking calls (Select, Recv, Accept)
   release the stack lock while they wait. A worker blocked in
   `Socket_Select` costs nothing (`Sources/Networking/ShareFS/c/module`).
4. **Use events rather than polling** where you can. WireGuard wakes
   its worker on `EventV`, `Event_Internet` SocketAsync.
5. **Do privileged configuration from the worker.** A worker runs with
   no task, and so as root. Interface addresses and routes
   (`SIOCSIFADDR`, `SIOCADDRT`) need an administrator's socket, and a
   program's call gets EPERM. WireGuard and DHCP configure the stack
   from their workers for this reason.
6. **Log every connection, refusal, start and stop on serial.** Keep
   recent lines for a `*<Module> Log` command.
7. **Check rights in SWIs and commands.** They run with their caller's
   ids. An administrator is root or a member of group wheel (gid 10),
   read with `OS_Process 20`. The refusal is &46D.
8. **Keep secrets out of logs and returns.** Passwords and keys stay
   in module memory and are never logged or given back. Files that
   hold them are owner-only (WebDAV, SFTPFS, CloudFS, VNCServer,
   AcornSSL).
9. **Open firewall ports deliberately.** A server module's ports must
   either be added to the firewall's service table
   (`Sources/Networking/Internet/c/firewall`, `services[]`) or opened
   by the user with `*Firewall allow`. Otherwise inbound connections
   are dropped.

## DCI 4 drivers (Changed)

`Sources/Networking/DCI/h/dci` keeps the DCI 4 SWI reasons, services,
dib, receive header and flags with their 5.30 names and values. There
is **no MbufManager**, which brings two changes:

- **Buffers.** A packet crosses as a chain of `dci_buf_t` (next, data,
  length), not as mbufs. On receive, the first element holds the
  RxHdr and the next holds the frame after its Ethernet header. On
  transmit, the chain is the frame after its header.
- **Ownership never crosses.** The protocol's receive handler must
  copy what it wants before returning. Transmit always copies. Neither
  side frees the other's memory.

**The receive handler** is a C function, `handler(dib, chain, pw)`.
In 5.30 it was entered with R0 = dib, R1 = chain, R12 = pw. It may be
called from a USB completion or an interrupt with interrupts off, so it
must be short and must not wait.

**Transmit must never call the Internet module.** It may be called
with the stack lock held. Copy the packet to a queue and wake your
worker, as WireGuard and WiFi do (`Sources/Networking/WireGuard/c/dci`).

**A point-to-point unit** (VPN or PPP-like) sets `INQ_POINTOPOINT`,
so the Internet module claims IP only and sends without ARP.

Model drivers to copy:

| Driver | Source | Kind |
|---|---|---|
| WiFi | `Sources/Networking/WiFi/c/dci` | Ethernet-like |
| WireGuard | `Sources/Networking/WireGuard/c/dci` | point-to-point |
| USB Ethernet | `Sources/HWSupport/USB/c/ether` | Ethernet-like |

## Making a module's handles into descriptors

A module that hands out handles can let programs hold them as
descriptors, as the Internet module does with sockets:

1. Register a source with `OS_Descriptor 20`, passing `ready`,
   `release` and optionally `rw` callbacks.
2. Call `OS_Descriptor 21` whenever readiness changes.
3. Call `OS_Descriptor 27` when the module closes a handle itself.

For device-like interfaces, `OS_Descriptor 31` publishes a name under
`/dev`. See Volume 4, [POSIX files](../4-FilingSystems-Devices/03-POSIX-Files.md).

## Reading the stack's state

Use `Socket_Sysctl` with `{4, 2, 0, INETCTL_x}`
([The Internet module](01-Internet.md#socket_sysctl-tables-changed)).
Do not walk private structures. `/proc/net/*` is built from the same
tables.

## Related

Volume 6 (POSIX, Linux and Windows) covers porting Linux network
software.
