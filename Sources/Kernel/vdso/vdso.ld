/* The vDSO's layout (vdso/vdso): one read-only, executable segment from
 * the ELF header on, so the image works copied flat into pages, at any
 * address: every address in it is its offset in the file. */
PHDRS
{
  text    PT_LOAD    FLAGS(5) FILEHDR PHDRS;
  dynamic PT_DYNAMIC FLAGS(4);
}
SECTIONS
{
  . = SIZEOF_HEADERS;
  .hash           : { *(.hash) }           :text
  .gnu.hash       : { *(.gnu.hash) }
  .dynsym         : { *(.dynsym) }
  .dynstr         : { *(.dynstr) }
  .gnu.version    : { *(.gnu.version) }
  .gnu.version_d  : { *(.gnu.version_d) }
  .gnu.version_r  : { *(.gnu.version_r) }
  .dynamic        : { *(.dynamic) }        :text :dynamic
  .text           : { *(.text*) }          :text
  .got            : { *(.got) *(.got.plt) } :text
  /DISCARD/       : { *(.data*) *(.bss*) *(.note*) *(.comment) *(.eh_frame*) }
}
