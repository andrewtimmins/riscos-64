# 5. Translated modules

## Introduction

32-bit modules (and 26-bit ones, chapter 7) are never run in the kernel
(`Doc/Interface/Desktop`, rule 6). They live in the **shared 32-bit module
area** (chapter 3), one copy for every translated task, as one copy in the
RMA serves every program on RISC OS 5.30, and their code is interpreted or
translated **in a translated task**, holding one lock for the whole
32-bit world:

- a SWI or * command from a translated task runs in that task;
- what has no translated caller (a module started or killed for *RMLoad
  and *RMKill from native code, a * command from the * prompt, an Obey
  file or a native program, a service or vector call from native code
  with no translated caller, a ticker or callback) runs in the **host
  task**, `Translator -host`, started the first time it is needed and
  kept (`Sources/Programmer/Translator/c/host`);
- entering a module (OS_Module 2, which `*BASIC` does) makes the calling
  translated task the module, or, for a native caller, a new translated
  task (`Translator -enter`).

Each module is also in the kernel's chain (OS_Module32 2), so `*Modules`
lists it "(32-bit)" or "(26-bit)" at its address in the area,
`*RMEnsure` reads its version, `*Help` reads its help and its SWI names
are known (`Sources/Kernel/c/module`, `foreign_add`).

