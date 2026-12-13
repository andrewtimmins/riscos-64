# Fresh machine: what a new card must contain (09/12/2026, branch tfresh)

Andy: "we need to make sure we setup new machines perfectly". This is the
inventory; it is based on reading the card builders at main c7252af09, not on
a live board (the boards are away). "Today" is what a card built from main
holds. Status: builders changed (see "What changed").

## The three builders that have drifted

| Builder | Makes | HardDisc contents |
|---|---|---|
| Tools/pi/mkimage + mkimage.list (gmake image, Images/BCM2837) | Pi card, FAT32 | work/disc/!Boot, Tools/pi/card Choices, Apps: SciCalc, Edit, Camera, Remote, Scan, Recorder; Licensing, Licences; Public, Scratch, AppsWin |
| Images/RK3399 `gmake card` (Tools/rk3399/mkcard --harddisc work/disc) | Pinebook card | work/disc only: !Boot and Apps (Camera, Remote, Scan, Recorder). No Choices, SciCalc, Edit, Licences, Public, Scratch, AppsWin |
| Tools/rk3399/mkvendor | Pinebook vendor card, ADFS G | the Pi list plus !UnixGUI, AppsUnix, !AppStore, but only from `--unix DIR` "laid out by mkappsunix or copied off a machine" |
| Tools/qemu/rq build (t3bqemu) | QEMU disc | mkimage.list plus its own PreDesktop and Monitor |

## Inventory (top level and !Boot.Resources)

Columns: source in the tree; on a fresh Pi card from main; on a fresh Pinebook
card from main; should it be there.

