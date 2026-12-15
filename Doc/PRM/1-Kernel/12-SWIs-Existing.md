# 12. SWI reference: RISC OS SWIs as RiscOS-64 has them

<!-- Generated from Sources/Kernel/SWIs by Doc/PRM/Tools/swimd.py, then checked by hand. Regenerate rather than edit the entries. -->

This chapter lists the RISC OS SWIs (&00 to &7F, &C0 to &ED and OS_WriteI) as
RiscOS-64 has them, each with its RiscOS-64 definition. Thirteen RISC OS SWIs are
withdrawn; they are listed in [chapter 10](10-SWI-Summary.md#withdrawn-swis).

Each entry carries one of two statuses:

- **As RISC OS 5.30**: the meaning is that of the RISC OS 5.30 PRM and the RISC OS
  5.30 sources; only the general 64-bit rules of [chapter 2](02-Native-ABI.md)
  apply. The entry is kept for its register widths, its safety level and its source
  file. Read the RISC OS 5.30 PRM for the description.
- **Changed from RISC OS 5.30**: the notes say what differs. These entries were picked
  out mechanically, by what their notes say (a thread, a CPU, the RISC OS lock, EL0
  or EL1, a vector the kernel now passes the SWI to, a widened field, "not yet", and
  so on), and checked by hand. A SWI marked changed may differ only in a detail;
  the notes are the authority.

The conventions are those of [chapter 11](11-SWIs-New.md#how-to-read-an-entry).
Many graphics SWIs are not done by the kernel at all: the kernel passes them to VduV
with the SWI number in R9, and the VDU driver module that claims the vector does the
work (volume 3). Likewise OS_File, OS_Args, OS_BGet, OS_BPut, OS_GBPB, OS_Find and
OS_FSControl go to FileSwitch through the file vectors (volume 4).

### OS_WriteC (SWI &00)

*Writes a character to the output streams.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | char | the character |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/output.

### OS_WriteS (SWI &01)

*Writes the zero-terminated string that follows the SWI instruction.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

No registers are read or written; all are preserved.

The string follows the SVC in the code, and execution carries on at the next 4-byte boundary after its zero.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/output.

### OS_Write0 (SWI &02)

*Writes a zero-terminated string.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the string |
| On exit | R0 (X0) | pointer | the byte after its zero |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/output.

### OS_NewLine (SWI &03)

*Writes a line feed and a carriage return.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

No registers are read or written; all are preserved.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/output.

### OS_ReadC (SWI &04)

*Reads a character from the input stream, waiting for one.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On exit | R0 (X0) | char | the character, or 27 on an escape |

C is set if there is an escape condition, which comes before any character waiting and is not cleared; acknowledge it with OS_Byte 126.  It waits without the RISC OS lock.  Only a task of the console's foreground group reads the keyboard: another is sent SIGTTIN, which stops it until *Fg brings it forward, or is given this error if it blocks or ignores that signal.  Not yet: the exec file and input redirection, which need files.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &46C | NotForeground | EIO | Only the foreground reads the keyboard |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/input.

### OS_CLI (SWI &05)

*Runs a command line.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the command, ending in a control character |

The kernel's commands, then each module's in chain order, then Service_UKCommand (Sources.Kernel h.cli).  A legacy module's command runs holding the RISC OS lock; the line is not held under it.  Not yet: aliases and GSTrans of parameters (system variables), redirection and running files (a filing system).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &FE | BadCommand | ENOENT | Command not recognised |
| &DC | Syntax | EINVAL | the command's syntax message |
| &1E0 | OscliLongLine | E2BIG | Too long |
| &140 | RedirectFail | EINVAL | Redirection fails |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/cli.

### OS_Byte (SWI &06)

*Reads and sets the OS's byte variables, and more, by reason.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.
Each reason has its own level, given in its heading.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | byte | the reason |
| On entry | R1 (X1) | uint32 | as the reason defines |
| On entry | R2 (X2) | uint32 | as the reason defines (0 below &6A) |
| On exit | R1 (X1) | uint32 | as the reason defines |
| On exit | R2 (X2) | uint32 | as the reason defines |

Reasons: 0 the version, 2 the input stream, 15 and 21 flush buffers (21,9 and 15,0 the mouse's), 11 and 12 the keyboard's auto-repeat delay and rate, 121 and 122 scan the keyboard (121 R1 &80+n tests internal key n, R1 n scans from n; 122 scans from 16; R1 the first key down or &FF), 128 ADVAL (R1 &FF the bytes in the keyboard buffer, &F6 in the mouse's, 7 and 8 the mouse's X and Y; R1 the low byte, R2 the high), 127 EOF# (OS_Args 5 on handle R1, the answer in R1), 124 to 126 the escape condition, 129 INKEY, 71 the alphabet and keyboard (through Service_International), 138 and 153 put a character in buffer R1 (only 0, the keyboard buffer, which is how a keyboard driver gives the OS a key; 153 reads the escape character as an escape and 138 does not; C set if it was full); 7, 8 and &9C the serial port through SerialV, 12,0 the auto-repeat pair from CMOS, 18 clears the soft keys, 19 waits for a VSync, 20 and 25 reset the font (Service_International, then the VDU module), &72 *SHADOW, &76 and &78 accepted, &7B the printer, &82 and &83 the machine's high address and OSHWM, &8B *OPT, &8F issues a service, &90 *TV, &9D BPut, &A6 and &A7 where the variables are, and &CA tells UpCallV before and after it changes. &A6 to &FF read and write variables: new = (old AND R2) EOR R1, the old in R1, the next in R2.  Any other is offered as Service_UKByte, which is how the VDU module's (&6A, &70, &71, &87, 163,242) arrive; 5.30's unused reasons are among them.  C comes back clear, as 32-bit RISC OS leaves it, except: set by a variable from &A8 up, by 13 and 14 on an event out of range or saturated, by INKEY and by a full buffer.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &FE | BadCommand | ENOENT | Command not recognised (a reason nobody handles) |
| &F7 | FX0 | - | the OS's name and version (OS_Byte 0, R1 = 0) |

**Reason codes** (in R0 mask &FF):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &70 | WriteVDUBank | SAFE | caller | Selects the screen bank the VDU drivers write to. |
| &71 | DisplayBank | SAFE | caller | Selects the screen bank the display shows. |
| &87 | ReadCharacterAndMode | SAFE | caller | Reads the character at the text cursor and the screen mode. |

#### OS_Byte &70: WriteVDUBank

*Selects the screen bank the VDU drivers write to.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &70 |
| On entry | R1 (X1) | uint32 | the bank, from 1; 0 the default |
| On exit | R1 (X1) | uint32 | the bank it was, 0 if the default |

Offered as Service_UKByte to the VDU module, which owns the banks (s.vdu.vdu23:1236-1291, DoSetDriverBank), with the caller's interrupts, because the module waits for its own lock.

#### OS_Byte &71: DisplayBank

*Selects the screen bank the display shows.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &71 |
| On entry | R1 (X1) | uint32 | the bank, from 1; 0 the default |
| On exit | R1 (X1) | uint32 | the bank it was, 0 if the default |

The same, for DoSetDisplayBank (s.vdu.vdu23:1293-1336).

#### OS_Byte &87: ReadCharacterAndMode

*Reads the character at the text cursor and the screen mode.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &87 |
| On exit | R1 (X1) | uint32 | the character there (32 to 255, not 127), or 0 if it is none of them |
| On exit | R2 (X2) | uint64 | the mode: its number, or its selector, as OS_ScreenMode 1 gives it |

Offered as Service_UKByte to the VDU module (s.PMF.osbyte:1074, Osbyte87; s.vdu.vduwrch:2941, DoOSBYTE87 and ReadCharacter), with the caller's interrupts, because the module waits for its own lock. BASIC's MODE reads the mode with it.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/osbyte.

### OS_Word (SWI &07)

*Reads and writes what needs more than registers, by reason.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | byte | the reason |
| On entry | R1 (X1) | pointer | its block, whose shape the reason defines |

Reasons 9 to 13 and 21 are the VDU driver's and go to VduV (&2E): 9 reads a point, 10 a character definition, 11 reads the palette, 12 writes it, 13 reads the last two graphics cursors, and 21 is the pointer (Doc.Interface.Graphics).  21's sub-reasons 1 to 4 are the mouse's, which the kernel answers itself, as 32-bit RISC OS does: 1 sets the bounding box, 2 the multipliers, 3 where it is (which empties its buffer), and 4 reads where it is without the buffer, each from the graphics origin.  Any other reason is offered as Service_UKWord.  14 reads the real-time clock (0 as a string, 1 in BCD, 2 BCD to a string, 3 the five bytes) and 15 sets it (5 the five bytes, 8 the time, 15 the date, 24 both, as strings), in the territory's local time through the Territory SWIs, as s.PMF.osword does (c.rtcword).  0 reads a line into a buffer at a 16-bit address (OS_ReadLine32), 1 and 2 the system clock, 3 and 4 the interval timer (Event 5 as it crosses zero, c.intervaltimer), 7 SOUND.  Not yet: 22, the screen start, which is the VDU module's and it does not answer.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &FE | BadCommand | ENOENT | Command not recognised (a reason nobody handles) |
| &FC | BadAddress | EFAULT | Address not recognised (a block for 21,1 to 4 the caller may not read, or for 21,4 write) |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_File (SWI &08)

*Reads, writes, loads, saves and deletes whole files and directories.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to FileV, as on 32-bit RISC OS; FileSwitch (Sources.FileSys. FileSwitch) claims it and does the work, with 32-bit FileSwitch's registers and reasons (Doc.Kernel.Architecture, "Storage"). Without a claimant: "SWI not known".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/filing.

### OS_Args (SWI &09)

*Reads and sets an open file's pointer, extent and information.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to ArgsV, as on 32-bit RISC OS; FileSwitch (Sources.FileSys. FileSwitch) claims it and does the work, with 32-bit FileSwitch's registers and reasons (Doc.Kernel.Architecture, "Storage"). Without a claimant: "SWI not known".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/filing.

### OS_BGet (SWI &0A)

*Reads a byte from an open file.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to BGetV, as on 32-bit RISC OS; FileSwitch (Sources.FileSys. FileSwitch) claims it and does the work, with 32-bit FileSwitch's registers and reasons (Doc.Kernel.Architecture, "Storage"). Without a claimant: "SWI not known".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/filing.

### OS_BPut (SWI &0B)

*Writes a byte to an open file.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to BPutV, as on 32-bit RISC OS; FileSwitch (Sources.FileSys. FileSwitch) claims it and does the work, with 32-bit FileSwitch's registers and reasons (Doc.Kernel.Architecture, "Storage"). Without a claimant: "SWI not known".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/filing.

### OS_GBPB (SWI &0C)

*Reads and writes bytes of open files, and reads directories.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to GBPBV, as on 32-bit RISC OS; FileSwitch (Sources.FileSys. FileSwitch) claims it and does the work, with 32-bit FileSwitch's registers and reasons (Doc.Kernel.Architecture, "Storage"). Without a claimant: "SWI not known".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/filing.

### OS_Find (SWI &0D)

*Opens and closes files.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to FindV, as on 32-bit RISC OS; FileSwitch (Sources.FileSys. FileSwitch) claims it and does the work, with 32-bit FileSwitch's registers and reasons (Doc.Kernel.Architecture, "Storage"). Without a claimant: "SWI not known".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/filing.

### OS_ReadLine (SWI &0E)

*Reads a line from the input stream, with editing.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | the buffer |
| On entry | R1 (X1) | size | its length, less the CR at the end |
| On entry | R2 (X2) | char | the lowest character to keep |
| On entry | R3 (X3) | char | the highest |
| On exit | R1 (X1) | size | the length read, without the CR |

As OS_ReadLine32 with R4 = 0: R0 is a whole address, with no flags, as on RISC OS 5.  C is set on an escape.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &46C | NotForeground | EIO | Only the foreground reads the keyboard |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/input.

### OS_Control (SWI &0F)

*Reads or sets the error, escape and event handlers at once.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | code | the error handler, or 0 to leave it |
| On entry | R1 (X1) | pointer | its buffer, or 0 to leave it |
| On entry | R2 (X2) | code | the escape handler, or 0 to leave it |
| On entry | R3 (X3) | code | the event handler, or 0 to leave it |
| On exit | R0 (X0) | code | the error handler it had |
| On exit | R1 (X1) | pointer | the buffer it had |
| On exit | R2 (X2) | code | the escape handler it had |
| On exit | R3 (X3) | code | the event handler it had |

The older call that OS_ChangeEnvironment replaced, and done by calling it three times, which is how the 32-bit kernel does it (s.Middle, SCTRL).  Use OS_ChangeEnvironment in new code: this one cannot say an R12 for any of the three handlers.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1B0 | BadEnvNumber | EINVAL | Bad Environment number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_GetEnv (SWI &10)

*Reads the program's command line, memory limit and start time.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On exit | R0 (X0) | string | the command line |
| On exit | R1 (X1) | address | the memory limit: the top of application space it may use |
| On exit | R2 (X2) | pointer | the 5-byte time it started, in centiseconds |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_Exit (SWI &11)

*Ends the program, through its exit handler.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | error | an error block, or 0 |
| On entry | R1 (X1) | uint32 | "ABEX" (&58454241) if R2 holds a return code |
| On entry | R2 (X2) | int32 | the return code |

A return code above &100 goes to the error handler instead, with R0 as its error if R0 is one.  The exit handler is entered at EL0 with X0 = 0, X1 as it was, X2 the return code and X12 its value; by default, the program ends.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E2 | RCExc | ERANGE | Return code limit exceeded (or Negative return code) |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_SetEnv (SWI &12)

*Reads or sets the exit handler, the memory limit and the four exception handlers at once.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | code | the exit handler, or 0 to leave it |
| On entry | R1 (X1) | address | the memory limit, or 0 to leave it |
| On entry | R4 (X4) | code | the undefined instruction handler, or 0 |
| On entry | R5 (X5) | code | the prefetch abort handler, or 0 |
| On entry | R6 (X6) | code | the data abort handler, or 0 |
| On entry | R7 (X7) | code | the address exception handler, or 0 |
| On exit | R0 (X0) | code | the exit handler it had |
| On exit | R1 (X1) | address | the memory limit it had |
| On exit | R4 (X4) | code | the undefined instruction handler it had |
| On exit | R5 (X5) | code | the prefetch abort handler it had |
| On exit | R6 (X6) | code | the data abort handler it had |
| On exit | R7 (X7) | code | the address exception handler it had |

The older call that OS_ChangeEnvironment replaced, and done by calling it six times (s.Middle, SSTENV).  Use OS_ChangeEnvironment in new code.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1B0 | BadEnvNumber | EINVAL | Bad Environment number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_IntOn (SWI &13)

*The caller returns with interrupts on.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.

No registers are read or written; all are preserved.

Only a module may use these: a program runs at EL0, where turning interrupts off would stop the CPU it is on from being scheduled again and would not stop the others in any case.  On this machine "interrupts off" means "nothing else in the compatibility domain", which is the RISC OS lock's job (Doc.Kernel.Architecture).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4E9 | IntNotProgram | EPERM | Only a module may turn interrupts off |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/riscoslock.

### OS_IntOff (SWI &14)

*The caller returns with interrupts off.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.

No registers are read or written; all are preserved.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4E9 | IntNotProgram | EPERM | Only a module may turn interrupts off |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/riscoslock.

### OS_CallBack (SWI &15)

*Sets or reads the callback handler, as OS_ChangeEnvironment 7 does.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | its register block, or 0 to leave it |
| On entry | R1 (X1) | code | the handler, or 0 to leave it |
| On entry | R2 (X2) | address | its R12, or 0 to leave it |
| On exit | R0 (X0) | pointer | the register block it had |
| On exit | R1 (X1) | code | the handler it had |
| On exit | R2 (X2) | address | the R12 it had |

The older way of setting one handler, from before OS_ChangeEnvironment (Kernel s.Kernel:1448-1459).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1FA | BadEnvNumber | EINVAL | Bad Environment number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_EnterOS (SWI &16)

*Refused: a program's code never runs at EL1.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

No registers are read or written; all are preserved.

Doc.Interface.ABI, "Memory that holds code".

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E6 | NoSuchSWI | ENOSYS | OS_EnterOS is not available: programs run at EL0 only |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_BreakPt (SWI &17)

*Takes a breakpoint: saves the registers and enters the breakpoint handler.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

No registers are read or written; all are preserved.

The registers as they were when the SWI was called are written to the breakpoint handler's buffer, in RISC OS's order: X0 to X30, then SP, then the PC of the SWI, then the flags (s.Middle, SBRKPT).  The handler is then entered at EL0 with X12 its value.  Without a handler of its own, the program's default one reports "Breakpoint". For debugging a program; a module takes a breakpoint through OS_Debug (Doc.Interface.Programs).

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_BreakCtrl (SWI &18)

*Sets or reads the breakpoint handler, as OS_ChangeEnvironment 8 does.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | its register block, or 0 to leave it |
| On entry | R1 (X1) | code | the handler, or 0 to leave it |
| On entry | R2 (X2) | address | its R12, or 0 to leave it |
| On exit | R0 (X0) | pointer | the register block it had |
| On exit | R1 (X1) | code | the handler it had |
| On exit | R2 (X2) | address | the R12 it had |

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1FA | BadEnvNumber | EINVAL | Bad Environment number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_UnusedSWI (SWI &19)

*Reads or sets the handler called when a SWI is not known.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | code | the handler, or 0 to read it |
| On exit | R0 (X0) | code | the handler it had |

OS_ChangeEnvironment 12 by another name, and the only part of that handler this call can reach is its address (s.Middle, SUNUSED).

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_UpdateMEMC (SWI &1A)

*Reads and writes the soft copy of the MEMC1 control register.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | bits32 | the new bits |
| On entry | R1 (X1) | bits32 | which bits to change |
| On exit | R0 (X0) | bits32 | the soft copy as it was |

5.30's, ported (s.ExtraSWIs, SSETMEMC; ruled 04/11/2026 for !ChangeFSI, which clears bit 10 to work faster): the new copy is (old AND NOT R1) OR (R0 AND R1), its top 12 bits forced to &036, and only bit 10, video DMA, does anything: clear, the display is blanked, set, it is shown (GraphicsV 4, SetBlank).  A mode change sets bit 10 in the copy and does not call this (s.vdu.vdudriver: 939-947).  The MMU is OS_MMUControl's.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/screen.

### OS_SetCallBack (SWI &1B)

*Asks for the callback handler to run as soon as it is safe.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

No registers are read or written; all are preserved.

The older call, which sets the flag rather than adding a routine to a list: the program's own callback handler (OS_ChangeEnvironment 7) is entered the next time the kernel is about to return to it (s.Middle, SSETCALL).  A module wanting a routine of its own called uses OS_AddCallBack.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_Mouse (SWI &1C)

*Reads the mouse: where it is, which buttons are down, and when.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On exit | R0 (X0) | int32 | x, in OS units from the graphics origin |
| On exit | R1 (X1) | int32 | y, in OS units from the graphics origin |
| On exit | R2 (X2) | uint32 | the buttons: bit 0 right, bit 1 middle, bit 2 left |
| On exit | R3 (X3) | uint32 | when, in centiseconds since reset (OS_ReadMonotonicTime) |

The oldest change of the buttons from the mouse's buffer (buffer 9, 64 bytes, nine bytes a change, so seven at once), with where the mouse was and when, brought inside the bounding box as it is now; or, with the buffer empty, where the mouse is and the buttons now. Each change goes in when a mouse driver sends it along KeyV, so a click made between two calls is two calls' worth and is not lost; a change made while the buffer is full is.  OS_Byte 128 with R1 = &F6 counts the bytes in it and OS_Byte 21,9 empties it. Passed to MouseV (&1A) first, as on 32-bit RISC OS, with the kernel's own reader (s.PMF.mouse, ReadMouse) at the bottom, so a module may put another pointing device in front.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/mouse.

### OS_Heap (SWI &1D)

*Manages a heap: a block of memory handed out in pieces.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** PER-RESOURCE: the dispatcher takes the RISC OS lock (Sources/Kernel/c/swi treats every level below SAFE alike); interrupts off on the calling CPU while it runs.
Each reason has its own level, given in its heading.

The 32-bit heap format, with 16-byte granules, so every block is 16-byte aligned when the heap is (Doc.Interface.ABI, "Heaps").  Not safe on one heap from two threads at once: it runs under the RISC OS lock. Bit 31 of R0 set: the call is 32-bit code's, through the translator, and is given 5.30's heap manager's granule of 4 bytes, with no free block left smaller than 8 (Kernel s.HeapMan:628-629, 654-658).  The Toolbox sizes its heap's growth by that rule and failed with 16.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &180 | HeapBadReason | EINVAL | Bad reason code |
| &181 | HeapFail_Init | EINVAL | Can't initialise heap |
| &182 | HeapFail_BadDesc | EINVAL | Bad heap descriptor |
| &183 | HeapFail_BadLink | EINVAL | Heap corrupted |
| &184 | HeapFail_Alloc | ENOMEM | Heap Full |
| &185 | HeapFail_NotABlock | EINVAL | Not a heap block |
| &186 | HeapFail_BadExtend | ENOMEM | No RAM for extending heap |
| &187 | HeapFail_ExcessiveShrink | EINVAL | Can't shrink heap any further |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &0 | Init | PER-RESOURCE | off | Makes a heap. |
| &1 | Desc | PER-RESOURCE | off | Describes a heap. |
| &2 | Get | PER-RESOURCE | off | Claims a block. |
| &3 | Free | PER-RESOURCE | off | Frees a block. |
| &4 | ExtendBlock | PER-RESOURCE | off | Grows or shrinks a block, which may move. |
| &5 | ExtendHeap | PER-RESOURCE | off | Grows or shrinks the heap itself. |
| &6 | ReadBlockSize | PER-RESOURCE | off | Reads a block's size. |
| &7 | GetAligned | PER-RESOURCE | off | Claims a block at an aligned address. |
| &8 | GetSkewAligned | PER-RESOURCE | off | Claims a block aligned as if the heap were elsewhere. |

#### OS_Heap &0: Init

*Makes a heap.* PER-RESOURCE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0 |
| On entry | R1 (X1) | pointer | the heap, 4-byte aligned (16 for aligned claims) |
| On entry | R3 (X3) | size | its size, less than 4 GB |

#### OS_Heap &1: Desc

*Describes a heap.* PER-RESOURCE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1 |
| On entry | R1 (X1) | pointer | the heap |
| On exit | R2 (X2) | size | the largest block that could be claimed |
| On exit | R3 (X3) | size | all the free space |

#### OS_Heap &2: Get

*Claims a block.* PER-RESOURCE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2 |
| On entry | R1 (X1) | pointer | the heap |
| On entry | R3 (X3) | size | the size wanted |
| On exit | R2 (X2) | pointer | the block, 16-byte aligned; 0 if there is no room |

#### OS_Heap &3: Free

*Frees a block.* PER-RESOURCE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3 |
| On entry | R1 (X1) | pointer | the heap |
| On entry | R2 (X2) | pointer | the block |

#### OS_Heap &4: ExtendBlock

*Grows or shrinks a block, which may move.* PER-RESOURCE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &4 |
| On entry | R1 (X1) | pointer | the heap |
| On entry | R2 (X2) | pointer | the block |
| On entry | R3 (X3) | int64 | the change in size |
| On exit | R2 (X2) | pointer | the block, or -1 if it shrank to nothing and was freed |

#### OS_Heap &5: ExtendHeap

*Grows or shrinks the heap itself.* PER-RESOURCE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &5 |
| On entry | R1 (X1) | pointer | the heap |
| On entry | R3 (X3) | int64 | the change in size |
| On exit | R3 (X3) | int64 | the change made (for too large a shrink, how far it could go) |

#### OS_Heap &6: ReadBlockSize

*Reads a block's size.* PER-RESOURCE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &6 |
| On entry | R1 (X1) | pointer | the heap |
| On entry | R2 (X2) | pointer | the block |
| On exit | R3 (X3) | size | its size, with its 4-byte size word |

#### OS_Heap &7: GetAligned

*Claims a block at an aligned address.* PER-RESOURCE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &7 |
| On entry | R1 (X1) | pointer | the heap |
| On entry | R2 (X2) | size | the alignment: a power of 2, or 0 (at least 16) |
| On entry | R3 (X3) | size | the size wanted |
| On entry | R4 (X4) | size | a boundary it must not cross: a power of 2, or 0 for none |
| On exit | R2 (X2) | pointer | the block; 0 if there is no room |

#### OS_Heap &8: GetSkewAligned

*Claims a block aligned as if the heap were elsewhere.* PER-RESOURCE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &8 |
| On entry | R1 (X1) | pointer | the heap |
| On entry | R2 (X2) | size | the alignment, as for reason 7 |
| On entry | R3 (X3) | size | the size wanted |
| On entry | R4 (X4) | size | the boundary, as for reason 7 |
| On entry | R5 (X5) | address | where the heap is taken to be, 16-byte aligned |
| On exit | R2 (X2) | pointer | the block; 0 if there is no room |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/heap.

### OS_Module (SWI &1E)

*Loads, starts, finds and removes modules, and manages the RMA.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

The module chain is guarded by the RISC OS lock, so its reasons run holding it, with interrupts on, as the 32-bit kernel runs them; the RMA's reasons need only the RMA's own lock (Sources.Kernel h.module).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &100 | NotMod | ENOEXEC | This is not a relocatable module |
| &101 | MHNoRoom | ENOMEM | No room in RMA |
| &102 | RMNotFound | ENOENT | Module not found |
| &105 | BadModuleReason | EINVAL | Unknown OS_Module call |
| &108 | NoMoreModules | ENOENT | No more modules |
| &109 | NoMoreIncarnations | ENOENT | No more incarnations of that module |
| &10A | PostfixNeeded | EINVAL | Postfix not specified |
| &10B | IncarnationExists | EEXIST | Incarnation already exists |
| &10C | IncarnationNotFound | ENOENT | Incarnation not found |
| &10E | BadRMHeaderField | ENOEXEC | Illegal header field in module |
| &117 | RMAlignment | EINVAL | Bad alignment request |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Run | UNSAFE | off | Loads a module from a file (as Load), then enters it (as Enter). |
| &01 | Load | UNSAFE | off | Loads a module from a file (type &FFA), replacing one of its title. |
| &02 | Enter | UNSAFE | on | Enters a module as an application, at EL0 in a process of its own. |
| &03 | ReInit | UNSAFE | on | Restarts a module, or starts a ROM module that is not running. |
| &04 | Delete | UNSAFE | on | Finalises an instance; the module goes with its last. |
| &05 | RMADesc | SAFE | off | Describes the RMA. |
| &06 | Claim | SAFE | off | Claims a block of the RMA, growing it if need be. |
| &07 | Free | SAFE | off | Frees a block of the RMA. |
| &08 | Tidy | UNSAFE | on | Does nothing, as on RISC OS 5. |
| &09 | Clear | UNSAFE | on | Removes every module that did not come from the ROM. |
| &0A | AddArea | UNSAFE | on | Starts a module that is in an RMA block, copying it into the module area and freeing the block. |
| &0B | CopyArea | UNSAFE | on | Starts a copy of a module that is in memory. |
| &0C | GetNames | UNSAFE | on | Enumerates modules and their instances. |
| &0D | ExtendBlock | SAFE | off | Grows or shrinks a block of the RMA, which may move. |
| &0E | NewIncarnation | UNSAFE | on | Starts another instance, if the module allows one (flags bit 3). |
| &0F | RenameIncarnation | UNSAFE | on | Renames an instance. |
| &10 | MakePreferred | UNSAFE | on | Makes an instance the one SWIs go to. |
| &11 | AddPoduleModule | UNSAFE | off | Starts a module from an expansion card: there are none. |
| &12 | LookupName | UNSAFE | on | Finds a module by name. |
| &13 | EnumerateROM_Modules | UNSAFE | on | Enumerates the ROM modules. |
| &14 | EnumerateROM_ModulesWithInfo | UNSAFE | on | As reason 19, and its version. |
| &15 | FindEndOfROM_ModuleChain | UNSAFE | on | Finds where the ROM modules end. |
| &16 | EnumerateROM_ModulesWithPWP | UNSAFE | on | As reason 12, with a pointer to the private word. |
| &18 | ClaimAligned | SAFE | off | Claims an aligned block of the RMA. |

#### OS_Module &00: Run

*Loads a module from a file (as Load), then enters it (as Enter).* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | string | the file's name, then the module's environment string |

#### OS_Module &01: Load

*Loads a module from a file (type &FFA), replacing one of its title.* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | string | the file's name, then the module's environment string |

#### OS_Module &02: Enter

*Enters a module as an application, at EL0 in a process of its own.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |

#### OS_Module &03: ReInit

*Restarts a module, or starts a ROM module that is not running.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | string | the module's name[%instance], then its environment string |

#### OS_Module &04: Delete

*Finalises an instance; the module goes with its last.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | string | the module's name[%instance] |

#### OS_Module &05: RMADesc

*Describes the RMA.* SAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On exit | R2 (X2) | size | the largest block that could be claimed without growing it |
| On exit | R3 (X3) | size | all the free space |

#### OS_Module &06: Claim

*Claims a block of the RMA, growing it if need be.* SAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R3 (X3) | size | the size wanted |
| On exit | R2 (X2) | pointer | the block, 16-byte aligned, readable and writable at EL0 and EL1 |

#### OS_Module &07: Free

*Frees a block of the RMA.* SAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R2 (X2) | pointer | the block |

#### OS_Module &08: Tidy

*Does nothing, as on RISC OS 5.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |

#### OS_Module &09: Clear

*Removes every module that did not come from the ROM.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |

#### OS_Module &0A: AddArea

*Starts a module that is in an RMA block, copying it into the module area and freeing the block.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | pointer | the block |

#### OS_Module &0B: CopyArea

*Starts a copy of a module that is in memory.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R1 (X1) | pointer | the module |
| On entry | R2 (X2) | size | its size |

#### OS_Module &0C: GetNames

*Enumerates modules and their instances.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | uint32 | the module's number in the chain |
| On entry | R2 (X2) | uint32 | the instance's number |
| On exit | R1 (X1) | uint32 | the next module's number |
| On exit | R2 (X2) | uint32 | the next instance's number |
| On exit | R3 (X3) | pointer | the module |
| On exit | R4 (X4) | uint64 | the instance's private word |
| On exit | R5 (X5) | string | the instance's name |

#### OS_Module &0D: ExtendBlock

*Grows or shrinks a block of the RMA, which may move.* SAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R2 (X2) | pointer | the block |
| On entry | R3 (X3) | int64 | the change in size |
| On exit | R2 (X2) | pointer | the block |

#### OS_Module &0E: NewIncarnation

*Starts another instance, if the module allows one (flags bit 3).* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R1 (X1) | string | name%instance, then its environment string |

#### OS_Module &0F: RenameIncarnation

*Renames an instance.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R1 (X1) | string | the module's name[%instance] |
| On entry | R2 (X2) | string | the new name |

#### OS_Module &10: MakePreferred

*Makes an instance the one SWIs go to.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R1 (X1) | string | name%instance |

#### OS_Module &11: AddPoduleModule

*Starts a module from an expansion card: there are none.* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |

#### OS_Module &12: LookupName

*Finds a module by name.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &12 |
| On entry | R1 (X1) | string | the module's name[%instance] |
| On exit | R1 (X1) | uint32 | the module's number in the chain |
| On exit | R2 (X2) | uint32 | the instance's number |
| On exit | R3 (X3) | pointer | the module |
| On exit | R4 (X4) | uint64 | the instance's private word |
| On exit | R5 (X5) | string | the instance's name |

#### OS_Module &13: EnumerateROM_Modules

*Enumerates the ROM modules.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &13 |
| On entry | R1 (X1) | uint32 | the ROM module's number |
| On entry | R2 (X2) | int32 | -1, the main ROM: there are no others |
| On exit | R1 (X1) | uint32 | the next one's number |
| On exit | R3 (X3) | string | its title |
| On exit | R4 (X4) | int32 | 0 if it is not in the chain, 1 if it is |

#### OS_Module &14: EnumerateROM_ModulesWithInfo

*As reason 19, and its version.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &14 |
| On exit | R6 (X6) | bits32 | its version, in BCD: 1.23 is &00012300 |

#### OS_Module &15: FindEndOfROM_ModuleChain

*Finds where the ROM modules end.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &15 |
| On entry | R1 (X1) | int32 | -1 |
| On exit | R2 (X2) | pointer | just after the ROM module chain's end |

#### OS_Module &16: EnumerateROM_ModulesWithPWP

*As reason 12, with a pointer to the private word.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &16 |
| On exit | R4 (X4) | pointer | the instance's private word |

#### OS_Module &18: ClaimAligned

*Claims an aligned block of the RMA.* SAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &18 |
| On entry | R3 (X3) | size | the size wanted |
| On entry | R4 (X4) | size | the alignment: a power of 2 |
| On exit | R2 (X2) | pointer | the block |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/module.

### OS_Claim (SWI &1F)

*Claims a software vector: adds a claimant to the front of its chain.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the vector |
| On entry | R1 (X1) | code | the claimant |
| On entry | R2 (X2) | address | its R12 |

Any claim of the same address and R2 goes first (Kernel s.ArthurSWIs :371-400).  A claimant in an SMP-safe module's code is called without the RISC OS lock; any other, holding it (Sources.Kernel h.vectors).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1A0 | BadClaimNum | EINVAL | Bad vector number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vectors.

### OS_Release (SWI &20)

*Releases a software vector.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the vector |
| On entry | R1 (X1) | code | the claimant |
| On entry | R2 (X2) | address | its R12 |

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1A1 | NaffRelease | EINVAL | Bad vector release |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vectors.

### OS_ReadUnsigned (SWI &21)

*Reads a number from a string.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | bits32 | the base in bits 0 to 7, and the flags: bit 31 the terminator must be a separator, 30 it must be 0 to 255, 29 it must be 0 to R2, 28 read 64 bits into R2 and R3 |
| On entry | R1 (X1) | string | the string |
| On entry | R2 (X2) | uint64 | the largest it may be, for bit 29 |
| On entry | R4 (X4) | uint32 | "WIDE" (&45444957), or the flags are read the old way |
| On exit | R1 (X1) | pointer | the first character it did not use |
| On exit | R2 (X2) | uint64 | the number, or 0 if there was an error |
| On exit | R4 (X4) | bits32 | which flags this kernel understands |

Decimal, or hexadecimal after an "&", or in a base the string gives as "base_digits"; leading spaces are skipped (Kernel s.ArthurSWIs). R4 must hold "WIDE" (&45444957) for the flags in R0 to be read as they are here, which is how a caller that knows them is told apart from one that does not; R4 comes back saying which are understood either way.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1AC | BadNumber | EINVAL | Bad number |
| &1AE | NumberTooBig | ERANGE | Number too big |
| &1B3 | BadBase | EINVAL | Bad base for number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert.

### OS_GenerateEvent (SWI &22)

*Raises an event, which is offered to the event vector.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the event number |
| On entry | R1 (X1) | any | its parameters, as the event defines, and R2 on |

Events 0 to 31 each have a semaphore: OS_Byte 14 enables one and OS_Byte 13 disables it, and an event is raised only while its semaphore is not zero.  Events 32 and above are always raised. Every register is kept, and so are the flags: the 32-bit kernel's OSEVEN says in C whether the event was enabled, but its OS_GenerateEvent puts the caller's flags back before it returns (Kernel s.NewIRQs:485-492), so a caller cannot tell either way.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/events.

### OS_ReadVarVal (SWI &23)

*Reads a system variable, or the next that matches a wildcarded name.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the name; * and |
| On entry | R1 (X1) | pointer | a buffer |
| On entry | R2 (X2) | int32 | its size; &lt; 0 to read only the length |
| On entry | R3 (X3) | any | 0, or the context from the last call |
| On entry | R4 (X4) | uint32 | 3 to expand a macro or number; anything else to read it raw |
| On exit | R2 (X2) | int32 | the bytes read; NOT the length, if R2 was &lt; 0 |
| On exit | R3 (X3) | any | the context, for the next call |
| On exit | R4 (X4) | uint32 | the type: 0 string, 1 number, 2 macro |

As the 32-bit kernel's (Kernel s.Arthur2:873-1087).  R2 is taken as 32 bits.  A code variable's read entry is called, and it reads as a string.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &124 | VarCantFind | ENOENT | System variable '&lt;name&gt;' not found |
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/sysvars.

### OS_SetVarVal (SWI &24)

*Sets, makes or removes a system variable.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the name; * and |
| On entry | R1 (X1) | pointer | the value |
| On entry | R2 (X2) | int32 | its length (types 4 and 16); &lt; 0 to remove the variable |
| On entry | R3 (X3) | any | 0, or the context, when removing |
| On entry | R4 (X4) | uint32 | 0 string, GSTransed; 1 number; 2 macro; 3 expression, evaluated; 4 literal string; 16 code |
| On exit | R3 (X3) | any | when removing, the context to carry on from |
| On exit | R4 (X4) | uint32 | for type 3, what it became: 1 number, 4 string |

As the 32-bit kernel's (Kernel s.Arthur2:1090-1743).  A code variable's value is RiscOS-64's: three addresses, its write entry, its read entry and its R12, as the heap holds no code (Doc.Interface.ABI, "System variables").

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &120 | BadMacVal | EINVAL | Bad macro value |
| &121 | BadVarNam | EINVAL | Variable name not recognised |
| &122 | BadVarType | EINVAL | Bad variable type |
| &123 | VarNoRoom | ENOMEM | The area of memory reserved for the system variables is full |
| &124 | VarCantFind | ENOENT | System variable '&lt;name&gt;' not found |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/sysvars.

### OS_GSInit (SWI &25)

*Starts reading a string with GSRead, as GSTrans reads it.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the string |
| On entry | R2 (X2) | bits32 | bit 31: a quote is not special; 30: \| is itself; 29: a space ends it |
| On exit | R0 (X0) | any | the state, for GSRead |
| On exit | R1 (X1) | char | the first character after spaces |
| On exit | R2 (X2) | bits32 | the state, for GSRead |

The reading's state beyond R0 and R2 is the calling thread's. Z is set if the string is empty.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/gstrans.

### OS_GSRead (SWI &26)

*Reads the next character of a string, translated as GSTrans translates it.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | any | the state from GSInit or the last GSRead |
| On entry | R2 (X2) | bits32 | the same |
| On exit | R0 (X0) | any | the state, for the next |
| On exit | R1 (X1) | char | the character, or the terminator |
| On exit | R2 (X2) | bits32 | the state, for the next |

C is set at the end of the string.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &FD | BadString | EINVAL | String not recognised |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/gstrans.

### OS_GSTrans (SWI &27)

*Translates a string: variables, \| codes and quotes (Kernel s.Arthur2:435-866).*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the string |
| On entry | R1 (X1) | pointer | a buffer |
| On entry | R2 (X2) | bits32 | its size (bits 0 to 28), and GSInit's flags |
| On exit | R0 (X0) | pointer | past the string's terminator |
| On exit | R2 (X2) | size | the characters, with the terminator stored after them |

C is set if it did not fit.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &FD | BadString | EINVAL | String not recognised |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/gstrans.

### OS_BinaryToDecimal (SWI &28)

*Writes a signed 32-bit number into a buffer, with no terminator.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | int32 | the number |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R2 (X2) | size | how many characters were written |

Unlike the converters (&D0 to &E8) this leaves no terminator and says how many characters it wrote, so a caller building a line puts its own separator after it.  Leading zeros are dropped and a negative number is given a '-'.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert.

### OS_FSControl (SWI &29)

*Controls the filing systems: directories, file types, and commands on files.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to FSCV, as on 32-bit RISC OS; FileSwitch (Sources.FileSys. FileSwitch) claims it and does the work, with 32-bit FileSwitch's registers and reasons (Doc.Kernel.Architecture, "Storage"). Without a claimant: "SWI not known".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/filing.

### OS_ChangeDynamicArea (SWI &2A)

*Grows or shrinks a dynamic area.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the area |
| On entry | R1 (X1) | int64 | how much to change it by, signed |
| On exit | R1 (X1) | size | how much really moved |

A grow is rounded up to whole pages and clamped to the area's maximum; asking for more than there is moves what it can and says so in R1, and only the area's handler refusing is an error.  The handler is called before and after (Sources.Kernel h.dynamicarea), and Service_MemoryMoved goes out if anything moved.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &105 | BadDynamicArea | EINVAL | Unknown dynamic area |
| &1C1 | ChDynamNotAllMoved | ENOMEM | Unable to move memory |
| &101 | MHNoRoom | ENOMEM | No room in RMA |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/dynamicarea.

### OS_GenerateError (SWI &2B)

*Returns the error block it is given.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | error | the error block |
| On exit | R0 (X0) | error | the same, with V set |

XOS_GenerateError may be given anything in R0, which is returned without the check every other SWI's error pointer gets.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/oserror.

### OS_ReadEscapeState (SWI &2C)

*Reads whether there is an escape condition.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

No registers are read or written; all are preserved.

C is set if there is.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/input.

### OS_EvaluateExpression (SWI &2D)

*Evaluates an expression, of integers and strings (Kernel s.Arthur3:250-1165).*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the expression |
| On entry | R1 (X1) | pointer | a buffer, for a string result |
| On entry | R2 (X2) | size | its size |
| On exit | R1 (X1) | pointer | 0 for an integer; the buffer for a string |
| On exit | R2 (X2) | any | the integer, or the string's length |

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &162 | BadBra | EINVAL | Mismatched brackets |
| &164 | MissOpn | EINVAL | Missing operand |
| &165 | MissOpr | EINVAL | Missing operator |
| &166 | BadInt | EINVAL | String is not convertible to integer |
| &167 | StrOFlo | ERANGE | String too long |
| &168 | NaffItm | EINVAL | Unknown operand |
| &169 | DivZero | EDOM | Division by zero |
| &16B | BadNumb | EINVAL | Number not recognised |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/evaluate.

### OS_SpriteOp (SWI &2E)

*Sprites: the sprite area, defining, plotting, masks and scaling.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector". The reasons, with OSLib's C names for the veneers (swigen -o, oslib/osspriteop.h); R0 is the reason plus &100 or &200 for an area or a sprite given by address, as OSLib's flags argument.

**Reason codes** (in R0 mask &FF):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &02 | ScreenSave | SAFE | on | Screen save. |
| &03 | ScreenLoad | SAFE | on | Screen load. |
| &08 | ReadAreaCb | SAFE | on | Read area cb. |
| &09 | ClearSprites | SAFE | on | Clear sprites. |
| &0A | LoadSpriteFile | SAFE | on | Load sprite file. |
| &0B | MergeSpriteFile | SAFE | on | Merge sprite file. |
| &0C | SaveSpriteFile | SAFE | on | Save sprite file. |
| &0D | ReturnName | SAFE | on | Return name. |
| &0E | GetSprite | SAFE | on | Get sprite. |
| &0F | CreateSprite | SAFE | on | Create sprite. |
| &10 | GetSpriteUserCoords | SAFE | on | Get sprite user coords. |
| &11 | VerifyArea | SAFE | on | Verify area. |
| &18 | SelectSprite | SAFE | on | Select sprite. |
| &19 | DeleteSprite | SAFE | on | Delete sprite. |
| &1A | RenameSprite | SAFE | on | Rename sprite. |
| &1B | CopySprite | SAFE | on | Copy sprite. |
| &1C | PutSprite | SAFE | on | Put sprite. |
| &1D | CreateMask | SAFE | on | Create mask. |
| &1E | RemoveMask | SAFE | on | Remove mask. |
| &1F | InsertRow | SAFE | on | Insert row. |
| &20 | DeleteRow | SAFE | on | Delete row. |
| &21 | FlipAboutXaxis | SAFE | on | Flip about xaxis. |
| &22 | PutSpriteUserCoords | SAFE | on | Put sprite user coords. |
| &23 | AppendSprite | SAFE | on | Append sprite. |
| &24 | SetPointerShape | SAFE | on | Set pointer shape. |
| &25 | ReadPaletteSize | SAFE | on | Read palette size. |
| &28 | ReadSpriteSize | SAFE | on | Read sprite size. |
| &29 | ReadPixelColour | SAFE | on | Read pixel colour. |
| &2A | WritePixelColour | SAFE | on | Write pixel colour. |
| &2B | ReadPixelMask | SAFE | on | Read pixel mask. |
| &2C | WritePixelMask | SAFE | on | Write pixel mask. |
| &2D | InsertColumn | SAFE | on | Insert column. |
| &2E | DeleteColumn | SAFE | on | Delete column. |
| &2F | FlipAboutYaxis | SAFE | on | Flip about yaxis. |
| &30 | PlotMask | SAFE | on | Plot mask. |
| &31 | PlotMaskUserCoords | SAFE | on | Plot mask user coords. |
| &32 | PlotMaskScaled | SAFE | on | Plot mask scaled. |
| &33 | PaintCharScaled | SAFE | on | Paint char scaled. |
| &34 | PutSpriteScaled | SAFE | on | Put sprite scaled. |
| &35 | PutSpriteGreyScaled | SAFE | on | Put sprite grey scaled. |
| &36 | RemoveLeftHandWastage | SAFE | on | Remove left hand wastage. |
| &37 | PlotMaskTrfm | SAFE | on | Plot mask trfm. |
| &38 | PutSpriteTrfm | SAFE | on | Put sprite trfm. |
| &39 | InsertDeleteRows | SAFE | on | Insert delete rows. |
| &3A | InsertDeleteColumns | SAFE | on | Insert delete columns. |
| &3C | SwitchOutputToSprite | SAFE | on | Switch output to sprite. |
| &3D | SwitchOutputToMask | SAFE | on | Switch output to mask. |
| &3E | ReadSaveAreaSize | SAFE | on | Read save area size. |

#### OS_SpriteOp &02: ScreenSave

*Screen save.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R2 (X2) | string | file name |
| On entry | R3 (X3) | bool | save palette |

#### OS_SpriteOp &03: ScreenLoad

*Screen load.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R2 (X2) | string | file name |

#### OS_SpriteOp &08: ReadAreaCb

*Read area cb.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On exit | R2 (X2) | int32 | size |
| On exit | R3 (X3) | int32 | count |
| On exit | R4 (X4) | int32 | first |
| On exit | R5 (X5) | int32 | used |

#### OS_SpriteOp &09: ClearSprites

*Clear sprites.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |

#### OS_SpriteOp &0A: LoadSpriteFile

*Load sprite file.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | string | file name |

#### OS_SpriteOp &0B: MergeSpriteFile

*Merge sprite file.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | string | file name |

#### OS_SpriteOp &0C: SaveSpriteFile

*Save sprite file.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | string | file name |

#### OS_SpriteOp &0D: ReturnName

*Return name.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | string | buffer |
| On entry | R3 (X3) | int32 | size |
| On entry | R4 (X4) | int32 | sprite no |
| On exit | R3 (X3) | int32 | used |

#### OS_SpriteOp &0E: GetSprite

*Get sprite.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | string | sprite name |
| On entry | R3 (X3) | bool | get palette |
| On exit | R2 (X2) | pointer | header |

#### OS_SpriteOp &0F: CreateSprite

*Create sprite.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | string | sprite name |
| On entry | R3 (X3) | bool | create palette |
| On entry | R4 (X4) | int32 | width |
| On entry | R5 (X5) | int32 | height |
| On entry | R6 (X6) | any | mode |

#### OS_SpriteOp &10: GetSpriteUserCoords

*Get sprite user coords.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | string | sprite name |
| On entry | R3 (X3) | bool | get palette |
| On entry | R4 (X4) | int32 | x0 |
| On entry | R5 (X5) | int32 | y0 |
| On entry | R6 (X6) | int32 | x1 |
| On entry | R7 (X7) | int32 | y1 |

#### OS_SpriteOp &11: VerifyArea

*Verify area.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |

#### OS_SpriteOp &18: SelectSprite

*Select sprite.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &18 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On exit | R2 (X2) | pointer | header |

#### OS_SpriteOp &19: DeleteSprite

*Delete sprite.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &19 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |

#### OS_SpriteOp &1A: RenameSprite

*Rename sprite.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1A |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | string | sprite name |

#### OS_SpriteOp &1B: CopySprite

*Copy sprite.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1B |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | string | sprite name |

#### OS_SpriteOp &1C: PutSprite

*Put sprite.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1C |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R5 (X5) | bits32 | action |

#### OS_SpriteOp &1D: CreateMask

*Create mask.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1D |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |

#### OS_SpriteOp &1E: RemoveMask

*Remove mask.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1E |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |

#### OS_SpriteOp &1F: InsertRow

*Insert row.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1F |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | row |

#### OS_SpriteOp &20: DeleteRow

*Delete row.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &20 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | row |

#### OS_SpriteOp &21: FlipAboutXaxis

*Flip about xaxis.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &21 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |

#### OS_SpriteOp &22: PutSpriteUserCoords

*Put sprite user coords.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &22 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |
| On entry | R5 (X5) | bits32 | action |

#### OS_SpriteOp &23: AppendSprite

*Append sprite.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &23 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id0 |
| On entry | R3 (X3) | any | id1 |
| On entry | R4 (X4) | bool | append vertically |

#### OS_SpriteOp &24: SetPointerShape

*Set pointer shape.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &24 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | bits32 | pointer flags |
| On entry | R4 (X4) | int32 | xactive |
| On entry | R5 (X5) | int32 | yactive |
| On entry | R6 (X6) | pointer | factors |
| On entry | R7 (X7) | pointer | trans tab |

#### OS_SpriteOp &25: ReadPaletteSize

*Read palette size.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &25 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On exit | R3 (X3) | int32 | size |
| On exit | R4 (X4) | pointer | palette |
| On exit | R5 (X5) | any | mode |

#### OS_SpriteOp &28: ReadSpriteSize

*Read sprite size.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &28 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On exit | R3 (X3) | int32 | width |
| On exit | R4 (X4) | int32 | height |
| On exit | R5 (X5) | bool | mask |
| On exit | R6 (X6) | any | mode |

#### OS_SpriteOp &29: ReadPixelColour

*Read pixel colour.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &29 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |
| On exit | R5 (X5) | bits32 | gcol |
| On exit | R6 (X6) | int32 | tint |

#### OS_SpriteOp &2A: WritePixelColour

*Write pixel colour.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2A |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |
| On entry | R5 (X5) | bits32 | gcol |
| On entry | R6 (X6) | int32 | tint |

#### OS_SpriteOp &2B: ReadPixelMask

*Read pixel mask.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2B |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |
| On exit | R5 (X5) | bool | solid |

#### OS_SpriteOp &2C: WritePixelMask

*Write pixel mask.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2C |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |
| On entry | R5 (X5) | bool | solid |

#### OS_SpriteOp &2D: InsertColumn

*Insert column.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2D |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | column |

#### OS_SpriteOp &2E: DeleteColumn

*Delete column.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2E |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | column |

#### OS_SpriteOp &2F: FlipAboutYaxis

*Flip about yaxis.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2F |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |

#### OS_SpriteOp &30: PlotMask

*Plot mask.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &30 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |

#### OS_SpriteOp &31: PlotMaskUserCoords

*Plot mask user coords.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &31 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |

#### OS_SpriteOp &32: PlotMaskScaled

*Plot mask scaled.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &32 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |
| On entry | R5 (X5) | pointer | factors |

#### OS_SpriteOp &33: PaintCharScaled

*Paint char scaled.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &33 |
| On entry | R1 (X1) | byte | c |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |
| On entry | R6 (X6) | pointer | factors |

#### OS_SpriteOp &34: PutSpriteScaled

*Put sprite scaled.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &34 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |
| On entry | R5 (X5) | bits32 | action |
| On entry | R6 (X6) | pointer | factors |
| On entry | R7 (X7) | pointer | trans tab |

#### OS_SpriteOp &35: PutSpriteGreyScaled

*Put sprite grey scaled.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &35 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | x |
| On entry | R4 (X4) | int32 | y |
| On entry | R6 (X6) | pointer | factors |
| On entry | R7 (X7) | pointer | trans tab |

#### OS_SpriteOp &36: RemoveLeftHandWastage

*Remove left hand wastage.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &36 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |

#### OS_SpriteOp &37: PlotMaskTrfm

*Plot mask trfm.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &37 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | bits32 | trfm flags |
| On entry | R4 (X4) | pointer | source rect |
| On entry | R6 (X6) | pointer | trfm |

#### OS_SpriteOp &38: PutSpriteTrfm

*Put sprite trfm.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &38 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | bits32 | trfm flags |
| On entry | R4 (X4) | pointer | source rect |
| On entry | R5 (X5) | bits32 | action |
| On entry | R6 (X6) | pointer | trfm |
| On entry | R7 (X7) | pointer | trans tab |

#### OS_SpriteOp &39: InsertDeleteRows

*Insert delete rows.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &39 |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | row no |
| On entry | R4 (X4) | int32 | row count |

#### OS_SpriteOp &3A: InsertDeleteColumns

*Insert delete columns.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3A |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | int32 | column no |
| On entry | R4 (X4) | int32 | column count |

#### OS_SpriteOp &3C: SwitchOutputToSprite

*Switch output to sprite.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3C |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | pointer | save area |
| On exit | R0 (X0) | int32 | context0 |
| On exit | R1 (X1) | int32 | context1 |
| On exit | R2 (X2) | int32 | context2 |
| On exit | R3 (X3) | int32 | context3 |

#### OS_SpriteOp &3D: SwitchOutputToMask

*Switch output to mask.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3D |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On entry | R3 (X3) | pointer | save area |
| On exit | R0 (X0) | int32 | context0 |
| On exit | R1 (X1) | int32 | context1 |
| On exit | R2 (X2) | int32 | context2 |
| On exit | R3 (X3) | int32 | context3 |

#### OS_SpriteOp &3E: ReadSaveAreaSize

*Read save area size.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3E |
| On entry | R0 (X0) | bits32 | flags |
| On entry | R1 (X1) | pointer | area |
| On entry | R2 (X2) | any | id |
| On exit | R3 (X3) | int32 | size |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_ReadPalette (SWI &2F)

*A palette entry, in its logical form.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_ServiceCall (SWI &30)

*Issues a service call to every module that wants it.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R1 (X1) | uint32 | the service number |
| On entry | R0 (X0) | any | as the service defines, as are R2 to R8 |
| On exit | R1 (X1) | uint32 | 0 if a module claimed it |

R9 and above are preserved.  Modules whose service table lists the number are called first, in the order they started, then those with no table (Sources.Kernel h.module).

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/module.

### OS_ReadVduVariables (SWI &31)

*Reads VDU and mode variables, by index, into a block.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | the indices, ending in -1 |
| On entry | R1 (X1) | pointer | where the values go, one for each index |

Each value is a word, except ScreenStart (148) and DisplayStart (149), which are addresses: each of those is 8 bytes, aligned to 8 from the start of the block, and the values after it move up (Doc.Interface.ABI, rule 1). Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_ReadPoint (SWI &32)

*The colour and tint of a point on the screen.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | int32 | x, in OS units |
| On entry | R1 (X1) | int32 | y, in OS units |
| On exit | R2 (X2) | uint32 | the colour, or -1 if the point is off the screen |
| On exit | R3 (X3) | uint32 | the tint |
| On exit | R4 (X4) | uint32 | 0 if the point is on the screen, -1 if it is not |

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_UpCall (SWI &33)

*Asks the modules to deal with something before the caller gives up.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the reason |
| On entry | R1 (X1) | any | as the reason defines, and R2 to R9 |
| On exit | R0 (X0) | any | as the claimant left it, and R1 to R9; 0 if it was dealt with |

Goes to UpCallV (vector &1D).  Where a service call says that something has happened, an upcall asks whether something may happen, or hands over a problem the caller cannot solve.  The flags come back as the claimant left them.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/upcall.

### OS_CallAVector (SWI &34)

*Calls a software vector.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | any | to R8, as the vector defines |
| On entry | R9 (X9) | uint32 | the vector |
| On exit | R0 (X0) | any | to R8, and the flags, as its claimant left them |

KeyV (&13) and PointerV (&26) have the kernel's own claimant at the bottom, which a mouse driver reports to, as on 32-bit RISC OS: KeyV 1 and 2 with R1 a key going up and down, keys &70, &71 and &72 being the left, middle and right buttons, each change queued in the mouse's buffer (OS_Mouse) and raising Event_Mouse; and PointerV 3 (Report) with R2 and R3 the movement in counts, which the multipliers scale, or with "Abso" (&6F736241) in R4 a position. With "Unit" (&74696E55) in R4 the movement is in OS units and the multipliers (MouseStep) are not applied: a touchpad's, whose driver has its own speed. Not yet: KeyV 0 and the characters a key makes, which a keyboard here puts in the buffer itself (OS_Byte 153), and PointerV 0 and 9.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vectors.

### OS_ReadModeVariable (SWI &35)

*One mode variable of one mode.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | int32 | the mode, or -1 for the current one |
| On entry | R1 (X1) | uint32 | which variable |
| On exit | R2 (X2) | uint64 | its value; C set if the mode or the variable is bad |

All 64 bits for ScreenStart (148) and DisplayStart (149), which are addresses; every other value is a word, zero-extended. Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_RemoveCursors (SWI &36)

*Takes the cursors off the screen, to draw where they are.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_RestoreCursors (SWI &37)

*Puts them back.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_SWINumberToString (SWI &38)

*A SWI's name, from its number.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the SWI's number |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R2 (X2) | size | how many bytes were used, the terminator among them |

The kernel's own are named by the table swigen makes from Sources.Kernel.SWIs, so these names and Doc.Reference.OS's are the same thing and cannot drift apart; a module's come from the table in its own header.  An "X" in front is bit 17, the SWI that gives its error back rather than raising it. A number the kernel has no name for is given as "OS_&lt;number&gt;", and one in no module's chunk as "User_&lt;number&gt;", as on 32-bit RISC OS.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/swiname.

### OS_SWINumberFromString (SWI &39)

*A SWI's number, from its name.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R1 (X1) | string | the name |
| On exit | R0 (X0) | uint32 | its number |

The reverse of OS_SWINumberToString (&38).  The name ends at a zero or a space.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1B1 | BadSWIName | EINVAL | SWI name not known |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/swiname.

### OS_ValidateAddress (SWI &3A)

*Checks that a range of memory may be read and written.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | address | the start |
| On entry | R1 (X1) | address | the end, exclusive |

As the program on whose behalf the call is made sees it: its application space and what it may reach.  RISC OS asked only whether there was memory there; here the answer is whether the caller could write it, as a buffer given to the kernel or a module to fill must be (Sources.Kernel h.memcheck). C is clear if it may, set if not.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/memcheck.

### OS_CallAfter (SWI &3B)

*Calls a routine once, after a number of centiseconds.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the centiseconds |
| On entry | R1 (X1) | code | the routine |
| On entry | R2 (X2) | uint64 | its R12 |

The routine is called in the kernel's timer thread, holding the RISC OS lock, as the module it is in may not be SMP-safe, and returns as a RISC OS ticker routine does.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &184 | NoSpace | ENOMEM | Not enough memory for another ticker event |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/ticker.

### OS_CallEvery (SWI &3C)

*Calls a routine every so many centiseconds.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the period in centiseconds, less 1, as RISC OS has it |
| On entry | R1 (X1) | code | the routine |
| On entry | R2 (X2) | uint64 | its R12 |

As OS_CallAfter, again and again, until OS_RemoveTickerEvent.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &184 | NoSpace | ENOMEM | Not enough memory for another ticker event |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/ticker.

### OS_RemoveTickerEvent (SWI &3D)

*Removes the calls OS_CallAfter and OS_CallEvery asked for.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | code | the routine |
| On entry | R1 (X1) | uint64 | its R12 |

Every one with that routine and R12 goes.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/ticker.

### OS_InstallKeyHandler (SWI &3E)

*Reads or sets the handler offered each key before it reaches the input buffer, and reads the keyboard's id.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 1 to read the keyboard id, 0 to read the handler, else the new handler |
| On exit | R0 (X0) | uint32 | the keyboard id, or the handler it had |

s.PMF.key, InstallKeyHandler.  The handler is called with the character in R0 and its workspace in R12, and claims the key by returning with C set; a key it claims does not reach the buffer. 32-bit RISC OS calls its handler from the keyboard interrupt with a key number, because the kernel has the keyboard driver in it.  Here the keyboard is a module that hands the kernel characters (h.input, input_insert), so the handler is offered characters at that point: the same mechanism, at the only place this kernel has to offer it (Doc.Interface.ABI). The keyboard id is 0: the Pi's keyboards are USB, and the numbers RISC OS gives here name Acorn's own keyboards.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/input.

### OS_CheckModeValid (SWI &3F)

*Whether a mode can be shown, and what to use instead if not.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_ChangeEnvironment (SWI &40)

*Reads or sets one of the program's handlers.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the handler: 0 to 16 |
| On entry | R1 (X1) | address | its address, or 0 to leave it |
| On entry | R2 (X2) | uint64 | its value (R12, or R0 for the error handler), or 0 |
| On entry | R3 (X3) | pointer | its buffer, or 0 |
| On exit | R1 (X1) | address | the old address |
| On exit | R2 (X2) | uint64 | the old value |
| On exit | R3 (X3) | pointer | the old buffer |

Each keeps only the registers it has: 0 the memory limit, 1 to 4 the exception handlers, 6 the error handler (all three), 7 and 8 the callback and breakpoint handlers (all three), 9 to 12 escape, event, exit and unused SWI (address and value), 13 the exception dump area, 14 application space's end, 15 the current active object, 16 the upcall handler (Sources.Kernel h.environment).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1B0 | BadEnvNumber | EINVAL | Bad Environment number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_ClaimScreenMemory (SWI &41)

*Claims and releases memory in the screen's dynamic area.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_ReadMonotonicTime (SWI &42)

*Reads the time since the machine started.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On exit | R0 (X0) | uint64 | centiseconds since reset |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/clock.

### OS_SubstituteArgs (SWI &43)

*Puts arguments into a template: %0 to %9, %*0 to %*9 (Kernel s.MoreSWIs:17-198).*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the arguments |
| On entry | R1 (X1) | pointer | a buffer |
| On entry | R2 (X2) | size | its size |
| On entry | R3 (X3) | pointer | the template |
| On entry | R4 (X4) | size | its length |
| On exit | R2 (X2) | size | the bytes written, the arguments' terminator among them |

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/substargs.

### OS_PrettyPrint (SWI &44)

*Writes text laid out, breaking lines between words.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the text |
| On entry | R1 (X1) | pointer | the dictionary, or 0 for the kernel's own |
| On entry | R2 (X2) | string | what ESC 0 stands for |

TAB moves to the next multiple of 8 columns, or starts a line if what follows would not fit after it; character 31 is a space that does not break a word; CR ends the line; ESC followed by a number puts in that string of the dictionary, and ESC 0 the caller's own, which may itself hold tokens; any other control character ends the text.  A dictionary entry is a length byte counting itself, the string and its terminator, then the string and a zero, and a zero byte ends the dictionary; entries are numbered from 1.  The width is 80 until there is a VDU driver to say what the text window is.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/prettyprint.

### OS_Plot (SWI &45)

*Draws: points, lines, triangles, rectangles, circles, arcs, sectors, segments and fills, by plot code.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the plot code |
| On entry | R1 (X1) | int32 | x, in OS units |
| On entry | R2 (X2) | int32 | y, in OS units |

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_WriteN (SWI &46)

*Writes a number of bytes.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | the bytes |
| On entry | R1 (X1) | size | how many |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/output.

### OS_AddToVector (SWI &47)

*Adds a claimant to the front of a vector's chain, as OS_Claim, keeping any it has.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the vector |
| On entry | R1 (X1) | code | the claimant |
| On entry | R2 (X2) | address | its R12 |

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1A0 | BadClaimNum | EINVAL | Bad vector number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vectors.

### OS_WriteEnv (SWI &48)

*Sets the program's command line and the time it started.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the command line, or 0 to leave it |
| On entry | R1 (X1) | pointer | the 5-byte start time, or 0 to leave it |

The opposite of OS_GetEnv, and meant for a debugger that is setting a program up to run (s.MoreSWIs, WriteEnv_SWICode, whose comment is "for debugger use").

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_ReadArgs (SWI &49)

*Takes a command line apart against a description of its arguments.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the description |
| On entry | R1 (X1) | string | the command line |
| On entry | R2 (X2) | pointer | the block the answer goes in, on an 8-byte boundary |
| On entry | R3 (X3) | size | its size |
| On exit | R3 (X3) | size | how much of it is still free |

The description names the arguments, separated by commas, each with any of /A (it must be given), /K (only by name), /S (a switch, with no value), /E (its value is evaluated) and /G (its value is GSTransed); "=" between two names gives one argument both.  On the command line an argument is given by position, or as -name value, or as -n for a switch, and single-letter switches run together (-abc); a value in quotes may hold spaces, and "" in it is one quote. The answer is one word for each argument, in the description's order: 0 if it was not given, &7FFFFFFF for a switch that was, and otherwise a pointer to its value.  A /G value is a two-byte length and then the bytes; a /E value is a type byte, 0 for a number followed by four bytes, or 1 for a string followed by a two-byte length and the string. A word of the answer is 64 bits here, not 32, because it holds a pointer: an argument costs eight bytes of the block.  &7FFFFFFF still means a switch is present.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |
| &1EA | BadParameters | EINVAL | Bad parameters |
| &1EB | ArgRepeated | EINVAL | Argument repeated |
| &FD | BadString | EINVAL | String not recognised |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/readargs.

### OS_ClaimDeviceVector (SWI &4B)

*Claims a device's interrupt for a legacy handler.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | bits32 | the device number; bit 31 set if the device is shared |
| On entry | R1 (X1) | code | the handler |
| On entry | R2 (X2) | uint64 | the value it gets in R12 |

The handler runs in the legacy interrupt thread of the CPU the device interrupted, holding the RISC OS lock, with interrupts off (Doc.Interface.ABI, "Device interrupt").  The driver enables the device itself (HAL_IRQEnable, through OS_Hardware).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1A2 | NaffDevNo | EINVAL | Bad device number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/devices.

### OS_ReleaseDeviceVector (SWI &4C)

*Releases a device's interrupt.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | bits32 | the device number, as claimed |
| On entry | R1 (X1) | code | the handler |
| On entry | R2 (X2) | uint64 | its R12 value |

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1A2 | NaffDevNo | EINVAL | Bad device number |
| &1A3 | BadDevVecRel | EINVAL | Bad device release |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/devices.

### OS_DelinkApplication (SWI &4D)

*Takes a program's claims off every vector, and lists them.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | a buffer for the list |
| On entry | R1 (X1) | size | its length, in bytes |
| On exit | R1 (X1) | size | how much of it is left |

Every claimant whose code is in the calling task's own memory is taken off the vector it claimed and written to the buffer as three words, the vector number, the address and the workspace; the list ends with a vector number of -1 (s.ArthurSWIs, Application_Delink).  OS_RelinkApplication puts them back. What counts as the program's memory is its address space, which is what "application space" means here (Doc.Interface.Programs).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1BC | BadDelink | EINVAL | Buffer too small to delink application |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vectors.

### OS_RelinkApplication (SWI &4E)

*Puts back what OS_DelinkApplication took off.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | the list OS_DelinkApplication wrote |

Walks the list until a vector number of -1 and claims each one again (s.ArthurSWIs, Application_Relink).

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vectors.

### OS_HeapSort (SWI &4F)

*Sorts an array: the same call as OS_HeapSort32.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | how many elements |
| On entry | R1 (X1) | pointer | the array |
| On entry | R2 (X2) | any | as OS_HeapSort32 takes it, and R3 to R7 |

The 32-bit kernel's older form of OS_HeapSort32, which keeps two of the flags in bits 29 and 30 of the array's address.  A 64-bit address has no bit to spare: the kernel's own have bits 61 and 62 set, so there is nowhere to put them and no way to tell a flag from an address.  This is therefore the same call as OS_HeapSort32, with the flags in R7.  A caller that passed none is unaffected; one that passed them moves them to R7 and gains bit 31, which the old form set for itself whenever bit 30 was set.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1EA | BadParameters | EINVAL | Bad parameters |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/heapsort.

### OS_ExitAndDie (SWI &50)

*Ends the program and kills a module as it goes.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | error | an error block, or 0 |
| On entry | R1 (X1) | uint32 | "ABEX" (&58454241) if R2 holds a return code |
| On entry | R2 (X2) | int32 | the return code |
| On entry | R3 (X3) | string | the module to kill |

OS_Module 4 on the module named, then OS_Exit; the current active object is cleared first, so that killing the module the program came from works (s.MoreSWIs, TerminateAndSodOff).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E2 | RCExc | ERANGE | Return code limit exceeded (or Negative return code) |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_ReadMemMapInfo (SWI &51)

*The page size and how many pages of RAM there are.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On exit | R0 (X0) | size | the page size in bytes |
| On exit | R1 (X1) | int32 | the number of pages of RAM |

RISC OS 5's (Kernel s.ChangeDyn, ReadMemMapInfo_Code: Page_Size and RAMLIMIT), back by Andy's ruling of 03 Nov 2026 for every caller: the same two numbers as OS_Memory 8 gives for DRAM.  The other memory map SWIs, &52, &53 and &60, stay withdrawn.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/memory.

### OS_AddCallBack (SWI &54)

*Asks for a routine to be called as soon as it is safe to call it.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | code | the routine |
| On entry | R1 (X1) | address | its R12 |

A transient callback: a device handler that must not do its work in an interrupt adds one and returns, and the kernel calls it once, with interrupts on and its R12 in R12.  The 32-bit kernel calls them as it returns to the application; this calls them when the last hold on the RISC OS lock is let go, which is the same moment in a kernel with threads (Doc.Kernel.Architecture, "The compatibility domain").  It is off the list before it is called.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &101 | MHNoRoom | ENOMEM | The area of memory reserved for relocatable modules is full |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/callback.

### OS_ReadDefaultHandler (SWI &55)

*Reads a handler's default, to install it again.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the handler |
| On exit | R1 (X1) | address | the default: an address in the kernel, or 0 |
| On exit | R2 (X2) | uint64 | 0 |
| On exit | R3 (X3) | pointer | 0 |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_SetECFOrigin (SWI &56)

*Where the extended colour fill patterns start from.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_SerialOp (SWI &57)

*The serial port: passed to SerialV for a driver to answer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.

No registers are read or written; all are preserved.

The kernel does none of this itself: it puts R0 to R9 along SerialV (&24) and gives back what a claimant leaves, with C as the claimant left it (s.Middle, SerialOp, which is "MOV r10,#SerialV; BL CallVector").  Without a claimant the error above. The kernel's own serial port, the one the boot log goes down, is not this one and is not reachable from here (h.log).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4DB | NoSerialVector | EIO | %0 is not available: no serial driver has claimed its vector |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_ReadSysInfo (SWI &58)

*What machine this is.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.
Each reason has its own level, given in its heading.

The 32-bit kernel answers sixteen reasons, and eleven of them describe an Acorn machine of the 1990s: the screen size in CMOS, the IOC, IOMD and VIDC chips, the Super I/O controller, the Ethernet address in the ROM, the kernel's own workspace, the last abort, the extended machine ID, key handlers, the IIC buses and the extended ROM footer.  None of them describes this machine, so none is answered: they give "Unknown OS_ReadSysInfo call", as an unknown reason does.  Reason 1 is answered, because ScreenModes and the mode selection read the monitor type through it.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1EC | BadReadSysInfo | EINVAL | Unknown OS_ReadSysInfo call |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &1 | Configured | SAFE | caller | The configured mode, the current monitor type and the configured sync. |
| &8 | Platform | SAFE | caller | What sort of machine this is, and what it can do. |
| &9 | ROMString | SAFE | caller | A string the ROM carries. |
| &B | Debug | SAFE | caller | The debug port, to write to directly. |
| &40 | MemoryTotals | SAFE | caller | The machine's memory, in bytes: what /proc/meminfo shows. |
| &56 | InCommand | SAFE | caller | Whether the calling thread is inside a module's * command or keyword. |
| &57 | ModuleLog | SAFE | caller | A module's log line: to the kernel's log, or back to the caller. |
| &58 | Random | SAFE | caller | Random bytes from the kernel's generator, from any thread. |

#### OS_ReadSysInfo &1: Configured

*The configured mode, the current monitor type and the configured sync.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1 |
| On exit | R0 (X0) | int32 | the configured mode (*Configure Mode) |
| On exit | R1 (X1) | int32 | the current monitor type (OS_ScreenMode 3) |
| On exit | R2 (X2) | int32 | the configured sync (*Configure Sync) |

None of them is Auto: an Auto value, and a monitor type of EDID, is worked out by Service_MonitorLeadTranslation, which ScreenModes answers with a monitor's preferred mode, or from the kernel's own table for a VGA lead (s.PMF.osinit, TranslateMonitorLeadType).

#### OS_ReadSysInfo &8: Platform

*What sort of machine this is, and what it can do.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &8 |
| On exit | R0 (X0) | uint32 | the platform class: 5, a machine with a HAL |
| On exit | R1 (X1) | bits32 | bit 0 expansion cards, 1 PCI, 2 more than one processor, 3 software power off, 4 the OS runs from RAM, 5 rotated loads, 6 unaligned loads and stores |
| On exit | R2 (X2) | bits32 | which of those flags this kernel defines: bits 0 to 6 |

#### OS_ReadSysInfo &9: ROMString

*A string the ROM carries.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &9 |
| On entry | R1 (X1) | uint32 | which: 0 and 6 the OS's name, 2 its build date, 7 the board |
| On exit | R0 (X0) | pointer | the string, or 0 if the ROM does not carry that one |

The board's name comes from the HAL (HAL_PlatformName); a HAL that does not name its board gives 0.

#### OS_ReadSysInfo &B: Debug

*The debug port, to write to directly.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &B |
| On exit | R0 (X0) | code | a function that writes the character in X0 |
| On exit | R1 (X1) | code | a function that reads a character, or -1 if none is waiting |

Both are ordinary AArch64 functions, not the 32-bit kernel's ARM routines: they follow the procedure call standard.

#### OS_ReadSysInfo &40: MemoryTotals

*The machine's memory, in bytes: what /proc/meminfo shows.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &40 |
| On entry | R1 (X1) | pointer | a block to fill |
| On entry | R2 (X2) | uint64 | its size |
| On exit | R0 (X0) | uint64 | the size of the whole block, 96 bytes |

RiscOS-64's own.  +0 RAM, +8 free, +16 the page cache, +24 kept program images (within the page cache), +32 the block cache, +40 the RMA mapped, +48 the system heap mapped, +56 every task's application space paged in, +64 every task's private range given memory; from 04/12/2026 +72 the most compressed memory may hold (0 if it is off), +80 what it holds, both before compression, +88 the memory that takes (OS_Memory &42).

#### OS_ReadSysInfo &56: InCommand

*Whether the calling thread is inside a module's * command or keyword.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &56 |
| On exit | R0 (X0) | uint32 | 1 if it is, else 0 |

RiscOS-64's own (04/12/2026).  What a module says inside one is the answer to the person who typed it, and goes on the VDU; what it says anywhere else is a log line (reason &57).

#### OS_ReadSysInfo &57: ModuleLog

*A module's log line: to the kernel's log, or back to the caller.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &57 |
| On entry | R1 (X1) | pointer | the line, ended by a zero or any control character |
| On exit | R0 (X0) | uint32 | 1 if the caller is inside a * command or keyword (reason &56) and should write the line on the VDU itself; 0 if it was taken |

RiscOS-64's own (05/12/2026; KernelLib h.modlog).  A line taken is copied into a ring and said in the kernel's log, stamped as its own lines are, by the "module log" thread, so the call never waits for the serial port (Kernel h.modulelog).  A full ring loses the line, and the next one said says how many were lost.

#### OS_ReadSysInfo &58: Random

*Random bytes from the kernel's generator, from any thread.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &58 |
| On entry | R1 (X1) | pointer | where to put them |
| On entry | R2 (X2) | uint32 | how many, at most 65536 |
| On exit | R0 (X0) | uint32 | how many were put there (R2) |

RiscOS-64's own (15/12/2026).  The same bytes as /dev/urandom (Kernel c.random: ChaCha20 keyed from HAL_Random, or timing jitter where the HAL has none), for a module on a thread with no task, which has no descriptors to open /dev/urandom with: a format driver making an encrypted directory's nonce, the Users module wrapping a home's key.

| Error | Name | errno | Message |
|---|---|---|---|
| &4BE | NoRandom | EIO | This machine has no source of random numbers |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/sysinfo.

### OS_Confirm (SWI &59)

*Waits for a yes or a no.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On exit | R0 (X0) | char | the key pressed, in lower case, or 27 on an escape |

Z is set if that was yes, and C if there was an escape condition. The two characters come from the message token YesNo, "yn" in English, so that *Delete and the rest ask the same way everywhere. The 32-bit version also watches the mouse and puts up the Wimp's confirm pointer (Kernel s.MoreSWIs:986-1101); with no mouse and no Wimp this waits on the keyboard alone.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/confirm.

### OS_ChangedBox (SWI &5A)

*Which part of the screen has been drawn on since it was last asked.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_CRC (SWI &5B)

*The CRC of a run of memory.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the CRC so far, or 0 to start |
| On entry | R1 (X1) | pointer | the first byte |
| On entry | R2 (X2) | pointer | one past the last |
| On entry | R3 (X3) | int32 | the step from one byte to the next |
| On exit | R0 (X0) | uint32 | the CRC |

RISC OS's CRC-16, with the pattern &A001, least significant bit first, two bytes at a time (Kernel s.MoreSWIs).  R0 carries it on from a previous run, so a long one may be done in pieces. The step may be any stride and may be negative; the end must be reached exactly, which is what lets a negative one work.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1B0 | BadParameters | EINVAL | Bad parameters |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert.

### OS_ReadDynamicArea (SWI &5C)

*Where a dynamic area is and how big it is.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | int32 | the area; bit 7 set, for areas below &80, asks for the maximum too |
| On exit | R0 (X0) | address | its base |
| On exit | R1 (X1) | size | its size |
| On exit | R2 (X2) | size | its maximum, if it was asked for |

The kernel's own areas answer here as well: -1 is the calling task's application space, 0 the system heap, 1 the RMA, and 6 the free pool, which as on RISC OS 5 is the RAM nobody has (every free page here; base 0).  An area of &100 or more always gives its maximum.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &105 | BadDynamicArea | EINVAL | Unknown dynamic area |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/dynamicarea.

### OS_PrintChar (SWI &5D)

*Sends a character to the printer stream.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | char | the character |

The stream is OS_Byte 5, which is OS_Byte variable &F5: 0, the printer sink, throws the character away, and is what the machine boots with.  There is no printer driver and no buffer manager yet, so 1 to 3 throw it away too and say so once in the log, rather than waiting for room in the printer buffer for ever, which is what the 32-bit kernel does (Kernel s.PMF.oseven:23-56).

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/printer.

### OS_ChangeRedirection (SWI &5E)

*Reads or sets the files that OS_WriteC and OS_ReadC go to and come from.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the file to read from, 0 for the keyboard, or &100 and up to leave it |
| On entry | R1 (X1) | uint32 | the file to write to, 0 for the screen, or &100 and up to leave it |
| On exit | R0 (X0) | uint32 | the file it was reading from |
| On exit | R1 (X1) | uint32 | the file it was writing to |

A handle of &100 or more is out of range and reads without setting, which is how the 32-bit kernel lets a caller ask without changing anything (s.Oscli, ChangeRedirection: "if out of range then just read"). While output is redirected, OS_WriteC, OS_WriteS, OS_Write0, OS_WriteN, OS_WriteI and OS_NewLine put their bytes in the file with OS_BPut; while input is redirected, OS_ReadC takes them from the file with OS_BGet and gives an escape at its end. The kernel's own log is not redirected: it is the record of the boot and it stays on the console (h.log).

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/output.

### OS_RemoveCallBack (SWI &5F)

*Takes a callback off before it has been called.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | code | the routine |
| On entry | R1 (X1) | address | its R12 |

Every one added with these two goes.  One that is not there is not an error.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/callback.

### OS_SetColour (SWI &61)

*Sets a colour and a GCOL action for what is drawn next.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | flags: bit 4 background, bit 7 the text colour |
| On entry | R1 (X1) | uint32 | the colour |

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_Pointer (SWI &64)

*The mouse pointer: its shape, whether it is shown, and what it follows.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Reasons 0 and 1 (the mouse type) are passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".  Reason 2 is the kernel's (c.mousebuf). Reason 2, ReadAltPosition, gives the scroll wheels' totals in R0 (x, positive right) and R1 (y, positive up, away from the user). PointerV WheelChange moves them on unless a claimant of Event_Expansion PointerScroll claims it; a total passes through zero when it overflows, as 5.30's does (s.PMF.mouse).

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_ScreenMode (SWI &65)

*Modes, screen banks, and the registration of display drivers.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Passed to VduV (&2E), with the SWI number in R9: this kernel has no graphics in it, and a VDU driver module claims the vector and does the work (Doc.Interface.Graphics).  Without a claimant: "no VDU driver has claimed its vector".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/vdu.

### OS_DynamicArea (SWI &66)

*Makes, removes and describes dynamic areas.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

A dynamic area is a run of the shared space (&B000_0000 to &FFFF_FFFF) that a module asks for by name and grows as it needs to; every task sees it at the same address.  One asked for with flag bit 32 (RiscOS-64's own) is put in the second shared window instead, &7F00_0000_0000 to &7F80_0000_0000, which only native 64-bit code can reach (h.memmap).  It reserves address space up to its maximum when it is made, so growing never moves it. The reasons for physical memory pools (21 to 25), sparse areas (9 and 10) and renumbering (4) are not answered: each needs machinery this kernel does not have, and answering as though it did would be worse than saying so.  The size clamps (8) are answered as RISC OS 5 answers them (s.ChangeDyn, DynArea_SetClamps: R1 the limit on the maximum of areas made with R5 = -1, R2 on those with a size, R3 on sparse ones, each kept if at least 1 MB, the previous ones given back, -1 or more than the RAM meaning none); the sparse clamp limits nothing here.  RISC OS 5.30's !Boot sets them (PreDesk. DALimit).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &180 | HeapBadReason | EINVAL | Bad reason code |
| &105 | BadDynamicArea | EINVAL | Unknown dynamic area |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &0 | Create | UNSAFE | on | Makes one. |
| &1 | Remove | UNSAFE | on | Takes one away, with everything in it. |
| &2 | GetInfo | UNSAFE | on | What an area is. |
| &3 | Enumerate | UNSAFE | on | The next area, by number. |
| &5 | ReturnFree | UNSAFE | on | How much memory could be had. |
| &7 | EnumerateInfo | UNSAFE | on | The next area, with what it is. |
| &8 | SetClamps | UNSAFE | on | Limits on the maximum size of areas made later. |
| &14 | LocateAddress | UNSAFE | on | Which area an address is in. |

#### OS_DynamicArea &0: Create

*Makes one.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0 |
| On entry | R1 (X1) | int32 | its number, or -1 for the kernel to pick one |
| On entry | R2 (X2) | size | how big to make it now |
| On entry | R3 (X3) | address | where to put it, or -1 for the kernel to pick |
| On entry | R4 (X4) | bits64 | its flags |
| On entry | R5 (X5) | size | the most it may grow to, or -1 for all the free memory |
| On entry | R6 (X6) | code | its handler, or 0 for none |
| On entry | R7 (X7) | address | the handler's R12, or -1 for the area's base |
| On entry | R8 (X8) | string | its name, which is copied |
| On exit | R1 (X1) | uint32 | its number |
| On exit | R3 (X3) | address | its base |
| On exit | R5 (X5) | size | its maximum |

The flags: bits 0 to 3 the access, 0 read-write and 1 or 3 read-only; bit 7 the task manager may not drag it; bit 9 it may be shrunk to make room.  An area is never both writable and executable, whatever the access says, because nothing here is (Doc.Interface.ABI, "Memory that holds code"): a module that makes code and runs it asks through OS_VM instead.  Access 2, "none at EL0", and the flags for memory that is not cacheable, doubly mapped, sparse, of particular physical pages, DMA capable, abortable or in a physical memory pool are refused. Bit 32, RiscOS-64's own (DA_HIGH): the area is used by native 64-bit code alone and goes above 4 GB, leaving the space below for 26- and 32-bit programs, which can reach nothing else. tmpfs, RAM discs and the Panfrost GPU pool ask for it.  It is a RiscOS-64 addition: RISC OS 5.30's R4 is a 32-bit word (hdr.OSMem, DynAreaFlags_*: bits 0 to 20, 17 to 19 kept for RISCOS Ltd), so bit 32 cannot be one of its flags, and no 26- or 32-bit caller can set it.  A base given in R3 may be in the second window only with this bit.

| Error | Name | errno | Message |
|---|---|---|---|
| &1C4 | AreaAlreadyExists | EEXIST | Dynamic area already exists |
| &1C5 | AreaNotOnPageBdy | EINVAL | Base address not on page boundary |
| &1C6 | OverlappingAreas | EINVAL | Overlapping areas |
| &1C7 | CantAllocateArea | ENOMEM | Unable to allocate logical address space |
| &1D0 | BadDynamicAreaOptions | EINVAL | Bad dynamic area options |

#### OS_DynamicArea &1: Remove

*Takes one away, with everything in it.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1 |
| On entry | R1 (X1) | uint32 | its number |

| Error | Name | errno | Message |
|---|---|---|---|
| &1C1 | ChDynamNotAllMoved | ENOMEM | Unable to move memory |

#### OS_DynamicArea &2: GetInfo

*What an area is.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2 |
| On entry | R1 (X1) | uint32 | its number |
| On exit | R2 (X2) | size | its size |
| On exit | R3 (X3) | address | its base |
| On exit | R4 (X4) | bits64 | its flags |
| On exit | R5 (X5) | size | its maximum |
| On exit | R6 (X6) | code | its handler |
| On exit | R7 (X7) | address | the handler's R12 |
| On exit | R8 (X8) | string | its name |

#### OS_DynamicArea &3: Enumerate

*The next area, by number.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3 |
| On entry | R1 (X1) | int32 | -1 to start, or the one to carry on from |
| On exit | R1 (X1) | int32 | the next, or -1 if there are no more |

#### OS_DynamicArea &5: ReturnFree

*How much memory could be had.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &5 |
| On entry | R1 (X1) | int32 | the area to leave out, or -1 |
| On exit | R2 (X2) | size | the free memory, in bytes |

#### OS_DynamicArea &7: EnumerateInfo

*The next area, with what it is.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &7 |
| On entry | R1 (X1) | int32 | -1 to start, or the one to carry on from |
| On exit | R1 (X1) | int32 | the next, or -1 if there are no more |
| On exit | R2 (X2) | size | its size |
| On exit | R3 (X3) | address | its base |
| On exit | R4 (X4) | bits64 | its flags |
| On exit | R5 (X5) | size | its maximum |
| On exit | R6 (X6) | string | its name |

#### OS_DynamicArea &8: SetClamps

*Limits on the maximum size of areas made later.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &8 |
| On entry | R1 (X1) | size | for areas made with R5 = -1, or 0 to read only |
| On entry | R2 (X2) | size | for areas made with a size in R5, or 0 to read only |
| On entry | R3 (X3) | size | for sparse areas, or 0 to read only |
| On exit | R1 (X1) | size | the previous first limit (-1: none) |
| On exit | R2 (X2) | size | the previous second |
| On exit | R3 (X3) | size | the previous third |

#### OS_DynamicArea &14: LocateAddress

*Which area an address is in.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &14 |
| On entry | R1 (X1) | address | the address |
| On exit | R0 (X0) | uint32 | 0 a dynamic area, 1 one of the kernel's own |
| On exit | R1 (X1) | uint32 | its number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/dynamicarea.

### OS_AbortTrap (SWI &67)

*Registers a routine to be asked about faults in a range of addresses, instead of the access failing.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotPrivileged (&4A0): "Only a module may trap aborts".

What an abortable dynamic area is built on, and what lets an emulator or a debugger put memory somewhere only it knows how to reach (Kernel aborttrap.c.atmem, aborttrap_swi). The routine is called with the reason and its flags in X0, a buffer in X1, the address in X2, the length in X3 and its workspace in X12; it returns an error in X0 with V set, or V clear for success.  Three reasons reach it: 0 store, 1 load and 2 "map this in with at least these permissions", with the permissions in bits 4 to 9 and bit 4 of a load or store saying the access was privileged (hdr.OSMem, AbortTrap_Reason_Store onwards). A fault at EL0 or EL1 that the kernel's own paging cannot satisfy is offered to whoever registered that range before the program is killed (c.exception, from_program).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1EA | BadParameters | EINVAL | Bad parameters |
| &4A0 | NotPrivileged | EPERM | Only a module may trap aborts |
| &1D3 | NoRoomForAbortTrap | ENOMEM | No room for another abort trap |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| 0 | Register | SAFE | off | Adds a routine for a range. |
| 1 | Deregister | SAFE | off | Takes one off again. |

#### OS_AbortTrap 0: Register

*Adds a routine for a range.* SAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 0 |
| On entry | R1 (X1) | address | the first address of the range |
| On entry | R2 (X2) | address | one past its last address |
| On entry | R3 (X3) | code | the routine |
| On entry | R4 (X4) | uint64 | its workspace, which it is called with in X12 |

#### OS_AbortTrap 1: Deregister

*Takes one off again.* SAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 1 |
| On entry | R1 (X1) | address | the first address of the range |
| On entry | R2 (X2) | address | one past its last address |
| On entry | R3 (X3) | code | the routine |
| On entry | R4 (X4) | uint64 | its workspace |

Every field has to match the registration.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/aborttrap.

### OS_Memory (SWI &68)

*What memory the machine has, and where it is.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotPrivileged (&4A0): "Only a module may do cache maintenance for DMA"; NotPrivileged (&4A0): "Only a module may map hardware".

A page number is the physical address divided by the page size, which is what it means on a kernel with page tables and no CAM map. Reasons 9, 12, 14, 15, 17 to 20 and 22 to 24 are not answered: 9 names Acorn's controllers of the 1980s, 12, 14, 15, 22 and 23 belong with the physical memory pools this kernel does not have, 17 and 18 decode the ARM's access bits, 19 (DMAPrep) wants a DMA manager to be built with, and 20 and 24 are compatibility settings and range checks.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &180 | HeapBadReason | EINVAL | Bad reason code |
| &1EA | BadParameters | EINVAL | Bad parameters |
| &4A0 | NotPrivileged | EPERM | Only a module may map hardware |
| &1D3 | NoRoomForIO | ENOMEM | No room for IO space |

**Reason codes** (in R0 mask &FF):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &C | RecommendPage | SAFE | on | Finds a physically contiguous run of RAM, for DMA. |
| &D | MapIO | SAFE | on | Maps a device's registers, and keeps them mapped. |
| &15 | MapIO64 | SAFE | on | The same, with the size in R3. |
| &17 | ReservePages | SAFE | on | Keeps pages of RAM from everything else, or lets them go. |
| &0 | Convert | SAFE | on | Between page numbers, logical and physical addresses. |
| &6 | PhysicalSize | SAFE | on | How big the memory arrangement table is. |
| &7 | ReadPhysical | SAFE | on | The memory arrangement table. |
| &8 | Amounts | SAFE | on | How much memory of a kind there is. |
| &10 | AreaInfo | SAFE | on | Where one of the kernel's low-level areas is. |
| &40 | Convert64 | SAFE | on | As Convert, with 64-bit entries. |
| &41 | LogicalToPhysical | SAFE | on | One logical address, whatever maps it. |
| &43 | DMACache | SAFE | on | Cache maintenance for DMA to and from cacheable memory (Doc.Interface.DMA). |
| &42 | Swap | SAFE | on | Reads or sets compressed memory (Doc.Plans.Swap). |

#### OS_Memory &C: RecommendPage

*Finds a physically contiguous run of RAM, for DMA.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &C |
| On entry | R0 (X0) | bits32 | bit 8: must be DMA-able; bit 9: R4 to R7 give the acceptable range |
| On entry | R1 (X1) | size | how many bytes |
| On entry | R2 (X2) | uint32 | the log2 of its alignment, at most 30 |
| On entry | R4 (X4) | uint32 | with bit 9: the lowest acceptable physical address, low word |
| On entry | R5 (X5) | uint32 | its high word |
| On entry | R6 (X6) | uint32 | with bit 9: the highest acceptable physical address (for the run's end), low word |
| On entry | R7 (X7) | uint32 | its high word |
| On exit | R3 (X3) | uint32 | the first page's number |

As 5.30's (s.MemInfo:881-895).  Without bit 9 the run is in the low 4 GB, as 5.30's default.  "No chunk available" if there is none.

#### OS_Memory &D: MapIO

*Maps a device's registers, and keeps them mapped.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &D |
| On entry | R0 (X0) | bits32 | bit 8: its writes may be posted |
| On entry | R1 (X1) | address | the registers, as a physical address |
| On entry | R2 (X2) | size | how many bytes of them |
| On exit | R3 (X3) | address | where they are now |

How a driver reaches its hardware.  Only a module may: a program that could map any physical address would undo every address space in the machine.  Asking for it cacheable (bit 9) or mapped twice (bit 16) is refused.

#### OS_Memory &15: MapIO64

*The same, with the size in R3.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &15 |
| On entry | R1 (X1) | address | the registers, as a physical address |
| On entry | R3 (X3) | size | how many bytes of them |
| On exit | R3 (X3) | address | where they are now |

The 32-bit kernel has this because its reason 13 takes a 32-bit physical address and this one takes 64 bits in a pair of registers.  An address is 64 bits here, so the two are the same call but for where the size is.

#### OS_Memory &17: ReservePages

*Keeps pages of RAM from everything else, or lets them go.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &17 |
| On entry | R0 (X0) | bits32 | bit 8 clear to reserve, set to let the reservation go |
| On entry | R1 (X1) | uint32 | the first page's number |
| On entry | R2 (X2) | uint32 | how many |

As 5.30's (s.MemInfo:2115-2154).  Only a module may.

#### OS_Memory &0: Convert

*Between page numbers, logical and physical addresses.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0 |
| On entry | R0 (X0) | bits32 | bit 8 the page number is given, 9 the logical address, 10 the physical; 11 fill in the page number, 12 the logical address, 13 the physical |
| On entry | R1 (X1) | pointer | the entries: a page number, a logical address and a physical address, 32 bits each |
| On entry | R2 (X2) | uint64 | how many |

Bits 14 and 15, which make pages cacheable or not, are refused: this kernel has not the machinery, and saying yes without it would leave a driver believing its buffer was uncached when it was not.  An entry whose page this machine does not have is left as the caller set it. Going from a physical page to a logical address has one answer in the 32-bit kernel; here a page may be mapped in the linear map, in a dynamic area and in any number of tasks at once.  The answer given is the linear map, where a module can always reach it, not the address a task sees it at.

#### OS_Memory &6: PhysicalSize

*How big the memory arrangement table is.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &6 |
| On exit | R1 (X1) | size | the table, in bytes |
| On exit | R2 (X2) | size | the page size |

#### OS_Memory &7: ReadPhysical

*The memory arrangement table.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &7 |
| On entry | R1 (X1) | pointer | the table to fill in |

A nibble for each page, lowest first: 0 not there, 1 DRAM.

#### OS_Memory &8: Amounts

*How much memory of a kind there is.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &8 |
| On entry | R0 (X0) | bits32 | bits 8 to 11: 1 DRAM, 2 VRAM, 3 ROM, 4 I/O space, 5 soft ROM |
| On exit | R1 (X1) | uint64 | how many pages of it |
| On exit | R2 (X2) | size | the page size |

This machine has only DRAM; none is the true answer for the rest.

#### OS_Memory &10: AreaInfo

*Where one of the kernel's low-level areas is.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On exit | R1 (X1) | address | 0 |
| On exit | R2 (X2) | size | 0 |
| On exit | R3 (X3) | size | 0 |

Every area it can name is a 32-bit kernel's own: the IRQ, abort and undefined stacks, the soft CAM, the level 1 and 2 page tables, ZeroPage, the processor vectors, DebuggerSpace and the compatibility page.  This kernel has none of them, and all values 0 is what the call says to answer for one that is not there.

#### OS_Memory &40: Convert64

*As Convert, with 64-bit entries.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &40 |
| On entry | R1 (X1) | pointer | the entries: a page number, a logical address and a physical address, 64 bits each |
| On entry | R2 (X2) | uint64 | how many |

The 32-bit kernel's reason 64 keeps the page number in one word and each address in two; here all three are 64 bits, which is what an address is.

#### OS_Memory &41: LogicalToPhysical

*One logical address, whatever maps it.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &41 |
| On entry | R1 (X1) | address | the logical address |
| On exit | R0 (X0) | address | the physical address |
| On exit | R1 (X1) | uint64 | 0 |
| On exit | R2 (X2) | size | the size of the mapping it is in |

| Error | Name | errno | Message |
|---|---|---|---|
| &FC | BadAddress | EFAULT | Address not recognised |

#### OS_Memory &43: DMACache

*Cache maintenance for DMA to and from cacheable memory (Doc.Interface.DMA).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &43 |
| On entry | R1 (X1) | uint32 | bits 0-7: 0 the device will read it (clean), 1 the device will write it (clean and invalidate), 2 the device has written it (invalidate); bit 8: R2 is a list |
| On entry | R2 (X2) | address | the start, or the list: R3 pairs of 64-bit words (address, length) |
| On entry | R3 (X3) | uint64 | the length in bytes, or how many pairs |

RiscOS-64's own.  By virtual address to the point of coherency, which reaches every CPU's caches; a line only partly in a range is cleaned as well as invalidated, so nothing beside it is lost. 5.30's reason 19 (DMAPrep) walks a scatter list through the caller's routines; this is the cache half of it, by range.

| Error | Name | errno | Message |
|---|---|---|---|
| &4A0 | NotPrivileged | EPERM | Only a module may do cache maintenance for DMA |

#### OS_Memory &42: Swap

*Reads or sets compressed memory (Doc.Plans.Swap).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &42 |
| On entry | R1 (X1) | uint32 | 0 read, 1 set |
| On entry | R2 (X2) | pointer | read: a block to fill; set: bit 0 on |
| On entry | R3 (X3) | uint64 | read: its size; set: the most to hold, in bytes before compression (0 keeps it) |
| On exit | R0 (X0) | uint64 | read: the size of the whole block, 72 bytes |

RiscOS-64's own.  The block: +0 flags (bit 0 on, bit 1 a swap file), +8 the most it may hold and +16 what it holds, both before compression, +24 the memory that takes, +32 pages compressed since the start, +40 pages put back, +48 pages kept because they did not compress, +56 and +64 the swap file's size and use (0: stage 2).  Setting is an administrator's (root or wheel); turning it off puts every page back first, as far as memory allows.  Reasons 0, 64 and 65 on an address in a task's own space keep that task's pages where they are for the rest of its life, since a driver may give the page to hardware.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/memory.

### OS_Reset (SWI &6A)

*Restarts the machine.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &46464F26 to ask for the power to go off instead |

Service_PreReset (&45) is issued first, so that anything holding hardware can put it down, and then the machine is restarted through the HAL (s.PMF.key, PerformReset).  It does not return. A Pi cannot switch its own power off: there is no soft power control on the board, which is why RISC OS's own Pi HAL does a full reset for both (HAL_BCM2835 s.Top, HAL_Reset, which sets the power manager's watchdog).  So the request in R0 is taken and acted on as a reset. Any caller may, as on RISC OS: the task manager, a program, restarts the machine with it from its shutdown window (Desktop.Switcher s.Switcher, restart).

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/hal.

### OS_MMUControl (SWI &6B)

*Cache and TLB maintenance.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts off on the calling CPU while it runs.
Each reason has its own level, given in its heading.

Reason 0 (ModifyControl) and reason 2 (GetARMop) are not here: the first writes the ARM control register, whose bits are not AArch64's, and the second hands back a pointer to one of the 32-bit kernel's cache routines, which this kernel does not keep in that shape (h.mmu).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &180 | HeapBadReason | EINVAL | Bad reason code |

**Reason codes** (in R0 mask &FF):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| 1 | Flush | UNSAFE | off | Cleans and invalidates the caches, and the TLBs if asked. |

#### OS_MMUControl 1: Flush

*Cleans and invalidates the caches, and the TLBs if asked.* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 1 |
| On entry | R0 (X0) | bits32 | bit 31 clear to clean and invalidate the data caches; bit 30 set to invalidate the TLBs as well |

s.ExtraSWIs, MMUControl_Flush, whose flags these are.  The data caches are cleaned by set and way, which reaches lines whose address the caller does not know; set/way operations are not broadcast, so this cleans the caches of the CPU it runs on.  The TLB invalidation is broadcast.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/mmu.

### OS_ResyncTime (SWI &6C)

*Reads the real-time clock again and sets the software clock from it.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

No registers are read or written; all are preserved.

Then Service_RTCSynchronised (&CF) is issued, as the 32-bit kernel does (s.PMF.realtime, ResyncTimeSWI).  A machine whose clock cannot be read keeps the time it has; a Pi has no battery-backed clock, so this is only worth anything once something else has set the time.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/clock.

### OS_PlatformFeatures (SWI &6D)

*What this processor and this kernel can do.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.
Each reason has its own level, given in its heading.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1F0 | BadPlatReas | EINVAL | Unknown OS_PlatformFeatures reason code |

**Reason codes** (in R0 mask &FFFF):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &0 | CodeFeatures | SAFE | caller | What code running here must take account of. |
| &20 | ProcessorVectors | SAFE | caller | Where the processor vectors are. |
| &21 | CacheInfo | SAFE | off | One level of the cache hierarchy. |
| &23 | ClearExclusive | SAFE | caller | A routine that clears the exclusive monitor. |

#### OS_PlatformFeatures &0: CodeFeatures

*What code running here must take account of.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0 |
| On exit | R0 (X0) | bits32 | bit 0 code written as data needs OS_SynchroniseCodeAreas, 4 the base register survives an abort, 5 the caches are split, 7 no 26-bit mode, 8 long multiply, 9 Thumb, 10 the DSP instructions, 11 no SWP, 12 load and store exclusive, 13 CLREX and the sized exclusives, 16 no drain-write-buffer instruction, 21 some RAM is above 4 GB, 31 an unknown reason gives an error |
| On exit | R1 (X1) | code | 0: bit 1 is clear, so there is no routine to call |

The flags describing instructions are answered for the AArch32 state this CPU offers, which is what a translated 26 or 32-bit program runs as; the rest describe this kernel and this machine.  Bit 6, "the OS is 32-bit", is clear.

#### OS_PlatformFeatures &20: ProcessorVectors

*Where the processor vectors are.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &20 |
| On exit | R0 (X0) | address | 0 |
| On exit | R1 (X1) | size | 0: there are none |

The 32-bit kernel hands out the page holding the processor vectors, for a FIQ handler to be written into.  AArch64 takes exceptions through VBAR_EL1 into the kernel's own table, so there is no such page and the size is 0.

#### OS_PlatformFeatures &21: CacheInfo

*One level of the cache hierarchy.* SAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &21 |
| On entry | R1 (X1) | uint32 | the level, counting from 0 |
| On exit | R0 (X0) | bits32 | bits 0 to 2: 0 none, 1 instruction, 2 data, 3 both, 4 unified |
| On exit | R1 (X1) | size | the data cache's line length, in bytes |
| On exit | R2 (X2) | size | its size |
| On exit | R3 (X3) | size | the instruction cache's line length |
| On exit | R4 (X4) | size | its size |

All five come back 0 for a level this CPU does not have, which is how a caller finds where the hierarchy stops.  Read from CLIDR_EL1 and CCSIDR_EL1; selecting a cache is two writes, so this runs with interrupts off.

#### OS_PlatformFeatures &23: ClearExclusive

*A routine that clears the exclusive monitor.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &23 |
| On exit | R1 (X1) | code | an ordinary AArch64 function that does CLREX |

Reason 34, read CPU features, is not answered: its table is one byte for each of a hundred ARM instruction encodings, and none of them says anything about an AArch64 CPU.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/sysinfo.

### OS_SynchroniseCodeAreas (SWI &6E)

*Makes the instruction caches agree with memory written as data.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | bits32 | bit 0: R1 and R2 give a range |
| On entry | R1 (X1) | pointer | the first word, for bit 0 |
| On entry | R2 (X2) | pointer | the last word, counted in, for bit 0 |

What a program that makes code calls before running it.  With bit 0 of R0 set it is the range R1 to R2, both word-aligned and the end counted in; clear, it is everything. Memory given to a program by OS_VM and then protected executable has this done for it already, so a program using that need not call it.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/swiname.

### OS_CallASWIR12 (SWI &71)

*Calls the SWI whose number is in R12.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** ; .

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R12 (X12) | uint32 | the SWI to call, with its own X bit |

Every other register is the called SWI's.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/swi (the dispatcher's own).

### OS_NVMemory (SWI &76)

*The machine's non-volatile memory: its size, and reading and writing it.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

The same store OS_Byte &A1 and &A2 reach a byte of, reached here in blocks and without their offset of &40 (s.PMF.i2cutils, NVMemorySub).  A Pi has no battery-backed memory, so the HAL keeps the bytes and writes them to a file (h.cmos).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &180 | HeapBadReason | EINVAL | Bad reason code |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| 0 | Size | SAFE | on | How many bytes there are. |
| 1 | Read | SAFE | on | One byte. |
| 2 | Write | SAFE | on | One byte. |
| 3 | ReadBlock | SAFE | on | A run of bytes. |
| 4 | WriteBlock | SAFE | on | A run of bytes. |
| 6 | ResetValue | SAFE | on | What a Delete-Power-On reset would put in a location. |
| 7 | SetStation | SAFE | on | Sets the Econet station number. |

#### OS_NVMemory 0: Size

*How many bytes there are.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 0 |
| On exit | R1 (X1) | size | the size, in bytes |

#### OS_NVMemory 1: Read

*One byte.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 1 |
| On entry | R1 (X1) | uint32 | where |
| On exit | R2 (X2) | uint32 | its value |

#### OS_NVMemory 2: Write

*One byte.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 2 |
| On entry | R1 (X1) | uint32 | where |
| On entry | R2 (X2) | uint32 | the value |

#### OS_NVMemory 3: ReadBlock

*A run of bytes.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 3 |
| On entry | R1 (X1) | uint32 | where |
| On entry | R2 (X2) | pointer | the buffer |
| On entry | R3 (X3) | size | how many |

#### OS_NVMemory 4: WriteBlock

*A run of bytes.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 4 |
| On entry | R1 (X1) | uint32 | where |
| On entry | R2 (X2) | pointer | the buffer |
| On entry | R3 (X3) | size | how many |

#### OS_NVMemory 6: ResetValue

*What a Delete-Power-On reset would put in a location.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 6 |
| On entry | R1 (X1) | uint32 | where |
| On exit | R2 (X2) | int32 | the value, or -1 if this kernel would not touch it |

This kernel clears the store on a Delete-Power-On reset and lets *Configure fill it again, so a location inside the store answers 0 and one past its end answers -1.

#### OS_NVMemory 7: SetStation

*Sets the Econet station number.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | 7 |
| On entry | R1 (X1) | uint32 | the station number |

There is no Econet here, so this does nothing rather than failing: setting a station number on a machine with no network should not be an error.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/cmos.

### OS_Hardware (SWI &7A)

*Calls the HAL, or finds one of its entries.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts off on the calling CPU while it runs.
Each reason has its own level, given in its heading.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &C60 | HardwareBadReason | EINVAL | Bad OS_Hardware reason code |
| &C61 | HardwareBadEntry | ENOSYS | Hardware call not available |

**Reason codes** (in R8 mask &FF):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &0 | CallHAL | UNSAFE | off | Calls a HAL entry (Sources.Kernel h.halapi). |
| &1 | LookupRoutine | UNSAFE | off | Finds a HAL entry. |
| &2 | DeviceAdd | UNSAFE | off | Adds a device to the kernel's device list, telling everyone. |
| &3 | DeviceRemove | UNSAFE | off | Removes a device from the list, unless a client refuses. |
| &4 | DeviceEnumerate | UNSAFE | off | Finds devices of a type, newest first. |
| &5 | DeviceEnumerateChrono | UNSAFE | off | Finds devices of a type, oldest first. |

#### OS_Hardware &0: CallHAL

*Calls a HAL entry (Sources.Kernel h.halapi).* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R8 (X8) | uint32 | &0 |
| On entry | R0 (X0) | any | its arguments, in R0 to R7 |
| On entry | R9 (X9) | uint32 | the entry's number |
| On exit | R0 (X0) | any | its results, in R0 to R3 |

#### OS_Hardware &1: LookupRoutine

*Finds a HAL entry.* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R8 (X8) | uint32 | &1 |
| On entry | R9 (X9) | uint32 | the entry's number |
| On exit | R0 (X0) | code | the entry |
| On exit | R1 (X1) | uint64 | 0: AArch64 HALs have no static base |

#### OS_Hardware &2: DeviceAdd

*Adds a device to the kernel's device list, telling everyone.* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R8 (X8) | uint32 | &2 |
| On entry | R0 (X0) | pointer | the device (hdr.HALDevice: type a halfword at 0, version a word at 8) |

As 32-bit RISC OS's (Kernel s.HAL, HardwareDeviceAdd): a device already at that address is removed first; then Service_Hardware (R0 0, R2 the device).  New devices are enumerated first.  The HAL here gives its own devices through its entries, so the list holds what modules add (the sound drivers).  At most 64.

#### OS_Hardware &3: DeviceRemove

*Removes a device from the list, unless a client refuses.* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R8 (X8) | uint32 | &3 |
| On entry | R0 (X0) | pointer | the device |

Service_Hardware (R0 1, R2 the device) goes round first; a client that claims it refuses the removal, and its error (R0) is given. A device not in the list is not an error.

#### OS_Hardware &4: DeviceEnumerate

*Finds devices of a type, newest first.* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R8 (X8) | uint32 | &4 |
| On entry | R0 (X0) | bits32 | the type in bits 0 to 15, the highest major version understood in 16 to 31 |
| On entry | R1 (X1) | int32 | where to carry on from, 0 to start |
| On exit | R1 (X1) | int32 | where to carry on, -1 when there are no more |
| On exit | R2 (X2) | pointer | the device |

#### OS_Hardware &5: DeviceEnumerateChrono

*Finds devices of a type, oldest first.* UNSAFE; interrupts off on the calling CPU while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R8 (X8) | uint32 | &5 |
| On entry | R0 (X0) | bits32 | the type in bits 0 to 15, the highest major version understood in 16 to 31 |
| On entry | R1 (X1) | int32 | where to carry on from, 0 to start |
| On exit | R1 (X1) | int32 | where to carry on, -1 when there are no more |
| On exit | R2 (X2) | pointer | the device |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/hal.

### OS_IICOp (SWI &7B)

*Transfers data over the I2C bus.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | a list of transfers, each three words |
| On entry | R1 (X1) | bits32 | how many, with the bus number in bits 24 to 31 |

Each transfer is the slave address in bits 1 to 7 with bit 0 set to read, then a pointer to the data and its length.  Bit 31 of the address word says the transfer carries on from the one before without a new start, bit 30 that only a checksum is wanted and nothing is to be stored (hdr.HALEntries, iic_transfer). The kernel does none of the signalling: the Pi's controller does a whole transfer itself, so this hands the list to the HAL and gives back what it says (s.PMF.IIC, IICOpSWI, whose bit-banging is for machines whose HAL cannot). The bus on a Pi is the one on the header, GPIO 2 and 3, at 100 kHz; bus 0 is the only one, because the other two controllers carry a HAT's EEPROM and the HDMI block (HAL.HAL_BCM2837 c.iic).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &20300 | IIC_NoAcknowledge | EIO | No acknowledge from IIC device |
| &20301 | IIC_Error | EIO | IIC error |
| &20302 | IIC_Busy | EBUSY | IIC system busy |
| &20303 | IIC_BadBus | ENODEV | IIC bus not present |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/hal.

### OS_LeaveOS (SWI &7C)

*Returns to EL0.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.

No registers are read or written; all are preserved.

The opposite of OS_EnterOS, and as empty here: a program is already at EL0 and this does nothing, while the kernel cannot drop to EL0 by returning from a SWI (Doc.Interface.ABI, "Memory that holds code").

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E6 | NoSuchSWI | ENOSYS | OS_LeaveOS is not available: programs run at EL0 only |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/environment.

### OS_ReadLine32 (SWI &7D)

*Reads a line from the input stream, with editing and echo flags.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | the buffer |
| On entry | R1 (X1) | size | its length, less the CR at the end |
| On entry | R2 (X2) | char | the lowest character to keep |
| On entry | R3 (X3) | char | the highest |
| On entry | R4 (X4) | bits32 | bit 31: echo nothing not kept; bit 30: echo bits 0 to 7 |
| On exit | R1 (X1) | size | the length read, without the CR |

Delete and backspace remove a character, Ctrl-U the line; CR or LF ends it, stored as CR, and a newline is written.  A full buffer rings the bell.  C is set on an escape.  It waits without the RISC OS lock.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &46C | NotForeground | EIO | Only the foreground reads the keyboard |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/input.

### OS_SubstituteArgs32 (SWI &7E)

*As SubstituteArgs, choosing whether arguments not used go on the end.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | string | the arguments |
| On entry | R1 (X1) | pointer | a buffer |
| On entry | R2 (X2) | size | its size |
| On entry | R3 (X3) | pointer | the template |
| On entry | R4 (X4) | size | its length |
| On entry | R5 (X5) | bits32 | bit 31: do not put the arguments not used on the end |
| On exit | R2 (X2) | size | the bytes written |

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/substargs.

### OS_HeapSort32 (SWI &7F)

*Sorts an array of registers, and the blocks they point at.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | how many elements |
| On entry | R1 (X1) | pointer | the array |
| On entry | R2 (X2) | any | 0 cardinal, 1 integer, 2 pointer to cardinal, 3 pointer to integer, 4 string ignoring case, 5 string; or the comparison procedure |
| On entry | R3 (X3) | address | the procedure's R12 |
| On entry | R4 (X4) | pointer | the blocks, for bits 30 and 31 of R7 |
| On entry | R5 (X5) | size | one block |
| On entry | R6 (X6) | pointer | a block's worth of memory to move them through, for bit 29 of R7 |
| On entry | R7 (X7) | bits32 | bit 31 shuffle the blocks into order afterwards, 30 fill the array with pointers to them first, 29 use R6 |

Knuth's heapsort, as the 32-bit kernel's is (Kernel s.HeapSort), so a comparison procedure sees the same pairs in the same order.  It is called with the two elements in R0 and R1 and R3 in R12, and returns with the flags set: LT if the first is the smaller, GE if it is not.  A string ends at any control character. An element is 64 bits, because it is a register and usually a pointer, so a cardinal and an integer are 64 bits too. Without bit 29 the kernel finds the memory to move blocks through itself, whatever their size; the 32-bit kernel needs R6 for a block bigger than its scratch space.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1EA | BadParameters | EINVAL | Bad parameters |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/heapsort.

### OS_ConvertStandardDateAndTime (SWI &C0)

*Writes a five-byte time in the territory's standard format.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | the five bytes: centiseconds since the start of 1900, UTC, least significant first |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer, for OS_Write0 |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | what is left of it |

Handed to Territory_ConvertStandardDateAndTime for the configured territory, as the 32-bit kernel does (s.Convrsions); the UK's format is "%24:%mi:%se %dy-%m3-%ce%yr", in local time.  Before the Territory Manager has started, the kernel writes it itself, as Sys$DateFormat says, in English and in UTC (c.datetime).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &2C1 | CDATBufferOverflow | ERANGE | Buffer overflow |
| &2C2 | CDATBadField | EINVAL | Unknown '%' field |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/datetime.

### OS_ConvertDateAndTime (SWI &C1)

*Writes a five-byte time as a format string says.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | the five bytes, as OS_ConvertStandardDateAndTime takes them |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On entry | R3 (X3) | string | the format |
| On exit | R0 (X0) | pointer | the buffer, for OS_Write0 |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | what is left of it |

The fields, after a %: CS centiseconds, SE seconds, MI minutes, 12 and 24 the hour, AM or PM the half of the day, WE the weekday, W3 its short name, WN its number, DY the day of the month, ST the ordinal after it, MO the month, M3 its short name, MN its number, CE the century, YR the year within it, WK the week of the year, DN the day of the year, TZ the time zone, %0 a zero byte and %% a percent.  A Z before a field's letters drops the leading zeros of a number, so %ZDY is the day of the month without one. Handed to Territory_ConvertDateAndTime for the configured territory, as the 32-bit kernel does (s.Convrsions), so the time is local and the names are the territory's; before the Territory Manager has started, the kernel writes it itself, in English and in UTC (c.datetime).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &2C1 | CDATBufferOverflow | ERANGE | Buffer overflow |
| &2C2 | CDATBadField | EINVAL | Unknown '%' field |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/datetime.

### OS_ConvertHex1 (SWI &D0)

*Writes 1 hexadecimal digit into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

The converters (&D0 to &E8) are one routine with a table, as they are on 32-bit RISC OS (Kernel s.Convrsions): each says how much of the value to use and what to make of it.  Hex and binary are a fixed width with leading zeros; the decimal ones drop leading zeros, and the spaced ones put a space every three digits.  A signed one takes the value as signed over the bytes it uses, so the same bits read as 1 byte and as 4 give different answers. The buffer is left holding a zero-terminated string; R1 points at that terminator, so writing carries on from there, and R2 says how much of the buffer is left.  Too small a buffer gives "Buffer overflow" (&1E4) and the buffer's contents are not to be relied on.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertHex2 (SWI &D1)

*Writes 2 hexadecimal digits into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertHex4 (SWI &D2)

*Writes 4 hexadecimal digits into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertHex6 (SWI &D3)

*Writes 6 hexadecimal digits into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertHex8 (SWI &D4)

*Writes 8 hexadecimal digits into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertCardinal1 (SWI &D5)

*Writes an unsigned number, from 1 byte into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertCardinal2 (SWI &D6)

*Writes an unsigned number, from 2 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertCardinal3 (SWI &D7)

*Writes an unsigned number, from 3 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertCardinal4 (SWI &D8)

*Writes an unsigned number, from 4 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertInteger1 (SWI &D9)

*Writes a signed number, from 1 byte into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertInteger2 (SWI &DA)

*Writes a signed number, from 2 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertInteger3 (SWI &DB)

*Writes a signed number, from 3 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertInteger4 (SWI &DC)

*Writes a signed number, from 4 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertBinary1 (SWI &DD)

*Writes a binary number, from 1 byte into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertBinary2 (SWI &DE)

*Writes a binary number, from 2 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertBinary3 (SWI &DF)

*Writes a binary number, from 3 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertBinary4 (SWI &E0)

*Writes a binary number, from 4 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertSpacedCardinal1 (SWI &E1)

*Writes an unsigned number with spaces, from 1 byte into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertSpacedCardinal2 (SWI &E2)

*Writes an unsigned number with spaces, from 2 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertSpacedCardinal3 (SWI &E3)

*Writes an unsigned number with spaces, from 3 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertSpacedCardinal4 (SWI &E4)

*Writes an unsigned number with spaces, from 4 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertSpacedInteger1 (SWI &E5)

*Writes a signed number with spaces, from 1 byte into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertSpacedInteger2 (SWI &E6)

*Writes a signed number with spaces, from 2 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertSpacedInteger3 (SWI &E7)

*Writes a signed number with spaces, from 3 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertSpacedInteger4 (SWI &E8)

*Writes a signed number with spaces, from 4 bytes into a buffer.*

**Status:** Changed from RISC OS 5.30: the notes below say how. Registers are 64 bits wide throughout (see the native ABI chapter).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint64 | the value |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertHex1 (&D0), with what is said there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert (one routine and a table, made by a macro).

### OS_ConvertFixedNetStation (SWI &E9)

*Writes an Econet net and station number, padded to a fixed width.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | two 32-bit words: the station, then the net |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

"net.station", each padded to three characters so a column lines up. OS_ConvertNetStation (&EA) pads neither, and leaves the net and its dot out when the net is 0.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |
| &30E | BadNetwork | EINVAL | Bad network number |
| &30F | BadStation | EINVAL | Bad station number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert.

### OS_ConvertNetStation (SWI &EA)

*Writes an Econet net and station number, as short as it can be.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | two 32-bit words: the station, then the net |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertFixedNetStation (&E9) without the padding, and with the net and its dot left out when the net is 0.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |
| &30E | BadNetwork | EINVAL | Bad network number |
| &30F | BadStation | EINVAL | Bad station number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert.

### OS_ConvertFixedFileSize (SWI &EB)

*Writes a size in bytes, padded so every answer is the same width.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the size in bytes |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

The size is divided by 1024, rounded, until it is under 4096, and the prefix says how many times: "1234 kbytes".  This form pads the number to four characters and the singular with a space, so a column of them lines up; OS_ConvertFileSize (&EC) does neither.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert.

### OS_ConvertFileSize (SWI &EC)

*Writes a size in bytes, as short as it can be.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | the size in bytes |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | size | its size |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left |

As OS_ConvertFixedFileSize (&EB) without the padding: "1 byte", "5 bytes", "1206 kbytes".

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert.

### OS_ConvertVariform (SWI &ED)

*Writes a value into a buffer in a form the caller chooses.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | pointer | the value's bytes, least significant first |
| On entry | R1 (X1) | pointer | the buffer |
| On entry | R2 (X2) | int64 | its size, or negative to ask how much is needed |
| On entry | R3 (X3) | uint32 | how much of the value to use: nybbles for hex, bytes otherwise |
| On entry | R4 (X4) | uint32 | what to make of it: 0 hex, 1 unsigned, 2 signed, 3 binary, 4 unsigned spaced, 5 signed spaced |
| On exit | R0 (X0) | pointer | the buffer |
| On exit | R1 (X1) | pointer | its terminator |
| On exit | R2 (X2) | size | how much of the buffer is left, or NOT what is needed |

The converter the others are made of (&D0 to &E8), with the form and the size given rather than fixed by the SWI. With R2 negative, nothing is written and R2 comes back as NOT the space the answer would need, so a caller can ask before it makes room.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |
| &1AD | BadConversion | EINVAL | Unsupported conversion |
| &1AC | BadNumber | EINVAL | Bad number |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/convert.

### OS_WriteI (SWI &100 to &1FF)

*Writes the character that is the SWI's number less &100.*

**Status:** As RISC OS 5.30, apart from the 64-bit register rules of the native ABI chapter: see the RISC OS 5.30 PRM for the full description. The RiscOS-64 definition is given for the register widths.

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts off on the calling CPU while it runs.

No registers are read or written; all are preserved.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/output.

