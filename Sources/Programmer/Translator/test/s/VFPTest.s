@ Made by mkVFPTest: do not edit.
        .arm
        .syntax unified
        .fpu vfpv4
        .text
        .global _start
_start:
        mov r11, #0
        @ VADD.F64 1.5 + 2.25
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF80000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40020000
        vmov d2, r0, r1
        vadd.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x400E0000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t1_name
        bl report
        b t1_end
t1_name:
        .asciz "VADD.F64 1.5 + 2.25"
        .align 2
        .ltorg
t1_end:
        @ VSUB.F32 1 - 0.25
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x3F800000
        vmov s2, r0
        ldr r0, =0x3E800000
        vmov s3, r0
        vsub.f32 s0, s2, s3
        vmov r2, s0
        ldr r0, =0x3F400000
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t2_name
        bl report
        b t2_end
t2_name:
        .asciz "VSUB.F32 1 - 0.25"
        .align 2
        .ltorg
t2_end:
        @ VMUL.F64 3 * -2
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0xC0000000
        vmov d2, r0, r1
        vmul.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0xC0180000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t3_name
        bl report
        b t3_end
t3_name:
        .asciz "VMUL.F64 3 * -2"
        .align 2
        .ltorg
t3_end:
        @ VDIV.F64 1 / 3, rounding N
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        vdiv.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x55555555
        ldr r1, =0x3FD55555
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t4_name
        bl report
        b t4_end
t4_name:
        .asciz "VDIV.F64 1 / 3, rounding N"
        .align 2
        .ltorg
t4_end:
        @ VDIV.F32 -2 / 3, rounding N
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0xC0000000
        vmov s2, r0
        ldr r0, =0x40400000
        vmov s3, r0
        vdiv.f32 s0, s2, s3
        vmov r2, s0
        ldr r0, =0xBF2AAAAB
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t5_name
        bl report
        b t5_end
t5_name:
        .asciz "VDIV.F32 -2 / 3, rounding N"
        .align 2
        .ltorg
t5_end:
        @ VDIV.F64 1 / 3, rounding P
        ldr r0, =0x00400000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        vdiv.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x55555556
        ldr r1, =0x3FD55555
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t6_name
        bl report
        b t6_end
t6_name:
        .asciz "VDIV.F64 1 / 3, rounding P"
        .align 2
        .ltorg
t6_end:
        @ VDIV.F32 -2 / 3, rounding P
        ldr r0, =0x00400000
        vmsr fpscr, r0
        ldr r0, =0xC0000000
        vmov s2, r0
        ldr r0, =0x40400000
        vmov s3, r0
        vdiv.f32 s0, s2, s3
        vmov r2, s0
        ldr r0, =0xBF2AAAAA
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t7_name
        bl report
        b t7_end
t7_name:
        .asciz "VDIV.F32 -2 / 3, rounding P"
        .align 2
        .ltorg
t7_end:
        @ VDIV.F64 1 / 3, rounding M
        ldr r0, =0x00800000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        vdiv.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x55555555
        ldr r1, =0x3FD55555
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t8_name
        bl report
        b t8_end
t8_name:
        .asciz "VDIV.F64 1 / 3, rounding M"
        .align 2
        .ltorg
t8_end:
        @ VDIV.F32 -2 / 3, rounding M
        ldr r0, =0x00800000
        vmsr fpscr, r0
        ldr r0, =0xC0000000
        vmov s2, r0
        ldr r0, =0x40400000
        vmov s3, r0
        vdiv.f32 s0, s2, s3
        vmov r2, s0
        ldr r0, =0xBF2AAAAB
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t9_name
        bl report
        b t9_end
t9_name:
        .asciz "VDIV.F32 -2 / 3, rounding M"
        .align 2
        .ltorg
t9_end:
        @ VDIV.F64 1 / 3, rounding Z
        ldr r0, =0x00C00000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        vdiv.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x55555555
        ldr r1, =0x3FD55555
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t10_name
        bl report
        b t10_end
t10_name:
        .asciz "VDIV.F64 1 / 3, rounding Z"
        .align 2
        .ltorg
t10_end:
        @ VDIV.F32 -2 / 3, rounding Z
        ldr r0, =0x00C00000
        vmsr fpscr, r0
        ldr r0, =0xC0000000
        vmov s2, r0
        ldr r0, =0x40400000
        vmov s3, r0
        vdiv.f32 s0, s2, s3
        vmov r2, s0
        ldr r0, =0xBF2AAAAA
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t11_name
        bl report
        b t11_end
t11_name:
        .asciz "VDIV.F32 -2 / 3, rounding Z"
        .align 2
        .ltorg
