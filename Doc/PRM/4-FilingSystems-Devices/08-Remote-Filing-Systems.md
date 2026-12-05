# Remote filing systems: CloudFS, SFTPFS, WebDAV (and the file-sharing clients)

**New in RiscOS-64.** All are VFS format drivers whose "disc" is a tree
on the far side of a network protocol. The Filer, RISC OS programs and
POSIX programs all reach them in the same way.

| Module | Discs | FS number | SWI | Source |
|---|---|---|---|---|
| CloudFS | `Cloud::<name>`: OneDrive, Google Drive, Dropbox, pCloud, Box, MEGA | 158 | CloudFS_Client &821C0 | `Sources/Networking/CloudFS/` |
| SFTPFS | `SFTP::<name>`: SSH servers | 157 | SFTP_Client &82180 | `Sources/Networking/SFTPFS/` |
| WebDAV | `WebDAV::<name>`: http(s)/dav(s) | 155 | WebDAV_Client &820C0 | `Sources/Networking/WebDAV/` |
| ShareFS client | `ShareFS::<name>` (Acorn ShareFS) | (5.30) | ShareFS_Client &47AC4 | Volume 5 |
| NFS client | `NFS::<name>` | 33 | NFS_Client &410C7 | Volume 5 |
| SMB client | `SMB::<name>` (SMB 2/3) | 156 | SMB_Client &82140 | Volume 5 |

Filing system numbers and error numbering come from `Doc/Plans/Allocations`.
Disc errors follow the VFS form `&10000 + number × &100 + code`.

## The common Client SWI

Every `*_Client` SWI takes **ShareFS_Client's reason numbers**, so the
Network application treats every protocol alike. The table below is
for **WebDAV_Client** (&820C0) (`Sources/Networking/WebDAV/c/module`).
Registers are X0-X7. Each SWI is SMP-safe and callable by programs.
It runs on the caller's thread and waits for the network.

| R0 | Reason | Entry | Exit |
|---|---|---|---|
| 0 | On | | nothing to start (no discovery) |
| 1 | Disc heard | | R1 -1 (no discovery) |
| 2 | Mount | R1 address (`http://`, `https://`, `dav://`, `davs://`, optional `user@`), R2 disc name or 0, R3 32-byte buffer, R4 user name or 0, R5 password or 0 | buffer holds the mounted name |
| 3 | Dismount | R1 mounted name | waits up to 30 s for write-back |
| 4 | Disc mounted | R1 index, R2 32-byte name buffer, R3 600-byte address buffer | R1 next (-1 at end), R4 0, R5 flags (bit 0 gone, bit 1 https), R6 files waiting to be written back |
| 5 | Log on | R1 mounted name, R2 user, R3 password | |
| 6 | Check | R1 mounted name | R5 flags (bit 0 gone), after asking the server once |

**SFTP_Client** (&82180) has the same reasons 0-6, with these
differences (`Sources/Networking/SFTPFS/c/module`):

- **Reason 2 (Mount).**
  - R1 is `sftp://user@host[:port][/path]`.
  - R6 is the person's private key (the text of an OpenSSH Ed25519
    key file) or 0.
  - R7 is the text of the person's `known_hosts` file, or 0.
  - An unknown host key gives &19DB0 and a changed one gives &19DB1.
    Nothing is sent to such a server.
- **Reason 4.** R5 bit 1 means connected.
- **Reason 7.** For a refused connection: R1 is the address, R2/R3 a
  buffer for the line to add to `known_hosts`, and R4/R5 a buffer for
  the key's type and fingerprint ("ED25519 SHA256:...").
- **Reason 8.** Makes a new Ed25519 key: R1 is a comment, R2/R3 the
  private key buffer (at least 512 bytes), R4/R5 the public line
  buffer (at least 128 bytes), and R6 a 64-byte fingerprint buffer or
  0. The caller writes `~/.ssh/id_ed25519` (owner-only) and `.pub`.
- **Reason 9.** Gives a private key's public line: R1 is the key
  text, R2/R3 the line buffer, and R4 a fingerprint buffer or 0.

**CloudFS_Client** (&821C0) adds the sign-in reasons
(`Sources/Networking/CloudFS/c/module`):

| R0 | Reason | Entry | Exit |
|---|---|---|---|
| 2 | Mount | R1 address (`cloud:onedrive`, `cloud:googledrive/Work`, ...), R2 name or 0, R3 32-byte buffer, R4 account name to show, R5 the account's secret (from reason 8) | |
| 7 | Start sign-in | R1 service (OneDrive, GoogleDrive, Dropbox, pCloud, Box), R2 1600-byte buffer for the URL, R3 32-byte buffer for the user code | R1 handle, R4 0 = device-code flow, 1 = browser flow |
| 8 | Poll | R1 handle, R2 buffer (at least 4400 bytes), R3 size | R4 0 still waiting, 1 signed in (secret filled in: save it owner-only, never show it) |
| 9 | Cancel | R1 handle | |
| 10 | Renewed secret | R1 mounted name, R2 buffer, R3 size | R4 1 if the service renewed the token (save the new secret) |
| 11 | Client ID | R1 service, R2 client ID (for MEGA, an app key or "-"), R3 secret or 0, R4 test server or 0 | |
| 12 | Password sign-in (MEGA) | R1 service, R2 e-mail, R3 password, R4 two-step code or 0, R5 buffer (at least 4400 bytes), R6 size | secret; errors &19EB3 (ask for the two-step code), &19EB4 (wrong e-mail or password) |

CloudFS errors (`Doc/Plans/Allocations`):

| Number | Meaning |
|---|---|
| &19EB0 | Sign in again |
| &19EB1 | No client ID |
| &19EB2 | Sign-in refused or expired |

## Behaviour common to all three

- **Write-back.** Files closed after writing are sent back by the
  module's worker (`c/davfs`, which CloudFS reuses). A ticker wakes
  it.
- **Credentials.** Passwords, keys and secrets are kept in the
  module's memory for the connection only, and are never logged or
  returned.
- **No name cache.** These drivers do not set `VFS_DRIVER_NAME_CACHE`,
  because their names change from elsewhere.
- **TLS.** https and davs connections use AcornSSL (Volume 5).

## * Commands (New)

```
*WebDAV [Mount <url> [<name>] [-User <name>] [-Password <password>] | Dismount <disc> | Mounts | CacheLimit [<MB>]]
*SFTP [Mount <address> [<name>] [-Password <password>] [-HostKey SHA256:<fingerprint>] | Dismount <disc> | Mounts]
*Cloud [Mounts | Mount <address> [<name>] -Secret <secret> | Dismount <disc> | SignIn <service> [<name>] | SignIn MEGA <e-mail> [<name>] | Client <service> <id> [<secret>] [-Test <url>] | Clients | CacheLimit [<MB>] | Upload [<from> [<piece>]]]
```

Sources: each module's `cmhg` header.

## Related

Volume 5, [File sharing](../5-Networking/05-File-Sharing.md), for the
ShareFS, NFS and SMB servers and clients. See also
[The VFS core](01-VFS.md).
