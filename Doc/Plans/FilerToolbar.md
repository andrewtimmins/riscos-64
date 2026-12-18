# Filer toolbar, menu review and Properties window

State at 15/12/2026: Built: *Filer_Toolbar and the toolbar (Filer
c.toolbar), the Properties window (*FilerProperties) and Users_AdminFileOp;
see PRM 3.6 and 1.14.

Status: APPROVED by Andy 10/12/2026 (answers in section 8); build not started. Mock-ups: Doc/Plans/FilerToolbarMockups/ (copies in
/projects/riscos-64/Backups/filer-mockups/; `mkmockups.py` redraws them in
the Paper theme with the subtle warm focused title, plus one Classic).

Andy, 10/12/2026: "add a toolbar to the filer ... common filer tasks,
including changing the ordering, size (small, medium, large icons, full
info, etc), share/unshare ... review the menu entries ... the original
riscos menu of setting permissions and other such things doesn't really
work anymore; im thinking we do like windows/macos/linux and have a
properties entry which opens another window where permissions etc can be
set, or an admin can forcefully takeover ownership/permissions".

Rules that apply (memory: modern-ui-design-first, riscos-ui-conventions-first,
native-apps-match-configure-look, modern-theme-decisions, iconbar-mouse-buttons,
account-files-owned-by-account, bin-lives-in-boot): research first; Menu
button menus stay the whole command set; drag and drop is the main copy and
move; no Save As; Classic defaults stay pixel-identical to 5.30 and new
features are opt-in there; toolbar buttons are sprites with Interactive Help,
no label text in Modern; Select acts, Menu opens menus, Adjust is the
alternative; Configure-page widgets and templates for new windows; nothing is
"done" until seen on a board.


## 1. Research

