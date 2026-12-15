# Volume 3: The desktop

This volume describes the RiscOS-64 desktop as a program sees it: what is
the same as RISC OS 5.30, what is different, and what is new. It is written
from the source in this tree (`Sources/...`); every behaviour is followed by
the path it was read from. Where a plan or interface note in `Doc/` says
something the code does not do, the code is described and the difference is
noted.

RiscOS-64 is not associated with RISC OS Open. "RISC OS 5.30" below means
the 32-bit operating system of that version, used as the point of
comparison. For anything marked **unchanged**, read the RISC OS 5.30
Programmer's Reference Manuals; it is not documented again here.

## Marking used throughout

| Mark | Meaning |
|---|---|
| **Unchanged** | Behaves as RISC OS 5.30; only listed. |
| **Changed** | Same call or command as RISC OS 5.30, with a difference that is described. |
| **New** | RiscOS-64's own; a full entry is given. |

Register conventions: a native AArch64 caller passes and receives X0 to X7;
a 26- or 32-bit program running under the translator passes R0 to R7 with
the same meanings (the translator widens them). Where a register holds an
address, a translated caller's address is a 32-bit one in its own address
space. Differences are called out in the entry where they exist.

## Chapters

| # | Chapter | What it covers |
|---|---|---|
| 1 | [The Window Manager](01-Wimp.md) | Pre-emption and threads as tasks see them; Wimp_Initialise, Wimp_Poll, Wimp_ReadSysInfo 20 and 64; every Wimp_Extend reason; new window flags; command windows and the keyboard; OS_ChangedBox 3; new * commands and Wimp$ variables |
| 2 | [Themes, the Modern panel and effects](02-Themes.md) | *WimpTheme and its keys, Wimp$Theme, the theme sprite layer and its names, the Modern icon bar panel and status area, title-bar furniture, translucency and effects |
| 3 | [Desktops, snapping and the window switcher](03-Desktops.md) | Wimp_Extend 66 and 68, Message_WindowSwitch, the keys |
| 4 | [Surfaces](04-Surfaces.md) | Wimp_Extend 65 and Wimp_Poll reason 64: windows whose pixels a program supplies |
| 5 | [Notifications](05-Notifications.md) | The Notify module (&82800), its messages and commands, quick settings and the on-screen display |
| 6 | [The Filer, the Bin and search](06-Filer.md) | The Bin, Filer_Action's changes, the Filer's menu services, FileIndex (&82700), the search panel, the preview, creation times |
| 7 | [Printing](07-Printing.md) | PDriver (PDF behind the 5.30 interface), PrintSpool (&82740), back ends, NetPrinters (&830C0), !Printers and its dialogue, libcups |
| 8 | [Fonts](08-Fonts.md) | TrueType, OpenType, WOFF, WOFF2, Type 1 and colour fonts in the Font Manager; their names; emoji fallback; the start-up order |
| 9 | [The Pinboard](09-Pinboard.md) | The Desktop folder, stacks, widgets, wallpapers, minimising to the window list, panels from any program (&83400) |
| 10 | [Configure pages](10-Configure.md) | Native Configure, -page and -find, how pages are listed, the uipage/uikit card toolkit, the catalogue of pages |
| 11 | [Programmer notes](11-ProgrammerNotes.md) | Looking right in Modern and Classic, the status area, notifications, being a Configure page, threads and locks |
| 12 | [Spelling](12-SpellCheck.md) | The SpellCheck module (&82780), dictionaries and each person's words |

## Numbers in this volume that are RiscOS-64's own

All of these are recorded in `Doc/Plans/Allocations`.

| Kind | Number | Name |
|---|---|---|
| SWI chunk | &82700 | FileIndex |
| SWI chunk | &82740 | PrintSpool |
| SWI chunk | &82800 | Notify |
| SWI chunk | &830C0 | NetPrinters |
| SWI chunk | &82780 | SpellCheck |
| SWI chunk | &83400 | Pinboard panels |
| Reason | Wimp_Extend 64 to 68 | lock screen, surfaces, desktops, status item, window switcher |
| Reason | Wimp_ReadSysInfo 20 (whole reason), 64 | task list, theme |
| Reason | Wimp_Poll 64 | Surface_Event |
| Reason | OS_ChangedBox 3 | add a box |
| Bit | Wimp_Initialise R0 bit 31 | ask for cooperative scheduling |
| Bits | window block +39 bits 5, 6, 7 | popover, no border, corner adjust-size icon |
| Bits | Wimp_DragBox type 2, R3 bits 4 to 7 | edges for a size drag |
| Option | Filer_Action &10000 | NoBin |
| Message | &400E0 | Message_WindowSwitch |
| Messages | &82700, &82701 | Message_FileIndexOpen, Message_FileIndexPreview |
| Messages | &82740, &82741 | Message_PrintSpoolChanged, Message_PrintSpoolOpen |
| Messages | &82800, &82801 | Message_Notify, Message_NotifyAction |
| Services | &81C45 to &81C47 | Service_FilerMenuItems, Service_FilerMenuChosen, Service_FilerBadges |
| Services | &81C50, &81C51 | Service_PrintSpoolChanged, Service_PrintSpoolStarting |
| Printer type | 21 | PDF (PDriver) |
| Filing system | 14 | PrintJob |
