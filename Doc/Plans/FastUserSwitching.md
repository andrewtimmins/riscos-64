# Fast user switching: several people signed in at one screen

Status: design and mock-ups, 10/12/2026 (branch tfus, from main e4779d5f7).
Approved by Andy 10/12/2026 with every recommendation in section 12.
Phases 0 and 1 done on branch tfus1 (from tpbfb): results in section 14.
Andy's brief: "fast user switching like windows/mac/etc".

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
  session id beside bits 8 and 9 (the word at +64), and by OS_Process 25
  (LoginSession; R2 the session) for an existing task or the console (R1
  -1); read by the same reason with R2 -1.  (This plan first said reasons
  24 and 25; 24 was already Describe, so phase 1 built one reason, 25, for
  both: see section 14.2.)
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
   the person chosen) for Key$n; SWI Users_SwitchSession (&81E15; &81E14 went to AdminFileOp first, 14.8). There is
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
| 3 | Users module: session table, Users_LogOn beside, Users_SwitchSession (&81E15), Users_Enumerate sessions, session-scoped log-off, `*SwitchUser`, Service_UserSessionSwitched, `su_stack` per session; overlay extended (Wayland vars) | L | host tests on a RAMFS /etc (as selftest); board: log in two accounts, switch, log off one while the other runs; the * prompt follows the active session |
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

---------------------------------------------------------------------------

## 14  Phase 0 and phase 1 results (10/12/2026, branch tfus1)

