# Fast user switching: several people signed in at one screen

Status: design and mock-ups, 10/12/2026 (branch tfus, from main e4779d5f7).
For Andy's approval; nothing here is built. Andy's brief: "fast user
switching like windows/mac/etc".

This extends Doc.Plans.UserSwitching (04/12/2026, ModernGaps E3, approved
with the list), which fixed the people-facing shape but left three
questions open that this document answers from the code: where the session
lives in the kernel (section 3), how far the Wimp must be split (section
4), and what the other global services do (section 5). Section 11 lists
what changes from that plan. Read with Doc.Plans.Users2 (people, log-in,
per-person state), Doc.Plans.LockScreen, Doc.Plans.RunAs, Doc.Plans.Wayland
and Doc.Plans.GPUCompositor 2.1.

Mock-ups (script: Doc/Plans/FastUserSwitchingMockups/fus_mockup.py;
pictures: /projects/riscos-64/Backups/fus-mockups, see section 9).

---------------------------------------------------------------------------

## 0  The answer in one page

- A session is one person's desktop: tasks, windows, icon bar, Pinboard,
  Filer windows, Choices, environment, Linux apps, clipboard, notifications
  and sound streams. At most one is on the screen and gets the keyboard and
  mouse; the others keep running, quietly.
- Architecture: option (b), ONE Wimp that holds one context per session,
  with the session carried in the kernel on every process (new "login
  session id", set only by the Users module, inherited like the uids are).
  Every Wimp call resolves its session from the CALLING task, never from
  "whoever is on screen", so a background session can keep drawing, polling
  and starting tasks without touching the foreground one. Only the
  compositor, the pointer and the keyboard look at "the active session".
  Option (a) (a Wimp per session) is rejected: the Wimp is a 50,000 line
  module of global state that owns one SWI chunk, one lock, one frame store
  and one 96 MB buffer area. Option (c) (every session composing off
  screen) is kept only as a trick: a snapshot of the outgoing screen for the
  transition.
- The desktop's own programs (Filer, Pinboard, Switcher, Notifications,
  WaylandServer) are started once per session from the same program files,
  with the session's ids, variables and session id. Their modules keep a
  small table keyed by session.
- Switching is: lock the outgoing session, show the lock screen listing
  everyone, password, show the incoming session. No half-way state is ever
  on the screen. Log off ends one session and leaves the Wimp running;
  Shut down with others signed in warns, listing them, and needs an
  administrator.
- Limits: 2 sessions on the Pi 3 (1 GB, and swap or zram is NOT on the
  boards yet: ModernGaps A1, Doc.Plans.ModernGaps-Audit line 34), 4 on the
  Pinebook Pro (4 GB), memory-derived and admin-lowerable.
- Honest cost: this is a Wimp, Users, Wayland, Notify and sound change that
  touches every list the Wimp walks. About four weeks of agent work in
  seven phases (section 8), against the two weeks UserSwitching guessed,
  because the per-session lists and the desktop programs were counted as
  one step there.
- Privacy, not a security boundary: tasks still can enter modules and call
  OS_Memory (Users2 2). Fast switching keeps one person's screen, keys,
  clipboard and notices from another's, not from hostile local code.

---------------------------------------------------------------------------

## 1  What other systems do (research, 10/12/2026)

Sources are the vendors' own documents and developer lists found today;
where a behaviour could not be confirmed in a current vendor document it is
said so, and nothing below should be built on it without a test on the real
system.

### 1.1  Windows 11

- Every interactive log-on is a Terminal Services session: its own window
  station and desktop, its own copy of the desktop window manager, its own
  clipboard and its own audio endpoint. Services run in session 0, which is
  not interactive (Session 0 isolation, Vista onward; Microsoft's own
  "Application Compatibility: Session 0 Isolation").
- "Switch user" (Start menu, account picture; Ctrl+Alt+Del; Win+L then
  "Switch user") goes to the lock screen / sign-in screen listing the
  accounts. The leaving session becomes "Disconnected" and is locked; the
  programs keep running. Coming back needs the password (or PIN).
- Isolation: graphics and input are per session, the physical screen and
  input go to the connected session only; the clipboard does not cross
  sessions; audio is re-initialised on each switch (Microsoft's fast user
  switching notes say audio is redirected at every switch). Whether a
  background session's audio keeps playing aloud is not stated in a current
  Microsoft document that could be found: treat as unknown.
- Shutdown with others signed in: a warning that others are signed in and
  may lose unsaved work, and an administrator may continue.
- Limits: memory; the Home editions allow many local sessions, the limit is
  practical.

### 1.2  macOS