t11_end:
        @ VSQRT.F64 2
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d1, r0, r1
        vsqrt.f64 d0, d1
        vmov r2, r3, d0
        ldr r0, =0x667F3BCD
        ldr r1, =0x3FF6A09E
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t12_name
        bl report
        b t12_end
t12_name:
        .asciz "VSQRT.F64 2"
        .align 2
        .ltorg
t12_end:
        @ VSQRT.F32 0.25
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x3E800000
        vmov s1, r0
        vsqrt.f32 s0, s1
        vmov r2, s0
        ldr r0, =0x3F000000
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t13_name
        bl report
        b t13_end
t13_name:
        .asciz "VSQRT.F32 0.25"
        .align 2
        .ltorg
t13_end:
        @ VMLA.F64 (chained) 1 + 2^-30 times 1 - 2^-30, minus 1
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00400000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0xFF800000
        ldr r1, =0x3FEFFFFF
        vmov d2, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0xBFF00000
        vmov d0, r0, r1
        vmla.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x00000000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t14_name
        bl report
        b t14_end
t14_name:
        .asciz "VMLA.F64 (chained) 1 + 2^-30 times 1 - 2^-30, minus 1"
        .align 2
        .ltorg
t14_end:
        @ VFMA.F64 (fused) the same
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00400000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0xFF800000
        ldr r1, =0x3FEFFFFF
        vmov d2, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0xBFF00000
        vmov d0, r0, r1
        vfma.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0xBC300000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t15_name
        bl report
        b t15_end
t15_name:
        .asciz "VFMA.F64 (fused) the same"
        .align 2
        .ltorg
t15_end:
        @ VMLS.F32 10 - 2 * 3
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x40000000
        vmov s2, r0
        ldr r0, =0x40400000
        vmov s3, r0
        ldr r0, =0x41200000
        vmov s0, r0
        vmls.f32 s0, s2, s3
        vmov r2, s0
        ldr r0, =0x40800000
        cmp r2, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t16_name
        bl report
        b t16_end
t16_name:
        .asciz "VMLS.F32 10 - 2 * 3"
        .align 2
        .ltorg
t16_end:
        @ VNMLA.F64 -1 - 2 * 3
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d0, r0, r1
        vnmla.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0xC01C0000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t17_name
        bl report
        b t17_end
t17_name:
        .asciz "VNMLA.F64 -1 - 2 * 3"
        .align 2
        .ltorg
t17_end:
        @ VNMLS.F64 -1 + 2 * 3
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d0, r0, r1
        vnmls.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x40140000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t18_name
        bl report
        b t18_end
t18_name:
        .asciz "VNMLS.F64 -1 + 2 * 3"
        .align 2
        .ltorg
t18_end:
        @ VNMUL.F64 -(2 * 3)
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d0, r0, r1
        vnmul.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0xC0180000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t19_name
        bl report
        b t19_end
t19_name:
        .asciz "VNMUL.F64 -(2 * 3)"
        .align 2
        .ltorg
t19_end:
        @ VFMS.F64 10 - 2 * 3
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40240000
        vmov d0, r0, r1
        vfms.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x40100000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t20_name
        bl report
        b t20_end
t20_name:
        .asciz "VFMS.F64 10 - 2 * 3"
        .align 2
        .ltorg
t20_end:
        @ VFNMA.F64 -10 - 2 * 3
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40240000
        vmov d0, r0, r1
        vfnma.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0xC0300000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t21_name
        bl report
        b t21_end
t21_name:
        .asciz "VFNMA.F64 -10 - 2 * 3"
        .align 2
        .ltorg
t21_end:
        @ VFNMS.F64 -10 + 2 * 3
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40080000
        vmov d2, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40240000
        vmov d0, r0, r1
        vfnms.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0xC0100000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t22_name
        bl report
        b t22_end
t22_name:
        .asciz "VFNMS.F64 -10 + 2 * 3"
        .align 2
        .ltorg
t22_end:
        @ VABS.F64 -2.5
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0xC0040000
        vmov d1, r0, r1
        vabs.f64 d0, d1
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x40040000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t23_name
        bl report
        b t23_end
t23_name:
        .asciz "VABS.F64 -2.5"
        .align 2
        .ltorg
t23_end:
        @ VNEG.F32 +0
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        vmov s1, r0
        vneg.f32 s0, s1
        vmov r2, s0
        ldr r0, =0x80000000
        cmp r2, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t24_name
        bl report
        b t24_end
t24_name:
        .asciz "VNEG.F32 +0"
        .align 2
        .ltorg
t24_end:
        @ VMOV.F32 #0.5
        ldr r0, =0x00000000
        vmsr fpscr, r0
        vmov.f32 s0, #0.5
        vmov r2, s0
        ldr r0, =0x3F000000
        cmp r2, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t25_name
        bl report
        b t25_end
