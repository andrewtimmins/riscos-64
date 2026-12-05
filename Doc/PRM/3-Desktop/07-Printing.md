# 7. Printing

## Introduction

A RISC OS 5.30 program prints by selecting a job on an open file with the
PDriver SWIs, drawing each page with ordinary graphics calls, and ending
the job; the printer driver turns the drawing into the printer's language
and the printer manager (!Printers) sends it. RiscOS-64 keeps **that front
door unchanged** and replaces everything behind it:

- **PDriver** (chunk &80140, RISC OS 5.30's) records each page and writes
  vector **PDF**.
- What a program writes to `printer:` arrives at the **PrintJob** filing
  system and becomes a job in **PrintSpool** (chunk &82740, new), the print
  queue, kept on disc per person.
- **Back ends** (modules) take jobs from the queue: PrintSpool's own
  "Print to PDF", and **NetPrinters** (chunk &830C0, new) for IPP, IPP over
  USB, raw socket (port 9100) and LPR printers.
- **!Printers** is the queue's desktop face and speaks RISC OS 5.30's
  printer manager protocol, so old programs' Print still works.
- **libcups** gives Linux programs a CUPS client library on PrintSpool.

```mermaid
flowchart LR
  A[RISC OS program] -->|PDriver_SelectJob on printer:| P[PDriver: pages -> PDF]
  P -->|writes PDF to printer: = PrintJob:| FS[PrintJob filing system 14]
  X[*PrintFile / !Printers / libcups] -->|PrintSpool_Submit| Q
  FS -->|on close| Q[PrintSpool queue<br/>Choices Printing.Spool.uid.id]
  Q -->|work word set| B1[built-in pdf: back end]
  Q -->|work word set| B2[NetPrinters: IPP, Socket, LPR]
  B2 -->|PrintSpool_NextJob / JobProgress / JobDone| Q
  B2 --> PR[(printer)]
```

## PDriver (changed)

### Technical details

`PDriver` has every RISC OS 5.30 SWI from PDriver_Info to PDriver_JPEGSWI
at the same numbers (`Sources/Printing/PDriver/cmhg/PDriverHdr`). The
differences (`Sources/Printing/PDriver/c/module`, header):

- **One driver, PDF.** Printer type 21 (PDF), a new type beside RISC OS
  5.30's 0 to 20; driver version 100. The sharer's calls (DeclareDriver
  and the rest) are kept for programs that ask; this driver is the one
  declared.
- **Interception is per thread.** RISC OS 5.30 takes the whole machine's
  graphics while a job is selected. Here only the thread that selected the
  job is redirected; other tasks keep drawing on the screen while one
  prints. WrchV, VduV (for OS_Plot, OS_SetColour, OS_SpriteOp), DrawV and
  ColourV are claimed only while some thread has a job selected, and
  Service_Print tells the Font Manager the same.
- **At PDriver_EndJob** the pages go out as PDF through the job's file
  handle. If that file is a PrintSpool job (`printer:`), the copies asked
  for are given to the spool with PrintSpool_SetJobOptions instead of
  being drawn again.
- **PDumpers** registering for the DP driver (MiscOpForDriver, R8 = 7,
  reason &80000000) are kept in a list that a PDumper back end can read.
- Errors are RISC OS 5.30's (&5C0 onwards).
- Module is SMP-safe.

### PDriver_MiscOp reason &80000100 (new)

| | |
|---|---|
| On entry | R0 = &80000100; R1 index (0 first) |
| On exit | R1 next index, or -1 at the end; R2 PDumper number; R3 workspace; R4 branch address; R5 reasons; R6 strip types; R7 version, as registered |
| Source | `Sources/Printing/PDriver/c/module`, MiscOp |

MiscOp 0 (AddFont) and 1 (RemoveFonts) are accepted and do nothing; 2
(ListFonts) lists none.

### * Commands

`*PDriverInfo`: the driver, its page size and its jobs.

## The PrintJob filing system (new)

Filing system number 14 (RISC OS 5.30's `fsnumber_printer`, whose successor
this is). Printer$Path is `PrintJob:`, so whatever a program writes to
`printer:` arrives here: a file opened for output is a new job, its bytes
kept in memory; closing it hands the document to the queue.
`PrintJob:<name>` names a printer; with no name it is the person's current
printer. Source: `Sources/Printing/PrintSpool/c/fs`.

## PrintSpool (new)

### Overview

The print queue (`Sources/Printing/PrintSpool/c/module`; interface
`Sources/Lib/KernelLib/h/printspool`):

```
<Boot$ChoicesRW>.Printing.Printers             the machine's printers
<Boot$ChoicesRW>.Printing.Spool.<uid>.<id>     one directory per job:
      Document   the document     Job   its record and options
```

- SWIs change the queue in memory under one mutex and wake a worker
  (OS_Worker, a thread of no task, so root), which writes records, moves
  documents, runs the built-in Print to PDF back end, issues
  Service_PrintSpoolChanged, broadcasts Message_PrintSpoolChanged and tells
  the watchers.
- **No SWI waits on a printer.** Back ends are modules with their own
  threads; they take jobs with PrintSpool_NextJob when their work word is
  set.
- Formats: PDF, PostScript, PCL, raw, text, or a RISC OS file kept with its
  type (`PS_FORMAT_*`). The format is detected from the content unless
  Submit's bit 2 gives a file type.
- A person sees and changes their own jobs; an administrator (uid 0 or group
  wheel, gid 10) everyone's and the printers (`ps_caller`).
- Up to 32 printers, 16 back ends, 8 watchers; a person's last 20 finished
  jobs are kept for a week for reprinting.
- The built-in printer **PDF** (`pdf:`) copies the document to the
  directory named after `pdf:`, or else the owner's `Printed` directory in
  their home (`run_pdf`).
- Options are text, `key=value` lines, using IPP's keyword names (`copies`,
  `sides`, `media`, `print-color-mode`, `number-up`, `page-ranges`, ...).

