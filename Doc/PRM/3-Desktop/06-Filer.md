# 6. The Filer, the Bin and search

## Introduction

The Filer (module title `Filer`), Filer_Action and FilerSWIs are ports of
RISC OS 5.30's, with their published interfaces kept: *Filer_OpenDir and the
other commands, Message_FilerOpenDir (&400) and the rest of the &400 block,
FilerAction_SendSelectedDirectory, SendSelectedFile and SendStartOperation
at &40F80 (`Sources/Desktop/Filer/cmhg`, `Sources/Desktop/FilerSWIs/cmhg`).
This chapter covers what RiscOS-64 changes or adds: the Bin, Filer_Action's
NoBin option and Modern dialogues, menu and badge services for modules,
undo, the creation time, file search (FileIndex) and the preview.

## Overview

| Feature | Status | Where |
|---|---|---|
| The Bin | New | `Sources/Desktop/Filer/h/bin`, `c/bin`, `c/binwin`, `c/binicon`; used by `Sources/Desktop/FilerAct/c/actionwind` |
| Filer_Action option &10000 NoBin | New | `FilerAct/c/actionwind` |
| One confirm per delete (Modern) | Changed | `FilerAct/c/modern` |
| Service_FilerMenuItems, MenuChosen, Badges | New | `Filer/c/menu`, `Filer/c/dir`, `Filer/c/module` |
| Ctrl-Z undo | Changed | `Filer/c/undo` |
| Space: preview | New | `Filer/c/keys`; `Sources/FileSys/FileIndex/c/preview` |
| Created row in the info box (Modern) | New | `Filer/c/menu`, `fill_created` |
| *Filer_Thumbnails | New | `Filer/c/thumbs`, `c/thumbnailer` |
| *Filer_Folders: open folders in the same window | New | `Filer/c/dir` (`dir_navigate`), `c/clicks`, `c/keys`, `c/toolbar`; Configure's Filer page |
| FileIndex module, *Find, *Search | New | `Sources/FileSys/FileIndex` |

## The Bin

### Technical details

The Bin is **owned by the Filer**: its code is shared by the Filer (the Bin
window, its icon and Ctrl-Z), Filer_Action (which moves a delete's objects
into it) and Configure's Bin page `!BinSetup`. **It has no SWIs and no
messages of its own**; its interface is its directory layout, its system
variables, Filer_Action's option and `*Filer_OpenDir Bin:`
(`Filer/h/bin`, header).

Layout, freedesktop.org's Trash specification with RISC OS names. The Bin is
in one place for every disc, `<Boot$Dir>.Resources.!Bin` (`!Boot.Resources.!Bin`),
one directory per account (the Users module's console id; 0 with no Users):

```
!Bin.<id>.Files.<name>   the object, moved whole
!Bin.<id>.Info.<name>    text:  [Trash Info]
                                Path=<where it was: full path, any disc>
                                DeletionDate=YYYY-MM-DDThh:mm:ss
                                X-Size=<bytes>
```

`!Bin` is an application directory (`!Run`, `!Help`, `!Sprites`): double-clicking
it opens the Bin's window, and its `!Help` says not to edit it by hand.

- A delete on the boot disc is a rename, so it is as fast as a delete, and an
  object open elsewhere stays open. A delete on another local writable disc (a
  second ADFS or SCSI disc, a USB stick, a RAM disc) is copied into the Bin and
  then deleted, if it is within Bin$MaxMB and the boot disc has room; otherwise
  the program asks "Delete permanently" or "Cancel" (`bin_plan`,
  `bin_ask_toobig`, error `BIN_E_TOOBIG`). Restore puts an item back at its
  `Path`, on whichever disc that was.
- **Ownership:** `!Bin` and its `!Run`, `!Help`, `!Sprites` belong to the system; the
  Users module makes each account's `!Bin.<uid>` (with `Files` and `Info`) at that
  account's log-in, owned by the account and mode 0700, so accounts cannot see each
  other's items.
- **Migration:** before 09/12/2026 each disc had its own `$.Bin`. At log-in Users moves
  the account's `$.Bin.<uid>` on the boot disc in by renames (owner kept, Info kept,
  a clash becomes `name_2`) and removes the empty `$.Bin`; the Filer moves the
  account's old Bin on other discs when it starts (`bin_migrate`). Nothing is deleted
  that has not been moved: an item that cannot be moved stays and is logged in
  `!Bin.MigrateLog`.
