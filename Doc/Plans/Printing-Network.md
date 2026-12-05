# Printing: network printers, other back ends, libcups and sharing

05/12/2026 (tprint2).  Phases P3, P4, P6 and P7 of Doc.Plans.Printing, built
against its section 3 (the PrintSpool interface, tprint1).  Everything here
is our own code, written from the published documents named in each file;
no CUPS, Ghostscript, Poppler or other GPL code.

## 1. NetPrinters (Sources.Networking.NetPrinters)

One SMP-safe module, title NetPrinters, SWI chunk &830C0 (Doc.Plans.
Allocations), in both ROMs after SMB.  Two workers (OS_Worker, no task):
"NetPrinters" (discovery and the IPP server) and "NetPrinters jobs" (jobs and
printer status), so a slow printer never holds up the server.

    c.mdns     DNS-SD (RFC 6762/6763): browses _ipp._tcp, _ipps._tcp,
               _pdl-datastream._tcp and _printer._tcp by legacy unicast (an
               ephemeral port; needs no share of 5353), every 2 minutes and
               on *NetPrinters Discover; answers for shared printers on 5353
               (_ipp._tcp, _universal._sub and _print._sub, TXT rp/ty/pdl/
               Color/Duplex/URF).  The SMB and NFS modules' c.mdns, made
               general; it moves to NetDiscovery (FileSharing step 4) with
               theirs.
    c.ipp      IPP/2.0 messages (RFC 8010): making, parsing (collections kept
               whole), dumping.
    c.http     IPP over HTTP/1.1: Content-Length or chunked bodies, 100
               Continue, chunked or closed answers.  ipps through AcornSSL.
    c.client   Get-Printer-Attributes (into np_caps_t), Validate-Job,
               Print-Job, Create-Job + Send-Document, Get-Jobs,
               Get-Job-Attributes, Cancel-Job; a busy printer is asked again
               for up to a minute.
    c.pdf      reading a PDF: objects by scanning (broken xref tolerated),
               object streams, page tree, Flate (zlib's inflate) and AHx with
               PNG predictors.  Fixed point only (modules have no FP).
    c.render   drawing a page: paths filled and stroked (dashes, round
               joins), anti-aliased, rectangle clips, Gray/RGB/CMYK/ICC/
               Indexed, images with soft and stencil masks, forms, Type 3
               text, and text in embedded TrueType/Type 1/CFF/CID fonts
               through FreeType's outline loaders (built into the module:
               ft/).  Not drawn (counted, logged): unembedded standard-14
               fonts, shadings, patterns (grey), JPEG images (grey box).
    c.raster   PWG raster (PWG 5102.4), Apple raster (URF), PCL 5 (1-bit,
               error diffused, PackBits), PostScript level 2 (image per
               page, RunLength + ASCII85).
    c.convert  PDF to any of those, page by page, in memory.
    c.direct   raw port 9100 and LPR (RFC 1179).
    c.server   the IPP server for shared printers (P7).
    c.topdf    PWG raster and Apple raster (as phones send) made PDF for
               PrintSpool: each page a deflated image.
    c.usbipp   IPP over USB (USB-IF IPP USB, class 7/1/4): interfaces found
               through USB_ControlRequest, HTTP on their bulk endpoints
               through USB_Transfer, usb-ipp://USB<n>/ipp/print, scanned
               at start and every 5 minutes.  Not yet proved on a printer.
    c.jobs     PrintSpool back ends and their worker.
    c.net      sockets, AcornSSL, the network worker.

