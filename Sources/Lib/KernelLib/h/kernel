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

/* kernel.h: the part of the C library's kernel interface that modules use,
 * for RiscOS-64 (AArch64).
 *
 * The names and meanings are those of RISC_OSLib's clib/h/kernel.  The one
 * difference is width: a register is 64 bits, so _kernel_swi_regs holds
 * longs (Doc.Interface.ABI, "C veneers").  An int stored in r[n] still works
 * for a SWI parameter documented as 32-bit, because the SWI uses only the low
 * 32 bits of such a register.
 */

#ifndef __kernel_h
#define __kernel_h

#include <stdint.h>

typedef struct {
  long r[10];                   /* only r0 - r9 matter for SWIs */
} _kernel_swi_regs;

typedef struct _kernel_oserror {
  int  errnum;                  /* error number */
  char errmess[252];            /* error message (zero terminated) */
} _kernel_oserror;

#ifdef __cplusplus
extern "C" {
#endif

/* Generic SWI interface.  Returns NULL if there was no error.  The SWI is
 * called with the X bit set unless _kernel_NONX is ORed into no, in which
 * case an error does not return.  in and out may be the same block. */
#define _kernel_NONX 0x80000000
extern _kernel_oserror *_kernel_swi(int no, _kernel_swi_regs *in,
                                    _kernel_swi_regs *out);

/* As _kernel_swi, and *carry is set to the C flag on exit. */
extern _kernel_oserror *_kernel_swi_c(int no, _kernel_swi_regs *in,
                                      _kernel_swi_regs *out, int *carry);

/* The functions below return >= 0 on success, -1 if the SWI set C without
 * an error, or _kernel_ERROR if it returned an error, which
 * _kernel_last_oserror then describes. */
#define _kernel_ERROR (-2)

/* OS_Byte: R1 in bits 0-7, R2 in bits 8-15, 1 in bit 16 if C was set,
 * 0 in the top byte; or _kernel_ERROR. */
extern int _kernel_osbyte(int op, int x, int y);
extern int _kernel_osrdch(void);
extern int _kernel_oswrch(int ch);
extern int _kernel_oscli(const char *s);

/* The last error returned by a SWI called through these functions since
 * the last call of this function, or NULL. */
extern _kernel_oserror *_kernel_last_oserror(void);

/* The calling thread's handle, the number OS_Thread 4 (Self) and OS_Process
 * 5's R1 give for it, read without a SWI: the scheduler keeps it in
 * CONTEXTIDR_EL1 at every switch (Doc.Interface.ABI, "Registers").  For
 * module code at EL1 only.  A program at EL0 cannot read the register and
 * must not call this; it asks OS_Thread 4. */
#ifdef __aarch64__
static inline uint64_t _kernel_thread_handle(void)
{
  uint64_t handle;

  __asm__ volatile("mrs %0, contextidr_el1" : "=r"(handle));
  return handle;
}
#endif

extern _kernel_oserror *_kernel_getenv(const char *name, char *buffer, unsigned size);
extern _kernel_oserror *_kernel_setenv(const char *name, const char *value);

#ifdef __cplusplus
}
#endif

#endif
