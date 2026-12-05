# 4. SWIs from translated code

## Introduction

The SWI interface of RiscOS-64 is RISC OS 5's, at RISC OS 5's numbers
(`Doc/Interface/Desktop`, rule 5). So most SWIs a 26-bit or 32-bit
program calls are the native OS's as they stand: the **SWI bridge**
(`Sources/Programmer/Translator/c/bridge`) widens R0 to R9 to X0 to X9,
issues the SWI with SVC, narrows the results and returns the flags.

What cannot go through unchanged is done in the bridge, never in the
kernel or the module concerned. Ruled 04/11/2026: "move them all into the
bridge"; no kernel or module code asks whether its caller is 32-bit
(`Doc/Interface/ABI`, "What the translator's bridge converts").

A 26-bit program's SWIs are the same as a 32-bit program's: the same
words in R0 to R9 and every conversion below. Only the way the flags come
back differs (in R15; chapter 7).

## Overview

```mermaid
flowchart TD
    A["Guest SVC #n (interpreter op_svc,<br/>or JIT inline SWI stub)"] --> B["hook_swi: number & &FFFFFF,<br/>X bit noted, X cleared"]
    B --> C{"swi(): which SWI?"}
    C -->|"environment, OS_WriteS, OS_CallASWI,<br/>OS_EnterOS, OS_IntOn, Wimp_SlotSize, ..."| D["answered by the bridge itself"]
    C -->|"layout differs (OS_ReadVduVariables,<br/>TaskManager, Socket_Select, ...)"| E["native SWI with converted block,<br/>answer converted back"]
    C -->|"SWI in a 32-bit module's chunk"| F["mod32_swi: enter the module's<br/>handler in SVC mode, lock held"]
    C -->|"26-bit task, chunk &80680"| F2["mod26_swi: the task's own<br/>26-bit SharedCLibrary"]
    C -->|anything else| G["bridge_native_swi"]
    G --> G1["widen R0-R9 (unsigned; sign-extend<br/>-4096..-1, OS_Heap R3, OS_ChangeDynamicArea R1)"]
    G1 --> G2["let go of the 32-bit world's lock"]
    G2 --> G3["riscos_swi_nzcv(n | X, x, program's NZC V):<br/>SVC into the native kernel"]
    G3 --> G4["take the lock back; narrow X0-X9 to 32 bits;<br/>error above 4 GB copied below"]
    D --> H
    E --> H
    G4 --> H{"error?"}
    H -->|no| I["CPSR NZC from the SWI, V clear"]
    H -->|"yes, X bit set"| J["R0 = error block, V set"]
    H -->|"yes, no X bit"| K["bridge_raise: copy to the program's<br/>error buffer, enter its error handler"]
    F --> L["handler returns to trap &7A20:<br/>swi_returned restores R10-R12, mode, configuration"]
    L --> H
```

## Technical details

### Registers

- **In**: each of R0 to R9 is widened to 64 bits, zero-extended, except
  values &FFFFF000 to &FFFFFFFF (-4096 to -1) and the registers the SWI
  definitions call signed 64-bit (OS_ChangeDynamicArea R1, OS_Heap R3),
  which are sign-extended (`signed_input`). Where a native SWI looks at
  only the low 32 bits of a register, the widening changes nothing.
- **Out**: X0 to X9 are cut to their low 32 bits.
- R10 to R14 are not passed and are preserved, as for a RISC OS SWI.

### Flags

The native SWI is issued with the **program's own** N, Z, C and V in
PSTATE (`riscos_swi_nzcv`, `Sources/Lib/KernelLib/h/riscos`), and the
native kernel changes only the flags a SWI sets (`Sources/Kernel/c/swi`:
`s.nzcv` and `s.carry` default to "unchanged"; V is cleared on success
and set on error). So, as on RISC OS 5.30 (where SLVK returns the SPSR)
and 4.39, N, Z and C come back as the program had them unless the SWI
sets them. Code such as `SWINE XOS_WriteC : BNE loop` depends on it
(`bridge_native_swi`; `*TranslateTest` `checks_swi_flags`). After the
call the bridge writes N, Z and C back into the CPSR and sets or clears V
(`swi`, end).

