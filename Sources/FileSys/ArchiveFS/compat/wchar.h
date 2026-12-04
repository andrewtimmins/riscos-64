/* wchar.h: the wide characters libarchive uses, for ArchiveFS (c.compat).
 * The only multibyte encoding is UTF-8; wchar_t is 32 bits. */
#ifndef ARCHIVEFS_WCHAR_H
#define ARCHIVEFS_WCHAR_H
#include <stddef.h>
#include <stdint.h>
typedef unsigned wint_t;
typedef struct { unsigned state; } mbstate_t;
#define WEOF ((wint_t)-1)
#ifndef WCHAR_MAX
#define WCHAR_MAX __WCHAR_MAX__
#define WCHAR_MIN __WCHAR_MIN__
#endif
size_t   wcslen(const wchar_t *s);
wchar_t *wcscpy(wchar_t *d, const wchar_t *s);
wchar_t *wcsncpy(wchar_t *d, const wchar_t *s, size_t n);
int      wcscmp(const wchar_t *a, const wchar_t *b);
int      wcsncmp(const wchar_t *a, const wchar_t *b, size_t n);
wchar_t *wcschr(const wchar_t *s, wchar_t c);
wchar_t *wcsrchr(const wchar_t *s, wchar_t c);
int      wmemcmp(const wchar_t *a, const wchar_t *b, size_t n);
wchar_t *wmemcpy(wchar_t *d, const wchar_t *s, size_t n);
wchar_t *wmemmove(wchar_t *d, const wchar_t *s, size_t n);
size_t   wcrtomb(char *s, wchar_t c, mbstate_t *ps);
size_t   mbrtowc(wchar_t *pwc, const char *s, size_t n, mbstate_t *ps);
int      mbtowc(wchar_t *pwc, const char *s, size_t n);
int      wctomb(char *s, wchar_t c);
size_t   mbstowcs(wchar_t *d, const char *s, size_t n);
size_t   wcstombs(char *d, const wchar_t *s, size_t n);
int      mbsinit(const mbstate_t *ps);
#ifndef MB_CUR_MAX
#define MB_CUR_MAX 4
#endif
#ifndef MB_LEN_MAX
#define MB_LEN_MAX 4
#endif
#endif
