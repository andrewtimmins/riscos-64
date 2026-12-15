# The Internet module

**Changed from RISC OS 5.30.** The socket SWIs keep 5.30's names,
numbers and registers. The module is a C port of the 32-bit Internet
module, with IPv6, a firewall, connection sharing (NAT), sockets as
POSIX descriptors and SMP-safe locking added.

Legend: **5.30** = unchanged (use the RISC OS 5.30 PRM); **Changed** =
5.30 interface with differences described here; **New** = RiscOS-64's
own.

| | |
|---|---|
| Module | Internet (SMP-safe) |
| SWI chunk | `&41200`, prefix `Socket_` (**5.30**) |
| Errors | `&20E00` + BSD errno, with the original's messages |
| Source | `Sources/Networking/Internet/` (`c/module`, `c/socket`, `c/if`, `c/ip`, `c/ip6`, `c/nd6`, `c/icmp`, `c/icmp6`, `c/igmp`, `c/tcp`, `c/udp`, `c/arp`, `c/route`, `c/firewall`, `c/nat`, `c/inetstat`, `c/commands`); tables `Sources/Lib/KernelLib/h/inetstat` |

## Overview

### Structure and locking (Changed)

```mermaid
flowchart LR
  DRV[DCI 4 driver: EtherUSB, WiFi, WireGuard] -->|receive handler: copy to ring, may be in IRQ| RING[(rx ring)]
  RING --> WK[Internet worker: if_poll, ip_input]
  TK[centisecond ticker: protocol timers] --> STACK
  WK --> STACK[Stack under inet_lock]
  SWI[Socket SWIs on caller's thread] --> STACK
  STACK -->|frames out| SND[per-interface sender worker] -->|DCI Transmit, may wait| DRV
```

- **One lock.** The stack has a single lock, `inet_lock`, which plays
  the role `splnet` played. A waiter spins briefly, then sleeps on the
  lock word.
- **Receive path.** The DCI receive handler (`inet_rx`) may run in an
  interrupt on any CPU, so it never takes the lock. It copies the frame
  to a ring and wakes the module's worker. The worker replaces the
  original's softnet callback, so frames are handled at once rather
  than at the next centisecond tick.
- **Send path.** Each interface has a sender worker, so the lock is
  never held across a driver's Transmit, which may wait.
- **Waiting calls.** A blocking SWI (Accept, Connect, Recv, or Send
  into a full ring) releases the lock and sleeps. A signal, kill,
  cancellation or Escape ends the wait with EINTR.
- **Timers.** Protocol timers run from a centisecond ticker
  (`OS_CallEvery`). The module tells the watchdog it is alive from
  those timers (`OS_Debug 13`).

### Interfaces

- The DCI 4 drivers in the tree: EtherUSB (USB Ethernet), EtherGEM (the Pi 5's Gigabit
  Ethernet through RP1, `*EtherGEMInfo`), VirtioNet (QEMU, `*VirtioNetInfo`), WiFi (volume
  4) and WireGuard (chapter 7). Each shows its address, link and frame counts.
- Every DCI 4 driver unit becomes an interface named from its
  `dib_name` and `dib_unit`, for example:
  - `ej0`: USB Ethernet;
  - `wl0`: Wi-Fi;
  - `wg0` to `wg3`: WireGuard.