### Records

`ps_job_t` (256 bytes): id, state (IPP job-state: 3 pending, 4 held, 5
processing, 6 stopped, 7 cancelled, 8 aborted, 9 completed), flags (bit 0
held by person, 1 paused, 2 kept, 3 needs attention, 4 from PDriver, 5
RISC OS file), owner uid, pages, pages done, copies, size, submitted and
finished times (5-byte RISC OS times in 8 bytes), format, file type,
printer name [32], title [96], reason [72].

`ps_printer_t` (256 bytes): flags (bit 0 default, 1 found on the network, 2
accepting, 3 colour, 4 duplex, 5 marker levels, 6 no back end, 7 paused),
state (IPP: 3 idle, 4 processing, 5 stopped), jobs queued, back end, name
[32], model [64], URI [112], reason [32].

### SWI calls

All PrintSpool SWIs are SMP-safe, take the queue's mutex briefly, never
block on a printer, and may be called from any thread, task or module.
Errors (`ErrorNumber_PrintSpool_*`): &82740 no such job, &82741 no such
printer, &82742 not your job, &82743 cancelled, &82744 not allowed
(administrator only), &82745 buffer too small, &82746 not a registered back
end, &82747 spool write (queue not ready), &82748 bad options, &82749 bad
reason.

| SWI | Name | On entry | On exit |
|---|---|---|---|
| &82740 | Submit | R0 flags: bit 0 take (delete the file after reading), bit 1 hold, bit 2 R5 is a file type; R1 document path; R2 printer name or 0 (current); R3 options text or 0; R4 title or 0 (the leaf); R5 file type | R0 job id. The document is read at once, as the caller |
| &82741 | Control | R0 reason: 0 pause, 1 resume, 2 hold, 3 release, 4 cancel, 5 reprint (out R0 new id), 6 move (R2 printer), 7 pause printer, 8 resume printer (R1 printer name; administrators), 9 delete; R1 job id (or printer name) | |
| &82742 | EnumerateJobs | R0 flags: bit 0 everyone's (administrators), bit 1 finished jobs; R1 printer or 0; R2 buffer; R3 size; R4 start index | R4 next index or -1; R5 records written (each a `ps_job_t`) |
| &82743 | JobInfo | R0 job id; R1 buffer; R2 size; R3 bit 0 also the job's options | Buffer: the `ps_job_t`, then (bit 0) its options text; R2 size needed on BufferSmall; R4 pointer to the document's path; R5 its size |
| &82744 | SetJobOptions | R0 bit 0: R1 is a job id (else a PrintJob file handle); R1; R2 options; R3 title | R0 job id (0 for a handle) |
| &82745 | EnumeratePrinters | R0 bit 0 include printers found on the network; R1 buffer; R2 size; R3 start | R3 next or -1; R4 written (each a `ps_printer_t`) |
| &82746 | PrinterAttributes | R0 bit 0 the machine's defaults (else the back end's report); R1 printer; R2 buffer; R3 size | R4 length; text copied (R2 = 0 to ask the size) |
| &82747 | SetPrinter | R0 reason: 0 add (R1 name, R2 URI, R3 model, R4 defaults), 1 remove, 2 make default, 3 set defaults (R2 options merged), 4 make current for the caller, 5 rename (R2 new name), 6 read current (out R1 name), 7 test page (out R0 job id). Add, remove, default, defaults and rename are administrator only | |
| &82748 | Watch | R0 0 start, else stop; R1 task handle, or 0 for a module (one shared word) | R0 address of the watcher's word (0 if no slot). Set to 1 at once. When the queue changes the word is set and, for a task, event 13 is posted with `Wimp_SendMessage` |
| &82749 | RegisterBackend | R0 flags: bit 0 discovers printers; R1 name; R2 URI schemes, comma separated; R3 formats (MIME types) | R0 back end handle; R1 address of its work word (RMA), set when there may be work |
| &8274A | DeregisterBackend | R0 handle | |
| &8274B | NextJob | R0 handle; R1 buffer; R2 size | R0 job id (0 none). Buffer: the `ps_job_t`, then printer URI, document path and merged options, each zero-terminated; R3, R4 offsets of the path and options. R2 size needed on BufferSmall |
| &8274C | JobProgress | R0 handle; R1 job; R2 pages done; R3 IPP keyword or 0 (a printer-state reason) | R0 1 if the job is paused. Error Cancelled if cancelled |
| &8274D | JobDone | R0 handle; R1 job; R2 error block or 0; R3 bit 0 requeue (try again in 30 s) | |
| &8274E | PrinterFound | R0 handle; R1 bit 0 lost; R2 URI; R3 name; R4 model; R5 attributes text | |
| &8274F | PrinterStatus | R0 handle; R1 URI; R2 attributes text | |
| &82750 | SelfTest | | R0 failures |