Native modules come first: a 32-bit module is never loaded over a native
module of the same title. RiscOS-64's native modules report the RISC OS
5.30 version of the interface they implement, so the `*RMEnsure`s of
5.30's `!Boot` and of applications find them and softload nothing; an
`*RMLoad` of a 32-bit module of a native title is refused quietly (logged
once) and the native module stands as what was loaded
(`Sources/Kernel/c/module`, `load_file`; `Doc/Interface/ABI`, "32-bit
modules beside native ones"). OS_Module 10 of an RMA copy of a native
module from 32-bit code (5.30's `!ThemeDefs` patching TaskManager) is
refused the same way.

## Overview

### Where a piece of 32-bit module code runs

| Caller | Request | Runs in | Source |
|--------|---------|---------|--------|
| translated task | SWI in a 32-bit module's chunk | the caller | `c/mod32`, `mod32_swi` |
| translated task | OS_CLI of a 32-bit module's command | the caller | `c/mod32`, `mod32_cli`, `mod32_command` |
| translated task | *RMLoad (OS_Module 1) | the host, through the kernel's handler | `c/host`, `host_handler` (REASON_LOAD) |
| translated task | *RMKill (OS_Module 4) | the caller, in its own thread | `host_handler` (REASON_KILL) |
| translated task | OS_Module 10, 11 | the caller | `c/mod32`, `mod32_add_area`, `mod32_copy_area` |
| translated task | OS_ServiceCall, or any service the OS issues in its thread | the caller (after the native modules) | `c/host`, `service` |
| translated task | a vector it calls (native SWI that calls a vector) | the caller | `c/host`, `tr_vector` |
| native code (any thread that may wait) | *RMLoad, *RMKill, a command, a service, a vector | the host task | `c/host`, `ask_host`, `do_request` |
| native code that may not wait (timer thread, legacy interrupt thread, holder of a lock 32-bit code may want) | a service | posted for the host to make later; the caller sees it unclaimed | `later_post` |
| same | a vector | passed on unclaimed | `tr_vector` |
| native code | OS_Module 2 (enter) | a new task, `Translator -enter`, in the caller's place | `enter_for` |
| the timer (via the host) | OS_CallAfter / CallEvery routine | the host task | `run_tickers` |
| any | OS_AddCallBack routine | the host task | `run_callbacks` |
| SoundDMA | level 1 / level 2 sound handler | the sound task | `c/sound` |
| FileSwitch | a 32-bit filing system's entry | the caller if translated, else the host | `c/fsthunk` |

### The host task

```mermaid
sequenceDiagram
    participant N as Native caller (e.g. * prompt)
    participant K as Kernel (c/module)
    participant H as host_handler (Translator module, EL1, caller's thread)
    participant R as Request block (module statics)
    participant T as Host task "Translator -host" (EL0)
    N->>K: *RMLoad file / *Cmd / service
    K->>H: OS_Module32 handler: X0 reason, X1.. args
    alt caller is a translated task (service, kill, vector)
        H->>H: run it in the caller's own thread
    else caller may not wait (OS_Process 15 = 0)
        H-->>K: service: post for later, return unclaimed
    else
        H->>R: take block (futex), fill request
        H->>T: start host if needed (OS_Process 1, detached), kick futex
        T->>T: area_lock, bridge_call 32-bit code (SVC mode)
        T->>R: reply, done++
        R-->>H: wake
        H-->>K: result / error
    end
    K-->>N: return
```

The request block is in the Translator module's statics, which every
task sees at the same address (a module's writable data is shared and
readable and writable at EL0, `Doc/Interface/ABI`); waits are shared
futexes. One request is handled at a time (`rq.busy`).

- The host is started with `OS_Process 1, "Translate -host"`, in the
  background and detached, and given 20 s to become ready
  (`host_ensure`).
- A translated caller that holds the 32-bit world's lock **lends** it to
  the host while it waits, so a module's command that loads another
  module does not wait for itself (`ask_host`).
- A command run by the host writes where its caller's output goes: the
  caller's OS_ChangeRedirection handles and, with OS_Process 19, its
  standard input and output (a task window included) (`do_request`).
- The host never asks itself: its own native SWIs that come back to the
  kernel's handler are done directly in its thread (`host_itself`).
- If the caller is being stopped while it waits, it stops waiting; the
  host finishes the request and lets go of the block and any lent lock
  itself (`request_done`).
- A fault or error in 32-bit code the host is running ends that request
  with the error and the host goes on from its loop (`host_recover`;
  `c/bridge`, `bridge_raise`, `machine_exception`). What the faulting code
  had claimed in the area is not given back.
- During `*Translate -reset` a native request gets &1E5 "The 32-bit
  modules are being restarted (*Translate -reset)", and services are not
  claimed.

Errors the host path can give (`c/host`): &1E5 "The translator's host
task could not be started"; &1E5 "A 32-bit module's code asked the host
for what only the host could do"; &1E5 "The translator's host cannot be
waited for here (a ticker, an interrupt handler, or the holder of a lock
others' code may want)"; &102 "Module not found"; &1E5 "32-bit modules
need the translator, which is not running" (kernel,
`Sources/Kernel/c/module`, `foreign_call`).

## Technical details

### The 32-bit world's lock

`h/area`, `c/area`.

- One lock for all 32-bit module code, in the shared area's header: the
  owner is a **task id** (OS_Process 5), re-entrant by the owning task
  (`depth`), with a `contended` mark; waiters wait on a shared futex on
  the owner word with a 0.1 s timeout and look again.
- Taken by: every entry into a module (SWI, command, service,
  initialisation, finalisation, vector claimant, ticker, callback, filter,
  filing system entry, sound handler), and every change to the area's heap
  or tables.
- **Not held** while a translated program runs its own code, so programs
  run side by side on different CPUs.
- **Let go of** across every native SWI made from 32-bit code
  (`bridge_native_swi`, `socket_swi`, Wimp_Initialise, Wimp_DragBox), and
  taken back to the same depth after (`area_unlock_all`, `area_relock`).
  So a module that calls the OS can be entered again meanwhile by another
  task, as on 5.30 it could be entered from a vector, callback or another
  task's Wimp_Poll.
- A task that dies holding the lock (killed in a module's SWI) gives it
  up by dying: whoever next waits finds the owner gone
  (`translator_task_alive`, OS_Process 4) and takes it.
- An error raised to a program's error handler abandons any module SWI in
  progress and lets go of the lock (`reset_to_user`).

This is how translated modules are serialised against SMP: at most one
CPU runs 32-bit module code at a time, between native SWIs. A module
written for single-tasking RISC OS sees the same guarantee it had: its
code is not re-entered except where 5.30 would have re-entered it (from a
SWI it makes to the OS).

### Module header and kind

The header is RISC OS's (PRM 1-205): +0 start, +4 initialisation, +8
finalisation, +&C service, +&10 title, +&14 help, +&18 command table,
+&1C SWI chunk, +&20 SWI handler, +&24 SWI decoding table, +&28 decoding
code, +&2C messages, +&30 flags word offset (`c/mod32`, header comment).

- **32-bit** (`mod32_is_32bit`): length at least &34; the SWI chunk a
  valid chunk number; +&20, +&28, +&2C, +&30 word-aligned and inside the
  module; +&24 inside; flags word bit 0 set. The kernel also requires bit
  1 (AArch64) clear (`Sources/Kernel/c/module`, `is_32bit`).
- **26-bit** (`header_ok`): the checks RISC OS 5.30's CheckHeader makes
  before its "extra checks": command, help and title offsets inside the
  module, title non-zero, service, finalisation (top bit aside) and
  initialisation word-aligned and inside. Its SWI chunk is used only if
  +&1C is a chunk number and +&20 a handler inside it.
- Neither: &10E "Illegal header field in module".
- **Squeezed** (init offset top bit set): unsqueezed into a new block as
  RISC OS 5.30's kernel does (`s.UnSqueeze`), then judged; damaged: &1E8
  "The squeezed module is damaged" (`load_image`, `unsqueeze`).

### Loading and starting

`c/mod32`, `load_image`, `insert`:

1. The file is read into a block of the area (OS_File 16), unsqueezed if
   need be. Errors: &D6 "The 32-bit module was not found", &101 "No room
   in the 32-bit module area", &101 "Too many 32-bit modules" (64 at
   most).
2. If any modules are listed, they are started first.
3. A module of the same title is killed first, as *RMLoad replaces one,
   except that a 26-bit module never replaces a 32-bit one: that *RMLoad
   is quietly not done and the 32-bit module stands.
4. Every task's translations of the block are thrown away.
5. **Initialisation**, as RISC OS 5.30's CallInit: SVC mode, R10 the
   environment string (copied into the area), R11 0, R12 the address of
   the private word, run to the return trap (`bridge_call`). V set on
   return is an error: whatever the module had registered (tickers,
   vectors, callbacks, filters, filing systems, sound handlers) is taken
   away, the block freed and the error returned.
6. The module is added to the kernel's chain (OS_Module32 2, R5 bit 0
   for 26-bit).

The private word lives in the area's module table, so its address
(R12) never moves.

### Instances

A 32-bit module may have any number of instances, as on 5.30
(`OS_Module 14`, `Module%Postfix`). The kernel keeps their names and order; the translator keeps
their private words, Base's in the module table and each other's in
the area's `instances` table, and is asked through the handler:

| X0 | Reason | X2, X3 | Out |
|----|--------|--------|-----|
| 8 | New instance (`mod32_instance_new`): its initialisation, R10 the environment, R11 the instances already there, R12 the new private word's address | the environment, the count | X0 the private word's address |
| 9 | Kill one instance (`mod32_instance_kill`): finalisation with R11 its index; the module stays | the private word's address, the index | |
| 10 | The preferred instance (`mod32_instance_prefer`) | the private word's address | |

Kill (1) finalises every instance left; Enter (3) takes X3, the
instance's private word's address, and a native caller's enter becomes
`*Translate -enter &base,&pw`. The module's SWIs and * commands are given
the preferred instance's R12, its service entry is called once for each
instance, and `OS_Module 12`, `18` and `22` give each instance's own
private word. `OS_ExitAndDie` kills the module R3 names before the exit.

### Entry points

All entries are called in SVC mode by `bridge_call`, which saves the
whole CPU state, sets the mode and the configuration (26-bit for a 26-bit
module's code, by address, `bridge_code_is_26`), loads R0 to R12, sets
R14 to the call-return trap (with SVC26's PSR for 26-bit code) and runs
until the trap; the caller's state is then put back except the banked
stacks and the instruction count.

| Entry | Registers on entry | Return | Source |
|-------|-------------------|--------|--------|
| Start (+0) | User mode; R0 the command tail; R12 private word address. An offset with any of bits 31:26 or 1:0 set means "instruction at +0" | does not return (it is the task now) | `c/bridge`, `bridge_enter` |
| Initialisation (+4) | R10 environment, R11 0, R12 private word address | V set: R0 the error | `insert` |
| Finalisation (+8) | R10 1 (fatal), R11 0, R12 private word address | V set: refused, R0 the error | `mod32_kill` |
| Service (+&C) | R1 the service, R0 and R2 to R8 its arguments, R12 private word address | R1 0 to claim; R0, R2 to R8 as the service defines | `mod32_service` |
| Command | R0 the tail (copied into the area, ended by CR), R1 the parameter count, R12 private word address | V set: R0 the error | `mod32_command` |
| SWI handler (+&20) | R11 offset in the chunk, R12 private word address, R0 to R9 the caller's; SPSR the caller's CPSR | to R14 (the SWI-return trap); flags returned | `mod32_swi` |
| Vector claimant | R0 to R9 as the vector defines, R12 its value, R14 the pass-on return, the caller's return address pushed on R13 | MOV PC, R14 to pass on; LDMFD R13!, {PC} to claim | `c/host`, `run_vector` |
| Ticker, callback | R12 its value | MOV PC, R14 | `run_tickers`, `run_callbacks` |
| Wimp filter | R0, R1 as the filter's, R2 the task handle, R12 its workspace | R0 (the mask, or the reason; -1 claims) | `c/bridge`, `call_filter` |

Commands are matched as OS_CLI matches them (`mod32_cli`, `cli_match`):
leading spaces and stars skipped; `|` comments, `%` (skip aliases) and
`/` lines left to the OS; an `Alias$<name>` set means the OS expands it
first; abbreviations with `.`; entries with code 0 or flags bits 30 or 31
(help only, filing system, keyword) skipped; parameter counts checked
(&DC "Invalid number of parameters"). For translated callers, 32-bit
modules' commands are matched here before the OS sees the line; the OS
may still reach one by another route (an alias, a run action), and then
runs it in the host.

### Service calls

Into 32-bit modules (`Sources/Kernel/c/module`, `module_service`,
`foreign_service`, `foreign_wants`; `c/host`, `service`;
`c/mod32`, `mod32_service`):

- Every service the OS issues, from any caller, goes first to the native
  modules, then, if unclaimed, to the 32-bit modules, which are at the
  end of the chain, as RISC OS 5.30's CallService goes down the chain.
- The kernel offers it only if some 32-bit module's service table lists
  it or a 32-bit module has no table, and only if R0 and R2 to R8 fit in
  32 bits (or are -4096 to -1). Service_ResourceFSStarting is never
  offered (its R2 is AArch64 code).
- The kernel lets go of the RISC OS lock while the translator offers it.
- A translated caller offers it in its own thread, so the module sees the
  task that made the call as current, as on 5.30 (the Toolbox's
  Service_WimpCloseDown frees that task's objects). Any other caller has
  the host offer it, or, if the caller may not wait, has it posted for the
  host to make later (up to 16 at once; the caller sees it unclaimed).
- The translator calls each started 32-bit module's service entry in
  table order until one claims (R1 = 0). Note: `mod32_service` calls every
  module that has a service entry; the table filter is the kernel's
  `foreign_wants`, which only decides whether the 32-bit modules are
  offered the call at all.
- Results are widened back as the bridge widens registers.

Out of 32-bit modules: a 32-bit module's OS_ServiceCall is the kernel's
like anyone's (native modules, then 32-bit modules, in the caller's
thread).

Listed modules miss services until they start; RISC OS 5.30's sources
were checked (17/11/2026) to show nothing they would have claimed is
needed before (`ReadMe`, "The shared 32-bit module area").

### Vectors claimed by 32-bit code

`c/host`, `host_vector_claim`, `host_vector_release`, `tr_vector`:

- Only a routine in the shared area can be a claimant (else &1E6).
- Each 32-bit claim is an entry in the area (32 at most; &1E3 "System
  heap full") **and** a native claim of the same vector by the
  translator's veneer (`tr_vector_entry`, cmhg `vector-handlers`) with
  that entry as R12. So 32-bit and native claimants keep RISC OS 5.30's
  order: newest first for OS_Claim, at the end for OS_AddToVector. An
  OS_Claim of a routine and R12 already claimed takes the old claim off
  first, as 5.30's ClaimSysVec does.
- When the vector is called, the veneer runs the claimant in the caller's
  thread if the caller is a translated task, else in the host; if the
  host cannot be waited for, the call is passed on.
- The claimant is entered in SVC mode with R0 to R9, R12 its value, R14
  the pass-on return, and the caller's return address on its stack (a
  claim trap). Pulling it into the PC claims; the claimant's N, Z, C, V
  are returned (`VECTOR_CLAIM_FLAGS`).
- OS_Release with no matching claim: &1B6 "Bad vector release".

### Ticker events

`c/host`, `host_ticker_add`, `run_tickers`:

- OS_CallAfter and OS_CallEvery from 32-bit code for a routine in the
  shared area: the host task calls the routine in SVC mode with its R12
  after R0+1 centiseconds, and a CallEvery every R0+1 after that, holding
  the lock, in 5.30's order (earliest due first; equal times in the order
  added). 64 events at most (&1E3).
- R0 of 0 or &FFFFFC00 upwards: &1E5 "Invalid time interval" (5.30's
  BadTime).
- OS_RemoveTickerEvent removes every event with that routine and R12.
- RISC OS 5.30 calls them from the timer interrupt; here they run in a
  task, so they are not exactly periodic under load.

### Transient callbacks

`c/host`, `host_callback_add`, `run_callbacks`: OS_AddCallBack from
32-bit code for a routine in the shared area: the host calls it once, in
SVC mode with its R12, in the order added, as soon as it is woken. It is
taken off before it is called, so it may add itself again. 32 at most.
OS_RemoveCallBack removes the first matching one not yet called.

### Events and UpCalls

There is no separate event delivery: 32-bit code that wants events claims
EventV through OS_Claim, which works as above (NetTime claims EventV and
WordV). A program's own event, escape and UpCall environment handlers are
kept but never entered (chapter 4).

### Interrupts

`OS_ClaimDeviceVector` and `OS_ReleaseDeviceVector` are refused to 32-bit
code (&1E6). No 32-bit code runs at interrupt time.

### Filing systems in 32-bit modules

`c/fsthunk` (Andy's ruling B, 17/11/2026): OS_FSControl 12 (AddFS), 16
(RemoveFS), 20 (ReadModuleBase), 35 (AddImageFS) and 36 (RemoveImageFS)
from 32-bit code are handled by the translator.
FileSwitch is given a block of the translator's whose entries are thunks,
one per entry kind, with R12 the translator's record of the 32-bit
filing system; a thunk runs the module's entry with R0 to R7 as
FileSwitch gave them and R12 the module's own value, in SVC mode, as
RISC OS 5.30's FileSwitch called it. It runs in the caller if translated,
else in the host. Names and data are copied into blocks of the shared area
for the call and back after; a native caller's data passes through a
staging block in the module's statics. At most 16 such filing systems
(`FS32_MAX`). A module that goes has its filing systems removed
(`fsthunk_forget`).

### Sound handlers

`c/sound`: a 26-bit or 32-bit program or module that installs its own
level 1 (fill) or level 2 handler with Sound_Configure is given a native
proxy: SoundDMA calls the proxy on its own thread, which copies the
logical buffer, wakes the **sound task** (`Translator -sound`, started the
first time and kept) and waits at most 40 ms (`WAIT_FILL_NS`). The sound
task copies the buffer into the shared area, runs the handler there
holding the lock (level 1 in IRQ mode with R6, R8 to R12 as 5.30's
Sound0 gives them), and copies it back. A buffer not done in time is left
silent. Only a handler in the shared area can be one. Sound_Configure's
old R3 and R4 give back the program's own block while the proxy stands in
for it. A fault in a handler drops the handler and the task goes on
(`sound_recover`).

Voice generators are different: SoundChannels accepts only native C
voices (a pointer in &8000_0000 to &1_0000_0000 carrying
`SOUND_VOICE_MAGIC`), so a 32-bit voice module's Sound_InstallVoice is
refused with error &20005 "Sound voice must be in the range 0-32"
(`ErrorNumber_BadSoundVoice`, `Sources/HWSupport/Sound/SoundChannels/c/module`,
`voice_ok`, `bad_voice`; `Common/h/soundsys`, `sound_native_code`).
MineHunt's `!Run` *RMRuns such voice modules; their initialisation fails
and the error goes back to that *RMRun without stopping the host
(`c/bridge`, `bridge_raise` comment).

### Killing a module

`c/mod32`, `mod32_kill`: under the lock, a listed module is simply freed;
a started one gets its finalisation (R10 1); an error refuses the kill.
Then everything it registered and did not undo is taken away
(`host_forget`: tickers, vector claims, callbacks, Wimp filters;
`fsthunk_forget`; `sound_forget`), it leaves the chain (OS_Module32 3),
every task's translations of it go, and the block is freed. A translated
caller finalises the module in its own thread, not through the host, so
that a finalisation that calls the Wimp cannot deadlock against a service
call made from inside a Wimp SWI (`host_handler`, REASON_KILL).

### Entering a module

OS_Module 2 (`c/bridge`, `module_swi`, `bridge_enter`; `c/mod32`,
`mod32_enter`; `c/host`, `enter_for`), as RISC OS 5.30's EnterIt:

- From a translated program: the task becomes the module. Its command
  line becomes the title and tail, handlers the old program had in
  application space go back to the defaults, the slot is recomputed, the
  ABI changes if the module's kind differs, the privileged stacks are
  emptied, and the start entry is entered in User mode with R0 the tail
  and R12 the private word's address. Inside a nested call (a command, the
  host) the enter is recorded and done when the call returns.
- From native code: a new translated task, `Translate -enter &<base>
  <tail>`, is run in the caller's place and id (OS_Process 1, how 0), so
  it is waited for only where a program would be. `Translator$Trace`, if
  set, names a trace file for it.
- `*BASIC64` enters BASICVFP when VFPSupport answers; BASICVFP is not
  carried, so BASIC64 is entered instead.

*RMReInit of a 32-bit module is refused: "A 32-bit module cannot be
restarted yet: *RMKill it and *RMLoad it again" (&1EA, `Sources/Kernel/c/module`, OS_Module 3). OS_Module 10 of a
32-bit module from the native RMA is refused: "A 32-bit module is loaded
from a file, by *RMLoad". Only one instance of a 32-bit module exists.

## Service calls

The Translator module itself claims only Service_ResourceFSStarting, to
re-register its resources (`cmhg/TranslatorHdr`; `c/module`,
`translator_service`).

## SWI calls

### OS_Module32 (SWI &8C)

**New in RiscOS-64.** The kernel's half of 32-bit modules: the area they
live in, and the chain. Its number is RiscOS-64's own.

| | |
|---|---|
| Safety | UNSAFE (reasons 0 and 4 SAFE), interrupts on |
| Callers | the Translator, from translated tasks and the host; from AArch64 code it is meaningful only for the Translator |
| Source | `Sources/Kernel/SWIs` (`swi &8C Module32`); `Sources/Kernel/c/module`, `c/area32` |

| Reason | Name | Entry | Exit | Notes |
|--------|------|-------|------|-------|
| 0 | MapArea | R0 = 0 | R0 the area's start (&0200_0000), R1 its size (&0100_0000) | Maps the shared area into the calling task and lends page zero read-only; refused for a task linked over the area |
| 1 | SetHandler | R1 the handler (in an SMP-safe module), or 0; R2 its R12 | | The handler the kernel calls for what only 32-bit code can do (below) |
| 2 | Add | R1 its image (the kernel takes a copy), R2 size, R3 its address in the area, R4 its private word's address in the area (0 if listed, not started), R5 bit 0 set for 26-bit | | Adds a loaded and started module to the end of the chain |
| 3 | Remove | R1 its address in the area | | Takes it out of the chain without finalising it |
| 4 | PageZero | R0 = 4 | | After MapArea: &0 to &7FFF become the task's own zeroed RAM, for 26-bit code |

The handler is called with X0 the reason and returns X0 (V set: X0 an
error): 0 a command (X1 the module, X2 the code offset, X3 the tail, X4
the count); 1 finalise it; 2 load one from a file (X2 the file, X3 its
environment; X0 back its address); 3 enter it (X2 the tail); 4 a service
call (X2 points at the ten registers, in and out).

### Translator_LogWake (SWI &81D80)

**New in RiscOS-64.** In the Translator's chunk &81D80 (RiscOS-64's own;
`Doc/Plans/Allocations`).

| | |
|---|---|
| On entry | nothing |
| On exit | registers preserved |
| Use | Internal. The Translator's own tasks run at EL0 and cannot wake a module worker (OS_Worker 1 is EL1 only); this SWI wakes the worker that writes the translator's log lines to the debug port |
| Errors | &1E6 "SWI not known" for any offset in the chunk other than 0 and 1 |
| Re-entrancy | the module is SMP-safe; callable from any thread |
| Source | `cmhg/TranslatorHdr`; `c/module`, `translator_swi`; `c/host`, `host_log_wake` |

### Translator_Call32 (SWI &81D81)

**New in RiscOS-64.** Lets native code call 32-bit module code by
address, the way RISC OS 5.30's own modules called each other's entry
points (PDriverDP calling a PDumper's branch code with `LDMIA R12,{R12,PC}`).
NetPrinters' older-printer back end uses it to drive 5.30's PDumpers
(`Doc/Plans/Printing.md` 4.1).

| | |
|---|---|
| On entry | R0 = flags, must be 0; R1 = address of 32-bit code in the shared area; R2 = pointer to 13 words: R0 to R12 for the code |
| On exit | the 13 words hold R0 to R12 as the code returned them; R0 = the N, Z, C and V flags it returned with (bits 28 to 31) |
| Use | The code runs in SVC mode, as module entry points did on 5.30, with R14 a return trap; it returns with `MOV PC, R14` (or `LDMFD ..., PC`). It holds the 32-bit world's lock while it runs, which it lets go of across its own native SWIs. From a translated task it runs in that task; from native code (any thread that may wait) in the host task, as a filing system entry does (`c/fsthunk`) |
| Errors | V set on return: R0 pointed at an error block, which is copied and returned. &1E5 "Translator_Call32 is only for 32-bit module code" for an address outside the shared area or not word-aligned; &1E5 "Translator_Call32's flags must be 0"; the host's errors (above) |
| Re-entrancy | the module is SMP-safe; one native caller at a time is served by the host, others wait |
| Source | `cmhg/TranslatorHdr`; `c/module`, `translator_swi`; `c/host`, `host_call32`, `call32_run`, REASON_CALL |

## Related

- Chapter 7 for 26-bit module conventions.
- Chapter 8 for `*Translate -reset` and `*Translate -status`.
- `Doc/Interface/ABI`, "Modules".
