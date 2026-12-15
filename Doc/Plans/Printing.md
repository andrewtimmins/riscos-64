# Printing

State at 15/12/2026: Built: PDriver as PDF, PrintSpool and the back ends;
see PRM 3.7.

05/12/2026 (tprint1, plan approved by Andy at ~01:50).  The facts about
RISC OS 5.30's printing that this rests on are in Doc.Plans.Printing-530.md.

Owners tonight: tprint1 P0 (this file), P1 (PDriver writing PDF), P2
(PrintSpool and the queue window), P5 (Printers page, print dialogue);
tprint2 P3 (IPP, AirPrint, Mopria, IPP over USB, mDNS), P4 (PostScript and
PCL over 9100 and LPR, old PDumpers fed a bitmap, Print to PDF), P6 (libcups
for Linux and Wine), P7.

The interface (section 3) was written first and is what tprint2 builds
against.  A change to it after 05/12 02:30 is agreed between tprint1 and
tprint2 and recorded at the end of this file.


## 1. The shape

Keep 5.30's front door; replace everything behind it.

    application (26/32-bit through the translator, or 64-bit native)
      |  PDriver_* SWIs, Message_Print* protocol, Printer$ variables,
      |  PDumper service calls: unchanged
      v
    PDriver (the sharer, &80140, ours in C) -> PDriverPDF (the only driver)
      |  records each page (Draw paths, fonts, sprites, JPEGs, VDU 5
      |  text, rectangles) and at PDriver_EndJob writes vector PDF to
      |  the job's file handle
      v
    printer: = Printer$Path = PrintJob:      (a PrintSpool filing system)
      |  a file opened there is a new job; close submits it
      v
    PrintSpool (module, SMP-safe): queue as PDF, per user, on disc,
      |  survives reboot; pause, hold, resume, cancel, reprint
      v
    back ends (modules, each its own worker thread): IPP Everywhere,
    AirPrint, Mopria, IPP over USB, PostScript/PCL over 9100 and LPR,
    old PDumpers fed a bitmap, Print to PDF (tprint2)

What a person sees:

- !Printers (Printing.!Printers on the hard disc, as 5.30's place): the
  icon bar status icon, shown while jobs exist (right-hand side, no name
  label), and the queue window.  Select opens the queue window, Menu its
  menu, Adjust nothing.  It speaks the Message_Print* protocol, so old
  applications' Print buttons and files dropped on it work.
- Configure, Printers page (Network-page pattern; Classic in the 5.30
  look): found printers, add, remove, default, per-printer defaults, ink
  levels, test page.  5.30 has no Configure printers page (its printers
  were set up inside !Printers); the page is new, the settings it writes
  are PrintSpool's.
- The modern print dialogue with live preview, for 64-bit native
  applications (a library in CLib's RISC OS layer, section 5).  Old
  applications keep their own print boxes and reach the same queue.
- Notifications: job done, out of paper, low ink (tnotify0512's
  interface if it has landed, otherwise Service_PrintSpoolChanged, which
  the notification module can take up later).

What 5.30 had that goes: the PDriverDP/PS/LJ drivers' own output, the
BASIC !Printers' back-end classes and text-printing engine, and the
printer definition files as the way a printer is chosen.  The printer
definition files stay readable: a printer added with "an old RISC OS
driver" picks a PDumper and its definition file (tprint2, P4).


## 2. Where things are kept

    <Boot$ChoicesRW>.Printing.Printers         the machine's printers (text,
                                               one block per printer, written
                                               by PrintSpool only; admin
                                               changes it)
    <Boot$ChoicesRW>.Printing.Spool.<uid>.<id> one directory per job:
         Document   the PDF (or PostScript, PCL, raw, text) as submitted
         Job        the job record (section 3.4) and its options as text
    <home>.Choices.Printing.Options            a person's own defaults per
                                               printer and the last-used
                                               printer (the dialogue's)

Every file in a job's directory belongs to the job's owner (OS_Path 15,
account-files-owned-by-account).  Spool directories survive a reboot:
PrintSpool reads them at start, and a job that was processing goes back
to pending (held if it had printed pages, so nothing prints twice without
the person saying so).  Completed jobs are kept for reprint: the newest
20 per person or 7 days, whichever is fewer.


## 3. The PrintSpool interface

Module title PrintSpool.  SWI chunk &82740 (free in 5.30's hdr.SWIs between
FRSMessage's &82340 and ToolboxTest's &82840, and in every branch on
05/12/2026; Doc.Plans.Allocations).  Its errors from &82740.  Wimp messages
from &82740.  Services &81C50 and &81C51 (Lib.KernelLib h.services).
h.printspool in Sources.Lib.KernelLib/h has every number below for C.

The module is SMP-safe (drivers-are-smp-safe-modules): its SWIs take its
own lock, never the RISC OS lock, and none of them waits on a printer.
All strings are NUL terminated (CR or LF accepted on entry).  Every SWI
that takes a buffer returns in the register after it the size needed, and
fails with Buffer too small (&82745) if it was too small.

### 3.1 Numbers

    &82740  PrintSpool_Submit
    &82741  PrintSpool_Control
    &82742  PrintSpool_EnumerateJobs
    &82743  PrintSpool_JobInfo
    &82744  PrintSpool_SetJobOptions
    &82745  PrintSpool_EnumeratePrinters
    &82746  PrintSpool_PrinterAttributes
    &82747  PrintSpool_SetPrinter
    &82748  PrintSpool_Watch
    &82749  PrintSpool_RegisterBackend
    &8274A  PrintSpool_DeregisterBackend
    &8274B  PrintSpool_NextJob
    &8274C  PrintSpool_JobProgress
    &8274D  PrintSpool_JobDone
    &8274E  PrintSpool_PrinterFound
    &8274F  PrintSpool_PrinterStatus
    &82750  PrintSpool_SelfTest

    Errors  &82740 No such job            &82741 No such printer
            &82742 Not your job           &82743 Job cancelled
            &82744 Not allowed (admin)    &82745 Buffer too small
            &82746 No back end for that printer
            &82747 Spool directory cannot be written
            &82748 Bad option text        &82749 Unknown reason

    Messages
      &82740  Message_PrintSpoolChanged  broadcast by PrintSpool's worker
              for each change (05/12/2026; first planned as !Printers'
              after a Watch word changed): +20 reason (as the service),
              +24 job id, +28 printer name (32).  Others may listen;
              none need reply.
      &82741  Message_PrintSpoolOpen     sent to !Printers (or broadcast):
              open the queue window; +20 job id to show, or 0.

    Services (module to module; never claimed)
      &81C50  Service_PrintSpoolChanged  R2 reason: 0 job added, 1 job
              state changed, 2 job removed, 3 printer added, 4 printer
              removed, 5 printer state or attributes changed (ink, paper),
              6 default printer changed, 7 a job needs attention (its
              printer stopped with a reason, e.g. media-empty);
              R3 job id or 0, R4 pointer to the printer name or 0,
              R5 pointer to an IPP reason keyword ("media-empty",
              "marker-supply-low", "job-completed") or 0.
              Issued from PrintSpool's own thread, never with its lock
              held.  The notification module turns 0 (done), 7 and 5
              with marker-supply-low into notifications.
      &81C51  Service_PrintSpoolStarting  R2 0: PrintSpool has started;
              back ends register now (they may have started first).

### 3.2 Getting a job in

1. Through printer: (what every RISC OS program already does).
   Printer$Path is "PrintJob:".  PrintSpool registers the filing system
   PrintJob (OS_FSControl 12, null name allowed, no directories).  A file
   opened for output there is a new job:
     "printer:" or "PrintJob:"           the person's current printer
     "PrintJob:<printer name>"           that printer
   Bytes written are the document.  Closing the file submits it (state
   pending) with the options set on it by SetJobOptions, else the
   person's defaults for that printer.  Opening for input or reading
   catalogue entries fails.  The format is found from the first bytes:
   "%PDF-" PDF, "%!" PostScript, ESC E or ESC % PCL, otherwise raw text.
   This is how PDriver's PDF reaches the queue, and how *Copy x printer:
   and old programs that write to printer: themselves still work.

2. PrintSpool_Submit (&82740), for a document already in a file.
     R0 flags: bit 0 take the file (rename it into the spool; else copy),
               bit 1 hold (state held until released),
               bit 2 R5 is a file type and the document is a RISC OS file
                     that a program must print (the 5.30 PrintTypeOdd /
                     @PrintType_XXX route; !Printers does it when the job
                     comes to the top)
     R1 -> path of the document
     R2 -> printer name, or 0 for the person's current printer
     R3 -> options text (3.5), or 0
     R4 -> title, or 0 (the leaf name)
     R5 file type if bit 2
     -> R0 job id (non-zero, unique per boot and on disc)

3. PrintSpool_SetJobOptions (&82744), for jobs opened through printer:
     R0 flags: bit 0 R1 is a job id, else a file handle open on PrintJob:
     R1 handle or job id (a pending or held job of one's own)
     R2 -> options text (3.5); the keys given replace the job's
     R3 -> title, or 0 to keep
     -> R0 job id
   The print dialogue calls this with the handle it opened, before the
   application's PDriver_EndJob closes it.

### 3.3 Controlling and reading jobs

PrintSpool_Control (&82741)
     R0 reason, R1 job id (or printer name pointer for 7 and 8)
       0 pause    the job stops after the current page (processing) or is
                  not started (pending); state stopped (6)
       1 resume   back to pending or processing
       2 hold     pending -> held (4)
       3 release  held -> pending
       4 cancel   any state -> cancelled (7); the back end is told
       5 reprint  a completed, cancelled or aborted job -> a new job, same
                  document and options; R0 out the new id
       6 move     R2 -> printer name: a pending or held job to another
                  printer
       7 pause printer   no new job starts on it (printer state stopped)
       8 resume printer
       9 delete   a finished job's directory is removed now
   A person may control their own jobs; an administrator anyone's
   (Users_Check); others get Not your job.

PrintSpool_EnumerateJobs (&82742)
     R0 flags: bit 0 everyone's (administrators; others get their own),
               bit 1 include finished jobs
     R1 -> printer name, or 0 for all
     R2 -> buffer, R3 its size, R4 0 to start or the value returned
     -> R4 next value (-1: no more), R5 the number of records written
   Records are 256 bytes (3.4), oldest first, finished jobs last.

PrintSpool_JobInfo (&82743)
     R0 job id, R1 -> buffer, R2 size, R3 flags (bit 0: also the options
     text, after the record) -> the record (and text); R4 the document's
     path (read only pointer, valid until the next SWI), R5 its size.

### 3.4 Records

Job record, 256 bytes (h.printspool ps_job_t):

    +0    id
    +4    state, IPP job-state: 3 pending, 4 held, 5 processing,
          6 stopped (paused), 7 cancelled, 8 aborted, 9 completed
    +8    flags: bit 0 held by the person, bit 1 paused by the person,
          bit 2 document kept (reprint possible), bit 3 the printer needs
          attention (+184), bit 4 submitted through PDriver (PDF with page
          count), bit 5 RISC OS file to be printed by a program (+52)
    +12   owner's user id
    +16   pages in the document (0 unknown)
    +20   pages done (sheets as the back end reports them)
    +24   copies
    +28   document size in bytes (saturates at &FFFFFFFF)
    +32   submitted, 5-byte RISC OS time (+37..39 zero)
    +40   finished, 5-byte RISC OS time, or zero
    +48   format: 0 PDF, 1 PostScript, 2 PCL, 3 raw (sent as is),
          4 text, 5 RISC OS file for a program
    +52   file type (format 5), else &FFFFFFFF
    +56   printer name, 32 bytes
    +88   title, 96 bytes
    +184  state reason, 72 bytes: IPP keyword or the back end's error
          text ("media-empty", "Printer not responding")

Printer record, 256 bytes (ps_printer_t), from EnumeratePrinters:

    +0    flags: bit 0 the default, bit 1 found but not added (offered
          on the Printers page), bit 2 accepting jobs, bit 3 colour,
          bit 4 two-sided, bit 5 has ink levels, bit 6 no back end
          registered for its URI scheme at present, bit 7 paused (Control 7)
    +4    state, IPP printer-state: 3 idle, 4 processing, 5 stopped
    +8    jobs queued (pending, held, processing, stopped)
    +12   back end handle, or 0
    +16   name, 32 bytes (unique; what PrintJob:<name> and the SWIs use)
    +48   make and model, 64 bytes
    +112  device URI, 112 bytes (ipp://, ipps://, usb-ipp://, socket://,
          lpd://, pdumper:<number>:<device>, pdf:<directory>)
    +224  state reason, 32 bytes (IPP keyword)

### 3.5 Options text

Lines "key=value", LF or CR separated, keys and values IPP's own (RFC 8011,
PWG 5100.12 and the PWG media names of PWG 5101.1), so that IPP printers
take them as they are and every other back end has one vocabulary:

    copies=2
    media=iso_a4_210x297mm            (PWG self-describing media name)
    media-source=tray-1
    media-type=stationery
    sides=one-sided | two-sided-long-edge | two-sided-short-edge
    print-color-mode=color | monochrome
    print-quality=3 | 4 | 5           (draft, normal, high)
    multiple-document-handling=separate-documents-collated-copies |
                                separate-documents-uncollated-copies
    page-ranges=1-3,7
    number-up=1 | 2 | 4 | 6 | 9 | 16
    orientation-requested=3 | 4        (portrait, landscape)
    print-scaling=auto | fit | fill | none
    job-hold-until=no-hold | indefinite
    booklet=true                       (ours; not IPP)
    output-bin=face-down

Who applies them: page-ranges, number-up, booklet and print-scaling are
applied when the PDF is written if the job came through PDriver
(PDriverPDF reads the job's options at PDriver_EndJob, so the PDF is
already imposed and the back end gets those keys removed).  For a PDF
from elsewhere (libcups, Submit) they pass to the back end, which
gives them to an IPP printer or applies them when it renders (tprint2).
copies, sides, media, colour, quality, tray and collation always go to
the back end.

### 3.6 Printers

PrintSpool_EnumeratePrinters (&82745)
     R0 flags: bit 0 include found-but-not-added
     R1 -> buffer, R2 size, R3 0 or the value returned
     -> R3 next (-1 no more), R4 records written (3.4)

PrintSpool_PrinterAttributes (&82746)
     R0 flags: bit 0 the printer's saved defaults (what the Printers page
               set) instead of what the printer supports
     R1 -> printer name (or URI of a found printer)
     R2 -> buffer, R3 size -> the text, R4 its length
   Text lines "key=value" as 3.5, the values the printer supports as a
   comma list, from the back end's last PrinterStatus:
     media-supported=iso_a4_210x297mm,na_letter_8.5x11in
     media-default=iso_a4_210x297mm
     media-source-supported=auto,tray-1,manual
     sides-supported=one-sided,two-sided-long-edge,two-sided-short-edge
     print-color-mode-supported=color,monochrome
     print-quality-supported=3,4,5
     copies-supported=1-99
     number-up-supported=1,2,4,6,9,16
     document-format-supported=application/pdf,image/pwg-raster
     printer-state=3
     printer-state-reasons=none
     marker-names=Black,Cyan,Magenta,Yellow
     marker-colors=#000000,#00FFFF,#FF00FF,#FFFF00
     marker-levels=80,45,60,10
     marker-low-levels=15,15,15,15
     printer-make-and-model=HP OfficeJet 8010
     printer-location=Office
     media-ready=iso_a4_210x297mm
   A back end may add keys of its own; the Printers page shows what it
   knows and ignores the rest.

PrintSpool_SetPrinter (&82747)
     R0 reason
       0 add       R1 -> name, R2 -> URI, R3 -> make and model or 0,
                   R4 -> defaults text or 0
       1 remove    R1 -> name (its pending jobs are cancelled)
       2 default   R1 -> name: the machine's default (admin) 
       3 defaults  R1 -> name, R2 -> defaults text (admin: the printer's;
                   the person's own defaults go in Choices, 2)
       4 current   R1 -> name: the person's current printer for printer:
                   (per user; 0 back to the default)
       5 rename    R1 -> name, R2 -> new name
       6 read current  -> R1 -> current printer name (read only)
       7 test page R1 -> name: a test page job (PrintSpool's own PDF)
   0, 1, 2, 3 and 5 are for administrators (Not allowed otherwise).

PrintSpool_Watch (&82748)
     R0 0, R1 a Wimp task handle (or 0 for a module) -> R0 the address of
     a word PrintSpool sets non-zero (and posts Pollword_NonZero to the
     task) whenever anything EnumerateJobs, EnumeratePrinters or
     PrinterAttributes give changes.  The reader zeroes it, then reads.
     R0 1, R1 the handle: no longer.  At most 8 watchers.
     A module back end does not need this: it has its own word (3.7).

### 3.7 Back ends

A back end is a module.  It registers the URI schemes it serves, takes
jobs when PrintSpool has one for a printer of those schemes, and reports
what it finds and how printers are.  It does its work in a thread of its
own; PrintSpool never calls into it.

PrintSpool_RegisterBackend (&82749)
     R0 flags: bit 0 discovers printers (it will call PrinterFound)
     R1 -> name ("IPP", "Socket", "LPR", "PDumper", "PDF")
     R2 -> schemes, comma separated ("ipp,ipps,usb-ipp")
     R3 -> document formats it takes, comma separated MIME types in order
           of preference ("application/pdf,image/pwg-raster")
     -> R0 back end handle, R1 the address of its work word
   PrintSpool sets the work word non-zero (OS_Futex wake on it) when a job
   becomes ready for one of its printers, or a job it holds is cancelled
   or paused.  The back end's thread waits with OS_Futex on the word
   while it is zero, zeroes it, then calls NextJob until none.
   A back end that starts before PrintSpool registers when
   Service_PrintSpoolStarting comes.  The same name again replaces the
   old registration.

PrintSpool_DeregisterBackend (&8274A)
     R0 handle.  Its processing jobs go back to pending (held if pages were
     done); its printers show "no back end" (flag bit 6).

PrintSpool_NextJob (&8274B)
     R0 handle, R1 -> buffer, R2 size
     -> R0 job id, or 0 if none is ready;
        the buffer: the job record (3.4) at 0, then at 256 the printer's
        URI, then the document's path, then the options text, each NUL
        terminated; R3 offset of the path, R4 offset of the options.
   The job is now processing (state 5) and belongs to the back end until
   JobDone.  The options are the job's merged over the printer's saved
   defaults, with the keys PDriver already applied removed.  The back end
   reads the document file itself; it must not change or delete it.
   A document of format 5 (RISC OS file) is never given to a back end:
   !Printers turns it into a PDF first.

PrintSpool_JobProgress (&8274C)
     R0 handle, R1 job id, R2 pages done, R3 -> state reason keyword or 0
     (e.g. "media-empty" while the printer waits for paper)
     -> error Job cancelled (&82743) if the person cancelled: stop and
        call JobDone.  If the job is paused, R0 out is 1: finish the
        current page, then call JobDone with flag bit 0 (requeue).

PrintSpool_JobDone (&8274D)
     R0 handle, R1 job id, R2 -> error block or 0,
     R3 flags: bit 0 requeue (the printer is busy, off or paused: the
     job goes back to pending and is offered again after 30 s, or when
     the back end sets PrinterStatus printer-state=3)
   No error: completed (9).  An error: aborted (8), the text kept as the
   state reason; the document is kept for reprint.

PrintSpool_PrinterFound (&8274E)
     R0 handle, R1 flags (bit 0 lost: it has gone away),
     R2 -> URI, R3 -> suggested name, R4 -> make and model,
     R5 -> attributes text (3.6) or 0
   A found printer the machine has not added is listed (printer flag bit
   1) for the Printers page to offer.  Driverless IPP printers found on
   the network or USB may be used without adding: the first job to one
   adds it (as macOS and CUPS do).

PrintSpool_PrinterStatus (&8274F)
     R0 handle, R1 -> URI, R2 -> attributes text (3.6): the keys given
     replace those kept.  printer-state, printer-state-reasons and the
     marker keys drive the queue window, the Printers page and the
     notifications (marker level at or below its low level:
     marker-supply-low; media-empty, media-jam, door-open, offline).
   Back ends poll the printers they serve while a job is queued or the
   Printers page is open (it watches), and every 10 minutes otherwise.

PrintSpool_SelfTest (&82750)
     Checks that run twice (self-tests-run-twice): the spool directory,
     a job through PrintJob: into a test back end and out, and the record
     sizes.  R0 out the number of failures.

### 3.8 The built-in back end

PrintSpool itself serves the scheme pdf: (Print to PDF) so the chain can
be proved without tprint2: a job to a printer whose URI is pdf:<directory>
is copied to <directory>.<title>/pdf (type &ADF) and completes.  tprint2's
"Print to PDF" back end may replace it (same scheme, registering takes it
over) with the save-as box.


## 4. PDriver in C (P1)

One module, PDriver, title as 5.30's, chunk &80140 as 5.30's: the sharer
(DeclareDriver, RemoveDriver, SelectDriver, EnumerateDrivers, MiscOp
dispatch, SetDriver; Service_PDriverStarting, Service_PDriverChanged,
Service_PDriverGetMessages, Service_Print) and the one driver behind it,
"PDF", printer type 21 (PDriverType_PDF; 5.30 uses 0 to 20 and 99;
ours, final, Doc.Plans.Allocations).  PDriver_Info reports 600 dpi,
colour, filled shapes, thick lines, overwriting, transformed sprites and
fonts, DrawPage flags, arbitrary transforms, DeclareFont, MiscOp and
SetDriver; not screen dumps (by the old PDumpers' route only) or
InsertIllustration (PDriver_SelectIllustration works).

A job is the file handle given to SelectJob, as 5.30's.  While a job is
selected and its thread is the one drawing, the PDF driver records what
reaches it:

  - Draw_Fill, Draw_Stroke, Draw_ProcessPath (DrawV, the Draw module now
    goes along it as 5.30's does);
  - OS_SpriteOp plotting (SpriteV), as images; JPEG_PlotScaled and
    JPEG_PlotTransformed (PDriver_JPEGSWI);
  - Font_Paint and the font SWIs (PDriver_FontSWI, which the Font
    Manager calls while Service_Print says a driver is active, as 5.30's),
    as PDF text in the font's own outlines (Type 3 glyphs from Font
    Manager outlines, so every RISC OS font prints and is searchable
    through ToUnicode);
  - ColourTrans_SetGCOL and friends (ColourV), the colour in force;
  - VDU 4/5 text, VDU 24 graphics window, OS_Plot rectangles, lines,
    triangles, circles and ellipses (WrchV/VduV).

Interception is per thread: only the thread that selected the job is
redirected (5.30 redirected the whole machine; here other tasks keep
drawing on the screen while one prints).  DrawPage/GetRectangle give each
page as one rectangle; at EndJob the recorded pages are written as PDF
1.7 (compressed content streams, embedded Type 3 fonts, images as Flate
or DCT) through the job's handle, with the job's options applied (3.5).
AbortJob/CancelJob discard.

### 4.1 What the other modules do for it (built 05/12)

- Font Manager: while Service_Print says a driver is on (R2 non-zero) and
  no Wimp error box is open (Service_WimpReportError), Font_Paint and
  Font_Caret go to PDriver_FontSWI first, R8 the SWI's offset.  Ours: the
  driver gives R8 0 back if it took the call, and leaves it alone if this
  thread is not printing, so the Font Manager paints as usual.  Its
  Font_SwitchOutputToBuffer is kept to the thread that switched it, so
  the driver's own painting into a buffer never takes another task's
  text off the screen.
- ColourTrans: SetGCOL and SetOppGCOL go along ColourV (R8 the reason,
  5.30's numbers) while a driver is on; a claimant that answers sets R8
  to -1.  The rest of ColourTrans is not routed (the PDF driver needs only
  the RGB the program asked for).
- SpriteExtend: JPEG_PDriverIntercept (5.30's) is honoured; the four JPEG
  plots go to PDriver_JPEGSWI first, R8 the offset, R8 0 back if taken.
- Draw: its SWIs already go along DrawV (5.30's).
- The VDU: OS_Plot, OS_SetColour and OS_SpriteOp along VduV, the bytes
  along WrchV (both the kernel's already).

### 4.2 PDumpers

PDumpers register as 5.30's do, PDriver_MiscOpForDriver with R8 7 (DP),
R0 &80000000 (R1 number, R2 version, R3 workspace, R4 branch code, R5
reasons, R6 strip types) and &80000001 to go.  PDriver keeps the list; a
back end reads it with PDriver_MiscOpForDriver R8 21 (PDF), R0 &80000100,
R1 an index from 0 -> R1 the next index (-1: no more), R2 number, R3
workspace, R4 branch code, R5 reasons, R6 strips, R7 version (tprint2's
PDumper back end, P4).

### 4.3 printer:

PrintSpool sets Printer$Path to "PrintJob:" and Printer$ to "PDF" as it
starts.  A program that opens printer: and gives the handle to
PDriver_SelectJob makes a PDF job in the queue when it closes the file;
PDriver_EndJob tells the spool the copies and page count first
(SetJobOptions on the handle: "copies=N", "pdriver-pages=N").

### 4.4 Older printers (P4, built 05/12, tprintold0512)

5.30 printer definitions and PDumpers drive printers that have no IPP. All
of 5.30's own interfaces are kept, so the printer definitions and PDumpers
are used as they are:
- `c/prdefs` is the &FC6 reader;
- `pdumper:` is the NetPrinters back end;
- PDumperSupport is in C;
- Translator_Call32 runs the 32-bit PDumper;
- `c/usblp` is the USB printer class link;
- Configure has "Add an older printer...".

The details are in Doc.PRM.3-Desktop.07-Printing, "Older printers".

Licence:
- 5.30's PDumpers, PDumperSupport, PrinterManager (with the palettes) and
  !PrintDefs are Apache 2.0 (the ROOL sources' headers).
- The palettes are in the tree with a NOTICE.
- The PDumper binaries ship (Andy, 05/12: "ship them of course - we need
  this backwards compatibility"). They are not in the tree: `Tools.mkboot`
  copies 5.30's seven (CX, CX2, DM, E2, IW, LJ, PCL) unchanged from
  `HardDisc4.5.30.zip` into `!Boot.Resources.!PrintDefs.PDumpers` and
  checks each against its SHA-256. The Apache 2.0 `LICENSE` and a `NOTICE`
  (`Sources.SystemRes.DesktopBoot.PDumpers`) go beside them. They are
  loaded through the translator when a printer needs one.

Proven (05/12):
- On the build computer, `pdhost` runs all seven of 5.30's PDumpers (the
  copies !Boot ships among them), for eight printers. The PCL, ESC/P and
  ESC/P2 output is decoded and is well-formed, at the definition's
  resolution and the paper's size. Canon BJ (CX, CX2) and ImageWriter (IW)
  output is produced but not decoded.
- In RPCEmu, 5.30's own PDriverDP, given the same configuration, writes
  the same PCL prologue and epilogue byte for byte. The ESC/P has the
  same framing and extent, and the shapes are in the same places within
  1 dot.

Still to do:
- Strip type 3 (multi-pass): not reached with 5.30's PDumpers, which offer
  the single-pass type 5 when 32bpp sprites exist.
- Proof on a real printer: no USB or parallel printer is at the boards on
  05/12.

## 5. The print dialogue (P5)

Built 05/12 in !Printers (Sources.Desktop.Printers c.printers, c.qlayout;
mock-up Theme-screens/0512/tprint1/mockup-printing-paper.png), on the
Network page's c.uikit and c.uipage so it is the same family as the
Printers page.  It opens for a file dropped on the printer icon, for a
program's PrintSave that bounces (a program that cannot print the file
itself, as Edit: the document comes by DataSaveAck and DataLoad), and for
"!Printers -print <file>".  PDF and PostScript go to the queue as they
are, without it.

- The preview: the page drawn into a sprite at 45 dpi (four OS units a
  pixel, 32 bits) with output switched to it, then plotted scaled into the
  frame by the window's redraw (the dialogue is not auto-redraw); < and >
  go through the pages.  The same routine (doc_draw) draws the print, so
  the preview is what prints.
- Printer (from PrintSpool, the person's current one first), copies, all
  pages or a range, paper (A4, Letter: PDriver_SetPageSize, and media=),
  two-sided, colour, 1, 2 or 4 pages to a sheet, Save as PDF (the pdf:
  printer).
- Printing: PrintJob:<printer> opened, PrintSpool_SetJobOptions on the
  handle (copies, sides, print-color-mode, media, number-up), then
  PDriver as any program: each page one rectangle; two to a sheet are
  turned a quarter and shrunk by 1/root 2, four at half size, which is
  5.30's GiveRectangle doing N-up.

For other 64-bit programs: c.printers' document and dialogue code is the
library to lift into CLib's RISC OS layer (h.printdialog, a render
callback in place of doc_draw); not done tonight.

## 6. Changes to this interface

05/12 (tprint1): SetJobOptions on a handle open on PrintJob: returns R0 0
(the job is made when the file is closed, and takes the options then).
The key "pdriver-pages" is PDriver's own (sets the page count and job
flag bit 4) and is never given to a back end.


## 7. GTK programs (06/12, tprint0612)

GTK's print dialogue lists PrintSpool's printers and prints to them.  The
smallest correct way, chosen over the two Printing-Network.md 3 named:

- Not GTK's own CUPS backend.  It makes CUPS's HTTP requests itself
  (httpPost, httpUpdate, ippRead and ippWrite on a connection), which would
  mean a CUPS server: an IPP endpoint on 127.0.0.1:631 answering CUPS's
  own operations, always running.  More code, and a second way into the
  queue.
- A print backend of ours, `riscos` (recipes/gtk3-printbackends,
  files/gtkprintbackendriscos.c), loaded by GTK as its backends always are:
  a module, `lib/gtk-3.0/3.0.0/printbackends/libprintbackend-riscos.so`.
  Its printers are libcups's cupsGetDests (PrintSpool_EnumeratePrinters
  underneath: name, model, location, state, default); GTK draws the job as
  PDF with cairo; the backend hands the file to cupsPrintFile
  (PrintSpool_Submit), with copies, sides and print-color-mode.  GTK does
  page ranges, order, scaling and pages to a sheet itself.  The dialogue
  shows Two-sided and Colour on its Page Setup tab.
- GTK's stock `file` backend (Print to File: PDF, PostScript, SVG) is
  built beside it from GTK's own source, unchanged.
- Which backends GTK loads is its setting gtk-print-backends.  !UnixGUI's
  launcher writes `file,riscos` into the settings.ini it makes for every
  start (XDG_CONFIG_HOME, which wins over any other), and puts
  !UnixGUI.lib.gtk-3.0 on GTK_PATH beside GTK's own /usr/lib/gtk-3.0.
  (A line in the theme's settings.ini was not enough: the launcher
  replaces XDG_CONFIG_DIRS and copies that file only when it is newer.)
- libcups.so.2 must be recipes/libcups's (on PrintSpool), in !Unix.lib.
  The libcups.so.2 that mkdebapp put in !LibreOffice.lib on the cards is
  the old compatibility stub (24 names, no printers).
- Debian programs made by mkdebapp (Mousepad) preload libdebstubs.so,
  which still exports the compatibility stubs' cupsGetDests, cupsPrintFile2,
  ippErrorString and the rest: preloaded names win.  So the backend binds
  libcups with dlopen("libcups.so.2") and dlsym on that handle (beside its
  own directory if not on the library path), and libcups is built with
  -fno-semantic-interposition, so its calls to its own names (cupsPrintFile
  to cupsPrintFile2) stay its own (no PLT calls to its exported names left).
- The backend announces each printer (printer-added, then
  printer-list-changed): GTK's get_printer_list collects its answer before
  it asks the backend, so printers only added to the table never show.
  printer_get_options is first called with no settings.
- Proved on the Pinebook 06/12: Mousepad's Print dialogue lists Print to
  File, PDF (default, Ready) and StoragePR4 (Ready), with Two-sided and
  Colour; Print sent "Mousepad job #1" through the riscos backend to
  PrintSpool, job 16, saved by the PDF printer as a 1-page A4 cairo PDF.
  PrintSpool counted it as 0 pages (cairo 1.18 puts its page objects in
  compressed object streams, which pdf_pages does not look inside).

What it reaches: every GTK 3 program on the shared libgtk-3.so.0 (the
ports built link=shared, and Debian's GTK programs).  A statically linked
GTK program (Inkscape, Audacity, Lite XL) cannot load a module and has no
printers until it is shared (shared-libs-for-apps: the 32 MB limit).

## 8. Real printers (06/12, tprint0612)

The LAN's printer, StoragePR4, is a CUPS raw queue on the NAS (CUPS
2.1.3, make-and-model "Local Raw Printer") in front of an HP LaserJet
M14-M17 on USB.  A raw queue lists PDF and everything CUPS knows but passes
the bytes as they are; the printer takes PCLmS, URF and PWG (HP's data
sheet; hplip drives it as Hbpl1/PCLm), not PDF.  So NetPrinters sends a
raw queue PWG raster, 8-bit grey at 600 dpi, unless the printer's
defaults say otherwise (c.jobs; *NetPrinters Add ... -Raster says the
same).  A page with no media named is called by its size (A4 within 2
points: iso_a4_210x297mm) in the PWG header.

Proved: on the build computer, PDriver PDFs from the board through
NetPrinters' converter at 600 dpi, read back by our own decoder and by
cups-filters' pwgtoraster; on the Pi, the same job to an ippeveprinter on
the build computer, the received raster decoded and looked at; then one
page each to StoragePR4 (8.1).

Fixed on the way: printer: as a file.  FileSwitch reads a written file's
catalogue entry to stamp it as it closes, and *Copy sets the type after;
PrintSpool said "nothing there", so every print from Draw ended in
"'$.Default' not found" and *Copy x printer: failed.  PrintSpool now says a
name is a file while it is open and for 5 seconds after (never otherwise:
05/12 showed that stops the boot).  VDU 5 text in PDriver's PDF was an
unembedded Courier that a raster printer never drew: each character is now
the system font's own glyph as rectangles, with the Courier kept invisible
for searching.

### 8.1 Pages printed

1. 06/12 18:18, the Pi: test1 (text) through !Printers' dialogue, native.
2. the Pinebook: test2 (a Draw file) from 5.30's !Draw through the
   translator.
