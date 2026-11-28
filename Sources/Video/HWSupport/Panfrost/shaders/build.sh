#!/bin/sh
# Makes h.engine_bin (PanEngine's shaders and templates) with mkengine,
# linked against a build machine's build of Mesa 25.2.8 (unpatched; only
# its NIR, Midgard compiler and genxml packers are used, nothing reaches
# the target).  Usage: build.sh <mesa source> <mesa build dir>, where the
# build dir was made with
#   meson setup -Dgallium-drivers= -Dvulkan-drivers= -Dtools=panfrost
#     -Dllvm=disabled -Dplatforms= (and the rest off) <build> <source>
#   ninja -C <build> src/panfrost/midgard/libpanfrost_midgard.a
#     src/compiler/nir/libnir.a src/util/libmesa_util.a
#     src/compiler/libcompiler.a src/panfrost/util/libpanfrost_util.a
#     src/panfrost/shared/libpanfrost_shared.a
# (Doc.Plans.GPUCompositor 14.9 says how it was done on 28/11/2026.)
set -e
M=${1:?mesa source}; B=${2:?mesa build}
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
# Mesa's own configuration defines (its compile_commands.json, for the
# build machine): the ones its headers look at.
MESA_DEFS="-D__STDC_CONSTANT_MACROS -D__STDC_FORMAT_MACROS -D__STDC_LIMIT_MACROS \
  -DHAVE_ENDIAN_H -DHAVE_STRUCT_TIMESPEC -DHAVE_PTHREAD -DUSE_GCC_ATOMIC_BUILTINS \
  -DHAVE___BUILTIN_BSWAP32 -DHAVE___BUILTIN_BSWAP64 -DHAVE___BUILTIN_CLZ -DHAVE___BUILTIN_CLZLL \
  -DHAVE___BUILTIN_CTZ -DHAVE___BUILTIN_EXPECT -DHAVE___BUILTIN_FFS -DHAVE___BUILTIN_FFSLL \
  -DHAVE___BUILTIN_POPCOUNT -DHAVE___BUILTIN_POPCOUNTLL -DHAVE___BUILTIN_UNREACHABLE \
  -DHAVE_FUNC_ATTRIBUTE_CONST -DHAVE_FUNC_ATTRIBUTE_PURE -DHAVE_FUNC_ATTRIBUTE_UNUSED \
  -DHAVE_FUNC_ATTRIBUTE_FORMAT -DHAVE_FUNC_ATTRIBUTE_PACKED -DHAVE_FUNC_ATTRIBUTE_NORETURN \
  -DHAVE_FUNC_ATTRIBUTE_MALLOC -DHAVE_FUNC_ATTRIBUTE_WARN_UNUSED_RESULT -DHAVE_UINT128 \
  -DHAVE_SECURE_GETENV -DMESA_DEBUG=0 -DNDEBUG"
cc -O1 -g -std=c11 -D_GNU_SOURCE -D_FILE_OFFSET_BITS=64 -DPAN_ARCH=5 $MESA_DEFS \
  -I"$M/include" -I"$M/src" -I"$B/src" -I"$M/src/compiler/nir" -I"$B/src/compiler/nir" \
  -I"$M/src/compiler" -I"$B/src/compiler" -I"$M/src/panfrost" -I"$B/src/panfrost" \
  -I"$M/src/panfrost/genxml" -I"$B/src/panfrost/genxml" -I"$M/src/gallium/include" \
  -I"$M/src/util" -I"$B/src/util" -I"$M/src/panfrost/lib" \
  "$here/mkengine.c" -o "$out/mkengine" \
  "$B/src/panfrost/midgard/libpanfrost_midgard.a" "$B/src/panfrost/midgard/libpanfrost_midgard_disasm.a" "$B/src/panfrost/util/libpanfrost_util.a" \
  "$B/src/panfrost/shared/libpanfrost_shared.a" "$B/src/compiler/nir/libnir.a" \
  "$B/src/compiler/libcompiler.a" "$B/src/util/libmesa_util.a" \
  "$B/src/util/libmesa_util_simd.a" "$B/src/c11/impl/libmesa_util_c11.a" "$B/src/util/blake3/libblake3.a" \
  -lstdc++ -lm -lpthread -lz
"$out/mkengine" "$here/../h/engine_bin"
rm -rf "$out"
