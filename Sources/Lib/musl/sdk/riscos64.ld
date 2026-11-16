/* GNU ld script for a RiscOS-64 program built with musl: an ELF
 * executable, file type &E1F (Doc.Interface.ABI, "Applications").
 *
 * As Tools.mk.program/ld (CLib's), at &8000 with 4 KB pages and the code,
 * read-only data and writable data as three segments, the TLS described
 * by PT_TLS; and with what musl and GCC's start and end files use kept:
 * .init and .fini (crti, crtn), the constructor and destructor arrays
 * (musl's __libc_start_init and exit), and the unwinding tables. */

OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(_start)

PHDRS
{
  text   PT_LOAD FLAGS(5);
  rodata PT_LOAD FLAGS(4);
  data   PT_LOAD FLAGS(6);
  tls    PT_TLS  FLAGS(4);
}

SECTIONS
{
  . = 0x8000;

  .init   : { KEEP(*(SORT_NONE(.init))) } :text
  .text   : { *(.text.unlikely .text.unlikely.*) *(.text.startup .text.startup.*)
              *(.text .text.*) } :text
  .fini   : { KEEP(*(SORT_NONE(.fini))) } :text

  . = ALIGN(4096);
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) } :rodata
  .eh_frame_hdr : { *(.eh_frame_hdr) } :rodata
  .eh_frame : { KEEP(*(.eh_frame)) } :rodata
  .gcc_except_table : { *(.gcc_except_table .gcc_except_table.*) } :rodata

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
  .got    : { *(.got) *(.got.plt) } :data
  .bss    : { *(.bss .bss.* COMMON) } :data
  _end = .;
  PROVIDE(end = .);

  /DISCARD/ : {
    *(.interp) *(.comment) *(.note .note.*) *(.dynamic) *(.dynsym) *(.dynstr)
    *(.hash) *(.gnu.hash) *(.rela.*) *(.ARM.attributes)
  }
}
