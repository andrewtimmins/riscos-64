# Remote access: VNCServer and SSHServer

**New in RiscOS-64.** All modules here are SMP-safe.

## VNCServer

| | |
|---|---|
| Modules | VNCServer (the screen) and VNCDisplay (an extra display served only over VNC) |
| SWIs | none |
| Source | `Sources/Networking/VNCServer/` (`c/module`, `c/net`, `c/rfb`, `c/encode`, `c/deflate`, `c/des`, `c/screen`, `c/input`, `c/display`, `c/planes`) |

### Protocol

RFB 3.8 (RFC 6143), from `c/rfb` and `c/encode`:

- Viewers that answer 3.3 or 3.7 are spoken to in their own version.
- **Security** type 2 (VNC Authentication) only, never None. The
  password check is DES with the password as the key.
- **Encodings**: Raw (0), ZRLE (16, with one zlib stream per
  connection), Cursor (-239) and DesktopSize.
- **Updates** are sent only when requested. Changed tiles are joined
  along each row.
- **Policy.** One connection at a time, and only from addresses in the
  allow list. The list is empty until set, so nothing can connect
  until it is.
- **Password storage.** The password is kept in the machine's Choices
  (`Choices:VNCServer.Passwd`) in vncpasswd's encrypted format,
  readable and writable by its owner only. It is never shown or
  logged.
- **Who may set it.** Only root or an administrator may set the
  password or the boot file.

### VNCDisplay

- A GraphicsV driver whose head is seen only through a VNC viewer.
- The desktop extends onto it while it is running.
- It uses `NeedsDamage` and GraphicsV 33 (Volume 4,
  [Video](../4-FilingSystems-Devices/22-Video.md)).
- It shares VNCServer's password.

### Commands

```
*VNCServer [Start [<port>] | Stop | Status | Allow <address>[/<bits>] | Allow None | Password <word> | Boot <file> | Boot None]
*VNCDisplay [Start [<port>] | Stop | Status | Allow <address>[/<bits>] | Allow None | Password <word> | Boot <file> | Boot None]
```

- The default port is 5900. The firewall allows 5900-5901 by default.
- `Boot <file>` sets the machine's VNC boot file, which runs before
  anyone logs in.
- Typing `*VNCServer Password` puts the password on the command line,
  so it is visible on screen and on serial while being typed.

Services: Service_ModeChange (to follow the screen),
Service_ResourceFSStarting.

## SSHServer

| | |
|---|---|
| Module | SSHServer |
| Chunk | &81E40 |
| Protocol | dropbear, run as a session task in inetd mode, from the module's ResourceFS files |
| Source | `Sources/Networking/SSHServer/c/module` |

### How it works

- A ticker (every 10 cs while listening) only wakes the worker. It
  never calls the Internet module, because the Internet module, while
  holding its own lock, may be waiting for the RISC OS lock that the
  ticker holds.
- The worker accepts each connection without blocking. It checks the
  allow list, the per-address refusals after failed log-ins, and the
  session limits.
- For each accepted connection the worker starts a **dropbear session
  task**: detached, in its own process group, with root's ids
  (`OS_Process 1`, attribute bits 0, 4 and 7). The task attaches the
  socket handle as its descriptors 0 and 1. From then on the socket
  belongs to the task.
- The session task reports to the module with **SSHServer_Event**
  (&81E40): log lines, and each authentication success or failure.
  **SSHServer_Status** (&81E41) reports state. These two SWIs are for
  the session task and the Configure page. Their register blocks are in
  `c/module` (from line 854) and are not reproduced here.
- `Service_ProcessEnded` tells the module when a session, or the host
  key maker, has ended.
- **Accounts** are the Users module's. **Root may not log in.**
- **Files** live in `/etc/ssh` (`<UnixFS$/etc>.ssh`): the host keys
  (made on first start by a keygen script run by the Dash shell) and
  `sshd_config`.

### Commands

```
*SSHServer [Start [<port>] | Stop | Status | Enable | Disable | Boot | Set <key> <value> | NewKeys
            | Allow <address>[/<bits>] | Allow None | Deny <address>[/<bits>] | Kill <session>]
```

- `Enable` starts the server at every boot.
- `Set` changes one line of `sshd_config` (Port,
  PasswordAuthentication, AllowGroups wheel, ListenAddress) for the
  next Start.
- `NewKeys` makes new host keys.

## Related

[The Internet module](01-Internet.md) (firewall: SSH 22 and VNC
5900-5901 are allowed by default).
