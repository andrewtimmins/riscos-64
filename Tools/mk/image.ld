/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* GNU ld script for a component of an OS image: the HAL, the kernel.
 *
 * Link with:  aarch64-elf-ld -pie --no-dynamic-linker -T image.ld ...
 * then join the components into an image with Tools.romlink, which
 * applies each one's relocations for the address it runs at.
 *
 * The component is linked at address 0.  Three parts, each starting on a
 * 4 KB boundary so the kernel can map each with its own permissions: code
 * (its header first, in section .image.head: the HAL's entry code, the
 * kernel's OS header); read-only data, including the relocation table;
 * writable data and the zero-initialised data, which is not in the file and
 * which the component clears itself before using.  The symbols below tell
 * it where each part is.
 *
 * __image_relocs to __image_relocs_end is the relocation table, which
 * romlink rewrites as a count and then that many 32-bit offsets of 64-bit
 * words in the writable data, so the component can relocate itself again
 * when it moves (Sources.Arch.AArch64 h.relocate).
 */

OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(__image_start)

PHDRS
{
  text    PT_LOAD    FLAGS(5);
  data    PT_LOAD    FLAGS(6);
  dynamic PT_DYNAMIC FLAGS(6);
}

SECTIONS
{
  . = 0;
  __image_start = .;

  .image.head    : { KEEP(*(.image.head)) } :text
  .text          : { *(.text .text.*) }

  . = ALIGN(4096);
  __image_rodata_start = .;
  .rodata        : { *(.rodata .rodata.* .srodata .srodata.*) }
  .rela.dyn      : { *(.rela.dyn) *(.rela.*) }
  .dynsym        : { *(.dynsym) }
  .dynstr        : { *(.dynstr) }
  .hash          : { *(.hash) }
  .gnu.hash      : { *(.gnu.hash) }

  __image_relocs = ADDR(.rela.dyn);
  __image_relocs_end = ADDR(.rela.dyn) + SIZEOF(.rela.dyn);

  . = ALIGN(4096);
  __image_rw_start = .;

  .data          : { *(.data .data.*) } :data
  .dynamic       : { *(.dynamic) } :data :dynamic
  .got           : { *(.got) *(.got.plt) } :data

  .bss (NOLOAD)  : {
    . = ALIGN(16);
    __image_bss_start = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(16);
    __image_bss_end = .;
  }
  __image_end = .;
  __image_size = __image_end - __image_start;
  __image_rodata_offset = __image_rodata_start - __image_start;
  __image_rw_offset = __image_rw_start - __image_start;

  /DISCARD/ : {
    *(.interp) *(.comment) *(.note .note.*)
    *(.eh_frame .eh_frame_hdr) *(.ARM.attributes)
  }
}
