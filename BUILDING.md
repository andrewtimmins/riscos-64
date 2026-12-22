# Building RiscOS-64

This page takes you from a fresh clone to a ROM, a card's `!Boot`, and a card image you can write to a microSD card. Everything goes through one script, `./build`, at the top of the tree. It runs the tree's own makefiles and scripts, so nothing it does is hidden; the board makefiles in `Images/<board>` still work on their own.

## What you need

- **Linux.** The prebuilt toolchain is for x86_64 with glibc 2.38 or later (Debian 13, Ubuntu 24.04, Fedora 39 or later); elsewhere `./build toolchain --source` builds it. macOS can build the ROMs, not the ports, the discs or the card images.
- **About 20 GB free** for one board and its card image (about 4 GB for the board, then the 16 GB that the card image step checks for), **30 GB** for everything. `./build` checks the space before each step: 2.5 GB for a ROM, 3 GB for a board, 16 GB for a card image.
- An internet connection the first time (the toolchain, a few source releases, RISC OS Open's HardDisc4).

`./build doctor` checks all of this and prints the exact install command for anything missing (Debian/Ubuntu, Fedora and macOS/Homebrew). The usual set on Debian or Ubuntu is:

```
sudo apt install build-essential make python3 python3-pil git curl xz-utils patch perl file \
    util-linux cmake ninja-build pkg-config mtools fdisk libisl23 libmpc3 libmpfr6 libgmp10 libzstd1 zlib1g
```

and on Fedora:

```
sudo dnf install gcc make python3 python3-pillow git curl xz patch perl file util-linux \
    cmake ninja-build pkgconf mtools isl libmpc mpfr gmp libzstd zlib
```

The ports are built inside an unprivileged user namespace. Ubuntu 24.04 and later restrict those; if `./build doctor` says so, run `sudo sysctl kernel.apparmor_restrict_unprivileged_userns=0`.

## The three commands

```
./build doctor            # what is missing, and how to install it
./build toolchain         # the cross compiler and its SDK runtime (once)
./build pinebook          # or pi3, or pi5: the board's ROM and its card's !Boot and Apps
```

Then, for a whole card image:

```
./build image pinebook    # or pi: one card for the Pi 3B, 3B+ and Pi 5
```

`./build all` does all three boards and both card images. `./build help` lists everything.

| Step | What it makes | Time (8 cores) | Disc space |
|---|---|---|---|
| `./build toolchain` | GCC 16.2 and binutils for `aarch64-elf`, with the SDK runtime, in `~/.cache/riscos64/toolchain` | under a minute (prebuilt); with `--source` GCC is built twice, an hour or more | 300 MB (8 GB while building from source) |
| `./build pinebook --kernel-only` | the ROM: `Images/RK3399/work/Image` | 30 minutes on an 8-core machine (22 minutes of processor time); 110 minutes when the machine was heavily loaded, as much of it runs one module at a time | 1 GB |
| `./build pinebook` | the ROM, the few ports it needs, and the card's `!Boot` and `Apps` in `Images/RK3399/work/disc` | the ROM's time, the ports' (not timed here), then 45 minutes of processor time for the disc (58 minutes here) | about 4 GB: 1 GB the ROM, 2 GB the ports, 1 GB the disc |
| `./build image pinebook` | `Images/RK3399/work/RiscOS-64-dev-pbp-<date>.img` and `.img.xz` | not yet timed; writing and compressing 7 GB takes a while | 8 GB more |

The Pi 3 (`pi3`, `Images/BCM2837/work/kernel8.img`) and Pi 5 (`pi5`, `Images/BCM2712/work/kernel_2712.img`) are built the same way, from the same list of modules.

### What a card image has without the long ports build

A card made this way has the OS, its own applications, the Configure pages and the classic RISC OS 5.30 applications. The parts made by the full ports build (the complete `!Unix` tree, `!UnixGUI`, the native compiler in `$.Developer`; no card carries Linux or Windows applications, which people install themselves) are left out and listed as PENDING. To make them, run `./build ports-all` first (every port and the package repository: many hours and tens of GB) and then `./build image pinebook --full`. `Ports/ReadMe` explains the ports.

### The web browser's engine

`!Web` is two parts. Its front end (`Sources/Apps/Web`) is built with everything else. Its engine, Ladybird's, is built from Ladybird's own source outside this tree, and `Tools/mkdiscapps` copies the staged engine into `!Web.Engine` on the card: by default from `../Ladybird/stage/Engine` beside the tree, or from wherever `WEB_ENGINE` names. Without it the card is still built, with a warning, and `Tools/cardcheck` reports the engine missing; that card's `!Web` opens but shows no pages.

### The Pinebook Pro's loader, RKBoot (in testing)

Release cards start through U-Boot. RKBoot, the loader that replaces U-Boot proper, is built separately and written to a card only by hand:

```
gmake -C Sources/HAL/HAL_RK3399 rkboot          # work/rkboot/rkboot.bin
Tools/rk3399/mkboot --rkboot Sources/HAL/HAL_RK3399/work/rkboot/rkboot.bin --out <dir>
```

`mkboot` makes the FIT for the card's sector 16384 and a `write.sh` with the exact commands to back up, write, check and restore. Its inputs from Debian's U-Boot are checked against pinned SHA-256s. Read [`Doc/Plans/PinebookBoot`](Doc/Plans/PinebookBoot) first: it says what is proven and how to go back.

## Where things go

The build keeps what is not part of the tree in one place, `RISCOS64_HOME`, by default `~/.cache/riscos64` (`$XDG_CACHE_HOME/riscos64`):

| Folder | What | Set it on its own with |
|---|---|---|
| `toolchain` | the cross toolchain from `./build toolchain` | `RISCOS64_TOOLCHAIN` (a toolchain to use instead) |
| `ports-cache` | source releases the ports download | `PORTS_CACHE` |
| `Reference` | RISC OS Open's HardDisc4 5.30, for the card images (`./build reference`) | `REFERENCE_DIR` |
| `toolchain-build` | the source build of the toolchain; delete it afterwards | |
| `tools-venv` | a Python venv with meson 1.11 or later, which the ports need and most distributions do not have yet (`./build tools-venv`; `./build image` and `./build ports-all` make it when needed) | `RISCOS64_TOOLS_VENV` |

The few ports a board needs (FreeRDP for the RDP server and `!Remote`, SANE for `!Scan`, with OpenSSL, zlib, libpng and libjpeg) are built in the tree's `Ports/work` the first time, which takes about 2 GB, most of it OpenSSL's build. If another tree has built them already, `PORTSWORK=<that tree>/Ports/work ./build pinebook` uses them as they are.

The developer tools that are not part of the build keep their files in `RISCOS64_HOME` too, each overridable: QEMU instances in `qemu` (`RQ_HOME`, `Tools/qemu/rq`) and `qemu-virt` (`RQV_HOME`, `Tools/qemu/rqv`); the board's lock and ledger in `.sdd/DesktopPort` (`SDD_DIR`, the board scripts in `Tools/pi`, `Tools/posix` and `Tools/rig`); soak reports in `Backups/reliable` (`Tools/reliable/soak --report`). The 32-bit RISC OS source tree, which some host tests compare against, is expected as `RiscOS` beside this tree (`RISCOS32` names another).

`./build env` shows what the build will use. On the original build machine these live beside the tree (in the tree's parent folder) and the compiler is on the `PATH`; the build finds them there without any setting.

Products stay in the tree, in each component's `work` folder (git ignores them). `git clean -xdf` removes every one.

## Troubleshooting

**`aarch64-elf-ld: cannot find riscos64/lib/crtbegin.o`** (or `crtend.o`, or `libgcc.a`). Every RiscOS-64 program is linked with GCC's start and end files and `libgcc` built for RiscOS-64 on its own C library, the "SDK runtime". A stock `aarch64-elf` toolchain, such as Homebrew's `aarch64-elf-gcc`, does not have them. Run `./build toolchain`: it installs GCC 16.2 with the runtime, and `./build` uses it ahead of anything else on your `PATH`. The tree now stops early with `CLib: ERROR: the SDK runtime is missing` and says this, instead of failing at the link. If you build with `gmake` directly, put `~/.cache/riscos64/toolchain/bin` first on your `PATH`.

**`aarch64-elf-gcc is 15.x; RiscOS-64 is built with 16.2.0`.** Another cross compiler is first on your `PATH`. `./build` puts its own first; with `gmake`, put `~/.cache/riscos64/toolchain/bin` first.

**`./build toolchain` says the prebuilt toolchain is for Linux x86_64.** Use `./build toolchain --source`. It needs `bison`, `flex`, `texinfo` and the GMP, MPFR, MPC, ISL and zstd development packages (`./build doctor` names them for your system) and takes about an hour.

**The compiler fails to start, naming `libisl.so.23` or `libmpc.so.3`.** The prebuilt compiler uses the host's copies of these libraries: install the packages `./build doctor` names. It also needs glibc 2.38 or later (Debian 13, Ubuntu 24.04, Fedora 39 or later); on anything older use `--source`.

**`mkpkg: ... unshare: write failed /proc/self/uid_map: Operation not permitted`.** The ports need unprivileged user namespaces: see "What you need" above.

**`env: 'meson': No such file or directory`** (from `Ports/mkpkg` or `mkrepo`). The ports need meson 1.11 or later. Run `./build tools-venv`; `Ports/mkpkg` puts the venv's `bin` first on `PATH` by itself, so `gmake ports` in `Ports` works afterwards too.

**`needs about N GB free`.** The build checks before it starts. Free some space, or set `BUILD_IGNORE_SPACE=1` if you know better.

**A card image says PENDING.** That is the long ports build not having run, which is expected: see above.

## Making the toolchain archive

On the build machine, `./build package-toolchain` (`Tools/build/packtoolchain`) writes `riscos64-toolchain-gcc16.2.0-linux-x86_64.tar.xz` and its `.sha256` from the installed toolchain and the SDK runtime. `./build toolchain` fetches it from the project's GitHub release `toolchain-16.2.0` (`RISCOS64_TOOLCHAIN_URL` changes where from; `--from FILE` uses a local copy). GCC and binutils are GNU's unmodified releases, under the GPL; their source tarballs should be attached to the same release.