- Fast User Switching (Control Centre or menu bar item; the login window
  lists accounts): each person has their own session of the login window,
  window server and per-user processes; switching keeps the first session
  running while the second has its own resources, so it needs enough memory
  for both (Eclectic Light, "Fast user switching: how it works and when to
  use it", 2023).
- The outgoing screen goes to the login window; the password is asked unless
  Touch ID or an unchanged screen lock policy applies.
- Audio: developer lists describe the background session's playback
  continuing but its output being disconnected, so it is effectively
  silent, and playback started inside a session stopping on a switch
  (Apple Core Audio list, 2006 to 2015); current behaviour not confirmed.
- Shutdown with others signed in: a box asks whether to go ahead, naming
  that other users are logged in, and an administrator password is asked.

### 1.3  GNOME and KDE on Linux (logind seats)

- One seat (screen, keyboard, mouse); logind keeps several sessions per
  seat but exactly one is active, the rest are in the background
  (sd-login(3)). Each graphical session has its own virtual terminal, its
  own compositor and display server, its own D-Bus session bus and its own
  clipboard; the greeter has its own too.
- Switching changes VT and tells logind to activate the session. Device
  access follows: logind and the udev "uaccess" rule move an access control
  list so only the active session's user may use the seat's input, DRM and
  sound devices; the leaving compositor drops DRM master and input
  (systemd-logind(8), udev builtin uaccess).
- GNOME's "Switch User" goes through the lock screen, listing the other
  sessions; the leaving session is locked. Audio is PipeWire or PulseAudio
  per user; the device is available to the active session's user.
- Shutdown with others signed in: GNOME and KDE warn "other users are
  logged in" and need administrator authentication to continue.

### 1.4  How each keeps sessions apart

| Part         | Windows                      | macOS                         | Linux (logind)                         |
|--------------|------------------------------|-------------------------------|----------------------------------------|
| Graphics     | session desktop and DWM      | per session window server     | VT, compositor, DRM master dropped      |
| Input        | to connected session only    | to the active session         | evdev ACL moves to the active user      |
| Audio        | per session endpoint         | background output disconnected| device ACL follows the active session   |
| Devices      | per session redirection      | active session                | uaccess ACL, system devices stay shared |
| Clipboard    | per session                  | per session                   | per compositor                          |
| Locked on leave | yes                       | per setting                   | yes (GNOME)                             |

What we take from them: one active session owns screen and input; every
other session keeps running; leaving locks; the password is the way back;
audio of the others is silent, not paused; the clipboard is per session;
shutdown warns and an administrator decides.

---------------------------------------------------------------------------

## 2  How RiscOS-64 works today (what the design stands on)

Paths are under Sources/ in the tree; "c.x" files have no extension.

### 2.1  Users module (Programmer/Users)

- One seat, one console person. `console_t now` is a single record
  (Programmer/Users/c/session:57); `session_log_on` (session:531)
  saves the machine's ten variables (session:36 to 44, `saved_names`), sets
  the console's ids in the kernel (`set_console`, session:135, OS_Process 23
  R1 -1), runs the person's PreDesk, and `set_person` (session:417) writes
  Choices$Write, Choices$Path, Wimp$ScrapDir, PosixEnv$ and Users$ as
  MACHINE-WIDE system variables. `session_log_off` (session:589) restores
  them and puts the console back to root.
- `session_overlay` (session:470) already builds the same set as a
  per-TASK overlay, for Users_RunAs: "Choices$Write ... Users$Home" as
  `Name=Value` pairs, given to OS_Process Start attribute bit 9 (Doc.Plans.
  RunAs 3). It does not yet include PosixEnv$WAYLAND_DISPLAY or
  XDG_RUNTIME_DIR, which the WaylandServer sets machine-wide
  (WaylandServer/c/module:253 to 257).
- SWIs &81E00 to &81E13 (cmhg/UsersHdr:24): Authenticate, LogOn, LogOff,
  SwitchUser (su), ..., ReadConsole, DesktopStart, Lock, RunAs, Sudo, Check,
  CheckNTLM. `*Su` keeps a stack in the module (`su_stack`, session:61) that
  is console-wide.
- The log-in window and lock screen are one program (c.login, with -lock);
  the first-run wizard is c.firstrun (Desktop-started as root when there is
  no account, Users2 3.1).
- Per-person state that is ALREADY per uid and needs no work: keyring
  (Doc.Plans.Keyring), RAM discs (Service_UserLoggedOff, Doc.Plans.
  DiscManager 6.4), files and Home (account-files-owned-by-account).

### 2.2  Kernel

- Credentials: each process has ids (Kernel/c/cred); a task started with no
  calling task gets the CONSOLE's ids (cred:55 to 80, `cred_console`,
  `for_console`). OS_Process Start attribute bit 8 gives the new task given
  ids (root only, Kernel/c/osprocess:377 to 400) and bit 9 its own variables
  (the overlay); both are inherited by children, forks and chains.
- Groups and "sessions" in the kernel are POSIX ones (Kernel/h/process:215,
  attribute bits PROCESS_ATTR_GROUP and PROCESS_ATTR_SESSION at :358, 359):
  a program may start a new one (setsid), so they CANNOT be the login
  session.
- A process can be stopped (`stopped`, Kernel/h/process:246, signals) and
  reniced (OS_Process 14, Kernel/c/osthread:520). Both are what the
  background policy needs.
- Trap, important: modules that start desktop programs call OS_Process
  Start with no calling task (Filer/c/module:192 to 214, Pinboard/c/module:
  204 to 214, Switcher/c/module:311 to 325), so they run with the CONSOLE's
  ids and the MACHINE's variables. With one console that is right; with
  sessions it would start session B's Filer as whichever person is on the
  screen. Every such start must give the session's ids, variables and
  session id explicitly (bits 8, 9 and the new one below).

### 2.3  The Wimp is one desktop (Desktop/Wimp)

- One task list and 128 slots (c.task:49, 68; h.wimp:903 WIMP_MAX_TASKS).
  Each `wimp_task` has a polling queue, message list, cooperative turn
  state (coop_since, starting, lent: h.wimp:372 to 497), a template file,
  its own `show_uid` (h.wimp:479).
- ONE window stack: "the stack is one list for the whole desktop" (h.wimp:
  498 to 505); one icon bar window (c.window:132 `wimp_iconbar`); one caret
  (c.caret:50 `wimp_caretdata`); one menu, one drag (c.input:84, 119); one
  input word (h.wimp:952); one pointer shape.
- Broadcast: Wimp_SendMessage to 0 walks every task (c.message:151 to 156,
  230 to 238; c.task:967 `wimp_task_broadcast`). Message_ClaimEntity,
  DataSave and the clipboard ride on it.
- Screen: windows are drawn by their tasks into per-window sprite buffers in
  "Window buffers", one contiguous area of up to 96 MB (c.buffers:58), plus a
  16 MB sprite pool (c.buffers:70); Wayland shm buffers are copied into a
  "shadow" buffer at each commit; the composite runs on whichever task
  thread polls (Doc.Plans.GPUCompositor 2.1), then a vblank worker copies
  the written rectangles to the shown page; the pointer is a hardware
  cursor; on the Pi windows may be HVS planes (c.planes).