| Item | Source in the tree | Pi | PBP | Should |
|---|---|---|---|---|
| !Boot (5.30 universal + RO800Hook) | Tools/mkboot from SystemRes/DesktopBoot, Reference zip | yes | yes | yes |
| !Boot.Choices | Pi: Tools/pi/card/!Boot/Choices (a copy of RO800Hook's template plus the Pi screen/backdrop/NetTime); PBP: none, SetChoices copies the template at first boot | yes | template at first boot | yes; common part from one place, screen mode per board |
| !Boot.Loader | mount point for partition 1 | yes | yes | yes |
| Resources.!Unix (usr) | Sources/Ports recipes (@base) via mkboot --unixroot; today mkboot --usr nothing, so only unix-app, passwd, su, sudo, keyring, locate, libc.so | thin | thin | full @base (see Open) |
| Resources.!UnixGUI | Sources/Ports/apps/mkappsunix (unixgui_theme, libs_gui, Xwayland) | NO | NO | yes (Andy's finding) |
| Resources.!Fonts, !ThemeDefs, !Internet, !Certs, !Scrap, !System(.800), !Unicode, !PrintDefs, Configure, Wimp | mkboot | yes | yes | yes |
| Resources.!Bin | tbinloc (not merged) | no | no | yes once tbinloc merges; created by Users at log-in (bin-lives-in-boot) |
| !Boot.RO800Hook.Apps.!SciCalc | Reference HardDisc4 (32-bit, for the translator) | yes | yes | yes |
| !Boot.RO800Hook.Apps.!Edit, !Draw, !Paint, !Chars | Sources/Apps/Edit, Draw, Paint, Chars (native), via Tools/mkdiscapps | yes | yes | yes. The OS's own applications are in its hook, not $.Apps (Andy 10/12/2026); the older hooks' 32-bit copies are for the older OSes and are untouched; cardcheck fails a card with any of them in $.Apps |
| Apps.Configure pages | ROM ResourceFS + Resources.Configure | ROM | ROM | nothing more |
| !Boot.RO800Hook.Apps.!Camera, !Remote, !Scan, !Recorder | Tools/mkdiscapps | yes | yes | yes |
| Apps (empty: the person's) | @dir | yes | yes | yes |
| Apps.!AppStore (stays in $.Apps where Andy put it: it updates itself in place) | Sources/Ports/apps/AppStore/mkappstore | NO | NO (vendor only) | yes |
| AppsUnix | mkappsunix | NO | NO | yes, with !Mousepad and !Foot (decision below) |
| AppsWin | @dir | yes | NO | yes (group wheel 0775 on ADFS G) |
| Public, Scratch | @dir | yes | NO | yes |
| Home | made by Users for each account | - | - | not on the card |
| Developer (the SDK itself: Apps.!Studio, Bin, Docs, Examples, Include, Lib, Tools, !SDKSetup; no SDK subfolder) | Tools/sdkdist mkdist board, via Tools/card/mkparts | NO | NO | yes (Andy 09/12: SDK on both cards, in $.Developer) |
| Licensing, Licences | Licensing, Doc/Licences | yes | NO | yes |
| Fonts | SystemRes/DesktopBoot/Fonts into !Boot.Resources.!Fonts | yes | yes | yes |
| Themes (Modern, ModernDark, ...) | DesktopBoot/Themes into !ThemeDefs | yes | yes | yes |
| Partition 1: Pi firmware, config.txt, cmdline.txt, kernel8.img, CMOS | Tools/pi/firmware, Images/BCM2837 | yes | - | yes |
| Pinebook: U-Boot, boot.scr, riscos.txt, Image, CMOS, Loader | Images/RK3399, Tools/rk3399 | - | yes | yes |

Never on a card (Andy's personal files and test leftovers, as mkvendor's
PERSONAL list): passwd/shadow/group, Home, Wi-Fi networks, Bluetooth pairs,
VNCServer.Passwd, CryptRand.Seed, RemoteDebug allow lines, $.Scratch
backups and tests, -prev copies, rdtree bookkeeping, ssh keys, hand-made
Bin folders, DDE (commercial).

## Decisions

* AppsUnix ships with !Mousepad and !Foot. Reason: the Linux GUI runtime is
  invisible with nothing to run on it, both are small, and everything else is
  an App Store install (VLC, Chromium, LibreOffice are user choices and
  hundreds of MB). An empty folder would tell a new person nothing.
* The SDK ships on the card as $.Developer itself (Andy, 09/12/2026: no SDK
  subfolder; RiscOS64SDK$Dir is $.Developer), from Tools/sdkdist mkdist
  board, not an App Store item. Studio, !SDKSetup and the guides were changed to match.
* Cards are laid out for 8 GB (7200 MiB image), the smallest supported card.
* First-run one-time setup is already automatic once PreDesktop runs
  RO800Hook's !Unix section: !Unix.!Boot copies RO800Hook.Unix (etc, var, root,
  local) into Choices on the first boot. The "no /etc" fault was the stale
  card PreDesktop (fixed in main c7252af09).

## What changed

* Tools/card/common.list is the one list for the HardDisc, used by the Pi
  card (Tools/pi/mkimage.list includes it), the Pinebook card (Tools/rk3399/
  card.list, staged by `mkimage --stage-only` for mkcard), mkvendor and rq.
  List syntax gained include, `{work}`, `?` (optional, PENDING if the build
  has not run), `need` and `need?`.
* Tools/cardcheck reads the finished image and the list and reports MISSING
  (exit 1), PENDING (exit 2) and PERSONAL names. Both `gmake image` and
  `gmake card` (and mkvendor) run it; PENDING fails the build unless
  CARD_ALLOW_PENDING=1.
* Tools/card/mkparts builds the App Store, !UnixGUI with AppsUnix, and the
  SDK from the tree into Tools/card/work and Tools/sdkdist/work.
* The Makefiles use the ports' root (Sources/Ports/work/root) as !Unix (@base)
  when it exists.

## QEMU proof (09/12/2026, rq instance 6, RQ_HOME /projects/riscos-64/qemu-tfresh)

A fresh disc from Tools/pi/mkimage.list (8 GB image, 8127 MiB HardDisc) on the
tfresh kernel (with t3bqemu's speed-up); screenshots in Doc/Testing/FreshMachine.

| Check | Result |
|---|---|
| First run (01-boot, 04, 09) | starts by itself; account "tester" made (Home.tester, etc passwd/group/shadow/users in !Boot.Choices.Unix.etc) |
| !Unix booted | UnixFS$ set (/usr, /etc, /var, /root, /lib, /bin, /home...); /etc, /var, root, local created from the template on first boot: no manual step |
| Desktop (11) | Pinboard, HardDisc, Apps, Bin on the icon bar |
| Configure pages (15) | all 35 pages of RO800Hook.Res.Configure started from the card (Accounts, Board, Firewall, Phone, Network...) |
| $.AppsUnix | exists (empty until the ports build) |
| Unix shell | `Sh` runs under WimpTask (dash): output file written; no `ls`: @base not built |
| App Store (14, 15) | opens, lists packages from its bundled catalogue, but its worker needs !Unix python3: "cannot run its worker (python3 ...)" until @base |
| SDK | $.Developer holds the SDK; RiscOS64SDK$Dir = $.Developer set after boot by Tasks.SDKSetup (a few minutes into the desktop under QEMU's load) |
| !Studio (24, 26) | opens on the Hello project from $.Developer.Examples; Build fails "sdkrun: cannot run ..." because Tools/GNU (native make, gcc) is pending the ports build |
| !UnixGUI | NOT on the card: pending (no GUI packages built) |
| Bin | the icon bar Bin shows; Resources.!Bin is tbinloc's, not merged |

## Open

* The ports' long build (gmake ports) is not run: !UnixGUI, AppsUnix
  (!Mousepad, !Foot), the full !Unix (@base) and the SDK's native
  gcc/binutils/make are PENDING on every card until it has.
* The Bin (!Boot.Resources.!Bin) is branch tbinloc, not merged.
* Growing the card's HardDisc to a bigger card is not done by the tools
  (FAT, and ADFS G's grow is Andy's undecided option 2).
