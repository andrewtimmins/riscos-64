# 10. Configure pages

## Introduction

RISC OS 5.30's `!Configure` lists plug-ins and runs them. RiscOS-64 ships
its own `!Configure` in the RISC OS 5.30 one's place for this OS version
(`!Boot.RO800Hook.Res.!Configure`, first on BootResources$Path, so 5.30's
still runs on older systems), keeping **the same plug-in protocol** and
adding grouping, search, Modern cards and `-page`/`-find` options. The new
system pages are small native Wimp tasks sharing a C toolkit
(`Sources/SystemRes/DesktopBoot/Configure/c/configure`, header; `ReadMe`).

## Overview

```mermaid
flowchart TD
  C[!Configure] -->|scans each BootResources:Configure directory| L[plug-ins !*]
  L -->|Messages: _ConfigText _ConfigSprite _ConfigHelp<br/>_TaskName _Purpose _Author _Version Search| C
  C -->|click: <plug-in>.!Run -openat x y| P[plug-in task]
  C -->|already running: Message_OpenConfigWindow &50D83| P
  S[desktop search] -->|!Run -page plug-in| C
  C -->|close: PlugInQuitAbort, PlugInQuit recorded| P
```

## Technical details

### How a page is listed (unchanged protocol, changed presentation)

`!Configure` takes every directory whose name starts with `!` in each
`BootResources:Configure` on BootResources$Path; the first of a name wins
(`scan`). For each it opens `Message<territory>` (else `Messages`) in the
plug-in and reads (`read_entry`):

| Token | Use |
|---|---|
| `_ConfigText` | the entry's name (default: the directory name without `!`) |
| `_ConfigSprite` | its sprite (default: the directory name) |
| `_ConfigHelp` | interactive help, and searched |
| `_TaskName`, `_Purpose`, `_Author`, `_Version` | the plug-in's information menu |
| `Search` | **new**: extra keywords, space-separated, used by Configure's search field and by the desktop search |