- The lock screen is already "show one task's windows only" (Desktop/Wimp/
  c.screenlock): `wimp_screenlock_allows` (c.screenlock:76) decides what
  composes, takes the pointer, takes the caret, opens menus and starts
  drags. While locked "everything else keeps running and drawing into its
  buffers" (LockScreen 2) and no planes are used, so the frame store holds
  exactly the lock screen (VNC too). This is the most reusable thing we
  have.
- Log off today ends the WHOLE desktop (TaskManager_Shutdown with bits 0
  and 3, Switcher/c/shutdown:245 to 256) and the Users module restarts it;
  that cannot be how one of several sessions leaves.

### 2.4  Desktop programs

- Filer, Pinboard, Switcher and Notifications are programs started by their
  modules on Service_StartWimp (Filer/c/module:123 to 214; Pinboard/c/
  module:130 to 214). The modules hold state (Filer's request queue,
  `filer_queue`) and own commands and SWIs that act "for the desktop".
- Notify (Desktop/Notify): ONE store and one Notifications task for the
  machine (Notify/c/store `notify_store_t`; Notify_Send, _Read, _Clear in
  Notify/c/module:31 to 50): no person is recorded, so today a second person
  would read the first's notices.
- Switcher menus: "Lock screen" and "Log off" sit above "Shutdown"
  (Switcher/c/menus:312, 313 for the icon bar's cog, 370, 371 for the task
  display); `shutdown_logged_in` (c.shutdown:259) shades them when nobody is
  logged in.

### 2.5  Linux apps, audio, display

- WaylandServer is ONE process for the console person: socket
  /dev/shm/run/<uid>/wayland-0 (WaylandServer/c/module:57 to 60, 241 to
  256), `server_uid` (module:81). When the console person changes it KILLS
  the server and starts it again, "the old person's clients go with it"
  (module:299 to 312). That is exactly wrong for sessions. One selection
  for the whole server (WaylandServer/c/server:3806): so one clipboard per
  server is natural once there is a server per session. The server runs as
  root and names each client's uid with Wimp_Extend 65 reason 8
  (Wimp/c/surface:1839 `show_uid`).
- SoundStream (HWSupport/Sound/SoundStream/c/module:312 swi_open) knows the
  opening task (`current_task`, module:140) but not the person. One mixer
  (SharedSound) for the machine. AudioInput is planned (Doc.Plans.Audio).
- Display: one head set on GraphicsV (Doc.Plans.Displays 1.1); mode and
  palette are machine state.
- Hourglass (Video/Render/Hourglass) is one for the screen.
- Swap or zram: not on the boards (Doc.Plans.ModernGaps-Audit:34).

### 2.6  Doc.Interface.Desktop and cooperative tasks

Translated 26 and 32-bit tasks are cooperative (desktop-preemptive-by-
default); the turn bookkeeping (coop_since, starting, lent) is per task but
the TURN itself is one for the desktop (c.wimp, coop_initialise).

---------------------------------------------------------------------------

## 3  The session model

### 3.1  What a session is

A login session ("session" below; never the POSIX word) is:

- an id (1..N, never reused until the machine restarts, so a stale handle
  names nothing), an account (uid), the RISC OS home;
- every process started for it: its desktop tasks, background jobs,
  TaskWindows and their shells, Linux apps, translated 26 and 32-bit apps;
- its Wimp context: windows, icon bar, Pinboard, caret, menu, pointer
  shape, cooperative turn;
- its variables (the overlay of Users_RunAs, extended), its Choices layer,
  scrap directory and PosixEnv;
- its WaylandServer and X server, so its clipboard and its Linux apps;
- its notification store, its sound streams, its camera and microphone use;
- its keyring, RAM discs and files (already per uid).

Machine-wide, not per session: the screen mode and palette, CMOS and every
Wimp option stored in it, the network and Wi-Fi, USB storage and discs,
printers (jobs belong to the uid), the font cache, Bluetooth input pairings
(Users2 5.3), /tmp and /etc.

### 3.2  The login session id in the kernel

New process field `login_session` (u16, 0 = the machine: root's boot
tasks, modules, kernel threads):

- set only by privileged code, by OS_Process Start attribute bit 10 with a
  session id beside bits 8 and 9, and by OS_Process 24 (new, root only) for
  an existing task; read by OS_Process 5's neighbour (new reason 25);
- inherited by every child, fork and chain, and CANNOT be changed by the
  task itself or by setsid/setuid: the same idea as Linux's audit
  loginuid and sessionid, which PAM sets once and which survive su and
  sudo. That is the property Run as and su need: a task that becomes root
  with *Su or sudo inside Sam's session is still in Sam's session;
- a module that starts a program on behalf of a session passes it
  explicitly (the trap in 2.2).

The Wimp tags its task at Wimp_Initialise from the calling process's
`login_session`; a task of session 0 (module tasks, the Task Manager's
system parts) is "machine": visible to every session, never shown in any
session's task list except as itself.

### 3.3  States

- Active: owns the display, the keyboard, the mouse and the sound output.
  Exactly one, or none (the log-in window with nobody signed in is "none").
- Background: running; windows drawn into buffers; not composed; no input;
  its sound streams muted; Linux clients get no frame callbacks.
- Locked flag: set on every session when it stops being active (setting
  "Lock the screen of the person who is leaving", on by default, section 6).
  Coming back always shows the lock screen for that person.