**Changed from RISC OS 5.30**: none in behaviour; the mechanism is the
bridge's.

### Errors and the X bit

Every SWI is issued natively with the X bit. Then (`swi`, end;
`bridge_raise`):

- **X bit set in the program's SWI**: R0 = the error block, V set.
- **X bit clear**: the error goes to the program's error handler, as
  RISC OS 5.30's kernel sends it (`s.Kernel` ErrHandler): the error is
  copied into the handler's buffer (+0 the PC to return to, +4 the error
  number, +8 the message, cut at 252 bytes), the privileged stacks are
  reset, any 32-bit module SWI in progress is abandoned (the lock let go),
  the CPU goes to User mode with interrupts on, and the handler is entered
  with R0 its R12 value. If the handler is the default one, or has no
  buffer, the task ends with the error given to the OS as the task's
  error (`native_error`).
- An error raised by 32-bit code that the **host task** is running for
  someone else ends that call with the error, not the host (chapter 5).

**Error blocks**: the 5.30 layout, a word of error number then a
zero-terminated message, word-aligned. A native SWI's error block above
4 GB, which 32-bit code cannot reach, is copied into the task's own
256-byte block below 4 GB and R0 points there (`bridge_native_swi`,
`bridge_copy_error`). Errors the bridge makes itself use another block in
the translator's area (`bridge_error`). The error number is unchanged.

### Re-entrancy, SMP and the lock

A translated program's own code runs without any lock, on whichever CPU
its thread is scheduled. A native SWI from it is a native SWI from that
thread, with the native kernel's rules (UNSAFE SWIs take the RISC OS lock
for their length).

The 32-bit world's lock (chapter 5) is **never held across a native
SWI**: `bridge_native_swi` lets go of it entirely and takes it back to the
same depth after. A native SWI may wait for the Wimp, the RISC OS lock or
the host task, any of which may need the 32-bit world; holding the lock
deadlocked Impression Style's Quit on 07/11/2026 (`bridge_native_swi`
comment). As on 5.30, a module that calls the OS may therefore be entered
again meanwhile.

### SWIs answered by the bridge itself

**Changed from RISC OS 5.30** in mechanism only: these behave as 5.30's
kernel does, from the 32-bit program's point of view.