Built on tfus1 = tpbfb 156697e3f (the Pinebook's tree as Andy tests it)
with origin/tfus merged for this document. Tested in QEMU raspi3b (decision
13, as approved: QEMU plus the boards), RQ_HOME /projects/riscos-64/
qemu-fus, instances 23 (this branch) and 24 (the same image with tpbfb's
kernel, as the baseline). No board was touched.

Correction to section 0 and 8: zram is on the Pinebook (branch merge-zram,
in the tpb* trees) but not in main or on the Pi. The limits stay as
approved: 2 sessions on the Pi 3, 4 on the Pinebook Pro.

### 14.1  Memory for one more session

Measured with Tools/fus/fusmem (OS_ReadSysInfo 64 and every task's
OS_Process 4, 20 and 25), run by *WimpTask over rd, in QEMU (1 GB, 1024 by
768 at 32 bits a pixel; Pi card of tfus1 with !Unix but no ports build, so
no Linux GUI apps), idle desktop of the default account.

| What | Measured | Note |
|---|---|---|
| The person's desktop tasks (Free, Volume, Filer, Search, Task Manager, ResFiler, Pinboard, WindowScroll, Display, Notifications, Wi-Fi, Bluetooth, Printers, PhoneLink, Indexer: 15) | 4.2 MB application space at first start, 5.2 MB after a log-off and log-in (each task 0.2 to 0.6 MB) | *Tasks' figure, pages touched |
| Their private ranges (OS_VM) | 6.3 to 6.8 MB for the whole machine | MemoryTotals +64 |
| WaylandServer's server task | 0.5 MB | one per session in phase 5; Xwayland not started (no client) |
| A TaskWindow (window task and its CLI) | 0.7 MB (436 KB + 252 KB) | |
| Window buffers (shared 96 MB area) | Pinboard backdrop 1076 by 753 = 3.2 MB at 1024 by 768; 8.3 MB at 1920 by 1080; the icon bar and closed windows have none | *TaskInfo; every closed window holds no buffer |
| The Wimp's own context (tasks, windows, icons) | well under 0.1 MB | records in the RMA |
| RMA growth over a log-off and log-in | 25.6 to 27.6 MB (2 MB), and 34 MB once when a log-off raced the boot Desktop | not returned (heap) |

So one more idle session costs about 12 to 15 MB at 1024 by 768 and 17 to
20 MB at 1080p, nearly all of it the 15 desktop tasks and the Pinboard's
backdrop. Free memory with one session up was 655 to 690 MB of 960 MB in
QEMU. An idle second session is cheap on both boards; what fills memory
is what each person runs (one Chromium is 300 MB and more, LibreOffice
200 MB: app-starts-are-cache-bound), so the limits are about programs,
not sessions:

- Pi 3 (1 GB, no zram): 2 sessions, as approved. Two people each with a
  browser will not fit; the refusal rule of section 8 (under 25 per cent
  free after a 20 MB baseline) is the guard.
- Pinebook Pro (4 GB, zram on in tpb*): 4 sessions, as approved.
- The shared Window buffers cap (96 MB) is the first wall with 4 sessions
  at 1080p: four backdrops are 33 MB before any window is open. Phase 2
  should keep a background session's backdrop as the Pinboard's sprite
  (not a second buffered copy) or raise AREA_MAX on 4 GB machines.

Free-memory deltas (before and after a log-off) did not measure anything:
the RMA and the page cache do not give memory back, so the log-in window
shows less free memory than the desktop did. The figures above are per
task and per buffer instead. Not measured: the boards (to do with the
phase 1 board test, 14.6), a Linux client per session (no GUI ports on the
QEMU card).

### 14.2  Phase 1 as built: the kernel login session

- `process_t.login_session` (u32, 0 to 65535 used; Kernel h.process), set
  under the task's lock, read with an atomic load. Rules in one header with
  no kernel calls, h.loginrule, so the host test runs the same code; the
  kernel side in c.loginsession (h.loginsession).
- Inheritance: every start goes through `launch` (c.process), which gives
  the new task its starter's session, or the console's for a start with no
  calling task (a module's callback, the * prompt, the boot file), as
  cred_inherit gives the ids; a start with root's ids (attribute bit 7,
  RemoteDebug's commands) and *SelfTest's run (starts_as_root) get the
  machine's, 0. A chain is the same task and keeps its own (also set
  explicitly where c.process copies a chain's group and POSIX session). A
  fork's child takes its parent's (c.fork). There is no other way a task
  is made (process_create's three callers all launch through `launch`).
- Set: OS_Process Start attribute bit 10 (PROCESS_ATTR_LOGIN_SESSION, the
  word at +64 of the 72-byte block, checked in c.osprocess beside bits 8
  and 9), and OS_Process 25 (LoginSession): R1 the task, 0 the caller or
  -1 the console; R2 -1 to read or the session to give -> R0 the one
  before. Setting is privileged code only (the caller at EL1: a module or
  the kernel), never a program, root or not: &46D. That is stricter than
  OS_Process 23, on purpose: a program that became root by *Su or sudo in
  Sam's session cannot move itself or anything it starts into Andy's.
  Above 65535 is &453. Reading is anyone's (Linux's /proc/<pid>/sessionid
  is world-readable too). Changes are logged ("processes: N, name: login
  session X (was Y)", "the console's login session is X").
- Not changed by: setsid (OS_Process 9), setpgid, setuid and friends
  (OS_Process 21, 22), *Su and Users_SwitchUser (OS_Process 23 on the task
  or the console), sudo. Each is a case in the self-test.
- Reason 24 was already Describe, so the design's "24 set, 25 read" became
  one reason, 25, for both (section 3.2 corrected).
- *Tasks adds ", login session N" to a task's line when N is not 0, so
  the boot's *Tasks (everything 0) prints as before.
- Users (Programmer/Users): at log-in the console's login session becomes
  1 (SESSION_CONSOLE, h.users; c.session `session_set_login_session`), at
  log-off 0; Users_DesktopStart's `adopt_console` (c.module), which
  already gives the Desktop task the person's ids, now gives it session 1
  too. Since every desktop program is started from the Desktop's task
  (14.4), the Filer, Pinboard, Task Manager, Notifications, the task
  windows and everything the person starts are session 1; *SelfTest's own
  runs and rd's commands stay 0, and so does WaylandServer's server,
  which its module starts as root from a worker (phase 5 gives it the
  session with bit 10). Nothing reads the session yet: no
  behaviour changes. Users' self-test checks the console's session is 1
  while someone is logged in, 0 otherwise.
- Trap kept as it was: the credentials self-test sets the console's ids to
  1000 for a moment, and the new one sets the console's session to 7 for a
  moment; a module start in that window gets them. Both are put back.

Tests:
- Host: Kernel hosttest `lsesstest` (34 checks: start, chain, fork, root
  start, bit 10, the range, who may set, and a thousand mixed starts,
  forks and chains staying in one session). `gmake hosttest` in
  Sources/Kernel runs it with the others.
- Kernel self-test c.testlsess (`selftest_login_session`, at boot and from
  *SelfTest), with TestProg "lsess" cases (Kernel test c.testprog): the
  console's session set and read; a start with no calling task takes it;
  root's ids and *SelfTest's run give 0; bit 10 gives 42; starts, forks, a
  fork's background start and a chain keep it; setsid, *Su's OS_Process
  23 and setresuid leave it alone and a non-root task still passes it on;
  a root program sets none (own, console's, bit 10: &46D); 70000 is &453;
  privileged code reads a running task's and moves a sleeper from 11 to
  12; the console's put back; no task left over.

### 14.3  The Wimp walkers audit

Every list, singleton and piece of state the Wimp keeps, by file (all
under Sources/Desktop/Wimp), read on tfus1 (tpbfb 156697e3f) on
10/12/2026. "Session" means it moves into `wimp_session_t` (or is tagged
with a session and filtered); "machine" means one for everybody, by
decision or because it is the display; "active" means it belongs to
whichever session is on the screen and is reset or handed over at a
switch. The walks: the task list is walked in 10 places (c.wimp 9,
c.message 1) and the window stack (`wimp_win_stack()`) in 53 across 15
files (c.planes 11, c.wimp 8, c.redraw 7, c.desks 6, c.effects 6 ...);
`wimp_caretdata` is touched in 75 places (c.caret 35, c.keys 11,
c.desks 7, c.input 6 ...). Those numbers are the size of phase 2.

| State | Where | Class | Note |
|---|---|---|---|
| Task list, count, slots, task numbers | c.task:49, 58, 68, 69 | session | handle space stays global (4.4); slots[] is 128 for the machine, so 2 to 4 sessions share 128 |
| Wimp lock (ticket lock) | c.task:108 to 110 | machine | one lock, as now |
| Input word, waiter, bumps | c.task:362 to 364 | machine | bumped at a switch |
| Recorded messages (broadcast bookkeeping) | c.task:1054 | session | a recorded broadcast's recipients are one session's tasks |
| Broadcast walk | c.message:205, c.task:967 `wimp_task_broadcast` | session | Message_ClaimEntity (the clipboard), DataSave, PreQuit, ModeChange go only to the caller's session; Wimp-originated ones (ModeChange, FontChanged, PaletteChange) to every session |
| Message reference counter | c.message:64 | machine | numbers only |
| Window stack and icon bar window | c.window:67, 68 | session | the stack is one list today (h.wimp:499) |
| Window handles | c.window:75 | machine | handle space global, checked against the caller's session (4.4) |
| Icon bar layout and state | c.window:2177, 2382, 2572 to 2587, 2812, 2873 to 2876; c.input:95, 1940, 1941, 2108; c.barconf:61 | session | each session has its own bar |
| Modern bar's status area, clock | c.panel:140 to 168, 938, 1081 | session (layout), machine (clock text) | |
| Caret | c.caret:50, 57; c.icontext:67; c.keys:74; c.menu:583, 584 | session | the 75 uses above |
| Virtual desktops (*WimpDesktops) | c.desks:97 to 114 | session | desk_now and desk_caret per session; options (Snap, Keys) machine |
| Menu tree, dialogue, chain, reading | c.menu:193, 559, 570, 571, 2169; c.effects:803 to 806 | active | cancelled at a switch, as screenlock's engage does |
| Drags (window, icon, user, outline, autoscroll, snap) | c.input:84 to 245, 334, 335, 1128, 1129, 1534 to 1538 | active | cancelled at a switch |
| Pointer: last window, buttons, hover, shape, pending click | c.input:52 to 66, 1732 to 1736; c.frame:287, 288, 489 to 492 | active | pointer shape restored per session on switch-in |
| Keyboard claim, group, owner, Escape, waiting for room | c.keys:78, 92 to 102, 304, 593, 657 | active | keyboard_owner must be a task of the active session |
| Wayland key focus, pointer focus, grab | c.surface:2464, 2466, 2534 | active | |
| Surfaces and surface buffers | c.surface:224 to 254 | machine list, session tag | the Wimp's surface list is global; each surface needs its window's session for composition and frame callbacks |
| Cooperative turn | c.wimp:851, 855, 882 | session | a translated task in B queues behind B's (4.4) |
| Command window (VDU text in the desktop) | c.command:91 to 169, 860, 899 | session | owners[] are tasks; one window per session |
| Error boxes | c.errorbox:132 to 195 | session | NEW: a background session's error box must not show; it waits for switch-in (the box is drawn on the screen and takes the keys) |
| Screen lock | c.screenlock:59 to 63 | machine | generalised to "locked, holder" per 4.4; the lock screen is session 0 |
| Alt-Tab switcher panel | c.switch:73 to 81 | active | lists only the active session's windows |
| Overview, hot corner | c.motion:70, 71, 95 to 226 | active | |
| Opening in progress | c.open:79, 80, 662 | machine | transient, under the Wimp lock |
| Damage region, composite, blits | c.redraw:59 to 100, 268, 336, 677, 753 to 868 | machine (active composed) | background damage collapses (4.4) |
| Planes, pages, vblank worker, GPU present | c.planes:214 to 2829; c.pages:79 to 721 | machine | display path; composes the active session only |
| Effects (shadows, zoom, lens, translucency) | c.effects:71 to 2580 | machine | lens follows the active caret |
| Window buffers (96 MB) and Wimp sprite pool (16 MB) | c.buffers:82, 83 | machine | shared cap; see 14.1 |
| Sprite pools: ROM, *IconSprites, tool sprites, theme | c.sprites:196 to 888 | machine | *IconSprites from one person's !Boot is visible to all: harmless (names only) |
| Theme, palette, 3D colours, tool colours | c.theme, c.paint:108 to 3581, c.tiling:59 to 117 | machine | SURPRISE: the theme (Modern or Classic, light or dark) is in each person's Choices but held once here; see 14.5 |
| Screen mode, displays | c.wimp:85; c.displays:97 to 99 | machine | decision 9 |
| System font, icon bar definition | c.tools:51, 240, 241, 327 to 337 | machine | |
| Region pool | c.region:59 to 86 | machine | |
| Filters (Wimp_RegisterFilter) | c.filter:57 | machine | filters are modules; they see every session's polls |
| Text colours cache | c.textop:72 to 74 | machine | |
| Watchdog (Alt-Break) | c.watchdog:105 to 118 | active | offers to kill only active-session tasks |
| Counters, ended ring, rescue | c.wimp:570, 620, 636, 287 | machine | diagnostics |

Kept by other modules (per session unless said):

| Module | State | Where | Class |
|---|---|---|---|
| Kernel | console ids; console login session (new) | Kernel c.cred:56; c.loginsession | active (follows Users_SwitchSession in phase 3) |
| Users | `now` (the console person), *Su stack | Programmer/Users c.session:57, 61 | session (table in phase 3) |
| Users | log-off waits for the Wimp to have no tasks | c.module:537, 604, 729 (Wimp_ReadSysInfo 0) | SURPRISE: must become "this session has no tasks" |
| KernelLib desktopoffer | one NONE/CLAIMED/STARTED state per module, reset when the Wimp has no tasks | Lib/KernelLib h.desktopoffer:55 to 90 | session: one change here covers all 16 modules that offer a desktop task (Filer, Pinboard, Switcher, Notify, FileIndex, Display, WiFi, Bluetooth, PhoneLink, PrintSpool, KBFlash, Portable, WindowScroll, SoundControl, Free, Desktop) |
| Filer | request queue, offer | Desktop/Filer c.module:51, 123, 124 | session |
| Pinboard | its whole workspace `ws` (backdrop, icons) | Desktop/Pinboard c.module:49 | session (the task runs in the module: one workspace per session) |
| Switcher | offer, startup lines, shutdown state | Desktop/Switcher c.module:277, 278, 425, 426; c.shutdown:85 to 94 | session; Shutdown machine with the warning (6.6) |
| Notify | store, pollword, offer, watcher task, worker | Desktop/Notify c.module:84 to 103 | session (decision: per person) |
| WaylandServer | one server task, its uid, start count, keymap | Desktop/WaylandServer c.module:67 to 90; one selection c.server:3808 | session (table; no kill-restart) |
| TaskWindow | window tasks, the tabbed host task | Desktop/TaskWindow c.module:72, 73 | session |
| FileIndex | clipboard history (20 clips) | FileSys/FileIndex c.cliphist:77 to 86 | session: it lives in the search task, which is started per desktop, so it splits once the task does; until then it would keep one person's copies for the next |
| SoundStream | stream table | HWSupport/Sound/SoundStream c.module:115 to 117 | machine table, session tag (mute in background, phase 5) |
| Hourglass | one hourglass | Video/Render/Hourglass c.hourglass:186 to 204 | active: a background task's Hourglass_On must not show; now checkable by the caller's login session |
| DDEUtils | the throwback receiver, the command line | Programmer/DDEUtils c.module:94 to 96 | session |
| MessageTrans | open files | | machine (language is machine-wide) |
| Keyring, RAM discs, files | | | already per uid |

### 14.4  What the audit changes in the design

- 2.2's trap is narrower than written. The modules start their desktop
  programs from a `*Desktop_X` command, which the Desktop's own task runs
  with Wimp_StartTask, so OS_Process Start is called from a task of that
  desktop and the kernel already gives the new task that task's ids and
  (now) login session. Starting a second session's Desktop task in that
  session is enough for the Filer, Pinboard and the rest to land in it.
  Attribute bit 10 is still wanted for starts from a callback or a worker
  (WaylandServer's, Users' lock screen) and for robustness.
- desktopoffer (KernelLib) is the single place that decides "this desktop
  has had its Filer"; it must be keyed by session, or the second
  session's Desktop gets none of the 16 tasks.
- Users' log-off and desktopoffer both use "the Wimp has no tasks" to mean
  "the desktop has ended": with sessions that must be the caller's
  session's count (a Wimp_ReadSysInfo reason or a Wimp_Extend walk scoped
  as 4.4 says).
- Error boxes and the hourglass were not in 4.4's list: both draw on the
  screen for whatever task calls them, so a background task would show
  them on the active session's screen. They join the "active only" list.
- Virtual desktops (*WimpDesktops, c.desks) are per session state.

### 14.5  Surprises and questions for phase 2

- The theme (Modern or Classic, light or dark, the tool sprites and the
  palette that goes with them) is chosen in each person's Choices but held
  once by the Wimp (c.theme, c.sprites, c.paint, c.tiling). With decision 9
  (mode and palette machine-wide) the simplest rule is the same for the
  theme: machine-wide in v1, so Andy's Light Modern is everyone's while
  two people are signed in. Reloading it at every switch is possible but
  slow (tool sprites, icon sprites, tiles). Recommend machine-wide in v1;
  needs Andy's word since it was not in section 12.
- Error boxes and the hourglass draw on the screen for whoever calls them
  (14.4). Without phase 2 a background task's error box would take the
  active person's screen and keys.
- desktopoffer and Users' log-off both read "the Wimp has no tasks" as "the
  desktop has gone" (14.4); both need a per-session count from the Wimp.
- 128 Wimp task slots are for the machine; a desktop with 15 system tasks
  per session leaves about 70 for programs with 4 sessions. Fine, but
  worth a line in the limits.
- Log-off while the boot's Desktop task is still running its boot file
  (seen once in QEMU, instance 23's first log-off, 10/12): Users ends the
  person's tasks by uid, which ends that Desktop, the kernel then reports
  "the boot file could not be run: Stopped by *Kill" and runs a second
  Desktop, and two log-in windows came up. Kills are by uid, not by
  session, so phase 1 does not change it, but phase 3's session-scoped
  log-off should end tasks by login session and leave the boot's own
  Desktop to end itself.

### 14.6  Board test plan for phase 1 (not run: boards in use)

On each board in turn (Pi 3B+ 192.168.0.76, then the Pinebook Pro),
under /projects/riscos-64/boardlock.sh, TryBoot only (agent rules 09/12):
the coordinator merges tfus1 into the combined kernel, or an agent
TryBoots tfus1's own image with the board's current Loader. Nothing is
installed.

1. Build: `gmake` in Images/BCM2837 and Images/RK3399 from tfus1 (or the
   combined branch). Check the kernel contains `selftest_login_session`.
2. TryBoot with the boot-time self-tests on (no `selftest=off` on a
   board). Serial: the line "users: login sessions inherited by starts,
   forks and chains, set only by privileged code, and kept through setsid
   and *Su", and no "the login session self-test failed". BOOTLOG: 0
   FAILED. Confirm the new boot by the serial "armed at entry" line
   (rd-drop-kills-the-task).
3. Log-in: serial (or rd's log) shows "users: the console's login session
   is 1 (was 0)" after "the console has <name>'s ids", and "users: task N
   takes the console's login session 1" at Users_DesktopStart.
4. `rd cmd Tasks`: the Desktop, Filer, Pinboard, Task Manager, Notify,
   WaylandServer's clients, TaskWindows and anything started from the
   desktop end ", login session 1"; rd's own commands and the kernel's
   tasks started before log-in have none. For the memory figures of
   14.1 on the board, build Tools/fus/fusmem.c with the SDK, rd put it to
   $.Scratch and run `*WimpTask $.Scratch.fusmem /<disc path>/Scratch/m`,
   then rd get the file: every task's uid and session, and the totals.
5. `*SelfTest` twice from a TaskWindow (self-tests-run-twice): the login
   session checks pass both times, the total failures are those of the
   same board's current installed kernel (record that baseline first:
   *SelfTest on the installed kernel before the TryBoot).
6. Run as: Filer menu, Run as, another account: the program runs (Users
   log "runas"), *Tasks shows it with the other uid and still login
   session 1. *Su in a TaskWindow, then start a program: session 1.
7. Log off (Task Manager menu) and log in again: the console's session
   goes 0 then 1 (serial lines), the new desktop's tasks are 1, and
   nothing from the old one is left.
8. Lock screen (Task Manager, Lock): unlock with the password; nothing
   changes in *Tasks' sessions.
9. Leave the board on its installed kernel (reboot without TryBoot) and
   release the lock.

Pass: every step as written on both boards. Phase 2 does not start on the
boards until this passes on both (section 10).

### 14.7  Phase 2 as built: the Wimp knows sessions (10/12/2026, tfus1)

Branch tfus1 with origin/tinst merged (theme and icon fixes, UFS, Discs
page; not tmutex). Code in Desktop/Wimp c.session (new) and small hooks
elsewhere; the theme stays machine-wide in v1 (14.5, Andy's word).

How each item of the 14.3 audit came out:

| State | Now | Where |
|---|---|---|
| Task to session | `wimp_task_t.session`, the program's login_session (OS_Process 25) at Wimp_Initialise; logged "task X is login session N's" | c.task |
| Session shown | `active`: the first task of a session when none is shown takes the screen (log-in); the shown session's last task gone gives it back to 0 (log-off); Wimp_Extend 71 1 or *WimpSession -Show flips it | c.session |
| Window stack, Pinboard backdrop, Filer windows | one stack, tagged by owner; `wimp_win_shown` asks `wimp_session_allows` as it asks c.desks, so composite, planes, effects, pointer hits, keys, Alt+Tab and the overview pass over a background session's windows exactly as over another desktop's; the switch marks both sessions' windows as a desktop change does | c.window, c.desks |
| Icon bar | one window; an icon whose owner's session is not shown is laid out off the bar (`icon_absent`), Classic and the Modern panel; Wimp_Extend 69 lists only the caller's session's and the machine's | c.window, c.panel |
| Caret | the leaving session's kept in its context, put back on return; a background task's SetCaretPosition is kept, its GetCaretPosition reads its own | c.session, c.wimp |
| Virtual desktops | `desk_now` kept per session; a background session's new window opens on that session's desktop | c.desks |
| Menus, drags | cancelled at the switch; a background task's CreateMenu, CreateSubMenu and DragBox refused quietly (`wimp_screenlock_task`) | c.screenlock |
| Pointer, hourglass | pointer back to shape 1 and Hourglass_Smash at the switch; Hourglass ignores On/Off/Start/Percentage/LEDs from a program of a session not shown (Wimp_Extend 71 0, answered without the Wimp's lock) | c.session, Hourglass |
| Cooperative turn | one holder per session (`wimp_session_t.coop_holder`); the queue and wakes only within the session | c.wimp |
| Broadcasts, recorded broadcasts | within the sender's session plus the machine's tasks; the Wimp's own sent for the calling task's session; from a machine task the session shown; ModeChange, PaletteChange, FontChanged, ToolsChanged, Shutdown, DeviceClaim and DeviceInUse from the machine reach every session | c.task, c.session |
| Handle checks | one table in front of every SWI that names a window, icon or task (Open, Close, Delete, Redraw, Update, GetWindowState/Info/Outline, Create/Delete/Set/GetIconState, DragBox, ForceRedraw, SetExtent, WhichIcon, BlockCopy, SetCaretPosition, ResizeIcon, AutoScroll, TransferBlock, CloseDown with TASK, Extend 6-10 and 14, OpenWindow's behind): another session's is BadHandle (&288) or BadTaskHandle (&298); SendMessage to a task, window or icon bar icon likewise; GetWindowState's behind and Extend 6-10 skip other sessions' windows; GetPointerInfo tells a background task nothing is under the pointer; session 0 reaches everything | c.wimp, c.message, c.window |
| Error boxes | a background session's caller waits (no lock held) until its session is shown; a box up when its session leaves is hidden and its caret kept | c.errorbox |
| "The Wimp has no tasks" | Wimp_ReadSysInfo 0 counts the caller's session (the machine's caller all); Wimp_Extend 71 2 counts any session; desktopoffer (KernelLib) keeps its state per session (8 slots); Users' log-off waits for the console session's tasks | c.wimp, h.desktopoffer, Users c.module |
| Still machine-wide | theme, palette, mode, sprite pools, buffers, filters, region pool, watchdog, the command window (see open issues) | |

New interface (Doc.Plans.Allocations): Wimp_Extend 71 (0 shown, 1 show,
2 count, 3 a task's session, 4 the caller's) and *WimpSession [-Show n |
-Start n command] (root; a test launcher until phase 3: -Start moves the
caller into session n by OS_Process 25 for one Wimp_StartTask).

Tests:
- Host: Desktop/Wimp/test/drag leaktest.c, 58 checks, every case both
  ways (A's to B and B's to A): visibility and pointer hits, handles for
  windows, icons and tasks, GetWindowState's behind and Extend 7, 9, 10,
  the icon bar's layout and Extend 69, DataSave, DataLoad, ClaimEntity
  (clipboard), DragClaim, TaskInitialise/CloseDown, the machine-wide and
  session messages, the Wimp's own WindowClosed, the cooperative turn,
  caret kept and restored, menu and drag cancelled, desktops per session,
  error box visibility, task counts, the last task gone. dragtest,
  cornertest, icontexttest, desktest, closedowntest all still pass (the
  host build of c.desks no longer includes platform.h, which had broken
  them since 56a273809).
- QEMU (RQ_HOME /projects/riscos-64/qemu-fus, instance 25, raspi3b,
  first-run left with the default account "user"): the desktop came up in
  session 1 (14 tasks). Set A in session 1: *WimpSession -Start 1 RunAs
  user !Chars, !Draw (and later !Paint); set B in session 2: RunAs root
  !Paint, !Chars. Screenshots (scratchpad of this run, copied to
  Backups/fus-phase2/): fus-s1.png (A's desktop: Pinboard backdrop, A's
  Character map, the session's icon bar; B's window and icons absent),
  fus-s2.png (after *WimpSession -Show 2: only B's Character map and
  B's Paint and Chars icons, no Pinboard or Filer, which are session 1's,
  the plain backdrop), fus-s1-back.png (back to 1: as before),
  fus-s1-paint.png (Paint started in session 1 appears on session 1's
  bar). Each switch logged: "Wimp: login session 2 shown (was 1;
  *WimpSession -Show): 2 task(s) of it, 16 of the one left". About 2 s
  per flip in QEMU (rd's round trip included).

- QEMU *SelfTest, fresh boots side by side, the same card: instance 25
  (tfus1) 41 checks failed, instance 26 (kernel8-base.img, tpbfb's kernel
  before the tinst merge and phases 1-2) 39. The differences are the
  timing checks QEMU fails at random under load (2 ms sleeps, CPU shares,
  the hourglass going within 50 cs after Hourglass_Smash, which phase 2
  does not filter, "every task was let go" twice, a Filer viewer closing
  in 582 cs against 166) and 26's own Users check on the login session
  (its kernel has no phase 1). No Wimp, Filer, Pinboard or message check
  fails on 25 that passes on 26. The Wimp host tests (drag, corner,
  icontext, desk, closedown) all pass.

Open issues for phase 3 and later:
- The command window (c.command) is still one for the machine: a
  background session's program that prints outside a task window would
  open it on the screen shown. Wants an owner session per window, or the
  text held, before a second person signs in for real.
- Windows of WaylandServer's server task are session 0 (its module starts
  it as root): Linux apps show in every session until phase 5 gives each
  session its server.
- Hourglass: a session switched away while its hourglass was on is
  smashed, not saved and restored (5.4 says saved); calls are filtered,
  not remembered.
- The pointer shape is reset to 1 at a switch, not restored per session.
- Menus and drags of a background task are refused quietly (no error);
  Wimp_CreateMenu -1 from a background task still closes the menu up.
- *WimpSession -Start's Wimp_StartTask waited up to 16 s for the Wimp's
  lock in QEMU once (thread &87 held it; the same waits appear in the
  phase 1 baseline's log, 307 of them), not investigated further.
- !Draw started in session 1 had no icon bar icon in QEMU while !Paint
  did; not looked into (Draw is a 26/32-bit app).
- 128 task slots and 8 session contexts are machine-wide; a ninth session
  shares the machine's context (logged).
- Users still starts the Desktop in session 1 only (SESSION_CONSOLE);
  sessions 2 and up have no Filer, Pinboard or task manager until phase
  3 (Users_SwitchSession) and 4 (desktop programs per session).
- Pinebook Pro (192.168.0.141), TryBoot of tfus1's RK3399 Image
  (ADFS::HardDisc.$.Scratch.krel_fus2), never installed, 10/12 17:12-17:49
  under boardlock: the desktop came up in login session 1 (16 tasks,
  *WimpSession), the Filer, Configure, a Linux app (galculator), Classic
  and back to Modern Light all as before (Backups/fus-phase2 pb2.png
  Modern, pb3.png Classic, pb4.png Modern again). *SelfTest (from an Obey
  file by *WimpTask, output to $.Scratch.st_fus2): 17 checks failed on the
  TryBoot kernel, 16 on the installed kernel run the same way just after;
  the board has no serial line here, so which check is the extra one is
  not known (the TryBoot kernel also carries the tinst merge and phase 1).
  The board was left on its installed kernel.

### 14.8  Phase 3 as built: the Users module's sessions (10-11/12/2026, tfus1)

Tested in QEMU raspi3b (boards offline that night), RQ_HOME /projects/
riscos-64/qemu-tfus1, the card of qemu-fus/base.qcow2 with this branch's
kernel, instances 41 to 44. Evidence in Backups/fus-phase3 (screenshots and
instance 43's serial log).

As built:
- Programmer/Users h.sesstable, c.sesstable: the table alone (no SWIs), so
  the host test and the module's self-test check the same code. Up to 8
  sessions (the Wimp's contexts), ids 1 to 65535 never given twice until a
  restart, one per account, a *Su stack each, "global" for the session
  that holds the machine's variables (the first signed in when nobody
  was), the task of its Desktop, and when it was last shown, so that the
  active one's log-off goes back to the person who was at the screen
  before (6.5). h.account split out of h.users for the host build.
- c.session: the active session is the console's: its person (or the top
  of its *Su stack) has the kernel's console ids, its id is the kernel's
  console login session (OS_Process 25 -1). `session_read` gives a task of
  a signed-in session its own session's person (Sam's task manager logs
  Sam off, not whoever is at the screen); the * prompt and the machine's
  tasks get the active one. With nobody signed in, *Su keeps a stack of
  its own at root's prompt, as before sessions.
- Signing in beside (`session_log_on_beside`): a session that is not
  global; their Desktop started by OS_Process Start with their ids, their
  own variables (Users_RunAs's overlay plus Boot$ToBeLoaded,
  Boot$ToBeTasks, Desktop$File, PosixEnv$XDG_RUNTIME_DIR and
  PosixEnv$WAYLAND_DISPLAY for their uid, and Users$Session) and their
  login session (bit 10); the screen and the console become theirs first.
  The Desktop module, seeing Users$Session, leaves the machine's look,
  font, first run and splash alone and goes straight to offering the
  tasks; everything it starts is in the session (14.4).
- SWIs: Users_SwitchSession is &81E15, not the &81E14 of section 6 and 10
  (AdminFileOp had taken &81E14 on tfprop): R0 bit 0 R1 an id, else a
  name; R2 the password (the person's or an administrator's own; root and
  accounts with none need none) -> R0 the session. Someone signed in: their
  session is made active; someone not: signed in beside. Users_Enumerate
  R0 bit 30: the sessions (id, uid, flags active / caller's / global, name,
  since, Wimp tasks); accounts' flags bit 5 is "signed in". Users_ReadConsole
  R3 bit 2 more than one signed in, bit 3 a log-off of the caller's session
  pending. Users_LogOff bit 2: the caller's session's desktop has ended (the
  task manager says so itself); bit 3: end session R1 now, its tasks killed
  (root, an administrator or its person; decision 11, for a session in the
  background). Service_UserSessionSwitched &81C4A (R2 now, R3 before, R4
  uid) after every change of the active session.
- *SwitchUser [<name> [<password>]]: with no name the sessions (* the
  active one); with one, as SwitchSession, asking for the password at the
  prompt. *Users lists the sessions when there is more than one.
- Log-off by session, not uid (14.5): the task manager's Log off with
  someone else signed in sends PreQuit and Quit to its own session only
  (the Wimp's delivery rule for session-0 tasks now excludes them for that
  broadcast, leaktest case), skips Service_ShutDown, *ShutDown and
  Service_ShutDownComplete (Switcher c.shutdown, `session_only`), and calls
  Users_LogOff 4; Users waits for the session's tasks to be gone, ends the
  rest by login session, takes the session out and gives the console and
  the screen to the one shown before. The log-in window comes back only
  when the last person leaves. *Logoff of the active session with others
  signed in ends its programs too; *Logon with others signed in signs in
  beside them. The session's own Desktop task is left to end by itself.
- Users' self-test: the console's ids are the active session's person (or
  *Su's), the console's login session the active one's, and the table's
  cases on a table of its own. Host test test/sesstable: 25 checks (ids
  never reused, one per account, global and not, *Su per session, the
  active one's log-off goes back to the last shown, full table, last one
  out). `gmake test-host` in Programmer/Users runs it with sudoers' 45.

Found and fixed on the way:
- Deadlock (phase 2): KernelLib h.desktopoffer's Service_WimpCloseDown
  handler asked the Wimp (Wimp_Extend 71 3 and 2, which take the Wimp's
  lock) from a service call the kernel ran holding the RISC OS lock, while
  the Wimp's lock holder (NotifyApp, in c.planes read_limits) waited for
  the RISC OS lock. Seen in QEMU when a session's ten tasks were ended at
  once (instance 43, first run): the desktop stopped for good. The Wimp
  now reads the session and its count under its lock and passes them in
  R3, R4 with WimpCloseDown_Sessions in R5 (KernelLib h.services);
  desktopoffer uses those (commit aa310984e). The same sign-out after the
  fix: no stall.
- The one more *SelfTest failure on the Pinebook's TryBoot of phase 2
  (14.7, 17 against 16): most likely Kernel c.testlsess's last check,
  "every task was let go" (line 186 before the fix), which compared the
  machine's task count at once after *Kill -Force of its sleeper; a killed
  task is let go only when its threads have left their SWIs (c.process),
  and from *SelfTest the desktop's tasks start and end meanwhile. It
  failed at random in QEMU in 14.7. Now it waits up to 3 s and checks
  "no more than before", as c.testprogthreads does (commit aaa6ac0e9).
  Not proven on the board (no serial line there): the next TryBoot's
  *SelfTest should show the same count as the installed kernel.
- Draw's missing icon bar icon (14.7): not reproduced. On instance 43 !Draw
  started by *Filer_Run and a second by *WimpSession -Start 1 RunAs user
  both had their icons on session 1's bar, beside Paint's.

QEMU results (instance 43, kernel of commit 9813cb451's tree):
- Default account "user" signed in at first run: session 1, 14 tasks.
- `*SwitchUser sam` (no password, rd's root): "users: sam signed in beside
  the others: login session 2"; the Wimp showed session 2; sam's desktop
  came up with its own icon bar (HardDisc, Apps, Bin, Display, Configure,
  the status area), no Pinboard backdrop (p3c-sam.png; the Pinboard is
  one workspace for the machine until phase 4). *Tasks: session 1's 15
  tasks and session 2's 10 to 11 tasks, all named with their session.
- `*SwitchUser user`: back to user's desktop with its backdrop, Search and
  Printers (p3c-user.png); about 2 s.
- The * prompt follows the active session: fusmem -console read the
  kernel's console as uid 1001, login session 3 while sam was active, and
  uid 1000, session 1 after `*SwitchUser user`.
- Log off one while the other runs, both ways: sam's session ended from
  the background by Users_LogOff 8 (fusmem -end 2): 10 tasks of session 2
  killed, 0 left, user's 15 untouched and on the screen (p3c-after-end2.png).
  The active person's own log-off (Users_LogOff 1 then TaskManager_Shutdown
  9, the task manager's Log off): session 3's tasks quit, "1 other
  session(s) still signed in: the desktop goes on", the console and the
  screen back to session 1 (p3c-after-logoff3.png). On the first run (before
  the deadlock fix) the same was done for session 1 with sam's in the
  background: sam's desktop stayed and took the screen (p3-after-logoff1.png).
- Users_Enumerate's sessions: "session 3 uid 1000 flags 0 name user tasks
  14 / session 2 uid 1001 flags 1 name sam tasks 10".

*SelfTest twice (instance 44, the tree of commit a1e95ae7e's parent with
the fixes above, the boot's run on, then *SelfTest from an Obey file by
*WimpTask; the host was loaded, load average 14 to 23 on 8 cores, so the
timing checks fail freely):
- Boot run: 7 failed (a MessageTrans timing, the translator's JIT sound
  case, the SIGSEGV loop, the hourglass off at the end, font paint's
  bracket, DrawFile's two pixel checks: QEMU and load). The login session
  test 19 of 19, Users' self-test 0 failed.
- First *SelfTest: 38 failed: the same Pinboard, Filer, DrawFile and
  surface checks that fail on the baseline kernel in QEMU, plus load
  ones (four "every task was let go" in other tests, CPU time, interrupt
  latency, ArchiveFS's image close while the desktop's indexer had it).
  The login session test 19 of 19 (its "every task was let go" passed).
- Second *SelfTest: 25 failed, every one also failed by the baseline
  (instance 42, kernel8-base.img, tpbfb before phases 1 and 2, run the
  same way: 28 failed, of which 2 are that kernel's own Users check on the
  login session and 1 a timing). Nothing fails on tfus1 that passes on
  the baseline; Users' self-test 0 failed both times.

Open (phase 4 and later):
- The Pinboard (one `ws`), Free, WindowScroll and the Indexer started no
  task for session 2 (one workspace or one task each per machine); the
  Switcher module's shutdown state is one for the machine although each
  session now has its own Task Manager task (TaskManager_Shutdown worked
  for the active session, by luck of which task took it). Phase 4.
- *Filer_Run requests are one queue for the machine: session 2's boot
  items were run by session 1's Filer (*Tasks showed session 1's
  Filer_Boot while sam's desktop started). Phase 4: route by caller.
- A session signed in beside leaves the machine's variables to the first;
  when the first logs off, nobody holds them (the next to sign in beside
  does not take them over); the clock on the bar went from local time to
  the machine's after the first person's log-off.
- `logoff_pending` is one for the module: two sessions logging off at the
  same moment would race.
- Ending a session kills its Wimp tasks with *Kill -Force; they end
  "without Wimp_CloseDown". A Message_Quit to the session first would be
  kinder to unsaved work (decision 11 wants the warning; phase 6's UI).
- rd's *Logoff is refused (a task); the * prompt's own *Logoff with two
  signed in is untested.
- Once, on the first boot of instance 43, an rd *Users during the first
  run's account creation was followed by "OS_Module 7 ... Not a heap
  block" from FileSwitch and a kernel data abort in the RMA heap
  (c.heap:176, from RemoteDebug's malloc): not seen again in four boots;
  not known to be this branch's.
- Not done on a board: everything above (boards offline). Board test: as
  14.6 with, for phase 3, two accounts signed in by *SwitchUser over rd,
  the switch both ways, a background sign-out, the task manager's Log off
  of the active one, and *SelfTest twice; Users changes by TryBoot only.

### 14.9  Phase 4 as built: desktop programs per session (11/12/2026, tfus1)

Tested in QEMU raspi3b (boards not used: the Pinebook was Andy's that
night), RQ_HOME /projects/riscos-64/qemu-tfus1, the card of
qemu-fus/base.qcow2 with this branch's kernel, instances 45 to 48.
Evidence in Backups/fus-phase4.

How each module kept its workspace, from the original (reimplement from
the original: each module's 32-bit source read first):

| Module | 5.30's model | Here before | Now |
|---|---|---|---|
| Pinboard | one workspace (s.ModHead: mytaskhandle, backdrop, Icon_list, Buffered_list, options), one task claimed at Service_StartWimp while mytaskhandle is 0 | the same block, found by the task through the private word: one Pinboard for the machine, so session 2 had none (grey backdrop) | the whole workspace once per login session (KernelLib h.sessionblocks); the private word is the table; each session's task takes its own session's block; a new session's block starts with the machine's options and backdrop (PreDesktop's) |
| Free | one workspace (s.ModHead: task handle, windows list, poll word) and the filing systems' entry list | as 5.30 | the task, windows and poll word per session; the filing systems' entries stay one list for the machine; UpCall and Service_MemoryMoved mark every session's windows |
| WindowScroll | one workspace (c.cmodule: task handle, poll word, *WimpScroll settings) | as 5.30 | per session, settings from the machine's; the wheel's EventV wakes only the task of the session shown (Service_UserSessionSwitched), every session's before the first switch |
| Filer | one workspace (s.WkspEtc: the request queue, the option bytes, the viewers the UpCall handler marks) | one filerqueue_t: session 1's Filer ran session 2's boot items (14.8) | one queue per session; *Filer_Run, *Filer_Options, *Filer_Layout and *Filer_Thumbnails act on the caller's session's; UpCalls, Service_DiscDismounted and Service_FilerBadges reach every session's |
| Switcher | the shutdown state lives in the task (s.Switcher's workspace is the task's) | already a static of each task manager program, so per session; but *StartDesktopTask's list was one for the machine | the start-up list keeps the session it was asked in and runs when that session's desktop starts (the machine's before anybody signed in, by the next desktop) |
| Notify | RiscOS-64's own | one store, one poll word, one Notifications task | store, settings, poll word and watcher per session (5.3); every SWI works on the caller's session's, a machine program's on the session shown's |
| TaskWindow | RiscOS-64's own TaskWindow_Host | one tabbed host | one host per session |
| FileIndex (Indexer) | RiscOS-64's own | already per account and per desktop (desktopoffer); 14.8's "no Indexer in session 2" was the indexer starting late (QEMU: 25 s after the desktop) | unchanged |

The rule for "whose block" (5.3): the calling program's login session
(OS_Process 25); for a machine program (session 0) and the * prompt, the
console's, which is the session shown (desktopoffer_route_session).  A
session's block is made the first time it asks (its Desktop's
Service_StartWimp, or a command of one of its programs), marked ended at
Service_WimpCloseDown for its last task (from R3 to R5, no Wimp SWI from
the service: the 14.8 deadlock), and its slot taken by the next new
session, its block then freed.  Eight slots, slot 0 the machine's; a full
table shares the machine's.

Found on the way:
- Wimp_ReadSysInfo 20, which TaskManager_EnumerateTasks and the task
  manager's display read, listed every session's tasks: each person's
  task manager showed the other's tasks, and session 2's Printers found
  session 1's through Printers$Task and quit (QEMU, instance 45). It now
  lists the caller's session's tasks and the machine's; the machine's
  callers see all. Leak test, three more cases.
- Users' quit pass (below) reads that list, so for a caller that is a
  task of another session it finds none and falls back to the kill.

Phase 3's open items:
- Machine variables: when the session holding them (the first signed in)
  ends with others still in, they go to the session now shown, as if that
  person had signed in first (PreDesk, set_person, their environment,
  Service_BootChoicesVarsSet). QEMU: after user's session was ended from
  outside it, Choices$Write and Users$Name were sam's, and the log says
  "the machine's variables are sam's now (login session 2)".
- logoff_pending: one entry per session that asked (eight), not one flag.
- Ending a session (Users_LogOff 8, and the rest after a log-off) sends
  Message_Quit to each of its Wimp tasks and waits up to 3 s before *Kill
  -Force. QEMU: "8 Wimp task(s) asked to quit, 6 left to end"; Search,
  ResFiler, Pinboard, WiFi, Printers and the Display Manager did not
  quit in time (Pinboard and ResFiler ignore Message_Quit, as 5.30's do;
  the others not looked into).
- c.testcreds' "every task was let go" waits as c.testlsess does.

Tests:
- Host: KernelLib test.sessionblocks (20 checks, 0 failed: own block, never
  another's, the machine's fallback, a second block refused, an ended
  session's block kept until a new session needs its slot and then handed
  back, a full table); Wimp test.drag leaktest (with the task list cases)
  and the other Wimp host tests; Users test-host sesstable 25 of 25.
  "Filer started for B while A is active has B's ids" was phase 3's
  (Users starts B's Desktop with B's ids; desktopoffer offers B's desktop
  its own Filer).
- QEMU, instance 46 (kernel8-p4b.img): user signed in at first run
  (session 1), sam signed in beside (session 2). Each session: its own
  Free, Filer, Search, Switcher, Pinboard, ResFiler, WindowScroll,
  Display, NotifyApp, WiFi, Bluetooth, Printers, PhoneLink and Indexer
  (*Tasks). Screenshots:
  i46-s1.png (user's: Scratch pinned, a HardDisc viewer),
  i46-s2.png (sam's: the backdrop, Home pinned, an Apps viewer, none of
  user's; Printers on the bar),
  i46-s2-afterA.png (a notice sent in session 1 while sam is at the
  screen: no pop-up, no unread dot),
  i46-s2-afterB.png (one sent in session 2: sam's pop-up and dot only),
  i46-s1-back.png (back to user: user's viewer and pin, and user's own
  notice popping up now),
  i46-after-end1.png (user's session ended from outside: sam's desktop
  goes on, with Characters started by *Filer_Run from session 2 on sam's
  bar). Notify_Read in each session: session 1 lists only "For user (A)
  only", session 2 only "For sam (B) only". *Filer_Run from session 2:
  "Wimp: task Characters is login session 2's".
- *SelfTest twice (Obey file by *WimpTask, at the desktop, one person
  signed in), this branch (kernel8-p4b.img, instance 47) beside phase 3's
  last kernel (kernel8-p3d.img, instance 48) at the same time on the same
  host: 35 then 30 failed here, 34 then 31 there. Each failed check
  compared by its text (Backups/fus-phase4 f47.txt, f48.txt and both
  logs): the same Filer timing, surfaces, Wimp text and CPU idle
  failures on both, and the same Pinboard ones (the Pinboard task aborts
  at *Pin in run 1 on both kernels: a phase 4-independent fault, open).
  Seen here only, each once and in run 1 only: *RMLoad of a non-module
  gave another thread's error ("Inet$ResolversFixed not found", &124)
  instead of &100; OS_CallAfter's routine called on CPU -1; the SIGSEGV
  handler loop, which phase 3's runs (instance 44) also failed. None
  touches a module this phase changed; counted as the known intermittent
  kernel ones. The new check "the Pinboard has a workspace for the
  console's login session" passed both runs.

Open after phase 4:
- The task manager's Shut down with others signed in still reaches only
  the caller's session's tasks (decision 11; phase 6).
- Notices sent before anybody signs in stay in the machine's block (slot
  0) and are shown to nobody's list once a person's session exists.
- The quit pass is blind to another session's tasks when Users_LogOff 8
  comes from a task of a third session (Wimp_ReadSysInfo 20 filter);
  those tasks are killed without Message_Quit.
- Printers$Task and other <Task>$Task variables are machine variables:
  a program that finds "its" running copy through one can find another
  session's (Printers itself now sees only its own session's task list).
- Pinboard aborts at *Pin in the self-test (both kernels): to look at.
- Not done on a board: all of phase 4. Board test: as 14.8 and then, in
  each of two sessions, the icon bar, backdrop, a pinned file and a
  Filer viewer, a notice in one not seen in the other, *Filer_Run from
  each, ending the first person's session with the second's running,
  and *SelfTest twice.

### 14.10  Phase 6 as built: the switching UX (11/12/2026, tfus1)

QEMU only (instance 50, kernels kernel8-p6c to p6e.img in qemu-tfus1);
no board. Test accounts on the QEMU card: user (Andy Timmins,
administrator, logs in by itself), sam (Sam Taylor), jo (Jo Reed).
Screenshots are in Backups/fus-phase6, each "-qemu.png" beside the mock-up
of the same name. Pixel sizes compare directly: QEMU's 1024x768 and the
mock-ups' 1920x1080 are both 2 OS units a pixel.

What was built:
- Users_SessionSettings (&81E16, Users c.fusset): R0 0 reads R1 flags
  (bit 0 several people at once, bit 1 lock the leaver), R2 most at
  once, R3 the background policy (0 low priority, 1 as normal, 2
  paused), R4 the memory cap, R5 the RAM in MB; R0 1 writes R1-R3 (root
  or wheel). Kept as "fus:<flags>:<most>:<policy>" in /etc/users. The
  cap is 2 up to 1.1 GB, 6 up to 4.2 GB, else 8 (and SESS_MAX). A log-in
  beside the others past the limit, or with switching off, is refused
  (&-errors OneAtOnce and MostIn). The policy is stored only: applying it
  is phase 7.
- The lock screen (Users c.lockwin, template Lock in mklogin): one layout
  in both looks (Andy, 10/12: one layout). On the left everyone who is
  not hidden, each with a letter circle (colour by initial), the name and
  "Signed in · locked at 22:12", "Signed in · 4 programs" or "Not signed
  in"; on the right the chosen person, their status, the password field
  and Shut down... and Unlock / Switch / Sign in. A wrong password shows
  "Password not recognised." in red; from the third failure the button
  is shaded for a doubling wait with "You can try again in N seconds".
  With switching off only the locked person is listed.
- Users_Lock R0 bit 0 with R1 a name opens the lock screen with that
  person chosen; *SwitchUser <name> from a desktop task does the same
  (for Key$n); from root (rd) it still switches directly.
- Users_LogOff bit 4: end the session without the quit pass.
- Task Manager menu (Switcher c.menus): "Switch user" with a submenu
  (people signed in, marked "(signed in)", then the rest, a separator,
  "Other user..."), between Lock screen and "Log off <name>"; not there
  when switching is off.
- Shutdown with others signed in (Switcher c.fuswarn): from the menu,
  Ctrl-Shift-F12 or TaskManager_Shutdown, the warning opens first: the
  badge, "Other people are signed in", each person with their programs,
  "Ask their programs to quit first", Cancel (default), Switch user...
  and, for an administrator only, the red Shut down anyway. That ends
  each other session (Users_LogOff 8, or 8|16 unticked) and then carries
  on with the caller's shutdown. Fixes the 14.9 open item: seen in QEMU,
  "login session 2 (sam) signed out from outside it", "14 of sam's
  tasks ended", then the caller's shutdown to "ready to be switched off"
  (paper-4-after-shut-down-anyway-qemu.png).
- Quick settings person row (Notify c.notify): circle, full name,
  "Administrator · N other people signed in", Lock / Switch user / Log
  off. Switch user is shaded when switching is off.
- Configure, Users: the "Logged in" column is now "Signed in" ("Yes, at
  the screen", "Yes", "No"); a new "Switching..." button opens the "Fast
  user switching" dialogue (mkres FUS, c.userssetup): the option, most
  at once (arrows, capped), the greyed memory hint, the three policy
  radios, lock the leaver, and "Signed in now" (person, since, programs,
  memory from OS_Process 16's task records by OS_Process 25's login
  session) with Sign out... (Users_LogOff 8, asks first). Set and Sign
  out... are an administrator's. Driven in QEMU: Set wrote "fus:3:2:1";
  Sign out... of Andy from Sam's desktop ended Andy's 14 tasks and Sam's
  desktop went on.
- The cut transition: v1 switches by a plain cut (lock screen, then the
  other desktop); nothing animates. Seen in every switch above.

Measured against the mock-ups (pixels, from the same crop points):
- Lock (paper-2): window 780 wide (mock 777), title 39 high (40), list
  panel 275 x 350 (275 x 351) inset 15 (13), selected row 260 x 62
  (259 x 61), big circle radius 45 (45), field 365 x 29 (369 x 33),
  buttons 26 high (27), Shut down... 318 in (316), the default 645 in
  (643).
- Shutdown (paper-4): window 602 wide (600), badge 44 (42), list card
  inset 33 (32), row 54 (52), Cancel 99 x 26 (99 x 28).
- Quick settings (paper-1b): circle radius 20 (20) at 43 below the top
  (42), buttons 88 below the top (86).

Differences from the mock-ups, on purpose:
- The lock screen is one window in both looks (the later one-layout
  ruling), so Classic 2's old window and accounts menu are not kept.
- The password prompt (mock-up 3, a separate "Switch user" box) is the
  lock window's right-hand side; the note "Andy's desktop stays as it
  is..." is in the window, not under it.
- Shut down... stays shaded on the lock screen (the shutdown needs a
  person's session to run in).
- Shutdown warning: "(they can cancel)" and "1 may have unsaved work"
  are left out: nobody is at a background desktop to answer
  Message_PreQuit, so programs cannot cancel and unsaved work cannot be
  asked about. Shut down anyway is hidden for a non-administrator in
  both looks (Paper's rule; Classic 3 showed it shaded).
- The Configure section is its own dialogue from "Switching...": the
  Users page is full.
- The switch menu marks "(signed in)" after the name, not right-aligned.
- The quick settings note on muted sound is phase 5.

Open after phase 6:
- Up and Down on the lock screen did not move the choice in QEMU (keys
  sent by the monitor's sendkey; letters and Return did arrive). Not
  looked into: try a real keyboard on the board first.
- The Lock template's list icon had button type 0, which swallowed
  clicks on the rows; fixed (type 3) in p6e and seen: clicking Jo Reed's
  row chose her and the button became Sign in
  (paper-2-lock-row-clicked-qemu.png).
- In QEMU an icon bar click held for 0.15 s often does not open quick
  settings while the machine is busy; held for 0.6 s it does every time
  (the person row costs two Users_Enumerate passes when it opens).
- "Configure..." in the Task Manager menu runs Resources:$.Apps.!Configure,
  which is not in this ROM ("Filer: there is no object of that name");
  pre-existing.
- A frosted menu's backdrop is left on the screen where the shutdown
  warning opened over it (right of the window); pre-existing Wimp
  redraw.
- Switching sessions from rd (*SwitchUser as root) while the lock screen
  is up leaves the screen grey until *Unlock; real use goes through the
  lock screen and does not hit it.
- *SwitchUser from a Key$n string was not driven (it is the same call
  as the menu's, which was).
- Board: all of it. On the Pi and the Pinebook: the menu, the lock
  screen with three people (mouse and keyboard), a wrong password three
  times (the wait), the quick settings row, Configure's dialogue, and an
  administrator's Shut down anyway with another session up; Andy looks at
  the monitor.

### 14.11  Phase 5 as built: Linux apps and services per session (11/12/2026, tfus1)

QEMU only (instance 51, kernel8-p5a.img in qemu-tfus1, its card a copy
of instance 50's with the three test accounts); no board. Evidence is in
Backups/fus-phase5.

What was built:
- KernelLib h.sessionshown (new): `session_hidden(own, shown)` (true only
  when both are real sessions and differ: session 0 is never hidden) and
  a small per-session value table (8 entries, spinlocked) used by
  CPUPerf. Host test Lib/KernelLib/test/sessionshown: 27 checks, 0 failed.
- Users: Service_UserLoggedOff now gives R4 the login session that ended
  (R2 uid and R3 name as before), so a module can drop per-session state
  without asking Users. A session signed in beside gets
  PosixEnv$XWAYLAND_DISPLAY ":<100+session>" in its overlay.
- WaylandServer (c.module rewritten): a table of up to 8 servers, one per
  login session, keyed by session. Service_StartedWimp (issued by each
  session's Desktop task) asks for the caller's session's server; the
  worker starts it with OS_Process Start attribute bit 10 so the server
  is that session's task, for that session's person (uid, runtime
  directory /dev/shm/run/<uid>, X display :<100+session>). Nothing is
  killed and restarted on a switch. Service_UserLoggedOff R4 stops only
  that session's server; ProcessEnded frees the slot. Session 0 (nobody
  signed in, the boot) keeps the old behaviour. The machine's
  PosixEnv$WAYLAND_DISPLAY and XDG_RUNTIME_DIR follow the session that
  holds the machine's variables only. *WaylandServer Start, Stop and
  Desktop On act on the caller's session (from the * prompt, the shown
  one); *WaylandServer Status lists every server and marks the shown one.
- WaylandServer (c.server): each server knows its own login session
  (OS_Process 25, R1 0) and checks the session shown (R1 -1) on its
  125 ms tick. While hidden, SURFACE_FRAME events and the late-callback
  tick keep frame callbacks back (counted); when shown again they are all
  answered at once. Log lines: "login session N is not shown: frame
  callbacks withheld until it is" and "login session N is shown again:
  frame callbacks answered for W window(s), K kept while hidden". A
  client's uid must be the server's person's, not the console's. The X
  window manager tries display numbers from the one it was given.
- Clipboard: isolated by construction. Each session's clients reach only
  their own session's server (their own socket under their own runtime
  directory, and the server refuses any other uid); the server's Wimp
  bridge (Message_ClaimEntity, DataRequest) is its own session's task, so
  its broadcasts stay in that session (14.7's broadcast rule).
- SoundStream: each output stream records the login session of the task
  that opened it. While that session is not shown the handler mixes it
  with SharedSound's mute flag: samples are still taken (the player keeps
  draining, decision 3) but nothing is heard; the bytes are counted.
  Service_UserSessionSwitched logs "SoundStream: login session N shown
  (was M): X stream(s) muted, Y heard". SoundStream_Info returns R6 muted
  bytes and R7 the stream's session; *SoundStreams shows "login session
  N (not shown: muted)" and the muted count. Input (microphone) streams
  of a hidden session get silence (zeros), the same counters.
- Camera: Camera_Frame and the V4L2 read and dequeue paths give a hidden
  session's program no frame (counted; *CameraInfo prints "Frames refused
  to programs of a login session not shown").
- CPUPerf: the session power mode (*CPUSpeed Session, CPUPerf_Settings 6)
  is stored per login session; the shown session's mode is in force, the
  system's for a session without one. Switching logs "CPUPerf: login
  session N shown: mode X (its own/the system's)"; Service_UserLoggedOff
  R4 drops the ended session's mode (power-mode-session-override).
- Notify: quick settings shows Mock-up 1b's "Sound of other people is
  muted while you are here" under a rule while anybody else is signed in
  beside (message token Muted). Built (kernel8-p5b.img) but not seen on
  the screen: on that boot, in sam's session, the desktop stalled (below)
  before the popover would open.
- wl-frames (new test client) counts frame callbacks a second; wl-clip
  takes -o FILE, since a program in another session has no window of the
  caller's to write in.

Host tests: WaylandServer `gmake test` all passed, including a hidden
session (fake OS_Process 25): wl-frames got 1864 callbacks in 0.8 s
shown, 0 in 1.5 s hidden, and its next one 3 ms after being shown again.

QEMU, instance 51 (serial log i51-switch-tests-serial.log):
- A = session 1 (user), its server "task 103, for uid 1000, login
  session 1 (the machine's variables)", X display :101. wl-frames ran in
  A as user at 3 to 19 callbacks a second (QEMU's Wimp pace).
- `wl-clip copy SECRET-A-1234` in A; a paste in A gave it back
  (i51-a-paste-in-a.png).
- *SwitchUser sam: sam signed in beside as session 2. "WaylandServer:
  login session 1 is not shown: frame callbacks withheld until it is";
  wl-frames went on running and printed "0 frame callbacks (total 899)"
  every second while B was shown.
- B's own server: "started, task 160, for uid 1001, login session 2" on
  /dev/shm/run/1001/wayland-0 and X display :102, A's still running;
  *WaylandServer Status listed both.
- Paste in B as sam (RunAs sam, session 2, sam's socket): "client wlclip2
  connected, uid 1001", and wl-clip said "the clipboard has no text"
  (paste-b-while-a-holds.txt): A's text did not reach B.
- Sound: sstone (a SoundStream tone) started in A and in B. With B shown,
  *SoundStreams: "task 217, login session 1 (not shown: muted)" and
  "task 221, login session 2" (soundstreams-b-shown.txt); back in A the
  other way round (soundstreams-a-shown.txt), and "SoundStream: login
  session 1 shown (was 2): 1 stream(s) muted, 1 heard". QEMU's raspi3b
  has no sound output (SharedSound never fills: "fills 0, played 0"), so
  the muted byte count could not grow here; the counter is a board check.
- CPUPerf: *CPUSpeed Session Powersave in A and Performance in B, then
  each switch logged "CPUPerf: login session 1 shown: mode Powersave (its
  own)" and "login session 2 shown: mode Performance (its own)". QEMU has
  no clock control, so only the bookkeeping is seen.
- Back to A (*SwitchUser user): "login session 1 is shown again: frame
  callbacks answered for 1 window(s), 0 kept while hidden" (wl-frames
  was waiting on its one callback, which the tick answers), wl-frames
  counted again (3 a second), "login session 2 is not shown", and a paste
  in A as user still gave SECRET-A-1234 (paste-a-after-return.txt,
  i51-a-back.png).

Lock screen Up and Down (open from 14.10): the cause is not the lock
screen. lockwin_key handles &18F and &18E and the Wimp passes them on
(no K in the field's validation), but no keyboard driver puts a cursor
key into the keyboard buffer: the USB key map (HWSupport/USB c.keymap)
has no entries for HID usages &4F to &52 (its own comment calls the
cursor and function keys "the next slice"), the Bluetooth and Virtio
drivers use the same map (VNCServer c.input gives Up a low-level key,
&59, but no character). On 5.30 the kernel's key handler, fed by KeyV,
puts &8C to &8F in the buffer, and RDCH (s.PMF.key 1173-1215) turns
them into NUL and the code under the Wimp's *FX 4,2 and key bases of 2
(Wimp02 resetkeycodes); our kernel has neither the key bases nor that
step, and our Wimp does not set *FX 4,2. So every desktop program
misses the cursor keys from a real keyboard, not just the lock screen. Not fixed in phase 5: it is the
kernel's RDCH, the Wimp's resetkeycodes and four drivers, all shared,
needing the full test runs; a task of its own.

*SelfTest twice (Obey file by *WimpTask, at the desktop, one person
signed in), this branch (kernel8-p5a.img, instance 51) beside phase 6's
last kernel (kernel8-p6e.img, instance 52) at the same time, same card
copy, host load average about 21 on 8 cores (logs selftest-p5a-51.log,
selftest-p6e-52.log; failed checks by text, timings blanked, f51.txt,
f52.txt):
- p6e: 35 then 32 failed.
- p5a: run 1, 36 failed. Run 2 stopped in the LinuxSubsystem test after
  3 failures: LinuxTest forked, the child "ended with exit code 42", and
  the parent stayed "waiting" for hours (*Tasks; the desktop and rd went
  on). No kernel, CLib or LinuxSubsystem file differs between the two
  kernels (git diff abebbd942..HEAD), so this is the kernel's
  intermittent child-wait, not phase 5; it did not happen in run 1 or on
  p6e. Phase 3 and 4 logs show the same family (the SIGSEGV loop, a
  lost wake).
- Failed on p5a and not on p6e (12): seven Filer timings ("within half a
  second": showed in 57 to 728 cs), the idle tick, a worker's wake
  count, a centisecond timer, and "a return code over Sys$RCLimit is an
  error" and "the next piece comes from memory", both of which also
  failed on phase 3's and 4's kernels (Backups/fus-phase4). 22 failed on
  p6e and not here. Nothing that passes on p6e fails here for a reason
  in a module phase 5 changed. The kernel's own login-session checks
  passed; they flip the console's session to 7 and back, and the
  WaylandServer logged "login session 1 is not shown" and "shown again"
  each time, as it should.

Open after phase 5:
- Cursor keys (above): drivers, kernel RDCH key bases, Wimp *FX 4,2.
- On the p5b boot (host load average 31 on 8 cores) the Wimp's lock was
  held for minutes by WindowScroll, itself blocked on a kernel mutex in
  FileSwitch (thread dumps in i51-p5b-wimp-lock-stall.log); the first p5a
  boot showed the same shape (Search holding the Wimp's lock waiting for
  FatFS) and a restart cleared it. A Wimp task doing file I/O with the
  Wimp's lock held; no phase 5 module is in either chain. To look at.
- A program started by *RunAs with no window (wl-frames from rd) writes
  to the VDU, which draws over whatever desktop is shown, either
  session's; after a screenful of it the lock screen did not repaint on
  that boot (i51-lock-not-redrawn.png), and drew normally on a fresh
  boot. Pre-existing; RunAs children should get a task window or a sink.
- Programs started in session 2 by root (*WimpSession -Start 2) get the
  machine's variables, so session 1's WAYLAND_DISPLAY; sam's own desktop
  tasks get the overlay and sam's socket. Only matters for root.
- From rd, *Set PosixEnv$... leaves a trailing space in the value (the
  root paste failures in the log, ENOENT); *SetEval "..." does not.
- Xwayland per session: the display numbers are given and published, but
  Xwayland itself was not started in QEMU.
- Board: all of it. On the Pi and the Pinebook: Chromium (or foot) in A
  keeps running while B is shown and paints at once on return; a tone or
  music in A is not heard while B is shown and the muted count grows,
  and is heard again on return; the microphone gives silence to A's
  recorder and the camera no frames to A's program while B is shown (the
  camera lamp and *CameraInfo); CPU clocks follow each session's power
  mode on switch (*CPUSpeed); the quick settings note with two people
  signed in; Andy listens and looks at the monitor.