Source: `Sources/Printing/PrintSpool/c/module`, the `swi_*` functions.

### Service calls

| Service | Number | Meaning |
|---|---|---|
| Service_PrintSpoolChanged | &81C50 | Issued by the worker: R2 what (0 job added, 1 job state, 2 job removed, 3 printer added, 4 printer removed, 5 printer state, 6 default changed, 7 needs attention), R3 job id, R4 printer name or 0, R5 IPP keyword or 0 |
| Service_PrintSpoolStarting | &81C51 | Issued when the queue is ready: back ends should register now |

### Wimp messages

| Message | Number | Contents |
|---|---|---|
| Message_PrintSpoolOpen | &82741 | To !Printers: +20 = 1 and a path at +24: open the print dialogue for that file; otherwise open the queue window (`Sources/Desktop/Printers/c/printers`) |
| Message_PrintSpoolChanged | &82740 | Broadcast by PrintSpool's worker (sender 0) for each change it announces: +20 what (as the service's R2), +24 the job's id or 0, +28 the printer's name (32 bytes) or empty. A change with no event of its own (a back end coming or going, a job's progress) is sent as 5, printer state. Nobody need reply. !Printers refreshes its queue window on it instead of polling; watchers registered with PrintSpool_Watch are still told through their word and event 13 |

### * Commands

| Command | Syntax |
|---|---|
| *PrintQueue | lists printers and your jobs (an administrator's: everyone's) |
| *PrintFile | `*PrintFile <file> [<printer>]`: PDF, PostScript, PCL or text to the queue |
| *Desktop_Printers | starts !Printers (use *Desktop) |

## Writing a back end

1. On Service_PrintSpoolStarting (and at initialisation, in case the queue
   is already running), call PrintSpool_RegisterBackend with the URI
   schemes you serve and the MIME types you accept. Keep the handle and the
   work word.
2. In your own thread, wait for the work word to become non-zero (for
   example with OS_Futex), clear it, and call PrintSpool_NextJob until it
   returns 0.
3. Send the document; report with JobProgress (stop if it returns
   Cancelled; wait while it says paused) and finish with JobDone.
4. If you discover printers, set bit 0 at registration and call
   PrinterFound and PrinterStatus.

NetPrinters registers three back ends this way: IPP (`ipp,ipps,usb-ipp`,
discovers), Socket (`socket`, discovers) and LPR (`lpd`), each taking
`application/pdf,application/postscript,application/vnd.hp-pcl`
(`Sources/Networking/NetPrinters/c/jobs`, `backends`).

## NetPrinters (new)

Printers on the network and on USB (IPP over USB), and sharing PrintSpool
printers with other computers over IPP. Module is SMP-safe; its work runs
on its own worker threads (`np_net`, `np_jobs`). Source:
`Sources/Networking/NetPrinters/c/module`, `c/jobs`, `c/mdns`, `c/ipp`,
`c/server`, `c/usbipp`.

| SWI | Name | On entry | On exit |
|---|---|---|---|
| &830C0 | NetPrinters_Found | R0 index; R1 buffer; R2 size | R0 next index, or -1 at the end; buffer `instance\0uri\0make-and-model\0`; R3 length |
| &830C1 | NetPrinters_Share | R0 0: R1 printer, out R0 1 if shared. R0 1: R1 printer, R2 1 share / 0 stop (administrators). R0 2: R1 buffer, R2 size; out the shared names comma separated, R3 length | |
| &830C2 | NetPrinters_SelfTest | | R0 failures |

Errors: &4B5 (administrator only, or a message such as "Buffer too small"),
&1E6 unknown SWI. Shared printers are kept in
`<Boot$ChoicesRW>.Printing.Shared` (at most 8).

`*NetPrinters [Status | Discover | Found | Info <uri> | Caps <uri> | Validate <uri> [<type>] | Print <uri> <file> [-Type <mime>] [-Raster] [-Hold] [-TwoStep] | Jobs <uri> [Completed] | Cancel <uri> <id> | Raw <host>[:<port>] <file> | LPR <host> <queue> <file> | Share <printer> On|Off | Shares | Log | SelfTest]`
(`cmhg/NetPrintersHdr`).

## Older printers: RISC OS 5.30 printer drivers (new)

A printer that 5.30 drove through `!Printers` and a PDumper (dot-matrix,
inkjet and PCL printers of the 1990s and 2000s) is printed to as 5.30 did,
with 5.30's own pieces:

- **Printer definitions**: the `&FC6` files in `!PrintDefs` (on the path
  `PrintDefs:`, `<PrintDefs$Dir>.Printers.<Maker>.<Model>`), read by
  NetPrinters' `c/prdefs`. All 158 files that 5.30 ships parse. PostScript
  definitions (class `ps`) are not printed this way: add those printers by
  network address.
- **PDumpers**: 5.30's seven 32-bit modules, unchanged: PDumperCX, CX2,
  DM, E2, IW, LJ and PCL. Every definition 5.30 ships names one of them.
  !Boot carries them in `!Boot.Resources.!PrintDefs.PDumpers`, with
  their Apache 2.0 `LICENSE` and a `NOTICE`. `Tools.mkboot` copies them at
  build time from RISC OS Open's `HardDisc4.5.30.zip`
  (`Printing.!Printers.PDumpers`) and checks each against its SHA-256;
  the binaries are not kept in the source tree.
  - **Loading.** A PDumper is loaded when a job needs it, as an
    `*RMEnsure` would: if it has not registered, the back end `*RMLoad`s
    it through the translator. It looks in turn in `Printers:PDumpers.`
    (a 5.30 `!Printers` that has been seen sets `Printers$Path`),
    `<Printers$Dir>.PDumpers.` and `<PrintDefs$Dir>.PDumpers.`.
  - **Missing.** A PDumper that is in none of these places fails the job
    with "*printer* needs the printer dumper *name*, which is not in
    !Boot.Resources.!PrintDefs.PDumpers or would not load".
  - They register with PDriver as before. A back end reads the list with
    `PDriver_MiscOpForDriver` R8 21, R0 `&80000100`.
- **PDumperSupport** (`&41B00`, `Sources/Printing/PDumperSpt`) is ours, in
  C. It provides the same ten SWIs as 5.30's: `PDumper_Info`, `Claim`,
  `Free`, `Find`, `StartJob`, `TidyJob`, `SetColour`, `PrepareStrip`,
  `LookupError` and `CopyFilename`. It supports the same strip types
  (monochrome, grey, 256-colour, 16-bit and 24-bit) and the same
  halftoning, diffusion and calibration. It carries 5.30's palette files
  (`Resources.Printers.Palettes.N` in ResourceFS; Apache 2.0, see their
  NOTICE).
- **Translator_Call32** (`&81D81`, Doc.PRM.2-Translation 5) is how native
  code calls a PDumper's branch.

### The address

    pdumper:<number>:<device>

| Part | Meaning |
|---|---|
| `<number>` | The PDumper number, from the definition's mode |
| `file:<path>` | The device is a file: the printer's language is written to it |
| `socket://host[:port]` | The device is a raw network printer (port 9100 by default) |
| `lpd://host/queue` | The device is an LPR printer (RFC 1179) |
| `usb-printer:USB<n>` | The device is a USB printer-class device (see below) |

The printer's defaults (PrintSpool_SetPrinter) carry:
- `riscos-definition=<path of the &FC6 file>`;
- `riscos-mode=<graphics mode, from 1>`;
- `media=<IPP keyword>`.

A job can also give `print-color-mode=monochrome`.

### How a job is printed

NetPrinters' "RISC OS printers" back end (scheme `pdumper`,
`c/pdumper`) takes the job's PDF. For each page it:
- draws the page at the mode's resolution (`c/render`, separate x and y
  resolution);