| SWI | What the bridge does | Source |
|-----|---------------------|--------|
| OS_WriteS (&01) | writes the string after the SVC with native OS_Write0, flags kept; resumes at the next word boundary | `swi` |
| OS_GetEnv (&10) | R0 the command line, R1 the memory limit (handler 0), R2 the 5-byte start time | `swi` |
| OS_Exit (&11), OS_ExitAndDie (&50) | return code R2 if R1 = "ABEX" and R0 is word-aligned, else 0; above `Sys$RCLimit` an error (&1E2 "Return code limit exceeded" / "Negative return code"); then the program's exit handler in User mode (R0 0, R2 the code, R12 its value), or, if default, the task ends. OS_ExitAndDie does not yet kill the module R3 names | `do_exit` |
| OS_GenerateError (&2B) | X: V set; else raised to the error handler | `swi` |
| OS_ChangeEnvironment (&40) | 5.30's AdjustOurSet on 17 handlers (0 to 16), kept by the bridge as 32-bit code; &1B0 "Bad environment number" | `change_environment` |
| OS_Control (&0F), OS_SetEnv (&12) | built on the above, as `s.Middle` SCTRL and SSTENV; OS_SetEnv R2 = &40000000, R3 = 0 | `swi` |
| OS_ReadDefaultHandler (&55) | R1 the trap for that handler; R3 the default error buffer for handler 6 | `swi` |
| OS_IntOn (&13), OS_IntOff (&14) | clear or set the interpreted I bit | `swi` |
| OS_EnterOS (&16), OS_LeaveOS (&7C) | interpreted mode to SVC or User | `swi` |
| OS_SynchroniseCodeAreas (&6E) | throws away translations (chapter 2) | `swi` |
| OS_CallASWI (&6F), OS_CallASWIR12 (&71) | dispatches R10 or R12 as a SWI number, X handling taken from the outer SWI | `swi` |
| OS_Heap (&1D) | 5.30's heap manager (`s.HeapMan`) on the caller's memory: 4-byte granules, every reason's registers as 5.30 | `c/heapman` |
| OS_HeapSort (&4F), OS_HeapSort32 (&7F) | on 32-bit words; a caller's own compare routine called as 32-bit code in SVC mode (R0, R1 the elements, R12 workspace, returns LT or GE); OS_HeapSort's flags in R1 bits 29 to 31 | `heap_sort_32` |
| OS_Module (&1E) 2, 5, 6, 7, 10, 11, 13, 24 | Enter makes the task the module; RMA reasons on the shared area; AddArea and CopyArea for blocks of the area (chapter 5) | `module_swi` |
| OS_Module 12, 18, 22 | native call, then R3 and R4 changed to the module's real address in the shared area and its private word (or its address for 22) | `module_names` |
| OS_ReadSysInfo (&58) 6 | items 15, 16, 67, 88 (UND, SVC, IRQ, ABT stacks), 69 (IRQsema), 70 (DomainId), 82 (ESC_Status): the task's own; 78 to 81 (CLibCounter, RISCOSLibWord, CLibWord, FPEAnchor): the shared area's. Any other item: &1E6 "OS_ReadSysInfo 6 item N is not available to 32-bit code". Other reasons go native | `sysinfo_item` |
| OS_PlatformFeatures (&6D) | 0: code features &800035C9 (bits 0, 3, 6, 7, 8, 10, 12, 13, 31); 33: no caches; 34: CPU features for an ARMv7 A32 without Thumb (table `cpu_features`, 65 entries); 35: a CLREX routine in the trap page; others &1E6 | `platform_features` |
| OS_ClaimProcessorVector (&69) | only vector 1 (undefined instruction) for the 32-bit world, kept in the shared area for FPEmulator; others &1E6 "SWI &69 for that vector is not available to 32-bit code yet"; &1B6 "Bad vector release" | `claim_processor_vector` |
| OS_ReadDynamicArea (&5C) -1 and 1 | application space; the shared area as the RMA | `swi` |
| OS_CLI (&05) | `*RMEnsure CallASWI 0.02` or `VFPSupport 0.18` answered here; a 32-bit module's * command run in this task; else native | `rmensure`; `mod32_cli` |
| OS_CallAfter (&3B), OS_CallEvery (&3C), OS_RemoveTickerEvent (&3D) | for a routine in the shared area, kept and run by the host task (chapter 5); &1E5 "Invalid time interval" for 0 or &FFFFFC00 upwards | `c/host` |
| OS_Claim (&1F), OS_AddToVector (&47), OS_Release (&20) | for a routine in the shared area, a native claim by the translator per 32-bit claim (chapter 5) | `c/host` |
| OS_AddCallBack (&54), OS_RemoveCallBack (&5F) | for a routine in the shared area, run by the host task (chapter 5) | `c/host` |
| Wimp_SlotSize (&400EC), Wimp_Extend 15 | the slot is the bridge's (chapter 3) | `slot_size` |
| Wimp_RegisterFilter (&400F5) | kept in the shared area, called by the bridge around Wimp_Poll (chapter 6); &29E for R0 6 or above | `swi` |
| VFPSupport (&58EC0 to &58ECA) | answered for the task: CheckContext, CreateContext, DestroyContext, ChangeContext, ExamineContext, ActiveContext, Version (18), Features (0 to 3), ExceptionDump; FastAPI (5) and ElementaryFunctions (10) give "A requested VFP/NEON feature is unavailable" | `c/vfpswi` |

### Native SWIs whose answer is converted to 5.30's layout

**Changed from RISC OS 5.30** only in that the native layout differs;
the program sees 5.30's.

