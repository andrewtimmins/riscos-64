# Printing in RISC OS 5.30: the facts

05/12/2026 (tprint1).  What 5.30's printing is, from its source in
/projects/riscos-64/RiscOS/Sources/Printing and the reference hard disc
(Reference/HardDisc4-5.30), written in our words.  The published interface
listed here is the contract RiscOS-64 keeps (Doc.Plans.Printing 1); the
insides described are what we replace.

Source read: Modules.PDriver (the sharer, s.PDriver, hdr.PDriver),
Modules.PDModules (s.Core.*, s.PDriverDP.*, s.PDriverPS.*: one source,
two drivers), Modules.PDumperSpt, PDumpers.* (hdr.PDumper, Generic.s.*,
PDumperLJ), PrinterManager (the BASIC !Printers, Doc.*), PrintDefs,
Programmer.HdrSrc hdr.Services, hdr.Messages, hdr.SWIs, hdr.PDriverReg,
hdr.PDumperReg, and the clients: Apps.Draw c.DrawPrint and c.Draw,
Lib.RISC_OSLib rlib c.txtedit (Edit) and c.print.


## 1. The pieces

- **PDriver** (the "sharer", SWI chunk &80140, 30 SWIs).  It owns the SWI
  names and forwards every call to the selected printer driver.  Drivers
  register with PDriver_DeclareDriver (+22: R0 entry, R1 R12 value, R2
  printer type), go with RemoveDriver (+23, R0 type), and one is chosen
  with SelectDriver (+24, R0 type, -1 to read; Service_PDriverChanged &7F
  is issued after a change).  EnumerateDrivers (+25), MiscOpForDriver
  (+27, R8 the type) reach a driver that is not selected; SetDriver (+28)
  is configuration for the selected one.  When it starts, it issues
  Service_PDriverStarting (&65) from a callback so drivers declare
  themselves; Service_PDriverGetMessages (&78) hands drivers the shared
  Messages file.
- **PDriverDP, PDriverPS** (and LJ, DM etc. in older releases): one
  assembler source, PDModules, built per back end.  The Core part is
  device independent (jobs, rectangles, interception, fonts, colours,
  VDU 5 text, sprites, JPEGs), the rest device specific.  PS writes
  PostScript; DP renders each page in strips into a sprite and passes the
  strips to a PDumper.
- **PDumperSupport** (SWI chunk &41B00: Info, Claim, Free, Find, StartJob,
  TidyJob, SetColour, PrepareStrip, LookupError, CopyFilename): halftoning,
  error diffusion and calibration shared by the PDumpers.
- **PDumpers** (PDumperLJ, DM, IW, 24, E2, CX, SP, PCL, ...): small modules
  that turn strips into printer codes.  Each registers with PDriverDP by
  PDriver_MiscOpForDriver with R8 = 7 (DP) and reason &80000000
  (PDumperMiscOp_AddPDumper; &80000001 removes) from its initialisation
  and on Service_PDumperStarting (&66); PDriverDP issues
  Service_PDumperDying (&67) when it goes.  PDriverDP calls a PDumper's
  branch table with R11 the reason: 0 SetDriver, 1 OutputDump, 2
  ColourSet, 3 StartPage, 4 EndPage, 5 StartJob, 6 AbortJob, 7 MiscOp,
  8 Command.  Strip types: 0 mono, 1 grey, 2 256 colour, 3 multipass 24-bit,
  4 16-bit, 5 24-bit.  PDumper numbers are allocated in hdr.PDumperReg
  (0 SP to 27 URF; 26 is IPP).
- **!Printers** (PrinterManager, BASIC with an assembler Code file): the
  icon bar application.  It holds the installed printers, each a printer
  definition file plus connection (parallel, serial, network, file,
  USB), picks and configures the driver for the printer in use, keeps a
  queue, and prints text itself.  Its back ends (dp, lj, ps directories)
  are per driver class and called with reason codes -1 to -n (Doc.
  Technical).
- **Printer definition files** (type &FC6, often squashed), in
  !Boot.Resources.!PrintDefs.Printers.<maker>: text describing one
  printer model for one driver class (which PDumper, resolutions, paper,
  codes for text printing).
- **Printer types** (hdr.PDriverReg): 0 PostScript, 1 DM, 2 LJ, 3 IX,
  4 FX, 5 LZ, 6 LB, 7 DP, 8 JP, 9 DJ, 10-19 Computer Concepts'
  drivers, 20 AF, 99 JX/PJ.  PDriver_Info R0 bits 16-31.