- The loopback interface is `lo0`, 127.0.0.1.
- **DCI 4 is changed:** there is no MbufManager. Packets cross as
  `dci_buf_t` chains and are always copied, and the receive handler is
  a C function. See [Programmer notes](09-Programmer-Notes.md#dci-4-drivers-changed).
- The module claims IP (&0800), ARP (&0806) and IPv6 frames through
  each driver's Filter SWI.
- `*IfConfig` and the `SIOC*` ioctls set addresses. Setting them needs
  an administrator.
- **Never take the board's only wired interface down remotely.**

### Sockets are POSIX descriptors (New)

The module registers as an `OS_Descriptor` source, number `&41200`
(`OS_Descriptor 20`). A program can attach a socket handle as a
descriptor (`OS_Descriptor 25`). From then on poll, select, epoll,
dup, fork and close-on-exec all work on it, and the module tells
waiting queues when anything changes (`OS_Descriptor 21`), so nothing
polls. The socket handle numbers and the Socket SWIs themselves are
unchanged. CLib's `socket()` does all of this for POSIX programs. See
Volume 4, [POSIX files](../4-FilingSystems-Devices/03-POSIX-Files.md).

Addresses are accepted in both 4.3BSD form (16-bit family first) and
4.4BSD form (length byte, then family), as in the original. Accept,
Recvfrom, Getpeername and Getsockname return the old form; their `_1`
variants return the new form.

### IPv6 (New)

IPv6 is on by default (`ip6_enabled`, `c/ip6`). It is written from
the RFCs; 5.30 has no IPv6.

- **Core** (RFC 8200, `c/ip6`). Extension headers: hop-by-hop and
  destination options are skipped; a routing header with segments left
  is refused. **Fragments are dropped and counted: there is no
  reassembly.** The stack never fragments. TCP's MSS is the MTU less
  60, and a UDP datagram larger than the MTU gives EMSGSIZE.
- **Source address selection** follows RFC 6724 section 5.
- **Neighbour Discovery and SLAAC** (RFC 4861, 4862, `c/nd6`):
  - each interface gets a link-local address `fe80::<EUI-64>` after
    DAD;
  - up to three router solicitations are sent;
  - router advertisements supply the MTU, default route, on-link
    prefixes, a stable EUI-64 address and a **temporary address**
    (RFC 8981, on by default, valid for 2 days and preferred for 1);
  - DNS servers come from RDNSS (RFC 8106), or from stateless DHCPv6
    (RFC 8415 Information-request) when the O flag is set.
- `Inet$Resolvers6` lists the IPv6 DNS servers learned. A link-local
  server is written with `%<interface>`.
- Sockets: `AF_INET6` (28, and Linux's 10) with `sockaddr_in6`. A
  v4-mapped address on an AF_INET6 socket is treated as IPv4.

### Firewall (New)

Source: `c/firewall`. The firewall is **on** by default.

- **Inbound.** TCP and UDP, over IPv4 and IPv6, are let in only if:
  - they answer something this machine sent (a *flow*), or
  - they go to a port that a rule opens, from the place the rule
    allows (`local` networks or `any`).
- **Outbound.** Everything goes out.
- **Never filtered:** ICMP, ICMPv6, IGMP, MLD, and the loopback.
- **Flow lifetimes:**
  - TCP: 2 hours, or 1 minute after a FIN or RST;
  - UDP: 3 minutes.

  When the table is full the oldest flow goes.

Service names and their ports, all **allowed by default**:

| Service | Ports | Protocol |
|---|---|---|
| ShareFS | 32770-32771, 49171 | UDP |
| SSH | 22 | TCP |
| VNC | 5900-5901 | TCP |
| SMB | 445 and 5357 | TCP |
| SMB | 3702 | UDP |
| NFS | 2049, 111, 20048 | TCP and UDP |
| Remote (RemoteDebug) | 5400 | TCP |

Configure's Firewall page writes the machine's settings to
`<Boot$ChoicesRW>.Boot.PreDesk.Firewall`
(`Sources/SystemRes/DesktopBoot/Configure/c/firesetup`).

### Connection sharing (NAT) (New)

Source: `c/nat`. NAPT as RFC 3022, with endpoint-independent mapping
(RFC 4787). Traffic from one inside interface (the hotspot's `wl0`)
leaves through whichever interface the route uses:

- **Outbound.** TCP, UDP and ICMP echo get the outgoing interface's
  address and a port (or echo id) from 40000-59999.
- **Idle timeouts.** TCP 2 hours, UDP 60 s, ICMP 30 s.
- **DHCP isolation.** While sharing is on, DHCP requests (UDP to port
  67) arriving from any other interface are dropped.

`*InetNAT` turns it on and off. The Wi-Fi hotspot uses it.

### Socket_Sysctl tables (Changed)

The 32-bit module answered no sysctl name. Here `Socket_Sysctl`
(&4121A) gives the module's own tables, for `/proc/net` and `*InetStat`:

| | Register | Meaning |
|---|---|---|
| On entry | R0 | name: an array of ints, `{ 4 (CTL_NET), 2 (PF_INET), 0, INETCTL_x }` |
| | R1 | number of ints (4) |
| | R2 | buffer, or 0 |
| | R3 | pointer to its size (a `size_t`, 8 bytes) |
| | R4, R5 | 0 (no new value) |
| On exit | (R3) | set to the size the whole answer needs; as many whole records as fit are given |

| INETCTL | Value | Records |
|---|---|---|
| SOCKETS | 100 | `inetstat_socket_t` per socket |
| INTERFACES | 101 | `inetstat_if_t` |
| ROUTES | 102 | `inetstat_route_t` |
| ARP | 103 | `inetstat_arp_t` |
| COUNTERS | 104 | one `inetstat_counters_t` |
| LINKS | 105 | `inetstat_link_t` |
| ADDR6 | 106 | `inetstat_addr6_t` |
| NEIGH6 | 107 | `inetstat_neigh6_t` |
| ROUTE6 | 108 | `inetstat_route6_t` |
| FIREWALL | 109 | `inetstat_fw_t` (flags: on, log, IPv6 on, temporary addresses on; passed, dropped, flows), then `inetstat_fwrule_t` per rule |

Each answer is a snapshot taken under the stack lock. Addresses are in
host order. The record layouts are in `Sources/Lib/KernelLib/h/inetstat`.

### TCP

TCP is the original's (FreeBSD 2.2 / 4.4BSD), routine by routine:

- **Ported:** reassembly, slow start, congestion avoidance, fast
  retransmit and recovery, Jacobson RTT, delayed ACKs, Nagle, persist
  timer, keepalive (off by default), 2MSL.
- **Not ported:** header prediction, window scaling and timestamps,
  urgent data, path MTU discovery.

Each socket's rings are 16 KB. Source: `c/tcp`.

## Service calls

| Service | Number | Status | Notes |
|---|---|---|---|
| Service_DCIDriverStatus | &9D | **5.30** | Interfaces come and go |
| Service_InternetStatus | &B0 | **5.30** | Also issued with AddressChanged when IPv6 addresses change |
| Service_EnumerateNetworkDrivers | &9B | **5.30** | At start |

## SWI calls

All 35 Socket SWIs, `&41200` (Socket_Creat) to `&41222`
(Socket_Version), are **5.30**. See the RISC OS 5.30 PRM, "The
Internet module". Differences:

- **Registers are 64-bit.** Native callers pass pointers in full
  (X0-X7). A 26/32-bit caller's registers come through the translator.
- **Socket_Creat** also accepts `AF_INET6`.
- **Socket_Sysctl** answers as above.
- **Socket_Ioctl and Socket_Setsockopt.** Setting interface addresses
  and routes needs an administrator; otherwise EPERM.

## * Commands

| Command | Status |
|---|---|
| `*InetInfo [r] [i]` | **5.30** |
| `*InetGateway [on\|off]` | **5.30** |
| `*IfConfig -a \| <if> [inet] [<addr>] [netmask <m>] [broadcast <a>] [metric <n>] [up\|down]` | **Changed**: built in (5.30's was an `Inet:bin` program); setting needs an administrator |
| `*Route [-n] add\|delete [-net\|-host] <dest>\|default <gw>\|-interface <if> [-netmask <m>] \| show` | **Changed**: built in; also `-inet6` static routes |
| `*InetStat [-a] [-n] [-r] [-i] [-s]` | **Changed**: built in |
| `*Ping [-c <count>] <host>` | **Changed**: built in |
| `*Ping6 [-c <count>] <address>[%<if>]` | **New** |
| `*IPv6 [on\|off \| temp on\|off]` | **New**: state, neighbours, DNS servers; setting needs an administrator |
| `*Firewall [on\|off \| log on\|off \| reset \| allow <service>\|<port>[-<port>][/tcp\|/udp] [local\|any] \| deny ...]` | **New**; setting needs an administrator |
| `*InetNAT [<inside-interface> \| Off]` | **New**; needs an administrator |
| `*InetFetch [-crc] http://<host>[:<port>]/<path> \| -listen <port> [<bytes>]` | **New**: test tool |
| `*WakeOnLAN <MAC> [-Broadcast <address>] [-Port <n>]` | **New**: magic packet to UDP port 9 |

Source: `Sources/Networking/Internet/cmhg/InetHdr`.

## Related

[DHCP](02-DHCP.md), [Resolver](03-Resolver-mDNS.md),
[Programmer notes](09-Programmer-Notes.md). Volume 4 covers
[Wi-Fi](../4-FilingSystems-Devices/30-WiFi.md) and
[USB](../4-FilingSystems-Devices/12-USB.md), which provide the
interfaces.