| SWI | Conversion | Source |
|-----|-----------|--------|
| OS_ReadVduVariables (&31) | 5.30's block, one word per variable, from the native block whose address fields are 8 bytes; ScreenStart and DisplayStart, when in the framestore, become &0400_0000 | `read_vdu_variables_32` |
| OS_ReadModeVariable (&35) 148, 149 | the same address in R2 | `read_mode_variable_32` |
| OS_ReadDynamicArea (&5C) 2 | &0400_0000 and one bank's bytes; with bit 7, the 32 MB range | `read_screen_area_32` |
| OS_Byte (&06) 135, OS_ScreenMode (&65) 1 | a mode specifier above 4 GB is copied into the task's 128-byte buffer | `mode_specifier_swi_32` |
| OS_ReadArgs (&49) | 5.30's 32-bit words, values moved down after them | `read_args_32` |
| OS_ReadLine (&0E) | issued as RISC OS 5's OS_ReadLine with R4 = 0 | `swi` |
| OS_File (&08) 12, 14, 16, 255 with R3 bit 31 | native, then the loaded range's translations thrown away | `swi` |
| OS_FSControl (&29) 12, 16, 20, 35, 36 | filing system registration by 32-bit modules (chapter 5); other reasons native | `c/fsthunk` |
| OS_ServiceCall (&30) | native (the kernel offers native modules, then the 32-bit ones in this thread); Service_EnumerateNetworkDrivers (&9B) has its chain of DIBs converted to 5.30's layout | `network_drivers_32` |
| OS_SpriteOp (&2E) by name in the Wimp's sprite area | issued as Wimp_SpriteOp, which searches every sprite file the Wimp keeps | `swi` |
| Draw_ProcessPath (&40700) | R7 with bit 31 set and R1 bits 25 and 26 clear (5.30's bounding-box form) becomes R1 bits 25+26 and R7 & &7FFFFFFF | `swi` |
| Wimp_DragBox (&400D0) types 8 to 11 | the ten common words passed; the user routines are dropped (32-bit code the Wimp cannot call), so the Wimp draws its own dotted box | `swi` |
| TaskManager_EnumerateTasks (&42681) | 5.30's 16-byte entries (handle, name pointer, memory, flags bits 0 and 1) from native 48-byte ones; names copied into the shared area | `enumerate_tasks_32` |
| TaskManager_TaskNameFromHandle (&42680) | R0 points at a copy in the shared area | `task_name_32` |
| Resolver_GetHostByName, GetHost, GetCache (&46000 to &46002) | R1 a 5.30 (ILP32) `struct hostent` copied into the shared area (last 16 kept) | `hostent_32` |
| MimeMap_Translate (&50B00) to format 5 | a 5.30 array of word pointers to the extensions, in the shared area (last 16 kept) | `exts_32` |
| Socket_Select (&41211) | R4's ILP32 timeval converted to LP64 | `socket_swi_32` |
| Socket_Setsockopt, Getsockopt (&4120C, &4120D) SO_SNDTIMEO, SO_RCVTIMEO | timeval converted | same |
| Socket_Readv, Writev (&41216, &41217) | iovec arrays converted (at most 1024) | same |
| Socket_Recvmsg, Sendmsg and the _1 forms (&41207, &4120A, &4121D, &4121E) | msghdr's name and iovecs converted; control data and access rights not passed | same |
| Socket_Ioctl (&41212) SIOCGIFCONF, SIOCADDRT, SIOCDELRT | ifconf and ortentry converted, ioctl numbers changed to their LP64 sizes | same |
| Sound_Configure (&40140) | level 1 and level 2 handlers in the shared area are run by the sound task (chapter 5) | `c/sound` |
| ResourceFS_RegisterFiles, DeregisterFiles | native; a block in the shared area is recorded for `*Translate -reset` | `bridge_native_swi` |

### Native SWIs with the bridge's own bookkeeping

| SWI | Bookkeeping | Source |
|-----|------------|--------|
| Wimp_Initialise (&400C0) | the lock is let go of for the call (the Wimp may hold a cooperative task until its turn); the task handle is kept so the task can be closed down if the program ends without Wimp_CloseDown | `swi`, `end_wimp_task` |
| Wimp_CloseDown (&400DD) | the kept handle is forgotten | `swi` |
| Wimp_Poll (&400C7), Wimp_PollIdle (&400E1) | pre- and post-poll filters around the native call (chapter 6) | `wimp_poll` |
| Wimp_StartTask (&400DE) | the post-poll filter is called with a null event after it returns | `swi` |
| Wimp_ReportError (&400DF) | native; an OS_Exit the Wimp makes for "Quit" reaches the program's own exit handler | `swi`; `native_exit_entry` |

### SWIs refused to translated code

| SWI | Error | Source |
|-----|-------|--------|
| OS_ClaimDeviceVector (&4B), OS_ReleaseDeviceVector (&4C) | &1E6 "SWI &X is not available to 32-bit code yet" | `refused` |
| OS_ClaimProcessorVector for vectors other than 1 | &1E6 | `claim_processor_vector` |
| OS_CallAfter, OS_CallEvery, OS_Claim, OS_AddToVector, OS_AddCallBack with a routine outside the shared area | &1E6 "A ticker / vector / callback routine in a program's own memory is not available to 32-bit code yet" | `c/host` |

The OS's escape, event, upcall and callback environment handlers set by
a program are kept but never entered (`hook_trap`; `ReadMe`, "Not yet").

### SWIs of 32-bit modules

A SWI in the chunk of a module in the shared area is run by that
module's own SWI handler, in the calling task (`c/mod32`,
`mod32_for_swi`, `mod32_swi`):

