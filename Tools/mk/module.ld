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

/* GNU ld script for a RiscOS-64 module (Doc.Interface.ABI, "Modules").
 *
 * Link with:  aarch64-elf-ld -pie --no-dynamic-linker -T module.ld ...
 * then run Tools.modlink on the result.
 *
 * The module is linked at address 0.  First comes the header cmhg writes
 * (section .riscos.module), then code and read-only data, including the
 * relocations ld generates; modlink rewrites those into the module's own
 * relocation table in place.  The writable segment starts on a 4 KB
 * boundary so the kernel can map it read-write and the rest read-only.
 */

OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(__module_header)

/* Two segments, so the ELF says what the kernel will map: read-only and
 * executable, then read-write.  modlink works from the sections; the
 * segments are for debuggers. */
PHDRS
{
  text    PT_LOAD    FLAGS(5);
  data    PT_LOAD    FLAGS(6);
  dynamic PT_DYNAMIC FLAGS(6);
}

SECTIONS
{
  . = 0;

  .riscos.module : { KEEP(*(.riscos.module)) } :text
  .text          : { *(.text .text.*) }
  .rodata        : { *(.rodata .rodata.* .srodata .srodata.*) }
  .rela.dyn      : { *(.rela.dyn) *(.rela.*) }
  .dynsym        : { *(.dynsym) }
  .dynstr        : { *(.dynstr) }
  .hash          : { *(.hash) }
  .gnu.hash      : { *(.gnu.hash) }

  . = ALIGN(4096);
  __module_rw_start = .;

  .data          : { *(.data .data.*) } :data
  .dynamic       : { *(.dynamic) } :data :dynamic
  .got           : { *(.got) *(.got.plt) } :data

  .bss (NOLOAD)  : { *(.bss .bss.* COMMON) }
  __module_rw_end = .;

  /DISCARD/ : {
    *(.interp) *(.comment) *(.note .note.*)
    *(.eh_frame .eh_frame_hdr) *(.ARM.attributes)
  }
}