t25_name:
        .asciz "VMOV.F32 #0.5"
        .align 2
        .ltorg
t25_end:
        @ VMOV.F64 #-1.5
        ldr r0, =0x00000000
        vmsr fpscr, r0
        vmov.f64 d0, #-1.5
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0xBFF80000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t26_name
        bl report
        b t26_end
t26_name:
        .asciz "VMOV.F64 #-1.5"
        .align 2
        .ltorg
t26_end:
        @ VMOV.F64 d0, d7
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x89ABCDEF
        ldr r1, =0x01234567
        vmov d7, r0, r1
        vmov.f64 d0, d7
        vmov r2, r3, d0
        ldr r0, =0x89ABCDEF
        ldr r1, =0x01234567
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t27_name
        bl report
        b t27_end
t27_name:
        .asciz "VMOV.F64 d0, d7"
        .align 2
        .ltorg
t27_end:
        @ VADD.F64 in D16 to D31
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d17, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FE00000
        vmov d30, r0, r1
        vadd.f64 d31, d17, d30
        vmov.f64 d0, d31
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x3FF80000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t28_name
        bl report
        b t28_end
t28_name:
        .asciz "VADD.F64 in D16 to D31"
        .align 2
        .ltorg
t28_end:
        @ 1 / 0: infinity, Division by Zero
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x00000000
        vmov d2, r0, r1
        vdiv.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x7FF00000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x2
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t29_name
        bl report
        b t29_end
t29_name:
        .asciz "1 / 0: infinity, Division by Zero"
        .align 2
        .ltorg
t29_end:
        @ 0 / 0: the default NaN, Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x00000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x00000000
        vmov d2, r0, r1
        vdiv.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x7FF80000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t30_name
        bl report
        b t30_end
t30_name:
        .asciz "0 / 0: the default NaN, Invalid Operation"
        .align 2
        .ltorg
t30_end:
        @ quiet NaN + 1: the NaN
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000123
        ldr r1, =0x7FF80000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d2, r0, r1
        vadd.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000123
        ldr r1, =0x7FF80000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t31_name
        bl report
        b t31_end
t31_name:
        .asciz "quiet NaN + 1: the NaN"
        .align 2
        .ltorg
t31_end:
        @ signalling NaN + 1: quietened, Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000123
        ldr r1, =0x7FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d2, r0, r1
        vadd.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000123
        ldr r1, =0x7FF80000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t32_name
        bl report
        b t32_end
t32_name:
        .asciz "signalling NaN + 1: quietened, Invalid Operation"
        .align 2
        .ltorg
t32_end:
        @ FPSCR.DN: quiet NaN + 1 is the default NaN
        ldr r0, =0x02000000
        vmsr fpscr, r0
        ldr r0, =0x00000123
        ldr r1, =0x7FF80000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d2, r0, r1
        vadd.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x7FF80000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t33_name
        bl report
        b t33_end
t33_name:
        .asciz "FPSCR.DN: quiet NaN + 1 is the default NaN"
        .align 2
        .ltorg
t33_end:
        @ 1e308 * 10: overflow
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x85EBC8A0
        ldr r1, =0x7FE1CCF3
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40240000
        vmov d2, r0, r1
        vmul.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x7FF00000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x14
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t34_name
        bl report
        b t34_end
t34_name:
        .asciz "1e308 * 10: overflow"
        .align 2
        .ltorg
t34_end:
        @ 1e-300 * 1e-20: a denormal, Underflow
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0xC2F8F359
        ldr r1, =0x01A56E1F
        vmov d1, r0, r1
        ldr r0, =0x0C924223
        ldr r1, =0x3BC79CA1
        vmov d2, r0, r1
        vmul.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x000007E8
        ldr r1, =0x00000000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x18
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t35_name
        bl report
        b t35_end
t35_name:
        .asciz "1e-300 * 1e-20: a denormal, Underflow"
        .align 2
        .ltorg
t35_end:
        @ a denormal + 0 without FZ: the denormal
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000001
        ldr r1, =0x00000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x00000000
        vmov d2, r0, r1
        vadd.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000001
        ldr r1, =0x00000000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t36_name
        bl report
        b t36_end
t36_name:
        .asciz "a denormal + 0 without FZ: the denormal"
        .align 2
        .ltorg
t36_end:
        @ FPSCR.FZ: a denormal + 0 is +0, Input Denormal
        ldr r0, =0x01000000
        vmsr fpscr, r0
        ldr r0, =0x00000001
        ldr r1, =0x00000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x00000000
        vmov d2, r0, r1
        vadd.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x00000000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x80
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t37_name
        bl report
        b t37_end
