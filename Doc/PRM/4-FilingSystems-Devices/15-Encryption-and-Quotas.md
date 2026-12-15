# Encryption and quotas

## Introduction

RISC OS 5.30 has neither. RiscOS-64 has three things, all **New**:

| What | For | Where |
|---|---|---|
| Encrypted discs | whole discs that leave the machine (USB sticks, external drives), as LUKS2 so Linux opens them too | the Crypt module, SWIs &83440 |
| Encrypted homes | people's home directories, encrypted in the format as Linux's fscrypt v2 does it, opened by their log-in | the kernel (OS_VFS 82, 83) and the Users module (volume 1, chapter 14) |
| Quotas | a limit on what each account keeps on a disc | the kernel's VFS core (OS_VFS 78 to 81) |

Both kinds of encryption use one key store in the kernel. The decisions are
`Doc/Plans/FSFeatures` 3 (D1 to D6, 13/12/2026); the full description, with the on-disc
records, is `Doc/Interface/Discs`, sections "Encryption", "Encrypted homes" and
"Quotas". The Configure Discs page and the Users page are the user's way in.

## Overview

```mermaid
flowchart TD
  C[Crypt module: LUKS2 discs] -->|OS_VFS 72 KeyAdd| KS[Kernel key store]
  U[Users module: log-in] -->|OS_VFS 72 KeyAdd| KS
  KS -->|OS_VFS 74 KeyCrypt| C
  KS -->|per-file keys| G[ADFS G encrypted directories]
  C -->|OS_VFS 32 AddBlock| B[CryptN block device]
  B --> F[Any format mounts it]
```

- **The key store** (`Sources/Kernel/c/keystore`) holds every open disc's and home's
  key in the kernel's own memory, and does the encryption itself. A module gives the
  key once (KeyAdd), wipes its copy, and then uses the handle. A key is counted: the
  same name, kind and account added again gives the same handle, and only the last
  KeyRemove wipes it. KeyEvict wipes every key of an account (its last log-out). Kinds:
  1 Adiantum (32 bytes), 2 AES-XTS (32 or 64), 3 an fscrypt master key.
