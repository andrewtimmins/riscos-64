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
 * helper_thread_start: a thread clone made (helper c.helper, thread_call)
 * starts here, X0 and SP its start_t below the stack it was given: it
 * waits for the gate to open, then carries on with the registers after
 * it, as helper_dispatch does.
 *
 * helper_thread_exit: X0 the thread's CLONE_CHILD_CLEARTID word, or 0:
 * cleared and woken, private and shared, then OS_Thread 1 (Exit), with
 * nothing on the stack, which may be freed as soon as the word is woken.
 *
 * helper_restorer: a signal handler's return, through OS_Signal 7, from
 * SP the frame, as Linux's vDSO __kernel_rt_sigreturn is. */

        .equ    XOS_Subsystem, 0x2008F
        .equ    XOS_Signal,    0x20084
        .equ    XOS_Futex,     0x20083
        .equ    XOS_Thread,    0x20082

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
        .global helper_thread_start
        .type   helper_thread_start, %function
helper_thread_start:
        mov     x19, x0
1:      ldar    w2, [x19]
        cbnz    w2, 2f
        mov     x0, #0                          // OS_Futex 0: Wait while 0
        mov     x1, x19
        mov     x2, #0
        mov     x3, #-1
        movz    x10, #(XOS_Futex & 0xFFFF)
        movk    x10, #(XOS_Futex >> 16), lsl #16
        svc     #0
        b       1b
2:      add     x1, x19, #16                    // the registers
        mov     x0, #7                          // Resume
        movz    x10, #(XOS_Subsystem & 0xFFFF)
        movk    x10, #(XOS_Subsystem >> 16), lsl #16
        svc     #0
        brk     #0x4C03
        .size   helper_thread_start, . - helper_thread_start

        .balign 4
        .global helper_thread_exit
        .type   helper_thread_exit, %function
helper_thread_exit:
        mov     x19, x0
        cbz     x19, 3f
        stlr    wzr, [x19]
        mov     x0, #1                          // OS_Futex 1: Wake, private
        mov     x1, x19
        mov     x2, #0x7FFFFFFF
        movz    x10, #(XOS_Futex & 0xFFFF)
        movk    x10, #(XOS_Futex >> 16), lsl #16
        svc     #0
        mov     x0, #0x101                      // and shared
        mov     x1, x19
        mov     x2, #0x7FFFFFFF
        movz    x10, #(XOS_Futex & 0xFFFF)
        movk    x10, #(XOS_Futex >> 16), lsl #16
        svc     #0
3:      mov     x0, #1                          // OS_Thread 1: Exit
        mov     x1, #0
        movz    x10, #(XOS_Thread & 0xFFFF)
        movk    x10, #(XOS_Thread >> 16), lsl #16
        svc     #0
        brk     #0x4C04
        .size   helper_thread_exit, . - helper_thread_exit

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
