/* musl's src/ldso/__dlsym.c for RiscOS-64: dlsym in a static program
 * (dlopen.c, here, says why).  The program's own exported symbols are
 * found through its _DYNAMIC: present only when it was linked with
 * -Wl,--export-dynamic, whose .hash or .gnu.hash, .dynsym and .dynstr
 * riscos64.ld keeps in the read-only segment.  The program is not
 * relocated (it runs where it was linked), so a symbol's value is its
 * address.  libc.so's dynamic loader defines __dlsym itself. */
#include <dlfcn.h>
#include <elf.h>
#include <string.h>
#include "dynlink.h"

extern hidden const char __dl_static_self;
extern weak hidden const size_t _DYNAMIC[];

static uint32_t sysv_hash(const char *s0)
{
	const unsigned char *s = (void *)s0;
	uint_fast32_t h = 0;
	while (*s) {
		h = 16*h + *s++;
		h ^= h>>24 & 0xf0;
	}
	return h & 0xfffffff;
}

static uint32_t gnu_hash(const char *s0)
{
	const unsigned char *s = (void *)s0;
	uint_fast32_t h = 5381;
	for (; *s; s++)
		h += h*32 + *s;
	return h;
}

static const Sym *self_lookup(const char *s)
{
	const size_t *d;
	const Sym *syms = 0;
	const char *strings = 0;
	const uint32_t *hashtab = 0, *ghashtab = 0;
	if (!_DYNAMIC) return 0;
	for (d = _DYNAMIC; d[0]; d += 2) {
		switch (d[0]) {
		case DT_SYMTAB: syms = (const void *)d[1]; break;
		case DT_STRTAB: strings = (const void *)d[1]; break;
		case DT_HASH: hashtab = (const void *)d[1]; break;
		case DT_GNU_HASH: ghashtab = (const void *)d[1]; break;
		}
	}
	if (!syms || !strings) return 0;
	if (hashtab) {
		uint32_t h = sysv_hash(s), i;
		for (i = hashtab[2 + h % hashtab[0]]; i; i = hashtab[2 + hashtab[0] + i])
			if (!strcmp(s, strings + syms[i].st_name)) return syms + i;
		return 0;
	}
	if (ghashtab) {
		uint32_t nbuckets = ghashtab[0], symoffset = ghashtab[1];
		uint32_t bloomsz = ghashtab[2], h1 = gnu_hash(s), h2, i;
		const uint32_t *buckets = ghashtab + 4 + bloomsz * (sizeof(size_t) / 4);
		const uint32_t *chain;
		if (!nbuckets) return 0;
		i = buckets[h1 % nbuckets];
		if (!i) return 0;
		chain = buckets + nbuckets + (i - symoffset);
		for (h1 |= 1;; i++) {
			h2 = *chain++;
			if ((h1 == (h2 | 1)) && !strcmp(s, strings + syms[i].st_name))
				return syms + i;
			if (h2 & 1) break;
		}
	}
	return 0;
}

static void *stub_dlsym(void *restrict p, const char *restrict s, void *restrict ra)
{
	const Sym *sym;
	(void)ra;
	if (p != RTLD_DEFAULT && p != (void *)&__dl_static_self) {
		if (p == RTLD_NEXT) __dl_seterr("Symbol not found: %s", s);
		else __dl_seterr("Invalid library handle %p", p);
		return 0;
	}
	sym = self_lookup(s);
	if (!sym || !sym->st_shndx || ELF64_ST_TYPE(sym->st_info) == STT_TLS
	    || ELF64_ST_BIND(sym->st_info) == STB_LOCAL) {
		__dl_seterr("Symbol not found: %s", s);
		return 0;
	}
	return (void *)sym->st_value;
}

weak_alias(stub_dlsym, __dlsym);

#if _REDIR_TIME64
weak_alias(stub_dlsym, __dlsym_redir_time64);
#endif
