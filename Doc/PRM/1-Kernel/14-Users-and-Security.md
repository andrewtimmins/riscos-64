# 14. Users, sessions, keys and the protections

## Introduction

RISC OS 5.30 has one user. RiscOS-64 keeps that behaviour for a machine nobody has set
up (everything runs as root, so every program behaves as before) and adds accounts,
log-in, several people signed in at once, encrypted homes, a keyring of saved secrets
and switchable protections. The pieces:

| Part | Where | What it does |
|---|---|---|
| Credentials | the kernel (OS_Process 20 to 23; `Sources/Kernel/h/cred`) | POSIX user and group ids for each task and for the console |
| The Users module | `Sources/Programmer/Users`, SWIs &81E00 | accounts in /etc's passwd, group and shadow; log-in, `*Su`, `*RunAs`, sudo; sessions and fast user switching; encrypted homes' keys |
| The Keyring module | `Sources/Programmer/Keyring`, SWIs &827C0 | each account's saved passwords and secrets, unlocked at log-in |
| Seats | the kernel, OS_Seat (&92, chapter 11) | where a session is shown and worked: the machine's screen, or a remote one (RDPServer) |
| The protections | the kernel, OS_Security (&94, chapter 11) and `*Configure Sec...` (chapter 9) | switches for what programs and modules may do, and the programs excepted |
| Disc encryption | the Crypt module and OS_VFS &48 to &53 | volume 4 |

Every part is new in RiscOS-64. Design: `Doc/Plans/Users`, `Users2`, `RunAs`,
`FastUserSwitching`, `Keyring`, `Security`, `FSFeatures`; the kernel's side is in
`Doc/Interface/Programs`, "Users", and encrypted homes in `Doc/Interface/Discs`,
"Encrypted homes".

## Overview

```mermaid
flowchart TD
  LW[Log-in window or Logon: prompt] -->|Users_LogOn| U[Users module]
  U -->|OS_Process 23 SetTaskIds| K[Kernel credentials]
  U -->|OS_VFS KeyAdd| H[Encrypted home opened]
  U -->|Keyring_Unlock| KR[Keyring module]
  U -->|OS_Seat| ST[Seats]
  P[Programs] -->|Keyring_Search, Keyring_Read| KR
  P -->|Users_RunAs, Users_Sudo| U
```

- **Nobody set up:** every task is uid 0. The first-start wizard makes the owner's
  account, an administrator (group `wheel`, gid 10).
- **Log-in** sets the person's ids on the console, their Choices in front of the
  machine's, Wimp$ScrapDir, PosixEnv$HOME, USER and LOGNAME; opens their encrypted home
  with their password; and unlocks their keyring.
- **Several sessions:** `*SwitchUser`, or the lock screen's switch, signs another person
  in beside the first, whose programs go on running; Service_UserSessionSwitched says
  who is at the screen. Remote desktop sessions sit on seats of their own.
- **Administrators** are members of `wheel`. CMOS writes, account changes and the
  protections' switches need root or an administrator.

## Technical details

### Accounts and files

The user database is /etc/passwd, /etc/group and /etc/shadow in the Unix tree
(`<UnixFS$/etc>`), passwords as sha512-crypt (KernelLib `h/crypt`, `h/userdb`). People's
user ids end at 59999 (`UID_LAST`); 65534 is nobody; `wheel` is gid 10 and `users` gid
100 (`Sources/Programmer/Users/h/users`). Homes are `$.Home.<name>` on the boot disc;
an encrypted home's key file is `$.Home.!Keys.<name>`, root's and 0600, never inside
the home (`c/homecrypt`).

A RISC OS file call from a task that is not root is checked by the mode and owner the
filing system gives (`Doc/Interface/Programs`, "Users"). A disc whose format keeps no
owner (FAT, for example) belongs to the console's user. Discs mounted after the boot
are nosuid.

### Encrypted homes

An account's home may be encrypted (the Configure Users page, or Users_Encryption). Each
encrypted home has a password slot, a recovery key made whenever encryption is turned
on, and optionally an escrow slot opened by an administrator's own password. The Users
module alone sees passwords: it opens the home at each log-in with a password (OS_VFS
KeyAdd), re-wraps the password slot when the person changes their password with the old
one, and evicts the keys when the account's last session ends. The lock screen keeps
them, so background tasks go on. An account that logs in automatically cannot be
encrypted, and an encrypted one cannot log in automatically.

### The keyring

