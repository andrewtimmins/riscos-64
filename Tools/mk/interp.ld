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

/* GNU ld script for a RiscOS-64 program: an ELF executable, file type
 * &E1F (Doc.Interface.ABI, "Applications").
 *
 * Link with:  aarch64-elf-ld $(PROGRAM_LDFLAGS) -T program.ld ...
 *
 * The program is linked to run at &8000, the start of application space,
 * and entered at _start (the C library's c.runtime), with SP at the
 * System V start the kernel lays out (argc, argv, envp, the auxiliary
 * vector).  Its code, its read-only data and its
 * writable data are three segments, each starting on a 4 KB page, so that
 * the kernel maps them executable, read-only and read-write; the loader
 * zeroes the writable segment past its data, which is .bss.  Thread-local
 * data (.tdata, .tbss) is described by PT_TLS, from which the C library
 * makes each thread's copy.
 */

OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(_start)

PHDRS
{
  interp PT_INTERP FLAGS(4);
  text   PT_LOAD FLAGS(5);
  rodata PT_LOAD FLAGS(4);
  data   PT_LOAD FLAGS(6);
  tls    PT_TLS  FLAGS(4);
}

SECTIONS
{
  . = 0x8000;

  /* The interpreter's name, in a segment of its own, so the kernel finds
   * it as PT_INTERP and loads it (Sources.Kernel c.elf). */
  .interp : { *(.interp) } :interp :text

  .text   : { *(.text.start) *(.text .text.*) } :text

  . = ALIGN(4096);
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) } :rodata

  . = ALIGN(4096);
  .tdata  : { *(.tdata .tdata.*) } :data :tls
  .tbss   : { *(.tbss .tbss.*) } :data :tls
  .data   : { *(.data .data.*) } :data
  .got    : { *(.got) *(.got.plt) } :data
  .bss    : { *(.bss .bss.* COMMON) } :data
  __program_end = .;

  /DISCARD/ : {
    *(.comment) *(.note .note.*) *(.dynamic) *(.dynsym) *(.dynstr)
    *(.hash) *(.gnu.hash) *(.rela.*) *(.eh_frame .eh_frame_hdr) *(.ARM.attributes)
  }
}