PrintSpool back ends (Doc.Plans.Printing 3.7), registered at start and at
Service_PrintSpoolStarting:

    IPP     ipp, ipps,   PDF when the printer lists it, else PWG raster
            usb-ipp
                         (preferred) or Apple raster drawn here at 300 dpi;
                         job options (copies, media, sides, colour, hold)
                         passed when the printer supports them; the job
                         followed on the printer (JobProgress with its
                         reasons, cancel passed on) until done.  A
                         printer's own default "document-format=image/
                         pwg-raster" (or image/urf) sends raster whatever
                         it lists: a CUPS raw queue lists PDF but hands the
                         bytes to a printer that may take only raster
                         (*NetPrinters Add <name> <uri> -Raster).
    Socket  socket       PostScript, PCL and raw as they are; a PDF made
                         PostScript (PCL if the printer announces only PCL).
    LPR     lpd          the same through RFC 1179.

Discovery reports each printer found with PrinterFound and, for IPP, its
attributes (Doc.Plans.Printing 3.6 text: state, reasons, media, sides,
colour modes, copies, formats, marker names and levels).  Printers it has
served are polled every 10 minutes and after each job (PrinterStatus).

Notifications: Notify_Send (Doc.Plans.Notifications) when the Notify module
is there: out of paper, jam, door open, out of or low on ink/toner,
offline (once a change), and "Printed".  PrintSpool's own
Service_PrintSpoolChanged remains for anything else to take up.

*NetPrinters: Status, Discover, Found, Info <uri> (every attribute), Caps
<uri>, Validate <uri> [<type>], Print <uri> <file> [-Type <mime>]
[-Raster] [-Hold] [-TwoStep], Jobs <uri> [Completed], Cancel <uri> <id>,
Raw <host>[:<port>] <file>, LPR <host> <queue> <file>, Share <printer>
On|Off, Shares, Add <name> <uri> [<make>] [-Raster], Remove <name>, Submit
<file> <printer> [<options>], Log, SelfTest.  SWIs: NetPrinters_Found (&830C0: index ->
"instance\0uri\0make-and-model\0"), NetPrinters_Share (&830C1: 0 read, 1
set), NetPrinters_SelfTest (&830C2).

ipps: AcornSSL refuses a certificate it cannot verify (no prompt from a
module), and nearly every printer's is self-signed; an exception in
CertExcept makes it work.  Trust-on-first-use for printers is not done yet.

## 2. P7: sharing (c.server, File sharing page)

An administrator shares PrintSpool printers by name (*NetPrinters Share, or
the File sharing page's new "Printers" group: on, which printers, a note of
the printers there are).  The list is <Boot$ChoicesRW>.Printing.Shared.
While any is shared, NetPrinters listens on TCP 631 and answers mDNS for
"<printer> @ <machine>" (_ipp._tcp, _universal._sub for AirPrint).  The
server is IPP/2.0 with IPP Everywhere's required attributes (media-col-
default/ready included, so CUPS's own ipptool test passes): Get-Printer-
Attributes, Validate-Job, Print-Job, Create-Job + Send-Document, Get-Jobs,
Get-Job-Attributes, Cancel-Job.  It takes PDF; each document is saved under
<Boot$ChoicesRW>.Printing.Received and handed to PrintSpool_Submit (taken)
on that printer.  No log-on and no TLS yet: the page says it is open to the
local network.

## 3. P6: libcups (Sources.Ports.recipes.libcups)

libcups.so.2 under Debian's soname, on PrintSpool with no CUPS server (as
libpulse is on SoundStream).  Our own code from CUPS's published API.
Destinations from PrintSpool_EnumeratePrinters; cupsPrintFile(s) and the
Create-Job / StartDocument / WriteRequestData / FinishDocument flow (and the
Dest forms Chromium uses) to PrintSpool_Submit, with lp's options turned
into IPP's; Get-Jobs and Cancel-Job; the IPP message calls; cupsDoRequest
answering CUPS-Get-Printers, CUPS-Get-Default, Get-Printer-Attributes,
Print-Job, Get-Jobs and Cancel-Job locally; no PPDs (driverless, as CUPS
3).  Every name the old compat stub gave is still given.  LibreOffice
(cupsGetDests + cupsPrintFile), Chromium (the Dest calls) and Wine's
winspool (cupsGetDests, cupsPrintFile) need nothing else.