t37_name:
        .asciz "FPSCR.FZ: a denormal + 0 is +0, Input Denormal"
        .align 2
        .ltorg
t37_end:
        @ -infinity * -2
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0xFFF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0xC0000000
        vmov d2, r0, r1
        vmul.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x7FF00000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t38_name
        bl report
        b t38_end
t38_name:
        .asciz "-infinity * -2"
        .align 2
        .ltorg
t38_end:
        @ infinity - infinity: Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x7FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x7FF00000
        vmov d2, r0, r1
        vsub.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x7FF80000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t39_name
        bl report
        b t39_end
t39_name:
        .asciz "infinity - infinity: Invalid Operation"
        .align 2
        .ltorg
t39_end:
        @ 1 - 1 rounding to minus infinity: -0
        ldr r0, =0x00800000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d2, r0, r1
        vsub.f64 d0, d1, d2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x80000000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t40_name
        bl report
        b t40_end
t40_name:
        .asciz "1 - 1 rounding to minus infinity: -0"
        .align 2
        .ltorg
t40_end:
        @ VSQRT.F64 -1: Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0xBFF00000
        vmov d1, r0, r1
        vsqrt.f64 d0, d1
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x7FF80000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t41_name
        bl report
        b t41_end
t41_name:
        .asciz "VSQRT.F64 -1: Invalid Operation"
        .align 2
        .ltorg
t41_end:
        @ VCMP.F64 1, 2: less
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d2, r0, r1
        vcmp.f64 d1, d2
        vmrs APSR_nzcv, fpscr
        mrs r4, apsr
        and r4, r4, #0xF0000000
        ldr r0, =0x80000000
        cmp r4, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t42_name
        bl report
        b t42_end
t42_name:
        .asciz "VCMP.F64 1, 2: less"
        .align 2
        .ltorg
t42_end:
        @ VCMP.F64 2, 1: greater
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d2, r0, r1
        vcmp.f64 d1, d2
        vmrs APSR_nzcv, fpscr
        mrs r4, apsr
        and r4, r4, #0xF0000000
        ldr r0, =0x20000000
        cmp r4, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t43_name
        bl report
        b t43_end
t43_name:
        .asciz "VCMP.F64 2, 1: greater"
        .align 2
        .ltorg
t43_end:
        @ VCMP.F64 -0, +0: equal
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x80000000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x00000000
        vmov d2, r0, r1
        vcmp.f64 d1, d2
        vmrs APSR_nzcv, fpscr
        mrs r4, apsr
        and r4, r4, #0xF0000000
        ldr r0, =0x60000000
        cmp r4, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t44_name
        bl report
        b t44_end
t44_name:
        .asciz "VCMP.F64 -0, +0: equal"
        .align 2
        .ltorg
t44_end:
        @ VCMP.F64 quiet NaN, 1: unordered, no exception
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x7FF80000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d2, r0, r1
        vcmp.f64 d1, d2
        vmrs APSR_nzcv, fpscr
        mrs r4, apsr
        and r4, r4, #0xF0000000
        ldr r0, =0x30000000
        cmp r4, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t45_name
        bl report
        b t45_end
t45_name:
        .asciz "VCMP.F64 quiet NaN, 1: unordered, no exception"
        .align 2
        .ltorg
t45_end:
        @ VCMPE.F64 quiet NaN, 1: unordered, Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x7FF80000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d2, r0, r1
        vcmpe.f64 d1, d2
        vmrs APSR_nzcv, fpscr
        mrs r4, apsr
        and r4, r4, #0xF0000000
        ldr r0, =0x30000000
        cmp r4, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t46_name
        bl report
        b t46_end
t46_name:
        .asciz "VCMPE.F64 quiet NaN, 1: unordered, Invalid Operation"
        .align 2
        .ltorg
t46_end:
        @ VCMP.F64 signalling NaN, 1: Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000001
        ldr r1, =0x7FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d2, r0, r1
        vcmp.f64 d1, d2
        vmrs APSR_nzcv, fpscr
        mrs r4, apsr
        and r4, r4, #0xF0000000
        ldr r0, =0x30000000
        cmp r4, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t47_name
        bl report
        b t47_end
t47_name:
        .asciz "VCMP.F64 signalling NaN, 1: Invalid Operation"
        .align 2
        .ltorg
t47_end:
        @ VCMP.F32 s1, #0: equal for -0
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x80000000
        vmov s1, r0
        vcmp.f32 s1, #0
        vmrs APSR_nzcv, fpscr
        mrs r4, apsr
        and r4, r4, #0xF0000000
        ldr r0, =0x60000000
        cmp r4, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t48_name
        bl report
        b t48_end
