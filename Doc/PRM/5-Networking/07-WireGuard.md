# WireGuard

**New in RiscOS-64.**

| | |
|---|---|
| Module | WireGuard (SMP-safe), interfaces `wg0` to `wg3` |
| Chunk | &826C0 (errors &826C0-&826C5) |
| Source | `Sources/Networking/WireGuard/` (`c/module`, `c/noise`, `c/crypto`, `c/curve25519`, `c/blake2s`, `c/conf`, `c/dci`) |

## Overview

- **Division of work.** A command or SWI only reads the `.conf` file
  and fills in a free connection, or asks one to go down. Everything
  else is done by the module's worker ("WireGuard"). The worker runs
  with no task, and therefore as root: it owns the UDP socket, Resolver
  lookups, the interface address and routes (`Socket_Ioctl`),
  `Inet$Resolvers`, and the Noise protocol (`c/noise`).
- **Who may connect.** Anyone may connect a VPN, as anyone may join
  Wi-Fi. The `.conf` file belongs to the person who made it.
- **Bring-up:**
  1. Bind the socket to `ListenPort`, or to any port.
  2. Attach the DCI unit (`Service_DCIDriverStatus`).
  3. Set the first `Address`.
  4. Add a route for each `AllowedIPs` entry. `0.0.0.0/0` becomes
     `0.0.0.0/1` plus `128.0.0.0/1`, with a host route to the endpoint
     through the old default gateway, so the default route and the
     local networks are left alone.
  5. Set DNS in `Inet$Resolvers`, with `Inet$ResolversFixed` set so
     DHCP leaves it alone.
- **Bring-down** puts every one of those back.
- **Waking the worker.** Transmit (DCI), the Internet event for its
  socket (`EventV`, `Event_Internet` SocketAsync), and a 5 cs ticker
  for the timers.

## SWI calls

| SWI | No. | Entry | Exit |
|---|---|---|---|
| DCI 4: DCIVersion ... MulticastRequest | &826C0-&826C7 | as DCI 4 (**5.30** interface) | |
| WireGuard_Status | &826C8 | R0 unit (0-3), R1 block, R2 its size | R0 state (0 free, 1 starting, 2 looking up, 3 up, 4 stopping); block filled as `wg_status_t` (`c/module`, from line 933) |
| WireGuard_Connect | &826C9 | R0 connection name or `.conf` file | R0 unit |
| WireGuard_Disconnect | &826CA | R0 name, or 0 for all | |

## * Commands (all New)

| Command | Meaning |
|---|---|
| `*WGUp <connection>\|<file>` | Connect a kept connection (`Choices:Network.VPN`) or a `.conf` file |
| `*WGDown [<connection>]` | Disconnect one, or all |
| `*WGShow [<connection>]` | Each peer's endpoint, allowed IPs, last handshake and bytes, as `wg show` gives them |
| `*WGImport <file>` | Keep a provider's `.conf` file in `Choices:Network.VPN`, readable by its owner only |
| `*WGGenKey` | Make and show a new key pair |

## Related

[The Internet module](01-Internet.md), [DHCP](02-DHCP.md) (whose
election respects `Inet$ResolversFixed`).