The plug-in's `CoSprite` file is loaded into the Wimp's pool the first time
(*IconSprites; `Configure$Seen` is set after the first scan). A click runs
`<plug-in>.!Run -openat x y` (the entry's top left), or sends
Message_OpenConfigWindow (&50D83) if the plug-in is running. Closing
Configure sends Message_PlugInQuitAbort, then Message_PlugInQuit recorded
(&50D82, &50D80; ConfigureChunk &50D80); a plug-in with changes claims it
and later sends Message_PlugInQuitContinue (&50D81). With the disc locked
(FSLock_Status 2) every entry but the lock's is faded. All of this is
RISC OS 5.30's protocol.

**New presentation:** entries are grouped by category and sorted by name:
Network and sharing, Appearance, Devices, System, Accounts and security,
Unix and programs, and Other. The category and extra search words of the
system's own pages come from a table in `h/pagewords`; **a third-party
plug-in is put in Other** (`CAT_OTHER`) and is found by its `_ConfigText`,
`_ConfigHelp` and `Search` words. In Modern each group is a card.

**Hiding per theme:** there is no token for it. Configure hides
`!ArchSetup` always (merged into the Filer page) and shows the native
`!SndSetup` in Modern and RISC OS 5.30's `!SoundSetup` in Classic, by name
in code (`scan`). A third-party page is listed in both styles.

### Command-line options (new)

| Option | Effect |
|---|---|
| `!Run -page <plug-in>` | open that one page (the desktop search's Return) |
| `!Run -find <words>` | open Configure showing the pages that match |

Only one copy runs: a second start asks the first to the front or to open
the page asked for (`main`).

### Native pages: the plug-in library

The system's pages are built on `c/plugin` (`h/plugin`): one window from
the plug-in's Templates, opened at `-openat x y` or centred, brought to the
front by Message_OpenConfigWindow, ended by Message_Quit or closing the
window. A page supplies a `plugin_t`: task name, template name, and
callbacks `fill`, `click`, `dropped`, `chosen` (pop-up menu choice),
`dragged`, `mode_changed`. Helpers give pop-up menus off a "gright" button
(`plugin_popup`, `plugin_popup_colours`), dialogue windows
(`plugin_window`, `plugin_dialogue`, `plugin_close`, `PLUGIN_RETURN`),
shading, and scrolling lists in panes (`plugin_list_*`, `plugin_pane`).

### The uipage, uikit and uicards toolkit

Pages that look like the Network page (Scheduled jobs, Firewall,
Desktops, Filer, Pinboard, and also !Printers, Camera and Scan outside
Configure) are made with one layout toolkit, so that they are the same
family by construction (`h/uipage`, header):

- `c/uikit`: layout helpers with no OS calls, so a page's layout also runs
  on the host and can be drawn by tests. `uk_begin`, `uk_row`, `uk_label`,
  `uk_note`, `uk_rlabel`, `uk_value`, `uk_field`, `uk_button`, `uk_option`,
  `uk_radio`, `uk_popup`, `uk_updown`, `uk_cell`, `uk_group`,
  `uk_heading`, `uk_list` (a sunken frame with a heading row and rows of
  cells), `uk_toolbar` (sections as R5 buttons), `uk_foot` (who may change,
  Cancel and Set), `uk_foot_close`, `uk_dialogue_foot`. Fixed metrics:
  toolbar 76, field row 52, option row 44, gap 8, list row 44, heading 40
  OS units. Every icon goes through `ui_icon(kind, box, text, colours, on,
  shaded, room, extra, role, index)`; roles every page has are
  `UK_SECTION`, `UK_CANCEL`, `UK_SET`, `UK_NOTE`, a page's own from
  `UK_ROLES`.
- `c/uipage`: turns those icons into Wimp icons, making them again only when
  the shape changes and otherwise changing them in place. A page gives an
  `up_page_t` (width, dialogue width, toolbar, layout and dialogue
  functions, backdrop flag) to `up_start`, redraws with `up_show`, maps a
  click to a role with `up_find`, reads fields with `up_take`, and opens its
  edit dialogue with `up_dialogue`.
- **The Modern card layout.** `uk_cards` (in `c/uikit`) rearranges a
  window's icons when `ui_cards()` (in `c/plugin`, from Wimp_ReadSysInfo 64)
  says Modern: each `UI_GROUP` becomes a small grey title over a white card
  (`UI_CARD`), rows 56 pixels apart with hairlines (`UI_RULE`) between them,
  each row's label at the left and controls at the right; a value with its
  pop-up becomes one rounded dropdown (`UI_DROPDOWN`, `UI_CHEVRON`).
  `c/uicards` does the same for a page made from its Templates rather than
  through `c/uipage`: it reads the window's icons back from the Wimp, finds
  each labelled box, runs `uk_cards` and moves the icons (`plugin_cards`).
  Classic never calls either, so Classic is unchanged.

**Status for third parties.** The toolkit is source in this tree, shared
by building the same files into each program (for example
`Sources/Desktop/Printers/GNUmakefile` compiles `plugin.o`, `uikit.o` and
`uipage.o` from the Configure directory). It is not shipped as a library
in the SDK. A third-party page may use the same files (Apache 2.0
licence) or any toolkit; only the plug-in protocol above is the interface.

## Wimp messages

| Message | Number | Status |
|---|---|---|
| Message_PlugInQuit | &50D80 | Unchanged |
| Message_PlugInQuitContinue | &50D81 | Unchanged |
| Message_PlugInQuitAbort | &50D82 | Unchanged |
| Message_OpenConfigWindow | &50D83 | Unchanged |

## Application notes

See [chapter 11](11-ProgrammerNotes.md), "Being a Configure page".

## Related

- `Sources/SystemRes/DesktopBoot/Configure/ReadMe` (the list of native pages and what each sets)
- [Chapter 6: the desktop search reads `Search` tokens](06-Filer.md)
