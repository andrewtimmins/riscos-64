# Chapter 4: Porting Linux software

## Introduction

Linux and Unix software is ported to RiscOS-64 by rebuilding it from its
upstream release with the SDK. The machinery is `Ports`: one
recipe per piece of software, a builder (`mkpkg`) that turns recipes into
signed packages (`.rpk`), a repository builder (`mkrepo`), the package
manager `pkg` that installs them into the Unix tree, and `mkappsunix`,
which wraps desktop programs as RISC OS applications in `$.Apps.Linux`.

This chapter covers the recipe format, static and shared linking,
packaging, two worked examples, and the integration points that make a
ported program part of the desktop: Wayland and theming, audio,
printing, notifications, passwords and file dialogues.

All of this is new in RiscOS-64; there is no RISC OS 5.30 equivalent
(GCCSDK's autobuilder is the nearest relative in spirit).

## Overview

```mermaid
flowchart LR
    U[Upstream release + sha256] --> R["recipes/NAME/Recipe (+ overlays/, patches/, files/)"]
    R -->|mkpkg| B["Build in a user namespace: sysroot from makedepends, SDK compiler"]
    B --> P["work/pkgs/NAME-VER-REL.rpk (+ -dev, -doc)"]
    P -->|mkrepo| Repo["work/repo/edge/aarch64: Index, Index.sig, packages/"]
    Repo -->|"pkg install"| Unix["!Boot.Resources.!Unix (/usr)"]
    P -->|mkappsunix| Apps["$.Apps.Linux.!App + !Boot.Resources.!UnixGUI"]
```

## Technical details

### The tools

| Tool | What it does | Source |
|------|--------------|--------|
| `mkpkg [-f] [-n] [-w work] recipe...` | Builds each recipe and every recipe it needs (makedepends), in order, each only if its input hash changed | `Ports/mkpkg`, `lib/build` |
| `mkrepo [-w work] [--no-build] [--partial] [recipe...]` | Builds every recipe, makes and checks the signed repository, installs `@base` into an empty root and verifies it | `Ports/mkrepo` |
| `gmake ports` | `mkrepo` for everything | `Ports/GNUmakefile` |
| `pkg` | On the machine: `update`, `install <pkg|file|@group>`, `remove`, `upgrade`, `list`, `search`, `info`, `files`, `owner` for the packages of `!Unix` | `Ports/pkg/c/main` |
| `mkappsunix [-p pkgs] out` | Makes `!UnixGUI` and the `$.Apps.Linux` applications from packages | `Ports/apps/mkappsunix`, `mkappsunix-apps` |

`pkg` is for `!Unix` only. RISC OS applications and Debian applications
are not `pkg` packages: Debian applications go through `mkdebapp` and
`!AppStore` ([Chapter 5](05-LinuxSubsystem.md)).

Environment: `PORTS_CACHE` (downloads, outside the tree, default
`$RISCOS64_HOME/ports-cache`: `Tools/build/home.sh`), `PORTS_KEY` (the ed25519 signing
key, default `~/.riscos64-pkg/repo.key`, never in the tree),
`PORTS_JOBS`, and `PORTS_SDK_SHA256` (pins a run of builds to one SDK,
by the sha256 of its `libc.a`; `lib/common`).

The build runs in a user namespace with an empty `binfmt_misc`, so no
`configure` can run a RiscOS-64 test program under the host's
qemu-user: configure scripts must be told the answers
(`Ports/ReadMe`, "Building").

### The recipe format

A recipe is a bash fragment, `recipes/<name>/Recipe`, sourced after
`lib/common` and the helpers (`Ports/ReadMe`, "Writing a
recipe"). Fields:

| Field | Meaning |
|-------|---------|
| `name`, `version`, `release` | The package is `name-version-release`; `release` goes up when the recipe or an overlay changes. `epoch=` is rare |
| `origin` | The source's name if not the recipe's |
| `summary`, `description`, `homepage`, `section`, `priority` | As Debian |
| `licence` | SPDX expression; packaging stops without one |
| `source`, `sha256` | Lists, one sha256 per source: a URL, `file::url`, or a file in the recipe directory (`-`) |
| `srcdir` | The release's directory (default: the first archive's top directory) |
| `inputs` | Paths in the tree whose files go into the input hash |
| `makedepends` | Packages unpacked into the sysroot (usually `-dev` parts); nothing else is there |
| `depends`, `provides`, `conflicts`, `replaces`, `recommends`, `suggests` | `name` or `name>=1.2` |
| `subpackages` | Default `<name>-dev <name>-doc` |
| `split_<part>`, `split_main`, `<field>_<part>` | Path patterns and per-part fields |
| `link=shared` | Link the programs on shared objects (below) |
| `relocatable=yes`, `triggers`, `noconf`, `types` | `types=` gives RISC OS file types by pattern: `"usr/x/*.html faf"` |

Functions, each run in the build directory: `prepare()` (optional),
`build()` (configure, make, install with the helpers), `package()`
(optional additions to `$pkgdir`), `check()` (the port's own tests on the
machine; not run by the build).

Helpers: `gnu [configure args]` (an autoconf release, out of tree),
`incopy` (the release copied in, overlays laid over), `overlay`,
`plain [make vars]`, `meson [options]`, `cmake [options]` (meson and
cmake cross files written from `lib/common`; meson must be at least 1.11,
kept in a venv). `cxx_env` sets `CXX`, building CLib's C++ runtime the
first time a recipe asks (`lib/common`, `cxx_env()`).

Variables: `$src`, `$srcdir`, `$builddir`, `$pkgdir`, `$prefix` (`/usr`),
`$sysroot`, `$inc`, `$lib`, `$host`, `$build`, `$jobs`, `$sdk`,
`$uses_sdk`, `$recipedir`, `$work`; `say` and `die` for messages.

**Overlays.** `recipes/<name>/overlays/<release>/<path>` with an
`OVERLAYS` file giving the sha256 of the upstream file each replaces;
checked before every build (`lib/checkoverlays`). The release itself is
never edited. Patches (`patches/<n>-<what>.patch`) are for a few lines
in a large file.

**What every build does to the output** (`lib/tree`, `lib/rpk.py`): ELF
programs are stripped; `.la` files and the info `dir` go; manual-page
links become `.so` lines; every file gets a RISC OS type (an ELF program
or a `#!` script with an x bit is &E1F 0755; a `,xxx` name is that type
with the suffix removed; `types=` rules; otherwise &FFD 0644). A package
is refused if a name is outside `usr`, `etc` or `var`, two names differ
only in case, or a name has a character FAT refuses, ends in a space or
full stop or `,xxx`, or is longer than 255 bytes. Builds are
reproducible: every mtime is the recipe's last commit time.

**Input hash and the `lib/` rule.** The Build-Id covers the recipe
directory, `lib/`, the sources' sha256, `inputs=`, the makedepends'
Build-Ids and the SDK's `libc.a` (`Ports/ReadMe`). So **any edit
under `Ports/lib/` rebuilds every package**, and so does any
change to CLib's `libc.a`. Make `lib/` changes deliberately and in
batches.

### Compiler settings every recipe gets

From `lib/common`: `CC` is the SDK's `aarch64-elf-gcc` with
`-B<sdk>/ -specs=riscos64.specs -std=gnu17
-fzero-init-padding-bits=unions -fPIC`; `CXX` (after `cxx_env`) the same
with `-std=gnu++17`; `CONFIG_SHELL=/bin/sh`; `LC_ALL=C`, `TZ=UTC`. Every
object is position-independent, so any library's static archive can also
become its shared object.

The SDK defines neither `__linux__` nor `__unix__`. GLib, GTK, SDL and
fontconfig choose musl-on-Linux's interfaces by them, so those recipes
add `-D__linux__ -D__unix__` (see `recipes/mousepad/Recipe`). A native
`configure` on the machine needs `--build=aarch64-unknown-riscos`.

### Static or shared

By default a ported program is **static**: every library it needs is
linked in from its archive, and it depends on nothing at run time. This
is the right choice for command-line tools and for anything that must
start before `!Unix` is seen.

With **`link=shared`** in the recipe (`lib/build`, tshared 23/11/2026),
the program is compiled and linked with `riscos64-dynamic.specs` (PIE,
interpreter `/lib/ld-musl-aarch64.so.1`, `--as-needed`), and every
library that has a shared object is NEEDED rather than copied in, so a
task has one copy of GLib's types and GTK's code. Recipes using it today:
abiword, claws-mail, evince, geany, gimp, gnumeric, mousepad, webkitgtk.

Shared objects are made by `lib/shared`:

```
mkso <archive> <soname> [-v <version script>] [-r <pkg-config modules>]
     [-l "<more link arguments>"] [-d <development name>] [-u <regex>]
```

The archive is linked whole with `-Wl,-soname=<soname>` (Debian's
soname, so Debian's programs find ours), upstream's version script where
it has one, and the shared objects of the libraries it uses. It is
installed under its soname as a real file (FAT has no links), with the
development name (`libz.so`) as a linker script `INPUT(<soname>)`. `-u`
first makes hidden global names matching a regex default
(`lib/unhide.py`), for libraries whose static build hides their API.
Each shared object is linked with a hidden `__dso_handle`, which C++
static destructors and `thread_local` need (the dynamic specs have no
`crtbeginS.o`). In a recipe's sysroot every package's shared objects are
moved to `usr/lib/shared` unless the recipe is `link=shared`, so a static
program never meets one by accident.

Traps:

- **`-rpath-link`.** The cross linker does not follow a shared object's
  own NEEDED entries through `-L`. A link that names fewer libraries
  than it needs adds `-Wl,-rpath-link,$sysroot$prefix/lib` (see
  `recipes/gimp/Recipe` and `recipes/evince/Recipe`).
- **The 32 MB of application space.** A static program bigger than the
  32 MB below the shared 32-bit module area is linked `-appspace-high`
  (gimp when static, inkscape, mpv, webkitgtk's processes). A PIE that
  does not fit at &8000 is placed above 4 GB by the kernel (since
  24/11/2026, `Sources/Kernel/c/elf`), so dynamic programs no longer hit
  this limit; older notes saying large programs "cannot be dynamic" are
  out of date.
- **Exporting from a static program.** A program that uses GModule's
  `g_module_open(NULL)` (GtkBuilder signal handlers) needs
  `-Wl,--export-dynamic`; a constructor in an archive member nothing
  names needs `-Wl,-u,<symbol>` (`recipes/mousepad/Recipe`).
- **Replacing a library in use.** Never overwrite a shared object a
  running program has mapped; write a new file and rename it over the
  old one.

### Packages and the repository

A package `<name>-<version>-<release>.rpk` is an xz-compressed pax tar:
`.pkg/Control` (Debian-style fields with `Architecture: aarch64`,
`OS-Depends: RiscOS-64 (>= 8.00)`, `Build-Date` in DD/MM/YYYY,
`Build-Id`), `.pkg/Files` (one line per object: kind, path, mode, RISC
OS type, size, sha256), `.pkg/Signature` (ed25519 over the hashes of
Control and Files), optional `.pkg/Scripts/*`, then the payload. The
repository is `Index` (xz, signed by `Index.sig`, valid 30 days, with
`Group-<name>` fields for `pkg install @<name>`) and `packages/`. The
installed database is `usr/lib/pkg/installed/<name>` and
`etc/pkg/world`. Full formats: `Ports/ReadMe`, "The formats".

Groups (`Ports/groups`): `base` (every machine's `!Unix`: the
tools, CLib, `gcc`, `binutils`, `python3`, `perl`, `git`, and the core
shared objects Linux programs need), `devel`, `gui`.

### Packaging a desktop program: `$.Apps.Linux` and `!UnixGUI`

`mkappsunix` (`Ports/apps/mkappsunix`) makes:

- `Resources/!UnixGUI`, for `$.!Boot.Resources`: what GUI programs share:
  GTK 3's data, the RISC OS GTK theme, DejaVu fonts, XKB data, GSettings
  schemas, fontconfig's configuration, the icon themes, Xwayland, the GUI
  shared objects Debian programs need (`lib/`), and the launcher. Its
  `!Boot` sets `UnixFS$/opt/unixgui` (`Ports/apps/UnixGUI/!Boot,feb`).
- `Apps.Linux/!App` for each program: `!Run`, `!Boot`, `!Help`, sprites made
  from the package's own freedesktop (hicolor) icon by `png2sprite.py`,
  `bin/<program>`, its own `share/` and `etc/`, and an optional
  `Launch` file of quirks.

Each `!Run` is `WimpTask Sh /opt/unixgui/launch <App$Dir> <App> <program> %*0`.
The launcher (`Ports/apps/UnixGUI/launch`):

- detaches at once, so the Filer is not held waiting for a `Wimp_Poll`
  a Wayland program never makes;
- sends all output to the person's own log:
  `$XDG_RUNTIME_DIR/<App>.log`, else `$HOME/.cache/appsunix/<App>.log`,
  else `/tmp/<App>-<uid>.log`; nothing reaches the screen;
- turns RISC OS names of files dropped on the icon into POSIX names;
- reads the program's freedesktop entry for its command line, then
  sources the application's `Launch` file, whose `prepare()` runs before
  the program;
- sets `FONTCONFIG_FILE`, the XDG directories (in RAM, under
  `/dev/shm/appsunix-<uid>`, for the theme and schemas), `GTK_USE_PORTAL=0`,
  `GIO_USE_VFS=local`, `GTK_A11Y=none`, and the GTK theme the person
  chose on the Configure Wayland page.

To add an application, write an `app_<Name>` function in
`mkappsunix-apps` (GIMP's is the full example) or follow the simpler
entries in `mkappsunix` itself, and add an `apps/<Name>/` directory with
`!Boot,feb`, `!Help,fff`, `!Run,feb` and `Launch` (see
`Ports/apps/Mousepad`).

### Worked example 1: a command-line program (nano)

`Ports/recipes/nano/Recipe`:

```bash
name=nano
version=8.2
release=2
summary="The nano editor"
homepage=https://www.nano-editor.org/
licence=GPL-3.0-or-later
section=editors
source="https://www.nano-editor.org/dist/v8/nano-8.2.tar.xz"
sha256="d5ad07dd862facae03051c54c6535e54c7ed7407318783fcad1ad2d7076fffeb"
makedepends="ncurses-dev"

build() {
  CPPFLAGS="$CPPFLAGS -I$inc/ncursesw" NCURSESW_CFLAGS="-I$inc/ncursesw" \
    NCURSESW_LIBS="-lncursesw" gnu --disable-libmagic --enable-utf8
}
```

`./mkpkg nano` builds `ncurses` first if needed, unpacks `ncurses-dev`
into a fresh sysroot, runs nano's `configure` out of tree with the SDK
compiler, installs into `$pkgdir`, splits `nano` and `nano-doc`, types
`/usr/bin/nano` &E1F, and signs the result. On the machine,
`pkg install nano` puts it in `!Unix.bin`, where it runs in a task
window configured as an ANSI terminal.

### Worked example 2: a GTK 3 program on shared objects (Mousepad)

`Ports/recipes/mousepad/Recipe` adds to the same shape:

- `makedepends="gtksourceview4-dev"`, `depends="gtk3"`, `link=shared`;
- `CPPFLAGS="$CPPFLAGS -D__linux__ -D__unix__"` for the GLib/GTK stack;
- `LDFLAGS="$LDFLAGS -Wl,--export-dynamic -Wl,-u,mousepad_get_resource"`
  (GtkBuilder's handlers; the GResource constructor);
- stand-ins for `intltool` in `files/`, as the build machine has none.

`mkappsunix` then makes `$.Apps.Linux.!Mousepad`, whose `Launch` copies
GtkSourceView's commoner language files into RAM before the first start
(`Ports/apps/Mousepad/Launch`). Its `!Help` notes that the window
has the Wimp's own furniture: a plain GTK 3 window draws no shadow, so
the WaylandServer gives it the Wimp's frame.

### Integration points

These are the places where a ported (or Debian) program meets the
desktop. In every case the rule is the same: a Linux interface is a thin
front end on the RISC OS service, never a second implementation.

**Windows: Wayland.** GUI programs are Wayland clients of the
WaylandServer module (`Sources/Desktop/WaylandServer`), which turns each
toplevel into a Wimp window. It offers `wl_compositor`, `wl_shm`,
`wl_subcompositor`, `wl_seat` (pointer, keyboard, touch),
`wl_data_device_manager` (clipboard and drag and drop), `wl_output`,
`xdg_wm_base`, `zxdg_decoration_manager_v1`, KDE's server decoration,
`wp_viewporter`, `wp_presentation`, `wp_fractional_scale_manager_v1`,
`zwp_linux_dmabuf_v1`, `wl_drm`, and two of ours,
`riscos_menu_manager_v1` and `riscos_scroll_manager_v1`, which our GTK
patches use for RISC OS menus and the Wimp's scroll bars
(`recipes/gtk3/patches/`). X11 programs run through Xwayland in
`!UnixGUI` (`Sources/Desktop/WaylandServer/c/xwm`). The frame rule is in
[Chapter 1](01-ChoosingAPath.md). The protocol is described in
[Volume 3: The desktop](../3-Desktop/README.md).

**Theming.** `recipes/gtk3-theme-riscos` is the RISC OS look for GTK 3
(colours and sizes from the Wimp's sources, images made from the Wimp's
tool sprites) and the Modern look's "Paper" light and dark themes for
GTK 3 and GTK 4/libadwaita. The person picks the theme, font and title
bar buttons on the Configure Wayland page
(`Sources/SystemRes/DesktopBoot/Configure/c/waylandsetup`); the launcher
applies it. A port should not hard-code a theme.

**Audio: SDL, PortAudio, PulseAudio, ALSA.** All sound from Linux
programs goes to SoundStream, one stream per program stream, mixed by
SharedSound with every native program's sound; SharedSound steps each
stream's rate to the output's and keeps each stream's volume; the
machine volume is SoundControl's. Nothing in the Linux libraries mixes,
resamples or keeps a volume of its own. The architecture is in
[Volume 4](../4-FilingSystems-Devices/) ([Sound](../4-FilingSystems-Devices/20-Sound.md) and [SoundStream](../4-FilingSystems-Devices/21-SoundStream.md)).

| Interface a program uses | What answers it | What a port does |
|--------------------------|-----------------|------------------|
| SDL2 audio | `recipes/sdl2/files/SDL_riscosaudio.c`, the `riscos` driver, before `dummy`: one SoundStream stream | Nothing: link our SDL2 (static or `libSDL2-2.0.so.0`). The recipe builds SDL with ALSA, PulseAudio, PipeWire, JACK and sndio off |
| SDL2_mixer | On our SDL2 | Nothing |
| PortAudio | `recipes/portaudio`: a RiscOS-64 host API on SoundStream, any rate 8 to 192 kHz (SoundStream resamples); `libportaudio.so.2` under Debian's soname | Nothing; Audacity uses it |
| PulseAudio client API (`libpulse.so.0`, `libpulse-simple.so.0`, `libpulse-mainloop-glib.so.0`) | `recipes/libpulse`: our own client libraries with no server, all 388 names of Debian's libpulse0 17.0 under `PULSE_0`. A `pa_stream` is one SoundStream stream (`files/stream.c`); a record stream is a SoundStream input stream; volume is `SharedSound_HandlerVolume`; the one sink's volume is SoundControl's mixer. Only the sample format and channel layout are converted (to 16-bit stereo), never the rate | For a port with a choice of backend, build its PulseAudio backend (or SDL), not ALSA. Debian programs (Firefox, Chromium, VLC, mpv, GStreamer, libcanberra) need nothing |
| ALSA (`libasound.so.2`) | Debian's own libasound, carried by the program, with ALSA's `default` PCM and control as Debian's alsa-plugins `pulse` plugins (`!UnixGUI.lib.alsa-lib`) on our libpulse: the launcher adds `share/alsa/riscos.conf` to `ALSA_CONFIG_PATH` and sets `ALSA_PLUGIN_DIR` (`Ports/apps/UnixGUI/launch`). One SoundStream stream per PCM, no mixing, resampling or volume in ALSA | Do not build an ALSA backend for a port; use SDL, PortAudio or PulseAudio. Debian ALSA programs need nothing |
| PipeWire's own API, OSS `/dev/dsp`, JACK | Not provided | Use one of the above |

Note on ALSA: this is `Doc/Plans/LinuxBinaries` 6.2's plan, done on
05/12/2026 (Debian's libasound and its pulse plugin, unmodified, with our
libpulse underneath). Until then ALSA programs found no devices.

**Printing: libcups.** `recipes/libcups` is our own CUPS client library on
PrintSpool, with no CUPS server, under Debian's soname `libcups.so.2`:
destinations, `cupsPrintFile(s)`, Create-Job with documents, Get-Jobs,
Cancel-Job and the IPP request calls answered locally. LibreOffice,
Chromium and Wine's winspool see the machine's printers. GTK's own CUPS
print backend's HTTP calls are not covered yet.

**Notifications: libnotify.** `recipes/libnotify` implements libnotify's
API 0.8 on the Notify module's SWIs (`Notify_Send`, polling
`Notify_State` from the GLib main loop for actions), so a program's
notifications are the desktop's own pop-ups.

**Passwords: libsecret.** `recipes/libsecret` is the Secret Service
client, answered by `keyringd` (`Doc/Plans/Keyring` 5).

**Scanning: SANE.** `recipes/sane-backends` (libsane, scanimage, saned).

**File dialogues.** The WaylandServer serves the published file chooser portal
(org.freedesktop.portal.FileChooser, version 3; `Sources/Desktop/WaylandServer/c/portal`)
as RISC OS Save and Open boxes: the Save box is 5.30's Toolbox "Save as" and works by
Message_DataSave to a Filer window; the Open box takes a file dropped on it and has
Browse. `!UnixGUI`'s launcher sets `GTK_USE_PORTAL=1` when the portal is on the session
bus and `UNIXGUI_PORTAL` is not 0, so GTK 3's GtkFileChooserNative and GTK 4's dialogs
use it; the GTK module `riscos-gtk-chooser` (`Ports/recipes/riscos-gtk-chooser`, added
to `GTK_MODULES` by the launcher) turns GTK 3's own GtkFileChooserDialogs into portal
calls too. With `UNIXGUI_PORTAL=0`, or no portal, GTK's own dialogs are used, on POSIX
names, which include every mounted disc as `/FSNAME/DiscName`.

**Drag and drop between Linux and RISC OS programs** (`c/server`). A file dragged from
the Filer onto a Linux window (Message_DataLoad), or data from a RISC OS program's Save
box (Message_DataSave, answered with `<Wimp$Scrap>`), is dropped the Wayland way, as a
`text/uri-list` offer. A Linux program's drag becomes a RISC OS drag; let go over a
RISC OS window, the first file or the text is given by Message_DataSave. Files dropped on
a program's icon in a Filer window reach it as POSIX names.

**Menu bars as RISC OS menus** (`c/appmenu`). Menu over a Linux window opens the
program's menu bar as a Wimp menu, read over the session bus from the published
com.canonical.dbusmenu or org.gtk.Menus interfaces; Adjust keeps it open, as RISC OS
menus stay.

**WaylandServer_Log** (&81E80) puts R0's line on the serial log, never the screen, for
the server program. `*WaylandServer [Start | Stop | Status | Desktop On|Off |
Keymap <name>|Auto]` controls the server.

**GPU.** `recipes/mesa` is Mesa 25.2.8 with softpipe, vc4 (Raspberry Pi,
through the V3D module's `/dev/dri/renderD128`,
`Sources/Video/HWSupport/V3D/c/drm`) and panfrost (Pinebook Pro's
Mali-T860, `Sources/Video/HWSupport/Panfrost/c/drm`); EGL chooses by the
render node's driver name. It provides EGL, OpenGL, OpenGL ES 2/3, GBM
and `libGL.so.1`/`libOpenGL.so.0`/`libGLX.so.0` on EGL. A port links it
statically (`recipes/glgears`) or uses its shared objects.

## Programmer notes

- Copy an existing recipe of the same build system (`nano` for autoconf,
  `fontconfig` for meson) and keep a comment with every configure answer
  saying why.
- Prefer static linking unless the program is one of a family sharing
  GTK; then use `link=shared`.
- Never pass build-machine paths into the package; the tree step checks
  names but not contents.
- For sound, choose SDL, PortAudio or PulseAudio; never ALSA.
- Run `mkpkg -n <recipe>` to see the build order before a long build.
- After a change to `lib/` or CLib, expect every package to rebuild.

## Related

- `Ports/ReadMe` (the authoritative reference), `Doc/Plans/Packages`.
- [Chapter 3](03-SDK.md) for the SDK, [Chapter 5](05-LinuxSubsystem.md)
  for Debian binaries.
- [Volume 4](../4-FilingSystems-Devices/): SoundStream, SharedSound,
  PrintSpool.