- calls the PDumper as 5.30's PDriverDP did. The calls are SetDriver with
  the configuration !Printers would have given, then StartJob, then
  StartPage, then OutputDump strip by strip in the chunk size PDriverDP
  used, then EndPage. At the end comes AbortJob with R3 = 1, or with
  2 | 1<<24 for a cancelled job.

The job record, the configuration block, the strings and the strip are all
in the RMA, which translated code can read. The PDumper writes into a file;
the file then goes to the device. The page geometry uses 5.30's paper table
(PaperRO): A4, Letter, Legal, A3 and A5.

### USB printer class (c/usblp)

NetPrinters lists USB printer-class interfaces: class 7, subclass 1,
protocol 1 (unidirectional) or 2 (bidirectional). For each it reads the
IEEE 1284 device ID (GET_DEVICE_ID) and sends the printer's language on
the bulk OUT endpoint. A device that also offers IPP over USB (7/1/4) is
left to IPP over USB. Each printer is announced to PrintSpool as found,
as `usb-printer:USB<n>`, with `printer-device-id=` and
`usb-id=VVVVPPPP` (the vendor and product IDs, which `!PrintDefs.USBMap`
maps to a definition).

### Configure

On the Printers page, **Add an older printer...** opens a dialogue:
- Maker, Model and Quality lists from `!PrintDefs`. The Model list has
  every definition in the maker's directory and one directory down,
  where 5.30 keeps a printer with its `!ReadMe` (`Epson.StyCol600`); that
  is all 158 definitions. A USB printer's model is preselected from
  USBMap.