## 2. The printing SWIs (chunk &80140)

  +0  Info          -> R0 type<<16 + version*100, R1/R2 resolution (dpi),
                       R3 features, R4 -> name, R5/R6 halftone resolution,
                       R7 configured printer number.  Features: bit 0
                       colour, 1 limited colour, 2 discrete colours, 8 no
                       filled shapes, 9 no thick lines, 10 no overwriting,
                       11 transformed sprites, 12 transformed fonts, 13
                       DrawPage flags, 24 ScreenDump, 25 arbitrary
                       transforms, 26 InsertIllustration, 27 MiscOp, 28
                       SetDriver, 29 DeclareFont.  A selected job reports
                       the values it started with.
  +1  SetInfo       R1/R2 resolution, R3 bit 0 colour, R4 name, R5/R6,
                       R7: for jobs started afterwards.
  +2  CheckFeatures R0 mask, R1 value: error unless (features AND mask)
                       = (value AND mask), allowing a better feature.
  +3  PageSize      -> R1/R2 paper size, R3-R6 printable area left,
                       bottom, right, top; 1/72000 inch.
  +4  SetPageSize   the same in.
  +5  SelectJob     R0 file handle (0: none), R1 title -> R0 the old one.
                       A job is the open file its output goes to; a known
                       handle resumes that job.  Selecting starts the
                       interception of drawing.  PDriver$For and
                       PDriver$Address may be used for cover pages.
  +6  CurrentJob    -> R0 handle or 0.
  +7  FontSWI       called by the Font Manager (below).
  +8  EndJob        R0 handle: finish normally (trailers written).
  +9  AbortJob      R0 handle: finish abnormally, no more output.
  +10 Reset         abort every job.
  +11 GiveRectangle R0 id, R1 -> rectangle (OS units, x0 y0 x1 y1),
                       R2 -> matrix (16.16: a b c d with x' = x a + y c,
                       y' = x b + y d), R3 -> position of the rectangle's
                       bottom left on the page (1/72000 inch), R4
                       background &BBGGRRxx.  Several per page (2-up);
                       later ones overwrite earlier ones.
  +12 DrawPage      R0 copies (bits 0-23), bit 24 the application can
                       take a pre-scan pass; R1 -> 4-word block; R2 page
                       sequence number or 0; R3 -> page label or 0
                       -> R0 0 when nothing more to plot, else copies left
                       (bit 24: a counting pass); [R1] the rectangle to
                       draw, R2 its id.
  +13 GetRectangle  R1 -> block -> as DrawPage.  Each rectangle handed out
                       starts with a VDU 26-like state: graphics window
                       the rectangle, origin and cursors at 0,0, default
                       dot pattern, no sprite, the rectangle cleared to
                       its background, VDU 5 text reset.
  +14 CancelJob     R0 handle: later output fails "Print job cancelled".
  +15 ScreenDump    R0 handle.
  +16 EnumerateJobs R0 0 or previous -> R0 next or 0.
  +17 SetPrinter    reserved (MiscOp reasons for DP: register PDumpers).
  +18 CancelJobWithError  R0 handle, R1 error.
  +19 SelectIllustration  as SelectJob, but the job must have exactly one
                       page (PS writes EPS).
  +20 InsertIllustration  R0 handle of an illustration, R1 -> Draw path
                       clip, R2-R7 corners.
  +21 DeclareFont   R0 font handle or 0, R1 name if R0 is 0, R2 flags
                       (bit 0 don't download, bit 1 kerned).  Only with a
                       job selected, before its first DrawPage.  R0 0 and
                       R1 0 ends the list.
  +22..+28 the sharer's (section 1); +26 MiscOp: 0 AddFont (R1 RISC OS
                       name, R2 the printer's name for it, R3 flags, R4
                       bit 0 replace), 1 RemoveFonts, 2 ListFonts; bit 31
                       set: driver specific.  On a job when one is
                       selected, else the global list copied into each new
                       job.
  +29 JPEGSWI       called by the JPEG SWIs (SpriteExtend) while printing.


## 3. How drawing reaches the driver

While a job is selected and drawing is to the screen (not to a sprite),
5.30's driver intercepts the machine's whole graphics system:

- WrchV: every VDU character (VDU 5 text, VDU 24, 25, 29 and the rest);
  the driver keeps its own VDU state (graphics window, origin, colours,
  cursors) and turns plots into device output.
- ColourV: ColourTrans's colour selection.
- DrawV: Draw_Fill, Draw_Stroke and the rest; the Draw module's SWIs go
  along DrawV.
- SpriteV: OS_SpriteOp plots.
- ByteV: the OS_Bytes that read the VDU state (so applications see the
  printer's).
- The Font Manager is told by Service_Print (&41, R2 0 off / -1 on) that
  a driver is active, and then passes Font_Paint and friends to
  PDriver_FontSWI.  It stops doing so while the Wimp reports an error
  (Service_WimpReportError), as the driver itself stops intercepting
  then.
- SpriteExtend's JPEG_PlotScaled and JPEG_PlotTransformed go to
  PDriver_JPEGSWI.

Everything is global: the machine is cooperative, and an application
prints without calling Wimp_Poll ("Wimp_Poll must NOT be called", Doc.
PrintXfer).

The page loop an application runs:

    open "printer:" (or a file) for output -> handle
    PDriver_SelectJob(handle, title)
    PDriver_DeclareFont(...)*, PDriver_DeclareFont(0, 0, 0)
    for each page:
      PDriver_GiveRectangle(id, rect, matrix, position, background)+
      more = PDriver_DrawPage(copies, box, page, label)
      while more: draw the part in box (OS units, the application's own
                  coordinates); more = PDriver_GetRectangle(box)
    PDriver_EndJob(handle) (or AbortJob on an error)
    PDriver_SelectJob(previous)
    close the file

The mapping of a point of the rectangle to the page: page position plus
the matrix applied to (point - rectangle's bottom left), with OS units
taken as 1/180 inch (400 units of 1/72000 inch).


## 4. The printer manager protocol (Wimp messages from &80140)

  &80140 PrintFile, &80141 WillPrint, &80142 PrintSave, &80143 PrintInit,
  &80144 PrintError (was PrintBusy), &80145 PrintTypeOdd, &80146
  PrintTypeKnown, &80147 SetPrinter, &80148 PrintInit2, &80149-&8014B
  unused, &8014C on PostScript queries (!FontPrint), JobAborted.

1. An application broadcasts PrintSave (recorded, a DataSave block) when
   the person chooses Print, or the person drops a file on !Printers
   (DataSave).
2. !Printers answers PrintError (+20 number, +24 text; a size of 20 means
   an old busy manager) or broadcasts PrintFile.  If the PrintSave
   bounces there is no manager: a graphics-printing application prints
   anyway; a text one complains.
3. The application ignores PrintFile (normal), or answers WillPrint and
   prints itself at once (old, jumps the queue), or converts the file into
   <Printer$Temp> and answers DataLoad.
4. !Printers sends PrintTypeOdd to the sender (the printer is free: print
   it yourself now) or DataSaveAck (it will queue a copy).
5. After PrintTypeOdd the application answers PrintTypeKnown and prints,
   or ignores it and gets a DataSaveAck.
6. After DataSaveAck it saves to the given name and sends DataLoad;
   !Printers queues it and answers DataLoadAck.
7. When a queued file reaches the front, !Printers broadcasts PrintTypeOdd
   (+40 type, +44 name); if nobody answers it runs "@PrintType_XXX name"
   by Wimp_StartTask.  It prints text, Obey and command files itself.
8. SetPrinter is broadcast when the printer or its settings change;
   applications reread PageSize (Draw recaches its page limits).

Edit (rlib c.txtedit) prints only by this protocol: PrintSave, then
saves the text to the DataSaveAck name; !Printers prints it.  Draw (c.
DrawPrint) opens <Draw$PrintFile> (default "printer:") with OS_Find &8F
and prints through the PDriver SWIs itself; it answers PrintTypeOdd for
Draw files.


## 5. System variables

- Printer$Path: "printer:" — a code variable set by !Printers' SetPrint
  that yields PrinterType$<n> for the stream OS_Byte 5 selects (n: 0 sink,
  1 parallel, 2 serial, 3 user, 4 network, 5 file, 9 remote/IP, 10 USB).
  PrinterType$n holds the destination (e.g. "parallel:", "netprint:",
  a file name).
- Printer$: the selected printer's driver class name.
- Printer$Temp: the scrap file applications save into for !Printers.
- Printers$Dir, Printers$Path, Printers$ChoicesRW: !Printers' own.
- PDriver$Dir, PDriver$DirSuffix, PDumper$DirSuffix: where drivers and
  dumpers are loaded from.
- PDriver$For, PDriver$Address: cover-page text.
- PS only: PDriver$PSprologue, PSextra, PSepilogue, PSPaper, PSFeed,
  PSForceKerning.  Text printing: PDriver$TextChars, PDriver$TextPage.


## 6. Service calls

  &41 Service_Print            a driver turning interception on/off
  &65 Service_PDriverStarting  the sharer started: declare
  &66 Service_PDumperStarting  PDriverDP started: PDumpers register
  &67 Service_PDumperDying     PDriverDP going
  &78 Service_PDriverGetMessages  the shared Messages
  &7F Service_PDriverChanged   SelectDriver changed the driver
  &14 Service_PrinterChar      (the kernel's printer buffer)


## 7. What 5.30 does not have

No queue that outlives !Printers or a reboot, no per-person queue, no
network discovery, no IPP (PDumperIPP and URF are allocated numbers
only), no PDF, no print preview, no Configure page for printers (they
are set up inside !Printers' own windows), no ink levels.
