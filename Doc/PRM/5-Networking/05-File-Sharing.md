# File sharing: ShareFS, NFS and SMB servers and clients

**New in RiscOS-64**, except that ShareFS and NFS keep their 5.30
module titles and SWI chunks.

Each protocol is **one module with a server half and a client half**:

| Module | Protocol | Chunk | FS number | Written from | Source |
|---|---|---|---|---|---|
| ShareFS | Acorn ShareFS (Freeway and Access+) | &47AC0 (5.30's) | 99 (Acorn's) | libsfs, Apache 2.0 for RiscOS-64 | `Sources/Networking/ShareFS/` |
| NFS | NFS 3 and MOUNT 3, ONC RPC, XDR, portmap/rpcbind, mDNS | &410C0 (5.30's) | 33 (Acorn's) | RFC 1813, 5531, 4506, 1833, 6762, 6763 only | `Sources/Networking/NFS/` |
| SMB | SMB 2/3, NTLMv2, SPNEGO, srvsvc RPC, WS-Discovery, mDNS | &82140 | 156 | Microsoft's published specifications only; no Samba or other GPL code | `Sources/Networking/SMB/` |

All three are SMP-safe. Each does its network work in workers, logs
every connection, log-on, refusal, start and stop on serial ("sharefs:",
"nfs:", "smb:"), and keeps the last 64 log lines for `*<Proto> Log`.

## Shares and who may share

**One list for all three servers.** The machine's shares list is
`<Boot$ChoicesRW>.FileShare.Shares`, with keys in `.Keys` (root's
alone). The ShareFS module owns the list and writes it as root through
a worker ("ShareFS jobs"). `*FileShare` edits it. After every change,
ShareFS issues **Service_FileSharesChanged** (&81C48, **New**), and the
NFS and SMB modules read the list again and start or stop.

**Who may share what:**

- An administrator may share anything.
- Anyone else may share only their own Home, or a folder inside it,
  and may change or remove only their own shares.

**Servers are off until an administrator turns them on**, with
`*FileShare Server ShareFS|NFS|SMB On` or the Configure File sharing
page. `!Boot` runs `*ShareFS Boot`, `*NFS Boot` and `*SMB Boot`, which
start whichever servers the list marks as on.

**Locks.** Clients' byte-range locks go through `OS_VFS 59`, so they
conflict with local programs' `fcntl` locks (Volume 4,
[The VFS core](../4-FilingSystems-Devices/01-VFS.md)).

## ShareFS

- **Sockets.** UDP 32770 (Freeway), 32771 (Access+) and 49171 (files).
  The sockets belong to the module, opened while either half is on.
- **Worker.** One worker ("ShareFS") waits on the sockets with
  `Socket_Select` (without the RISC OS lock), dispatches datagrams, and
  announces shares by Freeway every 30 s.
- **Acorn's interface is kept:**
  - `*Share`, `*UnShare`, `*Shares`;
  - `ShareFS_CreateShare` (&47AC0), `ShareFS_StopShare` (&47AC1) and
    `ShareFS_EnumerateShares` (&47AC2), with the registers Acorn's
    Access+ application uses.

  Shares made this way last until `*UnShare` or until the module goes.
- **Filer integration.** Through the new services
  `Service_FilerMenuItems`, `Service_FilerMenuChosen` and
  `Service_FilerBadges` (&81C45-&81C47).

### ShareFS_CreateShare (&47AC0) (5.30 registers)

| | Register | Meaning |
|---|---|---|
| On entry | X0 | flags: protected &01, read-only &02, no icon &04, subdirectory &08, CD-ROM &10 (`h/sfs`) |
| | X1 | share name |
| | X2 | path |
| | X3 | key, if protected |

### ShareFS_StopShare (&47AC1)

X1 is the share name.

### ShareFS_EnumerateShares (&47AC2)

| | Register | Meaning |
|---|---|---|
| On entry | X4 | index (0 first) |
| On exit | X1 | name |
| | X2 | path |
| | X3 | flags |
| | X4 | next index, or -1 at the end |

### ShareFS_SelfTest (&47AC3) (New)

Returns X0 = result.

### ShareFS_Client (&47AC4) (New)

The client half, for the Network application. Its reason numbers are
shared by every `*_Client` SWI.

| R0 | Reason | Entry | Exit |
|---|---|---|---|
| 0 | On | | sockets open, listening for Freeway |
| 1 | Disc heard | R1 index, R2 64-byte name buffer, R3 64-byte description buffer | R1 next (-1 at end), R4 machine (`a<<24 \| ...`), R5 bit 0 Access+ |
| 2 | Mount | R1 machine, R2 disc name, R3 32-byte buffer | mounted as `ShareFS::<name>` |
| 3 | Dismount | R1 mounted name | |
| 4 | Disc mounted | R1 index, R2 32-byte buffer, R3 64-byte buffer | R1 next, R4 machine, R5 bit 0 gone |
| 5 | Access+ log-on | R1 machine (-1 for all), R2 key | R0 discs opened |
| 6 | Check | R1 mounted name | R5 bit 0 gone |
| 7 | Machine name | R1 machine, R2 64-byte buffer | R0 1 if known |
| 8 | Ask | | Freeway REQUEST broadcast now |

## NFS

- **Server.** Serves the list's shares that have an NFS line, on
  ports 2049 (NFS), 111 (portmap) and 20048 (MOUNT). The `*FileShare`
  NFS options choose read-only or read-write, the allowed hosts
  (`local`, `*` or a CIDR list) and how users are mapped (`account` or
  `owner`).