t48_name:
        .asciz "VCMP.F32 s1, #0: equal for -0"
        .align 2
        .ltorg
t48_end:
        @ VMRS r4, FPSCR after VCMP: the flags there
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        vmov d1, r0, r1
        ldr r0, =0x00000000
        ldr r1, =0x40000000
        vmov d2, r0, r1
        vcmp.f64 d1, d2
        vmrs r4, fpscr
        and r4, r4, #0xF0000000
        ldr r0, =0x80000000
        cmp r4, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t49_name
        bl report
        b t49_end
t49_name:
        .asciz "VMRS r4, FPSCR after VCMP: the flags there"
        .align 2
        .ltorg
t49_end:
        @ VCVT.S32.F64 -2.7 (towards zero)
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x9999999A
        ldr r1, =0xC0059999
        vmov d1, r0, r1
        vcvt.s32.f64 s0, d1
        vmov r2, s0
        ldr r0, =0xFFFFFFFE
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t50_name
        bl report
        b t50_end
t50_name:
        .asciz "VCVT.S32.F64 -2.7 (towards zero)"
        .align 2
        .ltorg
t50_end:
        @ VCVTR.S32.F64 2.5 (nearest even)
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40040000
        vmov d1, r0, r1
        vcvtr.s32.f64 s0, d1
        vmov r2, s0
        ldr r0, =0x00000002
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t51_name
        bl report
        b t51_end
t51_name:
        .asciz "VCVTR.S32.F64 2.5 (nearest even)"
        .align 2
        .ltorg
t51_end:
        @ VCVTR.S32.F64 3.5 (nearest even)
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x400C0000
        vmov d1, r0, r1
        vcvtr.s32.f64 s0, d1
        vmov r2, s0
        ldr r0, =0x00000004
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t52_name
        bl report
        b t52_end
t52_name:
        .asciz "VCVTR.S32.F64 3.5 (nearest even)"
        .align 2
        .ltorg
t52_end:
        @ VCVTR.S32.F64 2.5 rounding to plus infinity
        ldr r0, =0x00400000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x40040000
        vmov d1, r0, r1
        vcvtr.s32.f64 s0, d1
        vmov r2, s0
        ldr r0, =0x00000003
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t53_name
        bl report
        b t53_end
t53_name:
        .asciz "VCVTR.S32.F64 2.5 rounding to plus infinity"
        .align 2
        .ltorg
t53_end:
        @ VCVT.U32.F64 -1: 0, Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0xBFF00000
        vmov d1, r0, r1
        vcvt.u32.f64 s0, d1
        vmov r2, s0
        ldr r0, =0x00000000
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t54_name
        bl report
        b t54_end
t54_name:
        .asciz "VCVT.U32.F64 -1: 0, Invalid Operation"
        .align 2
        .ltorg
t54_end:
        @ VCVT.S32.F32 3e9: saturated, Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x4F32D05E
        vmov s1, r0
        vcvt.s32.f32 s0, s1
        vmov r2, s0
        ldr r0, =0x7FFFFFFF
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t55_name
        bl report
        b t55_end
t55_name:
        .asciz "VCVT.S32.F32 3e9: saturated, Invalid Operation"
        .align 2
        .ltorg
t55_end:
        @ VCVT.S32.F64 NaN: 0, Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x7FF80000
        vmov d1, r0, r1
        vcvt.s32.f64 s0, d1
        vmov r2, s0
        ldr r0, =0x00000000
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t56_name
        bl report
        b t56_end
t56_name:
        .asciz "VCVT.S32.F64 NaN: 0, Invalid Operation"
        .align 2
        .ltorg
t56_end:
        @ VCVT.F64.S32 -5
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0xFFFFFFFB
        vmov s2, r0
        vcvt.f64.s32 d0, s2
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0xC0140000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t57_name
        bl report
        b t57_end
t57_name:
        .asciz "VCVT.F64.S32 -5"
        .align 2
        .ltorg
t57_end:
        @ VCVT.F32.U32 &FFFFFFFF
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0xFFFFFFFF
        vmov s2, r0
        vcvt.f32.u32 s0, s2
        vmov r2, s0
        ldr r0, =0x4F800000
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t58_name
        bl report
        b t58_end
t58_name:
        .asciz "VCVT.F32.U32 &FFFFFFFF"
        .align 2
        .ltorg
t58_end:
        @ VCVT.F32.F64 1/3
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x55555555
        ldr r1, =0x3FD55555
        vmov d1, r0, r1
        vcvt.f32.f64 s0, d1
        vmov r2, s0
        ldr r0, =0x3EAAAAAB
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x10
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t59_name
        bl report
        b t59_end
