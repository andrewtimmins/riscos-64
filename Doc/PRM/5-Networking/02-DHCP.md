# DHCP

**Changed from RISC OS 5.30.** This is a C port of the 32-bit DHCP
client (state machine, packets, SWIs, `*DHCPInfo`), with link
handling, multi-interface route election, a 169.254 fallback that
keeps asking, a release flag, `DHCP_Status` and a small server.

| | |
|---|---|
| Module | DHCP (SMP-safe) |
| Chunk | &52E80 (**5.30**), plus `DHCP_Status` &52E86 (**New**) |
| Source | `Sources/Networking/DHCP/c/module`, `c/choose`, `c/server`, `h/dhcpstatus` |

## Overview

- **States** are RFC 2131's and the original's: INIT, SELECTING,
  REQUESTING, BOUND, RENEWING (at T1), REBINDING (at T2).
  Retransmissions are sent after 4, 8, 16, 32 and 64 s.
- **Binding** sets the following:
  - the interface address and netmask;
  - the default route to the first router (set by DHCP itself, and
    `Inet$Gateway` is not set; see below);
  - `Inet$Resolvers` and `Inet$LocalDomain`;
  - `Inet$HostName`, which is also sent in every message.
- **Control.** An interface comes under DHCP only through
  `*DHCPExecute` or `DHCP_Execute`, which `Choices:Internet.Startup`
  runs for each interface set to DHCP.
- **Broadcasts.** These go through the Internet module's
  `SIOCGWHOIAMD`, so each one leaves from its own interface. The
  broadcast flag is set until the interface is bound.
- **Unpredictable xid.** The transaction id comes from the 24 MHz
  counter, the time of day and the MAC address. Identical boot timing
  had produced repeated xids, which routers ignored.

### Link handling (Changed)

The driver's link status is read once a second (DCI 4 Stats). An
unbound interface whose link has just come up restarts at INIT
immediately, as dhcpcd does. A bound interface keeps its lease across
a link drop. `*DHCPExecute -b` returns at once if the interface has no
link, so the boot does not wait for Wi-Fi.

### Route and resolver election (New)

With several DHCP interfaces (for example `ej0` and `wl0`), DHCP
chooses which one carries the default route and whose name servers
come first (`c/choose`). The order is:

1. wired before wireless;
2. then the primary interface;

among interfaces that have both a lease and a link. The choice is
made again whenever a lease binds or expires, a link changes, or a
driver comes or goes. Route metrics are 100 for wired and 600 for
wireless.

### The 169.254 fallback (Changed)

With `-p`, if the first discovery period (20 s) brings no offer **and
the link is up**, the interface is given **169.254.\<last two bytes of
the MAC\>/16**. Unlike 5.30:

- The ARP check is not made.
- The interface **stays under DHCP's control and keeps asking**, at
  most 16 s apart. A server that answers later replaces the address.
- An interface with no link (Wi-Fi not yet joined) waits for the link
  rather than falling back.

`DHCP_STATUS_PRIVATE` reports the fallback.

Source: `c/module`, `private_address` and the comment above it
(around line 1104).

### Server (New)

`*DHCPServe <if> <first> <last> [<name server>]` serves up to 100
addresses for one hour, with the interface as router and, by default,
the first of `Inet$Resolvers` as name server. `*DHCPServe Off` stops
it and forgets the leases. It handles DHCPOFFER, ACK, NAK, RELEASE
and DECLINE (an address declined is held back for 10 minutes). The
Wi-Fi hotspot uses it. Source: `c/server`.

## SWI calls

The six **5.30** SWIs:

| SWI | Number | Notes |
|---|---|---|
| DHCP_Version | &52E80 | |
| DHCP_Execute | &52E81 | **Changed**: R0 bit 8 (new) releases the lease: DHCPRELEASE is sent, the address cleared, the default route through the interface removed, and the interface left alone until the next Execute |
| DHCP_GetState | &52E82 | |
| DHCP_GetOption | &52E83 | |
| DHCP_SetOption | &52E84 | |
| DHCP_Inform | &52E85 | |

### DHCP_Status (&52E86) (New)

| | Register | Meaning |
|---|---|---|
| On entry | X0 | 0 (flags) |
| | X1 | interface name ("ej0"), or 0 to enumerate |
| | X2 | when X1 is 0: index to start from |
| | X3 | buffer for a `dhcp_status_t` (word-aligned) |
| | X4 | its size |
| On exit | X2 | when X1 was 0: next index, or -1 when there are no more (buffer not written) |
| | X4 | the structure's size |

`dhcp_status_t` fields, in order:

| Field | Meaning |
|---|---|
| name[16] | interface name |
| state | as DHCP_GetState: 0 INIT ... 8 ABANDON |
| flags | ROUTE 1, WIRELESS 2, LINK_UP 4, LINK_KNOWN 8, LEASE &10, PRIVATE &20, PRIMARY &40 |
| metric | route metric |
| order | the order the interface came under control (0 is the primary) |
| address, netmask, router, server | host order; 0 for none |
| dns[3], ndns | name servers |
| lease, t1, t2 | seconds; `&FFFFFFFF` means infinite |
| age | seconds since bound or last renewed |
| domain[64] | the lease's domain name |

Error: "No such interface under DHCP control".

## * Commands

| Command | Status |
|---|---|
| `*DHCPInfo [<interface>]` | **Changed**: also shows link, metric and the election |
| `*DHCPExecute [-e] [-b] [-p] [-w] <interface>` | **5.30** switches; `-b` does not wait without a link |
| `*DHCPServe <if> <first> <last> [<dns>] \| Off` | **New** |

## Service calls

Handled: &9D (Service_DCIDriverStatus) and &B0
(Service_InternetStatus).

## Related

[The Internet module](01-Internet.md), [Resolver](03-Resolver-mDNS.md).