Each account has one keyring file, unlocked with the account's password at log-in (the
Users module calls Keyring_Unlock) and locked at log-out or by `*KeyringLock`. An item
has a label, a type, a list of attributes (key and value strings, each zero-ended, the
list ended by an empty one) and a secret. Programs find items by attributes
(Keyring_Search) and read them (Keyring_Read). Linux programs reach it through the
Secret Service (`keyringd`, `Ports/recipes/keyringd`). Design: `Doc/Plans/Keyring`.

## Service calls

| Service | Number | Issued | Registers |
|---|---|---|---|
| Service_LogInWaiting | &81C43 | **New.** The desktop's start waits at the log-in window | |
| Service_UserSessionSwitched | &81C4A | **New.** The person at the screen changed | R2 the login session now active (0 none), R3 the one before, R4 the active one's uid |
| Service_UserSessionSeat | &81C4B | **New.** A login session moved between seats; sent after the move, not claimed | R2 the session, R3 the seat it is on now (0 none, or the machine's screen), R4 the seat it was on, R5 why: 0 new, 1 reconnected, 2 from the background, 3 taken from the machine's screen, 4 taken from another remote seat, 5 detached (its connection gone), 6 taken back to the machine's screen, 7 the session ended |

Source: `Sources/Lib/KernelLib/h/services`.

## SWI calls

### The Users module (&81E00)

From the SWI list at the head of `Sources/Programmer/Users/c/module`, which the
handler `users_swi` follows; "gives" introduces what is returned. Errors: &806508 a
wrong password (after 2 seconds), &46D not permitted. The OSLib-style definitions in
`Sources/Lib/OSLib-upstream/riscos64/swi/Users.swi` cover &81E00 to &81E13.

#### Users_Authenticate (SWI &81E00)

R0 name, R1 password gives &806508 (after 2 s) if wrong

#### Users_LogOn (SWI &81E01)

R0 name, R1 password or 0 (0 only for root: the Desktop's automatic log-in) gives the console is theirs. Refused from a task that is not root.

#### Users_LogOff (SWI &81E02)

R0 flags: 0 now, as *Logoff, for the console; bit 0 once the desktop has shut down (the task manager's Log off, 3.4); bit 1 only count gives R1 how many tasks the person started in the background are running; bit 2 the caller's session's desktop has ended (its task manager's Log off with others signed in, which issues no Service_ShutDownComplete). Each is the caller's login session's (FastUserSwitching 6.5); bit 3 ends login session R1 now, its tasks killed (root, an administrator or its own person: a session in the background, decision 11), each Wimp task first sent Message_Quit and given 3 s, unless bit 4 (FastUserSwitching 6.6's warning).

#### Users_SwitchUser (SWI &81E03)

R0 name (0 root), R1 password, R2 task (0 the caller, -1 the console): that task's ids (su). An administrator may give their own password.

#### Users_SetPassword (SWI &81E04)

R0 name (0 the caller's own), R1 old, R2 new (0 none). Root or an administrator need no old one for another.

#### Users_Create (SWI &81E05)

R0 name, R1 full name, R2 bit 0 administrator, R3 password or 0 gives R0 uid. Root or an administrator.

#### Users_Delete (SWI &81E06)

R0 name, R1 bit 0 and their home. The same.

#### Users_Modify (SWI &81E07)

R0 name (a person's, uid 1000 to 59999), R1 the reason: 1 full name (R2); 2 administrator (R2 0 or 1; never the last); 3 home (R2, a POSIX name under /home; nothing is moved, the new one is made at the next log-in); 4 login shell (R2, in /etc/shells, or /usr/sbin/nologin); 5 login name (R2 the new one, as usermod -l: passwd, shadow, groups, its own group, automatic log-in, and /home/<old> renamed to /home/<new>; the uid stays, so its files stay its; refused while it is logged in, on *Su's stack, or named in /etc/sudoers); 6 a group (R2 its name, R3 1 join, 0 leave; wheel as 2; never its own group). Root or an administrator. 7 SMB access (Doc.Plans. FileSharing 5c): R2 1 allowed, with R3 the account's own password (checked; its NT hash is kept, root's alone, in /etc/ntshadow), 0 not (the hash removed); the account itself may, as well as root or an administrator. R2 2: allowed now without the password, the hash made the next time the person types it (Doc.Plans.RDPServer 7, "type your password once"; what an administrator can do for another).

#### Users_Enumerate (SWI &81E08)

R0 0 first, R1 block, R2 its size gives R0 next or -1. Block: +0 uid, +4 gid, +8 flags (bit 0 administrator, 1 the console's, 2 a password, 3 logs in automatically, 4 allowed SMB, 5 signed in, 6 Windows sign-in allowed, its hash waiting for the password, 7 a member of "remote", 8 may sign in from another computer now), +12 name (33), +45 full name (64).

#### Users_Enumerate (SWI &81E08), sessions

R0 bit 30 set: R0 bits 0-29 0 first, R1 block, R2 its size gives R0 next (bit 30 set) or -1. Block: +0 login session id, +4 uid, +8 flags (bit 0 the active one, 1 the caller's, 2 holds the machine's variables, 3 on a remote seat, 4 disconnected, 5 its lock screen when it comes back, 6 started headless), +12 name (33), +48 the monotonic centisecond it signed in, +52 its Wimp tasks, +56 its remote seat (0 none), +60 its state (0 at the machine's screen, 1 remote, 2 background, 3 disconnected), +64 when it was attached or left, +68 the remote address (48). 116 bytes; a smaller block gets the start. (Accounts: flags bit 5, signed in.)

#### Users_ReadConsole (SWI &81E09)

R1 buffer, R2 size gives R0 uid, R3 bit 0 someone is logged in, bit 1 the log-in window is up (the desktop's start waits for a log-in), bit 2 more than one person is signed in, bit 3 a log-off of the caller's session is waiting for its desktop to shut down (Users_LogOff 1), bit 4 people are signed in but nobody is at the machine's screen (a desktop moved to another computer), bit 5 the caller's session is on another computer (a remote seat or headless: Doc.Plans.RDPServer), bit 6 the person is an administrator; the name in the buffer ("root" if not). From a task of a session, its session's person; otherwise the active one's.

#### Users_AutoLogOn (SWI &81E0A)

R0 0 read (R1 buffer, R2 size: "" for none) or 1 set (R1 name or 0 for none; root or an administrator).

#### Users_DesktopStart (SWI &81E0B)

for the Desktop (3.2), R0: 0 ask gives R0 0 carry on (someone is logged in, now automatically or before, or there are no accounts), 1 the log-in window is needed; 2 wait until someone has logged in. Each gives the calling task (the Desktop) the console's ids once someone is logged in, so what it starts is the person's.

#### Users_PromptLogOn (SWI &81E0C)

for the kernel's * prompt: asks Logon: and Password: until someone logs in, if that is needed; else nothing.

#### Users_SelfTest (SWI &81E0D)

-> R0 the number of checks that failed.

#### Users_Environment (SWI &81E0E)

an account's own variables (c.environ: PosixEnv$<name> but HOME, USER, LOGNAME and SHELL, and PosixPath$PATH, whose directories go in front of the machine's), set at its log-in: R0 0 read (R1 name or 0 the caller's, R2 variable, R3 buffer, R4 size: "" for none) or 1 set (R1, R2 as read, R3 value, 0 or "" to remove). Root, an administrator or the account itself. R0 2: the machine's old Choices:Unix.Env EDITOR, VISUAL and PATH moved to each account without its own (as at each log-in), anyone gives R0 1 if the machine's file has none of them (nor SHELL, HOME) left, else 0.

#### Users_Lock (SWI &81E0F)

the screen locked (Doc.Plans.LockScreen): the desktop hidden behind the log-in window, started with -lock, until the person logged in gives their password. R0 bit 0: R1 names the person the lock screen opens with chosen (FastUserSwitching 6.1, the task manager's Switch user), else the one at the screen. R0 bit 1: R2 a remote login session, its own lock screen on its seat (root; the Wimp's restart). A remote session's own call locks its seat, never the console (Doc.Plans.RDPServer 3.4). Their programs go on running. Anyone may lock; refused when nobody is logged in (no password to unlock with). Returns at once: the work is the worker's, as root, and *Lock is the same.

#### Users_RunAs (SWI &81E10)

R0 flags (0), R1 name (0 root), R2 password (0 none), R3 command line gives R0 the new task: started in the background, in a session of its own, with the account's ids, Choices, scrap directory and PosixEnv$ variables (c.runas; Doc.Plans.RunAs). The account's password, or an administrator's own; root needs none.

#### Users_Sudo (SWI &81E11)

R0 flags (bit 0 a fresh ticket will do, 1 forget the session's ticket, 2 only check, 3 forget all the caller's tickets, 4 only say whether a password is needed), R1 name (0 root), R2 the caller's own password (0: &80650A if one is needed), R3 a buffer for secure_path (or 0), R4 its size, R5 the command, for the log (or 0) gives R0 bit 0 the caller's ids are now the account's, bit 1 a password is needed (with bit 4). As /etc/sudoers says (c.sudoers). */

#### Users_Check (SWI &81E12)

R0 name, R1 password, R2 flags (bit 0 for a file server: root, and accounts with no password or a locked one, refused), R3 a buffer for the groups (or 0), R4 its size in words gives R0 uid, R1 gid, R2 bit 0 an administrator, R4 how many groups were written; &806508 after 2 s if wrong. The servers' check (Doc.Plans.FileSharing 4): the hash stays here.

#### Users_CheckNTLM (SWI &81E13)

an NTLMv2 response checked with the account's NT hash (Doc.Plans.FileSharing 5c): R0 the user name as the client gave it (UTF-8; matched without regard to case), R1 the domain it gave (UTF-8, as it sent it), R2 the server's 8-byte challenge, R3 the response (NTProofStr and the client's blob), R4 its length, R5 a 16-byte buffer for the session base key (or 0), R6 a buffer for the groups (or 0), R7 its size in words, R8 flags (bit 0: the caller waits after a failure itself), R9 a 33-byte buffer for the account's name (or 0) gives R0 uid, R1 gid, R2 bit 0 an administrator, R4 how many groups were written; &806508 if wrong (after 2 s unless R8 bit 0). root, and accounts not allowed SMB (Modify 7), always refused. The NT hash never leaves this module. R8 bit 1: a sign-in from another computer (Doc.Plans.RDPServer 7, NLA): R6 the client's address (text, or 0) instead of the groups' buffer; the address blocked (5 wrong in 10 minutes: 15 minutes) or the account's remote sign-in paused (10 wrong: 15 minutes) refuses at once (&46D); a wrong one is counted; then the rule: administrators and the group "remote" (administrators only, with RemoteSettings' bit 0), never root gives as above and R3 the proof for AttachSession (one use, 60 s), R4 0.

#### Users_AdminFileOp (SWI &81E14)

an administrator's chown, chmod or reset on a path, as root (c.adminfile; Doc.Plans.FilerToolbar 4.3). R0 bits 0 to 7 the reason, bits 8 on the flags (h.users, ADMIN_): 0 do it and wait gives R0 done, R1 failed; 1 start it in the background gives R0 the job; both: R1 a RISC OS path, R2 the caller's own password (root needs none), R3 the new uid (-1 leave, -2 the caller's), R4 the new gid (-1, -2 the caller's own group), R5 the mode and R6 the mask of its bits to change (0: none), R7 Locked (0 leave, 1 set, 2 clear); the flags' reset sets R3:R4 and the default modes. 2 status of job R1 gives R0 state (0 running, 1 done, 2 done with failures, 3 stopped, 4 no such job), R1 done, R2 failed, R3 total; 3 stop it; 4 forget a finished one. Not an administrator: &46D; a wrong password: &806508 after 2 s.

#### Users_SwitchSession (SWI &81E15)

the person at the screen changed (Doc.Plans. FastUserSwitching 6.1, phase 3): R0 flags (bit 0 R1 is a login session id, else a user name), R1, R2 the person's password (0 none) gives R0 their login session. Someone signed in: their session becomes the active one (the screen, the keyboard and the * prompt). Someone who is not: they are signed in beside the others and their Desktop starts in their session. The password is the person's own (or an administrator's own); root needs none, nor does an account without one. Then Service_UserSessionSwitched (&81C4A): R2 the session now active, R3 the one before, R4 its person's uid.

#### Users_SessionSettings (SWI &81E16)

fast user switching's settings (FastUserSwitching 6.7, 8): R0 0 read gives R1 flags (bit 0 several people may be signed in at once, bit 1 the screen of the person leaving is locked), R2 the most signed in at once, R3 the programs of people not at the screen (0 low priority, 1 as normal, 2 paused), R4 the most this machine's memory allows, R5 its RAM in MB; R0 1 write R1 to R3 (root or an administrator; R2 bounded by R4). In /etc/users, "fus:<flags>:<most>:<background>".

#### Users_AttachSession (SWI &81E17)

a session shown on a remote seat (Doc.Plans.RDPServer 3.4, 5.1; for RDPServer): R0 flags (0), R1 the seat (1 to 7, OS_Seat), R2 the proof CheckNTLM gave (R8 bit 1), R3 the client's address (text, or 0), R4 the client's name (or 0), R5 the seat's token (OS_Seat Create's) gives R0 the login session, R1 what happened (0 a new headless session, its Desktop started on the seat with the machine's screen untouched; 1 reconnected; 2 from the background; 3 taken from the machine's screen, which is locked with nobody chosen; 4 taken from another seat, whose connection RDPServer ends), R2 the seat it was on (4) or 0, R3 bit 0 it left locked: show its lock screen first. A seat showing someone else's session is refused. Then Service_UserSessionSeat (&81C4B).

#### Users_DetachSession (SWI &81E18)

R0 flags (bit 0 sign out: the session ends, as Log off in it), R1 the seat, R2 its token (root needs none) gives R0 the session that was on it (0 none): it is Disconnected, still running, until its person reconnects or comes to the screen.

#### Users_RemoteSettings (SWI &81E19)

signing in from other computers (Doc.Plans. RDPServer 7, 9.1): R0 0 read gives R1 flags (bit 0 administrators only), R2 minutes a Disconnected session is kept (0 until signed out), R3 addresses blocked now, R4 accounts paused now, R5 and R6 the blocks and pauses since the module started (and the Disconnected sessions past their time signed out); 1 write R1, R2 (root or an administrator); 2 let every blocked address and paused account go (the same). In /etc/users, "rdp:<flags>:<minutes>". 8 and 9, root only, for the tests (Tools.fus rdpusers): a seat made by this module (R1 width, R2 height gives R1 seat, R2 token), or ended (R1 seat, R2 token).

#### Users_Encryption (SWI &81E1A)

an account's encrypted home (Doc.Plans.FSFeatures 3.6 B5, c.homecrypt), R0 the reason, R1 the account: 0 status gives R0 bit 0 encrypted, 1 open (its key held), 2 a recovery key, 3 an escrow slot, 4 its files are encrypted at the next log-in. Anyone. 1 turn on: R2 the account's password, R3 a 56-byte buffer for the recovery key (shown once), R4 bit 0 an escrow slot for the calling administrator, R5 their own password. Refused for an account that logs in automatically (D3). An empty home (or none) is encrypted at once, one with files in it at the next log-in (copied into an encrypted one). 2 a new password slot: R2 the recovery key (or, R4 bit 0, the escrowing administrator's own password), R3 the new password (after an administrator's reset). 3 a new recovery key: R2 the password, R3 the buffer. 4 escrow: R2 the password, R4 bit 0 on (R5 the administrator's own password) or off. 1 to 4: the account itself, root or an administrator.

### The Keyring module (&827C0)

Generated from `Sources/Lib/OSLib-upstream/riscos64/swi/Keyring.swi`. R1 names the
account in the calls that take it (root's, or the account's own); 0 or an empty name is
the caller's.

#### Keyring_Unlock (SWI &827C0)

*Unlocks an account's keyring with its password.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Bits | 0 |
| On entry | R1 | pointer to String | the account, or 0 for the caller's |
| On entry | R2 | pointer to String | the password, or 0 for none |

#### Keyring_Lock (SWI &827C1)

*Locks an account's keyring.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | pointer to String | the account, or 0 for the caller's |

#### Keyring_Status (SWI &827C2)

*Says what state an account's keyring is in.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Bits | bit 0: also say whether the account has no password |
| On entry | R1 | pointer to String | the account, or 0 for the caller's |
| On exit | R0 | Bits | bit 0 there is a keyring file, bit 1 unlocked, bit 2 the account has no password, bit 3 the last unlock failed |
| On exit | R1 | Int | how many items it holds, if unlocked |

#### Keyring_Store (SWI &827C3)

*Stores an item in the caller's keyring.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Bits | bit 0: replace an item with the same attributes |
| On entry | R1 | pointer to String | its label |
| On entry | R2 | pointer to Data | its attributes |
| On entry | R3 | pointer to Data | the secret |
| On entry | R4 | Int | its length |
| On entry | R5 | pointer to String | its type |
| On exit | R0 | Bits | the item's id |

#### Keyring_Search (SWI &827C4)

*Finds the next item whose attributes include every pair given.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | pointer to Data | the attributes to match, or 0 for any |
| On entry | R2 | Bits | the id to start after, 0 from the start |
| On exit | R0 | Bits | the item's id, or 0 for none |

#### Keyring_Read (SWI &827C5)

*Reads a part of an item.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | 0 the label, 1 the attributes, 2 the secret, 3 the type, 4 the times (created and modified, 8 bytes each) |
| On entry | R1 | Bits | the item |
| On entry | R2 | Ref .Data | where to put it, or 0 to only get its length |
| On entry | R3 | Int | the buffer's size |
| On exit | R3 | Int | its whole length |

#### Keyring_Delete (SWI &827C6)

*Deletes an item.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | Bits | the item |

#### Keyring_Modify (SWI &827C7)

*Changes a part of an item.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | 0 the label, 1 the attributes, 2 the secret |
| On entry | R1 | Bits | the item |
| On entry | R2 | pointer to Data | the new value |
| On entry | R3 | Int | its length (0: a label's or the attributes' own length) |

#### Keyring_ChangePassword (SWI &827C8)

*Seals an account's keyring with a new password.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | pointer to String | the account, or 0 for the caller's |
| On entry | R2 | pointer to String | the old password |
| On entry | R3 | pointer to String | the new one |

#### Keyring_Reset (SWI &827C9)

*Starts an account's keyring again, empty, keeping the old one as Login-old; the account's password is checked first.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | pointer to String | the account, or 0 for the caller's |
| On entry | R2 | pointer to String | its password |

#### Keyring_SelfTest (SWI &827CA)

*Runs the module's self-test.*

| | Register | Type | Meaning |
|---|---|---|---|
| On exit | R0 | Int | how many checks failed |

## * Commands

| Command | Syntax | Effect |
|---|---|---|
| `*Logon` | `*Logon [<user name> [[:<CR>]<password>]]` | Logs the console in as the person named, asking for the password if it is not given; with no argument shows who is logged on |
| `*Logoff` | `*Logoff` | Ends the innermost identity: after `*Su`, back to who ran it; otherwise logs the person at the console off |
| `*Su` | `*Su [-c <command>] [<user name>]` | Becomes another user (root if none is named) with that user's password, or your own if you are an administrator; `-c` runs one command as them |
| `*Pass` | `*Pass [<old password> [<new password>]] \| -User <user name> [<new password>]` | Changes a password, asking for what is not given |
| `*Users` | `*Users` | Lists the accounts, the console's user and the identities `*Su` has stacked |
| `*Lock` | `*Lock` | Locks the screen; programs go on running |
| `*Unlock` | `*Unlock [<password>]` | Unlocks a locked screen without the lock screen (root at once, or the person at the console or an administrator with their own password); for SSH or a task window |
| `*RunAs` | `*RunAs <user name> <command line>` | Starts the command as a new program run as the person named, with their ids, Choices and home, after their password or an administrator's own |
| `*Desktop_RunAs` | `*Desktop_RunAs <object>` | The Run as window for an application or file (the Filer's File menu) |
| `*FilerProperties` | `*FilerProperties [-tab general\|permissions\|sharing\|details] <object> [<object>...]` | The Properties window for files and folders |
| `*SwitchUser` | `*SwitchUser [<user name> [<password>]]` | Makes the person named the one at the screen, signing them in beside the others if need be; with no name lists who is signed in |
| `*Desktop_Users` | `*Desktop_Users` | Starts the log-in window as a desktop task |
| `*Keyring` | `*Keyring [-delete <id>]` | Lists your saved passwords (never the passwords themselves), or deletes one by its number |
| `*KeyringLock` | `*KeyringLock` | Locks your keyring |
| `*KeyringUnlock` | `*KeyringUnlock [<password>]` | Unlocks your keyring with your password, asked for if not given |
| `*SecException` | chapter 9 | The programs excepted from the protections |

Source: `Sources/Programmer/Users/cmhg/UsersHdr`, `Sources/Programmer/Keyring/cmhg/KeyringHdr`.
`*KeyringTest` runs the keyring's self-test.

## Programmer notes

- **Do not assume root.** A program may run as an ordinary account: write to
  `<Choices$Write>` and the person's home, not the boot disc's `!Boot`, and expect &46D
  (NotPermitted) or &46E (AccessDenied) from file calls.
- **Keep secrets in the keyring**, not in Choices files: Keyring_Store, with attributes
  that find the item again.
- **Do not ask for a password yourself** to run something as root: use Users_RunAs or
  Users_Sudo, which ask the right person and log what was done.
- **A module has no task**, so it runs as root. Use the caller's credentials (OS_Process
  20) when acting for a program.

## Related

- Chapter 3 (tasks), chapter 9 (`*Configure Sec...`), chapter 11 (OS_Seat, OS_Security).
- Volume 4 (disc encryption, quotas), volume 3 (the Configure Users page).
- `Doc/Interface/Programs` ("Users"), `Doc/Interface/Seats`, `Doc/Interface/Discs`.
