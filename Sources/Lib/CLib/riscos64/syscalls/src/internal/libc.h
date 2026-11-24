#ifndef LIBC_H
#define LIBC_H

#include <stdlib.h>
#include <stdio.h>
#include <limits.h>

struct __locale_map;

/* RiscOS-64 (riscos64/OVERLAYS): locale_t has glibc's layout, so that
 * glibc-built code can read it (Doc.Plans.LinuxBinaries 2.3, 2.6): glibc's
 * struct __locale_struct is { __locales[13]; __ctype_b; __ctype_tolower;
 * __ctype_toupper; __names[13] }, and libstdc++'s gnu locale model (Debian's
 * libstdc++.so.6) takes ctype<char>'s table, tolower and toupper straight
 * from the three pointers at 104, 112 and 120.  musl's six categories are
 * the first six of glibc's thirteen (LC_CTYPE..LC_MESSAGES are 0..5 in
 * both); the three point at musl's own tables (__ctype_b_loc and the
 * rest), which are in glibc's bit order and are the same for every
 * locale.  Every locale_t has them: the builtins by LOCALE_GLIBC_INIT, the
 * rest by being copied from one (newlocale, duplocale). */
struct __locale_struct {
	const struct __locale_map *cat[6];
	const void *__glibc_locales[7];
	const unsigned short *__ctype_b;
	const int *__ctype_tolower;
	const int *__ctype_toupper;
	const char *__names[13];
};
extern hidden const unsigned short __ctype_b_table[384];
extern hidden const int __ctype_tolower_table[384], __ctype_toupper_table[384];
#define LOCALE_GLIBC_INIT .__ctype_b = __ctype_b_table + 128, \
	.__ctype_tolower = __ctype_tolower_table + 128, \
	.__ctype_toupper = __ctype_toupper_table + 128

struct tls_module {
	struct tls_module *next;
	void *image;
	size_t len, size, align, offset;
};

struct __libc {
	char can_do_threads;
	char threaded;
	char secure;
	volatile signed char need_locks;
	int threads_minus_1;
	size_t *auxv;
	struct tls_module *tls_head;
	size_t tls_size, tls_align, tls_cnt;
	size_t page_size;
	struct __locale_struct global_locale;
};

#ifndef PAGE_SIZE
#define PAGE_SIZE libc.page_size
#endif

extern hidden struct __libc __libc;
#define libc __libc

hidden void __init_libc(char **, char *);
hidden void __init_tls(size_t *);
hidden void __init_ssp(void *);
hidden void __libc_start_init(void);
hidden void __funcs_on_exit(void);
hidden void __funcs_on_quick_exit(void);
hidden void __libc_exit_fini(void);
hidden void __fork_handler(int);

extern hidden size_t __hwcap;
extern hidden size_t __sysinfo;
extern char *__progname, *__progname_full;

extern hidden const char __libc_version[];

hidden void __synccall(void (*)(void *), void *);
hidden int __setxid(int, int, int, int);

#endif
