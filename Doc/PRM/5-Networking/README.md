# Volume 5: Networking

This volume covers the Internet stack and the network services: IPv4
and IPv6, the firewall and connection sharing, DHCP, name lookup, TLS,
file sharing (ShareFS, NFS, SMB), remote access (VNC, SSH), the
WireGuard VPN, printers on the network, and how to write network
software and drivers. Wi-Fi and USB Ethernet drivers are in Volume 4.
Running Linux network software is in Volume 6.

Everything here was read from the source of branch `prm-system`
(based on comb34, 05/12/2026). Paths are relative to the root of the
tree. Where a plan or ReadMe disagrees with the code, the code wins and
the difference is noted. RiscOS-64 is not associated with RISC OS Open
Ltd.

Entries are marked **5.30** (unchanged: see the RISC OS 5.30 PRM),
**Changed** or **New**.

## Chapters

| # | Chapter | What it covers |
|---|---------|----------------|
| 1 | [The Internet module](01-Internet.md) | Locking and workers, interfaces, sockets as descriptors, IPv6 (SLAAC, temporary addresses, RDNSS, DHCPv6), the firewall, NAT, Socket_Sysctl tables, commands |
| 2 | [DHCP](02-DHCP.md) | Link handling, route and resolver election, the 169.254 fallback, DHCP_Status, the DHCP server |
| 3 | [The Resolver, and mDNS / DNS-SD](03-Resolver-mDNS.md) | Resolver SWIs with AAAA lookups; the per-module mDNS responders and browsers |
| 4 | [AcornSSL](04-AcornSSL.md) | TLS 1.2/1.3 on mbedTLS, what is kept and changed, server SWIs, options, machine certificate |
| 5 | [File sharing](05-File-Sharing.md) | ShareFS, NFS and SMB servers and clients, the shares list, who may share, Client SWIs |
| 6 | [Remote access](06-Remote-Access.md) | VNCServer (RFB 3.8) and VNCDisplay, SSHServer (dropbear sessions) |
| 7 | [WireGuard](07-WireGuard.md) | The VPN module, its routes and DNS, SWIs and commands |
| 8 | [Other network services](08-Other-Services.md) | MimeMap, NetTime, NetPrinters |
| 9 | [Programmer notes](09-Programmer-Notes.md) | Choosing an interface, rules for network modules, DCI 4 without MbufManager, descriptors from module handles |
| 10 | [Phones, casting and remote desktop](10-Phones-Casting-RDP.md) | PhoneLink (&83100), ADB (&83140), Cast (&83080), RDPServer (&83300), `*MachineName` |

## What has full register-level entries

| Area | Entries |
|---|---|
| Socket_Sysctl | the name space and all 10 tables |
| DHCP | DHCP_Execute bit 8, DHCP_Status |
| Resolver | 4 SWIs |
| AcornSSL | 7 new SWIs, 3 options |
| ShareFS | 5 SWIs |
| NFS_Client, SMB_Client | all reasons |
| WireGuard | 3 non-DCI SWIs |
| NetPrinters | 3 |

The 35 Socket SWIs, the remaining DHCP SWIs, MimeMap and NetTime are
5.30's and are listed with the differences only.
