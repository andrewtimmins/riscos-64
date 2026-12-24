# RiscOS-64

**RISC OS, rewritten in C for 64-bit machines.** RiscOS-64 (RISC OS 8.00) is an AArch64 operating system that keeps what people value in RISC OS 5 (the desktop, the SWI and module interfaces, the file formats, the speed and the simplicity) and adds what it lacks: multiple cores, pre-emptive threads, modern storage and networking, GPU-accelerated graphics, and the ability to run Linux and Windows programs beside native RISC OS ones. Old RISC OS programs, 26-bit and 32-bit, run unchanged.

It runs on the Raspberry Pi 3B, 3B+ and Pi 5 (one card image for all three) and on the Pinebook Pro.

![The Paper desktop on the Pinebook Pro: a Filer window with its toolbar, and the clock, weather, battery, system, network and recent-files widgets](Doc/Screenshots/desktop-paper.png)

RiscOS-64 is copyright RISC OS Developments Ltd. It is an independent project and is not associated with RISC OS Open Ltd, which publishes RISC OS 5; the two projects share an interface heritage, not an organisation. See [Licence](#licence) and [Acknowledgements](#acknowledgements).

---

## Contents

- [Download](#download) and [What's new](#whats-new-in-this-release)
- [Highlights](#highlights)
- [Architecture](#architecture) and [Classic RISC OS compatibility](#classic-risc-os-compatibility)
- [Screenshots](#screenshots) and [Tour](#tour)
- [Search](#search)
- [Notifications and quick settings](#notifications-and-quick-settings)
- [Oak, the AI assistant](#oak-the-ai-assistant)
- [International text and UTF-8](#international-text-and-utf-8)
- [Platforms](#platforms)
- [Improvements over RISC OS 5](#improvements-over-risc-os-5)
- [Features](#features): [core](#core-system), [desktop](#desktop), [storage](#storage), [networking](#networking-and-devices), [phones](#phones), [displays](#displays-and-graphics), [audio](#audio), [and lots more](#and-lots-more)
- [Subsystems: Linux and Windows programs](#subsystems-linux-and-windows-programs)
- [Developer SDK](#developer-sdk)
- [Project status](#project-status)
- [Building](#building)
- [Contributing](#contributing)
- [Licence](#licence) and [Acknowledgements](#acknowledgements)

---

## Download

Releases are on the [GitHub Releases page](https://github.com/andrewtimmins/riscos-64/releases). The current release is **RISC OS 8.00, `v8.00-23122026`**: see [What's new](#whats-new-in-this-release) for what it adds. Each release has:

- **A Raspberry Pi SD card image** (`.img.xz`). The same card starts the Pi 3B, the Pi 3B+ and the Pi 5.
- **A Pinebook Pro SD card image** (`.img.xz`). It boots from the microSD slot through the Pinebook's own U-Boot and leaves the SPI flash alone. The eMMC is not needed to start it; once running, the eMMC is an ordinary disc you can read and write (see [Platforms](#platforms)).
- **A QEMU kit**: a Pi 3 kernel and a start script that runs the Pi card image in `qemu-system-aarch64 -M raspi3b`, with a USB tablet so the pointer follows the host's.
- **Signed update packages**: one for each board, each the whole system as a new card has it (the kernel, `!Boot` with `!Unix` and `!UnixGUI`, and the applications), leaving the person's own files and choices alone. `riscos64-release.json` and its `.sig` list the Pi 3 and Pi 5 packages, which **Update RISC OS** on Configure's System page finds and installs; any package can also be dragged onto the System page. A Pinebook Pro card from 19/12/2026 has too small a firmware partition to update in place, so it is rewritten from the new card image: the release notes give the steps to keep your files.
- **The cross toolchain** for x86-64 Linux (GCC 16.2.0 and binutils 2.47, with their source), the same one `./build toolchain` installs.

Card images from `v8.00-23122026` have a 512 MiB firmware partition (partition 1), room for the kernels, their fallbacks and a trial copy for years of updates.

### Installing and updating

**New users:** write the card image for your board (below) and start from it. A wizard creates the first account; Escape skips it with a default account.

**Pi 3, Pi 3B+ and Pi 5 from 19/12/2026:** open Configure's System page and choose **Update RISC OS**, or download `riscos64-update-BCM2837-....tar` (Pi 3) or `riscos64-update-BCM2712-....tar` (Pi 5) and drag it onto the System page. It needs about 6 GB free on the hard disc. The board restarts twice: once to try the new kernel and finish the update, once into it. The release notes cover a card whose firmware partition is too small, and what to do if no "RISC OS updated" notice appears.

**Pinebook Pro from 19/12/2026:** that card's firmware partition (64 MiB) cannot hold the new kernel beside the old one. Copy Home, Users, Public and `!Boot.Choices` to a USB stick, write the new card image, and copy them back; the release notes give the steps. Cards from this release on update in place.

Write a card image to a card of **8 GB or more** with Raspberry Pi Imager or balenaEtcher (both take the `.img.xz` as it is), or from a Linux shell with `xzcat image.img.xz | sudo dd of=/dev/sdX bs=4M conv=fsync` (check the device name first: `dd` overwrites whatever it is given). On the first start a wizard creates the first account.

The cards carry RiscOS-64, its own applications (among them the **!Web** browser), the Configure pages and the classic RISC OS 5.30 applications. They carry **no Linux or Windows applications**: the runtimes for them (`!UnixGUI` and `!Win`) are there, and `$.Apps.Linux` and `$.Apps.Windows` are empty, ready for the programs you choose to install with `!AppStore`.

---

## What's new in this release

Since the previous build on GitHub (19/12/2026):

- **!Web, a native web browser.** A RISC OS application in front of the engine of the open-source Ladybird browser, on every card and every board. It has the familiar RISC OS menus and dialogue boxes, a toolbar, Hotlist, History, Find, Save as and a Downloads window, and its Choices are a Configure-style window: home page, search engines, privacy, cookies, a proxy (the system's by default) and more. Chinese, Japanese and Korean text draws, with the Noto CJK fonts it carries. Video plays with sound: on the Pi 5 an H.264/AAC film trailer played at 24 frames a second and a VP9/Opus clip at 60, with no dropped frames. The browser shares its picture of the page with the engine instead of copying it, so scrolling is smooth: on the Pi 5 a long test page went from 8 to 10 frames a second to 31 to 35, and the BBC News site scrolls at 28 to 47.
- **Wi-Fi and Bluetooth in one click.** Each has a single icon on the icon bar; clicking it opens a panel. Wi-Fi shows the signal, the network you are on and the ones in range, and joins a new one with its password; Bluetooth shows the devices connected (with their battery), pairs new ones, connects and disconnects paired ones, and sends a file dropped on a device. Configure's Network page keeps the list of remembered Wi-Fi networks, in the order they are joined.
- **Online accounts: sign in once, for every program.** Add a Microsoft, Google, Dropbox, pCloud or Box account, or a mail or calendar server, once, and every program that needs it (the cloud drives, mail, calendars, your own programs) can use it. The first time a program asks, a box names the program, the account and what it wants, and nothing is shared until you allow it. Passwords and long-lived keys stay in your keyring; programs only ever get short-lived access. Links open in the program chosen for each kind of address, through the RISC OS 5.30 URL handler interface.
- **Faster drawing.** Sprite plotting uses the processor's NEON vector unit where every core has it: masked sprites draw 1.3 to 2.5 times faster on the Pi 5, sprites drawn through a colour table 1.5 to 1.8 times, and translucent ones 3.5 to 4.1 times, for every program with no change to it.
- **Faster start.** On the Pinebook Pro, module starts that waited for each other no longer do, about 2.3 seconds in all; the boot splash's first frame and the clearing of memory before the memory manager starts are faster on every board.
- **Better FAT and exFAT discs.** Large folders are indexed in memory: making a file in a FAT32 folder of 3,000 files went from 1,154 disc reads to 9. exFAT folders written by Windows and Linux in one run are read in full (a listing used to stop at 42 files), and two faults that could leave an exFAT folder looking damaged to other systems are mended.
- **A command line that edits.** The `*` prompt has line editing and history (LineEditor, in every board's ROM), cursor keys work from a serial terminal, the task window brings back earlier lines in an ANSI window, and Ctrl-C reaches a job in a Unix shell's task window.
- **Steadier NVMe on the Pi 5.** A drive on the M.2 HAT that stops answering is recovered on its own (its slot is power-cycled and the drive reset) instead of being lost.
- **Reliability.** A kernel deadlock when cancelling a thread, a hang in the kernel's I/O rings and several Wimp lock faults are fixed; Wi-Fi rejoins and DHCP renewals are more robust after a link drops.
- **For programs being ported:** `vfork`, sealed `memfd` files, `prctl`, edge-triggered `epoll`, `SEEK_DATA` and `SEEK_HOLE`, and native threads that may use the C library freely. The browser's engine is among the programs that use them.
- **Updates that finish themselves, all or nothing.** An update package is the whole system, as a new card has it. Installing it checks the hard disc's room first, then starts the new kernel once as a trial. Early in that trial start, before the desktop, the System updater checks every file against the package's signed list ("checking files 40%" on screen and over serial), then puts the new system in place by renaming, so the disc is either all old or all new. The old parts are kept in `$.Scratch.BootBackups`. If a part is in use, nothing changes and the computer restarts to try again, at most twice. If the firmware's partition has no room for the trial, the fallback kernel moves to `!Boot.Resources.Kernels`, and a notice says so.
- **The Pinebook Pro's SD card recovers by itself.** A card that stops answering, as could happen during a very large copy, is brought back at a slightly lower speed instead of needing the computer switched off and on.
- **A watchdog restart always starts again from the card.** If the computer stops and the hardware watchdog restarts it, the SD card is first put back as the start-up firmware expects it (Pinebook Pro and Pi 5).
- **The desktop.** Volume, Search, Printers and PhoneLink have status icons on the icon bar in both looks (Classic's drawn in the RISC OS 5.30 manner), and the wallpapers are redrawn with crisp edges.

---

## Highlights

- **64-bit only, written in C.** AArch64 throughout, with assembler only where C cannot do the job. Built with stock GNU tools plus a handful of our own, kept in this tree.
- **SMP and pre-emptive.** All cores run threads at the core of the kernel. RISC OS programs keep their single-threaded behaviour inside a compatibility domain; native programs use `OS_Thread` and `OS_Futex` directly.
- **The RISC OS 5.30 interface.** SWIs, vectors, services, Wimp messages, module titles and file formats keep their published meanings, so existing knowledge and software carry over.
- **Old programs just run.** A translator runs 26-bit (RISC OS 3 and 4) and 32-bit (RISC OS 5) applications, command-line tools and modules unchanged, on every machine.
- **Oak, an AI assistant that runs on the machine.** Press Super+O and ask: Oak answers from a language model running on the computer's own processors, and can find and open files, start programs, change settings, set alarms and, if you allow it, work the desktop for you. Nothing you ask leaves the machine (Pi 5 and Pinebook Pro; it needs 2 GB of memory). See [Oak, the AI assistant](#oak-the-ai-assistant).
- **Text in any alphabet, when you want it.** An optional UTF-8 mode for text and file names across the Font Manager, Wimp and Filer, with fallback fonts so Chinese, Japanese, Korean, Greek and Cyrillic draw, and 29 keyboard layouts. See [International text and UTF-8](#international-text-and-utf-8).
- **A native web browser.** `!Web` puts RISC OS menus, windows and Choices in front of the engine of the open-source Ladybird browser: modern sites, video with sound, downloads and text in any alphabet, on every board, with no Linux runtime needed. See [What's new](#whats-new-in-this-release).
- **Search from anywhere.** Press Ctrl-Space (or click the magnifier on the icon bar) and type: applications, Configure pages, folders, files (by name and by contents) and recent files appear as you type, with a calculator and unit converter on top. See [Search](#search).
- **Linux programs run natively** through the LinuxSubsystem module, with our own Wayland server and Xwayland, side by side with RISC OS windows. You install the ones you want (Debian's arm64 packages, through `!AppStore`); none come on the card.
- **Windows programs** (ARM64) run through Wine, started by a double-click on an `.exe` or `.msi`.
- **3D acceleration.** OpenGL and OpenGL ES through Mesa on the GPU: Panfrost on the Pinebook Pro, vc4 on the Pi 3 and v3d on the Pi 5.
- **A modern desktop.** The Paper theme in light and dark, the Classic 5.30 look when you want it, a tabbed task window, a Filer with a toolbar, a Bin and undo, notifications, a lock screen, multi-user accounts with fast user switching, search, casting, screen recording and more than 40 Configure pages.
- **Updates and crash reports built in.** The System page checks the project's GitHub releases and installs a signed update, trying the new kernel once before keeping it; a crash reporter says when a program or module stops and can open a pre-filled GitHub issue.
- **A real storage stack.** One VFS with POSIX and RISC OS names on one tree; ADFS (including the new G format), FAT/exFAT, NTFS, ext2/3/4, Btrfs, UFS1 and UFS2, CD and DVD images, software RAID that interoperates with Linux `mdadm`, and network filing from ShareFS, NFS, SMB, SFTP, WebDAV and cloud drives.
- **Security built in.** Whole-disc encryption (LUKS2, which Linux's `cryptsetup` also opens), and a Security page whose protections, on unless turned off, stop a failing module or a misbehaving program from taking the machine down, while old programs run as they always did.
- **Phones integrate.** KDE Connect compatible notifications, clipboard, files and SMS; phone storage as a disc; the phone's screen in a window.
- **A developer SDK that makes porting easy:** GCC 16, a musl-based C library with a RISC OS layer, OSLib 7.00 and RISC_OSLib, `!Studio` (an IDE written for RISC OS), examples, and tools such as `portcheck` and `asmport` for bringing old programs across.

---

## Architecture

RiscOS-64 is not a port of the 32-bit kernel; it is a new kernel that keeps the RISC OS interface. The decisions are written down in [`Doc/Kernel`](Doc/Kernel) and [`Doc/Interface/ABI`](Doc/Interface/ABI).

- **Multi-core and multi-threaded at the kernel level.** The scheduler runs threads on every core, with per-CPU timer threads, deadlines held in hardware timers, 128 KB kernel stacks and an SMP-safe module interface (`module-is-smp-safe` in `cmhg`). Classic single-threaded RISC OS programs run under a single lock, as a compatibility domain on the SMP core.
- **POSIX is the kernel's, not a library's.** Processes and tasks (a chained program keeps its task id), `fork`, signals laid out as Linux's AArch64 ones (so musl needs no translation), job control, POSIX threads, 1024 file descriptors per task with RISC OS handle numbers unchanged, `epoll`, futexes, `mmap`, POSIX paths and permissions are kernel services reached through SWIs. The Open POSIX Test Suite was run against an integration kernel on 17/11/2026: **1664 of 1772 checks passed** (C tests 1528 of 1636, shell tests 136 of 136); the report is a development record, not a certification.
- **Multi-user.** Accounts with user and group ids, an administrator role (`wheel`), home folders owned by their accounts, file ownership and permissions on disc (ADFS G, FAT and the Linux filing systems), `*RunAs`, `su` and `sudo`, password prompts for privileged actions, per-account Choices and keyring, a lock screen and fast user switching. Everything in a home belongs to its account.
- **No FileCore limits.** Storage follows a Linux-style design: a VFS core in the kernel, block drivers as modules, filing systems as modules (see [Storage](#storage)). ADFS G has long names, large discs, owners, permissions and creation dates, and sits beside the classic E and F formats.
- **Modules carry their own resources:** each module registers its own ResourceFS files and Messages; there is no central messages module.
- **Your own boot, in the open.** The boot sequence is RISC OS 5.30's universal `!Boot` with our additions; every boot step is logged over serial, and nothing starts silently. `TryBoot` lets a test kernel run once and fall back on reset.

---

## Classic RISC OS compatibility

Your existing RISC OS software is not left behind. RiscOS-64 runs it, native 64-bit programs, and Linux programs side by side on one desktop.

- **26-bit and 32-bit programs run unchanged.** A translator (`Sources/Programmer/Translator`) runs RISC OS applications, command-line tools and **modules**, written for RISC OS 3 and 4 (26-bit) or RISC OS 5 (32-bit), on every machine: copy the `!Application` across and double-click it. No recompiling, and no AArch32 code ever runs on the CPU. Translated desktop programs stay co-operative, exactly as on RISC OS 5; native programs are pre-emptive. Translated programs always see Latin-1 text and file names, whatever alphabet the desktop uses.
- **Alongside native 64-bit programs.** Native applications use the C interfaces, threads and all the cores; translated ones keep the single-threaded behaviour they were written for, inside the compatibility domain. Both share the Wimp, the Filer, the clipboard and the file system, and drag and drop between them.
- **Alongside Linux programs.** Linux applications you install appear in the same desktop through the LinuxSubsystem (see [Subsystems](#subsystems-linux-and-windows-programs)).
- **Your developer workflow carries over.** Programs built with the 32-bit toolchains run on RiscOS-64 through the translator: the Desktop Development Environment (DDE), a separate commercial product that is not included or redistributed here, runs under the translator, so existing developer workflows keep working; GCCSDK output runs the same way. The SDK's own tools use the familiar habits (`c`, `h`, `s` and `o` folders, throwback, desktop front ends for compile, link and make) and the porting tools take you from there to native 64-bit.
- **The same interfaces.** Because SWIs, services, Wimp messages and file formats keep their RISC OS 5.30 meanings, the programmer's guides you already know still apply.

---

## Screenshots

Real screens from the Pinebook Pro, the Raspberry Pi 3 and the QEMU test machine.

| | |
|---|---|
| ![Tabbed task window, light](Doc/Screenshots/taskwindow-tabs-light.png) <br> **Tabbed task window** with profiles for the `*` prompt, a Unix shell and BBC BASIC (Paper, light). | ![Tabbed task window, dark](Doc/Screenshots/taskwindow-tabs-dark.png) <br> The same window in the dark variant of the Paper theme. |
| ![Filer toolbar, light](Doc/Screenshots/filer-toolbar-light.png) <br> **Filer toolbar** with view, sort, share, search, terminal, properties and Bin buttons (QEMU capture). | ![Filer toolbar, dark](Doc/Screenshots/filer-toolbar-dark.png) <br> Filer toolbar, path bar and Properties window in the dark theme (QEMU capture). |
| ![Configure, Modern](Doc/Screenshots/configure-modern.png) <br> **!Configure** in the Paper theme: pages for network, devices, system, accounts and Unix programs, with search. | ![Configure, Classic](Doc/Screenshots/configure-classic.png) <br> The same pages in the **Classic** look, in the style of RISC OS 5.30. |
| ![Desktop widgets](Doc/Screenshots/desktop-widgets.png) <br> **Desktop widgets**: clock and calendar, weather, battery, CPU and memory, network and recent files, in the light Paper theme. | ![Filer toolbar, Classic](Doc/Screenshots/filer-toolbar-classic.png) <br> The **Filer toolbar** in the **Classic** look: 3D buttons, scroll bars and the 5.30 icons. |
| ![Linux programs and theme](Doc/Screenshots/linux-apps-light-dark.png) <br> **Linux programs** (Mousepad, galculator, installed for testing) beside the native Theme page, light and dark, taking the desktop theme. | ![Studio](Doc/Screenshots/studio.png) <br> **!Studio**, the SDK's IDE: project tree, editor, build and problems panels. |
| ![SDK example programs](Doc/Screenshots/sdk-example.png) <br> **SDK example programs** (a drawing window using the Font Manager, a text editor and desktop examples built from `Examples/`). | ![RAID discs page](Doc/Screenshots/raid-discs.png) <br> **Software RAID** on the Discs page, showing a failed member of an array (QEMU capture). |

---

## Tour

Real screens from the Pinebook Pro, with demo files only. The Linux programs shown were installed for testing; they are not on the card.

| | |
|---|---|
| ![Desktop search](Doc/Screenshots/search-panel.png) <br> **Desktop search** (Ctrl-Space): apps, folders and files as you type, with a details pane. | ![LibreOffice and KiCad](Doc/Screenshots/linux-apps-together.png) <br> **Linux programs** (LibreOffice Writer and KiCad) running natively in the desktop, with RISC OS window furniture. |
| ![VS Code](Doc/Screenshots/linux-vscode.png) <br> **VS Code** editing a C file beside LibreOffice. | |

---

## Search

Two things find files and settings: the **desktop search panel**, reached from anywhere, and **search in a Filer window**. Both read the same index, which a module called `FileIndex` keeps for each account (`Sources/FileSys/FileIndex`, design in [`Doc/Plans/FileSearch`](Doc/Plans/FileSearch), reference in [`Doc/PRM/3-Desktop/06-Filer.md`](Doc/PRM/3-Desktop/06-Filer.md)).

### The desktop search panel

- **Open it** with Ctrl-Space, with the magnifier at the right of the icon bar, or with `*Search`. Ctrl-F11 also works, and the hot key can be changed.
- **Results as you type**, grouped: a calculator answer first when the words are a sum or a conversion (`15% of 80`, `2^10`, `5 miles in km`, `70 kg`, with UK pints and gallons), then the top hit, **Applications** (the ROM's, `$.Apps`, and the Linux and Windows programs installed in `$.Apps.Linux` and `$.Apps.Windows`), **Settings** (every Configure page, found by its name, its help and the words on it), **Recent files**, **Folders** and **Files**. Chips narrow it to Everything, Apps, Files or Settings.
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
- **Who uses it:** battery low and charged, USB discs added or removed, recordings saved, Bluetooth connections, Wi-Fi joined or lost, finished scheduled jobs, crash reports and phone messages (with Reply and Dismiss). Any program can send one with the `Notify_Send` SWI (26-bit and 32-bit programs through the translator as well) or `*Notify` from a script; Linux programs use `libnotify` and `notify-send`, which show up as the desktop's own. Classic has plain-window versions in its own colours. (The D-Bus notification service that some Linux programs use directly is not there yet.)

---

## Oak, the AI assistant

**Oak** is the assistant built into RISC OS 8 (the name is a nod to Acorn). It runs a small language model on the computer itself: there is no cloud service, no account and no subscription, and what you ask is not sent anywhere. Under the desktop everything is plainly called AI: the `AI` module, its `AI_*` SWIs, the `*AI` commands, `!Boot.Resources.!AI` and the AI page in Configure. Design in [`Doc/Plans/AI.md`](Doc/Plans/AI.md), reference in [`Doc/PRM/3-Desktop/13-AI.md`](Doc/PRM/3-Desktop/13-AI.md).

- **Ask from anywhere.** Super+O (the logo key and O) opens a small box in the middle of the screen; type a question and press Return. `!Oak` on the icon bar opens the full chat window, where the answer appears as it is written. Oak can start when you log in (a per-person tick on the AI page).
- **It does things, not only talks.** Oak has tools to find, read and open files, reopen recent ones, start applications, read and change settings, open a Configure page, set the theme, wallpaper and volume, report Wi-Fi, Bluetooth, battery and system state, take a screenshot, list tasks, search the help, set and cancel alarms in `!Alarm`, and shut down or restart. Anything that changes the machine asks first in an **"Oak wants to..."** box (Allow, Allow for this session, Don't allow), and each tool can be turned off on the AI page.
- **Desktop control, if you switch it on.** Oak can work the desktop for you: it finds windows, buttons and menu items by what they say and clicks, chooses and types as a person would. It is off by default and set per person; every action is asked about, a banner shows while it is in control and Escape stops it at once; it never types into a password field and never touches programs you exclude; every step is logged.
- **Built into the desktop.** "Ask Oak about this file" in the Filer's menu summarises or explains a file, and in `!Help` Super+H has Oak explain the help message on show in plain English. Any application can do the same with the `Message_AIAskOak` protocol, or ask directly with `AI_Session`, `AI_Ask` and `AI_Read`.
- **Tools anyone can add.** A tool is a folder in `!Boot.Resources.!AI.Tools` with a manifest in the Model Context Protocol (MCP) shape (JSON Schema arguments, a risk level) and a `*` command, Obey file, BASIC or native program to run. Tools always run as the person who asked, with that person's permissions; programs can register their own while they run.
- **Linux programs can use it too.** An OpenAI-compatible service on `127.0.0.1` (off by default, switched on from the AI page) lets programs in `!Unix` use the same model; nothing outside the computer can reach it, and it offers no tools.
- **How it runs.** The `AI` module (SMP-safe, in every board's ROM) holds sessions, the tool loop, confirmations, history and settings; the model runs in a separate program, **AIEngine**, built from llama.cpp (MIT) on the CPU, with a second build that uses the processor's dot-product instructions where they exist. It starts when asked and stops when idle, and the module restarts it if it fails, so a fault in the model cannot take the system down. History is kept per person in their own Choices.
- **Models.** None are in the card image. The AI page downloads one from Hugging Face, checks its SHA-256 and shows its licence: the default is chosen by memory (Qwen3 1.7B on machines with 6 GB or more, Qwen3 0.6B below that, both Apache 2.0); a `.gguf` model file you already have can be dragged onto the page. Downloading a model is the only part that needs the network.
- **Which machines.** The Pi 5 and the Pinebook Pro. Oak needs at least 2 GB of memory, so on the 1 GB Pi 3 the module is present but says plainly that AI is not supported on that machine.
- **From the command line:** `*AI <question>`, `*AITools`, `*AIStatus`, `*AIStop` and `*AIConfigure`.

---

## International text and UTF-8

RISC OS has always used 8-bit alphabets (Latin-1 in the UK). RiscOS-64 keeps that as the default and adds UTF-8 as an option, so text and file names can hold characters from any language.

- **One switch.** `*Configure Alphabet UTF8`, or the UTF-8 switch on Configure's System page, turns it on (it is **off by default** and takes effect at the next start). Off, the machine uses its territory's alphabet exactly as RISC OS always has.
- **Across the desktop.** The Font Manager, the Wimp, the Filer and the filing systems handle UTF-8 text and file names, so a file called `Café` or `東京` shows and opens like any other, and names from Linux programs and network shares, which use UTF-8, show as they were written.
- **Your old files still work.** Names made under Latin-1 still show correctly, and either spelling of a name (Latin-1 or UTF-8) finds the file. `*UTF8Names <directory>` lists such names and `-Convert` renames them to UTF-8.
- **Fonts for every script it draws.** Noto Sans and Noto Sans CJK are on the card as fallback fonts: when a font lacks a character the Font Manager takes it from them, so Chinese, Japanese, Korean, Greek and Cyrillic text draw in any font. `Font$Fallback` chooses other fallback faces.
- **Keyboards.** 29 layouts (the 22 of RISC OS 5.30 and 7 more) with dead keys, chosen on the Keyboard page; each keyboard can have its own layout.
- **Old programs are safe.** Translated 26-bit and 32-bit programs always see Latin-1 text and names, whatever the desktop uses, because they were written for it.
- **Not yet:** right-to-left scripts (such as Arabic and Hebrew) and the shaping that Indic scripts need are not done.

---

## Platforms

| Platform | Status |
|---|---|
| Raspberry Pi 5 | Supported, and the main development board, including NVMe drives on an M.2 HAT. Built in `Images/BCM2712`. |
| Raspberry Pi 3B and 3B+ | Supported. Built in `Images/BCM2837`; the firmware and drivers (Wi-Fi, Bluetooth, wired LAN) are chosen at run time. |
| Pinebook Pro (RK3399) | Supported. All six cores, the panel, keyboard and touchpad, USB, Wi-Fi, sound, battery, sleep on lid close, and Mali GPU. Boots from a microSD card and leaves the SPI flash alone. The eMMC is an ordinary disc, read and written like the card (the boot argument `emmcro` makes it read only, `noemmc` leaves it out). Built in `Images/RK3399`. |
| QEMU `raspi3b` | A fast test machine for software that does not depend on the board's hardware (see [`Doc/Testing/QEMU.md`](Doc/Testing/QEMU.md)); the QEMU kit in each release uses it. |
| QEMU `virt` | The machine RiscOS-64 runs on as a guest of the hypervisor (`Images/Virt`). |
| Raspberry Pi 4 | Not supported: there is no Pi 4 HAL in the tree. |

One Pi card image starts the Pi 3B, the Pi 3B+ and the Pi 5: the card's `config.txt` gives each its own kernel.

Pinebook Pro: on some cold starts the screen stays dark after the splash (the backlight does not come on). The system is running; switch off by holding the power button, then start again.

The real boards are the final proof for anything involving drivers, timing, graphics or power; QEMU is for everything else.

---

## Improvements over RISC OS 5

RiscOS-64 targets the RISC OS 5.30 interface, so this is a comparison of what the system is built on and what it adds. "5" means RISC OS 5 as shipped for 32-bit Arm machines.

| Area | RISC OS 5 | RiscOS-64 |
|---|---|---|
| Architecture | 32-bit Arm (AArch32), mostly assembler | 64-bit only (AArch64), written in C |
| Cores | One core in use | SMP: threads scheduled across all cores (4 on the Pi 3 and Pi 5, 6 on the Pinebook Pro) |
| Multitasking | Co-operative desktop | Native desktop programs are pre-emptive; co-operative behaviour only for translated 32-bit programs |
| Threads and POSIX | Not at the core | `OS_Thread`, `OS_Futex`, signals, job control, descriptors and POSIX paths as kernel services |
| Old software | Native | 26-bit and 32-bit programs and modules run through a translator on every machine |
| Memory | Limited by 32-bit addressing | 64-bit address space, virtual memory with a page cache and compressed memory |
| Storage | FileCore-based ADFS | A VFS core with filing systems as modules: ADFS (L, D, E, F, E+, F+, and G), FAT12/16/32/exFAT, NTFS, ext2/3/4 with journalling, Btrfs, UFS1 and UFS2, CD and DVD (read only), archives, RAM discs |
| RAID | None | RAID 0, 1, 5 and 10, Linux `mdadm`-compatible (md v1.2) |
| Networking | IPv4 stack | IPv4 and IPv6, firewall with NAT, WireGuard VPN, SSH and VNC servers, host Wi-Fi supplicant, Bluetooth |
| Network files | Third-party | ShareFS, NFS, SMB, SFTP, WebDAV and cloud drives built in |
| Graphics | CPU rendering | GPU-accelerated OpenGL and OpenGL ES through Mesa; a compositor with GPU effects; several displays |
| Text | Latin-1 and other 8-bit alphabets | The same, plus UTF-8 for text and file names as an option, with CJK, Greek and Cyrillic fallback fonts |
| AI | None | Oak, an assistant running a local language model, with tools that act on the desktop after asking |
| Security | Any program can run code privileged; a module fault stops the machine | Whole-disc encryption (LUKS2), a failed module is restarted rather than stopping the machine, checks on privileged code, a Security page |
| Other operating systems' software | None | Linux programs (LinuxSubsystem, Wayland, Xwayland), Windows ARM64 programs (Wine), and virtual machines |
| Users | Single user | Multi-user accounts, a lock screen, fast user switching, `RunAs`, per-account home folders and permissions |
| Desktop | Classic look | Paper theme (light and dark) and Classic, translucent menus, notifications, search, quick settings |
| Updates | By hand | Signed updates from the project's releases, from Configure's System page |
| Developer tools | Separate commercial and community tools | An in-tree SDK: stock GCC, musl-based CLib, OSLib, RISC_OSLib, an IDE, porting tools and guides |
| Build | Cross-built with RISC OS-specific compilers | Vanilla GNU tools plus our own small tools, built on Linux (macOS can build the ROMs) |

---

## Features

### Core system

- Kernel written in C for AArch64: SMP scheduler, threads, tasks, signals, timers, virtual memory with a page cache and compressed memory (Linux's "zram" idea), `fork`, hibernation and a debugging interface. Boot logs every step over serial; nothing starts silently.
- The RISC OS 5.30 API: SWIs, vectors, services, Wimp messages and module titles keep their meanings. Where a number is new it is ours and is recorded in [`Doc/Plans/Allocations`](Doc/Plans/Allocations).
- Modules are SMP-safe where they can be: filing systems, drivers and the debugger are modules, not kernel code.
- The translator (`Sources/Programmer/Translator`) runs 26-bit and 32-bit applications and modules.
- ELF programs run at EL0 in their own processes; the kernel claims Linux programs for the LinuxSubsystem.
- **System updates.** Configure's System page merges a newer `!System` into the machine's, the RISC OS 5.30 way (System Merge), and **Update RISC OS** checks the project's GitHub releases (pre-releases included) for a signed update package. The package's signatures are checked, the new kernel is started once with `TryBoot`, and only then made the one the board starts. A read-only GitHub token can be given for a private repository. Design in [`Doc/Plans/SystemUpdate`](Doc/Plans/SystemUpdate).
- **Crash reports.** `!CrashRep` shows a notice when a program or module stops, keeps a list of reports with their details, and its **Report...** button opens a pre-filled issue on this project's GitHub in your browser, using your own account.
- **Security page.** Protections that are on unless an administrator turns them off: programs cannot run their own code privileged (26-bit and 32-bit programs are not affected), a native module that faults or hangs is stopped and restarted instead of stopping the computer, debuggers and drags reach only the asking person's programs, applications on plugged-in discs run only their safe start-up lines until run, a policy for unsigned modules loaded from disc, and a key that RemoteDebug clients must prove they hold. A program that needs the old behaviour can be given an exception on its own.
- **Line editing at the `*` prompt.** LineEditor (in every board's ROM) gives `OS_ReadLine` cursor movement and history; a serial terminal's cursor keys, Home and End work as the keyboard's.
- Debugging: a Debugger module with RISC OS commands and a GDB stub, remote debugging over the network (`RemoteDebug`), and a serial log.
- Users, Keyring, Scheduler (scheduled jobs), `RunAs`, TryBoot (try a kernel once, then fall back) and a boot-loader Configure page.
- Documentation: [`Doc/Kernel`](Doc/Kernel), [`Doc/Interface`](Doc/Interface) (ABI, programs, graphics, discs and more) and the programmer's reference in [`Doc/PRM`](Doc/PRM) and [`Doc/Reference`](Doc/Reference).

### Desktop

- **Themes.** The Paper theme, light and dark, with accent colours, translucent menus and icon bar, slim scroll bars and a choice of title-bar buttons; or the Classic 5.30 look. Both are first-class.
- **Wimp and Font Manager** written in C: real outline fonts, ColourTrans, Draw and sprites, per-thread Font Manager state, and a compositor.
- **UTF-8, if you want it**, with fallback fonts for other scripts, and **29 keyboard layouts**: see [International text and UTF-8](#international-text-and-utf-8).
- **Oak**, the on-device AI assistant (Super+O), with an AI page in Configure: see [Oak, the AI assistant](#oak-the-ai-assistant).
- **Window overview.** Win+Tab, or pushing the pointer into the top left corner, shows every window (RISC OS, Linux and Windows) as a picture in a grid; type to narrow it to matching titles. Windows open, close and minimise with short animations in the Paper theme.
- **Accessibility.** A screen magnifier that follows the pointer and the caret (Ctrl+Alt+M), a high-contrast Paper theme, Reduce motion (which also tells programs through `Wimp$ReduceMotion`), and full keyboard use of dialogues and menus (Tab, Shift+Tab, the arrow keys, Return and Escape).
- **!Web, the web browser.** A native RISC OS front end (`Sources/Apps/Web`) on the engine of the Ladybird browser, which runs as separate tasks across all the cores: toolbar, address field, RISC OS menus, Hotlist, History, Find, Save as, a Downloads window, interactive help, and Choices for the home page, search engines, appearance, privacy and cookies, the proxy and the content it opens. The page is a Wimp surface that shares the engine's memory, so frames are not copied between the two. Video plays with its sound through SoundStream (H.264 with AAC and VP9 with Opus, tested on the Pi 5). Design in [`Doc/Plans/Browser`](Doc/Plans/Browser).
- **Tabbed task window.** Several shells in one window: the `*` prompt, a Unix shell, BBC BASIC or Python as profiles, with copy and paste, search, a profile editor in Configure, and "open task window here" from the Filer.
- **Filer.** Universal Filer with a Bin that remembers where things came from, with undo; sprite and image previews and thumbnails; a toolbar with a Properties window (general, permissions, sharing and details) and an optional path bar; file sharing.
- **!Configure.** More than 40 native pages, among them: file sharing, firewall, network, online accounts, SSH server, VNC server, remote desktop, Filer, fonts, help, Pinboard, theme, windows, desktops, icon bar, Bluetooth, board, camera, controllers, discs, RAM discs, RAID, keyboard, microphone, mouse, screen, screen recording, casting, sound, phone, boot, loader, processor, memory, scheduled jobs, spelling, system, crash reports, time and date, users, accounts, printers, task window, Unix, Wayland, Wine and virtual machines. A search box finds a page.
- **Notifications and quick settings.** A Notify module and `!Notify`, notification actions and replies, quick settings and volume display on the icon bar, and `libnotify`/`notify-send` for Linux programs.
- **Accounts and security.** Multi-user accounts with administrator and standard roles, a lock screen, a first-run wizard, a boot splash, password prompts for privileged actions and a keyring.
- **Log-in and log-off.** A log-in screen, log-off, and a lock screen that locks without logging off; a first-run wizard creates the first account on a new card; `*RunAs` and the Run as dialogue start a program as another user.
- **Fast user switching.** Switch between signed-in users without logging out: each person's programs keep running, the lock screen lists everyone who is signed in, and a password is asked for on return.
- **Search and indexing.** A file index with a search panel, spelling and dictionaries.
- **Pinboard and widgets.** Clock, weather, battery, system and network panels on the desktop.
- **Printing.** RISC OS programs print through the 5.30 printer driver SWIs to a driver that produces vector PDF; printer drivers and print spooler with CUPS-compatible backends for Linux programs, network printers, ink-level reporting, scanners (SANE) and the 5.30 PDumpers for older printers.
- **Camera and microphone** support, screen recording (`!Recorder`: whole screen, an area or a window), and a night-light that warms the display after sunset.

### Storage

- **One VFS.** The kernel has a VFS core (`OS_VFS`). FileSwitch gives the RISC OS filing SWIs on top of it, and `OS_Descriptor`/`OS_Path` give POSIX files on the same tree, so `/FSNAME/DiscName` and `ADFS::HardDisc.$` name the same files. Mode bits and RISC OS access are derived from each other, not duplicated.
- **File change notifications.** Every change is told to the Filer and to anything listening, whoever made it: a Linux program's save appears in an open Filer window at once, as a RISC OS program's always has. Programs subscribe through FSExtend (`changed`, `created`, `deleted`, `renamed`, `info`, for one object or a whole tree, filtered by what the reader may see) or use inotify.
- **Filing systems, each a module:**
  - **ADFS**: RISC OS's L, D, E, F, E+ and F+ formats, and **G**, RiscOS-64's own format (see [`Doc/Interface/Discs`](Doc/Interface/Discs)), which keeps creation dates, permissions and owners.
  - **FatFS**: FAT12, FAT16, FAT32 and exFAT, with large folders indexed in memory so that look-ups and new files stay quick in folders of thousands of files.
  - **NTFS** (MultiFS-derived, Apache 2.0; no `ntfs-3g` code).
  - **ExtFS**: ext2, ext3 and ext4 read and write, with journal (jbd2) support.
  - **Btrfs**: read and write.
  - **UFS**: UFS1 and UFS2. Reads the main variants (FreeBSD, NetBSD, OpenBSD, 4.4BSD, Solaris on SPARC and x86, NeXTSTEP, Apple UFS) and writes FreeBSD and NetBSD UFS1 and UFS2; understands BSD disklabels, GPT and Sun labels; the Discs page can format a disc as UFS2.
  - **CDFS**: optical discs and their images, read only (ISO 9660, Joliet, Rock Ridge, El Torito and UDF).
  - **ArchiveFS**: archives as folders. **RAMFS**: RAM discs and tmpfs. **ResourceFS**: modules carry their own files. **ProcFS**, **PipeFS** and **MTPFS** (phone storage).
  - **FileIndex** for search.
- **Software RAID** (`Sources/HWSupport/RAID`): levels 0, 1, 5 and 10, md v1.2 superblocks and write-intent bitmaps, assembly of arrays made by Linux `mdadm` and the reverse, spares, rebuild and scrub, with a RAID page under Configure.
- **Block layer** with SD (SDHOST and SDHCI), the Pinebook Pro's eMMC as an ordinary disc, USB mass storage, and NVMe drives on the Pi 5's M.2 HAT, which recover by themselves if the drive stops answering (the slot is power-cycled and the drive reset).
- **Encrypted discs.** The Discs page encrypts a whole disc as LUKS2 (AES-256-XTS where the processor has AES instructions, Adiantum where it does not), with a passphrase and a recovery key, and unlocks it with the passphrase or from the keyring; Linux's `cryptsetup` opens the same discs. The key stays in the kernel's key store, never in a program.
- **Quotas** per account on each disc, set from the Discs page.
- **Disc manager** under Configure: a partition editor and disc status, and **Grow to fill the card**, which enlarges the last partition at the next start when the card is bigger than the image.
- **Network filing:** our own **servers and clients** for ShareFS, NFS (version 3) and SMB (for Windows, macOS and Linux), shared from the File sharing page or a Filer window's Share button; SFTP and WebDAV clients; and **CloudFS** for online accounts (such as Dropbox and Box); network discs appear on the icon bar like any other disc.

### Networking and devices

- **TCP/IP:** the Internet module, with IPv4 and IPv6 (neighbour discovery, ICMPv6), DHCP, a name resolver, NAT, a proxy and a **firewall** with per-service rules managed on the Firewall page.
- **Wi-Fi:** drivers for the Pi's and the Pinebook's Broadcom chips, with a chip-independent **host supplicant** (`Sources/Networking/Supplicant`): WPA2 and **WPA3** (SAE), and enterprise 802.1X with EAP-TLS and MSCHAPv2. Known networks are remembered and joined automatically, the supplicant follows roams between access points and group rekeys, a **hotspot** (access point) mode shares the connection, WPS and **Wi-Fi Direct** (P2P, used for casting) are included. One icon on the icon bar shows the signal and opens a panel to join, leave and turn Wi-Fi off; Configure's Network page keeps the remembered networks in the order they are joined.
- **Bluetooth** (`Sources/HWSupport/Bluetooth`): our own host stack on the boards' Broadcom controllers: HCI over UART, L2CAP, SDP (client and server), secure pairing (SMP and classic) with a persistent store, **Bluetooth Low Energy** and GATT, **HID** and **HID over GATT** (keyboards, mice and gamepads, several at once), **A2DP** audio to headphones and speakers (AVDTP, SBC) with **AVRCP** remote control, **hands-free and headset** profiles (HFP and HSP) and serial ports over RFCOMM. High-quality audio with **aptX**, **aptX HD** and **LDAC** as well as SBC, wideband speech for headsets, **PAN** networking, **OBEX** file transfer, **Bluetooth MIDI** instruments through the RISC OS MIDI module's SWIs (so existing MIDI software plays to them), and USB Bluetooth adapters as well as the built-in controllers. One icon on the icon bar opens a panel with the connected devices and their battery, pairing, Connect and Disconnect, and a file dropped on a device is sent to it; a Bluetooth Configure page holds the rest.
- **WireGuard** VPN (a Network page section; OpenVPN is not supported yet), a system-wide **proxy** setting, **Wake-on-LAN**, **SSH server**, **VNC server** (and an extra VNC display), an **RDP server** so Windows' Remote Desktop can sign in to the machine, and **NetTime**.
- **Finds and is found on the local network:** Multicast DNS and DNS-SD (`Sources/Networking/DNSSD`, written from the RFCs) make the machine reachable as `<name>.local` and advertise its shared discs and printers; it can be silenced from the Network page.
- **USB:** a full host stack with hubs, keyboards, mice, touchpads, presenters, game controllers, absolute pointers such as QEMU's USB tablet, and mass storage, several input devices at once.
- **Other hardware:** GPIO, CPU performance and clock control, battery and power key, watchdog, camera, and an I2C tool.
- **Online accounts** (`Sources/Networking/OnlineAccounts`, reference in [`Doc/Interface/OnlineAccounts`](Doc/Interface/OnlineAccounts)): one place, per person, to sign in to online services, kept in that person's keyring. Microsoft (personal and work or school), Google, Dropbox, pCloud and Box by OAuth 2.0 (device code, or the browser with PKCE), IMAP and CalDAV by password, and any OpenID Connect provider from its address. Programs ask the `OnlineAccounts_*` SWIs (chunk `&835C0`) for a short-lived access token, SASL for IMAP and SMTP, or a password, and only after the person has allowed that program that account in a consent box; any program may register its own provider, client ID and scopes and have the module run the whole sign-in for it. CloudFS signs in through it. Accounts and consents are managed on Configure's Online accounts page and with `*OnlineAccounts`.
- **Opening addresses:** the AcornURI module gives RISC OS 5.30's URI handler interface (`URI_Dispatch` and its messages), with a chosen program for each scheme (`*URIHandlers`), so any program can open a web page or hand a link on without knowing which browser is installed.
- **TLS** through the AcornSSL interface on mbedTLS and OpenSSL.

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
- **3D acceleration.** OpenGL and OpenGL ES through Mesa 25.2: **Panfrost** on the Pinebook Pro (Mali-T860, OpenGL 3.1 and GLES 3.1), **v3d** on the Pi 5 (V3D 7.1, OpenGL 3.1 and GLES 3.1) and **vc4** on the Pi 3 (OpenGL 2.1 and GLES 2.0, the hardware's limit). Programs reach the GPU through `/dev/dri`, libdrm and EGL.
- **GPU desktop.** A retained-buffer compositor with damage tracking, hardware planes where the picture is identical, and GPU-drawn effects. The Pi's HVS and the Pinebook's VOP planes are used. Sprite plotting uses NEON vector code where every core has it (masked sprites 1.3 to 2.5 times faster on the Pi 5, translucent ones 3.5 to 4.1 times).
- **Hardware video.** A VideoDecode module with a V4L2 interface: H.264 on the Pi 3's VideoCore and the RK3399 VPU, and VP8 and VP9 on the RK3399. VideoEncode feeds casting and recording.
- **HDMI audio** and display hot-plug, **night light** that follows the sun, and sleep with the display off.

### Audio

- **SoundStream** mixes, resamples and routes audio for native programs, with drivers for the Pi (including HDMI audio) and the Pinebook (speakers and headphones, 48 kHz) and a sound-input path for microphones.
- **PulseAudio compatibility**: Linux programs use `libpulse` and PortAudio as thin front ends over SoundStream, so there is one mixer, not two.
- **Sound Configure page** with volume, device selection and a microphone page.

### And lots more

The small things add up. A selection, each of which has a Configure page, a menu entry or a command:

- **Ctrl-Z in a Filer window** undoes the last delete, move, copy or rename; deletes go to a **Bin** per disc and can be restored from it. Dragging objects can use a solid icon, and the Filer has path and size options.
- **Quick settings, a volume display and a clock** on the icon bar; the icon bar itself is configurable (an Icon bar page).
- **Clipboard** shared between RISC OS programs, Linux programs and, with PhoneLink, your phone.
- **Screenshots** with `*ScreenSave`, and the Recorder for video.
- **Virtual desktops** (up to four, shown from the Task Manager menu and the Desktops page) and **window snapping** to half the screen.
- **A Task Manager** (the Switcher) with memory and CPU use per task.
- **Hibernate** (a Processor page option) and **sleep**, including lid close on the Pinebook Pro; **CPU speed and performance mode** per session; a **low-battery** clock cap; **USB-C power delivery** on the Pinebook Pro.
- **Debian packages:** double-click a `.deb` to install it into the Unix tree.
- **`!Alarm`**, RISC OS 5.30's alarm clock rewritten in C, for reminders (Oak can set them for you).
- **Scheduled jobs:** run a command at a time or interval, with a Scheduled jobs page.
- **Spell checking** as a desktop-wide service, with dictionaries.
- **Keyring:** saved passwords, one store per account, unlocked at log-in.
- **Fonts:** TrueType, OpenType, WOFF and Type 1 font files used as RISC OS fonts, with a Fonts page; the SVG-drawn Paper theme scales cleanly.
- **Cameras:** USB webcams (UVC) with a Camera page and application; **scanners** via a SANE-shaped interface; **game controllers** (USB and Bluetooth) with a Controllers page.
- **Remote:** `!Remote`, a remote-desktop client, and VNC and remote desktop servers so you can reach the machine from elsewhere.
- **A first-run wizard**, a boot splash, a RAM discs page, a Board page (GPIO and board options), a Processor page, a Loader page for choosing the kernel the board starts, and a Time and date page with network time.

---

## Subsystems: Linux and Windows programs

RiscOS-64 can run programs built for other systems without recompiling them and without a virtual machine. They run as native tasks, use the same files, network and clipboard as everything else, and appear as ordinary windows on the desktop. The cards carry the runtimes but no programs: you install the ones you want.

### LinuxSubsystem

- A relocatable module (`Sources/LinuxSubsystem`) that runs **Linux AArch64 binaries**. The kernel recognises a Linux program (the ELF's ABI tag) and routes its system calls to the module, which answers them with CLib's own POSIX translation: files, sockets, threads, signals and the terminal behave as they do for native programs.
- **Static programs** run directly. **Dynamic glibc programs** run as native tasks on CLib's glibc-compatible loader, with Debian's libraries held in `!Unix` and `!UnixGUI`.
- **Wayland and X.** Our own Wayland server is part of the desktop (`Sources/Desktop/WaylandServer`): xdg shell, decorations, popups as menus, subsurfaces, the clipboard, input and resizing. **Xwayland** runs X11 programs. GTK 3, Qt 6, SDL 2 and Electron-style programs work on top.
- **A Unix tree.** `!Unix` is `/usr` for programs (coreutils, bash and dash, GCC, git, Python 3, Perl, Neovim and the rest of a developer's environment); `!UnixGUI` carries the GUI runtime. Each Linux GUI program you install lives in `$.Apps.Linux` as an application you can double-click.
- **What runs.** `!AppStore` lists Debian's arm64 desktop packages with what the project's testing found for each (works, partly or not yet). Programs run in testing include Firefox, Chromium, LibreOffice, GIMP, Inkscape, KiCad, VS Code, mpv and Audacity. The tree's `Ports` folder also has build recipes for about 170 programs and libraries, from libraries to GIMP and LibreOffice.
- **Apps follow your theme.** Light and dark themes, title-bar buttons and fonts carry through to GTK programs. A Wayland Configure page sets how Linux windows are framed.
- **App Store.** `!AppStore` (`Ports/apps/AppStore`, on every card) browses and installs Debian-derived applications, Windows applications and packages from a signed repository (`.rpk` packages built by `Ports`).
- **`pkg`** installs and updates the Unix tree from the same signed repository.

### Windows programs (Wine)

- **WindowsSubsystem** (`Sources/WindowsSubsystem`) runs **Windows ARM64 programs** through Wine (Debian's, unchanged), with the runtime `!Win` on every card. Double-clicking an `.exe` or `.msi` starts it; installed programs appear as applications in `$.Apps.Windows`. A Wine Configure page sets the Windows version and per-program settings.
- x86 and x86-64 Windows programs are not supported: they are refused by name.

### Virtual machines

- A **hypervisor** (`OS_Hypervisor`) runs guests at EL2, with virtio block, network, input, random and display devices. **`!VMs`** and a Virtual machines Configure page create, start, pause and stop machines. Design and status in [`Doc/Plans/Hypervisor.md`](Doc/Plans/Hypervisor.md).
- Guests proven so far: RiscOS-64 (the `Images/Virt` build) to its `*` prompt, and Debian's arm64 installer to its first screen.

---

## Developer SDK

The SDK makes it easy to write for RiscOS-64 and easy to bring existing software across. It comes in two forms with the same layout: a **board SDK** installed as `$.Developer` on the machine itself, and a **Linux x86-64 cross SDK** (`riscos64-cc`, `riscos64-make`). A makefile written for one builds with the other. The guide is in [`Doc/SDK`](Doc/SDK) (start at [`Doc/SDK/ReadMe`](Doc/SDK/ReadMe)).

- **Stock GNU toolchain**: GCC 16.2 and binutils 2.47 for AArch64, with a specs file and our start-up objects. C and C++ (libstdc++).
- **CLib**: musl 1.2.6 with its system calls made SWIs, plus `libriscos`, the RISC OS layer. One library gives you standard C, POSIX and the whole RISC OS API.
- **OSLib and RISC_OSLib.** The real OSLib 7.00 (GPL with a linking exception), built for AArch64 with its changes kept apart (`Sources/Lib/OSLib-upstream`); OSLib-style typed SWI headers generated by `swigen` for the SWIs new to RiscOS-64; and RISC_OSLib, ported (Apache 2.0).
- **`swigen`, `cmhg`, `modlink`, `resgen`, `romlink`**: the module tools in [`Tools`](Tools), each a portable C program. `cmhg` reads CMHG files in the standard format and writes AArch64 module headers.
- **`!Studio`**: an IDE for RISC OS written for RiscOS-64: project tree, editor with syntax highlighting, a visual **Designer** for windows, build and Release/Debug configurations, errors by throwback, a terminal, git and a side-by-side diff. It runs on the board.
- **Desktop tools**: `!Compiler`, `!Linker` and `!Builder`, plus command-line `cc`, `c++`, `link`, `make`, `ar`, `strip`, `nm` and `objdump`.
- **Makefile helpers**: `CUtil`, `CApp`, `CModule` and `CLibrary`.
- **Examples** in [`Examples`](Examples): Hello, desktop applications, Window, Editor, drag and drop, files, graphics, sound, threads, POSIX, modules, networking (`Fetch`), C++, OSLib and RISC_OSLib demos, one program per chapter of the guide.
- **Porting old RISC OS programs**: `portcheck` finds what a 32-bit source needs changed; **`asmport`** (`Examples/AsmPort`) turns ARM assembler into C; and DDE-style command-line front ends (`ddecc`, `ddelink`, `amu`, `ddeproject`), written from scratch and containing nothing from the commercial Acorn DDE, accept familiar project files. Binaries need no porting at all: the translator runs them.
- **Porting Linux and BSD programs**: pkg-config, a CMake toolchain file, an autoconf `config.site` and a Meson cross file are provided, and chapter 18 explains typed file names. The recipes in `Ports` show real examples.
- **Ported applications as examples**: `Draw`, `Paint` and `Chars` are ported to the C interfaces (`Sources/Apps`).
- **Debugging**: the Debugger module, a GDB stub, throwback, and a remote debug protocol (`rd`).
- **Documentation**: the SDK guide (18 chapters), the interface documents in `Doc/Interface`, and a programmer's reference manual.

---

## Project status

RiscOS-64 is under active development, and card images are published as releases (the current one is `v8.00-23122026`). This README describes the `main` branch as of 23/12/2026.

**In the system:** the kernel and the HALs for the Pi 3, the Pi 5 and the Pinebook Pro; the module set above; the desktop with the Paper and Classic themes, the tabbed task window and the Filer toolbar; the `!Web` browser; the Wi-Fi and Bluetooth panels; line editing at the `*` prompt; accounts, the lock screen and fast user switching; ADFS (including G), FAT, NTFS, ExtFS, Btrfs, UFS, CDFS, ArchiveFS, RAMFS, RAID and the network filing systems; compressed memory; networking, Wi-Fi and Bluetooth; PhoneLink, ADB and MTP; casting and screen recording; the LinuxSubsystem, Wayland, Xwayland and Wine; Mesa on every board; the hypervisor and `!VMs`; the System page with signed updates; the crash reporter; UTF-8 as an option; the SDK with OSLib 7.00, `!Studio` and `asmport`; and the App Store.

**In testing:** the Pinebook Pro starting without U-Boot, through our own loader, RKBoot: the RISC OS logo is on screen 1.1 s after power-on, the HAL starts at 3.8 s and the desktop is ready at about 12.6 s, against about 20 s through U-Boot; release cards still start through U-Boot until a cold start from RKBoot is proven ([`Doc/Plans/PinebookBoot`](Doc/Plans/PinebookBoot)).

**Not built yet:** an x86 layer for Windows programs; RISC OS 5 and old-machine guests and a Linux VM mode in `!VMs`; further stages of the GPU compositor and zero-copy hardware video; OpenVPN; the Raspberry Pi 4.

Known limits: the Pi 3's GPU supports OpenGL 2.1 and GLES 2.0 only; casting sends but does not receive; the NVMe driver on the Pinebook Pro's PCIe slot and the USB 4G and 5G modem support have not been tried on hardware, so neither is offered as a feature yet. Compatibility with every RISC OS program is not guaranteed, and the SDK's [`Doc/SDK/15-Gaps`](Doc/SDK/15-Gaps) lists what the SDK does not have yet.

To report a problem, open an issue on [GitHub](https://github.com/andrewtimmins/riscos-64/issues); the crash reporter's **Report...** button fills one in for you.

---

## Building

To try RiscOS-64 without a board, use the QEMU kit from the [releases](#download).

To build it, **start with [BUILDING.md](BUILDING.md):** three commands from a fresh clone to a ROM and a card's `!Boot`, and one more for a card image:

```
./build doctor            # what this machine is missing, and how to install it
./build toolchain         # GCC 16.2 for aarch64-elf with the SDK runtime
./build pinebook          # or pi3, or pi5
./build image pinebook    # or pi: one card for the Pi 3B, 3B+ and Pi 5
```

The rest of this section is what `./build` runs, for working on one part. You need a Linux host (macOS can build the ROMs, not the card images) with:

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

`gmake image` builds the card's parts (the SDK, the App Store and the Unix tree) first; the complete Unix and GUI trees come from the ports build (`gmake ports` in `Ports`, which is long).

### Raspberry Pi 5

```
cd Images/BCM2712
gmake                     # work/kernel_2712.img
gmake image               # the Pi card image, the same one as Images/BCM2837's
```

### Pinebook Pro

```
cd Images/RK3399
gmake                     # work/Image
gmake boot                # the card's !Boot in work/disc
gmake card                # a whole-card image, .img and .img.xz
```

Write the image to a microSD card of 8 GB or more; the Pinebook Pro's own U-Boot finds `boot.scr` on it. Serial console details and how to go back to your existing system are in [`Images/RK3399/ReadMe`](Images/RK3399/ReadMe).

### QEMU for development

`Tools/qemu/rq` runs numbered QEMU instances for parallel testing: `rq build`, `rq start 1 --wait`, `rq shot 1 file.png`, `rq rd 1 cmd 'Echo hello'`, `rq stop 1`; `rq start 1 --tablet` gives the instance a USB tablet in place of the mouse, for a person at a VNC client. See [`Doc/Testing/QEMU.md`](Doc/Testing/QEMU.md) for what QEMU can and cannot prove.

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

The project's own code is copyright **RISC OS Developments Ltd** and licensed under the **Apache License 2.0** ([`LICENSE`](LICENSE), with [`NOTICE`](NOTICE)). It includes work from RISC OS Open Ltd's RISC OS 5 sources and third-party components under their own licences: permissive ones (MIT, BSD, zlib and similar) are built in, and the GPL and LGPL programs of the Unix and Windows software (`!Unix`, `!UnixGUI`, Wine and U-Boot) are separate programs that run on the system, shipped with their licences and a source offer. The web browser, !Web, decodes video and audio with FFmpeg (LGPL-2.1-or-later), which is part of `!Unix` as shared libraries and the small `ladybird-avcodec` helper (`Ports/recipes/ffmpeg-ladybird`); !Web's own programs contain no FFmpeg code, and without `!Unix` web pages play no video or audio. OSLib is GPL with a linking exception. [`Licensing`](Licensing) explains how the system is licensed and what a distributor must do, and [`Doc/Licences`](Doc/Licences) holds the notices and the audit, including items still to be settled. The NTFS filing system is Andy Timmins's own code, licensed to the project under Apache 2.0.

## Acknowledgements

RiscOS-64 is an independent project and is not affiliated with, endorsed by or associated with RISC OS Open Ltd. RISC OS 5 is published by RISC OS Open Ltd under the Apache Licence 2.0; its sources are the reference for how RISC OS behaves, and the project is grateful to the people who built RISC OS over the decades, including Acorn Computers, Pace, Castle, Tematic and the RISC OS Open community. Thanks also to the authors of musl, Mesa, Wayland, Wine, GCC, QEMU, OSLib, KDE Connect and scrcpy, whose published work this project builds on or interoperates with. Other product names are the property of their owners.