- How the printer is connected: a USB printer found, network raw, LPR, or
  a file.
- Add.

**Add** on a found `usb-printer:` printer opens the same dialogue.
`!Printers` lists these printers with the rest.

### From the command line

    *NetPrinters PDumper <definition> <mode> <PDF> <device> [<media>]

prints a PDF through the back end, without PrintSpool, to a device given as
in the address (`file:<path>`, `socket://host`, `lpd://host/queue` or
`usb-printer:USB<n>`). The mode is given as `riscos-mode=` gives it.

### Limits

- Multi-pass strip type 3 is refused. A definition only asks for it when
  its PDumper does not offer the single-pass 24-bit strip (type 5). 5.30's
  PDumpers offer type 5 whenever the 32bpp sprite mode word `&301680B5` is
  valid (they ask OS_ReadModeVariable at registration), so they register
  with strip types `&37` here and type 3 is not reached.
- For monochrome strips (type 0) a pixel is black when ColourSet's dither
  pattern for its colour has bit 0 set. This is close to 5.30's mono
  output, not identical.
- StartPage passes R0 = 1, as 5.30's PDriverDP does from DrawPage: each
  further copy is the page sent again, so PDumperLJ writes `ESC&l1X`.

### Testing

`Sources.Networking.NetPrinters.test`:
- `gmake prdefs` reads every `&FC6` file in `!PrintDefs` (158 files).
- `gmake pdumpers` builds `pdhost`, which runs `c/pdumper`, `c/render`,
  our PDumperSupport and the translator's ARM interpreter on the build
  computer. It loads 5.30's own PDumper modules (from a 5.30 HardDisc4,
  `PDUMPERS=`), unsqueezed as the translator does, and answers their SWIs.
  It prints `files/oldprinter.pdf` for a LaserJet 4 (PCL, 300 dpi, grey),
  an FX-80 (ESC/P, 60 x 72 dpi), a DeskJet 850C (PCL, 4 planes) and a
  Stylus Colour (ESC/P2, 360 dpi). `test/prncheck` decodes each stream to
  an image and checks its resolution and size. It then prints
  `files/shapes.pdf` with the other four PDumpers (a Canon BJC-210 (CX), a
  BJC-5500 (CX2), an ImageWriter II (IW) and an i-Sensys MF4690PL (PCL,
  decoded)). Last, it checks that a PDumper that is nowhere gives the
  error above. With `PDUMPERS='<image>/work/disc/!Boot/Resources/!PrintDefs/PDumpers'`
  it runs the copies that !Boot ships.
