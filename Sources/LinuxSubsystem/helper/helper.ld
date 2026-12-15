/* LinuxSubsystem's helper (helper c.helper): position-independent, put
 * anywhere above 4 GB by the kernel as an interpreter, relocating itself
 * from its RELATIVE entries.  Two loadable segments, code then data, never
 * both writable and executable (Kernel c.elf refuses that). */

OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(_start)

PHDRS
{
  text    PT_LOAD FLAGS(5);
  data    PT_LOAD FLAGS(6);
  dynamic PT_DYNAMIC FLAGS(6);
}

SECTIONS
{
  . = 0;
  __helper_base = .;
  .text : { *(.text.start) *(.text .text.*) } :text
  .rela.dyn : { __rela_start = .; *(.rela.*) __rela_end = .; } :text
  .dynsym : { *(.dynsym) } :text
  .dynstr : { *(.dynstr) } :text
  .hash : { *(.hash) } :text
  .gnu.hash : { *(.gnu.hash) } :text
  . = ALIGN(4096);
  /* Constants with the data: libc.a is not position-independent code, so
   * a constant table of pointers is in .rodata and needs relocating. */
  .rodata : { *(.rodata .rodata.*) } :data
  .data.rel.ro : { *(.data.rel.ro .data.rel.ro.*) } :data
  .dynamic : { *(.dynamic) } :data :dynamic
  .got : { *(.got) *(.got.plt) } :data
  .data : { *(.data .data.*) } :data
  .bss : { *(.bss .bss.*) *(COMMON) } :data
  . = ALIGN(4096);
  __helper_end = .;
  /DISCARD/ : { *(.comment) *(.note.*) *(.eh_frame*) *(.interp) }
}
