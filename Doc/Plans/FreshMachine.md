# Fresh machine: what a new card must contain (09/12/2026, branch tfresh)

Andy: "we need to make sure we setup new machines perfectly". This is the
inventory; it is based on reading the card builders at main c7252af09, not on
a live board (the boards are away). "Today" is what a card built from main
holds. Status: DRAFT, the builders are not yet changed (see "Open").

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
| Apps.!SciCalc | Reference HardDisc4 | yes | NO | yes |
| Apps.!Edit | Tools/pi/card/Apps/!Edit | yes | NO | yes |
| Apps.Draw, Paint, Chars | in the ROM's Resources (Paper: Apps folder on the icon bar) | ROM | ROM | nothing on disc |
| Apps.Configure pages | ROM ResourceFS + Resources.Configure | ROM | ROM | nothing more |
| Apps.!Camera, !Remote, !Scan, !Recorder | Tools/mkdiscapps | yes | yes | yes |
| Apps.!AppStore | Sources/Ports/apps/AppStore/mkappstore | NO | NO (vendor only) | yes |
| AppsUnix | mkappsunix | NO | NO | yes, with !Mousepad and !Foot (decision below) |
| AppsWin | @dir | yes | NO | yes (group wheel 0775 on ADFS G) |
| Public, Scratch | @dir | yes | NO | yes |
| Home | made by Users for each account | - | - | not on the card |
| Developer.RiscOS64SDK (with Apps.!Studio) | Tools/sdkdist mkdist (board zip), tsdk branch | NO | NO | yes (Andy 09/12: SDK on both cards) |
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
* The SDK ships on the card at $.Developer.RiscOS64SDK (Andy, 09/12/2026),
  taken from Tools/sdkdist's board zip, not an App Store item.
* First-run one-time setup is already automatic once PreDesktop runs
  RO800Hook's !Unix section: !Unix.!Boot copies RO800Hook.Unix (etc, var, root,
  local) into Choices on the first boot. The "no /etc" fault was the stale
  card PreDesktop (fixed in main c7252af09).

## Open (blocked, see the report)

* tsdk, tlibs and t3bqemu are not in main; the SDK and rq cannot be used by
  tfresh without merging them in.
* A full ports build for !UnixGUI and @base is many hours; none of the GUI
  packages exist in any worktree today (main's Sources/Ports/work has 15).
