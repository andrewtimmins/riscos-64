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
- **No .local names.** The Resolver does not resolve `.local` names
  over mDNS. No mDNS lookup was found in it.

`*ResolverConfig` (**5.30**).

## mDNS and DNS-SD (New)

There is no central mDNS module yet. Three modules each carry their
own responder and browser, written from RFC 6762, RFC 6763 and RFC
1035, kept to one file each so they can later move into a shared
"NetDiscovery" module:

| Module | Advertises | Browses | Source |
|---|---|---|---|
| NFS | `_nfs._tcp` instances "\<share\> on \<machine\>", SRV to \<machine\>.local:2049, TXT `path=/<share>`, A records | `_nfs._tcp`, when asked and every minute while something is listening | `Sources/Networking/NFS/c/mdns` |
| SMB | `_smb._tcp` (for Macs), plus WS-Discovery for Windows Explorer (`c/wsd`) | `_smb._tcp` | `Sources/Networking/SMB/c/mdns` |
| NetPrinters | shared printers as `_ipp._tcp`, with `_universal._sub` (AirPrint) and `_print._sub` | `_ipp._tcp`, `_ipps._tcp`, `_pdl-datastream._tcp`, `_printer._tcp`, using legacy unicast queries from an ephemeral port | `Sources/Networking/NetPrinters/c/mdns` |

- Responders announce twice when their content changes (RFC 6762 8.3).
- They answer on port 5353, replying by unicast when the question asks
  for it or comes from another port.
- Names are `Inet$HostName`. No conflict probing is done.

## Related

[DHCP](02-DHCP.md) (which sets `Inet$Resolvers`),
[File sharing](05-File-Sharing.md).