- **The ciphers** (`Sources/Lib/KernelLib/h/cipher`), each from its published
  definition: AES-XTS (dm-crypt's aes-xts-plain64), Adiantum with XChaCha12 and AES-256,
  AES-CBC-CTS for names, Argon2id, PBKDF2-HMAC-SHA256, SHA-512 and HKDF-SHA512. A new
  disc or home gets Adiantum where the processor has no AES instructions and AES-XTS
  where it has (read from ID_AA64ISAR0_EL1, never from the board's name); either opens
  anywhere, only slower.

## Technical details

### Encrypted discs

An unlocked disc is a block device of its own, `Crypt0` upwards, uncached (it reads its
disc through the block layer), of 512-byte sectors whatever the LUKS2 sector size, so
every format mounts it. It goes when its disc goes (Service_BlockDeviceRemoved) or at
`*CryptClose`; its key is given back then, and wiped at Service_PreReset.

On the disc it is LUKS2 as the LUKS2 On-Disk Format Specification gives it: both headers
with SHA-256 checksums, key slots with Argon2id (64 MiB, 4 passes, 4 lanes) or PBKDF2,
one crypt segment at 16 MiB. The recovery key is 48 random digits in 8 groups of 6, in a
key slot of its own; a slot's role is kept in a token of type `riscos-role`, which
cryptsetup leaves alone. Refused rather than misread: reencryption, integrity, more than
one segment or digest, Argon2i, other ciphers. Interchange with Linux is tested by
`Sources/HWSupport/Crypt/test/interop`.

### Encrypted homes

A directory tree is encrypted in the format, as fscrypt v2 policies do it. Sizes, times
and the tree's shape stay visible; contents, names and links' targets do not. The
records and cryptography are KernelLib's `h/fscrypt`, shared by every format that
encrypts; a format driver that can says `VFS_DRIVER_ENCRYPTION`. ADFS G can now; ExtFS
is to come.

- **The policy** (24 bytes, fscrypt_policy_v2): the contents and names modes (AES-256-XTS
  with AES-256-CTS, or Adiantum with Adiantum), the names' padding, the data unit, and
  the master key's identifier. Each encrypted object keeps a 40-byte context (the policy
  and a nonce of its own); everything made below an encrypted directory gets its
  parent's policy with a fresh nonce. On ADFS G the context is the extended attribute
  `riscos.fscrypt`. `riscos.` attributes are never a program's.
- **Keys** for each file are derived in the kernel; the format driver never holds a key.
- **Names** are encrypted and kept as base64url, a legal G name, so an encrypted
  directory's names are at most 160 bytes with 32-byte padding. A look-up compares the
  decrypted names as RISC OS does, without regard to case.
- **Locked** (the key not held): a directory lists the names as stored; a file's contents
  give &577 KeyNone; nothing can be made, linked or moved into it; a name can be removed.
- **Moving or linking** into an encrypted directory takes only what is encrypted with the
  same policy (&57E EncryptedMove, EXDEV); moving out is allowed.

How the Users module keeps each account's master key, wrapped by the password, the
recovery key and an optional administrator's escrow slot, is in volume 1, chapter 14,
Users_Encryption.

### Quotas

Per account per disc, in the VFS core (`Sources/Kernel/c/quota`), for every format that
keeps owners and extended attributes (ADFS G, ExtFS; not FAT or NTFS). Space is each
file's size in whole 4 KiB blocks; objects are every file, directory and link. Each has
a soft limit (allowed for 7 days once passed, then refused) and a hard one (refused at
once); 0 is none. Root's own objects and a caller running as root are never refused.

The counts and limits are kept in the extended attribute `riscos.quota` of the disc's
root, marked not clean while the disc is in use and clean at dismount; a disc found not
clean is counted afresh. The VFS charges writes and truncations, creation, removal of an
object's last name, and changes of owner.

`vfs_quota_t` (`Sources/Lib/KernelLib/h/vfs`):

| Offset | Size | Field |
|---|---|---|
| +0 | 4 | uid |
| +4 | 4 | reserved |
| +8 | 8 | bytes held now |
| +16 | 8 | objects held now |
| +24 | 8 | soft limit, bytes |
| +32 | 8 | hard limit, bytes |
| +40 | 8 | soft limit, objects |
| +48 | 8 | hard limit, objects |
| +56 | 8 | grace left, bytes (signed) |
| +64 | 8 | grace left, objects (signed) |

## SWI calls

### OS_VFS reasons

Full register entries are in volume 1, chapter 11 (OS_VFS); in summary:

| R0 | Name | Who | What |
|---|---|---|---|
| 72 | KeyAdd | modules | Gives the key store a key; R0 a handle |
| 73 | KeyRemove | modules | One use of a key given back; the last wipes it |
| 74 | KeyCrypt | modules | Encrypts or decrypts data units in place; flag 2 numbers units in 512-byte sectors, as dm-crypt does |
| 75 | KeyFind | modules | A held key's handle by its name |
| 76 | KeyEvict | modules | Every key of an account wiped |
| 77 | KeyList | anyone | Steps through the keys held, without the keys |
| 78 | QuotaGet | anyone | R1 `FS::Disc`, R2 account (&FFFFFFFF own, &FFFFFFFE new accounts'), R3 `vfs_quota_t`; R0 1 if quotas are on |
| 79 | QuotaSet | administrators | R1, R2, R3 the limits |
| 80 | QuotaEnable | administrators | R1, R2 1 on (counted afresh) or 0 off |
| 81 | QuotaList | administrators | R1, R2 0 or the last, R3 `vfs_quota_t`; R0 the next |
| 82 | PolicySet | the directory's owner or an administrator | R1 the directory's full name (RISC OS's or POSIX's), R2 the policy. The master key must be held and the directory empty |
| 83 | PolicyGet | anyone | R1, R2 24 bytes; R0 1 if encrypted, R1 1 if its key is held |

### The Crypt module (&83440)

From `Sources/HWSupport/Crypt` (`h/crypt`, `c/module`).

| SWI | Number | Entry | Exit |
|---|---|---|---|
| Crypt_Open | &83440 | R0 device, R1 passphrase or recovery key, R2 its length, R3 flags (bit 0 read only) | R0 the new device's name |
| Crypt_Close | &83441 | R0 the disc or its CryptN | |
| Crypt_Format | &83442 | R0 device, R1 passphrase, R2 length, R3 cipher (0 the processor's choice, 1 Adiantum, 2 AES-XTS), R4 label, R5 64 bytes for the recovery key | Administrators only |
| Crypt_Status | &83443 | R0 0 or the last R0, R1 a `crypt_info_t` | R0 the next |
| Crypt_Examine | &83444 | R0 device, R1 a `crypt_info_t` | R0 1 if it is LUKS2 |
| Crypt_AddKey | &83445 | R0 device, R1 and R2 a key that opens it, R3 and R4 the new passphrase | |
| Crypt_RemoveKey | &83446 | R0, R1, R2 as AddKey, R3 the slot (never the last) | |
| Crypt_Recovery | &83447 | R0, R1, R2 as AddKey, R3 64 bytes for a new recovery key | The old one's slot is wiped |

`crypt_info_t`: +0 device (16 bytes), +16 its CryptN when unlocked or "" (16), +32 UUID
(40), +72 label (48), +120 cipher, +124 sector size, +128 data bytes (8), +136 read
only, +140 the uid that unlocked it (&FFFFFFFF locked), +144 each key slot's role (32
bytes: 0 free, 1 passphrase, 2 recovery, 3 escrow).

## Errors

| Number | Name | Meaning |
|---|---|---|
| &577 | KeyNone (ENOKEY) | There is no such key: the disc or home is not open |
| &578 | KeyFull (ENOSPC) | Too many encrypted discs and homes are open |
| &579 | KeyBad (EINVAL) | Bad key, or a bad request to use one |
| &57A | NotEncryptable (ENOTSUP) | That disc cannot encrypt a directory |
| &57B | DiscQuota (EDQUOT) | Disc quota exceeded |
| &57C | EncryptedOther (EEXIST) | That directory is already encrypted, with another key |
| &57D | EncryptNotEmpty (ENOTEMPTY) | Only an empty directory can be encrypted |
| &57E | EncryptedMove (EXDEV) | An encrypted directory holds only what is encrypted with its key |
| &83440 to &83449 | Crypt's | bad argument, not LUKS2, wrong passphrase, cannot format, disc error, not an administrator, already open, no memory, no free slot, bad SWI |

## * Commands

| Command | Syntax | Effect |
|---|---|---|
| `*CryptStatus` | `*CryptStatus` | Each encrypted disc found: its device, cipher, whether unlocked and as which device, and its key slots |
| `*CryptOpen` | `*CryptOpen <device> [<passphrase>] [-ReadOnly]` | Unlocks a LUKS2 disc with its passphrase or recovery key (asked for if not given) as CryptN, where its filing system is mounted |
| `*CryptClose` | `*CryptClose <device>` | Locks it again: dismounts what is on it and wipes its key |
| `*CryptFormat` | `*CryptFormat <device> [-Cipher Adiantum\|AES] [-Label <label>] -Yes [<passphrase>]` | ERASES a disc and makes it LUKS2; a recovery key is made and shown. Administrators only |
| `*CryptKey` | `*CryptKey <device> -Add \| -Remove <slot> \| -Recovery` | Adds a passphrase, removes a key slot, or makes a new recovery key |
| `*DiscUnlock` | `*DiscUnlock <device>` | The Discs page's Unlock dialogue, or unlocks at once with the passphrase remembered in the Keyring. An encrypted disc's notification runs it |
| `*Quota` | `*Quota [<account number> \| all] [<FS::Disc>]` | Shows an account's use and limits on each disc with quotas on; another account's or all, administrators only (kernel, `c/commands`) |

## Programmer notes

- Expect &57B from any write, create or change of owner on an ADFS G or ExtFS disc, and
  &577 from a file in someone's home that is not open (a background task after their
  last session ended).
- Never keep a key or passphrase after handing it to the kernel or the Crypt module;
  wipe the buffer.
- Do not test for encryption by the format's name: use PolicyGet, or the driver's
  `VFS_DRIVER_ENCRYPTION` flag (OS_VFS 68 MountFacts).

## Related

[The VFS core](01-VFS.md), [ADFS](04-ADFS.md), [Writing a block driver](13-Writing-a-Block-Driver.md),
volume 1 chapter 14 (Users_Encryption), `Doc/Interface/Discs`.
