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
Network and sharing, Appearance and desktop, Devices, System, Accounts and security,
Unix and programs, and Other. The category and extra search words of the
system's own pages come from a table in `h/pagewords`; **a third-party
plug-in is put in Other** (`CAT_OTHER`) and is found by its `_ConfigText`,
`_ConfigHelp` and `Search` words. In Modern each group is a card.

**Hiding per theme:** there is no token for it. Configure hides
`!ArchSetup` always (merged into the Filer page) and shows the native
`!SoundSetup` in Modern and RISC OS 5.30's `!SndSetup` in Classic, by name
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

### The pages (15/12/2026)

Every native page, from its `_ConfigText` and `_ConfigHelp` in its Messages; the published
name is the directory in `!Boot.RO800Hook.Res.Configure` (`GNUmakefile`). Where a page
is published under a 5.30 plug-in's name it takes that plug-in's place on this OS
version; 5.30's own stays for older systems.

| Page | Published as | Source directory | What it is for |
|---|---|---|---|
| Bin | `!BinSetup` | `BinSetup` | Choose whether deleted items go to the Bin, how long they are kept and how big the Bin may grow. |
| Bluetooth | `!BTSetup` | `BTSetup` | Open !Bluetooth's devices window: scan for, pair and forget devices. |
| Board | `!BoardSetup` | `BoardSetup` | See what this computer's board is, and to install this system to another disc. |
| Camera | `!CamSetup` | `CameraSetup` | Choose the camera programs use, turn the cameras off, and set the picture. |
| Casting | `!CastSetup` | `CastSetup` | Show this computer's screen and play its sound on a TV, a Miracast dongle or a Windows PC. |
| Controllers | `!JoySetup` | `JoySetup` | See the game controllers connected and test their sticks and buttons. |
| Desktops | `!DeskSetup` | `DeskSetup` | Choose how many desktops there are, how windows snap to the screen's edges, and how notifications are shown. |
| Discs | `!DiscSetup` | `DiscManager` | See the discs attached to this computer, their partitions and how full they are. |
| File sharing | `!ShareSetup` | `ShareSetup` | Choose which folders other computers on the network may use, and which file servers offer them. |
| Filer | `!FilrSetup` | `FilerSetup` | Open the Filer configuration window: its windows, file operations, archives, search and thumbnails. |
| Firewall | `!FireSetup` | `FireSetup` | Choose what other computers may reach on this one. The standard settings let the machines on your own network share files (ShareFS) and reach SSH, RDP (Remote Desktop), VNC, SMB, NFS, Remote, Phone (PhoneLink) and Cast (a TV or PC casting connects back), and nothing from further away. |
| Icon bar | `!IconBarSetup` | `IconBarSetup` | Choose how the icon bar looks and behaves, which icons it shows, and its clock. |
| Loader | `!BootLoader` | `BootLoader` | Choose the kernel the machine starts, try another once, and set the watchdog and boot screen. |
| Memory | `!MemSetup` | `MemSetup` | Set compressed memory, which gives programs more room by compressing memory they are not using. |
| Microphone | `!MicSetup` | `MicSetup` | Choose the microphone programs record from, set its level and test it. |
| Mouse | `!MousSetup` | `MouseSetup` | Set the mouse's speed, double-click time and buttons, the scroll wheel, and the touchpad. |
| Network | `!InetSetup` | `NetSetup` | See and change the network: the adapters (wired and Wi-Fi), routes, name servers and host names. |
| Online Accounts | `!AcctSetup` | `AcctSetup` | Keep your cloud, web and SSH storage accounts (OneDrive, Google Drive, Dropbox, pCloud, Box, MEGA; WebDAV: Nextcloud, ownCloud, NAS boxes; SFTP: any SSH server); Network then lists them with its shares. |
| Phone | `!PhoneSetup` | `PhoneSetup` | Pair an Android phone and choose what it shares with this computer: notifications, the clipboard, files and links, its battery, and the phone as a touchpad. |
| Pinboard | `!PinSetup` | `PinSetup` | Choose the desktop's backdrop and wallpaper, its icons and widgets, and where iconised windows go. |
| Printers | `!PrntSetup` | `PrntSetup` | Add printers, choose the default and set what each prints with: paper, two-sided, colour and quality. |
| Processor | `!CPUSetup` | `CPUSetup` | Choose how fast the processors run, and to see their speed, load and temperature. |
| RAID | `!RAIDSetup` | `RAIDSetup` | Join discs into RAID arrays that carry on when a disc fails, and to see and look after them. |
| RAM discs | `!RAMSetup` | `RAMSetup` | See the RAM discs, to make and remove your own, and to set how much each may hold. |
| RDP server | `!RDPSetup` | `RDPSetup` | Turn the RDP server on or off, choose who may sign in remotely and see who is. |
| Scheduled jobs | `!JobSetup` | `JobSetup` | Have commands and programs run at a time: every day or week, every few minutes, once, or each time you log in. |
| Screen | `!ScrnSetup` | `DisplaySetup` | Arrange the displays and choose each one's resolution, the monitor type, the screen blanker and the brightness. |
| Security | `!SecSetup` | `SecSetup` | Choose which of the computer's protections are on, and to let an old program run as it did before them without turning a protection off for everything. |
| Sound | `!SoundSetup` | `SoundSetup` | Choose where sound plays, its volume, the microphone's level and the system beep. |
| Spelling | `!SpellSetup` | `SpellSetup` | Choose the language your spelling is checked in and to look after your own words. |
| SSH server | `!SSHSetup` | `SSHSetup` | Turn the SSH server on or off and choose who may log in over the network. |
| TaskWindow | `!TaskWinSetup` | `TaskWinSetup` | Choose the shell, terminal, font, colours and size of the task windows you open. |
| Theme | `!ThmeSetup` | `ThemeSetup` | Open the theme setup window. |
| Unix | `!UnixSetup` | `UnixSetup` | Choose the time zone and file permissions every Unix program on this computer uses. |
| Users | `!LockSetup` | `UsersSetup` | Add or delete accounts, set passwords, choose administrators and who logs in automatically, and change each account's full name, user name, home, login shell, groups, editor and programs.  Saved passwords... shows what is in your keyring. |
| Virtual machines | `!VMSetup` | `VMSetup` | Choose who may run virtual machines, where they are kept, how much of this computer they may use together, the images !VMs can download, and to see and stop the ones running. |
| VNC server | `!VNCSetup` | `VNCSetup` | Turn the VNC server on or off, set its password and choose who may connect. |
| Wayland | `!WaylandSetup` | `WaylandSetup` | Set up the Wayland server and how programs from the Unix world look. |
| Windows | `!WindSetup` | `WindowSetup` | Open the windows and effects configuration window. |
| Wine | `!WineSetup` | `WineSetup` | Change how Windows programs run for you: the Windows version, text size, drives and each program's settings. |

40 pages. Also in the directory but not pages: `ConfigApp` (Configure itself) and
`Properties` (the Filer's Properties window, started by `*FilerProperties`). Sound has
two: `!SoundSetup` is listed in the Modern look and 5.30's `!SndSetup` in Classic
(`c/configure`). 5.30's Boot, Fonts, Help, Keyboard and Time and date plug-ins are
still used from `RO500Hook.Res.Configure`.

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