- Ending: its tasks have been asked to quit (Message_PreQuit to this
  session's tasks only); it leaves the table when its last task ends.

### 3.4  Rules

- One session per account. Choosing an account that is signed in goes to its
  session; it is never a second desktop (as macOS). No guest sessions in v1.
- The * prompt and the serial console belong to the ACTIVE session: the
  kernel's console ids follow `Users_SwitchSession`. SSH, *Su and sudo are
  not desktop sessions; `*Su` keeps a stack, and the stack becomes per
  session (session:61).
- Session 0 / "nobody logged in": exactly today (root, machine variables).

---------------------------------------------------------------------------

## 4  Architecture options

### 4.1  The three options

(a) One Wimp instance per session, each with its own window stack, task
    set and screen surface, and a session manager that switches which one
    owns the display and input.
(b) One Wimp holding several contexts keyed by session.
(c) A compositor model: every session renders off screen; something shows
    the chosen one.

### 4.2  Evaluation against the code

| Criterion | (a) Wimp per session | (b) one Wimp, context per session | (c) off-screen per session |
|---|---|---|---|
| Wimp global state | every `static` in c.task, c.window, c.input, c.redraw, c.surface... becomes instance state: tens of files, the whole 50,000 lines audited | only the lists and singletons the API enumerates (about nine: tasks, stack, icon bar, caret, menu, drag, pointer, turn, damage) | as (b) plus a virtual screen per session |
| SWI chunk | one chunk, one module: a dispatcher must route each SWI to an instance by caller, i.e. (b)'s lookup anyway | the lookup is the design | as (b) |
| Display | two compositors and two vblank workers on one frame store, plus a hand-over protocol | one compositor, composes the active session only (what the lock screen does today) | one compositor per session, a third to merge |
| Memory (1 GB Pi) | duplicates sprite pool (16 MB cap), font and theme caches, buffers heap bookkeeping per instance | one pool, one buffer area (96 MB cap shared) | a full-screen target per session: 8 MB each at 1080p, more than (b) |
| SMP | one lock per instance: more parallel but also races at the hand-over | one Wimp lock as today; background sessions' tasks draw in their own buffers outside it; contention no worse | as (a) |
| One-desktop assumptions (Wimp_StartTask, broadcast, Pinboard, icon bar, Filer) | kept by construction, but SWIs and commands that are global (Filer_Run, *Desktop_x) need session routing anyway | kept by scoping broadcast and handles to the session; same routing for modules | kept per virtual screen |
| Translated 26/32-bit apps | each instance has its own cooperative turn: free | per-session turn: one field moved (section 4.4) | as (a) |
| Isolation by construction | strongest: no shared list to forget | weaker: a missed list leaks; mitigated by physical per-session lists and a leak test (4.5) | strong for pixels, none for messages |
| Effort and risk | very high, high risk of a second divergent Wimp | high, incremental: each list is a step with its own test | high |
| Reuse of what exists | little | the lock screen's visibility filter, Users_RunAs' overlay, Wimp_Extend 64/65 | little |

### 4.3  Recommendation: (b), with (c)'s snapshot for the transition

Reasons, in order of weight:

1. The Wimp's own comment says its global state is the whole desktop; (a)
   would turn every one of those into instance state in a module whose
   behaviour must stay bit-for-bit RISC OS (reimplement-from-the-original).
   (b) changes only the lists the API walks.
2. The display has one frame store and one scan-out. One compositor that
   composes the active session is already how the lock screen works; two
   compositors is where tearing and half-drawn switches come from.
3. Memory on the 1 GB Pi: (b) adds one context (a few kilobytes) and the
   session's real programs; (a) and (c) add duplicated caches or targets.
4. SMP: the Wimp lock is taken for short operations; sessions' programs
   draw into their buffers outside it, so a second session adds contention
   only where the Wimp calls are made, as a busy single desktop does.
5. Compatibility: programs see exactly one desktop, their own session's.

(c) as a trick: the outgoing session's shown page is copied once into a
transient 8 MB sprite so the switch can cross-fade to the lock screen (v2,
6.4); no second session ever composes.

### 4.4  How (b) works

- A context, `wimp_session_t`, per session: `id`, task list head, window
  stack head and tail, the icon bar window and its two ends, caret
  (`wimp_caretdata`, caret.c:50), menu and drag state, pointer shape, the
  cooperative turn (coop state), the "locked" flag and the screenlock
  holder, a clipboard-owner hint, damage bookkeeping, and the session's
  Pinboard backdrop reference.
- `active` is one pointer to a context. Calls from tasks resolve
  `wimp_task_calling()->session` (c.task:435), so a background session's
  Wimp_OpenWindow touches only its own stack. Only these look at `active`:
  composite and redraw (c.redraw), the pointer and mouse (c.input,
  c.window `wimp_win_at`), the keyboard (c.keys, `keyboard_claim`), the
  vblank copy, the planes (c.planes), and the screenlock.
- Handles: the handle space stays global (a task keeping a handle across a
  switch is unaffected) but every handle lookup checks the window's
  session against the caller's; a foreign handle is BadHandle (&288), a
  foreign task handle BadTaskHandle (&298). That check is the guard against
  a missed list.
- Cooperative turn: moved into the context, so a translated task in session
  B queues behind B's cooperative tasks, not A's.
- Visibility generalises `wimp_screenlock_allows`: "owner's session is
  active and the screen is not locked, or the owner is the lock screen".
  The lock screen is a task of session 0 and is visible to all sessions
  while the machine is in the locked state, which keeps LockScreen 2
  working unchanged.
- Switch (under the Wimp lock): cancel menu and drag, take the caret out of
  the leaving session, set `active`, damage the whole screen, plane
  assignment forgotten (`wimp_planes_forget`), bump the input word. These
  are the steps `engage` and `everything_again` already do (c.screenlock:
  148 to 175, 98 to 104).
- Background composite is skipped; a background window's damage collapses to
  "whole window dirty" so the 512 rectangle damage list (GPUCompositor 2.1)
  cannot grow without bound.
- Broadcasts: see 5.1.
- Wimp_StartTask: starts the command in the caller's session (inherited id);
  nothing needs to change in programs.
- Task Manager and Wimp_Extend task walks (Wimp_Extend 6 to 10, 68): show
  only the caller's session, plus the machine's system tasks.

### 4.5  The leak test

A two-session host test (the Wimp has a test/ directory with host stubs,
Desktop/Wimp/test) runs two task sets and asserts, for every API that
returns a list, a handle or a message, that session A sees none of B's.
Every new Wimp list added later must add its case. This is what makes (b)
as safe as (a) in practice.

### 4.6  Translated 26 and 32-bit apps

They are tasks like any other (Users2 6.8): they get the session's ids and
variables from the inherited overlay and the session id, so Choices$Write,
Wimp$ScrapDir and friends are the right person's. Their cooperative turn is
per session. A translated program that holds the whole screen or writes
the shown page directly (the "direct screen programs" of GPUCompositor 2.1)
is FROZEN (stopped) while its session is in the background and resumed on
return; it would otherwise draw over the foreground session. Nothing in a
translated program needs to know.

---------------------------------------------------------------------------

## 5  Isolation

### 5.1  Messages and handles

- Wimp_SendMessage to 0 reaches only the sender's session, plus machine
  tasks (session 0) that asked for everything. A message sent to a task
  handle in another session is refused (BadTaskHandle). A message from a
  machine task (the Wimp, Users, a module) is machine-wide only for the
  kinds that are about the machine:
  - machine-wide: Message_ModeChange, PaletteChange, FontChanged,
    DeviceInserted and Removed, Sleep and Wake, Shutdown, TaskManager's
    own messages for the machine;
  - session-scoped: DataSave, DataLoad, DataOpen, DataRequest,
    ClaimEntity, DragClaim, Iconize, MenusDeleted, SaveDesktop, Quit and
    PreQuit for a log-off, Filer messages.
- Services stay global: they are module calls, not Wimp messages.

### 5.2  Clipboard and DataTransfer

RISC OS has no clipboard object: it is Message_ClaimEntity broadcast, so
scoping broadcasts to the session (5.1) makes the clipboard per session with
no other change. Linux apps: one WaylandServer per session, and the server
already holds exactly one selection (WaylandServer/c/server:3806). A
transfer's scrap file lives in the receiver's Wimp$ScrapDir, which is per
session from the overlay (Users2 5.1). `/tmp` stays the machine's, 1777
(Users2 5.1). The Search task's clipboard history is a session task, so is
per session.

### 5.3  Icon bar, Pinboard, Filer, Switcher, Notifications

One instance of each per session, started by the session's Desktop with the
session's ids, variables and id (2.2 trap). Each module keeps a small table
keyed by session id for what it holds: the Filer's `filer_queue` and its
open-directory state, the Pinboard's backdrop and icons, the Switcher's
task display, Notify's store (new: add the person to `notify_store_t` and
split the file by uid; Notify_Send takes the caller's session, Notify_Read
returns that session's). The icon bar window is per session context (4.4),
so Wimp_CreateIcon -1/-2 by a session's tasks go on its own bar. Filer
commands (`*Filer_Run`, `*Filer_OpenDir`) route to the caller's session's
Filer; from a machine task they go to the active session.

### 5.4  Filer windows, hourglass, pointer, caret

Filer windows are windows of that session's Filer task; they live in the
session's stack. The hourglass is one per screen: the Wimp saves and
restores it on a switch (on for session A does not show in B); programs of
a background session may turn it on, which sets its saved state only. The
pointer shape is per context and restored on switch. Menus and drags are
cancelled at the switch; the caret is taken from the leaving session
(engage already does this).

### 5.5  Global hardware: shared, owned, or per session

| Thing | Policy |
|---|---|
| Sound output | Shared device, one mixer. Streams are tagged with the opening task's session (SoundStream swi_open knows the task); background sessions' streams are MUTED, not paused (they keep draining so players do not stall), v1. Volume and mute are the active person's. |
| Microphone, camera | Owned by the active session; a background session's capture is stopped (silence, no frames) with the same recording indicator as for the active one. |
| USB input (keyboards, mice, gamepads, touchpads) | Shared; events go to the ACTIVE session only. Hidden Linux apps must not read raw HID (section 7, phase 7). |
| USB storage, discs | Machine-wide: shown in every session's Filer; access is by file permissions (Users2 6). |
| Printers, scanners | Shared; jobs and queues are by uid. |
| Network, Wi-Fi, VPN | Machine-wide; Configure pages admin-only as today. |
| Bluetooth | Input pairings machine-wide (so the keyboard reaches the lock screen); audio pairings per person (Users2 5.3): the active person's headphones connect on switch (v2; v1 leaves the connection). |
| Display | One head set. Mode and palette are not switched; a background session's mode request is held and applied when it is shown. |
| GPU | Shared; hidden Wayland clients keep their buffers but get no frame callbacks, so they idle. |
| Power | CPUPerf's session override (power-mode-session-override) applies to the ACTIVE session; a background session's override waits and reverts at its log-out. |

### 5.6  Background sessions: run, slow or pause

Setting (6.7): "Programs of people who are not at the screen":

- Keep running, at low priority (DEFAULT): the session's processes are
  reniced (+10, OS_Process 14) on leaving the screen and restored on return;
  its Wayland clients get no frame callbacks. Downloads, builds and music
  that is only muted continue.
- Keep running as normal.
- Pause (signal stop of every process of the session; `stopped` already
  exists): saves CPU and heat, but not memory, and a paused session cannot
  answer its message queue; offered, not default.

Always, whatever is set: programs that hold the whole screen or write the
shown page are stopped when their session leaves (4.6).

### 5.7  Linux apps and the shells

- One WaylandServer per session: the module's single `task` and
  `server_uid` become a table keyed by session; the kill-and-restart on a
  console change (module:299 to 312) goes. Socket path is already per uid;
  XDG_RUNTIME_DIR and WAYLAND_DISPLAY go into the session overlay instead of
  being machine-wide system variables (module:253 to 257). The Xwayland
  window manager (c.xwm) runs under its server. The server is a root task
  (WaylandServer/c/module:244) and so must be given the session id; its
  Wimp tasks inherit it, so client windows land in the right stack.
- TaskWindow (Desktop/TaskWindow) is a Wimp task, so it is in its session;
  the shell's environment comes from the overlay (PosixEnv$). `*Su` stacks
  are per session. A shell in session B started from SSH is not a desktop
  process and is unaffected.
- Second user in the same account: not possible (3.4).

---------------------------------------------------------------------------

## 6  Switching: what a person sees

Mock-ups are in 9. Paper (Modern) with the subtle warm focused title
(#F8F5E6 light, #3A382F dark, Andy 10/12/2026) and Classic in the 5.30
look; Classic must not be second class (modern-theme-decisions).

### 6.1  Where "Switch user" is

1. The Task Manager (cog) menu in the icon bar's corner: "Switch user" with
   a submenu, between "Lock screen" and "Log off" (Switcher/c/menus:312 and
   370). Submenu lists the people signed in, marked "signed in", then
   the others, then "Other user..." (Mock-up 1, Classic 1). Choosing one
   locks the screen and shows the lock screen with that person selected.
2. The status area: the quick settings popover (Doc.Plans.Notifications)
   gets a person row at its head: avatar, name, "Administrator, 2 other
   people signed in", and Lock, Switch user and Log off buttons (Mock-up
   1b), as GNOME and Windows put it.
3. The lock screen itself lists everyone (6.2): it is the place to switch.
4. Commands: `*SwitchUser [<user>]` (locks, then shows the lock screen with
   the person chosen) for Key$n; SWI Users_SwitchSession (&81E14). There is
   no Alt in the Wimp's key codes (LockScreen 4), so no default hot key.
5. "Users icon-bar menu": none exists today; none is added.

### 6.2  The lock screen with several people (Mock-up 2, Classic 2)

The existing "Screen locked" window (the log-in window with -lock) becomes
two-pane: on the left a list of every account that is not hidden, each with
an initial circle (account pictures do not exist yet, Users2 3.3b, so this is
a proposal), the name and a line: "Signed in, locked at 22:12", "Signed in,
4 programs", "Not signed in". On the right the chosen person, their status,
the password field (caret in it) and the buttons: Shut down... and
Unlock (own session) or Switch (another). Under the window: "Andy's programs
go on running while you are here." The clock and date stay. Classic keeps
the present window and its accounts menu, marking "(this screen)" and
"(signed in)".

### 6.3  Password

The same check as log-in (Users_Authenticate, sha512-crypt, 2 second delay,
doubling from the fourth failure to 32 s: Users2 3.3a). Choosing a person who
is not signed in logs them in beside the others: first run if it is their
first time, their PreDesk, then their desktop. A passwordless account may be
entered without a password but the list says "No password" (Mock-up 3 shows
the wrong-password state with the delay).

### 6.4  The transition

v1: cut. The outgoing session is locked, the lock screen composes (it is a
single task's windows, the existing path), the incoming session's windows
compose when the password is accepted. No half-way frame exists because the
Wimp lock is held for the flip (4.4). v2: a 200 ms cross-fade using one
transient snapshot of the shown page (about 8 MB at 1080p on the Pi); off
under "reduce motion". Never a slide or a cube.

### 6.5  Log out, switch user, lock, shut down

| Action | The session | Other sessions | Screen |
|---|---|---|---|
| Lock screen | stays, locked | unaffected | lock screen |
| Switch user | stays, locked, goes to background | the chosen one becomes active | lock screen then their desktop |
| Log off | ends: Message_PreQuit to ITS tasks only, its PostDesk, then its tasks, Wayland server, streams and RAM discs go | untouched | the lock screen listing the rest, or the log-in window if none |
| Shut down / restart | see 6.6 | closed | machine goes |

Log off no longer ends the Wimp when others are signed in: TaskManager_
Shutdown gains a session-scoped form, and Users restarts the Desktop only
when the last session ends. Hibernate and sleep keep every session; closing
the lid locks all of them.

### 6.6  Shutdown or restart with others signed in (Mock-up 4, Classic 3)

A box, titled "Shut down", with the warning badge and "Other people are
signed in", saying that shutting down closes their programs and unsaved work
will be lost, listing each person with their program count and whether a
program has said it holds unsaved work (taken from the Message_PreQuit round
if "Ask their programs to quit first" is ticked: they can cancel, as a
single-user shutdown can). Buttons: Cancel (default), Switch user..., and
the red "Shut down anyway". Only an administrator may force it (as in the
other systems, 1.1 to 1.3); for anyone else the red button is shaded and the
text says to ask an administrator (Classic 3). A single signed-in person
sees today's box. The same for restart.

### 6.7  Configure: Users (Mock-up 5, Classic 4)

A new section on the Users page (the Network page's pattern: a group with
rows, no tick-box grids): "Fast user switching":

- "Let several people be signed in at once" (on by default; off removes
  Switch user from every menu and makes the log-in window end the session);
- "Most people signed in at once": a popup; the greyed hint states the
  memory limit (2 on a 1 GB machine);
- "Programs of people who are not at the screen": three radios (5.6);
- "Lock the screen of the person who is leaving" (on by default; also forced
  on for any account with a password).
- A second group "Signed in now": person, since, programs, memory, with
  "Sign out..." for an administrator (asks, names the data loss).

Administrator only (wheel), written to the machine's Users settings (the
file the module reads, the place of which is decided when the page is
built).

### 6.8  Keyboard and accessibility

Everything is reachable from the keyboard alone: Tab through the list and
fields, arrow keys to choose a person, Return to switch, Escape to cancel
the prompt; the lock screen tells a screen reader which person is selected
(when one exists). No colour-only status: "signed in" is words.

---------------------------------------------------------------------------

## 7  Security

What is protected (privacy between people sharing a screen): a background
session cannot see the foreground screen, take its keys or pointer, read its
messages, clipboard or notices, or have its windows composed. What is NOT
protected, as Users2 2 already says: a hostile program in a session can still
call OS_Memory, enter modules and claim RMA. Fast switching must not be
described as a boundary against that.

| Risk | Control |
|---|---|
| Foreground pixels visible to the next person | the lock screen is composed alone, planes off, frame store holds only the lock screen (as LockScreen 2); incoming session composes only after authentication; remote viewers (VNC/RemoteDesktop) see the frame store, so they see the active session |
| Background session reads keys or watches the pointer | input goes to the active context only; raw HID and evdev (Linux apps) are blocked for background uids: phase 7, until then a hidden Linux app could read /dev/input and phase 7 is a release condition |
| Clipboard and notices leak | per-session broadcast scope (5.1), per-session WaylandServer, Notify keyed by session (5.3: today it leaks) |
| Scrap and /tmp | Wimp$ScrapDir per session (0700); /tmp is POSIX 1777 |
| Session left unlocked | always locked on leave (6.7), password to return; a passwordless account is not protected and says so |
| Session impersonation | login session id set only by root (3.2), Wimp_Extend session show is root-only (UserSwitching 4), so only the Users module switches; Users_SwitchSession checks the password itself |
| A module starting a task for the wrong person | every module start passes ids and session (2.2 trap); host test starts a Filer for B while A is active and checks the ids |
| Runaway memory in one session on a small board | a per-session soft limit is a later item (the OOM policy is not written); v1 refuses a new session when free memory is too low (section 8) |
| Wrong person's console | the * prompt and serial follow the active session (3.4); every switch, log-in and log-off is a serial log line (boot-shows-everything) |

---------------------------------------------------------------------------

## 8  Memory limits

All figures are assumptions to be measured in phase 0 on the boards (not
done here: the brief says not to touch the boards); formulas come from the
code.

- Shared and capped: Window buffers 96 MB (c.buffers:58), sprite pool 16 MB
  (c.buffers:70). Every session's windows live in them. A full-screen 1080p
  window is 8.3 MB, and a Wayland client costs about twice that (client
  shm plus the Wimp's shadow copy, GPUCompositor 2.1), so one full-screen
  Linux app per session is about 17 MB of the 96 MB. Two sessions with a
  couple of big windows each already approach the cap; the cap must be
  raised on the 4 GB Pinebook (the area grows on demand to AREA_MAX) and the
  hidden session's shadows are the first thing to review.
- Per session baseline: Filer, Pinboard (a full-screen backdrop sprite is
  8.3 MB at 1080p if kept whole: to check), Switcher, Notifications,
  WaylandServer and Xwayland window manager, plus the person's login
  programs. Unmeasured; phase 0 records free pages before and after the
  second session on both boards.
- The Pi has no swap or zram: ModernGaps A1 (tswap) is not on the boards.
  Chromium and LibreOffice on one 1 GB desktop already press it, so a
  second session with its own browser is not realistic until A1 lands. The
  brief assumed zram helps; today it does not exist.

Recommended limits (admin can lower, never raise past the memory cap):

| Board | RAM | Default max sessions | Hard cap | Note |
|---|---|---|---|---|
| Pi 3B/3B+ | 1 GB | 2 | 2 | 3 after A1 lands and phase 0 shows headroom |
| Pinebook Pro | 4 GB | 4 | 6 | |
| 8 GB and over | 8 GB+ | 6 | 8 | |

A new session is refused with an error box ("Not enough memory to sign
another person in. Ask someone to log off, or close programs.") when free
memory after reserving a baseline (set in phase 0) would be under 25 per cent
of RAM, whatever the maximum says.

---------------------------------------------------------------------------

## 9  Mock-ups

Made by Doc/Plans/FastUserSwitchingMockups/fus_mockup.py (Paper pieces from
Theme-design-0412/mockup.py; Inter font; the Classic drawer is the script's
own and approximates 5.30 greys, to be checked against a board screenshot
before the build). People, counts and times are invented for the pictures.
Written to /projects/riscos-64/Backups/fus-mockups:

| File | Shows |
|---|---|
| paper-1-switch-menu.png | the Task Manager menu with Switch user and its list |
| paper-1b-quick-settings.png | the quick settings popover with the person row |
| paper-2-lock-two-users.png (and -dark) | the lock screen with two people signed in |
| paper-3-password.png | the password prompt, wrong password with the delay |
| paper-4-shutdown.png | shutdown listing the other people (administrator) |
| paper-5-configure-users.png | the Users page: fast switching and who is signed in |
| classic-1-switch-menu.png | Classic: the menu |
| classic-2-lock.png | Classic: the lock window and its accounts menu |
| classic-3-shutdown.png | Classic: shutdown for a non-administrator |
| classic-4-configure-users.png | Classic: the Users page section |

---------------------------------------------------------------------------

## 10  Phases and tests

Test rule: the project's rule is real boards only, never QEMU (rules 09/12,
board-not-qemu); the brief for this design said "QEMU for most". This plan
follows the rule: HOST unit tests (the Wimp, Users and Notify have test/
directories that run on the build machine with stubs) and the boards for
anything the kernel, display or input does. If Andy wants QEMU back for
this, the host tests below move to it unchanged.

Sizes are rough agent-time (days of one agent): S 1 to 2, M 3 to 5, L 6 to
10; the total is an estimate, not a promise.

| Phase | Work | Size | Tests |
|---|---|---|---|
| 0 | Measure: free memory and processes for one and two signed-in people on both boards; audit every list and singleton the Wimp walks (the nine in 4.4); decide section 12 | S | board numbers recorded in this document; the audit list becomes the leak test's cases |
| 1 | Kernel: `login_session` field, OS_Process attribute bit 10 and reasons 24, 25; inherited by fork, chain, start; Start with ids+vars+session used by every module start | M | kernel self-test beside testcreds: set, inherit, setsid and su cannot change it, non-root refused; boards: TryBoot, `*SelfTest` twice (self-tests-run-twice) |
| 2 | Wimp contexts: task to session, per-session lists, visibility (generalising screenlock), broadcast scope and message classes, handle checks, cooperative turn per session, switch flip; no UI | L | host leak test with two sessions (4.5); two RunAs task sets on a board: A's windows, icons, messages and clipboard never appear in B; a log of every switch |
| 3 | Users module: session table, Users_LogOn beside, Users_SwitchSession (&81E14), Users_Enumerate sessions, session-scoped log-off, `*SwitchUser`, Service_UserSessionSwitched, `su_stack` per session; overlay extended (Wayland vars) | L | host tests on a RAMFS /etc (as selftest); board: log in two accounts, switch, log off one while the other runs; the * prompt follows the active session |
| 4 | Desktop programs per session: Filer, Pinboard, Switcher, Notifications and TaskWindow started per session with ids; module tables keyed by session; Notify split by person; Filer commands route by caller | M | host: Filer started for B while A active has B's ids; board screenshots: separate icon bars, Pinboards and Filer windows; A's notice never shown to B |
| 5 | Linux apps and services: WaylandServer per session (no kill-restart), frame callbacks withheld from hidden sessions, SoundStream session tag and mute, microphone and camera owned by the active session, power override per session | L | board: Chromium in A keeps loading while B is active, no sound, then resumes; Wayland clipboard A to B refused; audio and camera checks by ear and indicator |
| 6 | UX: Switch user menu, lock screen list, quick settings row, password prompt, shutdown warning, Configure page (Paper and Classic), `*Key` support, cut transition | L | built from the mock-ups, then compared pixel for pixel by screenshot on both boards (drive-the-ui-before-handing-it-over); Andy looks at the monitor (the-monitor-is-the-truth) |
| 7 | Hardening and v2: raw HID blocked for background uids, per-session memory soft limit, Bluetooth audio follow, lid close locks all, cross-fade, remote desktop behaviour, 24 hour soak with two sessions | M | hidden Linux app cannot read evdev; soak run with *TaskInfo trend; power-cycle recovery path (`*Unlock`) still works |

Order matters: phases 1 and 2 must both be proved on both boards before 3,
because sessions without the Wimp's scoping would show the second person
the first's windows (UserSwitching 6). A mistake in the log-in path can
leave a board at a log-in window nobody can pass: every Users change is
tried by TryBoot only, never installed alone (agent rules), and `*Unlock`
and the serial log are kept working throughout.

---------------------------------------------------------------------------

## 11  What changes from Doc.Plans.UserSwitching

- Session identity: UserSwitching tagged tasks with their "task group" in
  the Wimp; that is the POSIX group, which a program can change, so the id
  moves to the kernel (3.2).
- Per-session lists (4.4) as well as a visibility filter: UserSwitching had
  only the filter; a missed walk would leak, so lists are physically split
  and every handle is checked.
- Modules keep tables by session; the desktop's start must pass ids
  explicitly (the 2.2 trap, not in UserSwitching).
- Log off must not end the Wimp when others are signed in (UserSwitching 2
  said only "ends only that person's session").
- WaylandServer per session and the kill-and-restart removed (it said one
  socket per session in a line; the module's code is a single instance).
- Notify, microphone, camera, hourglass, cooperative turn, background
  policy and limits are new (5.3 to 5.6, 8).
- Estimate raised from "about two weeks" to about four.

---------------------------------------------------------------------------

## 12  Decisions for Andy

Each has a recommendation; none blocks phase 0.

1. Architecture: one Wimp with a context per session (4.3). Recommend yes.
2. Background programs default: run at low priority (5.6). Recommend yes;
   Pause stays an option.
3. Background audio: muted (macOS-like), not played aloud. Recommend muted.
4. Return to a session: always the password, and lock on leave on by
   default. Recommend yes; passwordless accounts are the person's choice.
5. Limits: 2 on the Pi 3 until swap or zram exists, 4 on the Pinebook (8).
   Do you want the Pi 3 to offer fast switching at all before ModernGaps A1
   (swap/zram) is merged? Recommend: ship it, limit 2, and merge A1 first
   if it is cheap.
6. One session per account, no guest sessions in v1. Recommend yes.
7. Account pictures: initial circles as in the mock-ups for now. Recommend
   yes; real pictures are a later item (Users2 3.3b).
8. Log off ends one session and the Wimp keeps running (6.5), with the log-in
   window returning only when the last person leaves. Recommend yes.
9. Screen mode and palette stay machine-wide (not switched per person).
   Recommend yes.
10. Remote desktop and VNC show the active session. Recommend yes.
11. Who may force a shutdown, or sign someone else out: administrators only,
    with the data-loss warning. Recommend yes.
12. Transition: cut in v1, cross-fade in v2. Recommend yes.
13. Testing: host tests plus the boards, no QEMU, as the project's rule says
    (section 10 note), even though the brief for this design said QEMU for
    most. Recommend following the rule.
14. A switch hot key: none by default (no Alt in the Wimp's key codes);
    `*SwitchUser` for Key$n. Recommend yes.

---------------------------------------------------------------------------

## 13  Files to change (for the build)

- Kernel: Kernel/c/cred, Kernel/c/osprocess (attribute bit 10, reasons 24
  and 25), Kernel/h/process.
- Wimp: c.task (slots, session), c.window (stack, icon bar), c.caret,
  c.input (menu, drag, pointer), c.message (scope), c.keys, c.redraw,
  c.planes, c.screenlock (generalise), c.wimp (turn), c.surface (Wayland
  tagging), h.wimp.
- Users: c.session (table, overlay), c.module (SWIs, SwitchSession, Enumerate),
  c.login (list and password), c.worker, cmhg/UsersHdr, Configure page.
- Desktop programs: Filer/c/module, Pinboard/c/module, Switcher/c/menus,
  c.shutdown and its Messages, Notify/c/module and c/store, TaskWindow.
- WaylandServer/c/module (table), SoundStream/c/module (session tag, mute),
  Camera, AudioInput.
- Docs: Doc.Plans.Users2 (the model section), UserSwitching (marked
  superseded by this), LockScreen 4, Allocations (new SWI, Wimp_Extend
  reason, OS_Process reasons, Service_UserSessionSwitched).
