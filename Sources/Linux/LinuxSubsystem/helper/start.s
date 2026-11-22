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

/* The helper's way in and out (helper c.helper).
 *
 * _start: the kernel starts a Linux task here, as a static program's
 * interpreter (Kernel c.elf), with SP at argc.  It relocates itself, tells
 * LinuxSubsystem where its dispatcher is, and goes to the program's entry
 * (AT_ENTRY) with SP as it was and every other register 0, as Linux
 * starts a static program.
 *
 * helper_dispatch: LinuxSubsystem sends a system call here, at EL0, with
 * X0 and SP the block it saved the program's registers in (X0 to X30, SP,
 * PC, PSTATE: 34 words).  The program's floating point and SIMD
 * registers are saved below it, since the C code may use them, and put
 * back before OS_Subsystem 7 (Resume) carries the program on with the
 * block's registers, X0 the answer.
 *
 * helper_restorer: a signal handler's return, through OS_Signal 7, from
 * SP the frame, as Linux's vDSO __kernel_rt_sigreturn is. */

        .equ    XOS_Subsystem, 0x2008F
        .equ    XOS_Signal,    0x20084

        .section .text.start, "ax"
        .balign 4
        .global _start
_start:
        mov     x19, sp
        bl      helper_relocate
        mov     x0, x19
        bl      helper_start                    // the program's entry
        mov     x16, x0
        mov     sp, x19
        mov     x0, xzr
        mov     x1, xzr
        mov     x2, xzr
        mov     x3, xzr
        mov     x4, xzr
        mov     x5, xzr
        mov     x6, xzr
        mov     x7, xzr
        mov     x8, xzr
        mov     x9, xzr
        mov     x10, xzr
        mov     x11, xzr
        mov     x12, xzr
        mov     x13, xzr
        mov     x14, xzr
        mov     x15, xzr
        mov     x17, xzr
        mov     x19, xzr
        mov     x20, xzr
        mov     x21, xzr
        mov     x22, xzr
        mov     x23, xzr
        mov     x24, xzr
        mov     x25, xzr
        mov     x26, xzr
        mov     x27, xzr
        mov     x28, xzr
        mov     x29, xzr
        mov     x30, xzr
        br      x16

        .text
        .balign 4
        .global helper_dispatch
        .type   helper_dispatch, %function
helper_dispatch:
        sub     sp, sp, #528
        stp     q0, q1, [sp, #16]
        stp     q2, q3, [sp, #48]
        stp     q4, q5, [sp, #80]
        stp     q6, q7, [sp, #112]
        stp     q8, q9, [sp, #144]
        stp     q10, q11, [sp, #176]
        stp     q12, q13, [sp, #208]
        stp     q14, q15, [sp, #240]
        stp     q16, q17, [sp, #272]
        stp     q18, q19, [sp, #304]
        stp     q20, q21, [sp, #336]
        stp     q22, q23, [sp, #368]
        stp     q24, q25, [sp, #400]
        stp     q26, q27, [sp, #432]
        stp     q28, q29, [sp, #464]
        stp     q30, q31, [sp, #496]
        mrs     x1, fpsr
        mrs     x2, fpcr
        stp     x1, x2, [sp]
        mov     x19, x0
        mov     x29, xzr                        // a backtrace ends here
        bl      helper_syscall
        ldp     x1, x2, [sp]
        msr     fpsr, x1
        msr     fpcr, x2
        ldp     q0, q1, [sp, #16]
        ldp     q2, q3, [sp, #48]
        ldp     q4, q5, [sp, #80]
        ldp     q6, q7, [sp, #112]
        ldp     q8, q9, [sp, #144]
        ldp     q10, q11, [sp, #176]
        ldp     q12, q13, [sp, #208]
        ldp     q14, q15, [sp, #240]
        ldp     q16, q17, [sp, #272]
        ldp     q18, q19, [sp, #304]
        ldp     q20, q21, [sp, #336]
        ldp     q22, q23, [sp, #368]
        ldp     q24, q25, [sp, #400]
        ldp     q26, q27, [sp, #432]
        ldp     q28, q29, [sp, #464]
        ldp     q30, q31, [sp, #496]
        mov     x1, x19
        mov     x0, #7                          // Resume
        movz    x10, #(XOS_Subsystem & 0xFFFF)
        movk    x10, #(XOS_Subsystem >> 16), lsl #16
        svc     #0
        brk     #0x4C01                         // Resume refused the block
        .size   helper_dispatch, . - helper_dispatch

        .balign 4
        .global helper_restorer
        .type   helper_restorer, %function
helper_restorer:
        mov     x0, #7                          // OS_Signal 7: Return
        movz    x10, #(XOS_Signal & 0xFFFF)
        movk    x10, #(XOS_Signal >> 16), lsl #16
        svc     #0
        brk     #0x4C02
        .size   helper_restorer, . - helper_restorer

        .section .note.GNU-stack, "", %progbits
