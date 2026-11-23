/* A static program's own dynamic relocations, applied at start: RiscOS-64
 * (no musl original).  Linked with -Wl,--export-dynamic (dlopen.c, here,
 * says why), a program's exported symbols count as preemptible, so ld
 * leaves the GOT entries that position-independent code (GLib, GTK...)
 * reaches them through as zero, each with an R_AARCH64_GLOB_DAT for a
 * dynamic loader to fill, which a static program has not got.  riscos64.ld
 * keeps those relocations (.rela.dyn) and pulls this in (EXTERN), and they
 * are applied here before any constructor runs: the first entry of
 * .init_array (SORT_BY_INIT_PRIORITY puts .init_array.00000 first).  Every
 * symbol is the program's own and the program runs where it was linked, so
 * a value is the symbol's st_value (0 for an undefined weak one).  Without
 * the option there is no _DYNAMIC and nothing to do. */
#include <elf.h>
#include <stddef.h>
#include "dynlink.h"

extern weak hidden const size_t _DYNAMIC[];
/* The dynamic loader's entry: in libc.so (which is the loader), never in a
 * static program. */
extern weak void _dlstart(void);

static void apply(const Elf64_Rela *r, size_t size, const Sym *syms)
{
	const Elf64_Rela *end = (const void *)((const char *)r + size);
	for (; r < end; r++) {
		size_t *where = (size_t *)r->r_offset;
		const Sym *s = syms + ELF64_R_SYM(r->r_info);
		size_t value = s->st_shndx ? s->st_value : 0;
		switch (ELF64_R_TYPE(r->r_info)) {
		case R_AARCH64_GLOB_DAT:
		case R_AARCH64_JUMP_SLOT:
		case R_AARCH64_ABS64:
			*where = value + r->r_addend;
			break;
		case R_AARCH64_RELATIVE:
			*where = r->r_addend;
			break;
		}
	}
}

hidden void __riscos64_dynreloc(void)
{
	const size_t *d;
	const Elf64_Rela *rela = 0, *jmprel = 0;
	size_t relasz = 0, pltrelsz = 0;
	const Sym *syms = 0;
	/* In libc.so this is the loader's own constructor, and the loader
	 * has relocated libc.so already; its _DYNAMIC's addresses are
	 * offsets from where it was put, not addresses, and reading them as
	 * addresses faulted in Debian's galculator (23/11/2026). */
	if (!_DYNAMIC || _dlstart) return;
	for (d = _DYNAMIC; d[0]; d += 2) {
		switch (d[0]) {
		case DT_RELA: rela = (const void *)d[1]; break;
		case DT_RELASZ: relasz = d[1]; break;
		case DT_JMPREL: jmprel = (const void *)d[1]; break;
		case DT_PLTRELSZ: pltrelsz = d[1]; break;
		case DT_SYMTAB: syms = (const void *)d[1]; break;
		}
	}
	if (!syms) return;
	if (rela) apply(rela, relasz, syms);
	if (jmprel) apply(jmprel, pltrelsz, syms);
}

__attribute__((used, section(".init_array.00000")))
static void (*const dynreloc_entry)(void) = __riscos64_dynreloc;