- **Client.** `NFS::` discs on the VFS.
- **5.30 SWI names.** The first six SWI names are kept (`NFS_Mount` to
  `NFS_FreeSpace`, &410C0-&410C5), but **they are refused** with "This
  NFS module is not 5.30's: use NFS_Client". `NFS_SelfTest` (&410C6)
  and `NFS_Client` (&410C7) are new.

### NFS_Client (&410C7) (New)

| R0 | Reason | Entry | Exit |
|---|---|---|---|
| 0 | On | | mDNS discovery on, asks now |
| 1 | Export heard | R1 index, R2 128-byte path buffer, R3 64-byte instance buffer | R1 next, R4 machine, R5 0 |
| 2 | Mount | R1 machine, R2 path, R3 32-byte buffer, R4 bit 0 read-only | `NFS::<name>` |
| 3 | Dismount | R1 mounted name | |
| 4 | Disc mounted | R1 index, R2 32-byte buffer, R3 128-byte buffer | R1 next, R4 machine, R5 bit 0 gone |
| 6 | Check | R1 mounted name | R5 bit 0 gone |
| 7 | Machine name | R1 machine, R2 64-byte buffer | R0 1 if known |
| 8 | Exports | R1 machine, R2 buffer, R3 size | R0 count; zero-terminated paths |
| 9 | Look up | R1 name or address | R0 machine or 0 |

## SMB

- **Server.** Serves the list's shares that have an SMB line, on
  port 445.
  - Accounts log on with NTLMv2, checked by the Users module
    (`Users_CheckNTLM`). The account must have "Allow SMB" ticked.
    Root may never log on.
  - The `*FileShare` SMB options cover guest access and whether a share
    is hidden or browsable.
- **Discovery.** WS-Discovery (UDP 3702, HTTP 5357), so Windows
  Explorer's Network shows the machine, and mDNS `_smb._tcp` for Macs.
- **Client.** `SMB::` discs. Each person's saved log-on is kept in
  `<Choices$Write>.Network.Secrets`. Signing and encryption are
  reported by reason 4.
- **Creation time.** SMB shares record and return creation time
  (btime) (`c/clientfs`, `c/files`).

### SMB_Client (&82140) (New)

| R0 | Reason | Entry | Exit |
|---|---|---|---|
| 0 | On | | discovery on (mDNS and WS-Discovery), asks now |
| 1 | Server heard | R1 index, R2 64-byte name buffer, R3 64-byte "mDNS"/"WSD" buffer | R1 next, R4 machine |
| 2 | Mount | R1 machine, R2 server name or 0, R3 share, R4 32-byte buffer, R5 bit 0 read-only, R6 user (0: saved secret), R7 password | `SMB::<name>` |
| 3 | Dismount | R1 mounted name | |
| 4 | Disc mounted | R1 index, R2 32-byte buffer, R3 128-byte "//server/share" buffer | R1 next, R4 machine, R5 bit 0 gone, bit 1 signed, bit 2 encrypted |
| 6 | Check | R1 mounted name | R5 bit 0 gone |
| 7 | Machine name | R1 machine, R2 64-byte buffer | R0 1 if known |
| 8 | Shares (NetShareEnum) | R1 machine, R2 buffer, R3 size, R4 server name or 0, R5 user or 0, R6 password | R0 count; zero-terminated names |
| 9 | Look up | R1 name or address | R0 machine or 0 |

`SMB_SelfTest` (&82141) is also new.

## * Commands (New unless marked)

```
*Share <pathname> [<discname>] [-protected] [-readonly] [-cdrom] [-subdir] [-noicon] [-auth <key>]     (Acorn's)
*UnShare <discname>                                                                                 (Acorn's)
*Shares                                                                                             (Acorn's)
*ShareFS [Start | Stop | Status | Boot | Discs | Log | SelfTest | Client On|Off | Mount <machine> <disc> | Dismount <disc> | Mounts]
*ShareFSLogon <machine | *> <key>
*FileShare [List | Add <name> <folder> [-ReadOnly] [-Hidden] [-Who <who>] [-Key <password>] [-NoShareFS] | Remove <name>
            | NFS <name> On|Off [-ReadOnly|-ReadWrite] [-Hosts local|*|<a.b.c.d[/n],...>] [-Map account|owner]
            | SMB <name> On|Off [-ReadOnly|-ReadWrite] [-Guest|-NoGuest] [-Hidden|-Browse]
            | Server ShareFS|NFS|SMB On|Off | Discovery On|Off]
*NFS [Status | Start | Stop | Boot | Exports [<server>] | Mount <server>:<path> [-ReadOnly] | Dismount <disc> | Mounts | Discover | Found | Log | SelfTest]
*SMB [Status | Start | Stop | Boot | Shares [<server>] | Sessions | Mount //<server>/<share> [-User <name>] [-ReadOnly] | Dismount <disc> | Mounts | Discover | Found | Log | SelfTest]
```

## Service calls

| Service | Number | Status |
|---|---|---|
| Service_FilerMenuItems, Service_FilerMenuChosen, Service_FilerBadges | &81C45-&81C47 | **New** (ShareFS uses them for Share items and badges in the Filer) |
| Service_FileSharesChanged | &81C48 | **New** (issued by ShareFS; NFS and SMB read the list again) |

## Related

Volume 4, [Remote filing systems](../4-FilingSystems-Devices/08-Remote-Filing-Systems.md);
[Firewall](01-Internet.md#firewall-new) (the ports are allowed by
default); [mDNS](03-Resolver-mDNS.md).