1. If a listed module owns the chunk, all listed modules are started
   first. If no module owns chunk &80680 (the SharedCLibrary), it is
   loaded from the Translator's resources.
2. The 32-bit world's lock is taken. A frame is pushed (at most 32 nested;
   &1E6 "SWIs nested too deeply") holding the SWI number with its X bit,
   the caller's CPSR, configuration, return address and R10 to R12.
3. The handler is entered as RISC OS 5.30's ExtensionSWI enters it: SVC
   mode, SPSR the caller's CPSR, V clear, R11 the offset in the chunk,
   R12 the address of the private word, R14 the SWI-return trap. A
   26-bit module's handler is entered as RISC OS 4.39's kernel enters it
   (chapter 7).
4. When the handler returns to the trap (`swi_returned`), the lock is let
   go of, the caller's configuration, mode, R10 to R12 and return address
   are restored, the flags are the handler's, and an error with no X bit
   is raised to the program's error handler.

A **native** caller of a 32-bit module's SWI is refused by the kernel:
&1E6 "SWI &X is &lt;title&gt;'s, a 32-bit module, which only 32-bit code
can call yet" (`Sources/Kernel/c/module`, line 734).

## SWI calls

The SWIs below are new in RiscOS-64 and part of the translator's
interface. OS_Module32 is documented with the modules in chapter 5.

### OS_Process 14 (SWI &81): ABI

**New in RiscOS-64.** The kernel volume documents OS_Process fully; this
is the reason the translator depends on.

| | |
|---|---|
| On entry | R0 = 14; R1 = task id, or 0 for the caller; R2 = 0 to read, or 64, 32 or 26 to set the caller's own |
| On exit | R0 = the task's ABI: 64 native AArch64 (also for a task that never set it), 32 32-bit code, 26 26-bit code |
| Errors | &453 "Bad OS_Process call" (another value, or setting another task's); &455 "There is no task N" |
| Re-entrancy | SAFE (no RISC OS lock); any thread |
| Source | `Sources/Kernel/c/osprocess`, case 14; `Sources/Kernel/SWIs` |

The Translator sets 32 as the task starts and 26 for a 26-bit program
(`c/module`, `main`; `c/bridge`, `bridge_set_abi`). A new image (a chain)
starts at 64 again. The Wimp reads it at Wimp_Initialise to make the task
cooperative and to label it (chapter 6).

### OS_Process 15, 18 and 19

Also documented in the kernel volume; the translator uses them so:
15 (MayWait) to decide whether a native caller may wait for the host task
(`c/host`, `caller_may_wait`); 18 (Holding) is how the Wimp says it holds
a lock that 32-bit module code may want; 19 (IOFor) makes the host's
console output go to the caller's standard output while it runs the
caller's * command (`c/host`, `do_request`; `Sources/Kernel/c/osprocess`,
case 19). Note: reason 19 is implemented in `c/osprocess` but has no
entry in `Sources/Kernel/SWIs` (chapter 8).

## Related

- Chapter 5 for module entry points and the lock.
- Chapter 6 for the Wimp SWIs.
- `Doc/Interface/ABI`, "What the translator's bridge converts", which
  lists the same conversions (some of its statements are older than the
  code; see chapter 8).
