# RDP server: people signed in from other computers, with or without anyone at the screen

Status: design and mock-ups, 11/12/2026 (branch tfus1, on top of fast user
switching phases 0 to 4). Andy's brief, 11/12/2026: "add an RDP server so we
can have multiple users logged in remotely, even when nobody is logged in
locally to the machine". Andy, later the same evening: the Configure page is
called "RDP server", on a par with "VNC server" and "SSH server", with the VNC
server page's layout. Andy has asked for the build overnight, so every
decision in section 12 is TAKEN as recommended, to confirm in the morning.

Read with Doc.Plans.FastUserSwitching (FUS below; sections 3, 4, 5, 8, 12
and 14 are assumed), Doc.Plans.Displays (3.4, 5.1, 9.7: displays with no
scan-out), Doc.Plans.RemoteDesktop (the !Remote client; its section 7 plans
the same FreeRDP port), Doc.Plans.VideoEncode and Doc.Plans.Casting (the H.264
encoders), Doc.Plans.FileSharing 5c (the NT hash and Users_CheckNTLM).

Mock-ups: Doc/Plans/RDPServerMockups (script rdp_mockup.py, six PNGs, section
9).

---------------------------------------------------------------------------

## 0  The answer in one page

- A remote person gets a SESSION exactly as FUS defines it (tasks, windows,
  icon bar, Pinboard, Filer, Linux apps, clipboard, notices, sound), but it
  is shown on a SEAT that is not the machine's screen: a virtual display
  with no scan-out, whose pictures go to an RDP client. The machine's own
  screen is seat 0, the console. A session is shown on at most one seat at a
  time, and a seat shows at most one session (the Windows model: a session
  is attached to the console, to one remote connection, or to nothing, and
  can move between them).
- What FUS made "the active session's" (menus, drags, pointer, keyboard
  focus, caret, hourglass, error boxes, lock screen) becomes "the seat's":
  with two people working at once, both have menus open at once. That is the
  main new cost in the Wimp. The kernel's keyboard and mouse state, and the
  VDU's answer to "what is the screen", get a seat too.
- Sign-in when nobody is at the machine: the console stays at the log-in
  window. The RDP connection authenticates with NLA (the person's own
  account, through Users_CheckNTLM), and the session starts headless at the
  client's size, never touching the console.
- Reconnect and take-over, both ways: a disconnected session is picked up
  by its person's next connection; connecting while the session is on the
  machine's screen moves it to the remote seat and locks the screen;
  signing in at the screen while the session is remote moves it back and
  disconnects the remote client, with the reason. Programs keep running
  throughout; only the canvas size changes (a mode change for that session
  only).
- Protocol: port FreeRDP 3 (Apache 2.0) for the protocol and codecs, run as
  one unprivileged process per connection (RDPSession), and write our own
  module RDPServer (listener, broker, seat driver, Users glue). Codecs: the
  graphics pipeline (MS-RDPEGFX) with SolidFill, SurfaceToSurface,
  CacheToSurface and Planar (lossless) first; AVC420 (H.264) second, on the
  Pi's VideoCore and our own encoder (Apps/Recorder c.swenc) on the
  Pinebook. Channels: display and input first; clipboard and sound next;
  drives, printers and the microphone later.
- Security: off by default; administrators turn it on; NLA and TLS 1.2 or
  later always; administrators and a new group "remote" may sign in, root
  never; an account must have the Windows-sign-in hash turned on (the SMB
  opt-in of FileSharing 5c, widened); addresses limited as VNC's are;
  failures slowed and counted; every connection and sign-in logged.
- Limits: a remote session at 1920 by 1080 costs about 45 MB before the
  person runs anything (FUS 14.1's measured 17 to 20 MB plus the seat's
  picture, the last-sent copy and the protocol process). The FUS session
  limits stand and include remote sessions: 2 on the Pi 3, 4 on the
  Pinebook Pro. Remote screens are capped at 1920 by 1080 on the Pi.
- Size: about nine weeks of one agent, in ten phases (section 10). The
  overnight build order (section 11) gets to "a Windows or FreeRDP client
  signs in to a headless session and works it, in QEMU" if nothing goes
  badly wrong; clipboard, sound and H.264 follow.

---------------------------------------------------------------------------

## 1  What other systems do (research, 11/12/2026)

### 1.1  Windows: Remote Desktop Services

- Every interactive desktop is a session (session 0 holds services only,
  since Vista). The machine's screen and keyboard are the CONSOLE; a remote
  connection is a WinStation of its own. A session is attached to the
  console, to one RDP connection, or to nothing ("disconnected"); it can
  move: a person who connects while their session is on the console takes
  it (the console goes to the lock screen), and signing in at the console
  takes it back (the remote client is told "another connection took over",
  ERRINFO_DISCONNECTED_BY_OTHERCONNECTION, MS-RDPBCGR 2.2.5.1.1).
- Client editions (Windows 10/11 Pro) allow one interactive session at a
  time: a different person connecting asks the console person to agree and
  then signs them out of the screen. Server editions with the RD Session
  Host role allow many at once (licensed by RDS CALs, a Microsoft
  commercial matter, not part of the protocol).
- Who may connect: the "Allow log on through Remote Desktop Services" right,
  given by default to Administrators and the "Remote Desktop Users" group.
- NLA (CredSSP, MS-CSSP) is the default: the client proves the account
  over SPNEGO (Kerberos or NTLM) inside TLS before the server makes a
  session, then delegates the credentials (TSCredentials) so the session
  can sign on without a second prompt.
- Group policy has limits for disconnected and idle sessions (default
  never), and "restrict to a single session per user" (default on).

### 1.2  xrdp (Linux; Apache 2.0)

- xrdp is the RDP front end; sesman starts sessions; each session is an X
  server of its own (xorgxrdp, an Xorg driver module, or Xvnc) with no
  physical screen: the classic headless session. Closing the client leaves
  the session running and the same person's next sign-in reconnects to it;
  sesman.ini has KillDisconnected and DisconnectedTimeLimit (off by
  default).
- No relation to the console's session: you cannot take over the desktop
  on the monitor (that needs a separate screen-sharing tool), and the same
  person signed in at the screen and remotely has two independent desktops,
  which is a known source of trouble (two D-Bus sessions, one PulseAudio).
- Codecs: RemoteFX and, since 0.10, the graphics pipeline with H.264
  (x264 or OpenH264).

### 1.3  GNOME Remote Desktop (GPL-2.0; facts only)

- Two modes. Screen sharing of the person's own session, and since GNOME
  46 "remote login": a system daemon owns port 3389 and, for each new
  client, asks GDM for a HEADLESS login screen; the client is handed to the
  handover daemon inside that headless session. The person signs in at the
  remote login screen; the session is then headless and persistent, and a
  later connection is redirected to it (MS-RDPBCGR Server Redirection with a
  routing token and one-time credentials; GNOME contributed the server side
  of redirection to FreeRDP).
- The price: two credential prompts (a system-wide RDP credential for NLA,
  then the account at the GDM screen), because GNOME has no NT hash for
  accounts. We have one (FileSharing 5c), so we sign straight in.
- Built on FreeRDP's server library; its own encoders (RemoteFX progressive,
  AVC420/444 through the GPU on Linux).

### 1.4  FreeRDP's server side (Apache 2.0)

