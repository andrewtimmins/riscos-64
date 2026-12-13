RiscOS-64 evaluation card (kint63p, 22 November 2026)
=========================================================

What this is
  RiscOS-64 is RISC OS rewritten in C for 64-bit Arm (AArch64). It is
  pre-emptive and SMP, and it keeps RISC OS's interfaces and desktop. Old
  26- and 32-bit RISC OS programs run through a built-in translator.
  Ported Unix/GTK programs run as ordinary desktop applications on the
  desktop's own Wayland server. This card is a private preview for one
  hardware vendor. It is a copy of the developer's own machine as it
  runs today, with personal data removed. It is development software and
  it is not a product.

Hardware
  A Raspberry Pi 3 Model B+ (no other board yet). A 1920x1080 60 Hz HDMI
  monitor. A USB keyboard and mouse. Ethernet to a router with DHCP.
  A microSD card of 8 GB or more.

Writing the card (the image is RiscOS-64-kint63p-eval-22112026.img.xz)
  Raspberry Pi Imager: Choose OS > Use Custom > the .img.xz. Choose
     Storage > the card. Answer No to "OS customisation".
  balenaEtcher: Flash from file > the .img.xz > the card > Flash.
  Linux: xz -dc RiscOS-64-kint63p-eval-22112026.img.xz |
           sudo dd of=/dev/sdX bs=4M conv=fsync status=progress
     (/dev/sdX is the whole card. Check it with lsblk first.)
  Check the download against the .sha256 file beside it.

Logging in
  The machine logs in by itself as "demo", an administrator. The account
  has no password. Passwords need a disc that records file owners
  (ADFS G), and this card is FAT32. Wi-Fi, VNC, SSH and remote debugging
  are all off. No networks, keys or pairings are stored on the card.

A 15-minute demonstration
  1  Boot. Power on with the network cable in. The boot screen shows a
     progress bar, and the desktop appears after about a minute: icon bar,
     backdrop, HardDisc. The clock is set from pool.ntp.org.
  2  The desktop. Drag windows around and open menus to see the window
     shadows, translucent menus, zoom effects and hardware display planes.
     Open the Task Manager (the icon at the right of the icon bar) to see
     live memory use and every task.
  3  Configure. Open HardDisc and double-click !Boot. Look at the Network
     page (adapters, routes, names, status; join Wi-Fi here), Disc
     manager (check and format FAT32, exFAT and ADFS G), RAM discs,
     Screen, Windows (effects), Wayland and Users.
  4  Filer. Open HardDisc.Apps.Linux and HardDisc.Apps. Every application
     starts with a double-click, and you can drop a file on one to open it.
     A running Unix program gets its own icon on the icon bar, with a menu
     and an Info window, like a native RISC OS application.
  5  OpenGL. Apps.Linux.!GLGears runs OpenGL ES 2 on the Pi's VideoCore IV
     GPU (Mesa vc4).
  6  Web. Apps.Linux.!Web is WebKitGTK. Try https://www.riscosopen.org/ or
     Wikipedia.
  7  Graphics and sound. Apps.Linux.!GIMP (GIMP 3.0), Apps.Linux.!Inkscape
     (1.4), Apps.Linux.!Audacity (3.7) and Apps.Linux.!MPV (video).
  8  Office and text. !AbiWord, !Gnumeric, !Evince (PDF), !Mousepad,
     !Geany, !LiteXL, !Neovim, and !Foot (a terminal with bash,
     coreutils, git, python3, perl and gcc).
  9  Mail. Apps.Linux.!ClawsMail. You need your own mail account.
 10  Translator. Run 26-bit software from 1990-1994: Apps26.Impression
     (!Publisher), Apps26.Symphony, Apps26.Magpie and Apps26.Pendown+.
     Run 32-bit software too: Apps.!Draw, !Paint, !Edit and !NetSurf,
     Utils.!SparkFS and the Diversions games. Games: !Doom (Freedoom) and
     !Heretic (Blasphemer).

Known limits
  - Only the Raspberry Pi 3B+ is supported, at 1 GB of RAM. Run one big
    program at a time. GIMP and the web browser together can use all the
    memory.
  - The first start of a large program is slow, from 5 to 30 seconds,
    because it is read from the card as it runs.
  - The GPU gives OpenGL ES 2.0 / OpenGL 2.1 only (VideoCore IV).
  - These apps have not yet been tried on hardware: Inkscape, mpv,
    Audacity and Claws Mail. Try them before showing them.
  - !Web: the RISC OS scroll arrows do not scroll the page. Use the page's
    own scroll bar or the mouse wheel.
  - Some old 26/32-bit programs run only in part through the translator.
  - The screen starts at 1920x1080. To change it, set the WimpMode line in
    !Boot/Choices/Boot/PreDesk/Configure/Monitor,feb on partition 2.
  - This is development software, so expect bugs. The serial console
    (GPIO 14/15, 115200 8N1) logs every boot step.

Open decisions for Andy (defaults used here; delete before handing over)
  - GPL/LGPL source: SOURCES.txt offers source on request from Andy for
    three years, instead of a source archive shipped with the card.
  - Apps.!NetSurf is the board's copy. SOURCES.txt points at upstream's
    3.11 source, not at that build's own tree.
  - !SparkFS, !SparkPlug, !ResEd, !ResTest and !ResCreate are on the card
    only under Andy's ruling (private release). They are not free software.

Licences: LICENCES.txt (every component and its licence) and SOURCES.txt
(where to get the corresponding source of each GPL/LGPL item).