t59_name:
        .asciz "VCVT.F32.F64 1/3"
        .align 2
        .ltorg
t59_end:
        @ VCVT.F64.F32 0.1f
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x3DCCCCCD
        vmov s2, r0
        vcvt.f64.f32 d0, s2
        vmov r2, r3, d0
        ldr r0, =0xA0000000
        ldr r1, =0x3FB99999
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t60_name
        bl report
        b t60_end
t60_name:
        .asciz "VCVT.F64.F32 0.1f"
        .align 2
        .ltorg
t60_end:
        @ VCVT.S16.F32 #8 of 1.5: 384
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x3FC00000
        vmov s0, r0
        vcvt.s16.f32 s0, s0, #8
        vmov r2, s0
        ldr r0, =0x00000180
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t61_name
        bl report
        b t61_end
t61_name:
        .asciz "VCVT.S16.F32 #8 of 1.5: 384"
        .align 2
        .ltorg
t61_end:
        @ VCVT.S16.F32 #8 of -1.5: -384, sign-extended
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0xBFC00000
        vmov s0, r0
        vcvt.s16.f32 s0, s0, #8
        vmov r2, s0
        ldr r0, =0xFFFFFE80
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t62_name
        bl report
        b t62_end
t62_name:
        .asciz "VCVT.S16.F32 #8 of -1.5: -384, sign-extended"
        .align 2
        .ltorg
t62_end:
        @ VCVT.U16.F32 #0 of 70000: saturated, Invalid Operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x4788B800
        vmov s0, r0
        vcvt.u16.f32 s0, s0, #0
        vmov r2, s0
        ldr r0, =0x0000FFFF
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x1
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t63_name
        bl report
        b t63_end
t63_name:
        .asciz "VCVT.U16.F32 #0 of 70000: saturated, Invalid Operation"
        .align 2
        .ltorg
t63_end:
        @ VCVT.F32.S32 #16 of &18000: 1.5
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00018000
        vmov s0, r0
        vcvt.f32.s32 s0, s0, #16
        vmov r2, s0
        ldr r0, =0x3FC00000
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t64_name
        bl report
        b t64_end
t64_name:
        .asciz "VCVT.F32.S32 #16 of &18000: 1.5"
        .align 2
        .ltorg
t64_end:
        @ VCVT.F64.U32 #32 of &80000000: 0.5
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x80000000
        ldr r1, =0x00000000
        vmov d0, r0, r1
        vcvt.f64.u32 d0, d0, #32
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x3FE00000
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t65_name
        bl report
        b t65_end
t65_name:
        .asciz "VCVT.F64.U32 #32 of &80000000: 0.5"
        .align 2
        .ltorg
t65_end:
        @ VCVT.S32.F64 #4 of -2.5: -40 in D0, sign-extended
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0xC0040000
        vmov d0, r0, r1
        vcvt.s32.f64 d0, d0, #4
        vmov r2, r3, d0
        ldr r0, =0xFFFFFFD8
        ldr r1, =0xFFFFFFFF
        cmp r2, r0
        cmpeq r3, r1
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t66_name
        bl report
        b t66_end
t66_name:
        .asciz "VCVT.S32.F64 #4 of -2.5: -40 in D0, sign-extended"
        .align 2
        .ltorg
t66_end:
        @ VCVTB.F16.F32 1.0 into the bottom half
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0xABCD0000
        vmov s0, r0
        ldr r0, =0x3F800000
        vmov s1, r0
        vcvtb.f16.f32 s0, s1
        vmov r2, s0
        ldr r0, =0xABCD3C00
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t67_name
        bl report
        b t67_end
t67_name:
        .asciz "VCVTB.F16.F32 1.0 into the bottom half"
        .align 2
        .ltorg
t67_end:
        @ VCVTT.F16.F32 -2.0 into the top half
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00001234
        vmov s0, r0
        ldr r0, =0xC0000000
        vmov s1, r0
        vcvtt.f16.f32 s0, s1
        vmov r2, s0
        ldr r0, =0xC0001234
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t68_name
        bl report
        b t68_end
t68_name:
        .asciz "VCVTT.F16.F32 -2.0 into the top half"
        .align 2
        .ltorg
t68_end:
        @ VCVTT.F32.F16 the top half, 0.5
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x38000000
        vmov s1, r0
        vcvtt.f32.f16 s0, s1
        vmov r2, s0
        ldr r0, =0x3F000000
        cmp r2, r0
        vmrs r6, fpscr
        and r6, r6, #0x9F
        ldreq r7, =0x0
        cmpeq r6, r7
        moveq r1, #1
        movne r1, #0
        adr r0, t69_name
        bl report
        b t69_end
t69_name:
        .asciz "VCVTT.F32.F16 the top half, 0.5"
        .align 2
        .ltorg