- **No Bin** on network discs (NetFS, ShareFS, NFS, SMB, SFTP, WebDAV, the
  cloud drives), on a disc that cannot be written, or on one listed in
  Bin$Off: a delete there deletes, after a warning (`bin_kind`: `BIN_OK`,
  `BIN_NETWORK`, `BIN_NONE`, `BIN_OFF`).
- The kernel's RemovedInUse directory (what a delete of an open file leaves
  until it is closed) is a different thing and is never touched.  On the boot
  disc it is kept in `!Boot.Resources.!Scrap.ScrapDirs`; on other discs at the
  root, where the Filer hides it unless `*Filer_Visibility -ShowSystem` is
  given (Configure's Filer page: "Show system folders").
- **It is Filer_Action that decides.** A 26- or 32-bit program that deletes
  through Filer_Action uses the Bin too; a program calling OS_File 6 or
  *Wipe itself deletes as it always did.
- Items older than Bin$Days go, then the oldest while the Bin is over
  Bin$MaxMB, after each delete and when the desktop starts (`bin_purge`).

### System variables

| Variable | Default | Meaning | Source |
|---|---|---|---|
| Bin$Enabled | on | `On` or `1` uses the Bin; any other value turns it off | `Filer/c/bin`, `bin_settings` |
| Bin$Days | 30 | days kept; 0 kept until emptied | `BIN_DAYS` |
| Bin$MaxMB | 1024 | size limit; 0 none | `BIN_MAX_MB` |
| Bin$Off | (unset) | discs with no Bin, `,Name,Name,` | `bin_settings` |

The Bin is on in either style unless Bin$Enabled says otherwise
(`bin_settings`); its icon is the Filer's own on the icon bar
(`c/binicon`), and there is no Bin$Pin variable (`Doc/Interface/Desktop`
corrected to match on 05/12/2026).

Configure's Bin page (`!BinSetup`,
`Sources/SystemRes/DesktopBoot/Configure/c/binsetup`) sets these in
`Choices:Boot.PreDesk.BinSetup`.

### The Bin's window and icon

`*Filer_OpenDir Bin:` opens the Bin's window, which the Filer draws
(`Filer/c/filer`, path `Bin:`; `c/binwin`): Restore (back where it was,
its directory made again if needed, `_2` added to a name in the way),
Delete for good and Empty Bin (both ask first). Its icon's menu has Open,
Empty Bin and Configure... (which runs `BootResources:Configure.!BinSetup`)
(`c/binicon`).

### Undo (Ctrl-Z)

With the Bin in use, Ctrl-Z in a directory viewer undoes the last delete,
move, copy or rename this Filer started: a delete comes back out of the
Bin, a move goes back, a copy goes into the Bin, a rename is reversed. Only
the last one, once. A delete with no Bin is not recorded. Without the Bin,
Ctrl-Z is RISC OS 5.30's (clear the selection) (`Filer/c/undo`).

## Filer_Action changes

