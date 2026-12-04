/* inttypes.h: what libarchive and liblzma use, for ArchiveFS. */
#ifndef ARCHIVEFS_INTTYPES_H
#define ARCHIVEFS_INTTYPES_H
#include <stdint.h>
#define PRId64 "ld"
#define PRIu64 "lu"
#define PRIx64 "lx"
#define PRIX64 "lX"
#define PRIdMAX "ld"
#define PRIuMAX "lu"
#define PRIu32 "u"
#define PRId32 "d"
#define PRIx32 "x"
typedef struct { intmax_t quot, rem; } imaxdiv_t;
intmax_t  strtoimax(const char *s, char **end, int base);
uintmax_t strtoumax(const char *s, char **end, int base);
#endif
