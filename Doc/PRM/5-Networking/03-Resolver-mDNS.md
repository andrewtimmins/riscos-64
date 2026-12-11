# The Resolver, and mDNS / DNS-SD

## Resolver (Changed)

In 5.30 the Resolver is a binary in the tree (`Networking.ResolverBlob`),
so there was no source to port. This module is written to its
interface, keeping its Messages, errors and `*ResolverConfig`.

| | |
|---|---|
| Chunk | &46000 (**5.30**) |
| Source | `Sources/Networking/Resolver/c/module` |

### SWI calls

| SWI | No. | Entry | Exit |
|---|---|---|---|
| Resolver_GetHostByName | &46000 | R0 0 (or 28 for AAAA records: **New**), R1 name | R0 0 or error number, R1 `struct hostent`, R2 the server that answered (**New**). **Waits.** |
| Resolver_GetHost | &46001 | R0 name, R1 0 (or 28 for AAAA) | R0 0, EINPROGRESS (36) while the lookup runs, or an error number; R1 hostent when R0 is 0; R2 server (**New**) |
| Resolver_GetCache | &46002 | R0 name, R1 0 or 28 | As GetHost, from the cache only (R2 0) |
| Resolver_CacheControl | &46003 | R0 0 to empty the cache | |

Differences from 5.30:

- **hostent layout.** The `struct hostent` uses LP64 layout: `h_name`,
  `h_aliases`, `h_addrtype`, `h_length`, `h_addr_list`. It stays valid
  until the entry leaves the cache.
- **IPv6 (New).** AAAA lookups set `h_addrtype` to 28 and `h_length`
  to 16, and are cached separately. `localhost` resolves to `::1`.
  Servers are still queried over IPv4 (`Inet$Resolvers`). The hosts
  file is IPv4 only.
- **Lookup order** is as 0.76:
  1. `InetDBase:Hosts`, re-read when its date stamp changes;
  2. a name without a dot is tried with `Inet$LocalDomain` appended,
     then each of `Inet$SearchDomains`, then as it is.
- **Timing.** Delay and retries come from `Inet$ResolverDelay` (2-60 s,
  default 5) and `Inet$ResolverRetries` (1-10, default 2). A lookup
  ends within retries × servers × delay.
- **.local names (New).** A name ending `.local` that the hosts file
  does not have is asked of the DNSSD module (`DNSSD_Query`, A or
  AAAA) and never of the name servers (RFC 6762 section 22).
  GetHostByName waits up to 3 seconds; GetHost returns EINPROGRESS
  until it is known; GetCache asks DNSSD's cache only. The answer is
  cached for its TTL, and R2 is 224.0.0.251. Without DNSSD (not
  loaded, or turned off) such a name is looked up as any other.

`*ResolverConfig` (**5.30**).

## mDNS and DNS-SD (New)

The DNSSD module is the machine's one Multicast DNS responder and
querier (RFC 6762) and its DNS-SD service (RFC 6763). The design is
`Doc/Plans/DNSSD`; clients include `KernelLib h/dnssd`.

| | |
|---|---|
| Chunk | &832C0 (ours) |
| Source | `Sources/Networking/DNSSD` (`c/wire`, `c/core`, `c/net`, `c/module`, `c/selftest`) |
| Variable | `Inet$MDNS` `Off` keeps it silent (the Network page's "Local network (mDNS)" tick) |
| Command | `*DNSSD [Status\|On\|Off\|Services\|Browse <type>\|Resolve <instance> <type>\|Query <name> [<type>]\|Cache\|Log\|SelfTest]` |

It probes for `<Inet$HostName>.local` and renames itself (`pi-2`) on a
conflict (RFC 6762 8 and 9), announces, answers with known-answer,
duplicate-question and duplicate-answer suppression, answers legacy
unicast and QU questions, keeps a cache with cache-flush and goodbye
handling, and queries continuously for browses with the 80/85/90/95%
refreshes. IPv4 and IPv6 (224.0.0.251 and ff02::fb), on every
interface.

| SWI | No. | Entry | Exit |
|---|---|---|---|
| DNSSD_Register | &832C0 | R0 flags (bit 0 no rename, bit 1 R6 is the owner), R1 instance or 0 for the machine's name, R2 type (`_ipp._tcp[,_sub...]`), R3 port, R4 TXT, R5 its length, R6 owner | R0 handle |
| DNSSD_Deregister | &832C1 | R0 handle | Goodbye sent |
| DNSSD_Update | &832C2 | R0 handle, R1 TXT, R2 length | |
| DNSSD_Browse | &832C3 | R0 flags (bit 0 list this machine's own too, bit 1 a module's browse, not ended with the calling task), R1 type | R0 handle, R1 pollword (in module memory) |
| DNSSD_BrowseRead | &832C4 | R0 handle, R1 index (0 first), R2 `dnssd_found_t`, R3 its size | R1 next index or -1, R4 generation |
| DNSSD_BrowseEnd | &832C5 | R0 handle | |
| DNSSD_Resolve | &832C6 | R0 flags (bit 0 wait), R1 instance, R2 type, R3 timeout (cs, 0 for 3 s), R4 `dnssd_found_t`, R5 size | R0 0, EINPROGRESS or ETIMEDOUT |
| DNSSD_Query | &832C7 | R0 flags (bit 0 wait, bit 1 cache only), R1 name, R2 type, R3 buffer, R4 timeout (cs, 0 for 3 s), R5 size | R0 status, R1 records (type, TTL, length, rdata each) |
| DNSSD_Status | &832C8 | | R0 flags (on, named, probing, no socket), R1 name, R2 epoch, R3 services, R4 records cached |
| DNSSD_Enumerate | &832C9 | R0 index, R1 `dnssd_service_t`, R2 size | R0 next or -1 |
| DNSSD_Control | &832CA | R0 0 on, 1 off (administrators), 2 read the name again, 3 empty the cache, 4 ask now | |
| DNSSD_DeregisterOwner | &832CB | R0 owner | R0 count withdrawn |
| DNSSD_SelfTest | &832CC | | R0 checks failed |

A task's registrations and browses end with it (Service_ProcessEnded).
A module registers with its private word as owner and calls
`dnssd_keep` or `dnssd_sync` (h/dnssd) from its worker, so it registers
again when DNSSD restarts (the epoch changes).

Who uses it, falling back to their own responders when DNSSD is not
loaded:

| Module | Registers | Browses |
|---|---|---|
| NFS | `_nfs._tcp` "\<share\> on \<machine\>", TXT `path=/<share>` | `_nfs._tcp` |
| SMB | `_smb._tcp` under the machine's name | `_smb._tcp` |
| NetPrinters | shared printers as `_ipp._tcp` with `_universal` and `_print` subtypes and the AirPrint TXT | `_ipp._tcp`, `_ipps._tcp`, `_pdl-datastream._tcp`, `_printer._tcp` |
| SSHServer | `_ssh._tcp`, `_sftp-ssh._tcp` while listening | |
| VNCServer | `_rfb._tcp` while listening (VNCDisplay: "\<machine\> display") | |
| Resolver | | `.local` names |

Cast (`_display._tcp`) and ADB still send their own legacy unicast
queries, which need no port 5353.

## Related

[DHCP](02-DHCP.md) (which sets `Inet$Resolvers`),
[File sharing](05-File-Sharing.md).