**Option &10000, NoBin (new):** a delete that never uses the Bin (Shift-Delete
in a viewer, and the Bin's own Delete for good). RISC OS 5.30's options stop
at &100 (`FilerAct/c/actionwind`, `Option_FilerAction_NoBin`). Pass it in
the options word of FilerAction_SendStartOperation as any other option.

**One confirm per operation (changed, Modern only):** with Wimp$Theme
`Modern` or `ModernDark`, a delete asks once, before the first object
("Delete 3 items from HardDisc4?" with Cancel and Delete), where Classic
asks per object. The action window is laid out afresh as a progress form
or a question form with the buttons at the bottom right, Delete in the
Wimp's destructive red (`FilerAct/c/modern`, header). In Classic the window
is the original's.

**Worker thread:** the copy, move and delete work runs on a thread of its
own, so the Filer_Action task keeps polling (`FilerAct/c/actionwind`,
`worker`).

## Services for modules on the Filer's menu (new)

Issued by the Filer in its own task context (so a module answering runs as
the person and writes straight into the Filer's memory). Numbers from
`Doc/Plans/Allocations`; definitions in `Sources/Lib/KernelLib/h/services`.

### Service_FilerMenuItems (&81C45)

| | |
|---|---|
| On entry | R1 &81C45; R2 the directory's canonical name; R3 block of 32-byte records; R4 how many fit (the Filer gives 6); R5 how many are used |
| Module does | For each item: record +0 its own word, +4 flags (bit 0 shaded, bit 1 ticked), +8 text, 24 bytes with terminator; then R5 + 1. Do not claim |
| Where shown | After a dotted line at the end of the File submenu when one directory is selected, or of the main menu when nothing is selected. Never for applications or files |
| Source | `Filer/c/menu`, `add_module_items` |

### Service_FilerMenuChosen (&81C46)

R2 the directory, R3 the module's word. The owning module claims (R1 = 0)
and does the work; it may Wimp_StartTask a dialogue or Wimp_ReportError,
and must not keep the Filer long (`Filer/c/menu`).

### Service_FilerBadges (&81C47)

| R2 | Meaning |
|---|---|
| 0 | The Filer asks which objects in a directory have a badge: R3 directory, R4 buffer, R5 size, R6 bytes used (in and out). Append `<leaf>\0<sprite>\0` per badged object; the sprite is in the Wimp's pool. Answer from memory, never from disc or network. Not claimed |
| 1 | A module says its badges changed: R3 a directory, or 0 for all. Not claimed. The Filer re-asks at its next poll |

The badge is drawn over the bottom left of the object's sprite; small icons
and full info use a sprite named `s` + the badge's name if the pool has one
(`badge_share` and `sbadge_share` are the first pair, used by ShareFS).
Badges are given to directories only (`Filer/c/dir`, `dir_badges`).

## Creation time

In Modern, the Filer's info box has a **Created** row, filled from
OS_FSControl 64 (R1 the object; out R0 bit 0 set if recorded, R2 and R3 the
five-byte time), or "Not recorded" where the disc keeps none
(`Filer/c/menu`, `fill_created`). Which filing systems record it is in
`Doc/Plans/CreationTime`.

## File search: the FileIndex module (new)

### Overview

`FileIndex` (SWI chunk &82700) holds each account's file index, as that
account's **Indexer** program publishes it, and searches only the caller's
own. It watches UpCall_ModifyingFile and keeps a ring of 256 changed
directories that each Indexer reads from its own place. It carries the
Search task and the Indexer in ResourceFS and starts Search on every
desktop (`Sources/FileSys/FileIndex/c/module`, header). Up to 8 accounts may
have an index (`SLOTS`).

SMP: SWIs run on callers' threads; the UpCall handler on whichever thread
changed a file. The ring has a spin lock held only for a copy; the indexes
a mutex.

### Index format

`Sources/FileSys/FileIndex/h/fileindex`: a header (`fi_header_t`: magic
"FIX1", version 1, counts, time, offsets, size), then directories (u16
length and name, padded to 4), then records (`fi_record_t`: directory index,
load, exec, length, attributes, object type, name length, words length, then
the name and lower-case words, padded to 4).

### SWI calls

All FileIndex SWIs act on the calling account's index (by effective uid).

| SWI | Name | On entry | On exit |
|---|---|---|---|
| &82700 | FileIndex_Search | R0 flags (bit 0 names only, bit 1 whole words); R1 query (may include `t:<type>` and `in:<directory>`); R2 buffer; R3 size; R4 most results (0 no limit); R5 first result | R0 results written; R1 total found; R2 time taken in µs. Buffer holds `fi_result_t` entries (size, load, exec, length, attr, object, then the whole name), names matches first |
| &82701 | FileIndex_Publish | R0 index block (0 to drop); R1 size | The block is checked and copied. Errors &82700 bad index, &82701 no room, &82703 too many accounts |
| &82702 | FileIndex_Changes | R0 buffer; R1 size | R0 how many directory names (zero-terminated, one after another); R1 flags: bit 0 overflow, bit 1 rebuild asked |
| &82703 | FileIndex_Status | | R1 records; R2 directories; R3 time published (low word); R4 size; R5 indexer state |
| &82704 | FileIndex_SetState | R0 state: 0 none, 1 walking, 2 idle, 3 paused on battery, 4 paused busy | Error &82703 |
| &82705 | FileIndex_Rebuild | | Asks the account's Indexer to read everything again |
| &82706 | FileIndex_Log | R0 a line | Written to the serial log, never the screen (for the Indexer) |

Error &82702 "There is no file index for this account yet" is returned by
Search with no index. Source: `c/module`, `fileindex_swi` and the `swi_*`
functions.

### Messages

| Message | Number | Contents |
|---|---|---|
| Message_FileIndexOpen | &82700 | +20 the query: the Search task opens its panel with these words. Broadcast by *Search and by the Filer's menu (`Filer/c/menu`) |
| Message_FileIndexPreview | &82701 | +20 flags (bit 0 close), +24 the Filer's window handle, +28 the whole name: show (or close) the preview (`Filer/c/keys`) |

### The search panel

Ctrl-Space, or a click on the search icon at the right of the icon bar,
opens one panel in the middle of the screen (a `WF2_POPOVER` window). Results
come as the words are typed (80 ms after the last key), grouped: Top hit,
Applications, Settings (Configure pages, by name, help and their `Search`
words), Folders, Files. Keys: Up/Down move, Tab next group, Return opens,
Ctrl-Return shows in its folder, Tab or Right at the end of the words takes
the completion, Escape closes. Applications and files come from
FileIndex_Search (names only) and `Resources:$.Apps`; a Configure page is
opened with `!Run -page <plug-in>` (`FileIndex/c/searchpanel`, header).

### The preview (Quick Look)

Space on a selected object in a Filer viewer sends Message_FileIndexPreview;
the Search task shows a window titled with the object's name that never
takes the caret. The Filer keeps the keyboard: Space again or Escape closes
it, arrow keys move the selection (a new preview each time). Pictures
(Sprite, JPEG, PNG, GIF, Draw, WebP), a video's frame and a PDF's first page
are made by the Filer's Thumbnailer (`-preview`) in the background; text
shows its first page; anything else a large icon, kind, size and dates
(`FileIndex/c/preview`; `Filer/c/keys`). With nothing selected Space is
passed on as in RISC OS 5.30.

## * Commands

| Command | Status | Syntax |
|---|---|---|
| *Filer_OpenDir, *Filer_CloseDir, *Filer_Run, *Filer_Boot, *Filer_Truncation, *Filer_Options, *Filer_Layout, *Desktop_Filer | Unchanged | see RISC OS 5.30 PRM; `Bin:` is accepted by *Filer_OpenDir |
| *Filer_DClickHold | Unchanged | |
| *Filer_Visibility | Adds `-ShowSystem` and `-HideSystem` (`Filer$ShowSystem`): whether `RemovedInUse` at a disc's root is listed; hidden by default | |
| *Filer_Thumbnails | New | `*Filer_Thumbnails [-On\|-Off] [-Limit <MB>] [-Video\|-NoVideo]`: large-icon displays show pictures of images and videos (Filer$Thumbnails) |
| *Filer_Toolbar | New | `*Filer_Toolbar [-On\|-Off] [-PathBar\|-NoPathBar]`: whether new directory displays have a toolbar, and a path bar, across their top; with no switches says what is set (`c/toolbar`; Doc.Plans.FilerToolbar) |
| *Filer_Folders | New | `*Filer_Folders [-NewWindow\|-SameWindow]`: whether a double-clicked folder opens a window of its own (the default) or is shown in the same window, with Parent, Backspace, Alt+Up, Alt+Left and Alt+Right (Filer$SameWindow; Doc.Plans.FilerToolbar 10) |
| *Find | New | `*Find [-names] [-max <n>] <words>`: search the index from the command line |
| *FileIndex | New | describe the index and the Indexer's state |
| *FileIndexRebuild | New | ask the Indexer to read everything again |
| *Search | New | `*Search [<words>]`: open the search panel |
| *Desktop_Search | New | start the Search task (the desktop does this) |

## Related

- [Chapter 2: theme sprite names (badges, bin)](02-Themes.md)
- [Chapter 10: Configure pages](10-Configure.md)
- `Doc/Plans/FileSearch`, `Doc/Plans/Thumbnails`, `Doc/Plans/CreationTime`
