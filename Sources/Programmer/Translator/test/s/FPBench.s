@ FPBench: the same loop of double precision arithmetic done N times with
@ VFP (after VFPSupport_CreateContext) and with the FPA, each timed with
@ OS_ReadMonotonicTime; the centiseconds go to FPBench$VFP and FPBench$FPA,
@ the loop counts to FPBench$N.  Absolute, at &8000.  Built by mkFPBench.
        .arm
        .syntax unified
        .fpu vfpv4
        .text
        .global _start
_start:
        svc     0x10                    @ OS_GetEnv: R1 the memory limit
        mov     sp, r1
        @ A last word of one digit: the CPU to run on (OS_Thread 9).
        mov     r5, r0
3:      ldrb    r6, [r5], #1
        cmp     r6, #32
        bhs     3b
        ldrb    r6, [r5, #-2]
        ldrb    r7, [r5, #-3]
        sub     r4, r6, #'0'
        cmp     r7, #' '
        cmpeq   r4, #9
        bhi     4f
        mov     r0, #9
        mov     r1, #0
        mov     r2, #0
        mvn     r3, #0
        svc     0x20082                 @ XOS_Thread 9: SetScheduling
4:
        mov     r0, #1
        orr     r0, r0, #0x80000000     @ user mode, activate
        mov     r1, #32
        mov     r2, #0
        mov     r3, #0
        svc     0x78EC1                 @ XVFPSupport_CreateContext
        mvnvs   r9, #0
        bvs     novfp
        svc     0x42                    @ OS_ReadMonotonicTime
        mov     r8, r0
        vmov.f64 d0, #1.0
        vmov.f64 d1, #0.5
        vmov.f64 d2, #1.0
        ldr     r4, nvfp
1:      vmul.f64 d3, d0, d1
        vadd.f64 d0, d3, d2
        vdiv.f64 d4, d2, d0
        vsqrt.f64 d5, d4
        vadd.f64 d0, d0, d5
        subs    r4, r4, #1
        bne     1b
        svc     0x42
        sub     r9, r0, r8
novfp:  adr     r0, vname
        bl      setvar
        .fpu    fpa
        svc     0x42
        mov     r8, r0
        mvfd    f0, #1
        ldr     r4, nfpa
2:      mufd    f3, f0, #0.5
        adfd    f0, f3, #1
        rdfd    f4, f0, #1
        sqtd    f5, f4
        adfd    f0, f0, f5
        subs    r4, r4, #1
        bne     2b
        svc     0x42
        sub     r9, r0, r8
        adr     r0, fname
        bl      setvar
        ldr     r9, nvfp
        adr     r0, nname
        bl      setvar
        ldr     r9, nfpa
        adr     r0, nname2
        bl      setvar
        mov     r0, #0
        mov     r1, #0
        mov     r2, #0
        svc     0x11                    @ OS_Exit
setvar: push    {r9, lr}
        mov     r1, sp
        mov     r2, #4
        mov     r3, #0
        mov     r4, #1                  @ a number
        svc     0x20024                 @ XOS_SetVarVal
        pop     {r9, pc}
nvfp:   .word   10000000
nfpa:   .word   1000000
vname:  .asciz  "FPBench$VFP"
fname:  .asciz  "FPBench$FPA"
nname:  .asciz  "FPBench$NVFP"
nname2: .asciz  "FPBench$NFPA"
        .align  2
