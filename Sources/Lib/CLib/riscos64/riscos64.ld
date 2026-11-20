/* GNU ld script for a RiscOS-64 program built with musl: an ELF
 * executable, file type &E1F (Doc.Interface.ABI, "Applications").
 *
 * As Tools.mk.program/ld (CLib's), at &8000 with 4 KB pages and the code,
 * read-only data and writable data as three segments, the TLS described
 * by PT_TLS; and with what musl and GCC's start and end files use kept:
 * .init and .fini (crti, crtn), the constructor and destructor arrays
 * (musl's __libc_start_init and exit), and the unwinding tables.
 *
 * -appspace-high (riscos64.specs, which defines __riscos64_appspace_high)
 * links it at &0300_0000 instead: the upper range of a native task's
 * application space, above the shared 32-bit module area, to &8000_0000
 * (Doc.Interface.Programs, "Memory"; Kernel h.process, APP_UPPER_BASE),
 * for a program too big for the 32 MB below the area. */

OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(_start)
EXTERN(__riscos64_dynreloc)

PHDRS
{
  text   PT_LOAD FLAGS(5);
  rodata PT_LOAD FLAGS(4);
  data   PT_LOAD FLAGS(6);
  tls    PT_TLS  FLAGS(4);
}

SECTIONS
{
  . = DEFINED(__riscos64_appspace_high) ? 0x3000000 : 0x8000;

  .init   : { KEEP(*(SORT_NONE(.init))) } :text
  .text   : { *(.text.unlikely .text.unlikely.*) *(.text.startup .text.startup.*)
              *(.text .text.*) } :text
  .fini   : { KEEP(*(SORT_NONE(.fini))) } :text

  . = ALIGN(4096);
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) } :rodata
  .eh_frame_hdr : { *(.eh_frame_hdr) } :rodata
  .eh_frame : { KEEP(*(.eh_frame)) } :rodata
  .gcc_except_table : { *(.gcc_except_table .gcc_except_table.*) } :rodata
  /* The program's exported symbols, when it is linked with
   * -Wl,--export-dynamic (as gmodule-2.0.pc asks): CLib's dlopen(NULL) and
   * dlsym look names up in them (src/ldso/riscos64/__dlsym.c), found
   * through .dynamic.  A static link without the option makes none. */
  .hash     : { *(.hash) } :rodata
  .gnu.hash : { *(.gnu.hash) } :rodata
  .dynsym   : { *(.dynsym) } :rodata
  .dynstr   : { *(.dynstr) } :rodata
  /* With it, ld also makes relocations for the GOT entries of the exported
   * symbols (R_AARCH64_GLOB_DAT), which CLib applies at start
   * (src/ldso/riscos64/__dynreloc.c, pulled in by the EXTERN below). */
  .rela.dyn : { *(.rela.got) *(.rela.dyn) *(.rela.bss) *(.rela.data.rel.ro) *(.rela.plt) } :rodata

  . = ALIGN(4096);
  .tdata  : { *(.tdata .tdata.*) } :data :tls
  .tbss   : { *(.tbss .tbss.*) } :data :tls
  .preinit_array : {
    PROVIDE_HIDDEN(__preinit_array_start = .);
    KEEP(*(.preinit_array))
    PROVIDE_HIDDEN(__preinit_array_end = .);
  } :data
  .init_array : {
    PROVIDE_HIDDEN(__init_array_start = .);
    KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
    KEEP(*(.init_array .ctors))
    PROVIDE_HIDDEN(__init_array_end = .);
  } :data
  .fini_array : {
    PROVIDE_HIDDEN(__fini_array_start = .);
    KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))
    KEEP(*(.fini_array .dtors))
    PROVIDE_HIDDEN(__fini_array_end = .);
  } :data
  .data   : { *(.data .data.*) } :data
  .dynamic : { *(.dynamic) } :data
  .got    : { *(.got) *(.got.plt) } :data
  .bss    : { *(.bss .bss.* COMMON) } :data
  _end = .;
  PROVIDE(end = .);

  /DISCARD/ : {
    *(.interp) *(.comment) *(.note .note.*) *(.rela.*) *(.ARM.attributes)
  }
}