- `Sources.SystemRes.DesktopBoot.Configure.test`'s `oldertest` runs the
  dialogue's own lists (`c/prntsetup`) over `!PrintDefs`. All 158
  definitions must be offered and read, with all their modes. That covers
  every model of all seven PDumpers: CX 20, CX2 16, DM 43, E2 12, IW 1,
  LJ 37 and PCL 1.
- `PDHOST_SETDRIVER=<file>` makes `pdhost` write out the SetDriver
  configuration it gave the PDumper. `files/rpc530-lj4.bas` and
  `files/rpc530-fx80.bas` give that configuration to RISC OS 5.30's own
  PDriverDP in RPCEmu and draw `files/shapes.ps`'s shapes. On 05/12 the
  PCL prologue and epilogue were byte-identical to ours; the FX-80 output
  had the same ESC/P framing and the same extent (422 x 722 dots); and
  every shape was in the same place within 1 dot, at the same density
  within 1%.

## !Printers and the print dialogue

`!Printers` (`Sources/Desktop/Printers/c/printers`) is started at every
desktop by PrintSpool (`*Desktop_Printers`). It puts a printer icon on the
right of the icon bar (Select the queue window, Menu its menu, Adjust
nothing) and implements RISC OS 5.30's printer manager protocol:

- **Message_PrintSave** (&80142) from a program: answered with
  **Message_PrintTypeOdd** (&80145), "the printer is free: print it yourself
  now, through PDriver, to `printer:`". A program that can answers
  Message_PrintTypeKnown (&80146) and prints. If the message bounces,
  DataSaveAck asks for the document and !Printers prints it itself.
