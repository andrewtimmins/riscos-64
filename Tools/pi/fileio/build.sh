#!/bin/sh
# build.sh: fileio, a static RiscOS-64 program, with the tree's SDK (CLib
# must be built: gmake -C Images/BCM2837 builds it).
HERE=$(cd "$(dirname "$0")" && pwd)
SDK="$HERE/../../../Sources/Lib/CLib/work/sdk"
PATH=/opt/aarch64-elf/bin:$PATH aarch64-elf-gcc -B"$SDK/" -specs=riscos64.specs -std=gnu17 \
  -O2 -Wall -Wextra -o "$HERE/fileio" "$HERE/fileio.c"