Not yet: GTK.  RiscOS-64's GTK 3 is built with no print backends (recipes/
gtk3), and Debian's GTK CUPS backend drives its own HTTP requests
(httpPost, httpUpdate, ippRead/ippWrite on a connection), which this
library does not have.  The way on: a PrintSpool print backend built into
our GTK (from its file backend), or those HTTP calls here against
NetPrinters' server on 127.0.0.1:631.  test/gtkprint, a GTK program using
GtkPrintOperation's export and cupsPrintFile, crashed on the board.

## 4. Not done tonight

  - IPP over USB (class 7/1/4, IPP USB): needs a USB class driver in our
    stack that gives a bidirectional byte pipe; the IPP code is ready to
    run over it (a transport beside c.net's).
  - The old-PDumper bridge: the page images are there (c.render); driving
    5.30's PDumper modules (PDumper_* and Service_PDumper*) through the
    translator is not written.
  - Print to PDF with a save box: PrintSpool's built-in pdf: back end
    (tprint1) does the copy; no save box yet.
  - TOFU for ipps certificates; unembedded standard-14 fonts (VDU 5 text
    from PDriver) in raster output.

## 5. How it was proved

Pi 3B+ (RMLoad, 05/12 02:30-02:35): self-test twice; mDNS found the
NAS's queue; Caps, Validate-Job, Jobs on it; PDF to ippeveprinter on the
host; tprint1's PDriver PDF and a Ghostscript PDF drawn as PWG raster on
the board byte for byte as on the host and taken by a raster-only printer.
With tprint1's PrintSpool loaded: the back ends registered at
Service_PrintSpoolStarting, the NAS offered as found; jobs through
PrintSpool to a raster-only and a PDF printer (drawn, sent, followed to
completed, "Printed" logged); PrintSpool's PDF printer shared: avahi-browse
on the host saw it with its TXT, ipptool's get-printer-attributes test
passed, the host printed to it and PrintSpool's pdf: back end saved the PDF.

Pinebook Pro (RMLoad, 05/12 04:22-04:29): the same: self-test twice,
discovery, Caps on the NAS, a job through PrintSpool drawn as PWG raster
and followed to completed, PrintSpool's PDF printer shared and printed to
from the host (lpstat -h listed it).  libcups's cupstest on the board
(from Sh): cupsGetDests listed PDF and EveRaster with their options,
cupsPrintFile and the Create-Job / StartDocument / WriteRequestData /
FinishDocument flow put jobs on PrintSpool, cupsDoRequest CUPS-Get-Printers
answered, lpr queued a job, cupsGetJobs listed them all.  The File sharing
page's Printers group drawn (Classic); its tick then read nothing (fixed:
NetPrinters_Share 2).  test/gtkprint (a GTK 3 program printing through
libcups) crashed (SIGSEGV) in this board's GTK before printing, with and
without the launcher's environment: GTK printing is not proved.

Host (test/run, every run): the self-test; two ippeveprinter printers (PDF
and raster-only): Get-Printer-Attributes, Validate-Job accepting PDF and
refusing it on the raster-only one, Print-Job, Create-Job + Send-Document
chunked, PWG and Apple raster accepted; every encoder read back byte for
byte (PWG/URF by a decoder, PCL decoded, PostScript rendered by
Ghostscript); the server against our client and CUPS's ipptool
get-printer-attributes.test, taking URF and PWG and handing on PDF; raw
9100 and LPR into test/lpd.py (bytes, control file, queue); the LAN's printer (a CUPS queue on the NAS,
StoragePR4: an HP LaserJet M14-M17 behind a raw queue) by Get-Printer-
Attributes and Validate-Job only.  c.render against pdftoppm on tprint1's
PDriver test.pdf and on Ghostscript and cairo PDFs with embedded fonts.