t69_end:
        @ VMOV r4, s5 and VMOV s5, r4
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r4, =0xCAFEF00D
        vmov s5, r4
        mov r4, #0
        vmov r4, s5
        ldr r0, =0xCAFEF00D
        cmp r4, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t70_name
        bl report
        b t70_end
t70_name:
        .asciz "VMOV r4, s5 and VMOV s5, r4"
        .align 2
        .ltorg
t70_end:
        @ VMOV d3, r2, r3 and back
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r2, =0x11111111
        ldr r3, =0x22222222
        vmov d3, r2, r3
        vmov.f64 d0, d3
        vmov r2, r3, d0
        ldr r0, =0x11111111
        ldr r1, =0x22222222
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t71_name
        bl report
        b t71_end
t71_name:
        .asciz "VMOV d3, r2, r3 and back"
        .align 2
        .ltorg
t71_end:
        @ VMOV r4, r5, s6, s7
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x76543210
        vmov s6, r0
        ldr r0, =0xFEDCBA98
        vmov s7, r0
        vmov r4, r5, s6, s7
        eor r4, r4, r5
        ldr r0, =0x88888888
        cmp r4, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t72_name
        bl report
        b t72_end
t72_name:
        .asciz "VMOV r4, r5, s6, s7"
        .align 2
        .ltorg
t72_end:
        @ VMOV.32 d0[1], r4
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000000
        ldr r1, =0x00000000
        vmov d0, r0, r1
        ldr r4, =0x3FF00000
        vmov.32 d0[1], r4
        vmov r2, r3, d0
        ldr r0, =0x00000000
        ldr r1, =0x3FF00000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t73_name
        bl report
        b t73_end
t73_name:
        .asciz "VMOV.32 d0[1], r4"
        .align 2
        .ltorg
t73_end:
        @ VMOV.32 r4, d9[1]
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x01234567
        ldr r1, =0x89ABCDEF
        vmov d9, r0, r1
        vmov.32 r4, d9[1]
        ldr r0, =0x89ABCDEF
        cmp r4, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t74_name
        bl report
        b t74_end
t74_name:
        .asciz "VMOV.32 r4, d9[1]"
        .align 2
        .ltorg
t74_end:
        @ VMRS r4, MVFR0
        ldr r0, =0x00000000
        vmsr fpscr, r0
        vmrs r4, mvfr0
        ldr r0, =0x10110222
        cmp r4, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t75_name
        bl report
        b t75_end
t75_name:
        .asciz "VMRS r4, MVFR0"
        .align 2
        .ltorg
t75_end:
        @ VMSR FPSCR then VMRS: what can be held
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r4, =0xFFFFFFFF
        vmsr fpscr, r4
        vmrs r4, fpscr
        mov r0, #0
        vmsr fpscr, r0
        ldr r0, =0xFFF7009F
        cmp r4, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t76_name
        bl report
        b t76_end
t76_name:
        .asciz "VMSR FPSCR then VMRS: what can be held"
        .align 2
        .ltorg
