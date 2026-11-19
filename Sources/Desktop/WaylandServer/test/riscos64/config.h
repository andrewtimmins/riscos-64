/* config.h: what weston 14.0.1's meson writes, for its simple clients on
 * RiscOS-64's SDK (Sources.Desktop.WaylandServer GNUmakefile).  No
 * posix_fallocate (the files are made the size they need with ftruncate,
 * os-compatibility.c's fallback). */
#define HAVE_MEMFD_CREATE 1
#define HAVE_MKOSTEMP 1
#define HAVE_STRCHRNUL 1
#define HAVE_BUILTIN_POPCOUNT 1
#define HAVE_BUILTIN_CLZ 1
#define HAVE_BUILTIN_BSWAP32 1
#define HAVE_UNREACHABLE 1
#define PACKAGE_STRING "weston 14.0.1"
#define PACKAGE_VERSION "14.0.1"