- **DataSave** on the icon, then the same; **DataLoad** of a file from the
  Filer: printed as it is.
- What it prints itself goes through PDriver like any program: text in
  Corpus, Draw files through DrawFile, sprites and JPEGs. PDF, PostScript
  and PCL go to the queue as they are (PrintSpool_Submit).

**The print dialogue** (new): a preview (the page drawn into a 90 dpi,
32-bit sprite), printer, copies (1 to 99), page range, sides, colour,
paper (A4 or US Letter), pages per sheet or booklet, and Print or Save as
PDF. Print submits with the options `copies`, `sides`, `print-color-mode`,
`media`, and `number-up` or `booklet=true` (`dialogue_print`). Start it for
a file with `!Printers -print <file>`; a second copy given `-print` sends
Message_PrintSpoolOpen to the first.

## libcups (new, for Linux programs)

`libcups.so.2` (`Sources/Ports/recipes/libcups`, `files/cups.c`) is
RiscOS-64's own CUPS client library on PrintSpool, written from CUPS's
published API documentation, with no CUPS server. Debian programs
(LibreOffice, Chromium, Wine's winspool) see the machine's printers and
print to PrintSpool's queue:

- destinations: cupsGetDests(2), cupsGetNamedDest, cupsGetDest,
  cupsEnumDests, cupsGetDefault(2), from PrintSpool_EnumeratePrinters;
- printing: cupsPrintFile(s), and Create-Job with its documents
  (cupsCreateDestJob, cupsStartDestDocument, cupsWriteRequestData,
  cupsFinishDestDocument), to PrintSpool_Submit with IPP options;
- jobs: cupsGetJobs(2), cupsCancelJob(2);
- IPP message calls, with cupsDoRequest answering CUPS-Get-Printers,
  CUPS-Get-Default, Get-Printer-Attributes, Print-Job, Get-Jobs and
  Cancel-Job locally. PPD calls find no PPD (printers are driverless).
- `lpr` and `lp` commands are built from the same library.

Not yet: the HTTP connection calls GTK's CUPS print backend uses (httpPost,
httpUpdate, ippRead and ippWrite on a connection) (`Recipe`, header).

## Application notes

- An existing RISC OS program needs no change: print through PDriver to
  `printer:` as before. The result is a PDF job in the queue.
- A native program that already has a PDF (or PostScript, PCL, text) should
  call PrintSpool_Submit directly rather than drawing it through PDriver.
- To offer a print dialogue, start `!Printers -print <file>` with the file.
- To follow the queue, use PrintSpool_Watch and re-read with
  EnumerateJobs when your word is set.

## Related

- `Doc/Plans/Printing`, `Doc/Plans/Printing-530.md`, `Doc/Plans/Printing-Network.md` (design; code wins)