t76_end:
        @ VSTR and VLDR of a double, offset -8
        ldr r0, =0x00000000
        vmsr fpscr, r0
        sub sp, sp, #64
        mov r8, sp
        ldr r0, =0x89ABCDEF
        ldr r1, =0x01234567
        vmov d4, r0, r1
        add r9, r8, #16
        vstr d4, [r9, #-8]
        vldr d0, [r8, #8]
        add sp, sp, #64
        vmov r2, r3, d0
        ldr r0, =0x89ABCDEF
        ldr r1, =0x01234567
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t77_name
        bl report
        b t77_end
t77_name:
        .asciz "VSTR and VLDR of a double, offset -8"
        .align 2
        .ltorg
t77_end:
        @ VSTR and VLDR of a single
        ldr r0, =0x00000000
        vmsr fpscr, r0
        sub sp, sp, #64
        mov r8, sp
        ldr r0, =0x3F800000
        vmov s9, r0
        vstr s9, [r8, #4]
        vldr s0, [r8, #4]
        add sp, sp, #64
        vmov r2, s0
        ldr r0, =0x3F800000
        cmp r2, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t78_name
        bl report
        b t78_end
t78_name:
        .asciz "VSTR and VLDR of a single"
        .align 2
        .ltorg
t78_end:
        @ VSTMIA and VLDMIA! of three doubles
        ldr r0, =0x00000000
        vmsr fpscr, r0
        sub sp, sp, #64
        mov r8, sp
        ldr r0, =0x00000001
        ldr r1, =0x00000000
        vmov d4, r0, r1
        ldr r0, =0x00000002
        ldr r1, =0x00000000
        vmov d5, r0, r1
        ldr r0, =0x00000003
        ldr r1, =0x00000000
        vmov d6, r0, r1
        vstmia r8, {d4-d6}
        mov r9, r8
        vldmia r9!, {d0-d2}
        sub r9, r9, r8
        vmov r0, s4
        add r0, r0, r9
        vmov s0, r0
        add sp, sp, #64
        vmov r2, r3, d0
        ldr r0, =0x0000001B
        ldr r1, =0x00000000
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t79_name
        bl report
        b t79_end
t79_name:
        .asciz "VSTMIA and VLDMIA! of three doubles"
        .align 2
        .ltorg
t79_end:
        @ VPUSH and VPOP of four singles
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x00000005
        vmov s16, r0
        ldr r0, =0x00000006
        vmov s17, r0
        ldr r0, =0x00000007
        vmov s18, r0
        ldr r0, =0x00000008
        vmov s19, r0
        mov r9, sp
        vpush {s16-s19}
        sub r9, r9, sp
        vpop {s0-s3}
        vmov r0, s3
        add r0, r0, r9
        vmov s0, r0
        vmov r2, s0
        ldr r0, =0x00000018
        cmp r2, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t80_name
        bl report
        b t80_end
t80_name:
        .asciz "VPUSH and VPOP of four singles"
        .align 2
        .ltorg
t80_end:
        @ VLDR of a literal
        ldr r0, =0x00000000
        vmsr fpscr, r0
        vldr d0, 1f
        b 2f
        .align 3
        1: .word 0x55555555, 0x3FD55555
2:
        vmov r2, r3, d0
        ldr r0, =0x55555555
        ldr r1, =0x3FD55555
        cmp r2, r0
        cmpeq r3, r1
        moveq r1, #1
        movne r1, #0
        adr r0, t81_name
        bl report
        b t81_end
t81_name:
        .asciz "VLDR of a literal"
        .align 2
        .ltorg
t81_end:
        @ short vector: VADD.F32 s8, s16, s24 with Len 2 (the second element)
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x3F800000
        vmov s16, r0
        ldr r0, =0x40000000
        vmov s17, r0
        ldr r0, =0x41200000
        vmov s24, r0
        ldr r0, =0x41A00000
        vmov s25, r0
        ldr r0, =0x00010000
        vmsr fpscr, r0
        vadd.f32 s8, s16, s24
        mov r0, #0
        vmsr fpscr, r0
        vmov.f32 s0, s9
        vmov r2, s0
        ldr r0, =0x41B00000
        cmp r2, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t82_name
        bl report
        b t82_end
t82_name:
        .asciz "short vector: VADD.F32 s8, s16, s24 with Len 2 (the second element)"
        .align 2
        .ltorg
t82_end:
        @ short vector: Sm in the first bank is a scalar
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x3F800000
        vmov s16, r0
        ldr r0, =0x40000000
        vmov s17, r0
        ldr r0, =0x42C80000
        vmov s4, r0
        ldr r0, =0x00010000
        vmsr fpscr, r0
        vadd.f32 s8, s16, s4
        mov r0, #0
        vmsr fpscr, r0
        vmov.f32 s0, s9
        vmov r2, s0
        ldr r0, =0x42CC0000
        cmp r2, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t83_name
        bl report
        b t83_end
t83_name:
        .asciz "short vector: Sm in the first bank is a scalar"
        .align 2
        .ltorg
t83_end:
        @ short vector: Sd in the first bank is a scalar operation
        ldr r0, =0x00000000
        vmsr fpscr, r0
        ldr r0, =0x12345678
        vmov s1, r0
        ldr r0, =0x3F800000
        vmov s16, r0
        ldr r0, =0x3F800000
        vmov s24, r0
        ldr r0, =0x00010000
        vmsr fpscr, r0
        vadd.f32 s0, s16, s24
        mov r0, #0
        vmsr fpscr, r0
        vmov.f32 s0, s1
        vmov r2, s0
        ldr r0, =0x12345678
        cmp r2, r0
        moveq r1, #1
        movne r1, #0
        adr r0, t84_name
        bl report
        b t84_end
t84_name:
        .asciz "short vector: Sd in the first bank is a scalar operation"
        .align 2
        .ltorg
t84_end:
        ldr r1, =0x58454241
        mov r2, r11
        svc 0x11
report:
        push {r0-r3, lr}
        svc 0x02
        cmp r1, #0
        adreq r0, failed
        addeq r11, r11, #1
        adrne r0, ok
        svc 0x02
        svc 0x03
        pop {r0-r3, pc}
        ok: .asciz ": ok"
        failed: .asciz ": FAILED"
        .align 2
        .ltorg