Windows 11 and macOS notes below were checked on 10/12/2026 against web
sources (Microsoft Learn community answers, Windows guides, Apple's Mac
support pages "Change permissions for files, folders, or disks on Mac",
Ubuntu's Nautilus help "Set file permissions"); the rest of each list is from
long use of those programs and was not re-fetched, so it should be treated
as recall, to be checked on a machine before the final build.

### Windows 11 File Explorer
- Command bar (2021 on): New (folder, file), Cut, Copy, Paste, Rename, Share,
  Delete as icon-only buttons, then Sort (a dropdown: Name, Date modified,
  Type, Size, Ascending/Descending, Group by), View (dropdown: Extra large,
  Large, Medium, Small icons, List, Details, Tiles, Content; Show: navigation
  pane, preview pane, item check boxes, file name extensions, hidden items),
  and "..." for the rest. An address bar of breadcrumbs, Back/Forward/Up.
  The command bar changes with the selection (Share, Rename and Delete
  appear only with a selection).
- Properties (Alt+Enter): tabs General (icon, editable name, type, opens
  with, location, size, size on disc, contents count, three dates,
  attributes Read-only and Hidden, Advanced), Sharing (Share... and
  Advanced Sharing with share name, user limit, Permissions), Security
  (named users and groups with Allow/Deny grid, Edit, Advanced), Details,
  Previous Versions. Advanced Security Settings: Owner with "Change" (needs
  administrator, current owner or Full control; "Replace owner on sub
  containers and objects" for recursion), permission entries, Auditing,
  Effective Access, "Replace all child object permission entries".
- Fits RISC OS: icon-only command buttons with tips; View and Sort as
  dropdowns; command bar reacts to the selection; one Properties window with
  tabs; owner change as a separate deliberate act; recursion as an explicit
  option. Does not fit: Cut/Copy/Paste (no clipboard model for files; RISC OS
  copies by drag or the Copy leaf), ACL entry lists with Allow/Deny (we have
  owner/group/other plus G's attributes), Previous Versions, Group by.

### macOS Finder
- Toolbar: Back/Forward, a View segmented control (Icons, List, Columns,
  Gallery), Group, Action menu (gear), Share, Tags, Search. Sort is in
  View > Sort By / the Action menu; View Options (Cmd-J) sets icon size, grid
  spacing, text size, sort, per folder or as default.
- Get Info (Cmd-I): General (Kind, Size, Where, Created, Modified, a Locked
  tick, Name & Extension), More Info, Name & Extension, Preview, Sharing &
  Permissions: a list of user/group with a privilege pop-up (Read & Write,
  Read only, Write only, No Access), a padlock (click, administrator
  password to unlock) and an action menu with "Apply to enclosed items"
  (Apple's pages and users warn that it is a one-way recursion, not undoable).
  Locked is separate from permissions and only affects that Mac's copy.
- Fits: one tabless Info window of sections that stay compact; the lock idea
  (editing the sensitive part needs a deliberate unlock by an administrator);
  Locked kept separate from permissions (exactly RISC OS's L attribute);
  "Apply to enclosed items" as an explicit action; folder view options
  per window. Does not fit: Columns and Gallery views (Filer has none),
  tags, iCloud sharing; the padlock mechanism itself, which asks for a
  password in the window: we use the Run as window's pattern (sec. 4.3).

### GNOME Files (Nautilus)
- Header bar: Back/Forward, a path bar of breadcrumbs, a Search toggle, a view
  switcher (grid/list), a sort+zoom popover (Sort: A-Z, Z-A, Last modified,
  First modified, Size, Type; Reverse; Folders before files; Zoom), and a
  menu button. New Folder in the menu or Ctrl+Shift+N.
- Properties (Alt+Enter, Ubuntu's Nautilus help confirms the Permissions tab):
  Basic (name, type, size, parent, free space, three times), Permissions
  (Owner, Access: Read and write / Read-only / None; Group; Others; Execute
  as a single "Allow executing file as program"; for a folder "Change
  Permissions for Enclosed Files"; Advanced is hidden behind a dconf key).
  Open With, Local Network Share (on folders) in some builds.
- Fits: a short, plain vocabulary (Read and write, Read-only, None) rather
  than rwx; sort and zoom in one popover; folders-first option. Does not fit:
  the hidden advanced mode (we show the real bits openly, since this system's
  users meet them).

### KDE Dolphin
- Toolbar (configurable): Back/Forward/Up, a Split toggle, Search, Preview,
  Zoom slider, View mode (Icons, Compact, Details) and a Hamburger menu;
  breadcrumb URL bar. View Options per folder; Details columns chosen by
  right-clicking the header (Size, Date, Permissions, Owner, Group, Type ...).
- Properties (Alt+Enter): General (name, type, location, size, links, three
  times, "Folder: Contains N files"), Permissions (Ownership: User and Group
  pop-ups; Access: Owner/Group/Others pop-ups of Forbidden / Can view / Can
  view and modify; "Is executable"; Apply Changes to all subfolders and their
  contents; "Advanced Permissions" button reveals the nine rwx tick boxes plus
  setuid, setgid, sticky), Details, a Checksums tab (on demand: MD5, SHA).
  Changing the owner in Dolphin asks for the administrator password through
  polkit when needed.
- Fits best of all four: a real Permissions tab with owner and group pickers
  and an Advanced rwx mode, special bits tucked away, recursion explicit,
  checksum on demand (our Details tab), the Details view's selectable
  columns (our Full info). Does not fit: split panes, the configurable
  toolbar editor (later at most).

### What we take
1. Icon-only buttons with Interactive Help, enabled by the selection
   (Windows, Dolphin).
2. View and Sort as two dropdowns that show the current value (Windows,
   Nautilus popover): our four existing sort keys plus Reverse and Numerical
   (already in the Display menu), three sizes plus Full info.
3. One Properties window, tabs General / Permissions / Sharing / Details;
   Alt+Return (all four of them use Alt+Enter).
4. Permissions as owner and group pickers plus a Read/Write/Run grid
   (Dolphin's Advanced mode shown plainly), special bits in a small Special
   line; recursion as an explicit tick (all four); "Take ownership" as a
   separate, confirmed, administrator-only act (Windows' Change owner,
   Finder's lock).
5. Locked kept as RISC OS's own L, separate from permissions (Finder).
6. Share state visible on the toolbar button and as a badge on the folder
   (Finder/Windows show shared folders with an icon).
Not taken: Cut/Copy/Paste buttons, ACL entry lists, Columns/Gallery views,
tags, breadcrumb bar by default (the title bar already carries the full path,
and a click on it is a RISC OS habit people do not have; offered as a choice,
Q9), Group by.


## 2. What the Filer and the VFS give today (read 10/12/2026)

### 2.1 The Filer (Sources/Desktop/Filer)
- A viewer is a Wimp window made from the template `directory`; the items are
  drawn by the Filer's redraw (c.dir), not icons. Display modes Large, Small,
  Full info and sorts Name, Type, Size, Date, Reverse, Numerical are
  `layout_options` (c.menu, DecodeMenu_Display; keys Ctrl-F cycles the mode
  and Ctrl-S the sort). "Medium icons" does not exist in 5.30's Filer and is
  not proposed (Q5).
- Menu tree (c.menu, Messages MT*): main = Display >, File '<name>' >, Select
  all, Clear selection, Options >, New directory >, Set directory, Open
  parent, Refresh, Search..., Open TaskWindow here... File submenu = Copy
  (xfer_send box), Rename (writeable), Delete, Access >, Count, Help, Info
  (the Info box, with a Modern variant that shows Created), Find, Set type,
  Stamp, Compress, Run as..., then items added by modules after a dotted line
  (Service_FilerMenuItems, Doc.Interface.Desktop). ShareFS adds Share... and
  Unshare there today (Doc.Plans.FileSharing 8). Access > = Protected,
  Unprotected, Public, Private, Access details (the last is a box that is not
  wired: "Access details, Find and Set type (batch B5)").
- Actions run in the Filer's own c.action through Filer_Action windows (Copy,
  Move, Delete, Count, Set access, Set type, Stamp; each recursive where it
  should be, with a progress window).
- Search: F3 and the Search... item (Doc.Plans.FileSearch 8). Open TaskWindow
  here: `filer_decode_taskwindow` (a tab of the front TaskWindow once the
  tabbed design is built, Doc.Plans.TaskWindow 8.2). Bin: Delete goes to the
  Bin when in use; Ctrl-Z undoes the last delete/move/copy/rename (c.undo),
  and with nothing to undo or no Bin is 5.30's clear selection (c.keys).
- The Bin window (c.binwin) already has a toolbar, drawn as Wimp icons in the
  one window, 104 OS units high. That is the in-house precedent, but a
  directory viewer redraws itself rather than being made of icons, so the
  toolbar must be a separate window (4.1).
- Keys the Filer uses: Ctrl-A, Ctrl-Z, Ctrl-F, Ctrl-S, Ctrl-R, Ctrl-W,
  Ctrl-K, Backspace, Tab, Ctrl-F2, F3, Space (preview), Delete. Alt+Return is
  unused; whether the keyboard driver delivers it as a distinct Wimp key code
  must be checked on a board before the build (Q10).

### 2.2 House toolbar style
- !Studio (Sources/Apps/Studio/src/toolbar.cxx, frame.cxx mainTools): buttons
  are sprites "tb_<name>" (dark ink) and "td_<name>" (light ink for dark
  themes), 44 OS units square in a 60 by 60 place; a button that is on has the
  theme's selection behind it; one that cannot be used is a shaded ghost; a
  tip window appears after half a second's rest; Interactive Help answers
  Message_HelpRequest. No label text. The sprites are drawn by mktools.
- Tabbed TaskWindow design (Doc.Plans.TaskWindow 8): "a toolbar of sprite
  buttons with Interactive Help", in the same bar as the tabs.
- Both are Modern. The Bin's toolbar and the Paper mock-ups give the look:
  a bar a shade off the window's colour, a one pixel rule under it, 7 px
  rounded hover and on states, accent tint for on.

### 2.3 What the VFS exposes (Doc.Interface.Discs, Doc.Interface.Programs, Sources/Lib/KernelLib/h/vfs)
- OS_Path 1 Stat gives vfs_attr_t: kind, type, RISC OS attributes, POSIX mode
  (including setuid, setgid, sticky), uid, gid, link count, three times to
  the nanosecond, inode (the number the VFS knows it by), and a `have` word
  saying which POSIX fields the disc really holds. OS_Path 14 to 16 chmod,
  chown, utimensat; 18 Access (real or effective ids); 20 to 23 get, set,
  list, remove xattr; 11 to 13 links. OS_FSControl 64 gives a creation time
  where the disc keeps one (the Info box's Created row uses it).
- Per filing system, from the sources:
  - ADFS G: everything, kept independently (mode and RISC OS attributes both
    stored, "neither derived", Doc.Interface.Discs), owner, group, links,
    times, xattrs, FIFOs. Root's metadata lives in a root node.
  - ExtFS (ext2/3/4): mode, owner, group, links, three times and creation
    time exact; xattrs and links (VFS_DRIVER_XATTRS); RISC OS access bits
    derived from the mode.
  - RAMFS / RAM discs: owner and links, no xattrs; a RAM disc is its maker's,
    mode 0700.
  - FatFS, NTFS (MultiFS code), older ADFS E/F/F+: no owner; `have` 0, so the
    kernel derives mode from RISC OS access and x bits from the file type
    (&E1F); chown gives EPERM, never a silent no-op; FAT keeps file types in
    ",xxx" names. NTFS holds symlinks only.
  - Network clients (ShareFS, NFS, SMB, planned): whatever the server
    reports; NFS carries uid/gid, ShareFS carries RISC OS attributes only,
    SMB neither (so read-only display).
  - ArchiveFS, ISO, ResourceFS: read only.
- Who may change what, for a task that is not root (Doc.Interface.Programs
  "Users"): chmod the owner's; chown root's alone, except that the owner may
  change the group to one of their own groups; the setuid bit is dropped by
  chown. xattrs: `user.` by write access, `trusted.` root's, `security.` read
  by all and set by root. So "an admin forcibly taking over" needs root's ids,
  not just the Users `administrator` flag.
- Admin facts: Users_Modify R1 2 sets the administrator flag; Users_Sudo
  (&81E11) changes the caller's ids as /etc/sudoers allows with the caller's
  own password or a session ticket; Users_RunAs (&81E10) starts a task with an
  account's ids after their password, or an administrator's own; the Run as...
  window (Doc.Plans.RunAs 2) is the precedent for asking.

### 2.4 How a folder is shared today
- The one shares list (File sharing Configure page, !ShareSetup; Doc.Plans.
  FileSharing): per share a name (1-47 of letters, digits, - _ ! +), folder,
  read-only, Access+ key (ShareFS), announce/hidden, "everyone / these accounts
  / administrators", NFS (export on/off, read-only, hosts, uid mapping or
  all-as-owner) and SMB (on/off, read-only, guests, listed). Protocol servers
  are on or off globally; an administrator changes anything, anyone else only
  shares and edits shares inside their own Home.
- From the Filer: the module hook adds "Share..." (a small dialogue: name,
  read only, protected by key, shown, temporary) and "Unshare" to the File
  submenu (and to the main menu for the viewer's own directory when nothing
  is selected); Service_FilerBadges gives a share badge, cached per viewer;
  Service_FilerBadgesChanged refreshes it. *FileShare Add/Remove, *Share,
  *UnShare do the work.

### 2.5 What the Access submenu can and cannot say
RISC OS attributes: Owner Read, Owner Write, Locked (L), Public Read, Public
Write. The menu offers only Protected (= Locked on), Unprotected, Public
(= public read on), Private (= public read off), and "Access details"
(unwired). Unix has owner, group and other, each r/w/x, three special bits, a
real owner and group, and (on G, ExtFS) times, links, xattrs. Nothing in the
Access submenu can say: who owns it, which group, group bits at all, execute,
setuid/setgid/sticky, or recursion with a choice; and on G, where both halves
are kept, changing one does not change the other, so a menu that touches only
"Public" is misleading. On a disc with `have` 0, the same RISC OS bits are all
there is and the Unix view is derived from them; the new window must say so.
(The exact derivation for those discs is the kernel's (vfscore), to be read
and quoted in the window's help before the build; this document does not
restate it.)


## 3. The toolbar

### 3.1 Contents (left to right, icon only, tips and Interactive Help)

| Button | Does | Notes |
|---|---|---|
| Parent folder (up arrow) | Open parent (as Backspace) | Select: opens in the same viewer (Adjust: new viewer, as the menu's Open parent) |
| New folder | The New directory box | Same `newdir` template as the menu |
| View (dropdown, shows "Large icons") | Large icons, Small icons, Full info; Show thumbnails; Show toolbar | Opens the dropdown as a Wimp menu under the button (menu opens at the button, Select picks) |
| Sort (dropdown, shows "Name") | Name, Type, Size, Date; Reverse; Numerical | Same flags as Display; Adjust keeps it open |
| Select all | Ctrl-A | Toggles to Clear selection when all selected |
| Share | Opens Properties at the Sharing tab for the selection, or the viewer's own folder when nothing is selected | A green dot on the glyph when shared; tip names protocols; hidden (ghost) on a disc or folder where sharing is impossible, with the reason in the tip |
| Find | Search here (the F3 window) | |
| Open TaskWindow here | `filer_decode_taskwindow` | |
| Properties | Properties window | Alt+Return |
| Delete (right-hand end) | To the Bin (or the Delete confirmation when no Bin) | Ghost with no selection; drop target too: dragging files onto it deletes them like the icon bar Bin |

Dropped from the suggestion: Copy and Move buttons. RISC OS copies by drag
(Ctrl for copy in some modes, Shift for move); the Copy leaf with the
destination box exists; a button would need a destination model that does not
exist (Q4 offers a "Copy to... / Move to..." pair if Andy wants them). A path
or breadcrumb bar is not in the default (Q9). Count and Info are Properties.
Undo (Ctrl-Z, with the Bin) is menu and key only.

Mock-ups: 1 (Large icons, with the Share tip), 2 (Full info, Sort dropdown
open), 3 (View dropdown open).

### 3.2 Behaviour
- Menu button menus are unchanged in how they work; every toolbar action is
  also a menu item or key. Adjust on a toolbar button is "the alternative"
  (Adjust on Up: the parent in a new viewer; on a dropdown item: keep the menu
  open). Nothing needs a right or middle button.
- Selection decides what is enabled (Windows' idea): Share, Properties, Delete
  and Select-clear follow the selection; Up, New folder, View, Sort, Find, Open
  TaskWindow here, Select all always work. Disabled = a shaded sprite ghost
  (as Studio), never hidden, so the bar does not jump about.
- Interactive Help text for each, in the Filer's Messages (UK) for the
  translators, and a rested-pointer tip window after 0.5 s as Studio's.
- Dropdowns are standard Wimp menus opened by Menu-style code at the button's
  bottom-left, drawn by the theme (frosted in Paper), so they are the same
  menus the user already knows and cannot drift from the Display menu.
- The bar reflects the window: View and Sort show the current value. It
  changes with Ctrl-F and Ctrl-S too (the Filer sends itself a redraw).

### 3.3 Build shape
- A Wimp toolbar window attached to the viewer through the extended
  Wimp_OpenWindow toolbar fields (the Wimp already supports toolbar windows:
  Wimp c.wimp, c.open note NetSetup's toolbar). One small template
  `filertool` of sprite icons and two popup icons; width follows the viewer
  (the toolbar window is resized with it; buttons that do not fit go into a
  "..." overflow menu on the right, ordered by the table above bottom-up).
- Sprites: new `tb_`/`td_`/`tc_` glyphs (dark ink, light ink, 5.30 colours for
  Classic) added to the Filer's resources by an mktools-style generator
  (Studio's mktools is the model). Never the Task Manager cog or any
  trademarked artwork. Glyph set drawn in mock-up 1; Classic's in mock-up 9.
- The share state is asked the way the badge is (Service_FilerBadges), so
  the Filer does not learn about protocols.
- Height 52 px in Modern at 1920 wide (the mock-ups; 104 OS units, the Bin's).

### 3.4 Modern and Classic
- Modern (Paper and its dark twin): ON by default for every viewer, the
  look of mock-ups 1 to 3, in the theme's colours (ink dark or light; hover
  7 px rounded tint; on state accent 14%).
- Classic: OFF by default. Andy's rule (05/12/2026): Classic defaults stay
  pixel-identical to 5.30, and new features are offered there opt-in, drawn
  5.30-style. A toolbar changes every window's geometry, and Classic users
  chose that look for exactly the old windows. It is one tick away: Display >
  Toolbar for one window and Configure > Filer > "Show a toolbar in new Filer
  windows". Mock-up 9 shows the opt-in Classic bar: grey Wimp-1 bevelled
  buttons, flat 5.30-colour glyphs, the same layout and order, with the
  dropdowns replaced by three display-mode buttons and a sort button that opens
  the Sort menu (RISC OS has no combo box; the pressed button is the "on"
  state). Unproven: the Classic widths and exact glyphs need the real tool
  sprites measured (wimp-metrics rule) before the build.

### 3.5 Switching it
- Per window: Display > "Toolbar" (ticked item at the end of the Display
  submenu; also in the View dropdown). Remembered per window path for the
  session; the global setting is the default for new windows.
- Globally: Configure > Filer > Windows section gets "Show a toolbar in new
  Filer windows" (default on in Modern, off in Classic; the theme sets the
  default only until the person sets it themselves), a second tick "Large
  buttons" is not proposed. Stored in the Filer's choices with the other view
  settings (FilerSetup Messages already has the section list).


## 4. The Properties window

### 4.1 Opening
- From the menu: File 'x' > Properties... (and Filer > Properties... on the main
  menu when nothing is selected, for the viewer's own folder), toolbar
  Properties, Share (at the Sharing tab), and Alt+Return (Q10: confirm the key
  arrives as a distinct code; fallback Ctrl-F3).
- One window per object set; asking again for the same set brings it to the
  front. Selection of several objects makes one window for all (4.7).
- A separate task "Properties" (own Messages, Templates, !Sprites), started by
  the Filer with Message_FilerProperties carrying the object list, so the
  Filer module stays small and the elevated work (4.3) lives in one place.
  The title is "Properties: <name>". Footer buttons Cancel and Set; Select on
  Set applies and closes, Adjust applies and keeps the window (the Configure
  pages' own rule, ShareSetup help 27).
- Template and widgets from the Configure family (Network page cards, popups
  as menus, writable fields), compared pixel for pixel on the board before
  Andy sees it.

### 4.2 Tabs: General | Permissions | Sharing | Details (a segmented control
under the header; Classic draws the four as a row of radio-style action
buttons)

Header (always visible): the object's own icon at 56 px, a writable name field
(rename in place, Return or Set renames; same validation as Rename), a line of
"kind . filing system on disc". Mock-up 5.

**General**: Type (a pop-up; Set type's list; folder shows Directory; applications
show Application; shaded on a disc that has no types such as an archive), Size
(bytes and human; for a folder "N files, M folders" with a Recount link that
runs the Count action in Filer_Action with its progress window; this replaces
Count and the size line of Info), Location (the parent's name, a draggable
icon), Created, Modified, Accessed (DD/MM/YYYY hh:mm; "Not recorded" where the
disc keeps none, as the Info box does today), and for a file whose
load and exec are an address rather than a date, a RISC OS row: Load address and
Exec address. "On this disc": disc name, filing system, free space, and a
sentence saying what that filing system keeps (so the Permissions tab is not a
mystery).

**Permissions** (mock-ups 6 and 7), top to bottom:
1. Owner and Group pop-ups (lists from Users_Enumerate: people and groups).
   Owner is enabled only for an administrator; the reason stays on screen
   beside it. Group is enabled for the owner (to one of their own groups) and
   for an administrator.
2. A grid Read / Write / Run (or "Open" for a folder) for Owner, Group, Others
   (the nine bits). The Run column is labelled "Run / open" and notes that on a
   directory it means "may open and enter".
3. A single "Locked: cannot be deleted or overwritten (RISC OS)" tick: the L
   attribute, separate, as the Finder keeps its lock apart. This is Protected
   / Unprotected from the old menu.
4. "Special" line (administrator, or owner for the bits they may set): Run as
   owner (setuid), Run as group (setgid), Sticky. Hidden for a file system that
   does not keep them (FAT, older ADFS) and shown ghosted with the reason on
   discs mounted nosuid.
5. "Apply to enclosed items" for a folder, with a sub-choice "Files and
   folders / Folders only / Files only" that opens when ticked; it runs
   Filer_Action's Set access/Set owner action with a progress window and a
   confirmation naming the count (from the Recount, no more than a second
   to prepare).
6. "Administrator" card: Take ownership... and Reset permissions...
   - Take ownership: makes the acting administrator the owner (group
     unchanged, or the administrator's primary group when asked), optionally
     recursive. Confirm box states the number of items; progress through
     Filer_Action; the result and any failures listed. Pair-checked with the
     file system's limits.
   - Reset permissions: owner = a chosen person (default the administrator),
     group = their primary group, mode 0644 for files and 0755 for folders
     (G: execute for typed programs kept), RISC OS L cleared, setuid and
     setgid cleared. A "Reset to what I would make new files with" wording is
     deliberately not used: the defaults are shown in the confirm box.
   - Both ask once more before starting and are not undoable; the Properties
     window says so. They are greyed for a non-administrator with the reason
     "Administrators only" (mock-up 6).

Per filing system, what the tab shows (the window reads `have` from OS_Path 1
and decides; it never invents):
| Disc | Owner/Group | rwx | Special | Locked | Notes shown |
|---|---|---|---|---|---|
| ADFS G | pickers | exact, independent of Locked | yes | yes | |
| ExtFS | pickers | exact; Locked is derived from the write bits | yes | derived | "Locked follows Owner Write on this disc." |
| RAMFS | pickers (RAM disc: its maker) | exact | yes | yes | |
| FatFS, NTFS | "None kept on this disc" (shown as the console's user; read-only text) | derived: Read/Write only really change; Run follows file type | no | yes (Read-only) | "This disc cannot keep owners. Read, Write and Locked are kept as RISC OS attributes; Run follows the file type." |
| ADFS E, F, F+ | as FAT | as FAT | no | yes | as FAT |
| NFS client | server's | server's | server's | n/a | "Set by the server." |
| ShareFS client | n/a | Read/Write only | no | yes | |
| SMB client | n/a | read only display | no | no | |
| ArchiveFS, ISO, ResourceFS | n/a | read only | n/a | n/a | "Read only disc." |

The derivation for FAT/E/F+ is the kernel's, read from vfscore when building,
and the window shows the same checkboxes with the unchangeable ones shaded
and a one-line reason, never a hidden or silently ignored one.

**Sharing** (mock-up 8; mirrors the Configure File sharing page and the
existing Share dialogue, one place, one list):
- "Share this folder" switch; Name (same rules as the page);
- Shared with: Access (ShareFS), NFS, SMB, each with the server's own state
  ("server on" / "server off, turn it on in File sharing" as a link) and
  ghosted when the module is absent ("The SMB module is not loaded");
- Who may use it: Everyone on the network / Only these accounts [names] / Only
  administrators; Access+ key for ShareFS when "protected";
- Read only; Listed when computers browse; Guests (SMB), administrators only
  (greyed with the reason for others);
- the address others would type (smb://host/name, host:/name; from the
  NetDiscovery name);
- a link "File sharing settings..." (opens the Configure page).
- Rules: anyone may share inside their own Home; an administrator anywhere; a
  non-owner sees the tab read only. A file (not a folder) shows "Only folders
  can be shared." Set does the same thing *FileShare Add / Remove does.
- The old Share... dialogue stays as the compact way for scripts and for the
  main menu's "Share..." (Q7); both write the one list.

**Details** (no mock-up; an Advanced-style list in the Network page style):
inode (the VFS number), link count (with "Show other names" for G), filing
system and mount, kind (file, directory, symlink with its target, FIFO),
RISC OS load/exec/attributes as hex and letters, the three times to the
nanosecond, extended attributes as a name/value list with Add/Edit/Remove on
filing systems that keep them (user. names only; trusted. and security. shown
to an administrator), and "Checksum..." which computes SHA-256 (and MD5) on
demand with a progress bar, never automatically. For a symbolic link, "Go to
target".

### 4.3 Elevation: how an administrator takes over
The Filer and the Properties task run as the logged-in person. chown is root's
(Doc.Interface.Programs). So:
- The Permissions tab is always view-first. For an administrator it shows the
  amber strip of mock-up 7 ("You are an administrator: changes here are made with
  administrator rights") and the buttons are live.
- The first time in a window that a root-only change is set (a different
  owner, Take ownership, Reset permissions, or any change to a file not the
  administrator's own), a small window like Run as's asks for the
  administrator's own password (never root's) and keeps a ticket for the
  window's life and a few minutes, the shape Users_Sudo's session ticket
  already has.
- The change itself, including every recursive one, is run by a Filer_Action
  task started with root's ids by Users_RunAs (attribute bit 8 and the
  administrator's password) or a new narrow Users SWI. Decision for the
  builder: prefer a new `Users_ChangeOwner` style SWI (administrator-checked,
  does chown/chmod/xattr for a path list) over making the task root, so that
  the progress window and Filer stay the user's; check Users' sources and
  Doc.Plans.Users2 first, the choice is the Users module's owner's, not
  this plan's. Until it exists, the Permissions tab is built with the
  owner/group/mode of one's own files only (what needs no elevation) and
  the admin buttons are present but ghosted with "Needs the Users update".
- Everything done this way is logged to the serial/klog line like other
  privileged acts (boot-shows-everything) and appears in the progress window.
- Files stay owned by their account (memory account-files-owned-by-account):
  Take ownership is the one deliberate exception, and Reset permissions
  offers "back to the account that owns the Home it is under" as its owner.
- Not offered: Deny entries, ACLs ("system." xattrs are ENOTSUP here), effective
  access, auditing. Windows and the Finder show them; our model has none.

### 4.4 Several objects
Mixed values show as "Various" (a dash in a tick box, the third state); a tick
the person sets applies to all, one they leave is left alone. Size is the sum;
Type and Name show "Various" and the name field is shaded; Sharing is shown
only when every item is a folder (a shared set is shared as separate shares
named by their leaves, listed in a confirm). Owner/Group show "Various"
when they differ; setting one sets all.

### 4.5 Errors and honesty
- Every failed object is listed at the end with the filing system's own error
  (EPERM on FAT: "this disc cannot keep owners").
- No control that does nothing: a feature a disc cannot do is a ghosted
  control with its reason.
- Boot and test: a self-test (twice, from boot and from the * prompt) of the
  Properties logic that does not need the Wimp (mode mapping, various-merging,
  per filing system capability table); and board screenshots of every tab on a
  G disc, a FAT card and a RAM disc before anyone is told it is done.


## 5. The menu review

Principle: nothing that a user relies on disappears in Classic; Modern gets a
coherent, shorter menu that matches the toolbar and the new window. Every
toolbar action is a menu item (the menu stays the whole command set).

### 5.1 Proposed tree (mock-up 4)
Main menu "Filer":
1. Display > (Large icons, Small icons, Full info | Sort by name/type/size/date
   | Reverse | Numerical | **Toolbar** (new, ticked))
2. File 'x' > (below)
3. Select all ^A
4. Clear selection
5. **Undo <what>** ^Z (shown only with the Bin in use, shaded when nothing to
   undo; Classic keeps 5.30's Ctrl-Z = clear selection without the line)
6. Options > (unchanged)
7. New directory >
8. Set directory ^W
9. Open parent
10. Refresh
11. Search... F3
12. Open TaskWindow here...
13. (Modern, nothing selected) **Properties...** on the main menu for the viewer's
    own folder (otherwise reachable through the title bar's file icon,
    nothing new)

File 'x' submenu (Modern):
Copy >, Rename ^R, Delete ^K, ---, **Properties... Alt+Return**, **Sharing >**
(Share..., Unshare, File sharing settings...), **Locked** (tick, replaces
Access >), ---, Count, Set type >, Find >, Stamp, Compress, ---, Run as...,
Help. Module items (Service_FilerMenuItems) still follow after a line, for
modules other than file sharing.

### 5.2 Item by item against 5.30's (and ours)
| Existing item | Modern | Classic | Why |
|---|---|---|---|
| Display > nine items | keep, add Toolbar tick | keep, add Toolbar tick (only the tick, after a dotted line) | toolbar switch |
| File 'x' > Copy | keep | keep | drag is main, the leaf is the keyboard path |
| Rename ^R | keep | keep | RISC OS writable item |
| Delete ^K | keep | keep | |
| **Access >** Protected | **replaced** by the single "Locked" tick | kept as is | one tick states it; Protected/Unprotected were a pair for one bit |
| Access > Unprotected | gone (the tick) | kept | |
| Access > Public / Private | gone: Others Read in Properties | kept (they set the RISC OS public bit) | |
| Access > Access details | gone, replaced by Properties > Permissions | **kept, but opens Properties at Permissions** (today unwired) | the unwired box is the very thing this replaces |
| Count | keep (Recount in Properties too) | keep | classic habit; both run the same action |
| Help | keep | keep | |
| **Info** | **gone** (folds into General) | kept (the Info box) | duplicates General; the Modern Info box that adds Created is the seed of it |
| Find >, Set type > | keep (Set type is also the Type pop-up) | keep | |
| Stamp | keep | keep | RISC OS: sets date to now; stays a menu action |
| Compress, Run as... | keep | keep | recent, wired |
| **Share... / Unshare** (module items today) | become the Sharing > submenu | keep as the module hook adds them | in Modern the Filer knows the sharing hook is a common one; the hook stays for NFS/SMB/any module |
| **Properties...** | new | new (last item before Help; opens the same window) | Andy's request |
| Select all / Clear selection | keep | keep | |
| Undo | new line (Bin only) | not shown | Ctrl-Z is Undo in Modern with the Bin already (c.keys) |
| Options >, New directory, Set directory, Open parent, Refresh, Search..., Open TaskWindow here... | keep | keep | |

The Classic/Modern split rule is the existing one: the Filer decides at menu
build time from the theme; the same module serves both, so nothing is forked.

### 5.3 Key map
Alt+Return Properties (Q10), F3 search (exists), Ctrl-Z undo (exists), Ctrl-F
and Ctrl-S cycle (exist; the dropdowns show the result). No new Ctrl-letter
that a shell or a RISC OS habit already uses.


## 6. Build plan (after approval; none of it started)
1. Properties task: template, General, Permissions (own files, no elevation),
   per filing system table, self-test, Filer menu item and Alt+Return. Board:
   G disc, FAT card, RAM disc, as a normal user.
2. Toolbar: window, sprites, View/Sort dropdowns, Up, New folder, Select all,
   Find, TaskWindow, Properties, Delete; Display > Toolbar; Configure > Filer
   tick; Classic opt-in. Board screenshots Modern light, dark, Classic.
3. Sharing tab and the Share button, including the toolbar state; the Share
   dialogue kept.
4. Elevation (with the Users module owner) and the admin buttons; Details tab.
5. Menu changes (Access > to Locked in Modern, Info out in Modern, Access
   details re-pointed in Classic).
Each step: a branch commit, a board screenshot of the real thing, the Classic
check that the default is pixel-identical when the toolbar is off.


## 7. Decisions for Andy
- Q1 Toolbar on by default in Modern, off in Classic (opt-in) as above?
- Q2 Share button opens Properties at the Sharing tab (recommended; one place),
  or the old small Share dialogue?
- Q3 Remove Info from the Modern File menu (folded into Properties), keep it
  in Classic?
- Q4 Copy/Move buttons: leave out (recommended: drag is the RISC OS way), or
  add "Copy to..." and "Move to..." that open the existing xfer_send box?
- Q5 View sizes: Large, Small, Full info only (what the Filer has), or add a
  genuine Medium size and a Details list with selectable columns (Owner,
  Group, Mode, Type)? Recommended later: columns on Full info, not a fifth mode.
- Q6 Admin elevation: ask the administrator's own password once per window
  (Run as's pattern) and add a narrow Users SWI; or run the action task as
  root through Users_RunAs? Recommended: the SWI.
- Q7 Keep the compact Share... dialogue as well as the Sharing tab?
- Q8 Modern's "Locked" tick replacing Access > (and Classic keeping Access
  unchanged): agreed?
- Q9 Breadcrumb/path bar in the toolbar: no by default (the title bar has the
  path), or an optional second row in Modern?
- Q10 Properties key: Alt+Return if the keyboard driver delivers it (to be
  checked on the board), else Ctrl-F3?
- Q11 Per-window toolbar choice remembered across sessions, or only the global
  default?


## 8. Andy's answers (10/12/2026, via the coordinator) - these override sections 3 to 7
1. Toolbar ON by default in Modern AND Classic. Classic gets a Classic-styled
   toolbar, drawn from the real tool sprites (measure them first).
2. Share button opens Properties at the Sharing tab; the quick Share... dialogue
   stays in the menu.
3. Menu changes in BOTH themes: Info folds into Properties; Access becomes a
   "Locked" tick plus Properties (so Classic loses the Access > submenu too).
4. No Copy and Move buttons.
5. Large, Small, Full info only; Owner/Group/Mode columns later, not now.
6. Take ownership and Reset permissions through a NEW narrow Users SWI,
   administrator only, the check done in the module, asking for the admin's own
   password (Run as pattern); recursive through Filer_Action with progress.
7. Path/breadcrumb bar optional in both themes, off by default.
8. Properties key: Alt+Return if the keyboard delivers it distinctly, else
   Ctrl-F3; support both if possible.
9. Toolbar on/off: a global setting on the Configure Filer page, plus a
   per-window toggle that is NOT remembered.
Also: the theme's subtle focus title (light #F8F5E6, dark #3A382F); Permissions
per filing system as the table in 4.2 says; branch includes tcream2 (merged).
Test in QEMU only (Tools/qemu/rq, own RQ_HOME and instance), never the boards.


## 9. What was built (tfprop, 10/12/2026)

### 9.1 The command and the task
- `*FilerProperties [-tab general|permissions|sharing|details] <object> [<object>...]`, a
  command of the Users module (c.module CMD_FILER_PROPERTIES, beside `*Desktop_RunAs`, so that
  it exists on every machine whatever its Choices say: an Alias in PreDesktop would reach only
  new Choices).  It starts `BootResources:!Properties.!Run` as a new task.  Names with spaces
  need quotes; the command line is at most 1000 characters.
- The task is !Properties (Sources/SystemRes/DesktopBoot/Configure, c.propsetup, c.proplayout,
  h.proppage, Properties/Messages; Templates "Properties", "Toolbar" and "Edit" by mkres),
  built to work/Properties/!Properties, which Tools.mkboot puts in !Boot.RO800Hook.Res.  It
  uses the Configure pages' uikit and uipage, so it matches them in both themes.
- One task and one window.  Asked again, a second copy writes its objects to the scrap file
  `<Wimp$ScrapDir>.PropReq`, sends Message_PropOpen (&5AF40) to the first and ends; the window
  shows the new objects and comes to the front.  (A window for each set of objects is not done.)
- What the Filer must call (for tfbar): `OS_CLI "FilerProperties [-tab <tab>] \"<full RISC OS
  name>\" ..."` with the selection's full names: for the File > Properties... item, the
  toolbar's Properties button and Alt+Return / Ctrl-F3; `-tab sharing` for the Share button.
  For the viewer's own folder (nothing selected) pass its directory name.

### 9.2 Users_AdminFileOp (&81E14)
Reason 0 runs and waits, 1 starts a background job, 2 gives its progress, 3 stops it, 4 forgets it
(c.module has the register list).  The caller must be root or in wheel and gives their own
password; the module checks both (a wrong one is &806508 after 2 s, a non-administrator &46D) and
logs every attempt.  It does chown (R3 and R4, -2 meaning the caller's own), chmod (R5 mode, R6
mask) and Locked (R7), or a reset (flag bit 3: 0644 files, 0755 folders and programs, Locked and
set-ID bits cleared), recursively with a folders or files filter.  The self-test (Users_SelfTest,
c.selftest admin_authority) checks: a non-administrator refused, a wrong password refused, no
password refused, the right one accepted, and the walk on a RAM disc tree (every object, files
only, not recursive, Locked set and cleared, reset, owner given, a missing path refused).

### 9.3 What the window knows about a disc
OS_Path 1's +108 word carries what the disc really holds (STAT_HAVE_MODE, _OWNER, _LINKS, _TIMES)
and the mount's nosuid and read-only flags (Kernel h.ospath), so the Permissions tab is shaded
from the kernel's own answer, never from a filing system's name alone (c.proplayout pr_caps; the
host test is `gmake proptest`).  From vfscore and the drivers:
- A format with no mode (FatFS, NTFS, ADFS E/F): mode made from the RISC OS access bits.  One
  public read and one public write serve group and others together, so the Group row mirrors
  Others; Run follows the file type (&E1F) so its column is shaded; no owner, set-ID or sticky.
- ExtFS: exact mode and owner; Locked is made of the write bits, so its tick is shaded.
- ADFS G, RAMFS: exact, independent of Locked.
- ArchiveFS, ISO, ResourceFS and read-only mounts: everything shaded.  Network clients: the
  server's say (note shown).

## 10. Open folders in the same window, and the slim bar (tfilersame, 14/12/2026)

Andy's request: a Configure option "Open folders in the same window", so the Filer can work as
Windows', macOS's and Linux's file managers do, with RISC OS's way kept as the default.

- **The setting.** `Filer$SameWindow` (0 or unset: a window for each folder; 1: the same
  window), set by `*Filer_Folders -NewWindow|-SameWindow` (no switch: says which), which the
  Filer page of Configure writes to `Choices:Boot.PreDesk.FilesSetup` beside `*Filer_Toolbar`
  and runs on Set.  The tick is in Windows > Dragging and clicking.  The task reads the variable
  each time it is asked, so a change takes effect at once; `*Filer_Folders` pokes the task
  (POLL_WORD_FOLDERS_CHANGED) and Configure's Set sends Message_FilerOpenDir -1 as before, and
  either way every toolbar shows or hides Parent at once.
- **Off (the default).** As 5.30: a folder opens a window of its own.  The toolbar has no Parent
  button (Andy: "why would it be"): the bar starts at New folder.  Backspace and the menu's Open
  parent open the parent's window, as 5.30.
- **On.** A Select double click on a folder (or an image), or Return with one folder selected,
  shows that folder in the same window: its title, contents and path bar change, it is scrolled
  to the top, the selection goes, the width, view and sort stay (per window).  The height
  follows the new folder as 5.30's does when a viewer's contents change (s.Recache; h.viewsize,
  18/12/2026, after Andy found a window one row deep for a small folder stayed one row deep for a
  big one): a window showing all of the old folder and shorter than a new viewer is made a new
  viewer's height and cut to the new folder; one the user made taller or that scrolls is left.  A window already
  showing that folder elsewhere is left alone (no jump between windows), so two windows may show
  one folder.  Parent (the toolbar's up arrow), Backspace, Alt+Up and the menu's Open parent go
  to the parent in the same window; Adjust on Parent opens the parent's own window.  Alt+Left and
  Alt+Right go back and forward through the last eight folders the window has shown.  The ways
  to a window of its own stay: Shift double click (fronted where it is if open), Adjust double
  click (which no longer closes the window it came from), and File > Open in new window, which
  is on the menu only with this setting and one folder selected.  Filer_OpenDir from programs and
  the icon bar open or front a window of their own, as before.
- **Slim bar.** Andy found the 50 pixel bar "a bit overpowering": it is now 36 pixels (72 OS
  units at eig 1), with 28 pixel buttons round 20 pixel pictures (Bin.mktoolbar draws them on
  the same 24 grid and reduces them), 4 pixels above and below.  In Modern the bar has no border
  of its own (WF2_NOBORDER), only a hairline under it, so the title bar and the bar read as one
  sheet; Classic keeps its bevelled buttons.

## 11. The network filer's toolbar (tnetfiler, 15/12/2026)

Andy (15/12/2026): "can we do the same with the network filer as we have with the filer itself
- toolbar".  !Network's window (Desktop.Network c.network) has the Filer's toolbar and path bar.

- **One look, one place.** The bar's measurements, its window block, each icon's flags, the
  button layout (with one button held to the right-hand end), the nesting flags and the hit
  tests are KernelLib's `h.filerbar`, plain C with no calls into the OS (as h.drives and
  h.fsbadge).  The Filer's c.toolbar is made from it, and so is !Network's bar, so the two cannot
  drift.  Measured on the Pi 5 in Modern: every glyph, the path text and the hairline at the
  same offsets from the window's corner in both (within the one pixel of the window's edge).
- **Its buttons**, each also on the menu: Connect to server | View, Sort by (dropdowns of Large/Small/Full info and
  Name/Server/Protocol, under the button as the Filer's) | Refresh (every machine asked again)
  | Info (the share's window, as Info >) and Dismount at the right-hand end where the Filer has
  Delete.  New pictures `connect`, `refresh` and `eject` in Bin.mktoolbar's three sets.  No Up
  (Andy, 15/12/2026: "it doesnt do anything"): the list has no parent, so the row is the Filer's
  with Up hidden, as a Filer window at a root has it; measured on the Pi 5, the same 6 pixel
  margin, 30 pixel step in a group and 8 more between groups as the Filer's.
- **The path bar**: "Network", then what the filter shows ("Network > mounted"), the title's
  words; "Network" clears the filter.
- **Settings**: the Filer's own, `Filer$Toolbar` and `Filer$PathBar` (Configure's Filer page),
  read for a new window and followed when they change; Display > Toolbar and Path bar per
  window, not remembered, as the Filer's.
- **Fixed on the way**, in both: the bar's extent is set before it is opened (a window made
  wider at once kept its bar the old width), and the Wimp now draws a sprite icon whose fill was
  taken away whole (c.iconstate), so the Modern hover wash no longer stays on every button the
  pointer has crossed (it did in the Filer too).  c.plugin: `plugin_menu_place` (a menu under a
  button), `plugin_keep_ground` (!Network's list keeps a Filer window's white in Modern, not the
  page grey) and a toolbar pane is no longer given the caret (the Wimp then opened it un-nested
  at the size it was made).
