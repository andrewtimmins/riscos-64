# RiscOS-64

**RISC OS, rewritten in C for 64-bit machines.** RiscOS-64 is an AArch64 operating system that keeps what people value in RISC OS 5 (the desktop, the SWI and module interfaces, the file formats, the speed and the simplicity) and adds what it lacks: multiple cores, pre-emptive threads, modern storage and networking, GPU-accelerated graphics, and the ability to run Linux and Windows programs beside native RISC OS ones. Old RISC OS programs, 26-bit and 32-bit, run unchanged.

It boots on the Raspberry Pi 3B and 3B+ and on the Pinebook Pro, with the Pi 4 and Pi 5 in development.

![Tabbed task window, Paper light theme](Doc/Screenshots/taskwindow-tabs-light.png)

RiscOS-64 is an independent project. It is not associated with RISC OS Open Ltd, which publishes RISC OS 5; the two projects share an interface heritage, not an organisation. See [Licence](#licence) and [Acknowledgements](#acknowledgements).

---

## Contents

- [Highlights](#highlights)
- [Screenshots](#screenshots)
- [Tour](#tour)
- [Search](#search)
- [Notifications and quick settings](#notifications-and-quick-settings)
- [Platforms](#platforms)
- [Improvements over RISC OS 5](#improvements-over-risc-os-5)
- [Architecture](#architecture) and [Classic RISC OS compatibility](#classic-risc-os-compatibility)
- [Features](#features): [core](#core-system), [desktop](#desktop), [storage](#storage), [networking](#networking-and-devices), [phones](#phones), [displays](#displays-and-graphics), [audio](#audio)
- [Subsystems: Linux and Windows programs](#subsystems-linux-and-windows-programs)
- [Developer SDK](#developer-sdk)
- [Project status](#project-status)
- [Building](#building)
- [Contributing](#contributing)
- [Licence](#licence)

---

## Highlights

- **64-bit only, written in C.** AArch64 throughout, with assembler only where C cannot do the job. Built with stock GNU tools plus a handful of our own, kept in this tree.
- **SMP and pre-emptive.** All cores run threads at the core of the kernel. RISC OS programs keep their single-threaded behaviour inside a compatibility domain; native programs use `OS_Thread` and `OS_Futex` directly.
- **The RISC OS 5.30 interface.** SWIs, vectors, services, Wimp messages, module titles and file formats keep their published meanings, so existing knowledge and software carry over.
- **Old programs just run.** A translator runs 26-bit (RISC OS 3 and 4) and 32-bit (RISC OS 5) applications, command-line tools and modules unchanged, on every machine.
- **Search from anywhere.** Press Ctrl-Space (or click the magnifier on the icon bar) and type: applications, Configure pages, folders, files (by name and by contents) and recent files appear as you type, with a calculator and unit converter on top. A search window in every Filer (F3) filters by kind, date and place. See [Search](#search).
- **Linux programs run natively** through the LinuxSubsystem module, with our own Wayland server and Xwayland: GIMP, Inkscape, LibreOffice, Firefox, mpv, Audacity and more, side by side with RISC OS windows.
- **Windows programs** (ARM64) run through Wine, started by a double-click on an `.exe` or `.msi`.
- **3D acceleration.** OpenGL and OpenGL ES through Mesa on the GPU: Panfrost on the Pinebook Pro, vc4/V3D on the Pi.
- **A modern desktop.** The Paper theme in light and dark, the Classic 5.30 look when you want it, a tabbed task window, a Filer with a Bin and undo, notifications, a lock screen, multi-user accounts, search, casting, screen recording and about 40 Configure pages.
- **A real storage stack.** One VFS with POSIX and RISC OS names on one tree; ADFS (including the new G format), FAT/exFAT, NTFS, ext2/3/4, UFS1 and UFS2, software RAID that interoperates with Linux `mdadm`, and network filing from ShareFS, NFS, SMB, SFTP, WebDAV and cloud drives.
- **Phones integrate.** KDE Connect compatible notifications, clipboard, files and SMS; phone storage as a disc; the phone's screen in a window.
- **A developer SDK that makes porting easy:** GCC 16, a musl-based C library with a RISC OS layer, OSLib and RISC_OSLib, `!Studio` (an IDE written for RISC OS), examples, and tools such as `portcheck` and `asmport` for bringing old programs across.

---

## Architecture

RiscOS-64 is not a port of the 32-bit kernel; it is a new kernel that keeps the RISC OS interface. The decisions are written down in [`Doc/Kernel`](Doc/Kernel) and [`Doc/Interface/ABI`](Doc/Interface/ABI).

- **Multi-core and multi-threaded at the kernel level.** The scheduler runs threads on every core, with per-CPU timer threads, deadlines held in hardware timers, 128 KB kernel stacks and an SMP-safe module interface (`module-is-smp-safe` in `cmhg`). Classic single-threaded RISC OS programs run under a single lock, as a compatibility domain on the SMP core.
- **POSIX is the kernel's, not a library's.** Processes and tasks (a chained program keeps its task id), `fork`, signals laid out as Linux's AArch64 ones (so musl needs no translation), job control, POSIX threads, 1024 file descriptors per task with RISC OS handle numbers unchanged, `epoll`, futexes, `mmap`, POSIX paths and permissions are kernel services reached through SWIs. The Open POSIX Test Suite was run against an integration kernel on 17/11/2026: **1664 of 1772 checks passed** (C tests 1528 of 1636, shell tests 136 of 136); the report is a development record, not a certification.
- **Multi-user.** Accounts with user and group ids, an administrator role (`wheel`), home folders owned by their accounts, file ownership and permissions on disc (ADFS G, FAT and the Linux filing systems), `*RunAs`, `su` and `sudo`, password prompts for privileged actions, per-account Choices and keyring, and a lock screen. Everything in a home belongs to its account.
- **No FileCore limits.** Storage follows a Linux-style design: a VFS core in the kernel, block drivers as modules, filing systems as modules (see [Storage](#storage)). ADFS G has long names, large discs, owners, permissions and creation dates, and sits beside the classic E and F formats.
- **Modules carry their own resources:** each module registers its own ResourceFS files and Messages; there is no central messages module.
- **Your own boot, in the open.** The boot sequence is RISC OS 5.30's universal `!Boot` with our additions; every boot step is logged over serial, and nothing starts silently. `TryBoot` lets a test kernel run once and fall back on reset.

---

## Classic RISC OS compatibility

Your existing RISC OS software is not left behind. RiscOS-64 runs it, native 64-bit programs, and Linux programs side by side on one desktop.

- **26-bit and 32-bit programs run unchanged.** A translator (`Sources/Programmer/Translator`) runs RISC OS applications, command-line tools and **modules**, written for RISC OS 3 and 4 (26-bit) or RISC OS 5 (32-bit), on every machine: copy the `!Application` across and double-click it. No recompiling, and no AArch32 code ever runs on the CPU. Translated desktop programs stay co-operative, exactly as on RISC OS 5; native programs are pre-emptive.
- **Alongside native 64-bit programs.** Native applications use the C interfaces, threads and all the cores; translated ones keep the single-threaded behaviour they were written for, inside the compatibility domain. Both share the Wimp, the Filer, the clipboard and the file system, and drag and drop between them.
- **Alongside Linux programs.** Linux applications appear in the same desktop through the LinuxSubsystem. Programs shown running in the project's testing include Firefox, LibreOffice, GIMP, Inkscape, mpv, Audacity and Mousepad (LibreOffice, Mousepad and GIMP on the Pi as well as the Pinebook Pro), and Chromium, VS Code, VLC and KiCad on the Pinebook Pro (see [Subsystems](#subsystems-linux-and-windows-programs)).
- **Your developer workflow carries over.** Programs built with the 32-bit toolchains run on RiscOS-64 through the translator: the Desktop Development Environment (DDE), a separate commercial product that is not included or redistributed here, runs under the translator, so existing developer workflows keep working; GCCSDK output runs the same way. The SDK's own tools use the familiar habits (`c`, `h`, `s` and `o` folders, throwback, desktop front ends for compile, link and make) and the porting tools take you from there to native 64-bit.
- **The same interfaces.** Because SWIs, services, Wimp messages and file formats keep their RISC OS 5.30 meanings, the programmer's guides you already know still apply.

---

## Screenshots

The images below are real screens from the Pinebook Pro, the Raspberry Pi 3 and the QEMU test machine. Each caption says which features are in `main` and which are still in preview branches (see [Project status](#project-status)).

| | |
|---|---|
| ![Tabbed task window, light](Doc/Screenshots/taskwindow-tabs-light.png) <br> **Tabbed task window** with profiles for the `*` prompt, a Unix shell and BBC BASIC (Paper, light). | ![Tabbed task window, dark](Doc/Screenshots/taskwindow-tabs-dark.png) <br> The same window in the dark variant of the Paper theme. |
| ![Filer toolbar, light](Doc/Screenshots/filer-toolbar-light.png) <br> **Filer toolbar** with view, sort, share, search, terminal, properties and Bin buttons (in preview, QEMU capture). | ![Filer toolbar, dark](Doc/Screenshots/filer-toolbar-dark.png) <br> Filer toolbar, path bar and Properties window in the dark theme (in preview, QEMU capture). |
| ![Configure, Modern](Doc/Screenshots/configure-modern.png) <br> **!Configure** in the Paper theme: pages for network, devices, system, accounts and Unix programs, with search. | ![Configure, Classic](Doc/Screenshots/configure-classic.png) <br> The same pages in the **Classic** look, in the style of RISC OS 5.30. |
| ![Desktop widgets](Doc/Screenshots/desktop-widgets.png) <br> **Desktop widgets**: clock and calendar, weather, battery, CPU and memory, network and recent files, in the light Paper theme. | ![Filer toolbar, Classic](Doc/Screenshots/filer-toolbar-classic.png) <br> The **Filer toolbar** in the **Classic** look: 3D buttons, scroll bars and the 5.30 icons. |
| ![Linux programs and theme](Doc/Screenshots/linux-apps-light-dark.png) <br> **Linux programs** (Mousepad, galculator) beside the native Theme page, light and dark, taking the desktop theme. | ![Studio](Doc/Screenshots/studio.png) <br> **!Studio**, the SDK's IDE: project tree, editor, build and problems panels. |
| ![SDK example programs](Doc/Screenshots/sdk-example.png) <br> **SDK example programs** (a drawing window using the Font Manager, a text editor and desktop examples built from `Examples/`). | ![RAID discs page](Doc/Screenshots/raid-discs.png) <br> **Software RAID** on the Discs page, showing a failed member of an array (QEMU capture). |

---

## Tour

Real screens from the Pinebook Pro, with demo files only.

| | |
|---|---|
| ![Desktop search](Doc/Screenshots/search-panel.png) <br> **Desktop search** (Ctrl-Space): apps, folders and files as you type, with a details pane. | ![LibreOffice and KiCad](Doc/Screenshots/linux-apps-together.png) <br> **Linux programs** (LibreOffice Writer and KiCad) running natively in the desktop, with RISC OS window furniture. |
| ![VS Code](Doc/Screenshots/linux-vscode.png) <br> **VS Code** editing a C file beside LibreOffice. | |

---

## Search

Two things find files and settings: the **desktop search panel**, reached from anywhere, and **search in a Filer window**. Both read the same index, which a module called `FileIndex` keeps for each account (`Sources/FileSys/FileIndex`, design in [`Doc/Plans/FileSearch`](Doc/Plans/FileSearch), reference in [`Doc/PRM/3-Desktop/06-Filer.md`](Doc/PRM/3-Desktop/06-Filer.md)).

### The desktop search panel

- **Open it** with Ctrl-Space, with the magnifier at the right of the icon bar, or with `*Search`. Ctrl-F11 also works, and the hot key can be changed.
- **Results as you type**, grouped: a calculator answer first when the words are a sum or a conversion (`15% of 80`, `2^10`, `5 miles in km`, `70 kg`, with UK pints and gallons), then the top hit, **Applications** (the ROM's, `$.Apps`, Linux programs in `$.Apps.Linux` and Windows programs in `$.Apps.Windows`), **Settings** (every Configure page, found by its name, its help and the words on it), **Recent files**, **Folders** and **Files**. Chips narrow it to Everything, Apps, Files or Settings.
- **Keyboard first.** Up and Down move through the rows, Tab jumps to the next group or takes the grey completion, Return opens (a Configure page opens on that page), Ctrl-Return shows the file in its folder, Escape closes. Rows can be dragged into a window like any Filer object.
- **A details pane** shows a large icon or thumbnail, kind, size, where, and the modified and created dates.
- **Beyond files:** Ctrl-. opens an emoji and symbol picker, and Super-V a clipboard history, which is **off until you turn it on** in Configure.

### Search in a Filer window

- **F3** in a Filer window, or **Search...** on its menu, opens "Search in *folder*": a field and filters for Kind (applications, folders, images, documents, music, videos, archives or a file type), Date, Location (this folder and below, your home, the whole disc) and Names or Names and contents. Results are listed with their folder, kind, size and date; click a column head to sort; double-click opens; the menu shows the file in its folder.
- **Space** on a selected file opens a quick preview (pictures, a video frame, a PDF's first page, the start of a text file); Space or Escape closes it.
- The Filer menu's **Find** (a wildcard search of one tree, as in RISC OS 5.30) is still there.

### How it works

- **An index per account.** An Indexer program runs with the person's own user and group ids, so it can only read what that person can read; other accounts' private files are never listed. It reads names, types, sizes and dates, and the distinct words of the first 256 KB of text-like files (this can be turned off). It starts from a saved copy, keeps up to date from the changes FileSwitch reports every few seconds, walks everything again each hour, runs at the lowest priority and pauses on battery.
- **Scope** is the disc your home is on by default, or your home alone ("Scope home"); you can add folders and leave folders out. Settings are on the Configure **Files** page and in `Choices:FileIndex`.
- **From the command line:** `*Find [-names] [-max <n>] <words>`, `*FileIndex` (state of your index), `*FileIndexRebuild`, and a `locate` program for Linux shells. The same search is available to programs as `FileIndex_Search` (SWI chunk `&82700`).

---

## Notifications and quick settings

RISC OS 5.30 has no notification service; RiscOS-64 adds one (`Sources/Desktop/Notify`, reference in [`Doc/PRM/3-Desktop/05-Notifications.md`](Doc/PRM/3-Desktop/05-Notifications.md), design in [`Doc/Plans/Notifications`](Doc/Plans/Notifications)).

- **Pop-ups** appear at the top right (or bottom right or top left, your choice): the program's icon, its name and the time, a bold title, the message, and up to three action buttons such as Reply, Open or Show in Filer. Up to three show at once, newest on top; ordinary ones fade after about six seconds and critical ones stay until you deal with them.
- **The notification list** opens from the clock on the icon bar: the last twelve as cards, each with a close cross, **Clear all**, and **Do not disturb**. An accent dot beside the clock shows that something is unread.
- **Quick settings** open from their own symbol in the status area: tiles for Wi-Fi (showing the network joined), Bluetooth (showing the connected device), dark mode, Do not disturb and battery saver, sliders for volume and, on the Pinebook Pro, brightness, the battery level and a button to Configure.
- **A volume and brightness display** shows for a moment when the media or brightness keys or any slider change the level.
- **Per-program control.** The Configure Desktops page turns pop-ups on or off, chooses where they appear and lists every program that has sent one, each with an on/off switch.
- **Who uses it:** battery low and charged, USB discs added or removed, recordings saved, Bluetooth connections, Wi-Fi joined or lost, finished scheduled jobs and phone messages (with Reply and Dismiss). Any program can send one with the `Notify_Send` SWI (26-bit and 32-bit programs through the translator as well) or `*Notify` from a script; Linux programs use `libnotify` and `notify-send`, which show up as the desktop's own. Classic has plain-window versions in its own colours. (The D-Bus notification service that some Linux programs use directly is not there yet.)

---

## Platforms

| Platform | Status |
|---|---|
| Raspberry Pi 3B and 3B+ | Supported. One image runs on both; the firmware and drivers (Wi-Fi, Bluetooth, wired LAN) are chosen at run time. |
| Pinebook Pro (RK3399) | Supported. All six cores, the panel, keyboard and touchpad, USB, Wi-Fi, sound, battery, sleep on lid close, and Mali GPU. Boots from a microSD card; nothing writes to the eMMC or SPI flash. |
| QEMU `raspi3b` | A fast test machine for software that does not depend on the board's hardware (see [`Doc/Testing/QEMU.md`](Doc/Testing/QEMU.md)). |
| QEMU `virt` | Used by the hypervisor work (in preview). |
| Raspberry Pi 4 and Pi 5 | In development. |

The real boards are the final proof for anything involving drivers, timing, graphics or power; QEMU is for everything else.

---

## Improvements over RISC OS 5

RiscOS-64 targets the RISC OS 5.30 interface, so this is a comparison of what the system is built on and what it adds. "5" means RISC OS 5 as shipped for 32-bit Arm machines.

| Area | RISC OS 5 | RiscOS-64 |
|---|---|---|
| Architecture | 32-bit Arm (AArch32), mostly assembler | 64-bit only (AArch64), written in C |
| Cores | One core in use | SMP: threads scheduled across all cores (4 on the Pi 3, 6 on the Pinebook Pro) |
| Multitasking | Co-operative desktop | Native desktop programs are pre-emptive; co-operative behaviour only for translated 32-bit programs |
| Threads and POSIX | Not at the core | `OS_Thread`, `OS_Futex`, signals, job control, descriptors and POSIX paths as kernel services |
| Old software | Native | 26-bit and 32-bit programs and modules run through a translator on every machine |
| Memory | Limited by 32-bit addressing | 64-bit address space, virtual memory with a page cache |
| Storage | FileCore-based ADFS | A VFS core with filing systems as modules: ADFS (L, D, E, F, E+, F+, and G), FAT12/16/32/exFAT, NTFS, ext2/3/4 with journalling, UFS1 and UFS2 <!-- UFS: confirm finished before the repository goes public -->, archives, RAM discs |
| RAID | None | RAID 0, 1, 5 and 10, Linux `mdadm`-compatible (md v1.2) |
| Networking | IPv4 stack | IPv4 and IPv6, firewall with NAT, WireGuard VPN, SSH and VNC servers, host Wi-Fi supplicant, Bluetooth |
| Network files | Third-party | ShareFS, NFS, SMB, SFTP, WebDAV and cloud drives built in |
| Graphics | CPU rendering | GPU-accelerated OpenGL and OpenGL ES through Mesa; a compositor with GPU effects; several displays |
| Other operating systems' software | None | Linux programs (LinuxSubsystem, Wayland, Xwayland) and Windows ARM64 programs (Wine) |
| Users | Single user | Multi-user accounts, a lock screen, `RunAs`, per-account home folders and permissions |
| Desktop | Classic look | Paper theme (light and dark) and Classic, translucent menus, notifications, search, quick settings |
| Developer tools | Separate commercial and community tools | An in-tree SDK: stock GCC, musl-based CLib, OSLib, RISC_OSLib, an IDE, porting tools and guides |
| Build | Cross-built with RISC OS-specific compilers | Vanilla GNU tools plus our own small tools, built on Linux or macOS |

---

## Features

### Core system

- Kernel written in C for AArch64: SMP scheduler, threads, tasks, signals, timers, virtual memory with a page cache, `fork`, and a debugging interface. Boot logs every step over serial; nothing starts silently.
- The RISC OS 5.30 API: SWIs, vectors, services, Wimp messages and module titles keep their meanings. Where a number is new it is ours and is recorded in [`Doc/Plans/Allocations`](Doc/Plans/Allocations).
- Modules are SMP-safe where they can be: filing systems, drivers and the debugger are modules, not kernel code.
- The translator (`Sources/Programmer/Translator`) runs 26-bit and 32-bit applications and modules.
- ELF programs run at EL0 in their own processes; the kernel claims Linux programs for the LinuxSubsystem.
- Debugging: a Debugger module with RISC OS commands and a GDB stub, remote debugging over the network (`RemoteDebug`), and a serial log.
- Users, Keyring, Scheduler (scheduled jobs), `RunAs`, TryBoot (try a kernel once, then fall back) and a boot-loader Configure page.
- Documentation: [`Doc/Kernel`](Doc/Kernel), [`Doc/Interface`](Doc/Interface) (ABI, programs, graphics, discs and more) and the programmer's reference in [`Doc/PRM`](Doc/PRM) and [`Doc/Reference`](Doc/Reference).

### Desktop

- **Themes.** The Paper theme, light and dark, with accent colours, translucent menus and icon bar, slim scroll bars and a choice of title-bar buttons; or the Classic 5.30 look. Both are first-class.
- **Wimp and Font Manager** written in C: real outline fonts, ColourTrans, Draw and sprites, per-thread Font Manager state, and a compositor.
- **Tabbed task window.** Several shells in one window: the `*` prompt, a Unix shell, BBC BASIC or Python as profiles, with copy and paste, search, a profile editor in Configure, and "open task window here" from the Filer.
- **Filer.** Universal Filer with a Bin that remembers where things came from, with undo; sprite and image previews and thumbnails; a toolbar with a Properties window (general, permissions, sharing and details) and an optional path bar (in preview); file sharing.
- **!Configure.** Native pages for: file sharing, firewall, network, online accounts, SSH server, VNC server, Filer, fonts, help, Pinboard, theme, windows, desktops, Bluetooth, board, camera, controllers, discs, RAM discs, keyboard, microphone, mouse, screen, screen recording, casting, sound, phone, boot, loader, processor, scheduled jobs, spelling, system, time and date, users, accounts, printers, task window, Unix, Wayland and Wine. A search box finds a page.
- **Notifications and quick settings.** A Notify module and `!Notify`, notification actions and replies, quick settings and volume display on the icon bar, and `libnotify`/`notify-send` for Linux programs.
- **Accounts and security.** Multi-user accounts with administrator and standard roles, a lock screen, a first-run wizard, a boot splash, password prompts for privileged actions and a keyring. 
- **Log-in and log-off.** A log-in screen, log-off, and a lock screen that locks without logging off; a first-run wizard creates the first account on a new card; `*RunAs` and the Run as dialogue start a program as another user.
- **Fast user switching.** Switch between signed-in users without logging out: each person's programs keep running, the lock screen lists everyone who is signed in, and a password is asked for on return. <!-- FUS: confirm finished before the repository goes public -->
- **Search and indexing.** A file index with a search panel, spelling and dictionaries.
- **Pinboard and widgets.** Clock, weather, battery, system and network panels on the desktop.
- **Printing.** Printer drivers and print spooler with CUPS-compatible backends for Linux programs, network printers, ink-level reporting, scanners (SANE) and the 5.30 PDumpers for older printers.
- **Camera and microphone** support, screen recording (`!Recorder`: whole screen, an area or a window), and a night-light that warms the display after sunset.

### Storage

- **One VFS.** The kernel has a VFS core (`OS_VFS`). FileSwitch gives the RISC OS filing SWIs on top of it, and `OS_Descriptor`/`OS_Path` give POSIX files on the same tree, so `/FSNAME/DiscName` and `ADFS::HardDisc.$` name the same files. Mode bits and RISC OS access are derived from each other, not duplicated.
- **File change notifications.** Every change is told to the Filer and to anything listening, whoever made it: a Linux program's save appears in an open Filer window at once, as a RISC OS program's always has. Programs subscribe through FSExtend (`changed`, `created`, `deleted`, `renamed`, `info`, for one object or a whole tree, filtered by what the reader may see) or use inotify. Plumbing only: there is nothing to set, so no Configure page.
- **Filing systems, each a module:**
  - **ADFS**: RISC OS's L, D, E, F, E+ and F+ formats, and **G**, RiscOS-64's own format (see [`Doc/Interface/Discs`](Doc/Interface/Discs)), which keeps creation dates, permissions and owners.
  - **FatFS**: FAT12, FAT16, FAT32 and exFAT.
  - **NTFS** (MultiFS-derived, Apache 2.0; no `ntfs-3g` code).
  - **ExtFS**: ext2, ext3 and ext4 read and write, with journal (jbd2) support.
  - **UFS**: UFS1 and UFS2. Reads the main variants (FreeBSD, NetBSD, OpenBSD, 4.4BSD, Solaris on SPARC and x86, NeXTSTEP, Apple UFS) and writes FreeBSD and NetBSD UFS1 and UFS2; understands BSD disklabels, GPT and Sun labels; the Discs page can format a disc as UFS2. <!-- UFS: confirm finished before the repository goes public -->
  - **ArchiveFS**: archives as folders. **RAMFS**: RAM discs. **ResourceFS**: modules carry their own files. **ProcFS**, **PipeFS** and **MTPFS** (phone storage).
  - **FileIndex** for search.
- **Software RAID** (`Sources/HWSupport/RAID`): levels 0, 1, 5 and 10, md v1.2 superblocks and write-intent bitmaps, assembly of arrays made by Linux `mdadm` and the reverse, spares, rebuild and scrub, with a `!RAIDSetup` page under Configure.
- **Block layer** with SD (SDHOST and SDHCI), USB mass storage and an NVMe driver for the Pinebook Pro's PCIe slot (not yet proven on hardware).
- **Disc manager** under Configure: a partition editor and disc status. Growing a disc to fill a larger card at first boot is in preview.
- **Network filing:** ShareFS server and client, NFS, SMB, SFTP, WebDAV, and **CloudFS** for online accounts (such as Dropbox and Box); network discs appear on the icon bar like any other disc.

### Networking and devices

- **TCP/IP:** the Internet module, with IPv4 and IPv6 (neighbour discovery, ICMPv6), DHCP, a name resolver, NAT, a proxy and a **firewall** with per-service rules managed on the Firewall page.
- **Wi-Fi:** drivers for the Pi's and the Pinebook's Broadcom chips, with a chip-independent **host supplicant** (`Sources/Networking/Supplicant`): WPA2 and **WPA3** (SAE), and enterprise 802.1X with EAP-TLS and MSCHAPv2. Known networks are remembered and joined automatically, the supplicant follows roams between access points and group rekeys, a **hotspot** (access point) mode shares the connection, WPS and **Wi-Fi Direct** (P2P, used for casting) are included, and a Network page manages it all.
- **Bluetooth** (`Sources/HWSupport/Bluetooth`): our own host stack on the Pi's and the Pinebook's Broadcom controllers. Implemented in the module's source: HCI over UART, L2CAP, SDP (client and server), secure pairing (SMP and classic) with a persistent store, **Bluetooth Low Energy** and GATT, **HID** and **HID over GATT** (keyboards, mice and gamepads, several at once), and **A2DP** audio to headphones and speakers (AVDTP, SBC) with **AVRCP** remote control. A Bluetooth Configure page and an icon-bar helper manage pairing and connection. Headset microphones (HFP and HSP) are designed and not yet built.
- **WireGuard** VPN (a Network page section; OpenVPN is not supported yet), a system-wide **proxy** setting, **Wake-on-LAN**, **SSH server**, **VNC server** (and an extra VNC display), remote desktop, and **NetTime**.
- **USB:** a full host stack with hubs, keyboards, mice, touchpads, presenters, game controllers and mass storage, several input devices at once.
- **Other hardware:** GPIO, CPU performance and clock control, battery and power key, watchdog, camera, and an I2C tool.
- **Online accounts** for cloud drives, and TLS through the AcornSSL interface on mbedTLS and OpenSSL.

### Phones

- **PhoneLink** (`Sources/Networking/PhoneLink`) speaks the **KDE Connect protocol** (written from the published protocol description; no KDE code), so the existing free KDE Connect app on Android is the phone's half. Pair from either side; the phone appears on the icon bar with its battery.
  - Phone notifications appear on the desktop with Reply and Dismiss.
  - Clipboard sharing in both directions.
  - Send and receive files and links, by drag or the phone's share menu; ring and find my phone.
  - SMS and conversations, media control, remote input (the phone as touchpad and keyboard) and commands the phone may run.
  - A Phone page under Configure; the firewall has a Phone service.
- **MTPFS** mounts an Android phone's storage as a disc over USB (MTP), and Bluetooth OBEX sends files to and from phones.
- **ADB** host module and **!Mirror**: the phone's screen in a window with tap, swipe and typing, a toolbar (Back, Home, Recents, Rotate, Screenshot, Record), using hardware H.264 decode where the board provides it.

### Displays and graphics

- **Multiple displays.** The VDU, kernel and Wimp support a primary display plus further displays, with hot-plug, per display modes and the Display Manager for mode changes (through GraphicsV). Drivers include the Pi's VideoCore/HVS and HDMI, the RK3399's VOP and eDP/DisplayPort, **DisplayLink** USB adapters and docks, and a virtual display for casting.
- **Casting (Miracast, sending).** The Cast module sends the screen to Miracast TVs and PCs over Wi-Fi Direct or the network (MS-MICE), with an encoder, a virtual display and a Casting Configure page. It sends only; receiving is not provided.
- **3D acceleration.** OpenGL and OpenGL ES through Mesa 25.2: **Panfrost** on the Pinebook Pro (Mali-T860, OpenGL 3.1 and GLES 3.1) and **vc4/V3D** on the Pi (OpenGL 2.1 and GLES 2.0, the hardware's limit). `glgears`, SDL2 and SuperTuxKart run on the GPU; programs reach the GPU through `/dev/dri`, libdrm and EGL.
- **GPU desktop.** A retained-buffer compositor with damage tracking, hardware planes where the picture is identical, and GPU-drawn effects. The Pi's HVS and the Pinebook's VOP planes are used; further stages are in development.
- **Hardware video.** A VideoDecode module with a V4L2 interface: H.264 on the Pi's VideoCore and the RK3399 VPU. Work continues on zero-copy display of decoded frames; VideoEncode feeds casting and recording.
- **HDMI audio** and display hot-plug, **night light** that follows the sun, and sleep with the display off.

### Audio

- **SoundStream** mixes, resamples and routes audio for native programs, with drivers for the Pi (including HDMI audio) and the Pinebook (speakers and headphones, 48 kHz) and a sound-input path for microphones.
- **PulseAudio compatibility**: Linux programs use `libpulse` and PortAudio as thin front ends over SoundStream, so there is one mixer, not two.
- **Sound Configure page** with volume, device selection and a microphone page.

---

### And lots more

The small things add up. A selection, each of which has a Configure page, a menu entry or a command:

- **Ctrl-Z in a Filer window** undoes the last delete, move, copy or rename; deletes go to a **Bin** per disc and can be restored from it. Dragging objects can use a solid icon, and the Filer has path and size options.
- **Quick settings, a volume display and a clock** on the icon bar; the icon bar itself is configurable (an Icon bar page).
- **Clipboard** shared between RISC OS programs, Linux programs and, with PhoneLink, your phone.
- **Screenshots** with `*ScreenSave`, and the Recorder for video; a **night light** that warms the display after sunset.
- **Virtual desktops** (up to four, shown from the Task Manager menu and the Desktops page) and **window snapping** to half the screen.
- **A Task Manager** (the Switcher) with memory and CPU use per task.
- **Hibernate** (a Processor page option) and **sleep**, including lid close on the Pinebook Pro; **CPU speed and performance mode** per session; a **low-battery** clock cap; **USB-C power delivery** on the Pinebook Pro.
- **Debian packages:** double-click a `.deb` to install it into the Unix tree.
- **Scheduled jobs:** run a command at a time or interval, with a Scheduled jobs page.
- **Spell checking** as a desktop-wide service, with dictionaries.
- **Keyring:** saved passwords, one store per account, unlocked at log-in.
- **Thumbnails** of images and documents in Filer windows, and sprite previews.
- **Fonts:** the world's font files used as RISC OS fonts, with a Fonts page; the SVG-drawn Paper theme scales cleanly.
- **Cameras:** USB webcams (UVC) with a Camera page and application; **scanners** via a SANE-shaped interface; **game controllers** (USB and Bluetooth) with a Controllers page.
- **Remote:** `!Remote`, a VNC remote-desktop client, and a VNC server so you can reach the machine from elsewhere.
- **Printing** through Configure's Printers page, to local, network and shared printers.
- **Mobile broadband:** USB 4G and 5G dongles as modems (written; no hardware tried yet).
- **Hardware status notes** in the docs say plainly what was tried on a real board and what was not.
- **A first-run wizard**, a boot splash, a RAM discs page, a Board page (GPIO and board options), a Processor page, a Loader page for choosing the kernel the board starts, and a Time and date page with network time.

---

## Subsystems: Linux and Windows programs

RiscOS-64 can run programs built for other systems without recompiling them and without a virtual machine. They run as native tasks, use the same files, network and clipboard as everything else, and appear as ordinary windows on the desktop.

### LinuxSubsystem

- A relocatable module (`Sources/LinuxSubsystem`) that runs **Linux AArch64 binaries**. The kernel recognises a Linux program (the ELF's ABI tag) and routes its system calls to the module, which answers them with CLib's own POSIX translation: files, sockets, threads, signals and the terminal behave as they do for native programs.
- **Static programs** run directly. **Dynamic glibc programs** run as native tasks on CLib's glibc-compatible loader, with Debian's libraries held in `!Unix` and `!UnixGUI`.
- **Wayland and X.** Our own Wayland server is part of the desktop (`Sources/Desktop/WaylandServer`): xdg shell, decorations, popups as menus, subsurfaces, the clipboard, input and resizing. **Xwayland** runs X11 programs. GTK 3, Qt 6, SDL 2 and Electron-style programs work on top.
- **A Unix tree.** `!Unix` is `/usr` for programs: coreutils, bash and dash, GCC, git, Python 3, Perl, Neovim and the rest of a developer's environment; `!UnixGUI` carries the GUI runtime. Each Linux GUI program lives in `$.Apps.Linux` as an application you can double-click.
- **Programs in the tree's recipes** (`Ports`): AbiWord, Audacity, Claws Mail, Evince, Firefox, Foot, Geany, GIMP, Gnumeric, Inkscape, LibreOffice, Lite XL, Mousepad, mpv, Neovim, SuperTuxKart, Doom, Heretic and Hexen ports, and a WebKitGTK browser. Chromium, VS Code, VLC and KiCad have also been run on the Pinebook Pro in testing; their packaging is not yet in `main`.
- **Apps follow your theme.** Light and dark themes, title-bar buttons and fonts carry through to GTK programs. A Wayland Configure page sets how Linux windows are framed.
- **App Store.** `!AppStore` browses and installs packages from a signed repository (`.rpk` packages built by `Ports`), including Debian-derived applications, and Windows applications.
- **`pkg`** installs and updates the Unix tree from the same signed repository.

### Windows programs (Wine)

- **WindowsSubsystem** (`Sources/WindowsSubsystem`) runs **Windows ARM64 programs** through Wine (Debian's, unchanged). Double-clicking an `.exe` or `.msi` starts it; installed programs appear as applications in `$.Apps.Windows`. A Wine Configure page sets the Windows version and per-program settings.
- x86 and x86-64 Windows programs are refused by name for now; they need an x86 emulation layer, which is planned.

### Virtual machines (in preview)

- A **hypervisor** (`OS_Hypervisor`) runs guests at EL2 on the boards, with virtio block, network, input, random and display devices. A **`!VMs`** application and a Virtual Machines Configure page create, start, pause and stop machines.
- Guests proven so far: a RiscOS-64 guest (to its desktop in a few seconds on the Pinebook Pro) and an arm64 Debian guest booting to its installer. A **Linux VM compatibility mode** is planned beside the native LinuxSubsystem (which stays the default): whole distributions, such as Debian, in a virtual machine for programs that need a full Linux kernel, started and marked as such from `!AppStore` and `!VMs`. A RISC OS 5 or older-machine guest through emulation is planned. These are in the `thyp`, `thyp2` and `tvms` branches, not in `main`.

---

## Developer SDK

The SDK makes it easy to write for RiscOS-64 and easy to bring existing software across. It comes in two forms with the same layout: a **board SDK** installed as `$.Developer` on the machine itself, and a **Linux x86-64 cross SDK** (`riscos64-cc`, `riscos64-make`). A makefile written for one builds with the other. The guide is in [`Doc/SDK`](Doc/SDK) (start at [`Doc/SDK/ReadMe`](Doc/SDK/ReadMe)).

- **Stock GNU toolchain**: GCC 16.2 and binutils 2.45 for AArch64, with a specs file and our start-up objects. C and C++ (libstdc++).
- **CLib**: musl 1.2.6 with its system calls made SWIs, plus `libriscos`, the RISC OS layer. One library gives you standard C, POSIX and the whole RISC OS API.
- **OSLib and RISC_OSLib.** OSLib-style typed SWI headers are generated by `swigen` from our own SWI definitions (including those new to RiscOS-64), and RISC_OSLib is ported (Apache 2.0). Porting the real OSLib 7.00 is in preview (`toslib`, 924 of 985 SWIs covered).
- **`swigen`, `cmhg`, `modlink`, `resgen`, `romlink`**: the module tools in [`Tools`](Tools), each a portable C program. `cmhg` reads CMHG files in the standard format and writes AArch64 module headers.
- **`!Studio`**: an IDE for RISC OS written for RiscOS-64: project tree, editor with syntax highlighting, a visual **Designer** for windows, build and Release/Debug configurations, errors by throwback, a terminal and an AI assistant. It runs on the board.
- **Desktop tools**: `!Compiler`, `!Linker` and `!Builder`, plus command-line `cc`, `c++`, `link`, `make`, `ar`, `strip`, `nm` and `objdump`.
- **Makefile helpers**: `CUtil`, `CApp`, `CModule` and `CLibrary`.
- **Examples** in [`Examples`](Examples): Hello, desktop applications, Window, Editor, drag and drop, files, graphics, sound, threads, POSIX, modules, networking (`Fetch`), C++, OSLib and RISC_OSLib demos, one program per chapter of the guide.
- **Porting old RISC OS programs**: `portcheck` finds what a 32-bit source needs changed; **`asmport`** (`Examples/AsmPort`) turns ARM assembler into C; and DDE-style command-line front ends (`ddecc`, `ddelink`, `amu`, `ddeproject`), written from scratch and containing nothing from the commercial Acorn DDE, accept familiar project files. Binaries need no porting at all: the translator runs them.
- **Porting Linux and BSD programs**: pkg-config, a CMake toolchain file, an autoconf `config.site` and a Meson cross file are provided, and chapter 18 explains typed file names. About 170 recipes in `Ports` show real examples, from libraries to GIMP and LibreOffice.
- **Native examples of ported apps**: `Draw`, `Paint` and `Chars` have been ported to the C interfaces (in preview).
- **Debugging**: the Debugger module, a GDB stub, throwback, and a remote debug protocol (`rd`).
- **Documentation**: the SDK guide (18 chapters), the interface documents in `Doc/Interface`, and a programmer's reference manual.

---

## Project status

RiscOS-64 is under active development. This README describes `main` unless it says otherwise.

**In `main` and running on the boards:** the kernel, both HALs, the module set listed above, the desktop, Paper and Classic themes, the tabbed task window, ADFS (E, F and G), FAT, NTFS, ExtFS, ArchiveFS, RAMFS, RAID, the network filing systems, networking, Wi-Fi and Bluetooth, PhoneLink, ADB and MTP, casting, screen recording, the LinuxSubsystem, Wayland, Xwayland, Wine, Mesa on both boards, the SDK, `!Studio`, `asmport`, and the App Store.

**In preview** (work on branches, installed on the Pinebook Pro for testing, not yet merged): the hypervisor and `!VMs` (`thyp`, `thyp2`, `tvms`, `tpbvm`); zram swap (`merge-zram`); the Filer toolbar and Properties window (`tfbar`, `tfprop`); a round of kernel, ADFS and drawing fixes (`tport`); growing a disc to fill the card (`tgrow`); the real OSLib 7.00 port (`toslib`); the native `Draw`, `Paint` and `Chars` (`tapps`).

**In development or planned:** UFS (`tufs`, in progress); the Raspberry Pi 4 and Pi 5; an x86 layer for Windows programs; RISC OS 5 and old-machine emulation in `!VMs`; further stages of the GPU compositor and zero-copy hardware video.

Known limits: the Pi 3's GPU supports OpenGL 2.1 and GLES 2.0 only; casting sends but does not receive; hardware video decode is not yet complete at 1080p on every board. Compatibility with every RISC OS program is not guaranteed, and the SDK's [`Doc/SDK/15-Gaps`](Doc/SDK/15-Gaps) lists what the SDK does not have yet.

---

## Building

**Start with [BUILDING.md](BUILDING.md):** three commands from a fresh clone to a ROM and a card's `!Boot`, and one more for a card image:

```
./build doctor            # what this machine is missing, and how to install it
./build toolchain         # GCC 16.2 for aarch64-elf with the SDK runtime
./build pinebook          # or pi3, or pi5
./build image pinebook    # or pi
```

The rest of this section is what `./build` runs, for working on one part. You need a Linux or macOS host with:

- GCC 16.2 and binutils for `aarch64-elf` with the SDK runtime (crtbegin, crtend, libgcc and libstdc++ built on CLib), which `./build toolchain` installs; a stock `aarch64-elf` toolchain, such as Homebrew's, lacks the runtime, and one configured `--disable-tls` does not work;
- GNU make 4 or later (`gmake` on macOS);
- a host C compiler, for the tools in `Tools`;
- Python 3, for the card image and package tools;
- QEMU, if you want to run it without a board.

Build the tools and run their tests first:

```
gmake -C Tools            # tools into Tools/work/bin
gmake -C Tools test
```

### Raspberry Pi 3 and 3B+

```
cd Images/BCM2837
gmake                     # kernel8.img: HAL, kernel and ROM modules
gmake run                 # boot it in QEMU's raspi3b (Ctrl-A X to quit)
gmake test                # boot it in QEMU and check the boot log and fault tests
gmake image               # an SD card image (see Doc/Testing/CardImage)
```

`gmake image` builds the card's parts (the SDK, the App Store and the Unix tree) first; the Unix and GUI trees come from the ports build (`gmake ports` in `Ports`, which is long).

### Pinebook Pro

```
cd Images/RK3399
gmake                     # work/Image
gmake boot                # the card's !Boot in work/disc
gmake card                # a whole-card image, .img and .img.xz
```

Write the image to a microSD card; the Pinebook Pro's own U-Boot finds `boot.scr` on it. Serial console details and how to go back to your existing system are in [`Images/RK3399/ReadMe`](Images/RK3399/ReadMe). A card of 8 GB or more is recommended for the full image.

### QEMU for development

`Tools/qemu/rq` runs numbered QEMU instances for parallel testing: `rq build`, `rq start 1 --wait`, `rq shot 1 file.png`, `rq rd 1 cmd 'Echo hello'`, `rq stop 1`. See [`Doc/Testing/QEMU.md`](Doc/Testing/QEMU.md) for what QEMU can and cannot prove.

### Where to read first

- [`Doc/Kernel`](Doc/Kernel) (what the kernel is) and [`Doc/Interface/ABI`](Doc/Interface/ABI) (how code talks to it);
- [`Doc/Interface/Programs`](Doc/Interface/Programs) (everything the kernel offers programs);
- [`Doc/SDK`](Doc/SDK) (writing and porting programs);
- [`Doc/Plans`](Doc/Plans) (the design of each feature, with status).

---

## Contributing

Contributions are welcome: code, drivers, ports of software, documentation, testing on real hardware and bug reports.

- Read the relevant design in `Doc/Plans` first, and the interface documents before changing an interface. The aim is to port the *mechanism*, not the name: the published interface is the contract, the insides are ours.
- Work on a branch and keep changes small. Add or update tests where there are any (`gmake test`), and run the whole suite after changes to shared code (`Tools/mk`, linker scripts, the libraries).
- Test on a real board where drivers, graphics or timing are involved; QEMU does not prove those.
- Write from published interface descriptions and your own code. Do not copy or quote the commercial Acorn DDE, and say where any third-party code comes from and under which licence.
- Use British English in documents and no emojis.
- A user-visible feature should have a Configure page or an extension to an existing application, not only `*` commands.

Please open an issue to discuss larger work before starting.

---

## Licence

The project's own code is licensed under the **Apache License 2.0** ([`LICENSE`](LICENSE), with [`NOTICE`](NOTICE)). It includes work from RISC OS Open Ltd's RISC OS 5 sources and third-party components under their own licences: permissive ones (MIT, BSD, zlib and similar) are built in, and the GPL and LGPL programs of the Unix and Windows software (`!Unix`, `!UnixGUI`, Wine and U-Boot) are separate programs that run on the system, shipped with their licences and a source offer. The web browser, !Web, decodes video and audio with FFmpeg (LGPL-2.1-or-later), which is part of `!Unix` as shared libraries and the small `ladybird-avcodec` helper (`Ports/recipes/ffmpeg-ladybird`); !Web's own programs contain no FFmpeg code, and without `!Unix` web pages play no video or audio. [`Licensing`](Licensing) explains how the system is licensed and what a distributor must do, and [`Doc/Licences`](Doc/Licences) holds the notices and the audit, including items still to be settled before a release. The NTFS filing system is Andy Timmins's own code, licensed to the project under Apache 2.0.

## Acknowledgements

RiscOS-64 is an independent project and is not affiliated with, endorsed by or associated with RISC OS Open Ltd. RISC OS 5 is published by RISC OS Open Ltd under the Apache Licence 2.0; its sources are the reference for how RISC OS behaves, and the project is grateful to the people who built RISC OS over the decades, including Acorn Computers, Pace, Castle, Tematic and the RISC OS Open community. Thanks also to the authors of musl, Mesa, Wayland, Wine, GCC, QEMU, OSLib, KDE Connect and scrcpy, whose published work this project builds on or interoperates with. Other product names are the property of their owners.
