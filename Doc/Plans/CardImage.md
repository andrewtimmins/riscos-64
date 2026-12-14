# The RiscOS-64 card image: audit and proposed standard

13/12/2026, 18:40. Design and audit only: no code changed, nothing built, no board written to.

**Approved by Andy, 13/12/2026: every recommendation in section 4 (decisions 1 to 19 as recommended). Decision 20's licence questions are the directors'; the items they cover (CLib26, the distributor's address in SOURCES, !SparkPlug and HardDisc4's !SparkFS) stay off the image until they are answered.** Implemented on branch tcard; where the implementation differs from the text below, the commits say why.

Sources read:
- the main-line merge tree `/projects/riscos-64/RiscOS-64-tmerge` at 1f4f8ef33 (Tools/pi/mkimage and mkimage.list, Tools/pi5/mkcard and card, Tools/rk3399/mkcard, mkvendor and card.list, Tools/card/common.list, mkparts and cardupdate, Tools/cardcheck, Tools/parity, Images/Common.mk, Images/Parity.exceptions, the three boards' GNUmakefiles, Tools/mkdiscapps, Sources/Ports/apps/mkappsunix, the AppStore, Tools/sdkdist, Tools/licence/components, Licensing, Doc/Plans/FreshMachine.md and Users2);
- the staged discs `Images/BCM2837/work/disc`, `Images/RK3399/work/disc` and `Images/RK3399/work/harddisc/2`;
- the two live boards, read-only over rd (Cat, Count, Free): the Pi 5 at 192.168.0.223 and the Pinebook Pro at 192.168.0.82. No Pi 3 was online.

Andy's rulings received during the audit are built in as design, not asked again:
- one apps folder;
- complete !Unix and !UnixGUI;
- ordinary users can install apps;
- the image is a showcase with the full development kit;
- the development kit is entirely our own plus GNU.

---

## 1. Today's cards

### 1.1 Builders

| Board | Builder | Partitions | HardDisc contents |
|---|---|---|---|
| Pi 3B/3B+ (BCM2837) | `gmake image` runs Tools/pi/mkimage with mkimage.list | MBR: p1 64 MiB FAT32 "Loader" (type &0C); p2 FAT32 "HardDisc", the rest of 7200 MiB (fits an 8 GB card), grown to fill the card at first start. `--g` makes p2 ADFS G (type &DA). | Tools/card/common.list |
| Pinebook Pro (RK3399) | `gmake card` (mkimage --stage-only, then Tools/rk3399/mkcard) | U-Boot raw at sectors 64 and 16384; p1 64 MiB FAT32 "PBPBOOT" at 16 MiB (bootable); p2 FAT32 "HardDisc", 256 MiB by default | common.list (via card.list) |
| Pinebook Pro, vendor | Tools/rk3399/mkvendor | U-Boot; p1 FAT "PBPBOOT"; p2 FAT "TRYBOOT"; p3 ADFS G "HardDisc" (&DA), 7200 MiB | common.list, plus an optional `--unix DIR` laid over it, and a PERSONAL scan |
| Pi 5 (BCM2712) | `gmake card` runs Tools/pi5/mkcard | **No image at all.** It writes a folder for p1 (kernel_2712.img, dtbs, overlays, dual config.txt with a [pi3] section, tryboot.txt, cmdline5.txt) and a `-harddisc` folder of development overrides (Choices.Boot.PreDesk.RemoteDebug). With `--pi3` it adds the Pi 3's p1 files. | none of its own: Tools/parity treats the Pi 5's partition 2 as the Pi 3's list |

**What already works.** FreshMachine (09/12) did most of the groundwork:
- Tools/card/common.list is already the one list for partition 2, included by mkimage.list and card.list.
- Tools/cardcheck checks a finished image against the list. It reports MISSING, PENDING and PERSONAL, and fails the build on a missing item.
- Tools/parity compares the boards' `work/disc` trees and card lists byte for byte. It runs at the end of every `gmake boot`.
- Tools/card/cardupdate stages and installs a card update set over rd.

**Gaps that remain:**
1. The Pi 5 has no image builder.
2. The Pinebook has two builders that make different partition layouts (FAT `gmake card` against mkvendor's G with TRYBOOT).
3. The Pi image and the Pinebook `gmake card` image default to FAT, while the live Pinebook and mkvendor use ADFS G.
4. CMOS defaults are made in two places that differ (see 1.5).
5. The board makefiles run parity with `--modules-only` at ROM link. The card check runs only inside `gmake boot`.

### 1.2 What the list puts on partition 2 (build output)

**!Boot** (Tools/mkboot): RISC OS 5.30's universal !Boot, byte for byte, with RO310Hook to RO530Hook, plus:
- RO800Hook: Boot, Res with !Configure and its 41 pages, Internet, Unix (the etc/var template), Utils, Natives;
- RO800Hook.Apps: !SciCalc, !Edit, !Draw, !Paint, !Chars.

`!Boot.Resources` holds:

| Resource | Size | Notes |
|---|---|---|
| !ThemeDefs | 55 MB | Modern 20 MB, ModernDark 20 MB, Iyonix, Raspberry and Sovereign 5 MB each, Ursula, Morris4 |
| !Unix | 6.5 MB | thin without the ports root; see below |
| !Dictionaries | 2.2 MB | |
| Configure | 2.0 MB | |
| !PrintDefs | 1.4 MB | |
| !Fonts | 1.1 MB | Inter, NotoSans, NewHall, Portrhouse, Sassoon, Selwyn, Sidney, System |
| !System | 1.1 MB | |
| !Unicode | 0.9 MB | |
| !Internet | 0.6 MB | |
| !Certs | 0.2 MB | |
| !Scrap | small | |
| Wimp | small | |

The whole of `work/disc/!Boot` is 93 MB.

**!Boot.Choices** comes from Tools/pi/card/!Boot/Choices:
- Help.Config;
- Boot.Desktop: a 5.30 copy, see 1.5;
- Tasks: ScrnSetup (screen saver), TimeSetup (NetTime from pool.ntp.org every 30 minutes, UK) and PinSetup (texture T7 backdrop);
- PreDesk: DALimit, ARPlayer, SetupNet, and Configure.Monitor (pins `WimpMode X1920 Y1080 C16M F60`).

PreDesktop and Tasks.SDKSetup are taken from RO800Hook.

**The rest of partition 2:**
- **$.Apps** (Tools/mkdiscapps): !Camera, !Network, !Remote, !Scan, !Recorder and !VMs (19 MB), plus !AppStore from mkparts (optional).
- **$.AppsUnix**: !Mousepad and !Foot (optional).
- **!Boot.Resources.!UnixGUI** (optional).
- **$.Developer**: the SDK, made by Tools/sdkdist mkdist board. It is optional, and so are its native GNU tools.
- **Licensing** and **$.Licences** (NOTICES, NOTICES-Unix, SOURCES).
- **Empty folders**: $.Public, $.Scratch and $.AppsWin.

**State of the parts in tmerge tonight.** The ports' long build has not run here: Sources/Ports/work/pkgs holds 7 packages. So the following are all PENDING:
- !AppStore (glib failed because meson is missing);
- !UnixGUI and AppsUnix ("no mousepad package");
- the full !Unix (@base; there is no Sources/Ports/work/root);
- the SDK's native GCC.

The Pinebook's staged `harddisc/2` (12:08) shows this: 327 MB, of which Developer is 210 MB, with AppsUnix empty and no !UnixGUI. A card built from tmerge now would be correct in shape but would not show off the Unix side at all.

The Pi 3 and Pinebook `work/disc` trees are identical apart from `rmensure`, which is board-specific by design. Parity holds there.

### 1.3 The live Pi 5 card (192.168.0.223)

FatFS::HardDisc, about 56 GB (a 64 GB card): 3.0 GB used, 52.9 GB free.

| Item | Live state | Compared with the build |
|---|---|---|
| Loader (p1) | Pi 5 files and overlays. Also has Pi 3 bootcode.bin, start.elf and fixup.dat but **no kernel8.img**, so this card would not boot a Pi 3. It also has kernel_2712_prev.img and config_prev.txt. | `_prev` files are machine leftovers |
| !Boot.Resources | as built, plus !UnixGUI and !Bin. **No !Win**, so Wine is missing on the Pi 5's card. | !Win is missing (parity breach) |
| !Unix | 644 MB, 9,098 files: bin, lib, include, libexec, aarch64-elf (native GCC lives here), share. **No man pages.** | far more than the build's thin !Unix |
| !UnixGUI | 549 MB, 2,532 files, including appstore/installed and installed.json, catalogue and cache | 421 MB smaller than the Pinebook's, so the boards have different runtimes; machine state inside the runtime |
| $.Apps | !AppStore, !Camera, !Network, !Recorder, !Remote, !Scan, !VMs (29 MB) | as the list |
| RO800Hook.Apps | SciCalc, Edit, Draw, Paint, Chars | as the list |
| $.AppsUnix | !Mousepad, !Foot (14 MB) | as the list |
| $.Developer | **absent** | the SDK is not on the card |
| Licensing, $.Licences | present | as the list |
| Choices | Help, Boot, Unix (etc with passwd, shadow, group, users), Internet, Bluetooth, Printing, PhoneLink. Boot holds an RDKey; PreDesk holds Configure, ARPlayer, ScrnSetup, DALimit, Keyboard, SetUpNet, NetSetup6, RemoteDebug and ThemeSetup. | all of this is the person's or machine state, as it should be on a used card |
| $.Home | andy | |
| $.Scratch | 1.68 GB, 9,890 files: kernel_* trial kernels, TryBoot5, ThemesNew, Unix0512, BootBackups, BoardFix | development leftovers |

### 1.4 The live Pinebook Pro card (192.168.0.82)

ADFS::HardDisc (G), about 14.6 GB: **84 MB free**. The disc is full. Any card update, AppStore install or log write is at risk until space is freed.

| Item | Live state | Compared with the build |
|---|---|---|
| Loader (p1) | Image, Image/try, ImageOld, ImageOld2, ImageOld3, riscosprev/txt, boot/scr-old, BOOTLOG/TXT, CMOS | old kernels are leftovers |
| Top level | !Boot, Apps, **Apps26**, AppsUnix, AppsWin, Developer, **Diversions**, Home, Public, Scratch, **Utils**. **No Licensing or $.Licences.** | extra folders, and the licences are missing |
| Apps26 | !ANTterm, Impression, Magpie, Pendown+, Symphony (7.9 MB) | **commercial software, Andy's own copies: must never ship** |
| Diversions, Utils | HardDisc4 5.30's Diversions (plus a !Clock); Utils holds !ChangeFSI, !ShowScrap, !SparkFS, !SparkPlug, !Squash | hand-copied. !SparkPlug is not in HardDisc4, so its licence needs checking. |
| !Boot | **Backup** (Choices, Resources) and **ScrapDirs** besides the standard items | leftovers |
| !Boot.Resources | as built, plus !Bin, !UnixGUI and !Win (160 MB, holding !Boot-orig, !Boot-tcsd-prev, WindowsSubsystem-tcsd-prev, -prev copies) | -prev copies inside runtime folders |
| !Unix | bin, lib, include, libexec, aarch64-elf, share **with man**, and an `/rdtree-modes/log` file. `*Count` fails on `share.man.man3.App::Cpan/3`: a man page whose name holds "::" is not a legal RISC OS name. | man pages are present here only; the name bug blocks complete man pages |
| !UnixGUI | 970 MB, 2,914 files. Holds `launch-old`, `launch-c22prev`, `launch-comb31-prev`, `launch-tcsd-prev`, `launch-tframe-prev`, `!Boot-txway-prev`, `/install-modes/log`, and the appstore state. | leftovers inside the runtime, and machine state |
| $.Apps | !AppStore, !Camera, **!NetSurf**, !Network, !Recorder, !Remote, !Scan, !VMs (37 MB) | NetSurf was hand-installed |
| $.AppsUnix | 31 applications, 4.28 GB. Largest: SuperTuxKart 762 MB, VSCode 614 MB, LibreOffice 437 MB, Legcord 429 MB, Kicad 405 MB, Chromium 402 MB, Firefox 295 MB, GIMP 82 MB, MPV 81 MB, Inkscape 75 MB. | AppStore and hand installs |
| $.Developer | 320 MB, 2,196 files, including Cross | an older SDK than the build |
| Choices | ADB, Bluetooth, Cast, CloudFS, Crypto, FileShare, Help, Internet, KBFlash, PhoneLink, Printing, Scheduler, Unix (etc holds passwd, shadow, ntshadow, ssh, rdp), VNCServer, WiFi, WWW. Boot holds an RDKey; PreDesk holds RemoteAllow, RAMSetup, RDPSetup, VNCSetup, CloudFS and RO800Paths. | the person's state |
| $.Home | andy, **sshtest** | a test account |
| $.Scratch | 3.86 GB, 5,804 files: Image_* bisect kernels, T* test folders, VMs tests, vscodeinst, SDK-old-1012, BinBackup-1012, traces | development leftovers |

**Permissions seen on the Pinebook (G):**
- Most of AppsUnix, !UnixGUI, !Bin, !Certs, !Dictionaries, !PrintDefs and RO800Hook.Apps are `DWR/R`: others may read but not write.
- The appstore folder inside !UnixGUI is `DWR/R`, which is why an ordinary user cannot install.
- !Firefox, !LibreOffice and !SuperTuxKart are `DWR/WR`, so the modes are inconsistent.

The FAT Pi 5 shows `WR/WR` throughout, because FAT keeps no owners.

### 1.5 Differences and defects found

**Between the two live boards:**
- Pi 5 lacks !Win, $.Developer and the man pages.
- The Pinebook lacks Licensing and $.Licences.
- The !UnixGUI trees differ by 421 MB.
- The filing systems differ (FAT against G).

All of this breaks "features on every board".

**Machine state inside shipped trees.** AppStore installed lists and caches sit in !UnixGUI.appstore on both boards. mkimage's MACHINE_STATE filter keeps them off new cards, but on a live card they sit in a folder that card updates replace.

**Card template defects:**
- Tools/pi/card's `Choices.Boot.Desktop` is a 5.30 copy. It Filer_Boots RO530Hook to RO500Hook.Res, but not RO800Hook.Res. It also lacks the !Internet Resolver and !InetSetup sections that RO800Hook.Boot.Desktop has. Because Choices wins over RO800Hook, a fresh card takes the older file. (I could not read the live boards' Desktop file contents within this audit's read-only commands.)
- Choices.Boot.PreDesk.Configure.Monitor pins 1920x1080 at 60 Hz on every board. The Pinebook's mkcard CMOS sets WimpMode Auto (EDID) instead, and the Pi CMOS does not.

**CMOS** is made twice, in mkimage cmos() and in rk3399 mkcard cmos():
- the Pi gets Watchdog 16 and no Auto mode;
- the Pinebook gets Auto mode and no watchdog.

**GCC location.** Andy ruled on 18/11 that GCC stays in !Unix. common.list instead requires `Developer/Tools/GNU/bin/gcc`. The live boards have it in !Unix.aarch64-elf. The list and the ruling disagree.

**Man page names.** Perl's `App::Cpan.3` style names break ADFS (and FatFS) naming. A "complete !Unix with man pages" needs the POSIX name mapping to carry ":".

---

## 2. The proposed standard

### 2.1 One image per board family, one partition-2 tree

| | Pi image (Pi 3B, 3B+ and Pi 5) | Pinebook Pro image (RK3399, and later RK boards) |
|---|---|---|
| Raw area | none | U-Boot idbloader at sector 64, u-boot.itb at 16384 |
| p1 "Loader", FAT32, 64 MiB at 16 MiB | Pi 3 firmware and kernel8.img, Pi 5 kernel_2712.img, dtbs and overlays; dual config.txt and tryboot.txt; cmdline.txt and cmdline5.txt; CMOS | boot.scr, riscos.txt, Image, CMOS |
| p2 "TryBoot", FAT32, 64 MiB | not needed (the Pi firmware's tryboot reads p1) | as mkvendor: *TryBoot's |
| HardDisc | **the same tree on every board**, from `Tools/card/common.list` and nothing else | the same |

**Why two images and not one:**
- the Pi 3 and Pi 5 already share one card through the dual config.txt;
- the Pinebook needs U-Boot in the raw area and a different CMOS.

A single image for all boards is possible later: Pi firmware ignores the raw U-Boot area, and p1 at 16 MiB suits both. Each board would then need its own CMOS name, as the kernel reads `$.!Boot.Loader.CMOS`. Decision 3.

**What is board-specific.** Only p1's files, the raw U-Boot area and the CMOS defaults. Everything on HardDisc is common, byte for byte, apart from nothing.

**CMOS defaults** come from one function in Tools/card (shared by mkimage and rk3399 mkcard), with per-board lines only where hardware demands:
- WimpMode Auto (EDID) on every board;
- Watchdog 16 where a watchdog driver exists, with a Parity.exceptions line for a board without one.

**The builders:**
- **Pi**: `Images/BCM2837 gmake image` gains the Pi 5's p1 files, using mkcard's code with `--pi3`. The image is then the Pi image, and Images/BCM2712 `gmake image` builds the same thing.
- **Pinebook**: one builder, mkvendor's layout. `gmake card` becomes mkvendor (G HardDisc and TRYBOOT), so the "FAT 256 MiB HardDisc" variant goes.

### 2.2 Filing system and sizes

- **HardDisc is ADFS G on every release card.**
  - The permission model below needs owners and modes, which FAT cannot hold.
  - The Pinebook already runs daily on G.
  - The disc plan (17/11) names G as the main disc.
  - mkimage `--g` and mkvendor already make G cards that pass checkg and are read back file by file.
  - FAT stays for p1 and TryBoot only, plus a `--fat` development option for a HardDisc a PC can read.
  - Prerequisite: the G items in the disc plan (hard links, checker, timing on 14 GiB) are signed off. If they are not, the first release ships FAT with the FAT rules in 2.6.
- **Image size**: 7200 MiB, so it fits the smallest supported card (8 GB). The HardDisc grows to fill a larger card at first start (`--grow-max 128`).
- **Recommended card**: 32 GB. That gives room for AppStore installs; the Pinebook filled a 16 GB card. **Minimum**: 8 GB.

### 2.3 What ships: the showcase

Every item below is a build output of this tree or a pinned, checksummed download recorded in Tools/licence/components. Sizes are measured on the live boards or the build. "AS" means it moves to the AppStore.

#### 2.3.1 System

| Item | Ships | Size |
|---|---|---|
| !Boot (5.30 universal + RO800Hook, Configure pages, Natives) | yes | 95 MB |
| !ThemeDefs: Modern and ModernDark (Paper) as the default, Classic themes kept | yes | 55 MB |
| Fonts (Inter, Noto Sans, RISC OS's) | yes | 1 MB |
| RO800Hook.Apps: SciCalc, Edit, Draw, Paint, Chars (native) | yes | in !Boot |
| $.Apps native: AppStore, Camera, Network, Recorder, Remote, Scan, VMs | yes | 37 MB |
| Licensing, $.Licences (NOTICES, NOTICES-Unix, SOURCES with the distributor's address filled in) | yes | 6 MB |

#### 2.3.2 Complete !Unix and !UnixGUI, identical on every board

- **!Unix**: the whole @base group, plus the development group (GCC, binutils, make, gdb if built, pkgconf), the shells and editors already on the boards (bash, dash, nano, vim, git, python3, perl), and **complete man pages** through mandoc. Size: about 650 MB without man pages (Pi 5 measured 644 MB including GCC), plus about 60 MB for man pages (to be measured).
  - Man pages are included, all sections.
  - Names holding ":" (Perl's man3) are carried by the POSIX name mapping (decision 9). Until that is fixed, the card build fails on them rather than dropping them silently.
- **!UnixGUI**: the full runtime as mkappsunix makes it: GTK 3 and 4 data, Qt, Xwayland, icon themes, Mesa, PulseAudio front end. Size: about 970 MB (Pinebook, the fuller of the two).
  - Both boards get the same tree, from the build, never from a board.
  - The runtime folder holds no machine state: the AppStore data moves out of it (2.6).

#### 2.3.3 Apps.Linux: the showcase set

| App | Why | Size |
|---|---|---|
| !Chromium | the browser, GPU and sound proved (compatibility list: works) | 402 MB |
| !LibreOffice | office | 437 MB |
| !GIMP | pictures | 82 MB |
| !Inkscape | drawing | 75 MB |
| !Mousepad | text editor | 9 MB |
| !Foot | terminal | 5 MB |
| !Neovim | developer's editor | 36 MB |
| !MPV | video and music (VLC crashes at start, so it does not ship) | 81 MB |
| !Galculator | small, proves a Debian binary runs unmodified | 1 MB |
| !Doom (Freedoom, BSD) | a game, GPU | 32 MB |
| !ClaudeCode | the launcher only; it downloads on first use and carries none of Claude Code | 0.04 MB |
| **Total** | | **about 1.16 GB** |

To the AppStore:
- Firefox (decision 6), Kicad, SuperTuxKart, Audacity, FileZilla, HandBrake, LibreCAD, OpenSCAD, AbiWord, Gnumeric, Geany, Evince, KeePassXC, Neverball, FreetuxTV, Heretic and Hexen;
- VSCode only as Code-OSS or VSCodium (MIT). Microsoft's VS Code build is not redistributable.

Never shipped:
- Legcord and WasIstLos: third-party clients of Discord and WhatsApp, a terms-of-service risk;
- VLC, until it starts.

#### 2.3.4 Apps.Windows, through Wine (`!Boot.Resources.!Win`, 160 MB, LGPL)

| App | Licence | Size |
|---|---|---|
| PuTTY 0.85 ARM64 | MIT | 1.6 MB |
| Notepad++ 8.9.9.1 ARM64 | GPL-3.0: the source offer must cover it | 27 MB |
| 7-Zip 26.06 ARM64 | LGPL-2.1, BSD-3 and the unRAR restriction (redistributable) | 5.5 MB |

All three are from wincatalogue, SHA-256 checked. The Pi 5 must get !Win as well (parity).

#### 2.3.5 Classics through the translator (freely redistributable only)

From RISC OS Open's HardDisc4 5.30, already recorded in components as Apache-2.0, BSD-3 and BSD-4. These run as 32-bit programs:

| Folder | Contents |
|---|---|
| Apps.Diversions | Blocks, Flasher, Hopper, Madness, MemNow, Meteors, MineHunt, Patience, Puzzle |
| Apps.Utilities | ChangeFSI, ShowScrap, SparkFS (the read-only free one), Patch |
| Apps.Printing | FontPrint, PrintEdit, Printers |
| Apps (HardDisc4's own) | Maestro, CloseUp (Omni dropped 14/12: our file sharing replaces it) |

Documents.Music and Documents.UserGuide go into $.Documents. All of this is about 8 MB.

- **NetSurf** (GPL-2): ship it as RISC OS's own browser, with its source in the offer. Decision 7.
- **Never**: Apps26 (Impression, Symphony, Pendown+, Magpie, ANTterm are commercial); !SparkPlug, unless its freeware terms are confirmed; anything from the DDE.

#### 2.3.6 Demo content: $.Documents.Samples, budget 50 MB

- the wallpapers already in the theme packs (Tools mkwall and mkwalls);
- sample pictures, music and documents only from sources whose licence allows redistribution (CC0 or CC-BY with attribution, the Freedoom data, HardDisc4's Music). Each is recorded with its source and licence in components. None are chosen yet: they need real, licensed files.
- One Draw, one Paint, one Edit and one LibreOffice sample made by us.

#### 2.3.7 The development kit: $.Developer, entirely our own plus GNU

Set up to build straight away:
- Tasks.SDKSetup sets RiscOS64SDK$Dir;
- !Studio opens on Examples.Hello;
- GCC is found in !Unix.

| Part | Source | Ours? | Built | On a card today |
|---|---|---|---|---|
| !Studio (IDE: editor, terminal, git, window designer for Templates, find, API index) | Sources/Apps/Studio | yes, but its editing component is Scintilla and Lexilla (Sources/Lib/Scintilla, third-party) | yes (SDK board tree) | Pinebook (older SDK); not the Pi 5 |
| !Builder, !Compiler, !Linker (desktop front ends) | Tools/sdkdist (SDK Apps) | yes | yes | Pinebook only |
| cc, c++, link (our drivers over GCC) | Tools/sdkdist, SDKFront, sdkrun | yes | yes | Pinebook only |
| ddecc, ddelink, ddeproject, amu (DDE-style command names, our own code, Apache) | Tools/dde | yes | yes | Pinebook only |
| cmhg, resgen, modlink, swigen, asmport, portcheck | Tools/cmhg, resgen, modlink, swigen, asmport, portcheck | yes | yes | Pinebook only |
| GCC 16.2, binutils, make (native) | Sources/Ports recipes gcc, binutils, make | GNU (ruled in) | in the ports build, PENDING in tmerge | both boards, in !Unix.aarch64-elf |
| CLib (musl plus our RISC OS layer), KernelLib | Sources/Lib/CLib, KernelLib | yes (musl is MIT, ruled in as part of CLib) | yes | Pinebook only |
| RISC_OSLib | Sources/Lib/RISC_OSLib | RISC OS Open's library, ported | yes | Pinebook only |
| OSLib headers and liboslib | Sources/Lib/OSLib-upstream (the real OSLib 7.00, GPL with linking exception) with our SWI definitions added | **no**: third-party | yes | Pinebook only |
| Headers (C, C++, RISCOS, Modules), Makefiles, Skeletons | Sources/Programmer/SDK, Tools/sdkdist | yes | yes | Pinebook only |
| Examples: Hello, Panels/!PanelDemo, Desktop, Window, Threads, Posix, Module, Sound, Graphics, Files, Fetch, DragDrop, Editor, Templates, CPlusPlus, RLibDemo, OSLibDemo, OSLibTour | Tools/sdkdist | yes | yes | Pinebook only |
| Docs 01 to 18 | Tools/sdkdist | yes | yes | Pinebook only |
| Debugger module (* commands and GDB stub, in ROM) | Sources/Programmer/Debugger | yes | yes | ROM |
| BBC BASIC | 5.30's BASIC and BASIC64 through the translator | RISC OS Open's | in ROM | ROM |

**Gaps to build, as our own, not third-party substitutes:**
1. A desktop debugger front end: a Studio part or an app over the Debugger module and OS_Debug. Nothing exists.
2. Our own OSLib-style headers and library generated by swigen from the tree's SWI definitions, to replace OSLib-upstream in the SDK. OSLib can then stay only where a port needs it.
3. A Messages and resource editor (Studio edits Messages as text today).
4. A sprite editor of our own, if Paint (RISC OS Open's, ported) does not count as part of the development kit.
5. Scintilla inside Studio: either accept it as a component library or write our own editing component. That is a large piece of work. Decision 12.
6. RISC_OSLib: accept it as part of RISC OS 5 sources, as the OS itself is, or retire it from the SDK in favour of 2.
7. A native BASIC of our own, only if Andy wants BASIC counted as part of the kit.

The SDK's size is 320 MB (Developer) plus GCC in !Unix.

#### 2.3.8 Size budget

| Part | Size |
|---|---|
| !Boot | 95 MB |
| Native apps | 37 MB |
| !Unix complete with man pages | 710 MB |
| !UnixGUI | 970 MB |
| Developer | 320 MB |
| Apps.Linux | 1,160 MB |
| Apps.Windows with !Win | 195 MB |
| Classics and documents | 10 MB |
| Samples | 50 MB |
| Licences | 6 MB |
| **Total** | **about 3.55 GB** |

On the 7200 MiB image this leaves about 3.4 GB free on an 8 GB card, below mkimage's 90% limit. The real figure comes from the first full build. On a 32 GB card it leaves about 28 GB.

Moving Chromium and LibreOffice to the AppStore would save 840 MB. That is the lever if the 8 GB minimum gets tight.

### 2.4 One apps folder: $.Apps, Apps.Linux, Apps.Windows

New layout:

```
$.Apps                 RISC OS applications (native)
$.Apps.Diversions      HardDisc4 games (translated)
$.Apps.Utilities       HardDisc4 utilities
$.Apps.Printing        HardDisc4 printing
$.Apps.Linux           was $.AppsUnix
$.Apps.Windows         was $.AppsWin
$.Developer            the SDK (Andy 09/12), unchanged
$.Documents            UserGuide, Music, Samples
$.Public, $.Scratch    empty
```

Per-user installs go in `$.Home.<user>.Apps.Linux` and `$.Home.<user>.Apps.Windows` (see 2.6).

Everything that names AppsUnix or AppsWin must change: 85 files in the tree. The code ones:

| Where | What changes |
|---|---|
| Sources/Ports/apps/AppStore/appstore.py | APPSTORE_APPS default `<Boot$Dir>.^.Apps.Linux`; the fallback list `/ADFS/HardDisc/Apps/Linux`; the user target `$HOME/Apps/Linux`; messages |
| AppStore/winstore.py | APPSTORE_APPSWIN becomes `Apps/Windows`; messages |
| AppStore !Run, !Help, Messages | the path it sets and the text |
| Sources/Ports/apps/mkappsunix | output `<out>/Apps/Linux` |
| Sources/Ports/apps/Win/mkwinapp | output path |
| Win/bin/winapps | WIN_APPSWIN default, `$HOME/AppsWin` becomes `$HOME/Apps/Windows`, and the `"/AppsWin/" not in real` test |
| Win/!Help, WindowsSubsystem ReadMe | text |
| mkdebapp/debcore.py, ReadMe | target folder |
| ClaudeCode/Launch, !Help | where !Foot is |
| UnixGUI/!Help, launch comments | text |
| LibreOffice/rdinstall | paths |
| Sources/Desktop/Filer/c/thumbnailer | `<Boot$Dir>.^.AppsUnix` becomes `.Apps.Linux`; the fallback |
| Sources/FileSys/FileIndex/c/indexer, c/searchpanel | the `.AppsUnix` and `.AppsWin` tests and the "Linux apps" and "Windows apps" rows, now subfolders of Apps; add the home folders |
| Configure waylandsetup.c (APPSUNIX), winesetup.c (APPSWIN "/ADFS/HardDisc/AppsWin") | from `<Boot$Dir>.^.Apps.Linux` and `.Apps.Windows`, never a hard-coded disc name |
| Configure WineSetup Messages (ResetAsk) | text |
| WaylandServer h/iconbar | comment and any path test |
| Kernel hosttest/crashtest.c | test strings |
| Tools/card/common.list, cardupdate, mkimage `--g` (the AppsWin gid line), mkvendor (`--owner AppsWin=...`), Tools/adfs | the new names and owners |
| Tools/licence/licence | "AppsUnix" in NOTICES-Unix |
| Doc/Plans, Doc/PRM/6-POSIX-Linux-Windows, Doc/Licences, README.md, Images/ReadMe, Licensing | text |
| Tools/pi starts, gpucomp, memhog, demo | test scripts |

A rule for all code: find the folder from `<Boot$Dir>.^.Apps` (or its POSIX equivalent), never `/ADFS/HardDisc/...`. Today four places hard-code ADFS, which fails on a FAT card.

**Migration for existing cards** (a one-off step in the card update set, run by cardupdate, with a dry run first; never automatic at boot):
1. Make `$.Apps.Linux` and `$.Apps.Windows`, and move each application across. This is a rename within one disc: no copying, no space needed (important on the full Pinebook).
2. Rewrite the records that hold paths:
   - the AppStore's installed.json, in its new place (2.6);
   - Wine's `.desktop` files and the WINEPREFIX registry entries that point to `/ADFS/HardDisc/AppsWin`;
   - Configure's Wayland per-app settings (keyed by name; check that the key carries no path);
   - FileIndex's index (rebuild it).
3. Compatibility for one release:
   - on G, `$.AppsUnix` and `$.AppsWin` become symbolic links to the new folders;
   - on FAT (no links), they stay as folders holding only a ReadMe, and a POSIX alias `UnixFS$/ADFS/HardDisc/AppsUnix` (or the FatFS equivalent) is set by RO800Hook's PreDesk while the compatibility release lasts.

   The apps' own !Run files use `<Obey$Dir>` (mkappsunix and debcore), so they work wherever they are. The dry run greps each moved app for "AppsUnix" or "AppsWin" and lists any it finds.
4. The next release removes the links, the alias and the old names from code.

### 2.5 Default Choices (a fresh card)

!Boot.Choices ships **empty** apart from what 5.30's own HardDisc4 has. Every default lives in RO800Hook, which card updates replace, so defaults can never go stale in Choices again. Tools/pi/card/!Boot/Choices goes. The values:

| Setting | Default |
|---|---|
| Screen mode | the monitor's preferred mode from EDID (WimpMode Auto in CMOS on every board). There is no Monitor file pinning 1920x1080; Configure Screen can change it. |
| Theme | Modern (Paper) Light, accent &2A6FDB, picture backdrop: RO800Hook.Boot.PreDesk.ThemeSetup as it is now |
| Network | Ethernet and Wi-Fi on DHCP, IPv6 on; no Wi-Fi networks stored |
| Time | NetTime from pool.ntp.org every 30 minutes; locality UK (GMT/BST) until the first-run questions change it |
| Desktop file | RO800Hook.Boot.Desktop, including RO800Hook.Res, !Internet Resolver and !InetSetup (this fixes the 5.30 copy found in 1.5) |
| Accounts | none. The first start runs the first-run setup (Users2 3.5, proved in QEMU 09/12): language, territory, time zone, the owner account (in wheel), network. |
| RemoteDebug, VNC, SSH, RDP, file sharing | **off** in the release image |
| Watchdog | on (16 s) where the board has a driver |
| Power | the board's default profile; users may change only their own session |

### 2.6 Permissions: ordinary users install apps

**Model: per-user install by default, system-wide by administrators.** It is the same model as macOS (~/Applications) and Flatpak (--user), and it fits "account files owned by the account".

| Place | Owner:group | Mode | Who writes |
|---|---|---|---|
| `$.Apps`, `Apps.Diversions`, `Apps.Utilities`, `Apps.Printing` | root:wheel | 2775 (setgid) | administrators. New objects inherit wheel and are group-writable, as !Boot already does (Users2 6.2). |
| `$.Apps.Linux`, `$.Apps.Windows` | root:wheel | 2775 | administrators: the AppStore's "Install for everyone" |
| `$.Home.<u>.Apps.Linux`, `.Apps.Windows` | u:u | 0755 | the person: the AppStore's default install, with no root and no sudo |
| `!Boot.Resources.!Unix`, `!UnixGUI`, `!Win` (runtime) | root:wheel | 2755, files 0644 or 0755 | card updates and administrators only. User installs never write here. |
| Shared Debian libraries the AppStore adds | system-wide installs: `!UnixGUI.lib` by an administrator. Per-user installs: inside the app's own `lib`. | | |
| AppStore data | system database and cache: `!Boot.Choices.Unix.var.lib.appstore`, root:wheel 2775. Per-user database: `$HOME/.local/share/appstore`. Download cache: `$HOME/.cache/appstore`. | | |
| `$.Public` | root:users | 1777-style (sticky): anyone writes, only owners delete | everyone |
| `$.Scratch` | root:wheel | 0755 | system use only |

Notes on the model:
- Every account is in group `users` (100). Administrators are also in `wheel` (10).
- The AppStore runs as the person. Installing for everyone needs an administrator, and asks for elevation through the Users SWI / sudo path that `appstore.py administrator()` already checks.
- The AppStore data is today under `/opt/unixgui/appstore` inside the runtime. Root owns it, which broke installs, and card updates replace it. It moves to the places above. The Filer, FileIndex, Configure (Wayland, Wine) and the thumbnailer all list both the system folder and the person's own.

**Why this model and not one shared group-writable folder:**
- a folder every account can write lets one account replace an application another runs, which is a trojan path;
- per-user installs need no elevation at all;
- they keep each home owned by its account;
- uninstalling one person's apps never touches anyone else's.

**On a FAT HardDisc** (no owners): the driver reports every object as root:users 0775, as Linux vfat with `gid=users,umask=002` does.
- Every account can write everywhere, and access checks other than RISC OS's locked attribute do not apply.
- The AppStore still installs per user by default, so the behaviour is the same and only the protection is missing.
- Configure Accounts warns once that a FAT disc cannot keep accounts apart. This is the reason the release HardDisc is G.

### 2.7 What never ships

The existing checks are mkimage MACHINE_STATE, cardcheck PERSONAL and mkvendor PERSONAL. Each item below is added to one list in Tools/card, which all of them read:

- **Machine state**:
  - CMOS from a board; RDKey; RemoteAllow and RemoteDebug lines;
  - Crypto.CryptRand.Seed; VNCServer.Passwd;
  - Bluetooth pairings; WiFi networks; ADB keys; KBFlash; PhoneLink; CloudFS tokens; FileShare; Scheduler jobs;
  - WWW (cookies, history);
  - passwd, shadow, ntshadow, group, users; ssh host keys; rdp.
- **AppStore state**: installed, installed.json, catalogue, cache, `*.new`; the !UnixGUI `cache` folder.
- **Leftovers**:
  - `*-prev`, `*prev`, `*-old`, `*Old*`, `*-orig` copies;
  - `/rdtree-modes/log`, `/install-modes/log`;
  - !Boot.Backup, !Boot.ScrapDirs;
  - Loader `ImageOld*`, `kernel_*_prev`, `config_prev`, `boot.scr-old`, `BOOTLOG`.
- **Scratch contents**: Scratch ships empty.
- **Homes and test accounts**: Home ships absent.
- **Other machines' lists and caches**: FileIndex databases, font caches, the theme Cache folders.
- **Not redistributable**: commercial software (Apps26, the DDE, Norcroft), Microsoft's VS Code build, CLib26 until Licensing section 7.1 is settled, and anything without a components block.

### 2.8 Release and development variants

| | Release | Development |
|---|---|---|
| Build | `gmake image` (Pi), `gmake card` (Pinebook) | the same, with `DEV=1`, which adds `--dev Tools/card/dev` |
| HardDisc | G | G (`--fat` possible) |
| RemoteDebug | off | on at boot, with **no key on the image**: a fresh key is made at first start and printed on the serial console and screen. No shared key. |
| Serial console, loud boot | normal | loud (DBTBCMOS) |
| Accounts | first-run | first-run (a test account only through rq or QEMU, never on an image) |
| Name | RiscOS-64-<version>-<board>-<DDMMYYYY>.img.xz | ...-dev-... |

Tools/pi5/card goes. The Pi 5's development overrides become the shared Tools/card/dev, which is the same for every board.

---

## 3. Enforcement and bringing live boards to the standard

### 3.1 In the build

1. **One list.** Partition 2 is defined only by `Tools/card/common.list`; mkimage.list and card.list keep only p1 lines. The Pi 5 joins it. CARD_LISTS in Tools/parity gives BCM2712 the Pi image list, as now, but the Pi image now really holds the Pi 5's p1 too.
2. **The shared parts are required.** For a release (`RELEASE=1`), cardcheck turns PENDING into failure: no `?` source may be missing. The ports' long build becomes a prerequisite of `gmake image` for release. CARD_ALLOW_PENDING stays for development only.
3. **Parity covers the finished images, not only work/disc.** A new `Tools/parity --images` lists partition 2 of each board's finished image (mtools or gdisc) and compares names, types and SHA-256 across boards. Any difference not in Parity.exceptions fails the build. Today's check would not have caught the !UnixGUI 421 MB difference or the missing !Win, because those came from hand installs, not from the build. The image check makes the build the only source.
4. **Licences.** `licence audit` gains a card pass: every top-level item and every application on partition 2 must match a `components` block with `in: card` (or a Sources/Ports recipe). A missing block fails the build. mkvendor's PERSONAL scan and the never-ship list (2.7) run on every image, not only the vendor one.
5. **Names.** The build fails on any staged name that FatFS or ADFS cannot hold, such as ":" in man3. The POSIX mapping must carry it (decision 9).
6. **Paths.** A grep check in `gmake parity` fails on a hard-coded `/ADFS/HardDisc` or `ADFS::HardDisc` in Sources outside tests.
7. **One command.** `gmake release` at Images builds every board's ROM, `boot`, the ports parts, the SDK and the images, then parity `--images`, cardcheck and the licence audit. Andy's "one command, right every time" (12/12).

### 3.2 Live boards

The merge agent's card update set and safe rd script (Tools/card/cardupdate) is the vehicle. With this standard it needs:

1. **The same set for every board**, from the same commit, installed only with that commit's kernel (cards-match-kernel, theme-needs-its-kernel). The kernel length check is already in it.
2. **A space step first.** The Pinebook has 84 MB free, so the order is:
   1. list Scratch and the leftovers (2.7) with sizes;
   2. move them to an external or host copy (rdpull), or ask Andy before deleting anything;
   3. never write a set onto a disc with less free space than the set plus 10%.

   The Pinebook's Scratch alone is 3.86 GB.
3. **Back up, then replace, as now**: replaced units to `$.Scratch.BootBackups.<DDMMYYYY-HHMM>`; .so files sent as `~new` and renamed; Choices, Home and Public untouched; theme caches cleared. Add !Win, !UnixGUI and !Unix as whole units, so the boards' runtimes become identical to the build's.
4. **The apps-folder migration** (2.4) as a separate, dry-run-first step.
5. **Permissions**: a step that sets the owners and modes in 2.6 on G discs. It also chowns each home to its account (`find /home/<u> ! -user <u>` empty afterwards).
6. **Move the AppStore state** out of !UnixGUI into its new places before !UnixGUI is replaced.
7. **Report**: after the install, the script runs the image parity listing against the board's live HardDisc. It prints what differs from the standard, which can only be the person's own items (Home, Choices, their installed apps, Scratch).
8. **Commercial and personal items stay where Andy put them** (Apps26 and so on). The script never deletes them. It lists them as "not part of the standard".

---

## 4. Decisions for Andy

Already ruled and built in: one Apps folder with Apps.Linux and Apps.Windows; complete !Unix and !UnixGUI everywhere; ordinary users can install; a showcase image with the full SDK; the development kit entirely our own plus GNU.

1. **ADFS G for every release HardDisc**, with FAT only for p1, TryBoot and a `--fat` development option. *Recommend yes*: permissions need owners. Condition: the G sign-off items in the disc plan are done first. If they are not, the first release ships FAT with the FAT rules in 2.6.
2. **Pinebook builder**: mkvendor's layout (G and TRYBOOT) becomes the only one, and the FAT `gmake card` variant goes. *Recommend yes.*
3. **Two images** (Pi 3/3B+/5 together; Pinebook) now, and a single universal image later. *Recommend two now.*
4. **Image 7200 MiB** (8 GB minimum) with grow at first start; recommended card 32 GB. *Recommend yes.* Alternative: a 16 GB minimum, if the showcase measures over about 6 GB.
5. **Choices ship empty**, with every default in RO800Hook; Tools/pi/card's Choices is deleted, which fixes the stale Desktop file and the pinned 1920x1080. Screen mode is EDID Auto on every board. *Recommend yes.*
6. **One browser on the card**: Chromium, with Firefox in the AppStore. *Recommend Chromium* (proven: GPU, sound, multi-process). Firefox is smaller, 295 MB against 402 MB.
7. **NetSurf** (GPL-2, RISC OS's own browser) ships in $.Apps as a classic, with its source offer. *Recommend yes.*
8. **Showcase list** as in 2.3.3 to 2.3.6. Legcord and WasIstLos never ship. VS Code only as Code-OSS or VSCodium in the AppStore. VLC stays out until it starts. *Recommend yes.*
9. **Man pages**: complete, all sections. The POSIX path layer maps ":" (and other characters RISC OS forbids) to a reserved character, as FatFS maps names, so `App::Cpan.3` is carried. Until then the build fails rather than dropping pages. *Recommend yes.*
10. **GCC in !Unix** (your 18/11 ruling), and remove `Developer/Tools/GNU` from common.list. *Recommend yes*: one copy, and the boards already have it there.
11. **Permissions model**: per-user installs into Home by default, and "for everyone" into $.Apps.Linux and $.Apps.Windows by administrators. Runtimes are wheel-only. AppStore data leaves !UnixGUI. On FAT, everyone writes, with a warning. *Recommend yes*, rather than one group-writable folder for all users (that is a trojan path).
12. **Scintilla inside !Studio**: keep it as a component library (it is not a tool), or write our own editing component. *Recommend keep for this release* and list it as a gap.
13. **OSLib-upstream in the SDK**: replace it with swigen-generated OSLib-style headers and a library of our own (a gap to build). Keep upstream OSLib only for ports that need it. *Recommend yes.*
14. **RISC_OSLib and BBC BASIC**: count them as part of RISC OS 5's sources, which the OS itself is built from, and not as third-party tools. *Recommend yes.* Alternative: list them as gaps (a native BASIC and our own toolkit library).
15. **Development-kit gaps to build, in order**: a desktop debugger front end; swigen headers (13); a Messages and resource editor; a sprite editor of our own, only if Paint is ruled out as part of the kit. *Recommend this order.*
16. **HardDisc4 classics** go into Apps.Diversions, Apps.Utilities and Apps.Printing, with Documents at $.Documents. *Recommend yes.*
17. **Development variant**: RemoteDebug on with a fresh key made at first start, and never a key on an image. Tools/pi5/card becomes Tools/card/dev for every board. *Recommend yes.*
18. **Release gate**: `gmake release` fails on PENDING, on image parity drift, on a missing licence block, and on hard-coded disc paths. *Recommend yes.*
19. **Live boards**: free the Pinebook's space first (Scratch is 3.86 GB; 84 MB free now). Leftovers move to the host, and nothing is deleted without your word. Then install the same set on every board with its own kernel, followed by the apps migration and the permissions step. *Recommend yes.*
20. **Licensing blockers before any release**: CLib26 in the ROM (Licensing 7.1), the distributor's address in SOURCES, and the !SparkPlug terms. *Directors' decision.*