- libfreerdp (core: X.224, MCS, GCC, capability exchange, fast-path input
  and output, licensing, TLS, NLA/CredSSP with NTLM and Kerberos through
  WinPR's SSPI), libfreerdp-codec (Planar, Interleaved, NSCodec, RemoteFX,
  Progressive, ClearCodec decoder, H.264 through a pluggable subsystem), the
  server channels in channels/*/server (rdpgfx, cliprdr, rdpsnd, audin,
  rdpdr, disp for Display Control, drdynvc), server/proxy and server/shadow.
- The shadow server (server/shadow) shares an existing screen through
  per-platform "subsystems" (X11, Mac, Windows, and from 3.34, December
  2026, a Mutter backend). Its encoder (shadow_encoder.h) holds RemoteFX,
  NSCodec, Planar, Interleaved, H.264 and Progressive contexts. Its
  structure (subsystem gives frames and takes input; client thread encodes)
  is the shape of our RDPSession program, but it shares ONE screen with
  every client: we need a screen per connection, so we use the library
  (freerdp_peer) and write our own server loop with the shadow server as
  the worked example.
- TLS and crypto come from OpenSSL (WinPR can also use mbedTLS for its
  hashes and ciphers, but libfreerdp/crypto/tls.c is OpenSSL's BIO API).
- Licence: Apache License 2.0 (checked: LICENSE at the repository's top),
  the same as the tree. FreeRDP 3.34 added experimental AV1, AV2 and HEVC;
  none of them is used here.

### 1.5  The protocol's own terms

MS-RDPBCGR, MS-RDPEGFX, MS-CSSP, MS-RDPECLIP, MS-RDPEA, MS-RDPEDISP and the
rest are published under the Microsoft Open Specifications Promise, which
covers implementing them. No Microsoft licence or CAL is needed for a
non-Windows server; the server's licensing step sends "valid client"
(STATUS_VALID_CLIENT), as xrdp and FreeRDP do. H.264 carries patent-pool
terms for whoever distributes an encoder; Cast and !Recorder already ship
one, so this adds no new kind of exposure, but it belongs on the release
checklist for review.

### 1.6  What we take

| From | We take |
|---|---|
| Windows | session attached to console, one connection or nothing; take-over both ways with reasons; a "remote users" group; NLA single sign-on; disconnected limits, default never |
| xrdp | headless sessions with no physical screen; reconnect to the disconnected session |
| GNOME | the headless session as a first-class display, the daemon split (privileged broker, unprivileged per-connection worker) |
| FreeRDP | the protocol library and codecs, not the shadow server's single-screen model |

---------------------------------------------------------------------------

## 2  What RiscOS-64 has today (the design stands on)

- Sessions (FUS phases 1 to 4, tfus1): the kernel's login_session on every
  process (OS_Process 25, bit 10 of Start); the Wimp's per-session contexts
  (Desktop/Wimp c.session: visibility, handles, broadcasts, caret, desks,
  cooperative turn, error boxes, task counts); Users' session table
  (h.sesstable, eight sessions), Users_SwitchSession &81E15, signing in
  "beside" (`session_log_on_beside`), Users_LogOff 8 for a session in the
  background; desktop programs per session (KernelLib h.sessionblocks,
  desktopoffer). ONE session is shown (`active`), on the one screen.
- Displays (Doc.Plans.Displays 9): the Wimp composes the canvas; every
  further display is composed into a 32 bpp target sprite of its own, with
  the same blits, from the window buffers, and presented with OS_ScreenMode
  73 (GraphicsV 33 Damage for a display with no scan-out). VNCDisplay is a
  display driver whose only head has no scan-out: the exact shape of a
  remote seat, already working.
- VNCServer (Networking/VNCServer): RFB 3.8 for the console's screen, read
  through OS_ChangedBox and the HVS plane record, input injected on KeyV and
  PointerV as the USB drivers do. It stays what it is: screen sharing of
  the console.
- Users: accounts, groups (`account_in_group`), wheel = administrators,
  sha512-crypt passwords, and an opt-in NT hash in /etc/ntshadow with
  Users_CheckNTLM, which checks an NTLMv2 response and returns the session
  base key without the hash ever leaving the module (FileSharing 5c).
- AcornSSL 2.00 on mbedTLS, with a server side (Bind, Listen, Accept,
  Certificate) of our own.
- Encoders: VideoEncode (Pi VideoCore H.264 by MMAL; RK3399 none yet) and
  Apps/Recorder c.swenc, our own Constrained Baseline H.264 encoder made for
  screens (P_Skip for unchanged macroblocks; four slices on workers; 3.4 ms a
  720p frame on the Pinebook as Cast measured, Casting S.9).
- SSHServer: the pattern for a network service as a module that starts one
  process per connection, with an allow list and AllowGroups.
- Configure: VNCSetup and SSHSetup are the pages to copy (mkres "VNC" and
  "SSH", c.vncsetup, c.sshsetup).

---------------------------------------------------------------------------

## 3  The model: sessions on seats

### 3.1  Words

- Session: as FUS 3.1, unchanged.
- Seat: somewhere a session can be shown and worked: its displays (a canvas
  in OS units), its keyboard, its pointer and its sound output. Seat 0 is
  the console (the machine's displays, USB and Bluetooth input, the
  speaker). Seats 1 to 7 are remote, one for each RDP connection that has
  signed in, each with one virtual display (later several: 6.5). Up to eight
  seats, the same as the session table.
- Attached: a session shown on a seat. Each seat has at most one session
  attached; a seat with none shows the log-in window (seat 0) or does not
  exist (a remote seat exists only while attached).

### 3.2  States of a session (FUS 3.3 extended)

| State | Shown on | Input | Sound | Programs |
|---|---|---|---|---|
| Console | seat 0 | the machine's keyboard and mouse | the machine's speaker | normal |
| Remote | a remote seat | that connection's | that connection's (RDPSND), else muted | normal |
| Background (FUS) | nothing; someone else is on seat 0 | none | muted | FUS 5.6 policy (low priority by default) |
| Disconnected | nothing; its connection has gone | none | muted | as Background |

Background and Disconnected differ only in how the person gets back:
Background through the console's Switch user; Disconnected through either
the console or a new connection. Both are "not attached".

### 3.3  Rules

1. One session per account (FUS 3.4), however it was started. The same
   person at the screen and remotely is ONE desktop, never two (xrdp's
   problem avoided).
2. A session is attached to at most one seat; a seat shows at most one
   session.
3. Remote sessions are never "global" (FUS 14.8: the session that holds the
   machine's variables). They always run with the overlay. A remote person
   never changes Choices$Write, the machine's PreDesk or anything else
   machine-wide by signing in.
4. Nothing remote ever touches seat 0. A remote sign-in when nobody is at
   the machine leaves the log-in window exactly as it was; the FUS rule "the
   first task of a session when none is shown takes the screen" becomes "the
   first task of a session takes the seat it was started for".
5. Moving a session between seats is the only way a remote session reaches
   the screen, and it always needs that person's password at the screen
   (or an administrator's: FUS decision 11), and it always disconnects the
   remote client with a reason.
6. The kernel's console ids and console login session (FUS 3.4) stay seat
   0's. The * prompt and the serial line are seat 0's, whatever is remote.

### 3.4  Sign-in, reconnect and take-over

After NLA has named the account (section 7), RDPServer asks Users to attach
a session to the new seat (Users_AttachSession, section 5.1):

| The account's session | What happens | The other side sees |
|---|---|---|
| none | a new session, signed in beside (FUS 14.8) but HEADLESS: Desktop started with the person's ids, overlay and login session, on the new seat, at the client's size | nothing at the console |
| Disconnected | attached to the new seat; its canvas resized to the client's | nothing |
| Background (someone else at the console) | attached to the new seat | nothing: it was not on the screen |
| Console (the person is at the machine) | the console seat goes to the lock screen (the log-in window, nobody shown), then the session moves to the new seat | the screen shows the lock screen; the log-in window says "andy's desktop moved to 192.168.0.20 at 21:40" |
| Remote, on another connection | moved to the new seat; the old connection is ended with ERRINFO_DISCONNECTED_BY_OTHERCONNECTION | the old client: "Your remote session was ended because another connection was made to it" (the client's own wording) |

At the screen (lock screen, log-in window or Switch user), choosing a person
whose session is Remote asks for their password and says what will happen
(Mock-up 3); then the remote connection is ended with
ERRINFO_DISCONNECTED_BY_OTHERCONNECTION and the session moves to seat 0.
Choosing a Disconnected one is an ordinary FUS switch.

A client that closes its window (or loses the network) leaves its session
Disconnected. Signing out from the remote desktop (Task Manager, Log off)
ends the session (FUS 14.8's session-scoped log-off) and the connection.

Reconnect needs no second password inside the session: NLA has just proved
the account (as Windows does). A session that was locked when it left
(Windows+L in the session, or the lock on leave of FUS 6.7) shows its lock
screen on the remote seat, and the person types the password there.

### 3.5  Moving a session between seats

The session's canvas changes size; for its programs that is a mode change of
their own screen (5.3): Message_ModeChange to the session's tasks only, then
the Wimp moves windows that fell off the canvas (as Displays 2.4 does when a
display goes) and lays the session's icon bar out again. The theme, the
eigen factors and the colour depth do not change (32 bpp everywhere in v1:
seat 0 may be 16 or 8 bpp under Classic; a session moving from a 32 bpp
remote seat to an 8 bpp console gets the console's mode as any program does
at a mode change today).

---------------------------------------------------------------------------

## 4  Kernel and VDU: what becomes per seat

### 4.1  Input

Today input is one stream: KeyV and PointerV feed one keyboard buffer, one
key-state table (OS_Byte 121, INKEY negative), one mouse buffer (Kernel
c.mousebuf), one Escape condition. VNCServer injects into it as a USB
keyboard does, which is right for screen sharing and wrong for a second
person.

Design:

- A seat number on every input event. Devices on KeyV and PointerV are seat
  0, unchanged. A new kernel call, OS_Seat (provisional number, Doc.Plans.
  Allocations) reason 2 "Input", takes a seat (1 to 7) and the same event
  KeyV or PointerV would carry (key up/down with the low-level key number,
  a character for the buffer, pointer position absolute, buttons, wheel);
  only the module that owns the seat (RDPServer, by its seat token) may
  call it.
- Per seat: the keyboard buffer, the key-state table, the mouse buffer and
  position, the Escape condition and Escape key, the modifier and lock
  states.
- Readers resolve the CALLER'S seat: the calling task's login session, then
  the seat it is attached to (0 when not attached, so a background task
  reads seat 0 as today and gets nothing useful, as now). OS_ReadC,
  OS_Byte 121, 122, 129 (INKEY), 15, 21, OS_Mouse, OS_Word 21's pointer
  position, OS_Pointer: each takes the caller's seat. The Wimp reads a named
  seat (OS_Seat 3, ReadInput, privileged), since it serves every seat.
- KeyV and PointerV claimants (the Wimp's watchdog, the Wayland keyboard,
  hot keys) see seat 0's events as now; a claimant that wants remote events
  registers for OS_Seat's events (a service call per event would be too
  slow: a small event ring per seat, read by the Wimp).
- Escape: an Escape typed in a remote session's TaskWindow is that seat's
  and reaches that session's foreground program only (Escape and *Kill keep
  RISC OS behaviour: signals-are-linux-shaped).

### 4.2  "The screen": mode, palette, pointer

Programs ask about the screen when they are not redrawing (centring a
window, sizing a full-screen one, reading XWindLimit, OS_ScreenMode 1, VDU
variables with -1). The VDU already keeps the OUTPUT per thread (Video/
Render/VDU c.output: where a redirected thread draws); the screen itself is
one.

- The VDU keeps a screen description per seat: mode (size, eigen factors,
  32 bpp), palette (the standard one for 32 bpp), the graphics and text
  windows as a fresh mode gives them. Seat 0's is today's, unchanged.
- OS_ReadModeVariable -1, OS_ReadVduVariables, OS_ScreenMode 1 and 2 (read
  current mode, enumerate) and OS_ReadPalette answer for the caller's seat
  (4.1's rule), except while the thread's output is redirected (then the
  sprite's, as now).
- OS_ScreenMode 0 (set mode) and Wimp_SetMode from a task of a remote seat
  ask that seat for the size: RDPServer passes it to the client (MS-RDPEDISP
  is client-driven, so the server cannot force it; v1 refuses sizes other
  than the client's with a polite error and keeps the mode, logged).
- A program that writes the screen directly (ScreenStart) from a remote
  session: it has no screen memory of its own. v1 treats it as FUS 4.6
  treats a background one (stopped while its session is remote, with a
  notice); listed in the risks.
- Pointer: per seat shape (OS_Word 21 / OS_SpriteOp 36 set the caller's
  seat's shape), position and visibility. Seat 0's goes to GraphicsV 5 as
  now; a remote seat's shape goes to its client as a pointer update
  (MS-RDPBCGR 2.2.9.1.1.4, the client draws it locally, no latency).
- Hourglass: per seat; on a remote seat it is drawn as a pointer shape
  sent to the client (Hourglass sprites at 32 bpp). v1 may ignore hourglass
  calls from remote seats (FUS 14.7 already filters background ones) if
  that is the order of work; 11 says so.

### 4.3  Text output outside windows

The command window (Wimp c.command, FUS 14.7 open issue) must be per
session before any remote seat is real, or a remote program's VDU 4 text
opens on the console. Per session, shown on its seat.

---------------------------------------------------------------------------

## 5  The Wimp and Users

### 5.1  Users

- Session table entries gain: the seat (0, 1 to 7, or none), whether the
  session was started headless, the remote address and client name, and
  when it was last attached.
- Users_AttachSession (new SWI, &81E16 provisional; privileged callers
  only, RDPServer): R0 the seat, R1 the account name (already proved by
  NLA: R2 is the proof token Users gave at Users_CheckNTLM, so no other
  module can attach someone without their credentials), R3 width, R4 height
  -> R0 the session, R1 what happened (new, reconnected, taken from the
  console, taken from another seat). Does section 3.4's table.
- Users_DetachSession (&81E17): the connection has gone; the session goes
  Disconnected (lock on leave as FUS 6.7 when the person chose it).
- Users_SwitchSession at the console learns the Remote case (3.4, Mock-up
  3): password, then RDPServer is asked (Service_UserSessionSeat, new) to
  end that connection, then the session moves to seat 0.
- Users_Enumerate's sessions (FUS 14.8, bit 30) add the seat, the state and
  the remote address; the lock screen, the Task Manager and the Users and
  RDP server pages read them.
- Service_UserSessionSwitched stays seat 0's; a new
  Service_UserSessionSeat (R2 session, R3 seat now, R4 seat before) is sent
  at every attach, detach and move.
- `session_log_on_beside` gains a headless variant: no console ids change,
  no screen change, the Desktop started for the seat (OS_Process Start bit
  10 for the session, and the seat comes from the session table).
- Disconnected limit (setting on the page; default never) and the FUS
  session maximum are enforced here. A refused sign-in for lack of room or
  memory tells the client why (a server-side message box is not possible
  before the session exists, so the connection is ended with
  ERRINFO_LOGON_FAILED_OTHER, and the reason is logged and shown on the
  page's Status line).

### 5.2  The Wimp: from "the active session" to "each seat's session"

FUS 14.3 sorted the Wimp's state into session, machine and active. The
"active" class is what changes: with two seats live, each is "active" for
its own seat. `active` (c.session) becomes `seat_session[8]`, and every
"active" item moves into a per-seat record, `wimp_seat_t`:

| State (FUS 14.3) | Now |
|---|---|
| Menu tree, dialogue, chain (c.menu, c.effects) | per seat |
| Drags of every kind (c.input) | per seat |
| Pointer: last window, buttons, hover, shape, pending click (c.input, c.frame) | per seat |
| Keyboard claim, group, owner, Escape (c.keys) | per seat |
| Wayland key and pointer focus, grab (c.surface) | per seat |
| Alt-Tab panel, overview, hot corner (c.switch, c.motion) | per seat |
| Watchdog (Alt-Break) | seat 0 only (it is the console's escape hatch); a remote seat's Ctrl-Alt-End equivalent is not offered in v1 |
| Screen lock (c.screenlock: locked, holder) | per seat: each seat locks on its own; the lock screen task for a remote seat is a session-0 task bound to that seat |
| Error boxes (c.errorbox) | shown on the seat of the caller's session; held while it is attached nowhere |
| Caret (session, FUS) | unchanged: per session |
| Icon bar | one icon bar window PER SESSION (not one window with absent icons, FUS 14.7), because two bars are on two screens of different widths at once |
| Damage, composite, planes, pages, vblank worker | seat 0 as now; each remote seat composes its session's windows into its own target (5.3) on its own clock, CPU only, no planes |

Visibility (`wimp_session_allows`) becomes "the window's session is
attached to the seat being composed or hit-tested", with the session-0
windows (icon bar of that session, menus of that seat, lock screen of that
seat) carrying a seat tag. Handles stay global with FUS's checks.

This is the largest single change (FUS 14.3 counted 75 uses of the caret,
53 stack walks; the menu and drag code is the input path's heart). It goes
item by item with the leak test extended to two LIVE seats: everything FUS
checks between sessions, plus "a menu open on seat 1 never takes seat 0's
clicks", "a drag on seat 0 continues while seat 1 types", and so on.

### 5.3  Composing a remote seat

- A remote seat has one display (v1), driven by RDPServer as a display
  driver with no scan-out, exactly VNCDisplay's shape (Displays 3.4, 9.7):
  GraphicsV 8 NeedsDamage, no VSync, 32 bpp, a framestore of its own; but
  it is NOT part of seat 0's canvas: OS_ScreenMode 64 registers it with a
  seat number, and the Wimp gives it a canvas of its own (origin 0,0, the
  session's).
- The Wimp composes the seat's session into the driver's framestore
  directly (one copy, not target plus framestore), clipped to the seat's
  damage, from the same window buffers with the same blits as a further
  display (c.displays), and calls GraphicsV 33 with the rectangles. The
  driver signals "ready" (Displays 3.4's reason 1) when the encoder has
  taken the frame, which paces composition to what the link can carry:
  damage accumulates while the client is slow, and a slow client never
  holds up seat 0.
- No HVS planes and no GPU compositor on a remote seat (Compositor 5.3:
  planes are an acceleration for scan-out hardware only). The Pinebook's
  GPU path (GPUCompositor) stays seat 0's.
- Wayland frame callbacks for a remote seat's surfaces are sent when that
  seat composes, so Linux apps run at the remote frame rate, and not at all
  while Disconnected (FUS 5.6).
- Window buffers: the seat's framestore is in RDPServer's own memory, not
  the Wimp's 96 MB area. The session's own window buffers are in the area,
  as every session's are (section 8).

### 5.4  Desktop programs, Linux apps and sound

- Desktop programs: FUS phase 4's per-session blocks already do this; the
  one new rule is the fallback "a machine program's request goes to the
  session shown" (desktopoffer_route_session, Notify, Filer commands from
  machine tasks): with several seats that means seat 0's session, and each
  such fallback is listed and checked in phase R2 (section 10).
- Linux apps: FUS phase 5 (one WaylandServer per session) is a
  prerequisite for Linux apps in remote sessions; until it lands, Linux
  apps started in a remote session would appear in session 0's server
  (FUS 14.7) and must be refused there with a message.
- Sound: SoundStream (FUS 5.5) tags streams with the session; a session on
  a remote seat has its streams mixed by SoundStream into a 48 kHz 16-bit
  stereo ring per seat (its own small mixer, the same volume code), which
  RDPSession sends on RDPSND; never to the machine's speaker. Old RISC OS
  sound (SharedSound handlers, Sound_* voices) from translated programs in
  a remote session is muted in v1 (one hardware mixer), and says so in the
  limits.
- Clipboard: RISC OS's clipboard is ClaimEntity per session (FUS 5.2); the
  CLIPRDR channel is a session-0 helper task bound to the session (it
  claims the clipboard when the client's changes and answers DataRequest
  from it, and the other way round). Text (UTF-8 to CF_UNICODETEXT through
  the Latin-1 / UTF-8 rules the desktop already uses) and images (sprite to
  CF_DIB) in v1; files later with drives.

---------------------------------------------------------------------------

## 6  The protocol

### 6.1  FreeRDP port or our own

| | FreeRDP 3 port | Our own |
|---|---|---|
| Correctness against mstsc, Windows App (macOS, iOS, Android), Remmina | the library GNOME, xrdp's tests and Remmina all use; years of interop | we would rediscover every quirk; MS-RDPBCGR alone is 500 pages |
| NLA/CredSSP | done (CredSSP v6 with the nonce, CVE-2018-0886's fix), NTLM through WinPR; we hook the server's NTLM check to Users_CheckNTLM | ASN.1 TSRequest, SPNEGO, NTLM sealing: a security component to write and audit |
| Codecs | Planar, Interleaved, Progressive RemoteFX encoders included; H.264 through a subsystem we can point at VideoEncode/swenc | each to write |
| Size and rules | WinPR is a large Windows API layer, uses pthreads and OpenSSL: allowed in a PORT (native-apps-use-native-threads: POSIX is for ports), so it must be a program, not a module | our C, module or program |
| Reuse | the same port gives !Remote its RDP client (RemoteDesktop 7) | none |
| Licence | Apache 2.0 | ours, Apache 2.0 |

Recommendation (decision 2, taken): port FreeRDP 3 as a library in
Sources/Ports (static, CLib), and build RDPSession, our program on it.
RDPServer, the module, holds no protocol code.

TLS: FreeRDP's tls.c uses OpenSSL's BIO. Two choices: build the OpenSSL port
already in Sources/Ports/recipes/openssl into RDPSession, or give tls.c a BIO
on AcornSSL's server side (AcornSSL_CreateSession on the accepted socket,
the certificate and key from the RDP server's store). Recommendation
(decision 3, taken): AcornSSL, so there is one TLS stack and one
certificate store in the system (tls-is-acornssl); if the BIO work goes
badly in the first night, OpenSSL is the fallback and the decision is
reported, not hidden. CredSSP needs the server's public key (pubKeyAuth):
read it from our own certificate, which RDPServer made.

### 6.2  The pieces

```
  client --TCP 3389--> RDPServer (module, root's)
                          | accept, allow-list, rate limit
                          v
                       RDPSession (process per connection, uid _rdp, no session yet)
                          | X.224/MCS/GCC, TLS (AcornSSL), NLA:
                          |   NTLM -> Users_CheckNTLM (via RDPServer) -> account, proof
                          | RDPServer_Attach(proof, size) -> Users_AttachSession -> seat N
                          v
       Wimp composes session S into seat N's framestore (RDPServer as its display driver)
       RDPSession: RDPServer_Frame(seat) -> damaged rectangles -> encode -> send
       client input -> RDPServer_Input(seat) -> OS_Seat 2 -> kernel per-seat input -> Wimp
       sound: SoundStream seat ring -> RDPSND;  clipboard: CLIPRDR <-> session helper task
```

- RDPServer (Sources/Networking/RDPServer, module): *RDPServer commands as
  *VNCServer's (Start [port], Stop, Status, Allow, Deny, Boot, Kill
  <session>, Certificate New/Import); SWIs for RDPSession (Attach, Frame,
  Input, Sound, Detach) and for the page (Status, Sessions); the seat
  display driver; the listener (accept in the module, then the socket handed
  to a new RDPSession process, as SSHServer hands to dropbear); the
  certificate store (/etc/rdp, root 0600).
- RDPSession (static ELF in the module's resources or !Boot.Resources;
  started by RDPServer as uid _rdp, a system account with no home and no
  login, never root): one connection's protocol, codecs and channels. Its
  frames come by RDPServer_Frame, a copy of the damaged rectangles into its
  own buffer (the seat's framestore is the module's; a 1080p full frame is
  8 MB of memcpy, the usual damage a few kilobytes). A crash or exploit in
  protocol code is a process of an unprivileged account with one seat, not
  the kernel.

### 6.3  Codecs, by cost

| Codec | What | Client support | Cost on our CPUs | Plan |
|---|---|---|---|---|
| GFX SolidFill, SurfaceToSurface, CacheToSurface | fills, moves (scrolls, window drags), a tile cache | every GFX client (Windows 8.1+ mstsc, Windows App, FreeRDP, Remmina) | almost nothing; the Wimp knows its block copies (c.redraw) and can report them as moves | phase R5 |
| GFX Planar | lossless RLE planes (MS-RDPEGDI 2.2.2.5.1) | every GFX client | cheap, linear in changed pixels; text stays exact | phase R5, the default |
| Bitmap updates (Interleaved/Planar outside GFX) | the pre-GFX path | every client, rdesktop included | as Planar, more bandwidth | phase R5, fallback only |
| GFX AVC420 (H.264 4:2:0) | regions of video-like change | Windows 10+, Windows App, FreeRDP with H.264 | Pi: VideoCore encoder, about 1080p30 for the machine, shared with Cast and !Recorder, so ONE remote seat at a time; Pinebook: c.swenc, 3.4 ms a 720p frame measured (Casting S.9); four slices | phase R8, chosen per region (video, Linux games, Chromium video) with Planar for the rest, as Windows does ("mixed mode") |
| Progressive RemoteFX | wavelet, refines | GFX clients | heavier than Planar on A53s | not planned |
| AVC444 | two AVC420 streams | Windows 10+ | double H.264 | not planned |
| NSCodec, RemoteFX (non-GFX) | older | older | moderate | not planned |

Colour: AVC420 smears coloured text; the region choice keeps text in Planar.
Constrained Baseline (swenc, VideoCore) is a subset of the Main/High that
MS-RDPEGFX's AVC420 decoders accept.

### 6.4  Channels, in phases

| Phase | Channel | Spec | Notes |
|---|---|---|---|
| R5 | display (GFX, bitmap), input (fast-path keyboard scancodes and Unicode, mouse, wheel, horizontal wheel), pointer shapes | MS-RDPBCGR, MS-RDPEGFX | scancodes to low-level key numbers by the same tables as VNCServer's c.input (UK keyboard; the client's layout id logged); Unicode events typed as characters |
| R5 | Display Control (resize) | MS-RDPEDISP | the client's window resized: the seat's size changes; a mode change for that session (3.5) |
| R7 | clipboard | MS-RDPECLIP | text and images; per session (5.4) |
| R7 | sound out | MS-RDPEA (RDPSND) | from SoundStream's seat ring; PCM in v1, no AAC |
| R9 | drives | MS-RDPEFS (RDPDR) | a filing system, RDPFS, whose discs are only the session's (the client's C: as RDPFS::C.$, visible and usable only by that session's uid); off by default |
| R9 | microphone | MS-RDPEAI (AUDIN) | into AudioInput as the session's microphone |
| R9+ | printers | MS-RDPEPC | through the Printing plan's network path; later |
| R9+ | several monitors | MS-RDPBCGR monitor layout, MS-RDPEDISP | the session's canvas with several displays: Displays plan's canvas, the seat with up to four virtual displays |
| not planned | USB redirection, smart cards, camera | | |

---------------------------------------------------------------------------

## 7  Security

| Topic | Design |
|---|---|
| Off by default | the server does not listen until an administrator turns it on (page or *RDPServer Start); "Start at boot" written as VNC's is (the machine's PreDesk, by the module as root) |
| Who | administrators (wheel) and members of a new system group "remote" (the "Remote Desktop Users" of Windows); the page can narrow it to administrators only; root can never sign in remotely; the account must also have its Windows sign-in hash (FileSharing 5c's opt-in, relabelled "Allow sign-in from Windows: file sharing and remote desktop"), since NLA's NTLM needs it |
| Where from | the VNC page's Any address / Only these (up to eight a.b.c.d/bits), applied at accept before any protocol; the Firewall page shows port 3389 as the RDP server's |
| NLA required | CredSSP over TLS; connections that offer only Standard RDP Security or TLS without NLA are refused (PROTOCOL_HYBRID or PROTOCOL_HYBRID_EX only; no RDP Security, ever: its RC4 is broken); CredSSP v6 (the nonce) required by default |
| TLS | 1.2 and 1.3, AcornSSL's AEAD suites only |
| Certificate | made by the machine at the first turn-on: RSA 3072 (the widest client support), two years, the machine's name as the subject and in subjectAltName; the page shows its SHA-256 fingerprint to compare with the client's first prompt; "New certificate..." and "Import..." (a PEM certificate and key, for an organisation's own CA); stored in /etc/rdp, root 0600, read only by RDPServer |
| Credentials | NTLMv2 checked by Users_CheckNTLM; the NT hash never leaves Users; the delegated TSCredentials password is not needed for the session (Users already knows the account) and is wiped at once; Kerberos not offered |
| Slowing and lock-out | Users' 2 s after a failure (caller waits) plus RDPServer counting: 5 failures from one address in 10 minutes blocks that address for 15 minutes; 10 failures for one account in 10 minutes pauses REMOTE sign-in for that account for 15 minutes (never the console's, so nobody can lock a person out of their own machine from the network); both logged and shown on the page's Status |
| Sessions apart | FUS 5 and 7 hold: per-session windows, broadcasts, clipboard, notices, scrap, WaylandServer, sound; a remote seat's input never enters seat 0's stream (4.1), so local programs never see remote keys and the other way round |
| Linux apps | FUS phase 5 (WaylandServer per session) and phase 7 (raw HID and evdev blocked for sessions not on seat 0) are RELEASE CONDITIONS for remote sessions: a remote person's Linux program must not read the machine's keyboard |
| Privacy of the screen | the console's pixels never go to an RDP client (unlike VNC, which shares the console on purpose); the lock screen of seat 0 is composed alone as LockScreen 2 says |
| Logging | every accept (address), refusal (allow list, rate limit), NLA result (account, address), attach (new, reconnect, take-over), detach, codec chosen, resize and disconnect reason: a line in the system log and the serial line (boot-shows-everything); the page's Status shows the last refusal |
| Shut down and sign out | remote sessions count as "other people signed in" for FUS 6.6's shutdown warning; a remote non-administrator cannot shut the machine down; an administrator's Sign out... on the page sends Message_Quit first (FUS 14.9) |
| Trust boundary | as FUS 7: privacy between people, not a boundary against hostile local code (a program can still enter modules). The NEW exposure is the network: the protocol process is unprivileged and the module's SWIs check the seat token of the caller |

---------------------------------------------------------------------------

## 8  Limits

Measured (FUS 14.1, QEMU, 10/12/2026): an idle session's desktop tasks 4.2
to 5.2 MB, private ranges 6.3 to 6.8 MB, one Pinboard backdrop 3.2 MB at
1024 by 768 and 8.3 MB at 1920 by 1080: 12 to 15 MB at 1024 by 768, 17 to 20
MB at 1080p. Not measured yet (phase R0 and R5 record them): the rest of
this table comes from formulas in the code.

| Per remote session | 1280 by 800 | 1920 by 1080 | Source |
|---|---|---|---|
| The session's desktop (FUS 14.1) | 14 MB | 19 MB | measured, interpolated |
| Seat framestore (4 bytes a pixel) | 4.1 MB | 8.3 MB | formula |
| RDPSession's last-sent copy (for Planar's tile compare) | 4.1 MB | 8.3 MB | formula |
| RDPSession code and heap (FreeRDP, AcornSSL handle, buffers) | about 8 MB | about 8 MB | estimate, to measure |
| H.264 (swenc: last frame RGBA, reference and current YUV) | 7.2 MB | 14.5 MB | formula from c.swenc's struct, only while AVC420 is on |
| Total, Planar | about 30 MB | about 44 MB | |
| Total, with H.264 | about 37 MB | about 58 MB | |

Then what the person runs (Chromium 300 MB and more, LibreOffice 200 MB:
app-starts-are-cache-bound).

| Board | RAM | Sessions in all (FUS, unchanged) | Remote screens | Notes |
|---|---|---|---|---|
| Pi 3B/3B+ | 1 GB, no zram | 2 (e.g. one at the screen and one remote, or two remote with nobody at the screen) | up to 1920 by 1080; H.264 for one seat at a time (the VideoCore engine is shared with Cast and !Recorder) | two people each with a browser will not fit; the refusal rule of FUS 8 (25 per cent free after the baseline) applies to remote sign-ins too |
| Pinebook Pro | 4 GB, zram | 4 | up to 2560 by 1600 | the Wimp's Window buffers cap (96 MB, c.buffers AREA_MAX) must rise to 256 MB on machines of 4 GB and more before four sessions at 1080p (FUS 14.1: four backdrops are 33 MB before a window opens) |

CPU: the targets (to measure in R5 and R8, not promised): typing echo under
50 ms on a LAN; a window dragged at 1080p at 20 frames a second or better on
the Pinebook with Planar and SurfaceToSurface, 10 or better on the Pi; video
in a window by AVC420 at 720p30 on both. A remote seat that falls behind
sends fewer, larger updates (5.3); it never slows seat 0.

---------------------------------------------------------------------------

## 9  The user interface

### 9.1  Configure: RDP server (Mock-up 1, Classic 1)

A new page, !RDPSetup, ConfigText "RDP server", listed beside "VNC server"
and "SSH server", built as !VNCSetup is (mkres page "RDP" on the same Page
class, c.rdpsetup modelled on c.vncsetup, Messages with the same Help
numbering style). One layout for Classic and Paper (one-layout-both-themes):
uikit makes the Paper cards. Administrators only; others see it shaded with
the line saying why, as VNC's.

| Group | Rows (as VNC's page) |
|---|---|
| Server | On, Start at boot; Port (3389, adjusters); Status ("Listening on port 3389. TLS and Network Level Authentication required." or the last refusal); a line with the sessions count and the machine's maximum |
| Access | Who: "Administrators and members of "remote"" / "Administrators only" (radios, ESG); a note naming the members and pointing to the Users page; From: Any address / Only these; Addresses; the a.b.c.d/bits note |
| Certificate | In use (made or imported, key type, valid until); SHA-256 fingerprint; "Compare this with..." note; New certificate..., Import... |
| Sessions | a list: Person, From, State (Connected, Disconnected), Screen, Since; "End disconnected sessions after" pop-up (Never, 1 hour, 8 hours, 1 day, 1 week); Disconnect, Sign out... (asks, naming the data loss, as FUS's Sign out...) |
| Buttons | Default, Cancel, Set (the default) |

Search words: "rdp remote desktop windows terminal server".

### 9.2  Users page

- The account's "Allow sign-in from Windows: file sharing and remote
  desktop" (FileSharing 5c's tick, relabelled), and membership of "remote"
  as a tick "May sign in with remote desktop" on the account (it edits the
  group, as the administrator tick edits wheel).
- FUS's "Signed in now" group gains a "Where" column: "This screen",
  "Remote: 192.168.0.20", "Disconnected".

### 9.3  Lock screen and log-in window (Mock-up 2, Mock-up 3, Classic 2)

The people list says where each session is: "Signed in at this screen",
"In use from 192.168.0.20", "Remote, disconnected at 18:40". Choosing one in
use remotely shows Mock-up 3's prompt ("This desktop is in use from ...
Signing in here moves it to this screen and disconnects that computer";
button "Move it here"). Classic: the Accounts menu marks "(remote)" and
"(disconnected)", and the window's line says what will happen. After a
take-over from the network, seat 0's log-in window says whose desktop moved
where and when.

### 9.4  Task Manager

- Switch user's submenu (FUS 6.1) shows "remote" or "disconnected" beside a
  person (Mock-up 4).
- The task display is the caller's session's, as FUS made it; nothing
  changes there. In a remote session, Log off ends the session and the
  connection; "Disconnect" is added above Log off in a remote session's
  menu (leave the session running, as Windows' Disconnect).
- Shutdown in a remote session is shaded for non-administrators (FUS 6.6);
  for an administrator it warns about everyone, including the people at
  the screen.

### 9.5  Notices

The person at the screen is not told about other people's remote sessions
(privacy). The person whose session moved is told, on arrival: "Your desktop
was moved here from this machine's screen at 21:40" or "... from
192.168.0.20".

### 9.6  Mock-ups

Doc/Plans/RDPServerMockups, made by rdp_mockup.py (Paper from
Theme-design-0412/mockup.py with the focused title grey #F6F6F8, Andy
10/12/2026; Classic from fus_mockup.py's 5.30 drawer, to check against a
board screenshot before building). Invented people and addresses.

| File | Shows |
|---|---|
| paper-1-rdp-server-page.png | the RDP server page: Server, Access, Certificate, Sessions |
| paper-2-lock-remote.png | the lock screen with a session in use remotely and a disconnected one |
| paper-3-take-over.png | the password prompt that moves a remote session to the screen |
| paper-4-switch-menu.png | Switch user with remote and disconnected people |
| classic-1-rdp-server-page.png | the page in the 5.30 look |
| classic-2-lock.png | the log-in window as lock screen, accounts menu with remote states |

---------------------------------------------------------------------------

## 10  Phases and tests

QEMU first (Andy 09/12: QEMU is the fast rig for non-hardware work; FUS
decision 13), then both boards by TryBoot (never installed without Andy's
word). Clients: FreeRDP 3 (xfreerdp / sdl-freerdp) on the build host
against QEMU's forwarded port, scripted, with /log-level:debug and its own
screenshots; Remmina; then Andy's Windows App (macOS) or mstsc for the real
proof. Sizes as FUS 10: S 1 to 2 agent-days, M 3 to 5, L 6 to 10.

| Phase | Work | Size | Tests |
|---|---|---|---|
| R0 | Audits: every reader of input (4.1), of "the screen" (4.2), every "session shown" fallback (5.4); FreeRDP 3 configured for CLib (what WinPR needs) | S | lists in this document; the port's configure log |
| R1 | Kernel and VDU seats: OS_Seat (table, Input, ReadInput), per-seat keyboard buffer, key state, mouse, Escape; per-seat screen description; readers by caller's seat | L | host tests on the input buffers; kernel self-test "seat 1's keys never reach seat 0's buffer, INKEY reads the caller's seat, mode variables per seat" (run twice: self-tests-run-twice); QEMU *SelfTest against the baseline |
| R2 | Wimp seats: `wimp_seat_t` (5.2 table), icon bar per session, per-seat lock, error boxes by seat, compose into a seat driver's framestore; the command window per session | L | leak test extended with two live seats (every FUS case plus menus, drags, keys, pointer, lock per seat); QEMU with a TEST seat driver (VNCDisplay built as a seat: *RDPServer TestSeat) |
| R3 | Users: AttachSession, DetachSession, headless log-on beside, take-over both ways, Service_UserSessionSeat, Enumerate's seats, disconnected limit | M | Users host test (sesstable cases for seats: attach new, reconnect, take from console, take from seat); QEMU: sign sam in headless on the test seat while the console is at the log-in window, look at it through VNC, move it to the console and back |
| R4 | FreeRDP 3 port: WinPR, libfreerdp core, codecs, server channels; AcornSSL BIO; NTLM server check hooked to Users_CheckNTLM | L | the port's own unit tests that run on the host; a static sample server (server/Sample) in QEMU answering xfreerdp from the host |
| R5 | RDPServer module and RDPSession: listener, allow list, rate limit, certificate made, NLA, attach, GFX SolidFill/SurfaceToSurface/CacheToSurface/Planar, bitmap fallback, input, pointer shapes, Display Control resize, disconnect and reconnect | L | QEMU: xfreerdp signs in with NLA as sam while nobody is at the console: sam's desktop, a Filer window, typing in Edit, a drag, a resize; wrong password slowed and counted; a second connection as sam takes over the first with the right reason; the log lines; screenshots from the client compared with the seat's framestore pixel for pixel |
| R6 | !RDPSetup page; Users page ticks; lock screen, log-in window and Task Manager changes; notices | M | built from the mock-ups, screenshots in Paper and Classic beside VNC server's page and measured (native-apps-match-configure-look); every control driven in QEMU (drive-the-ui-before-handing-it-over) |
| R7 | Clipboard (text, images), sound out (SoundStream seat ring, RDPSND) | M | text both ways between xfreerdp and Edit; a sprite to the client; a sound played in the remote session heard on the host and NOT on the machine's speaker |
| R8 | AVC420 regions (VideoEncode on the Pi, c.swenc on the Pinebook), several monitors | M | a video window decoded by xfreerdp with H.264; measured CPU and frame rates on both boards; two monitors on the client give the session a two-display canvas |
| R9 | Drives (RDPFS), microphone (AUDIN), then printers | M each | the client's folder opened in the session's Filer and refused to another session's uid; a recording from the client's microphone |
| R10 | Boards and hardening: both boards by TryBoot, 24-hour soak with one console and one remote session on the Pi and three remote on the Pinebook, memory trend, FreeRDP's fuzzers run on the host against our server code paths | M | soak logs, *SelfTest twice on each board against the installed kernel's count, Andy at a real Windows client |

Order matters: R1 and R2 before anything reaches the network, as FUS's 1 and
2 came before 3. FUS phase 5 (WaylandServer per session) and phase 7 (raw
input blocked) are needed before remote sessions are released to people,
not before R5 runs.

Total: about 45 agent-days (nine weeks of one agent), of which R1, R2, R4
and R5 are the critical path.

---------------------------------------------------------------------------

## 11  Overnight build order (11 to 12/12/2026)

Andy asked for this built by 08:00. Honestly: nine weeks of work is not one
night. What a night can reach, with agents working in parallel where the
pieces do not touch, is R0 to R5 in QEMU with Planar only, if nothing goes
badly wrong; the page (R6) can be built in parallel since its interface is
fixed here. One display/Wimp agent at a time (design-before-display-work).

| Track | Agent | Hours | Delivers by 08:00 | Depends on |
|---|---|---|---|---|
| A | trdp-port | 0 to 6 | R4: FreeRDP 3 static on CLib, AcornSSL BIO, NTLM hook, sample server answering xfreerdp in QEMU | nothing (Sources/Ports only) |
| B | trdp-seat | 0 to 5 | R1: OS_Seat, per-seat input and screen description, kernel self-test | nothing (Kernel, Video/Render/VDU) |
| C | trdp-page | 0 to 3 | R6's page (!RDPSetup) against *RDPServer's commands as specified in 6.2, mock-up compared; lock screen and Task Manager strings | nothing (Configure only); talks to a stub until D lands |
| D | trdp-wimp | 2 to 8 | R2 for the items needed to show and work one remote seat: compose into a seat framestore, per-seat menus/drags/pointer/keys, icon bar per session, leak test cases | B's OS_Seat header (agreed in this document) |
| E | trdp-users | 1 to 5 | R3: AttachSession and the headless log-on, take-over both ways, host tests | FUS phase 3/4 (on tfus1) |
| F | trdp-server | 5 to 8 | R5's module and RDPSession on A's library: listener, NLA, attach, Planar, input; xfreerdp into a headless session in QEMU | A, B, D, E |

Coordinator: merge B, E, then D, then A and F on tfus1 (one tree), clean
build and every suite (run-every-test-after-shared-changes), QEMU
end-to-end, screenshots for Andy. Boards only by TryBoot and only if a board
is free. Stop condition for the morning: whatever is proved is reported
with its screenshot; nothing is called done that was not seen working
(modern-ui-design-first). Clipboard, sound, H.264, drives and the boards'
soak (R7 to R10) are the following days.

---------------------------------------------------------------------------

## 12  Decisions (taken as recommended on 11/12/2026, for Andy to confirm)

1. Model: remote sessions are FUS sessions shown on seats; one session per
   account across the screen and the network; take-over both ways (3.4).
   TAKEN.
2. Protocol: port FreeRDP 3 (Apache 2.0) as a library, RDPSession program
   per connection, our own RDPServer module; no own RDP implementation.
   TAKEN.
3. TLS through AcornSSL (a BIO for FreeRDP), OpenSSL only as a fallback if
   the BIO fails, reported. TAKEN.
4. NLA always; no RDP Security, no TLS-only. Single sign-on with the
   account's NT hash (FileSharing 5c's opt-in widened to remote desktop).
   TAKEN.
5. Who: administrators and a new group "remote"; option "administrators
   only"; root never. TAKEN.
6. Codecs: GFX Planar with fills, moves and cache first; AVC420 per region
   second (VideoCore on the Pi for one seat at a time, c.swenc on the
   Pinebook); no Progressive, AVC444, NSCodec. TAKEN.
7. Channels: display, input, pointer, resize first; clipboard and sound
   next; drives (off by default), microphone, printers, several monitors
   later; no USB, smart card or camera redirection. TAKEN.
8. Limits: FUS's session maximums include remote sessions (2 on the Pi, 4
   on the Pinebook); remote screens up to 1920 by 1080 on the Pi; Window
   buffers cap raised to 256 MB on 4 GB machines. TAKEN.
9. Disconnected sessions kept until signed out by default ("Never", as
   Windows), with 1 hour to 1 week on the page. TAKEN.
10. Reconnect: NLA counts as the password; a session locked when it left
    shows its lock screen. TAKEN.
11. Taking a session to the screen needs that person's (or an
    administrator's) password and always disconnects the remote client
    with the reason; connecting from the network to a session on the screen
    locks the screen. No "ask the person at the screen" dialogue (that is
    Windows client's single-session rule; we have several sessions). TAKEN.
12. The page is "RDP server" (!RDPSetup), on a par with VNC server and SSH
    server, with VNC server's layout (Andy's word, 11/12/2026). VNC stays
    screen sharing of the console and is not changed. TAKEN (Andy's).
13. Old RISC OS sound from translated programs in a remote session is
    muted in v1; SoundStream programs' sound goes to the client. TAKEN.
14. Programs that write the screen directly are stopped while their session
    is remote, with a notice (as FUS 4.6 for background). TAKEN.
15. Remote sessions never take the machine's variables (never "global").
    TAKEN.
16. Lock-out: 5 failures per address in 10 minutes blocks the address 15
    minutes; 10 per account pauses remote sign-in for it 15 minutes; never
    the console's. TAKEN.

---------------------------------------------------------------------------

## 13  Risks

1. The Wimp's "active" state made per seat (5.2) is the biggest and most
   delicate change: menus, drags and the keyboard are the input path's
   heart, and two live seats find every place that still assumes one. The
   extended leak test is the guard; FUS's session work removed the easy
   half.
2. Input and "the screen" per caller's seat (4.1, 4.2) touch the kernel's
   hottest readers and every program that reads the mode; a missed reader
   gives a remote program seat 0's size or keys. R0's audit is the guard.
3. The FreeRDP port: WinPR is large and Windows-shaped; threads, sockets,
   timers and the AcornSSL BIO must all work on CLib. If the BIO fails, the
   OpenSSL fallback adds a second TLS stack.
4. NLA depends on the NT hash, which only exists for accounts that ticked
   it after FileSharing 5c; every existing account needs its password typed
   once more. Explained on the Users page and the RDP server page.
5. Memory on the Pi: two sessions, one remote at 1080p, already uses about
   45 MB before programs; anything big in either session will press the
   1 GB with no zram on the Pi.
6. CPU on the Pi: Planar at 1080p on A53s is unmeasured; the targets in
   section 8 may need smaller remote screens on the Pi.
7. Linux apps in remote sessions before FUS phases 5 and 7 would leak into
   session 0 or read the machine's keyboard: refused until then.
8. The overnight order (11) assumes the agreed interfaces hold; if R1 or
   R2 slip, F has nothing to attach to and the morning shows the port and
   the page only.

---------------------------------------------------------------------------

## 14  Files (for the build)

- Kernel: c.seat (new), c.mousebuf, c.input, c.osbyte readers, h.process
  (seat lookup by login session), OS_Seat in the SWI table.
- Video/Render/VDU: c.vars, c.modes, c.driver (seat displays), c.pointer.
- Desktop/Wimp: c.seat (new, `wimp_seat_t`), c.session, c.menu, c.input,
  c.keys, c.frame, c.surface (focus), c.switch, c.motion, c.screenlock,
  c.errorbox, c.window (icon bar per session), c.displays and c.redraw
  (seat targets), c.command, h.wimp; test/ leak test.
- Programmer/Users: c.session, c.sesstable (seat), c.module (Attach, Detach,
  Enumerate), c.login and c.lockwin (remote states), c.accounts (the
  remote group), Configure UsersSetup.
- Networking/RDPServer (new module): c.module, c.listen, c.seatdrv, c.cert,
  c.limits, c.swis; RDPSession (new program): c.main, c.peer, c.gfx,
  c.input, c.clip, c.sound; test/.
- Ports: recipes/freerdp (new), WinPR and libfreerdp configured static.
- HWSupport/Sound/SoundStream: seat rings.
- Desktop/Switcher (menus, Disconnect), Notify (moved notices).
- SystemRes/DesktopBoot/Configure: c.rdpsetup, RDPSetup/Messages, mkres
  page "RDP".
- Docs: Doc.Plans.Allocations (OS_Seat, Users_AttachSession &81E16,
  Users_DetachSession &81E17, Service_UserSessionSeat, RDPServer's SWI
  chunk), FUS (a pointer to this plan in 12, decision 10's note that VNC
  shows seat 0).

---------------------------------------------------------------------------

## Sources (read 11/12/2026)

- FreeRDP: LICENSE (Apache License 2.0), https://github.com/FreeRDP/FreeRDP;
  server/ (Sample, proxy, shadow, common); server/shadow/shadow_encoder.h
  (codec contexts); 3.34 release notes (Phoronix, alternativeto.net,
  December 2026: AV1/AV2/HEVC experimental, shadow backends).
- xrdp: COPYING (Apache License 2.0), https://github.com/neutrinolabs/xrdp;
  sesman.ini(5) (KillDisconnected, DisconnectedTimeLimit).
- GNOME Remote Desktop: COPYING (GPL-2.0),
  https://github.com/GNOME/gnome-remote-desktop; SUSE, "Headless remote
  sessions in GNOME, Part 2" (system daemon, handover daemon, GDM headless
  display, Server Redirection); Red Hat Enterprise Linux 10, "Remotely
  accessing the desktop" (multi-user headless RDP); GNOME Discourse thread
  on double credentials.
- Microsoft: MS-RDPBCGR (error info codes, pointer updates, licensing),
  MS-RDPEGFX, MS-CSSP, MS-RDPEDISP, MS-RDPECLIP, MS-RDPEA, MS-RDPEFS,
  MS-RDPEAI; the Open Specifications Promise; "Remote Desktop Protocol (RDP)
  10 AVC/H.264 improvements in Windows 10 and Windows Server 2016"
  (techcommunity.microsoft.com).

---------------------------------------------------------------------------

## 16  Phase R3 as built (11/12/2026, branch trdpusers)

Users only (Sources/Programmer/Users), on R1's OS_Seat through one small
header, h.seatcalls (Attach, Info, and SetMode to prove a seat token, the
one thing R1 does not yet offer as a call of its own).

### 16.1  Interface

| Call | Number | What |
|---|---|---|
| Users_AttachSession | &81E17 | R0 0, R1 seat (1 to 7), R2 the proof from CheckNTLM, R3 address, R4 client name, R5 the seat's token -> R0 session, R1 why (Service_UserSessionSeat's), R2 the seat it was on, R3 bit 0 show its lock screen first. Does 3.4's table: new (headless), reconnect, background, from the console (the screen locked, nobody chosen, "<name>'s desktop moved to <address> at HH:MM"), from another seat, same seat. Also runs the disconnected limit |
| Users_DetachSession | &81E18 | R0 bit 0 sign out as well, R1 seat, R2 its token (root: none) -> R0 the session, now Disconnected (or ended) |
| Users_RemoteSettings | &81E19 | 0 read: R1 flags (bit 0 administrators only), R2 disconnected limit in minutes (0 never), R3 addresses blocked now, R4 accounts paused now, R5 and R6 totals since start; also runs the disconnected limit. 1 write (administrators). 2 let every block and pause go. 8 and 9: a test seat made and destroyed (root; for Tools.fus.rdpusers before RDPServer exists) |
| Users_CheckNTLM R8 bit 1 | (&81E0F) | a remote sign-in: R6 the client's address. Address and account lock-outs (5 per address in 10 minutes blocks it 15; 10 per account pauses its remote sign-in 15; the console never), wheel or "remote" (administrators only as an option), root never; on success R3 the proof (one use, 60 s, the account's) |
| Users_Modify 7 R2 2 | | allow Windows sign-in with the NT hash pending: made the next time the person's password is checked successfully (log-in, unlock, Authenticate) |
| Users_Enumerate sessions | | 116-byte entries: +56 seat, +60 state (0 console, 1 remote, 2 background, 3 disconnected), +64 attached or left (centiseconds), +68 address (48); flags bit 3 remote, 4 disconnected, 5 lock on return, 6 headless. Accounts: bit 6 hash pending, 7 in "remote", 8 may sign in remotely now |
| Users_ReadConsole | | bit 4: people are signed in but nobody is at the screen; bit 2 also for a remote or headless caller (its Log off is its own) |
| Service_UserSessionSeat | &81C4B | R2 session, R3 seat now, R4 seat before, R5 why: 0 new, 1 reconnect, 2 background, 3 from console, 4 from seat, 5 detached, 6 taken back, 7 ended |

The plan's provisional &81E16 was already SessionSettings'; Allocations
updated. The group "remote" is made (highest free gid in 101 to 999) the
first time someone joins it. The setting is the line "rdp:" in /etc/users.
Remote and headless sessions are never the global one (sesstable_heir);
switching at the console to a remote or disconnected session (SwitchSession,
*SwitchUser, the lock screen) takes it back with the password and sends
why 6. When the last remote session ends and no Desktop waits, the log-in
window comes back. Every attach, detach, refusal, block and pause is a
"users: remote:" line.

### 16.2  Tests

- Host (gmake test-host): sesstable 56 checks (31 new: states, attach kinds,
  heir, console side, expiry), remote 35 (permission, address and account
  counting with wrap-safe times, eviction, proofs), sudoers 45 as before.
- Users_SelfTest: pending hash (allowed, filled by a typed password, NTLM
  then works, taken away), the group made, joined and left, and
  CheckNTLM bit 1 on a lock-out table of its own (refused outside wheel and
  remote, the proof and key once in remote, administrators only, five
  wrong from an address blocking it, another address still allowed):
  77 checks, 0 failed, from *SelfTest at the prompt in QEMU, run twice.
  The kernel's other failures in QEMU (Filer, Pinboard, DrawFile, timing)
  are outside Users.
- QEMU (Tools.fus.rdpusers): FUS unchanged (a second person beside, switch
  both ways, lock screen, sign out from outside); on a kernel with R1
  merged: test seat made, address blocked after five refusals and the
  block logged, cleared by RemoteSettings 2.
- Not run end to end: a successful attach. The QEMU card keeps /etc on
  FatFS, where accounts cannot have passwords, so no NT hash exists to sign
  in with; that waits for an ADFS G card or R5's own run.

### 16.3  What the other phases need from R3

- R1: a reason that only checks a seat's token (h.seatcalls proves it with
  SetMode at the seat's own mode, which works but is a side door).
- R2 (Wimp): "the first task of a session takes the screen" becomes "takes
  its seat" (a headless session's Desktop must start on its seat, not
  seat 0); a lock screen per seat, shown when AttachSession R3 bit 0 says;
  ReadConsole bit 4 for the empty console.
- R5 (RDPServer): CheckNTLM with R8 bit 1 and R6 the address, then
  AttachSession with the proof and the seat's token; DetachSession when the
  connection goes; Service_UserSessionSeat why 4, 6 and 7 for its seat end
  that connection; RemoteSettings 0 once a minute (the disconnected limit
  runs from it); *RDPServer Access and EndDisconnected map to
  RemoteSettings 1; the page's Status reads RemoteSettings 0.
- R6: a remote non-administrator's shut down is still allowed by Users
  (Task Manager and *Shutdown are not seat-aware yet); the lock screen
  strings are in, the styling is R6's.

## 15  Phase R1 as built (11/12/2026, branch trdpseat)

- Kernel c.seat (h.seat): OS_Seat &92, eleven reasons (Doc.Interface.Seats;
  KernelLib h.seats is the header R2, R3 and R5 use). Seat 0 is the
  console; seats 1-7 are made by a module with a 32 bpp screen of their
  own and a token. The caller's seat: OS_Seat 8's (a thread told to use
  one), else its task's login session's seat (OS_Seat 4), else 0; a
  thread with no task is always 0. Three state words (OS_Seat 10) make
  it one load while nothing is attached.
- Per seat in the kernel: the keyboard buffer and escape condition
  (c.input: every reader resolves the caller's seat; writers, the
  console and OS_Byte 138/153, stay seat 0's), the mouse, its buffer,
  box, buttons, wheels and the key-state table (c.mousebuf: readers by
  seat, KeyV/PointerV by device, always seat 0). OS_Seat 2 is the only
  input to seats 1-7; it raises no event and calls no vector, keeps a
  64-event ring for OS_Seat 3 and wakes the Wimp's input word.
- VDU c.seat: OS_ReadModeVariable -1, OS_ReadVduVariables and
  OS_ScreenMode 1 answer with the caller's seat's screen (size, 32 bpp,
  eig 1,1, ScreenStart/DisplayStart the seat's framestore) unless its
  output is a sprite; a mode change on a remote seat is a no-op at the
  seat's size and &565 otherwise, the console untouched.
- Not in R1 (left for R2 and later, as 4.2 and 4.3 allow): the palette
  stays the machine's; pointer shape and hourglass per seat; drawing on
  "the screen" from a remote task still goes to the console's desktop
  state until the command window is per session; OS_Byte 202's modifier
  and lock states are the machine's. No Users or Wimp source changed.
- Tests: kernel self-test c.testseat (selftest_seats, 26 checks, with
  TestProg "seat" started in an attached session), run twice at the
  desktop in QEMU (*SelfTest by *WimpTask): all pass both times; the
  remaining failures of both runs (36, 34) are the same families as the
  3e332672e baseline's 36 on the same base disc (Filer timing, DrawFile,
  surfaces, Wimp text, the Pinboard *Pin fault of FUS 14.9, load). The
  test-prompt boot test: the baseline's own run already times out
  against a stale boot.expected (no OS_Hypervisor lines); new and old
  give the same failures apart from the seat checks, which pass.

## 16  Phase R2 as built (11/12/2026, branch trdpseat)

What was built, in the Wimp only (no kernel or Users source changed):

- Contexts (c.session). The console is context 0; each login session on
  a remote seat gets a context of its own, 1 to 7, kept while the session
  lasts even when its seat lets it go (parked), so a reconnect finds its
  menus gone but its icon bar, caret and pages as they were. Each file
  keeps its per-seat state in its own statics as before and moves it in
  and out of a context's blob (wimp_*_ctx, WIMP_CTX_XFER): c.input
  (pointer, buttons, pending click, every drag, autoscroll, repeat),
  c.menu (tree, dialogue, chain, the caret before it), c.keys (key
  buffers, the keyboard claim, Escape), c.caret, c.window (the icon bar:
  one window per session, its layout, pages, overflow), c.panel,
  c.screenlock and c.desks; 26.6 KB a context. The lock loads the calling
  task's session's context when taken (c.task, lock_taken) and the
  console's when let go, so code that reads without the lock sees seat 0
  exactly as before; wimp_ctx_enter/leave choose one explicitly (the
  seat pump, composition, *WimpSession's switch). With no remote seat
  every one of these is a single test.
- Visibility. Context 0 shows the machine's windows and the console's
  session, unless that session is on a remote seat (then nobody's: the
  console asked to show a remote session shows its bare backdrop until
  R3 moves the session); a remote context shows its own session's
  windows only. wimp_win_live (shown on some seat) keeps window buffers
  painted and asks tasks to redraw for every live seat. Error boxes go to
  the seat of the caller's session; a machine's error box stays seat 0's.
- Input (c.seats, c.wimp). Each attached seat is pumped in its context,
  the thread made to read that seat by OS_Seat 8 (the enter), through the
  ordinary readers (OS_Mouse, the key buffer), when input arrives or its
  last pump left readings or a timed wait (a press becoming a drag). The
  raw ring (OS_Seat 3) is drained. A remote context has no surfaces,
  desktop keys, Alt+Tab, motion, overview, hover pointers or keyboard
  claim of the console.
- Composition (c.redraw, c.seats). Damage for a remote session's window,
  or marked from its context, goes to its seat's single bounding box
  instead of the console. At the end of every composite each seat with
  damage is composed in its context, back to front from the same window
  buffers (OP_PUT_USER), over a plain backdrop, with its menu and drag,
  into a 32 bpp target sprite of the seat's size, the rectangle copied
  into the seat's framestore (OS_Seat 6 R4, R5 pitch) and, once its owner
  has named a driver (Wimp_Extend 72, 0), GraphicsV 33 called with it
  (R3 0: the driver's own framestore). Modern motion effects are not run
  for a remote session's windows.
- Command window per session (c.command). A program of a remote session
  that writes text is always handed to a task window started in its own
  session (OS_Process 25 around *TaskWindow), so it opens on its seat;
  its screen codes never take the console, and it never takes the
  console's keyboard.
- Interfaces: Wimp_Extend 72 (the seat's driver; a seat's session,
  frames and context) and *WimpSeat (root), a test seat driver for QEMU
  until RDPServer exists: -Create, -Attach, -Input, -Click, -Save (PPM),
  -Destroy; the list gives each seat's frames, input passes, events and
  pointer as the Wimp reads it there (Doc.Plans.Allocations).

Tests:
- Host leak test (test/drag leaktest, 109 checks): sessions A (console),
  B (background), C on seat 1 and D on seat 2, all live at once: each
  seat shows its own session only and hit-tests only its windows; the
  console is as before; handles and broadcasts stay per session across
  seats; one icon bar window per session, the console's untouched; a menu
  and caret on seat 1 never appear on seats 0 or 2 and seat 0's drag goes
  on; error boxes by seat; seat damage routed by context and by window;
  the console switching to a remote session never shows it there; a
  detached session parked and reattached to another seat with its bar; a
  parked session's context freed with its last task.
- QEMU (instance 63, qemu-trdpseat; Backups/rdp-r2): user signed in at
  the console (session 1), *WimpSeat -Create 1024 768, -Attach 1 2, then
  *SwitchUser sam: sam's desktop (session 2) starts on seat 1 with its
  own backdrop and icon bar (seat1-sam.png) while the console shows
  user's (console-user.png). -Input on seat 1 (pointer, Menu down, up)
  opened the HardDisc icon's menu on seat 1 (seat1-menu.png) and nothing
  on the console (console-while-seat1-menu.png); -Click with Select on
  the HardDisc icon opened sam's Filer viewer on seat 1
  (seat1-filer-viewer.png), the console unchanged
  (console-while-seat1-viewer.png). *WimpSeat's list showed the pointer
  and buttons read through OS_Seat 8 as injected.
- Final ROM (instance 77): -Click with Menu on sam's HardDisc icon and
  *WimpSession -Start 2 Echo ...: the menu and a task window holding
  "hello from sam's session", started in session 2, both on seat 1
  (final-seat1-menu-and-taskwindow.png); the console showed neither
  (final-console-text.png, final-console-after.png). Under the host's
  load the seat lagged tens of seconds behind the input, waiting on sam's
  Filer and TaskWindow; seat input passes fell from about 13,000 to 91
  once seats were pumped only when due. A seat with damage left over (a
  window owing its redraw) now has the waiting thread look again each
  centisecond (wimp_seats_pending).
- *SelfTest, fresh boots side by side under the same host load (load
  average 24 on 8 cores), the merge base 23a840ca0's Wimp (instance 64)
  and R2's (instance 65): neither run finished. Both stopped making
  progress in the desktop tests just after the Pinboard checks (the base
  at 443 s with the SelfTest thread blocked on a futex for the rest of
  the hour; R2 at 636 s, a little further, after the *Configure Wimp
  checks), so the second pass never got going either. Failures up to
  there: base 17, R2 10, and every one of R2's 10 is also in the base's
  list (Service_CloseFile ZIP, nodes and tasks let go, MessageTrans
  token timing, SIGSEGV handler, G dates, the four Pinboard *Pin checks).
  No new failure; a full two-pass comparison still needs a quieter host
  or the board (Backups/rdp-r2/selftest-base.log, selftest-r2.log).

Limits, for R3 and R5:
- Icons do not move between bars when a session changes seat (R3 moves
  sessions); a session's tasks should start after it is attached (R3's
  headless sign-in does) for its icons to be on its own bar.
- No lock screen on a remote seat (the screen lock state is per context
  but nothing locks one); no pointer shape or hourglass per seat (the
  client draws its own pointer); no Message_ModeChange when a seat is
  resized (the context's box and icon bar follow, R5 sends it).
- Composition is target then framestore (two copies), damage a single
  box, a window that changes size on a remote seat is repainted whole,
  and no rounded corners, shadows or Modern panel card are drawn there.
- Wayland surfaces are not served on remote seats (5.4).
- A session with a remote context is shown on no console until R3 takes
  it back (OS_Seat 4 with R1 0).
- Seen in QEMU, not R2's: a DHCP/Internet deadlock at boot on some
  overlays (a DHCP callback spinning with the RISC OS lock held while the
  DHCP thread holding the stack's lock waits for it), with the merge base
  as well (qemu-trdpseat/dhcp-stall-base.log); rd then answers nothing.

## 17  Phase R5 as built (11/12/2026, branch trdpusers)

What was built:

- RDPServer module (Networking/RDPServer, c.module), SWIs &83300 to
  &83308 (Status, Sessions, Check, Attach, Frame, Input, Detach, Log,
  State; Doc.Plans.Allocations). Listener on a ticker plus one OS_Worker
  as SSHServer's; allow list, Access Remote|Admins (kept by Users,
  RemoteSettings 1), EndDisconnected, Certificate [New], Kill, Status:
  the *RDPServer commands are the !RDPSetup Choices lines. Once a minute
  Users_RemoteSettings 0. Service_UserSessionSeat why 4, 6 or 7 on a
  connection's seat ends it; Service_ProcessEnded detaches the session
  whatever the process did.
- Certificate: AcornSSL_MakeCertificate at first start into
  <UnixFS$/etc>.rdp.cert/.key, P-256 (not RSA 3072: what AcornSSL's
  maker gives), ten years, CN the machine's name; the SHA-256
  fingerprint is logged and shown by *RDPServer Status for the page.
- RDPSession (session/main.c, keys.c): one process per connection, ids
  65534, on libfreerdp-server 3.34.2 (freerdp recipe 8). TLS is
  AcornSSL's server role through FreeRDP$TLSServer (patch 5: the key
  never enters the process); no OpenSSL fallback was needed or built.
  NLA's NTLMv2 answer goes through a verify hook to RDPServer_Check,
  which calls Users_CheckNTLM with R8 bit 1 and the address the module
  saw; Attach makes the seat (OS_Seat 0 with the module's framestore)
  and calls Users_AttachSession with the proof and the seat token.
  Display: RDPServer_Frame copies the framestore when Wimp_Extend 72,1's
  frames count moved; 64-pixel tiles compared with the last sent, sent
  as Planar bitmaps in updates the client's MultifragMaxRequestSize
  allows. Input: fast-path scancodes and Unicode to keys (keys.c) and
  characters, mouse to pointer/buttons/wheel, all through OS_Seat 2.
  The process peeks the socket each pass (Socket_Recv MSG_PEEK |
  MSG_DONTWAIT): 0 bytes means the client went, then Detach.
- Firewall (Internet c.firewall, Configure FireSetup): an "RDP" service,
  TCP 3389, allowed by default from the local network as SSH is.
- rdpdrive (test/rdpdrive.c): a host client on host FreeRDP that signs in
  with NLA and runs steps (wait, shot to PPM, move, click, type, key).

Bugs found and fixed on the way:
- Users_CheckNTLM from an unprivileged caller passed pointers into the
  caller's memory to the Users worker, another address space: a data
  abort in ntlm_v2_check (CPU halted). The answer is now copied to RMA
  first (Users c.accounts, b545e7044).
- Users' one worker ran desktop_again_job, whose *Desktop returns only
  when that desktop ends: after any log-off every later as_root job
  (every remote NLA check) waited for ever. It now has a worker of its
  own, "Users desktop" (c.worker, e3eb66212).
- The firewall had no RDP rule: the client saw a reset (8e811750a).
- The AcornSSL BIO failed a write that would block (EAGAIN on the first
  full screen); it now polls for room up to 30 s (recipe 8, 3b8b3b00b).
- RDPServer_Frame cleared R3 before reading the caller's room: the
  client saw black. FreeRDP missed the end of stream through AcornSSL
  (RDPSession span in CLOSE_WAIT): the peek above (14cacc4ab).

Tests (QEMU instance 66, Backups/rdp-r5):
- Wrong password refused (SEC_E_LOGON_DENIED, wrong-password-client.txt);
  right one proved by Users ("password proved ... NTLMv2"), "rdptest" a
  member of "remote" made with rdpusers.
- New headless session on seat 1; the client's screenshot is the seat's
  desktop (04); a Menu click on HardDisc opens its icon bar menu (04);
  a click on Search opens it and typed "hello" appears (06).
- The console stays at its log-in window throughout (05, 10).
- Closing the client: "left disconnected", locked until it comes back;
  reconnect restores it with the Search window and its text, and typing
  goes on ("hello again", 07, 08). Each step's log in
  serial-r5-final-rdp-lines.log.

Found, not R5's (for R2 and Users):
- With the console in a mode whose YEigFactor is 2 (QEMU's default
  640 by 256), a remote seat is drawn with the console's eig factors:
  text half height, the backdrop in the bottom half of the seat, menus
  placed hundreds of pixels low (09). With the console in a 1024 by 768
  EY1 mode the seat is right; the tests above ran so.
- "Its lock screen first" on reconnect shows nothing: a remote seat has
  no lock screen yet (R2's limit), so the reconnected session is used
  straight away. NLA has proved the password, but the lock the session
  asked for is not shown.

Not done or not tested:
- The Configure page is not wired to the module (the Choices lines are
  the same commands; not run from a saved page). GFX/H.264, client
  resize (OS_Seat 7 and Message_ModeChange), clipboard, sound, the
  pointer shape, ErrorInfo reasons to the client, a rate limit on
  wrong passwords, Kill, Service_UserSessionSeat 4/6/7 ending a
  connection and EndDisconnected were built but not exercised. No board.
- The full Ports build was started once by mistake (the image's "all"
  target ran mkdiscapps: SANE, libjpeg-turbo); it was stopped and its
  work removed.

## 18  Phase R6 as built (11/12/2026, branches trdpusers and trdpint)

What R5 left open (17, "Found" and "Not done"), in QEMU only; the
screenshots and logs are in Backups.rdp-r6.

- Seat eig factors.  A remote seat is two by two OS units a pixel
  whatever the console's mode.  The VDU takes a sprite target's own eig
  (h.vdu WEIG_X and WEIG_Y; plot, vars, sprite, putscaled, tile) and a
  seat's screen workspace has its own; a RISC OS 5 mode word's eig is
  read from bits 4 to 7 (it was taken as the screen's, which also broke
  the console's own icon bar in 640 by 256).  The Wimp keeps the tools,
  fonts and the title and menu caption fonts for each seat context,
  measured for the seat (wimp_ctx_set_eig), makes window buffers and
  furniture in the window's context, draws the theme's packs again for
  the seats' shape (wimp_sprites_seat_ready), and keeps the console's
  mode change (Message_ModeChange and the reopens) from a remote
  session's tasks.  Proved with the console at 640 by 256 and at 1024
  by 768.
- The lock screen on reconnect: Users_AttachSession's lock starts Login
  -lock in that session, named to the Wimp with Wimp_Extend 64 R1 bit 8
  (R3 the session); Users_Lock R0 bit 1 locks a remote session.
  Users_ReadConsole answers a remote caller with its own session's
  person: bit 5 the caller is remote, bit 6 the person is an
  administrator.  wimp_open_flush marks what a closed window uncovered
  on its own seat too.
- Shut down: Shutdown, Hibernate and Freeze shaded for a remote
  non-administrator, and refused by shutdown_go and TaskManager_Shutdown
  (error &81F407); an administrator is always warned that others are
  signed in.
- Client resize and reconnection at another size: Message_ModeChange
  to that session's tasks only.
- The Configure page reads RDPServer_Status and RDPServer_Sessions and
  writes its Choices file, which !Boot runs at start-up.
- Exercised: *RDPServer Kill; Service_UserSessionSeat 4 (a second client
  as the same person), 6 (Users_SwitchSession at the console) and 7
  (Users_LogOff bit 3) each ending the connection; EndDisconnected with
  two minutes (Users_RemoteSettings 1).

## 19  The server runs as root, never as whoever changes it (12/12/2026)

Found on the Pinebook: an administrator's Set on the RDP page gave
"!Boot.Choices.Unix.etc.rdp not found".  <UnixFS$/etc> is root's, and
*RDPServer ran its Start on the caller's thread with the caller's ids, so
the CDir of etc.rdp was refused without a word and AcornSSL then failed.
Andy: "rdp server shouldnt run as me".  As built:

| What | Runs on | Ids |
| --- | --- | --- |
| *RDPServer Status, RDPServer_Status and _Sessions | the caller | the caller's; they only read (the certificate is public) |
| every other *RDPServer command (Start, Stop, Allow, Access, EndDisconnected, Certificate, Kill, Boot) | the module's worker, after the caller is checked as root or group wheel (&46D otherwise) | root's (a kernel thread of no task, Kernel c.worker), whoever asked |
| the listening socket, accepting, the AcornSSL template | the worker | root's |
| /etc/rdp, cert and key, made by AcornSSL_MakeCertificate and read for the template | the worker | root's; key access owner read and write only, cert public read |
| Users_RemoteSettings 1, the disconnected limit each minute | the worker | root's |
| <machine's Choices>.Boot.PreDesk.RDPSetup | the worker (*RDPServer Boot <file>, as *VNCServer Boot); the page writes a scrap file and hands it over | root's |
| the ticker | OS_CallEvery, interrupt time | none; it only wakes the worker |
| RDPSession, one per connection | OS_Process 1 from the worker, detached, its own group | nobody's (65534) for all six ids; it reads the public cert, never the key |
| the RDPServer SWIs RDPSession calls | RDPSession's thread | nobody's, checked by the connection's key |
| the person's desktop after sign-in | Users_AttachSession | that person's |

RDPServer_Status gives R8, the uid the listener was last started with,
and R9, the uid of the last RDPSession started before sign-in.  The
kernel self-test c.testrdp starts the server as an administrator who is
not root (uid 1000, group wheel) through TestProg "rdp admin" and checks
R8 is 0, the key cannot be opened by that administrator, a connection's
RDPSession is 65534, and someone not an administrator is refused.
