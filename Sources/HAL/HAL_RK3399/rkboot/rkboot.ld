/* RKBoot's link (Doc.Plans.PinebookBoot 4): one piece at RKBOOT_BASE,
 * 16 MB into RAM: clear of TF-A's BL31 (&40000-&100000), the fallback
 * U-Boot proper (&200000, its device tree after it), the CMOS bytes
 * (&207E000) and the ROM (&2080000, up to &6080000). */
OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(_start)

SECTIONS
{
  . = 0x01000000;
  .image.head : { KEEP(*(.image.head)) }
  .text       : { *(.text .text.*) }
  .rodata     : { *(.rodata .rodata.* .srodata .srodata.*) }
  .data       : { *(.data .data.* .sdata .sdata.*) *(.got .got.*) }
  . = ALIGN(16);
  __rkboot_end = .;
  .bss 0x01800000 (NOLOAD) : {
    __rkboot_bss_start = .;
    *(.bss .bss.* .sbss .sbss.* COMMON)
    . = ALIGN(16);
    __rkboot_bss_end = .;
  }
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.dynamic) *(.dynsym) *(.dynstr) *(.rela.*) *(.interp) *(.hash) *(.gnu.hash) }
}
