@ Made by mkFPATest: do not edit.
        .arm
        .syntax unified
        .fpu fpa
        .text
        .global _start
_start:
        b entry
        .word NCASES
        .word names - _start
        .word expected - _start
entry:
        push {r4-r11, lr}
        mov r10, r0
        mov r9, r1
        @ 0: ADFS 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L0
        ldfd f1, [r2]
        adr r2, L1
        ldfd f2, [r2]
        adfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C0_end
        .align 2
L0:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1:
        .word 0x400D9999, 0x9999999A
        .ltorg
C0_end:
        @ 1: ADFSP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2
        ldfd f1, [r2]
        adr r2, L3
        ldfd f2, [r2]
        adfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1_end
        .align 2
L2:
        .word 0x3FF19999, 0x9999999A
        .align 2
L3:
        .word 0x400D9999, 0x9999999A
        .ltorg
C1_end:
        @ 2: ADFSM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L4
        ldfd f1, [r2]
        adr r2, L5
        ldfd f2, [r2]
        adfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C2_end
        .align 2
L4:
        .word 0x3FF19999, 0x9999999A
        .align 2
L5:
        .word 0x400D9999, 0x9999999A
        .ltorg
C2_end:
        @ 3: ADFSZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L6
        ldfd f1, [r2]
        adr r2, L7
        ldfd f2, [r2]
        adfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C3_end
        .align 2
L6:
        .word 0x3FF19999, 0x9999999A
        .align 2
L7:
        .word 0x400D9999, 0x9999999A
        .ltorg
C3_end:
        @ 4: ADFD 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L8
        ldfd f1, [r2]
        adr r2, L9
        ldfd f2, [r2]
        adfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C4_end
        .align 2
L8:
        .word 0x3FF19999, 0x9999999A
        .align 2
L9:
        .word 0x400D9999, 0x9999999A
        .ltorg
C4_end:
        @ 5: ADFDP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L10
        ldfd f1, [r2]
        adr r2, L11
        ldfd f2, [r2]
        adfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C5_end
        .align 2
L10:
        .word 0x3FF19999, 0x9999999A
        .align 2
L11:
        .word 0x400D9999, 0x9999999A
        .ltorg
C5_end:
        @ 6: ADFDM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L12
        ldfd f1, [r2]
        adr r2, L13
        ldfd f2, [r2]
        adfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C6_end
        .align 2
L12:
        .word 0x3FF19999, 0x9999999A
        .align 2
L13:
        .word 0x400D9999, 0x9999999A
        .ltorg
C6_end:
        @ 7: ADFDZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L14
        ldfd f1, [r2]
        adr r2, L15
        ldfd f2, [r2]
        adfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C7_end
        .align 2
L14:
        .word 0x3FF19999, 0x9999999A
        .align 2
L15:
        .word 0x400D9999, 0x9999999A
        .ltorg
C7_end:
        @ 8: ADFE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L16
        ldfd f1, [r2]
        adr r2, L17
        ldfd f2, [r2]
        adfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C8_end
        .align 2
L16:
        .word 0x3FF19999, 0x9999999A
        .align 2
L17:
        .word 0x400D9999, 0x9999999A
        .ltorg
C8_end:
        @ 9: ADFEP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L18
        ldfd f1, [r2]
        adr r2, L19
        ldfd f2, [r2]
        adfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C9_end
        .align 2
L18:
        .word 0x3FF19999, 0x9999999A
        .align 2
L19:
        .word 0x400D9999, 0x9999999A
        .ltorg
C9_end:
        @ 10: ADFEM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L20
        ldfd f1, [r2]
        adr r2, L21
        ldfd f2, [r2]
        adfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C10_end
        .align 2
L20:
        .word 0x3FF19999, 0x9999999A
        .align 2
L21:
        .word 0x400D9999, 0x9999999A
        .ltorg
C10_end:
        @ 11: ADFEZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L22
        ldfd f1, [r2]
        adr r2, L23
        ldfd f2, [r2]
        adfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C11_end
        .align 2
L22:
        .word 0x3FF19999, 0x9999999A
        .align 2
L23:
        .word 0x400D9999, 0x9999999A
        .ltorg
C11_end:
        @ 12: ADFS 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L24
        ldfs f1, [r2]
        adr r2, L25
        ldfs f2, [r2]
        adfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C12_end
        .align 2
L24:
        .word 0x3FA00000
        .align 2
L25:
        .word 0x3DCCCCCD
        .ltorg
C12_end:
        @ 13: ADFSP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L26
        ldfs f1, [r2]
        adr r2, L27
        ldfs f2, [r2]
        adfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C13_end
        .align 2
L26:
        .word 0x3FA00000
        .align 2
L27:
        .word 0x3DCCCCCD
        .ltorg
C13_end:
        @ 14: ADFSM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L28
        ldfs f1, [r2]
        adr r2, L29
        ldfs f2, [r2]
        adfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C14_end
        .align 2
L28:
        .word 0x3FA00000
        .align 2
L29:
        .word 0x3DCCCCCD
        .ltorg
C14_end:
        @ 15: ADFSZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L30
        ldfs f1, [r2]
        adr r2, L31
        ldfs f2, [r2]
        adfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C15_end
        .align 2
L30:
        .word 0x3FA00000
        .align 2
L31:
        .word 0x3DCCCCCD
        .ltorg
C15_end:
        @ 16: ADFD 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L32
        ldfs f1, [r2]
        adr r2, L33
        ldfs f2, [r2]
        adfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C16_end
        .align 2
L32:
        .word 0x3FA00000
        .align 2
L33:
        .word 0x3DCCCCCD
        .ltorg
C16_end:
        @ 17: ADFDP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L34
        ldfs f1, [r2]
        adr r2, L35
        ldfs f2, [r2]
        adfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C17_end
        .align 2
L34:
        .word 0x3FA00000
        .align 2
L35:
        .word 0x3DCCCCCD
        .ltorg
C17_end:
        @ 18: ADFDM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L36
        ldfs f1, [r2]
        adr r2, L37
        ldfs f2, [r2]
        adfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C18_end
        .align 2
L36:
        .word 0x3FA00000
        .align 2
L37:
        .word 0x3DCCCCCD
        .ltorg
C18_end:
        @ 19: ADFDZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L38
        ldfs f1, [r2]
        adr r2, L39
        ldfs f2, [r2]
        adfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C19_end
        .align 2
L38:
        .word 0x3FA00000
        .align 2
L39:
        .word 0x3DCCCCCD
        .ltorg
C19_end:
        @ 20: ADFE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L40
        ldfs f1, [r2]
        adr r2, L41
        ldfs f2, [r2]
        adfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C20_end
        .align 2
L40:
        .word 0x3FA00000
        .align 2
L41:
        .word 0x3DCCCCCD
        .ltorg
C20_end:
        @ 21: ADFEP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L42
        ldfs f1, [r2]
        adr r2, L43
        ldfs f2, [r2]
        adfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C21_end
        .align 2
L42:
        .word 0x3FA00000
        .align 2
L43:
        .word 0x3DCCCCCD
        .ltorg
C21_end:
        @ 22: ADFEM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L44
        ldfs f1, [r2]
        adr r2, L45
        ldfs f2, [r2]
        adfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C22_end
        .align 2
L44:
        .word 0x3FA00000
        .align 2
L45:
        .word 0x3DCCCCCD
        .ltorg
C22_end:
        @ 23: ADFEZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L46
        ldfs f1, [r2]
        adr r2, L47
        ldfs f2, [r2]
        adfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C23_end
        .align 2
L46:
        .word 0x3FA00000
        .align 2
L47:
        .word 0x3DCCCCCD
        .ltorg
C23_end:
        @ 24: ADFS -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L48
        ldfd f1, [r2]
        adr r2, L49
        ldfd f2, [r2]
        adfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C24_end
        .align 2
L48:
        .word 0xC0180000, 0x00000000
        .align 2
L49:
        .word 0x3FD80000, 0x00000000
        .ltorg
C24_end:
        @ 25: ADFSP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L50
        ldfd f1, [r2]
        adr r2, L51
        ldfd f2, [r2]
        adfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C25_end
        .align 2
L50:
        .word 0xC0180000, 0x00000000
        .align 2
L51:
        .word 0x3FD80000, 0x00000000
        .ltorg
C25_end:
        @ 26: ADFSM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L52
        ldfd f1, [r2]
        adr r2, L53
        ldfd f2, [r2]
        adfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C26_end
        .align 2
L52:
        .word 0xC0180000, 0x00000000
        .align 2
L53:
        .word 0x3FD80000, 0x00000000
        .ltorg
C26_end:
        @ 27: ADFSZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L54
        ldfd f1, [r2]
        adr r2, L55
        ldfd f2, [r2]
        adfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C27_end
        .align 2
L54:
        .word 0xC0180000, 0x00000000
        .align 2
L55:
        .word 0x3FD80000, 0x00000000
        .ltorg
C27_end:
        @ 28: ADFD -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L56
        ldfd f1, [r2]
        adr r2, L57
        ldfd f2, [r2]
        adfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C28_end
        .align 2
L56:
        .word 0xC0180000, 0x00000000
        .align 2
L57:
        .word 0x3FD80000, 0x00000000
        .ltorg
C28_end:
        @ 29: ADFDP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L58
        ldfd f1, [r2]
        adr r2, L59
        ldfd f2, [r2]
        adfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C29_end
        .align 2
L58:
        .word 0xC0180000, 0x00000000
        .align 2
L59:
        .word 0x3FD80000, 0x00000000
        .ltorg
C29_end:
        @ 30: ADFDM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L60
        ldfd f1, [r2]
        adr r2, L61
        ldfd f2, [r2]
        adfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C30_end
        .align 2
L60:
        .word 0xC0180000, 0x00000000
        .align 2
L61:
        .word 0x3FD80000, 0x00000000
        .ltorg
C30_end:
        @ 31: ADFDZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L62
        ldfd f1, [r2]
        adr r2, L63
        ldfd f2, [r2]
        adfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C31_end
        .align 2
L62:
        .word 0xC0180000, 0x00000000
        .align 2
L63:
        .word 0x3FD80000, 0x00000000
        .ltorg
C31_end:
        @ 32: ADFE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L64
        ldfd f1, [r2]
        adr r2, L65
        ldfd f2, [r2]
        adfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C32_end
        .align 2
L64:
        .word 0xC0180000, 0x00000000
        .align 2
L65:
        .word 0x3FD80000, 0x00000000
        .ltorg
C32_end:
        @ 33: ADFEP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L66
        ldfd f1, [r2]
        adr r2, L67
        ldfd f2, [r2]
        adfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C33_end
        .align 2
L66:
        .word 0xC0180000, 0x00000000
        .align 2
L67:
        .word 0x3FD80000, 0x00000000
        .ltorg
C33_end:
        @ 34: ADFEM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L68
        ldfd f1, [r2]
        adr r2, L69
        ldfd f2, [r2]
        adfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C34_end
        .align 2
L68:
        .word 0xC0180000, 0x00000000
        .align 2
L69:
        .word 0x3FD80000, 0x00000000
        .ltorg
C34_end:
        @ 35: ADFEZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L70
        ldfd f1, [r2]
        adr r2, L71
        ldfd f2, [r2]
        adfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C35_end
        .align 2
L70:
        .word 0xC0180000, 0x00000000
        .align 2
L71:
        .word 0x3FD80000, 0x00000000
        .ltorg
C35_end:
        @ 36: ADFS extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L72
        ldfe f1, [r2]
        adr r2, L73
        ldfd f2, [r2]
        adfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C36_end
        .align 2
L72:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L73:
        .word 0x400D9999, 0x9999999A
        .ltorg
C36_end:
        @ 37: ADFSP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L74
        ldfe f1, [r2]
        adr r2, L75
        ldfd f2, [r2]
        adfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C37_end
        .align 2
L74:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L75:
        .word 0x400D9999, 0x9999999A
        .ltorg
C37_end:
        @ 38: ADFSM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L76
        ldfe f1, [r2]
        adr r2, L77
        ldfd f2, [r2]
        adfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C38_end
        .align 2
L76:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L77:
        .word 0x400D9999, 0x9999999A
        .ltorg
C38_end:
        @ 39: ADFSZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L78
        ldfe f1, [r2]
        adr r2, L79
        ldfd f2, [r2]
        adfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C39_end
        .align 2
L78:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L79:
        .word 0x400D9999, 0x9999999A
        .ltorg
C39_end:
        @ 40: ADFD extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L80
        ldfe f1, [r2]
        adr r2, L81
        ldfd f2, [r2]
        adfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C40_end
        .align 2
L80:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L81:
        .word 0x400D9999, 0x9999999A
        .ltorg
C40_end:
        @ 41: ADFDP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L82
        ldfe f1, [r2]
        adr r2, L83
        ldfd f2, [r2]
        adfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C41_end
        .align 2
L82:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L83:
        .word 0x400D9999, 0x9999999A
        .ltorg
C41_end:
        @ 42: ADFDM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L84
        ldfe f1, [r2]
        adr r2, L85
        ldfd f2, [r2]
        adfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C42_end
        .align 2
L84:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L85:
        .word 0x400D9999, 0x9999999A
        .ltorg
C42_end:
        @ 43: ADFDZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L86
        ldfe f1, [r2]
        adr r2, L87
        ldfd f2, [r2]
        adfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C43_end
        .align 2
L86:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L87:
        .word 0x400D9999, 0x9999999A
        .ltorg
C43_end:
        @ 44: ADFE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L88
        ldfe f1, [r2]
        adr r2, L89
        ldfd f2, [r2]
        adfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C44_end
        .align 2
L88:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L89:
        .word 0x400D9999, 0x9999999A
        .ltorg
C44_end:
        @ 45: ADFEP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L90
        ldfe f1, [r2]
        adr r2, L91
        ldfd f2, [r2]
        adfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C45_end
        .align 2
L90:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L91:
        .word 0x400D9999, 0x9999999A
        .ltorg
C45_end:
        @ 46: ADFEM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L92
        ldfe f1, [r2]
        adr r2, L93
        ldfd f2, [r2]
        adfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C46_end
        .align 2
L92:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L93:
        .word 0x400D9999, 0x9999999A
        .ltorg
C46_end:
        @ 47: ADFEZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L94
        ldfe f1, [r2]
        adr r2, L95
        ldfd f2, [r2]
        adfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C47_end
        .align 2
L94:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L95:
        .word 0x400D9999, 0x9999999A
        .ltorg
C47_end:
        @ 48: ADFS infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L96
        ldfd f1, [r2]
        adr r2, L97
        ldfd f2, [r2]
        adfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C48_end
        .align 2
L96:
        .word 0x7FF00000, 0x00000000
        .align 2
L97:
        .word 0x40000000, 0x00000000
        .ltorg
C48_end:
        @ 49: ADFSP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L98
        ldfd f1, [r2]
        adr r2, L99
        ldfd f2, [r2]
        adfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C49_end
        .align 2
L98:
        .word 0x7FF00000, 0x00000000
        .align 2
L99:
        .word 0x40000000, 0x00000000
        .ltorg
C49_end:
        @ 50: ADFSM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L100
        ldfd f1, [r2]
        adr r2, L101
        ldfd f2, [r2]
        adfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C50_end
        .align 2
L100:
        .word 0x7FF00000, 0x00000000
        .align 2
L101:
        .word 0x40000000, 0x00000000
        .ltorg
C50_end:
        @ 51: ADFSZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L102
        ldfd f1, [r2]
        adr r2, L103
        ldfd f2, [r2]
        adfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C51_end
        .align 2
L102:
        .word 0x7FF00000, 0x00000000
        .align 2
L103:
        .word 0x40000000, 0x00000000
        .ltorg
C51_end:
        @ 52: ADFD infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L104
        ldfd f1, [r2]
        adr r2, L105
        ldfd f2, [r2]
        adfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C52_end
        .align 2
L104:
        .word 0x7FF00000, 0x00000000
        .align 2
L105:
        .word 0x40000000, 0x00000000
        .ltorg
C52_end:
        @ 53: ADFDP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L106
        ldfd f1, [r2]
        adr r2, L107
        ldfd f2, [r2]
        adfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C53_end
        .align 2
L106:
        .word 0x7FF00000, 0x00000000
        .align 2
L107:
        .word 0x40000000, 0x00000000
        .ltorg
C53_end:
        @ 54: ADFDM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L108
        ldfd f1, [r2]
        adr r2, L109
        ldfd f2, [r2]
        adfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C54_end
        .align 2
L108:
        .word 0x7FF00000, 0x00000000
        .align 2
L109:
        .word 0x40000000, 0x00000000
        .ltorg
C54_end:
        @ 55: ADFDZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L110
        ldfd f1, [r2]
        adr r2, L111
        ldfd f2, [r2]
        adfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C55_end
        .align 2
L110:
        .word 0x7FF00000, 0x00000000
        .align 2
L111:
        .word 0x40000000, 0x00000000
        .ltorg
C55_end:
        @ 56: ADFE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L112
        ldfd f1, [r2]
        adr r2, L113
        ldfd f2, [r2]
        adfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C56_end
        .align 2
L112:
        .word 0x7FF00000, 0x00000000
        .align 2
L113:
        .word 0x40000000, 0x00000000
        .ltorg
C56_end:
        @ 57: ADFEP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L114
        ldfd f1, [r2]
        adr r2, L115
        ldfd f2, [r2]
        adfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C57_end
        .align 2
L114:
        .word 0x7FF00000, 0x00000000
        .align 2
L115:
        .word 0x40000000, 0x00000000
        .ltorg
C57_end:
        @ 58: ADFEM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L116
        ldfd f1, [r2]
        adr r2, L117
        ldfd f2, [r2]
        adfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C58_end
        .align 2
L116:
        .word 0x7FF00000, 0x00000000
        .align 2
L117:
        .word 0x40000000, 0x00000000
        .ltorg
C58_end:
        @ 59: ADFEZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L118
        ldfd f1, [r2]
        adr r2, L119
        ldfd f2, [r2]
        adfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C59_end
        .align 2
L118:
        .word 0x7FF00000, 0x00000000
        .align 2
L119:
        .word 0x40000000, 0x00000000
        .ltorg
C59_end:
        @ 60: ADFS quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L120
        ldfd f1, [r2]
        adr r2, L121
        ldfd f2, [r2]
        adfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C60_end
        .align 2
L120:
        .word 0x7FF80000, 0x00000001
        .align 2
L121:
        .word 0x40000000, 0x00000000
        .ltorg
C60_end:
        @ 61: ADFSP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L122
        ldfd f1, [r2]
        adr r2, L123
        ldfd f2, [r2]
        adfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C61_end
        .align 2
L122:
        .word 0x7FF80000, 0x00000001
        .align 2
L123:
        .word 0x40000000, 0x00000000
        .ltorg
C61_end:
        @ 62: ADFSM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L124
        ldfd f1, [r2]
        adr r2, L125
        ldfd f2, [r2]
        adfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C62_end
        .align 2
L124:
        .word 0x7FF80000, 0x00000001
        .align 2
L125:
        .word 0x40000000, 0x00000000
        .ltorg
C62_end:
        @ 63: ADFSZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L126
        ldfd f1, [r2]
        adr r2, L127
        ldfd f2, [r2]
        adfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C63_end
        .align 2
L126:
        .word 0x7FF80000, 0x00000001
        .align 2
L127:
        .word 0x40000000, 0x00000000
        .ltorg
C63_end:
        @ 64: ADFD quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L128
        ldfd f1, [r2]
        adr r2, L129
        ldfd f2, [r2]
        adfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C64_end
        .align 2
L128:
        .word 0x7FF80000, 0x00000001
        .align 2
L129:
        .word 0x40000000, 0x00000000
        .ltorg
C64_end:
        @ 65: ADFDP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L130
        ldfd f1, [r2]
        adr r2, L131
        ldfd f2, [r2]
        adfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C65_end
        .align 2
L130:
        .word 0x7FF80000, 0x00000001
        .align 2
L131:
        .word 0x40000000, 0x00000000
        .ltorg
C65_end:
        @ 66: ADFDM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L132
        ldfd f1, [r2]
        adr r2, L133
        ldfd f2, [r2]
        adfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C66_end
        .align 2
L132:
        .word 0x7FF80000, 0x00000001
        .align 2
L133:
        .word 0x40000000, 0x00000000
        .ltorg
C66_end:
        @ 67: ADFDZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L134
        ldfd f1, [r2]
        adr r2, L135
        ldfd f2, [r2]
        adfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C67_end
        .align 2
L134:
        .word 0x7FF80000, 0x00000001
        .align 2
L135:
        .word 0x40000000, 0x00000000
        .ltorg
C67_end:
        @ 68: ADFE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L136
        ldfd f1, [r2]
        adr r2, L137
        ldfd f2, [r2]
        adfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C68_end
        .align 2
L136:
        .word 0x7FF80000, 0x00000001
        .align 2
L137:
        .word 0x40000000, 0x00000000
        .ltorg
C68_end:
        @ 69: ADFEP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L138
        ldfd f1, [r2]
        adr r2, L139
        ldfd f2, [r2]
        adfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C69_end
        .align 2
L138:
        .word 0x7FF80000, 0x00000001
        .align 2
L139:
        .word 0x40000000, 0x00000000
        .ltorg
C69_end:
        @ 70: ADFEM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L140
        ldfd f1, [r2]
        adr r2, L141
        ldfd f2, [r2]
        adfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C70_end
        .align 2
L140:
        .word 0x7FF80000, 0x00000001
        .align 2
L141:
        .word 0x40000000, 0x00000000
        .ltorg
C70_end:
        @ 71: ADFEZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L142
        ldfd f1, [r2]
        adr r2, L143
        ldfd f2, [r2]
        adfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C71_end
        .align 2
L142:
        .word 0x7FF80000, 0x00000001
        .align 2
L143:
        .word 0x40000000, 0x00000000
        .ltorg
C71_end:
        @ 72: ADFS denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L144
        ldfd f1, [r2]
        adr r2, L145
        ldfd f2, [r2]
        adfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C72_end
        .align 2
L144:
        .word 0x00000000, 0x00000003
        .align 2
L145:
        .word 0x40000000, 0x00000000
        .ltorg
C72_end:
        @ 73: ADFSP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L146
        ldfd f1, [r2]
        adr r2, L147
        ldfd f2, [r2]
        adfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C73_end
        .align 2
L146:
        .word 0x00000000, 0x00000003
        .align 2
L147:
        .word 0x40000000, 0x00000000
        .ltorg
C73_end:
        @ 74: ADFSM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L148
        ldfd f1, [r2]
        adr r2, L149
        ldfd f2, [r2]
        adfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C74_end
        .align 2
L148:
        .word 0x00000000, 0x00000003
        .align 2
L149:
        .word 0x40000000, 0x00000000
        .ltorg
C74_end:
        @ 75: ADFSZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L150
        ldfd f1, [r2]
        adr r2, L151
        ldfd f2, [r2]
        adfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C75_end
        .align 2
L150:
        .word 0x00000000, 0x00000003
        .align 2
L151:
        .word 0x40000000, 0x00000000
        .ltorg
C75_end:
        @ 76: ADFD denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L152
        ldfd f1, [r2]
        adr r2, L153
        ldfd f2, [r2]
        adfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C76_end
        .align 2
L152:
        .word 0x00000000, 0x00000003
        .align 2
L153:
        .word 0x40000000, 0x00000000
        .ltorg
C76_end:
        @ 77: ADFDP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L154
        ldfd f1, [r2]
        adr r2, L155
        ldfd f2, [r2]
        adfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C77_end
        .align 2
L154:
        .word 0x00000000, 0x00000003
        .align 2
L155:
        .word 0x40000000, 0x00000000
        .ltorg
C77_end:
        @ 78: ADFDM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L156
        ldfd f1, [r2]
        adr r2, L157
        ldfd f2, [r2]
        adfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C78_end
        .align 2
L156:
        .word 0x00000000, 0x00000003
        .align 2
L157:
        .word 0x40000000, 0x00000000
        .ltorg
C78_end:
        @ 79: ADFDZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L158
        ldfd f1, [r2]
        adr r2, L159
        ldfd f2, [r2]
        adfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C79_end
        .align 2
L158:
        .word 0x00000000, 0x00000003
        .align 2
L159:
        .word 0x40000000, 0x00000000
        .ltorg
C79_end:
        @ 80: ADFE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L160
        ldfd f1, [r2]
        adr r2, L161
        ldfd f2, [r2]
        adfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C80_end
        .align 2
L160:
        .word 0x00000000, 0x00000003
        .align 2
L161:
        .word 0x40000000, 0x00000000
        .ltorg
C80_end:
        @ 81: ADFEP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L162
        ldfd f1, [r2]
        adr r2, L163
        ldfd f2, [r2]
        adfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C81_end
        .align 2
L162:
        .word 0x00000000, 0x00000003
        .align 2
L163:
        .word 0x40000000, 0x00000000
        .ltorg
C81_end:
        @ 82: ADFEM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L164
        ldfd f1, [r2]
        adr r2, L165
        ldfd f2, [r2]
        adfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C82_end
        .align 2
L164:
        .word 0x00000000, 0x00000003
        .align 2
L165:
        .word 0x40000000, 0x00000000
        .ltorg
C82_end:
        @ 83: ADFEZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L166
        ldfd f1, [r2]
        adr r2, L167
        ldfd f2, [r2]
        adfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C83_end
        .align 2
L166:
        .word 0x00000000, 0x00000003
        .align 2
L167:
        .word 0x40000000, 0x00000000
        .ltorg
C83_end:
        @ 84: ADFS 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L168
        ldfd f1, [r2]
        mvfd f2, #0
        adfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C84_end
        .align 2
L168:
        .word 0x3FF00000, 0x00000000
        .ltorg
C84_end:
        @ 85: ADFSP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L169
        ldfd f1, [r2]
        mvfd f2, #0
        adfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C85_end
        .align 2
L169:
        .word 0x3FF00000, 0x00000000
        .ltorg
C85_end:
        @ 86: ADFSM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L170
        ldfd f1, [r2]
        mvfd f2, #0
        adfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C86_end
        .align 2
L170:
        .word 0x3FF00000, 0x00000000
        .ltorg
C86_end:
        @ 87: ADFSZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L171
        ldfd f1, [r2]
        mvfd f2, #0
        adfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C87_end
        .align 2
L171:
        .word 0x3FF00000, 0x00000000
        .ltorg
C87_end:
        @ 88: ADFD 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L172
        ldfd f1, [r2]
        mvfd f2, #0
        adfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C88_end
        .align 2
L172:
        .word 0x3FF00000, 0x00000000
        .ltorg
C88_end:
        @ 89: ADFDP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L173
        ldfd f1, [r2]
        mvfd f2, #0
        adfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C89_end
        .align 2
L173:
        .word 0x3FF00000, 0x00000000
        .ltorg
C89_end:
        @ 90: ADFDM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L174
        ldfd f1, [r2]
        mvfd f2, #0
        adfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C90_end
        .align 2
L174:
        .word 0x3FF00000, 0x00000000
        .ltorg
C90_end:
        @ 91: ADFDZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L175
        ldfd f1, [r2]
        mvfd f2, #0
        adfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C91_end
        .align 2
L175:
        .word 0x3FF00000, 0x00000000
        .ltorg
C91_end:
        @ 92: ADFE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L176
        ldfd f1, [r2]
        mvfd f2, #0
        adfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C92_end
        .align 2
L176:
        .word 0x3FF00000, 0x00000000
        .ltorg
C92_end:
        @ 93: ADFEP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L177
        ldfd f1, [r2]
        mvfd f2, #0
        adfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C93_end
        .align 2
L177:
        .word 0x3FF00000, 0x00000000
        .ltorg
C93_end:
        @ 94: ADFEM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L178
        ldfd f1, [r2]
        mvfd f2, #0
        adfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C94_end
        .align 2
L178:
        .word 0x3FF00000, 0x00000000
        .ltorg
C94_end:
        @ 95: ADFEZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L179
        ldfd f1, [r2]
        mvfd f2, #0
        adfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C95_end
        .align 2
L179:
        .word 0x3FF00000, 0x00000000
        .ltorg
C95_end:
        @ 96: ADFS 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L180
        ldfd f1, [r2]
        adr r2, L181
        ldfd f2, [r2]
        adfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C96_end
        .align 2
L180:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L181:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C96_end:
        @ 97: ADFSP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L182
        ldfd f1, [r2]
        adr r2, L183
        ldfd f2, [r2]
        adfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C97_end
        .align 2
L182:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L183:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C97_end:
        @ 98: ADFSM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L184
        ldfd f1, [r2]
        adr r2, L185
        ldfd f2, [r2]
        adfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C98_end
        .align 2
L184:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L185:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C98_end:
        @ 99: ADFSZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L186
        ldfd f1, [r2]
        adr r2, L187
        ldfd f2, [r2]
        adfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C99_end
        .align 2
L186:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L187:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C99_end:
        @ 100: ADFD 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L188
        ldfd f1, [r2]
        adr r2, L189
        ldfd f2, [r2]
        adfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C100_end
        .align 2
L188:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L189:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C100_end:
        @ 101: ADFDP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L190
        ldfd f1, [r2]
        adr r2, L191
        ldfd f2, [r2]
        adfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C101_end
        .align 2
L190:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L191:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C101_end:
        @ 102: ADFDM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L192
        ldfd f1, [r2]
        adr r2, L193
        ldfd f2, [r2]
        adfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C102_end
        .align 2
L192:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L193:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C102_end:
        @ 103: ADFDZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L194
        ldfd f1, [r2]
        adr r2, L195
        ldfd f2, [r2]
        adfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C103_end
        .align 2
L194:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L195:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C103_end:
        @ 104: ADFE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L196
        ldfd f1, [r2]
        adr r2, L197
        ldfd f2, [r2]
        adfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C104_end
        .align 2
L196:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L197:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C104_end:
        @ 105: ADFEP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L198
        ldfd f1, [r2]
        adr r2, L199
        ldfd f2, [r2]
        adfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C105_end
        .align 2
L198:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L199:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C105_end:
        @ 106: ADFEM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L200
        ldfd f1, [r2]
        adr r2, L201
        ldfd f2, [r2]
        adfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C106_end
        .align 2
L200:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L201:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C106_end:
        @ 107: ADFEZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L202
        ldfd f1, [r2]
        adr r2, L203
        ldfd f2, [r2]
        adfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C107_end
        .align 2
L202:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L203:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C107_end:
        @ 108: MUFS 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L204
        ldfd f1, [r2]
        adr r2, L205
        ldfd f2, [r2]
        mufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C108_end
        .align 2
L204:
        .word 0x3FF19999, 0x9999999A
        .align 2
L205:
        .word 0x400D9999, 0x9999999A
        .ltorg
C108_end:
        @ 109: MUFSP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L206
        ldfd f1, [r2]
        adr r2, L207
        ldfd f2, [r2]
        mufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C109_end
        .align 2
L206:
        .word 0x3FF19999, 0x9999999A
        .align 2
L207:
        .word 0x400D9999, 0x9999999A
        .ltorg
C109_end:
        @ 110: MUFSM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L208
        ldfd f1, [r2]
        adr r2, L209
        ldfd f2, [r2]
        mufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C110_end
        .align 2
L208:
        .word 0x3FF19999, 0x9999999A
        .align 2
L209:
        .word 0x400D9999, 0x9999999A
        .ltorg
C110_end:
        @ 111: MUFSZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L210
        ldfd f1, [r2]
        adr r2, L211
        ldfd f2, [r2]
        mufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C111_end
        .align 2
L210:
        .word 0x3FF19999, 0x9999999A
        .align 2
L211:
        .word 0x400D9999, 0x9999999A
        .ltorg
C111_end:
        @ 112: MUFD 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L212
        ldfd f1, [r2]
        adr r2, L213
        ldfd f2, [r2]
        mufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C112_end
        .align 2
L212:
        .word 0x3FF19999, 0x9999999A
        .align 2
L213:
        .word 0x400D9999, 0x9999999A
        .ltorg
C112_end:
        @ 113: MUFDP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L214
        ldfd f1, [r2]
        adr r2, L215
        ldfd f2, [r2]
        mufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C113_end
        .align 2
L214:
        .word 0x3FF19999, 0x9999999A
        .align 2
L215:
        .word 0x400D9999, 0x9999999A
        .ltorg
C113_end:
        @ 114: MUFDM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L216
        ldfd f1, [r2]
        adr r2, L217
        ldfd f2, [r2]
        mufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C114_end
        .align 2
L216:
        .word 0x3FF19999, 0x9999999A
        .align 2
L217:
        .word 0x400D9999, 0x9999999A
        .ltorg
C114_end:
        @ 115: MUFDZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L218
        ldfd f1, [r2]
        adr r2, L219
        ldfd f2, [r2]
        mufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C115_end
        .align 2
L218:
        .word 0x3FF19999, 0x9999999A
        .align 2
L219:
        .word 0x400D9999, 0x9999999A
        .ltorg
C115_end:
        @ 116: MUFE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L220
        ldfd f1, [r2]
        adr r2, L221
        ldfd f2, [r2]
        mufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C116_end
        .align 2
L220:
        .word 0x3FF19999, 0x9999999A
        .align 2
L221:
        .word 0x400D9999, 0x9999999A
        .ltorg
C116_end:
        @ 117: MUFEP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L222
        ldfd f1, [r2]
        adr r2, L223
        ldfd f2, [r2]
        mufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C117_end
        .align 2
L222:
        .word 0x3FF19999, 0x9999999A
        .align 2
L223:
        .word 0x400D9999, 0x9999999A
        .ltorg
C117_end:
        @ 118: MUFEM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L224
        ldfd f1, [r2]
        adr r2, L225
        ldfd f2, [r2]
        mufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C118_end
        .align 2
L224:
        .word 0x3FF19999, 0x9999999A
        .align 2
L225:
        .word 0x400D9999, 0x9999999A
        .ltorg
C118_end:
        @ 119: MUFEZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L226
        ldfd f1, [r2]
        adr r2, L227
        ldfd f2, [r2]
        mufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C119_end
        .align 2
L226:
        .word 0x3FF19999, 0x9999999A
        .align 2
L227:
        .word 0x400D9999, 0x9999999A
        .ltorg
C119_end:
        @ 120: MUFS 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L228
        ldfs f1, [r2]
        adr r2, L229
        ldfs f2, [r2]
        mufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C120_end
        .align 2
L228:
        .word 0x3FA00000
        .align 2
L229:
        .word 0x3DCCCCCD
        .ltorg
C120_end:
        @ 121: MUFSP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L230
        ldfs f1, [r2]
        adr r2, L231
        ldfs f2, [r2]
        mufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C121_end
        .align 2
L230:
        .word 0x3FA00000
        .align 2
L231:
        .word 0x3DCCCCCD
        .ltorg
C121_end:
        @ 122: MUFSM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L232
        ldfs f1, [r2]
        adr r2, L233
        ldfs f2, [r2]
        mufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C122_end
        .align 2
L232:
        .word 0x3FA00000
        .align 2
L233:
        .word 0x3DCCCCCD
        .ltorg
C122_end:
        @ 123: MUFSZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L234
        ldfs f1, [r2]
        adr r2, L235
        ldfs f2, [r2]
        mufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C123_end
        .align 2
L234:
        .word 0x3FA00000
        .align 2
L235:
        .word 0x3DCCCCCD
        .ltorg
C123_end:
        @ 124: MUFD 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L236
        ldfs f1, [r2]
        adr r2, L237
        ldfs f2, [r2]
        mufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C124_end
        .align 2
L236:
        .word 0x3FA00000
        .align 2
L237:
        .word 0x3DCCCCCD
        .ltorg
C124_end:
        @ 125: MUFDP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L238
        ldfs f1, [r2]
        adr r2, L239
        ldfs f2, [r2]
        mufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C125_end
        .align 2
L238:
        .word 0x3FA00000
        .align 2
L239:
        .word 0x3DCCCCCD
        .ltorg
C125_end:
        @ 126: MUFDM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L240
        ldfs f1, [r2]
        adr r2, L241
        ldfs f2, [r2]
        mufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C126_end
        .align 2
L240:
        .word 0x3FA00000
        .align 2
L241:
        .word 0x3DCCCCCD
        .ltorg
C126_end:
        @ 127: MUFDZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L242
        ldfs f1, [r2]
        adr r2, L243
        ldfs f2, [r2]
        mufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C127_end
        .align 2
L242:
        .word 0x3FA00000
        .align 2
L243:
        .word 0x3DCCCCCD
        .ltorg
C127_end:
        @ 128: MUFE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L244
        ldfs f1, [r2]
        adr r2, L245
        ldfs f2, [r2]
        mufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C128_end
        .align 2
L244:
        .word 0x3FA00000
        .align 2
L245:
        .word 0x3DCCCCCD
        .ltorg
C128_end:
        @ 129: MUFEP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L246
        ldfs f1, [r2]
        adr r2, L247
        ldfs f2, [r2]
        mufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C129_end
        .align 2
L246:
        .word 0x3FA00000
        .align 2
L247:
        .word 0x3DCCCCCD
        .ltorg
C129_end:
        @ 130: MUFEM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L248
        ldfs f1, [r2]
        adr r2, L249
        ldfs f2, [r2]
        mufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C130_end
        .align 2
L248:
        .word 0x3FA00000
        .align 2
L249:
        .word 0x3DCCCCCD
        .ltorg
C130_end:
        @ 131: MUFEZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L250
        ldfs f1, [r2]
        adr r2, L251
        ldfs f2, [r2]
        mufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C131_end
        .align 2
L250:
        .word 0x3FA00000
        .align 2
L251:
        .word 0x3DCCCCCD
        .ltorg
C131_end:
        @ 132: MUFS -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L252
        ldfd f1, [r2]
        adr r2, L253
        ldfd f2, [r2]
        mufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C132_end
        .align 2
L252:
        .word 0xC0180000, 0x00000000
        .align 2
L253:
        .word 0x3FD80000, 0x00000000
        .ltorg
C132_end:
        @ 133: MUFSP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L254
        ldfd f1, [r2]
        adr r2, L255
        ldfd f2, [r2]
        mufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C133_end
        .align 2
L254:
        .word 0xC0180000, 0x00000000
        .align 2
L255:
        .word 0x3FD80000, 0x00000000
        .ltorg
C133_end:
        @ 134: MUFSM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L256
        ldfd f1, [r2]
        adr r2, L257
        ldfd f2, [r2]
        mufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C134_end
        .align 2
L256:
        .word 0xC0180000, 0x00000000
        .align 2
L257:
        .word 0x3FD80000, 0x00000000
        .ltorg
C134_end:
        @ 135: MUFSZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L258
        ldfd f1, [r2]
        adr r2, L259
        ldfd f2, [r2]
        mufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C135_end
        .align 2
L258:
        .word 0xC0180000, 0x00000000
        .align 2
L259:
        .word 0x3FD80000, 0x00000000
        .ltorg
C135_end:
        @ 136: MUFD -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L260
        ldfd f1, [r2]
        adr r2, L261
        ldfd f2, [r2]
        mufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C136_end
        .align 2
L260:
        .word 0xC0180000, 0x00000000
        .align 2
L261:
        .word 0x3FD80000, 0x00000000
        .ltorg
C136_end:
        @ 137: MUFDP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L262
        ldfd f1, [r2]
        adr r2, L263
        ldfd f2, [r2]
        mufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C137_end
        .align 2
L262:
        .word 0xC0180000, 0x00000000
        .align 2
L263:
        .word 0x3FD80000, 0x00000000
        .ltorg
C137_end:
        @ 138: MUFDM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L264
        ldfd f1, [r2]
        adr r2, L265
        ldfd f2, [r2]
        mufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C138_end
        .align 2
L264:
        .word 0xC0180000, 0x00000000
        .align 2
L265:
        .word 0x3FD80000, 0x00000000
        .ltorg
C138_end:
        @ 139: MUFDZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L266
        ldfd f1, [r2]
        adr r2, L267
        ldfd f2, [r2]
        mufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C139_end
        .align 2
L266:
        .word 0xC0180000, 0x00000000
        .align 2
L267:
        .word 0x3FD80000, 0x00000000
        .ltorg
C139_end:
        @ 140: MUFE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L268
        ldfd f1, [r2]
        adr r2, L269
        ldfd f2, [r2]
        mufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C140_end
        .align 2
L268:
        .word 0xC0180000, 0x00000000
        .align 2
L269:
        .word 0x3FD80000, 0x00000000
        .ltorg
C140_end:
        @ 141: MUFEP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L270
        ldfd f1, [r2]
        adr r2, L271
        ldfd f2, [r2]
        mufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C141_end
        .align 2
L270:
        .word 0xC0180000, 0x00000000
        .align 2
L271:
        .word 0x3FD80000, 0x00000000
        .ltorg
C141_end:
        @ 142: MUFEM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L272
        ldfd f1, [r2]
        adr r2, L273
        ldfd f2, [r2]
        mufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C142_end
        .align 2
L272:
        .word 0xC0180000, 0x00000000
        .align 2
L273:
        .word 0x3FD80000, 0x00000000
        .ltorg
C142_end:
        @ 143: MUFEZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L274
        ldfd f1, [r2]
        adr r2, L275
        ldfd f2, [r2]
        mufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C143_end
        .align 2
L274:
        .word 0xC0180000, 0x00000000
        .align 2
L275:
        .word 0x3FD80000, 0x00000000
        .ltorg
C143_end:
        @ 144: MUFS extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L276
        ldfe f1, [r2]
        adr r2, L277
        ldfd f2, [r2]
        mufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C144_end
        .align 2
L276:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L277:
        .word 0x400D9999, 0x9999999A
        .ltorg
C144_end:
        @ 145: MUFSP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L278
        ldfe f1, [r2]
        adr r2, L279
        ldfd f2, [r2]
        mufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C145_end
        .align 2
L278:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L279:
        .word 0x400D9999, 0x9999999A
        .ltorg
C145_end:
        @ 146: MUFSM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L280
        ldfe f1, [r2]
        adr r2, L281
        ldfd f2, [r2]
        mufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C146_end
        .align 2
L280:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L281:
        .word 0x400D9999, 0x9999999A
        .ltorg
C146_end:
        @ 147: MUFSZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L282
        ldfe f1, [r2]
        adr r2, L283
        ldfd f2, [r2]
        mufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C147_end
        .align 2
L282:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L283:
        .word 0x400D9999, 0x9999999A
        .ltorg
C147_end:
        @ 148: MUFD extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L284
        ldfe f1, [r2]
        adr r2, L285
        ldfd f2, [r2]
        mufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C148_end
        .align 2
L284:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L285:
        .word 0x400D9999, 0x9999999A
        .ltorg
C148_end:
        @ 149: MUFDP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L286
        ldfe f1, [r2]
        adr r2, L287
        ldfd f2, [r2]
        mufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C149_end
        .align 2
L286:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L287:
        .word 0x400D9999, 0x9999999A
        .ltorg
C149_end:
        @ 150: MUFDM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L288
        ldfe f1, [r2]
        adr r2, L289
        ldfd f2, [r2]
        mufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C150_end
        .align 2
L288:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L289:
        .word 0x400D9999, 0x9999999A
        .ltorg
C150_end:
        @ 151: MUFDZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L290
        ldfe f1, [r2]
        adr r2, L291
        ldfd f2, [r2]
        mufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C151_end
        .align 2
L290:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L291:
        .word 0x400D9999, 0x9999999A
        .ltorg
C151_end:
        @ 152: MUFE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L292
        ldfe f1, [r2]
        adr r2, L293
        ldfd f2, [r2]
        mufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C152_end
        .align 2
L292:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L293:
        .word 0x400D9999, 0x9999999A
        .ltorg
C152_end:
        @ 153: MUFEP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L294
        ldfe f1, [r2]
        adr r2, L295
        ldfd f2, [r2]
        mufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C153_end
        .align 2
L294:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L295:
        .word 0x400D9999, 0x9999999A
        .ltorg
C153_end:
        @ 154: MUFEM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L296
        ldfe f1, [r2]
        adr r2, L297
        ldfd f2, [r2]
        mufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C154_end
        .align 2
L296:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L297:
        .word 0x400D9999, 0x9999999A
        .ltorg
C154_end:
        @ 155: MUFEZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L298
        ldfe f1, [r2]
        adr r2, L299
        ldfd f2, [r2]
        mufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C155_end
        .align 2
L298:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L299:
        .word 0x400D9999, 0x9999999A
        .ltorg
C155_end:
        @ 156: MUFS infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L300
        ldfd f1, [r2]
        adr r2, L301
        ldfd f2, [r2]
        mufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C156_end
        .align 2
L300:
        .word 0x7FF00000, 0x00000000
        .align 2
L301:
        .word 0x40000000, 0x00000000
        .ltorg
C156_end:
        @ 157: MUFSP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L302
        ldfd f1, [r2]
        adr r2, L303
        ldfd f2, [r2]
        mufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C157_end
        .align 2
L302:
        .word 0x7FF00000, 0x00000000
        .align 2
L303:
        .word 0x40000000, 0x00000000
        .ltorg
C157_end:
        @ 158: MUFSM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L304
        ldfd f1, [r2]
        adr r2, L305
        ldfd f2, [r2]
        mufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C158_end
        .align 2
L304:
        .word 0x7FF00000, 0x00000000
        .align 2
L305:
        .word 0x40000000, 0x00000000
        .ltorg
C158_end:
        @ 159: MUFSZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L306
        ldfd f1, [r2]
        adr r2, L307
        ldfd f2, [r2]
        mufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C159_end
        .align 2
L306:
        .word 0x7FF00000, 0x00000000
        .align 2
L307:
        .word 0x40000000, 0x00000000
        .ltorg
C159_end:
        @ 160: MUFD infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L308
        ldfd f1, [r2]
        adr r2, L309
        ldfd f2, [r2]
        mufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C160_end
        .align 2
L308:
        .word 0x7FF00000, 0x00000000
        .align 2
L309:
        .word 0x40000000, 0x00000000
        .ltorg
C160_end:
        @ 161: MUFDP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L310
        ldfd f1, [r2]
        adr r2, L311
        ldfd f2, [r2]
        mufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C161_end
        .align 2
L310:
        .word 0x7FF00000, 0x00000000
        .align 2
L311:
        .word 0x40000000, 0x00000000
        .ltorg
C161_end:
        @ 162: MUFDM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L312
        ldfd f1, [r2]
        adr r2, L313
        ldfd f2, [r2]
        mufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C162_end
        .align 2
L312:
        .word 0x7FF00000, 0x00000000
        .align 2
L313:
        .word 0x40000000, 0x00000000
        .ltorg
C162_end:
        @ 163: MUFDZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L314
        ldfd f1, [r2]
        adr r2, L315
        ldfd f2, [r2]
        mufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C163_end
        .align 2
L314:
        .word 0x7FF00000, 0x00000000
        .align 2
L315:
        .word 0x40000000, 0x00000000
        .ltorg
C163_end:
        @ 164: MUFE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L316
        ldfd f1, [r2]
        adr r2, L317
        ldfd f2, [r2]
        mufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C164_end
        .align 2
L316:
        .word 0x7FF00000, 0x00000000
        .align 2
L317:
        .word 0x40000000, 0x00000000
        .ltorg
C164_end:
        @ 165: MUFEP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L318
        ldfd f1, [r2]
        adr r2, L319
        ldfd f2, [r2]
        mufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C165_end
        .align 2
L318:
        .word 0x7FF00000, 0x00000000
        .align 2
L319:
        .word 0x40000000, 0x00000000
        .ltorg
C165_end:
        @ 166: MUFEM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L320
        ldfd f1, [r2]
        adr r2, L321
        ldfd f2, [r2]
        mufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C166_end
        .align 2
L320:
        .word 0x7FF00000, 0x00000000
        .align 2
L321:
        .word 0x40000000, 0x00000000
        .ltorg
C166_end:
        @ 167: MUFEZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L322
        ldfd f1, [r2]
        adr r2, L323
        ldfd f2, [r2]
        mufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C167_end
        .align 2
L322:
        .word 0x7FF00000, 0x00000000
        .align 2
L323:
        .word 0x40000000, 0x00000000
        .ltorg
C167_end:
        @ 168: MUFS quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L324
        ldfd f1, [r2]
        adr r2, L325
        ldfd f2, [r2]
        mufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C168_end
        .align 2
L324:
        .word 0x7FF80000, 0x00000001
        .align 2
L325:
        .word 0x40000000, 0x00000000
        .ltorg
C168_end:
        @ 169: MUFSP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L326
        ldfd f1, [r2]
        adr r2, L327
        ldfd f2, [r2]
        mufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C169_end
        .align 2
L326:
        .word 0x7FF80000, 0x00000001
        .align 2
L327:
        .word 0x40000000, 0x00000000
        .ltorg
C169_end:
        @ 170: MUFSM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L328
        ldfd f1, [r2]
        adr r2, L329
        ldfd f2, [r2]
        mufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C170_end
        .align 2
L328:
        .word 0x7FF80000, 0x00000001
        .align 2
L329:
        .word 0x40000000, 0x00000000
        .ltorg
C170_end:
        @ 171: MUFSZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L330
        ldfd f1, [r2]
        adr r2, L331
        ldfd f2, [r2]
        mufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C171_end
        .align 2
L330:
        .word 0x7FF80000, 0x00000001
        .align 2
L331:
        .word 0x40000000, 0x00000000
        .ltorg
C171_end:
        @ 172: MUFD quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L332
        ldfd f1, [r2]
        adr r2, L333
        ldfd f2, [r2]
        mufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C172_end
        .align 2
L332:
        .word 0x7FF80000, 0x00000001
        .align 2
L333:
        .word 0x40000000, 0x00000000
        .ltorg
C172_end:
        @ 173: MUFDP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L334
        ldfd f1, [r2]
        adr r2, L335
        ldfd f2, [r2]
        mufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C173_end
        .align 2
L334:
        .word 0x7FF80000, 0x00000001
        .align 2
L335:
        .word 0x40000000, 0x00000000
        .ltorg
C173_end:
        @ 174: MUFDM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L336
        ldfd f1, [r2]
        adr r2, L337
        ldfd f2, [r2]
        mufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C174_end
        .align 2
L336:
        .word 0x7FF80000, 0x00000001
        .align 2
L337:
        .word 0x40000000, 0x00000000
        .ltorg
C174_end:
        @ 175: MUFDZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L338
        ldfd f1, [r2]
        adr r2, L339
        ldfd f2, [r2]
        mufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C175_end
        .align 2
L338:
        .word 0x7FF80000, 0x00000001
        .align 2
L339:
        .word 0x40000000, 0x00000000
        .ltorg
C175_end:
        @ 176: MUFE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L340
        ldfd f1, [r2]
        adr r2, L341
        ldfd f2, [r2]
        mufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C176_end
        .align 2
L340:
        .word 0x7FF80000, 0x00000001
        .align 2
L341:
        .word 0x40000000, 0x00000000
        .ltorg
C176_end:
        @ 177: MUFEP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L342
        ldfd f1, [r2]
        adr r2, L343
        ldfd f2, [r2]
        mufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C177_end
        .align 2
L342:
        .word 0x7FF80000, 0x00000001
        .align 2
L343:
        .word 0x40000000, 0x00000000
        .ltorg
C177_end:
        @ 178: MUFEM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L344
        ldfd f1, [r2]
        adr r2, L345
        ldfd f2, [r2]
        mufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C178_end
        .align 2
L344:
        .word 0x7FF80000, 0x00000001
        .align 2
L345:
        .word 0x40000000, 0x00000000
        .ltorg
C178_end:
        @ 179: MUFEZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L346
        ldfd f1, [r2]
        adr r2, L347
        ldfd f2, [r2]
        mufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C179_end
        .align 2
L346:
        .word 0x7FF80000, 0x00000001
        .align 2
L347:
        .word 0x40000000, 0x00000000
        .ltorg
C179_end:
        @ 180: MUFS denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L348
        ldfd f1, [r2]
        adr r2, L349
        ldfd f2, [r2]
        mufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C180_end
        .align 2
L348:
        .word 0x00000000, 0x00000003
        .align 2
L349:
        .word 0x40000000, 0x00000000
        .ltorg
C180_end:
        @ 181: MUFSP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L350
        ldfd f1, [r2]
        adr r2, L351
        ldfd f2, [r2]
        mufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C181_end
        .align 2
L350:
        .word 0x00000000, 0x00000003
        .align 2
L351:
        .word 0x40000000, 0x00000000
        .ltorg
C181_end:
        @ 182: MUFSM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L352
        ldfd f1, [r2]
        adr r2, L353
        ldfd f2, [r2]
        mufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C182_end
        .align 2
L352:
        .word 0x00000000, 0x00000003
        .align 2
L353:
        .word 0x40000000, 0x00000000
        .ltorg
C182_end:
        @ 183: MUFSZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L354
        ldfd f1, [r2]
        adr r2, L355
        ldfd f2, [r2]
        mufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C183_end
        .align 2
L354:
        .word 0x00000000, 0x00000003
        .align 2
L355:
        .word 0x40000000, 0x00000000
        .ltorg
C183_end:
        @ 184: MUFD denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L356
        ldfd f1, [r2]
        adr r2, L357
        ldfd f2, [r2]
        mufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C184_end
        .align 2
L356:
        .word 0x00000000, 0x00000003
        .align 2
L357:
        .word 0x40000000, 0x00000000
        .ltorg
C184_end:
        @ 185: MUFDP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L358
        ldfd f1, [r2]
        adr r2, L359
        ldfd f2, [r2]
        mufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C185_end
        .align 2
L358:
        .word 0x00000000, 0x00000003
        .align 2
L359:
        .word 0x40000000, 0x00000000
        .ltorg
C185_end:
        @ 186: MUFDM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L360
        ldfd f1, [r2]
        adr r2, L361
        ldfd f2, [r2]
        mufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C186_end
        .align 2
L360:
        .word 0x00000000, 0x00000003
        .align 2
L361:
        .word 0x40000000, 0x00000000
        .ltorg
C186_end:
        @ 187: MUFDZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L362
        ldfd f1, [r2]
        adr r2, L363
        ldfd f2, [r2]
        mufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C187_end
        .align 2
L362:
        .word 0x00000000, 0x00000003
        .align 2
L363:
        .word 0x40000000, 0x00000000
        .ltorg
C187_end:
        @ 188: MUFE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L364
        ldfd f1, [r2]
        adr r2, L365
        ldfd f2, [r2]
        mufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C188_end
        .align 2
L364:
        .word 0x00000000, 0x00000003
        .align 2
L365:
        .word 0x40000000, 0x00000000
        .ltorg
C188_end:
        @ 189: MUFEP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L366
        ldfd f1, [r2]
        adr r2, L367
        ldfd f2, [r2]
        mufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C189_end
        .align 2
L366:
        .word 0x00000000, 0x00000003
        .align 2
L367:
        .word 0x40000000, 0x00000000
        .ltorg
C189_end:
        @ 190: MUFEM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L368
        ldfd f1, [r2]
        adr r2, L369
        ldfd f2, [r2]
        mufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C190_end
        .align 2
L368:
        .word 0x00000000, 0x00000003
        .align 2
L369:
        .word 0x40000000, 0x00000000
        .ltorg
C190_end:
        @ 191: MUFEZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L370
        ldfd f1, [r2]
        adr r2, L371
        ldfd f2, [r2]
        mufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C191_end
        .align 2
L370:
        .word 0x00000000, 0x00000003
        .align 2
L371:
        .word 0x40000000, 0x00000000
        .ltorg
C191_end:
        @ 192: MUFS 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L372
        ldfd f1, [r2]
        mvfd f2, #0
        mufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C192_end
        .align 2
L372:
        .word 0x3FF00000, 0x00000000
        .ltorg
C192_end:
        @ 193: MUFSP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L373
        ldfd f1, [r2]
        mvfd f2, #0
        mufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C193_end
        .align 2
L373:
        .word 0x3FF00000, 0x00000000
        .ltorg
C193_end:
        @ 194: MUFSM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L374
        ldfd f1, [r2]
        mvfd f2, #0
        mufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C194_end
        .align 2
L374:
        .word 0x3FF00000, 0x00000000
        .ltorg
C194_end:
        @ 195: MUFSZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L375
        ldfd f1, [r2]
        mvfd f2, #0
        mufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C195_end
        .align 2
L375:
        .word 0x3FF00000, 0x00000000
        .ltorg
C195_end:
        @ 196: MUFD 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L376
        ldfd f1, [r2]
        mvfd f2, #0
        mufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C196_end
        .align 2
L376:
        .word 0x3FF00000, 0x00000000
        .ltorg
C196_end:
        @ 197: MUFDP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L377
        ldfd f1, [r2]
        mvfd f2, #0
        mufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C197_end
        .align 2
L377:
        .word 0x3FF00000, 0x00000000
        .ltorg
C197_end:
        @ 198: MUFDM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L378
        ldfd f1, [r2]
        mvfd f2, #0
        mufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C198_end
        .align 2
L378:
        .word 0x3FF00000, 0x00000000
        .ltorg
C198_end:
        @ 199: MUFDZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L379
        ldfd f1, [r2]
        mvfd f2, #0
        mufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C199_end
        .align 2
L379:
        .word 0x3FF00000, 0x00000000
        .ltorg
C199_end:
        @ 200: MUFE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L380
        ldfd f1, [r2]
        mvfd f2, #0
        mufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C200_end
        .align 2
L380:
        .word 0x3FF00000, 0x00000000
        .ltorg
C200_end:
        @ 201: MUFEP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L381
        ldfd f1, [r2]
        mvfd f2, #0
        mufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C201_end
        .align 2
L381:
        .word 0x3FF00000, 0x00000000
        .ltorg
C201_end:
        @ 202: MUFEM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L382
        ldfd f1, [r2]
        mvfd f2, #0
        mufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C202_end
        .align 2
L382:
        .word 0x3FF00000, 0x00000000
        .ltorg
C202_end:
        @ 203: MUFEZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L383
        ldfd f1, [r2]
        mvfd f2, #0
        mufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C203_end
        .align 2
L383:
        .word 0x3FF00000, 0x00000000
        .ltorg
C203_end:
        @ 204: MUFS 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L384
        ldfd f1, [r2]
        adr r2, L385
        ldfd f2, [r2]
        mufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C204_end
        .align 2
L384:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L385:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C204_end:
        @ 205: MUFSP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L386
        ldfd f1, [r2]
        adr r2, L387
        ldfd f2, [r2]
        mufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C205_end
        .align 2
L386:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L387:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C205_end:
        @ 206: MUFSM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L388
        ldfd f1, [r2]
        adr r2, L389
        ldfd f2, [r2]
        mufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C206_end
        .align 2
L388:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L389:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C206_end:
        @ 207: MUFSZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L390
        ldfd f1, [r2]
        adr r2, L391
        ldfd f2, [r2]
        mufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C207_end
        .align 2
L390:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L391:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C207_end:
        @ 208: MUFD 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L392
        ldfd f1, [r2]
        adr r2, L393
        ldfd f2, [r2]
        mufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C208_end
        .align 2
L392:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L393:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C208_end:
        @ 209: MUFDP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L394
        ldfd f1, [r2]
        adr r2, L395
        ldfd f2, [r2]
        mufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C209_end
        .align 2
L394:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L395:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C209_end:
        @ 210: MUFDM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L396
        ldfd f1, [r2]
        adr r2, L397
        ldfd f2, [r2]
        mufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C210_end
        .align 2
L396:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L397:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C210_end:
        @ 211: MUFDZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L398
        ldfd f1, [r2]
        adr r2, L399
        ldfd f2, [r2]
        mufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C211_end
        .align 2
L398:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L399:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C211_end:
        @ 212: MUFE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L400
        ldfd f1, [r2]
        adr r2, L401
        ldfd f2, [r2]
        mufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C212_end
        .align 2
L400:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L401:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C212_end:
        @ 213: MUFEP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L402
        ldfd f1, [r2]
        adr r2, L403
        ldfd f2, [r2]
        mufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C213_end
        .align 2
L402:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L403:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C213_end:
        @ 214: MUFEM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L404
        ldfd f1, [r2]
        adr r2, L405
        ldfd f2, [r2]
        mufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C214_end
        .align 2
L404:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L405:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C214_end:
        @ 215: MUFEZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L406
        ldfd f1, [r2]
        adr r2, L407
        ldfd f2, [r2]
        mufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C215_end
        .align 2
L406:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L407:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C215_end:
        @ 216: SUFS 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L408
        ldfd f1, [r2]
        adr r2, L409
        ldfd f2, [r2]
        sufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C216_end
        .align 2
L408:
        .word 0x3FF19999, 0x9999999A
        .align 2
L409:
        .word 0x400D9999, 0x9999999A
        .ltorg
C216_end:
        @ 217: SUFSP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L410
        ldfd f1, [r2]
        adr r2, L411
        ldfd f2, [r2]
        sufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C217_end
        .align 2
L410:
        .word 0x3FF19999, 0x9999999A
        .align 2
L411:
        .word 0x400D9999, 0x9999999A
        .ltorg
C217_end:
        @ 218: SUFSM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L412
        ldfd f1, [r2]
        adr r2, L413
        ldfd f2, [r2]
        sufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C218_end
        .align 2
L412:
        .word 0x3FF19999, 0x9999999A
        .align 2
L413:
        .word 0x400D9999, 0x9999999A
        .ltorg
C218_end:
        @ 219: SUFSZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L414
        ldfd f1, [r2]
        adr r2, L415
        ldfd f2, [r2]
        sufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C219_end
        .align 2
L414:
        .word 0x3FF19999, 0x9999999A
        .align 2
L415:
        .word 0x400D9999, 0x9999999A
        .ltorg
C219_end:
        @ 220: SUFD 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L416
        ldfd f1, [r2]
        adr r2, L417
        ldfd f2, [r2]
        sufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C220_end
        .align 2
L416:
        .word 0x3FF19999, 0x9999999A
        .align 2
L417:
        .word 0x400D9999, 0x9999999A
        .ltorg
C220_end:
        @ 221: SUFDP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L418
        ldfd f1, [r2]
        adr r2, L419
        ldfd f2, [r2]
        sufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C221_end
        .align 2
L418:
        .word 0x3FF19999, 0x9999999A
        .align 2
L419:
        .word 0x400D9999, 0x9999999A
        .ltorg
C221_end:
        @ 222: SUFDM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L420
        ldfd f1, [r2]
        adr r2, L421
        ldfd f2, [r2]
        sufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C222_end
        .align 2
L420:
        .word 0x3FF19999, 0x9999999A
        .align 2
L421:
        .word 0x400D9999, 0x9999999A
        .ltorg
C222_end:
        @ 223: SUFDZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L422
        ldfd f1, [r2]
        adr r2, L423
        ldfd f2, [r2]
        sufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C223_end
        .align 2
L422:
        .word 0x3FF19999, 0x9999999A
        .align 2
L423:
        .word 0x400D9999, 0x9999999A
        .ltorg
C223_end:
        @ 224: SUFE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L424
        ldfd f1, [r2]
        adr r2, L425
        ldfd f2, [r2]
        sufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C224_end
        .align 2
L424:
        .word 0x3FF19999, 0x9999999A
        .align 2
L425:
        .word 0x400D9999, 0x9999999A
        .ltorg
C224_end:
        @ 225: SUFEP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L426
        ldfd f1, [r2]
        adr r2, L427
        ldfd f2, [r2]
        sufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C225_end
        .align 2
L426:
        .word 0x3FF19999, 0x9999999A
        .align 2
L427:
        .word 0x400D9999, 0x9999999A
        .ltorg
C225_end:
        @ 226: SUFEM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L428
        ldfd f1, [r2]
        adr r2, L429
        ldfd f2, [r2]
        sufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C226_end
        .align 2
L428:
        .word 0x3FF19999, 0x9999999A
        .align 2
L429:
        .word 0x400D9999, 0x9999999A
        .ltorg
C226_end:
        @ 227: SUFEZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L430
        ldfd f1, [r2]
        adr r2, L431
        ldfd f2, [r2]
        sufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C227_end
        .align 2
L430:
        .word 0x3FF19999, 0x9999999A
        .align 2
L431:
        .word 0x400D9999, 0x9999999A
        .ltorg
C227_end:
        @ 228: SUFS 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L432
        ldfs f1, [r2]
        adr r2, L433
        ldfs f2, [r2]
        sufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C228_end
        .align 2
L432:
        .word 0x3FA00000
        .align 2
L433:
        .word 0x3DCCCCCD
        .ltorg
C228_end:
        @ 229: SUFSP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L434
        ldfs f1, [r2]
        adr r2, L435
        ldfs f2, [r2]
        sufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C229_end
        .align 2
L434:
        .word 0x3FA00000
        .align 2
L435:
        .word 0x3DCCCCCD
        .ltorg
C229_end:
        @ 230: SUFSM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L436
        ldfs f1, [r2]
        adr r2, L437
        ldfs f2, [r2]
        sufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C230_end
        .align 2
L436:
        .word 0x3FA00000
        .align 2
L437:
        .word 0x3DCCCCCD
        .ltorg
C230_end:
        @ 231: SUFSZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L438
        ldfs f1, [r2]
        adr r2, L439
        ldfs f2, [r2]
        sufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C231_end
        .align 2
L438:
        .word 0x3FA00000
        .align 2
L439:
        .word 0x3DCCCCCD
        .ltorg
C231_end:
        @ 232: SUFD 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L440
        ldfs f1, [r2]
        adr r2, L441
        ldfs f2, [r2]
        sufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C232_end
        .align 2
L440:
        .word 0x3FA00000
        .align 2
L441:
        .word 0x3DCCCCCD
        .ltorg
C232_end:
        @ 233: SUFDP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L442
        ldfs f1, [r2]
        adr r2, L443
        ldfs f2, [r2]
        sufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C233_end
        .align 2
L442:
        .word 0x3FA00000
        .align 2
L443:
        .word 0x3DCCCCCD
        .ltorg
C233_end:
        @ 234: SUFDM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L444
        ldfs f1, [r2]
        adr r2, L445
        ldfs f2, [r2]
        sufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C234_end
        .align 2
L444:
        .word 0x3FA00000
        .align 2
L445:
        .word 0x3DCCCCCD
        .ltorg
C234_end:
        @ 235: SUFDZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L446
        ldfs f1, [r2]
        adr r2, L447
        ldfs f2, [r2]
        sufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C235_end
        .align 2
L446:
        .word 0x3FA00000
        .align 2
L447:
        .word 0x3DCCCCCD
        .ltorg
C235_end:
        @ 236: SUFE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L448
        ldfs f1, [r2]
        adr r2, L449
        ldfs f2, [r2]
        sufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C236_end
        .align 2
L448:
        .word 0x3FA00000
        .align 2
L449:
        .word 0x3DCCCCCD
        .ltorg
C236_end:
        @ 237: SUFEP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L450
        ldfs f1, [r2]
        adr r2, L451
        ldfs f2, [r2]
        sufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C237_end
        .align 2
L450:
        .word 0x3FA00000
        .align 2
L451:
        .word 0x3DCCCCCD
        .ltorg
C237_end:
        @ 238: SUFEM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L452
        ldfs f1, [r2]
        adr r2, L453
        ldfs f2, [r2]
        sufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C238_end
        .align 2
L452:
        .word 0x3FA00000
        .align 2
L453:
        .word 0x3DCCCCCD
        .ltorg
C238_end:
        @ 239: SUFEZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L454
        ldfs f1, [r2]
        adr r2, L455
        ldfs f2, [r2]
        sufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C239_end
        .align 2
L454:
        .word 0x3FA00000
        .align 2
L455:
        .word 0x3DCCCCCD
        .ltorg
C239_end:
        @ 240: SUFS -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L456
        ldfd f1, [r2]
        adr r2, L457
        ldfd f2, [r2]
        sufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C240_end
        .align 2
L456:
        .word 0xC0180000, 0x00000000
        .align 2
L457:
        .word 0x3FD80000, 0x00000000
        .ltorg
C240_end:
        @ 241: SUFSP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L458
        ldfd f1, [r2]
        adr r2, L459
        ldfd f2, [r2]
        sufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C241_end
        .align 2
L458:
        .word 0xC0180000, 0x00000000
        .align 2
L459:
        .word 0x3FD80000, 0x00000000
        .ltorg
C241_end:
        @ 242: SUFSM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L460
        ldfd f1, [r2]
        adr r2, L461
        ldfd f2, [r2]
        sufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C242_end
        .align 2
L460:
        .word 0xC0180000, 0x00000000
        .align 2
L461:
        .word 0x3FD80000, 0x00000000
        .ltorg
C242_end:
        @ 243: SUFSZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L462
        ldfd f1, [r2]
        adr r2, L463
        ldfd f2, [r2]
        sufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C243_end
        .align 2
L462:
        .word 0xC0180000, 0x00000000
        .align 2
L463:
        .word 0x3FD80000, 0x00000000
        .ltorg
C243_end:
        @ 244: SUFD -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L464
        ldfd f1, [r2]
        adr r2, L465
        ldfd f2, [r2]
        sufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C244_end
        .align 2
L464:
        .word 0xC0180000, 0x00000000
        .align 2
L465:
        .word 0x3FD80000, 0x00000000
        .ltorg
C244_end:
        @ 245: SUFDP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L466
        ldfd f1, [r2]
        adr r2, L467
        ldfd f2, [r2]
        sufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C245_end
        .align 2
L466:
        .word 0xC0180000, 0x00000000
        .align 2
L467:
        .word 0x3FD80000, 0x00000000
        .ltorg
C245_end:
        @ 246: SUFDM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L468
        ldfd f1, [r2]
        adr r2, L469
        ldfd f2, [r2]
        sufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C246_end
        .align 2
L468:
        .word 0xC0180000, 0x00000000
        .align 2
L469:
        .word 0x3FD80000, 0x00000000
        .ltorg
C246_end:
        @ 247: SUFDZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L470
        ldfd f1, [r2]
        adr r2, L471
        ldfd f2, [r2]
        sufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C247_end
        .align 2
L470:
        .word 0xC0180000, 0x00000000
        .align 2
L471:
        .word 0x3FD80000, 0x00000000
        .ltorg
C247_end:
        @ 248: SUFE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L472
        ldfd f1, [r2]
        adr r2, L473
        ldfd f2, [r2]
        sufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C248_end
        .align 2
L472:
        .word 0xC0180000, 0x00000000
        .align 2
L473:
        .word 0x3FD80000, 0x00000000
        .ltorg
C248_end:
        @ 249: SUFEP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L474
        ldfd f1, [r2]
        adr r2, L475
        ldfd f2, [r2]
        sufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C249_end
        .align 2
L474:
        .word 0xC0180000, 0x00000000
        .align 2
L475:
        .word 0x3FD80000, 0x00000000
        .ltorg
C249_end:
        @ 250: SUFEM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L476
        ldfd f1, [r2]
        adr r2, L477
        ldfd f2, [r2]
        sufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C250_end
        .align 2
L476:
        .word 0xC0180000, 0x00000000
        .align 2
L477:
        .word 0x3FD80000, 0x00000000
        .ltorg
C250_end:
        @ 251: SUFEZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L478
        ldfd f1, [r2]
        adr r2, L479
        ldfd f2, [r2]
        sufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C251_end
        .align 2
L478:
        .word 0xC0180000, 0x00000000
        .align 2
L479:
        .word 0x3FD80000, 0x00000000
        .ltorg
C251_end:
        @ 252: SUFS extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L480
        ldfe f1, [r2]
        adr r2, L481
        ldfd f2, [r2]
        sufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C252_end
        .align 2
L480:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L481:
        .word 0x400D9999, 0x9999999A
        .ltorg
C252_end:
        @ 253: SUFSP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L482
        ldfe f1, [r2]
        adr r2, L483
        ldfd f2, [r2]
        sufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C253_end
        .align 2
L482:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L483:
        .word 0x400D9999, 0x9999999A
        .ltorg
C253_end:
        @ 254: SUFSM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L484
        ldfe f1, [r2]
        adr r2, L485
        ldfd f2, [r2]
        sufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C254_end
        .align 2
L484:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L485:
        .word 0x400D9999, 0x9999999A
        .ltorg
C254_end:
        @ 255: SUFSZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L486
        ldfe f1, [r2]
        adr r2, L487
        ldfd f2, [r2]
        sufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C255_end
        .align 2
L486:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L487:
        .word 0x400D9999, 0x9999999A
        .ltorg
C255_end:
        @ 256: SUFD extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L488
        ldfe f1, [r2]
        adr r2, L489
        ldfd f2, [r2]
        sufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C256_end
        .align 2
L488:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L489:
        .word 0x400D9999, 0x9999999A
        .ltorg
C256_end:
        @ 257: SUFDP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L490
        ldfe f1, [r2]
        adr r2, L491
        ldfd f2, [r2]
        sufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C257_end
        .align 2
L490:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L491:
        .word 0x400D9999, 0x9999999A
        .ltorg
C257_end:
        @ 258: SUFDM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L492
        ldfe f1, [r2]
        adr r2, L493
        ldfd f2, [r2]
        sufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C258_end
        .align 2
L492:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L493:
        .word 0x400D9999, 0x9999999A
        .ltorg
C258_end:
        @ 259: SUFDZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L494
        ldfe f1, [r2]
        adr r2, L495
        ldfd f2, [r2]
        sufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C259_end
        .align 2
L494:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L495:
        .word 0x400D9999, 0x9999999A
        .ltorg
C259_end:
        @ 260: SUFE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L496
        ldfe f1, [r2]
        adr r2, L497
        ldfd f2, [r2]
        sufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C260_end
        .align 2
L496:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L497:
        .word 0x400D9999, 0x9999999A
        .ltorg
C260_end:
        @ 261: SUFEP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L498
        ldfe f1, [r2]
        adr r2, L499
        ldfd f2, [r2]
        sufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C261_end
        .align 2
L498:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L499:
        .word 0x400D9999, 0x9999999A
        .ltorg
C261_end:
        @ 262: SUFEM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L500
        ldfe f1, [r2]
        adr r2, L501
        ldfd f2, [r2]
        sufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C262_end
        .align 2
L500:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L501:
        .word 0x400D9999, 0x9999999A
        .ltorg
C262_end:
        @ 263: SUFEZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L502
        ldfe f1, [r2]
        adr r2, L503
        ldfd f2, [r2]
        sufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C263_end
        .align 2
L502:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L503:
        .word 0x400D9999, 0x9999999A
        .ltorg
C263_end:
        @ 264: SUFS infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L504
        ldfd f1, [r2]
        adr r2, L505
        ldfd f2, [r2]
        sufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C264_end
        .align 2
L504:
        .word 0x7FF00000, 0x00000000
        .align 2
L505:
        .word 0x40000000, 0x00000000
        .ltorg
C264_end:
        @ 265: SUFSP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L506
        ldfd f1, [r2]
        adr r2, L507
        ldfd f2, [r2]
        sufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C265_end
        .align 2
L506:
        .word 0x7FF00000, 0x00000000
        .align 2
L507:
        .word 0x40000000, 0x00000000
        .ltorg
C265_end:
        @ 266: SUFSM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L508
        ldfd f1, [r2]
        adr r2, L509
        ldfd f2, [r2]
        sufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C266_end
        .align 2
L508:
        .word 0x7FF00000, 0x00000000
        .align 2
L509:
        .word 0x40000000, 0x00000000
        .ltorg
C266_end:
        @ 267: SUFSZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L510
        ldfd f1, [r2]
        adr r2, L511
        ldfd f2, [r2]
        sufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C267_end
        .align 2
L510:
        .word 0x7FF00000, 0x00000000
        .align 2
L511:
        .word 0x40000000, 0x00000000
        .ltorg
C267_end:
        @ 268: SUFD infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L512
        ldfd f1, [r2]
        adr r2, L513
        ldfd f2, [r2]
        sufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C268_end
        .align 2
L512:
        .word 0x7FF00000, 0x00000000
        .align 2
L513:
        .word 0x40000000, 0x00000000
        .ltorg
C268_end:
        @ 269: SUFDP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L514
        ldfd f1, [r2]
        adr r2, L515
        ldfd f2, [r2]
        sufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C269_end
        .align 2
L514:
        .word 0x7FF00000, 0x00000000
        .align 2
L515:
        .word 0x40000000, 0x00000000
        .ltorg
C269_end:
        @ 270: SUFDM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L516
        ldfd f1, [r2]
        adr r2, L517
        ldfd f2, [r2]
        sufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C270_end
        .align 2
L516:
        .word 0x7FF00000, 0x00000000
        .align 2
L517:
        .word 0x40000000, 0x00000000
        .ltorg
C270_end:
        @ 271: SUFDZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L518
        ldfd f1, [r2]
        adr r2, L519
        ldfd f2, [r2]
        sufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C271_end
        .align 2
L518:
        .word 0x7FF00000, 0x00000000
        .align 2
L519:
        .word 0x40000000, 0x00000000
        .ltorg
C271_end:
        @ 272: SUFE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L520
        ldfd f1, [r2]
        adr r2, L521
        ldfd f2, [r2]
        sufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C272_end
        .align 2
L520:
        .word 0x7FF00000, 0x00000000
        .align 2
L521:
        .word 0x40000000, 0x00000000
        .ltorg
C272_end:
        @ 273: SUFEP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L522
        ldfd f1, [r2]
        adr r2, L523
        ldfd f2, [r2]
        sufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C273_end
        .align 2
L522:
        .word 0x7FF00000, 0x00000000
        .align 2
L523:
        .word 0x40000000, 0x00000000
        .ltorg
C273_end:
        @ 274: SUFEM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L524
        ldfd f1, [r2]
        adr r2, L525
        ldfd f2, [r2]
        sufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C274_end
        .align 2
L524:
        .word 0x7FF00000, 0x00000000
        .align 2
L525:
        .word 0x40000000, 0x00000000
        .ltorg
C274_end:
        @ 275: SUFEZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L526
        ldfd f1, [r2]
        adr r2, L527
        ldfd f2, [r2]
        sufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C275_end
        .align 2
L526:
        .word 0x7FF00000, 0x00000000
        .align 2
L527:
        .word 0x40000000, 0x00000000
        .ltorg
C275_end:
        @ 276: SUFS quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L528
        ldfd f1, [r2]
        adr r2, L529
        ldfd f2, [r2]
        sufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C276_end
        .align 2
L528:
        .word 0x7FF80000, 0x00000001
        .align 2
L529:
        .word 0x40000000, 0x00000000
        .ltorg
C276_end:
        @ 277: SUFSP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L530
        ldfd f1, [r2]
        adr r2, L531
        ldfd f2, [r2]
        sufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C277_end
        .align 2
L530:
        .word 0x7FF80000, 0x00000001
        .align 2
L531:
        .word 0x40000000, 0x00000000
        .ltorg
C277_end:
        @ 278: SUFSM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L532
        ldfd f1, [r2]
        adr r2, L533
        ldfd f2, [r2]
        sufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C278_end
        .align 2
L532:
        .word 0x7FF80000, 0x00000001
        .align 2
L533:
        .word 0x40000000, 0x00000000
        .ltorg
C278_end:
        @ 279: SUFSZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L534
        ldfd f1, [r2]
        adr r2, L535
        ldfd f2, [r2]
        sufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C279_end
        .align 2
L534:
        .word 0x7FF80000, 0x00000001
        .align 2
L535:
        .word 0x40000000, 0x00000000
        .ltorg
C279_end:
        @ 280: SUFD quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L536
        ldfd f1, [r2]
        adr r2, L537
        ldfd f2, [r2]
        sufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C280_end
        .align 2
L536:
        .word 0x7FF80000, 0x00000001
        .align 2
L537:
        .word 0x40000000, 0x00000000
        .ltorg
C280_end:
        @ 281: SUFDP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L538
        ldfd f1, [r2]
        adr r2, L539
        ldfd f2, [r2]
        sufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C281_end
        .align 2
L538:
        .word 0x7FF80000, 0x00000001
        .align 2
L539:
        .word 0x40000000, 0x00000000
        .ltorg
C281_end:
        @ 282: SUFDM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L540
        ldfd f1, [r2]
        adr r2, L541
        ldfd f2, [r2]
        sufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C282_end
        .align 2
L540:
        .word 0x7FF80000, 0x00000001
        .align 2
L541:
        .word 0x40000000, 0x00000000
        .ltorg
C282_end:
        @ 283: SUFDZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L542
        ldfd f1, [r2]
        adr r2, L543
        ldfd f2, [r2]
        sufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C283_end
        .align 2
L542:
        .word 0x7FF80000, 0x00000001
        .align 2
L543:
        .word 0x40000000, 0x00000000
        .ltorg
C283_end:
        @ 284: SUFE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L544
        ldfd f1, [r2]
        adr r2, L545
        ldfd f2, [r2]
        sufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C284_end
        .align 2
L544:
        .word 0x7FF80000, 0x00000001
        .align 2
L545:
        .word 0x40000000, 0x00000000
        .ltorg
C284_end:
        @ 285: SUFEP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L546
        ldfd f1, [r2]
        adr r2, L547
        ldfd f2, [r2]
        sufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C285_end
        .align 2
L546:
        .word 0x7FF80000, 0x00000001
        .align 2
L547:
        .word 0x40000000, 0x00000000
        .ltorg
C285_end:
        @ 286: SUFEM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L548
        ldfd f1, [r2]
        adr r2, L549
        ldfd f2, [r2]
        sufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C286_end
        .align 2
L548:
        .word 0x7FF80000, 0x00000001
        .align 2
L549:
        .word 0x40000000, 0x00000000
        .ltorg
C286_end:
        @ 287: SUFEZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L550
        ldfd f1, [r2]
        adr r2, L551
        ldfd f2, [r2]
        sufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C287_end
        .align 2
L550:
        .word 0x7FF80000, 0x00000001
        .align 2
L551:
        .word 0x40000000, 0x00000000
        .ltorg
C287_end:
        @ 288: SUFS denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L552
        ldfd f1, [r2]
        adr r2, L553
        ldfd f2, [r2]
        sufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C288_end
        .align 2
L552:
        .word 0x00000000, 0x00000003
        .align 2
L553:
        .word 0x40000000, 0x00000000
        .ltorg
C288_end:
        @ 289: SUFSP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L554
        ldfd f1, [r2]
        adr r2, L555
        ldfd f2, [r2]
        sufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C289_end
        .align 2
L554:
        .word 0x00000000, 0x00000003
        .align 2
L555:
        .word 0x40000000, 0x00000000
        .ltorg
C289_end:
        @ 290: SUFSM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L556
        ldfd f1, [r2]
        adr r2, L557
        ldfd f2, [r2]
        sufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C290_end
        .align 2
L556:
        .word 0x00000000, 0x00000003
        .align 2
L557:
        .word 0x40000000, 0x00000000
        .ltorg
C290_end:
        @ 291: SUFSZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L558
        ldfd f1, [r2]
        adr r2, L559
        ldfd f2, [r2]
        sufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C291_end
        .align 2
L558:
        .word 0x00000000, 0x00000003
        .align 2
L559:
        .word 0x40000000, 0x00000000
        .ltorg
C291_end:
        @ 292: SUFD denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L560
        ldfd f1, [r2]
        adr r2, L561
        ldfd f2, [r2]
        sufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C292_end
        .align 2
L560:
        .word 0x00000000, 0x00000003
        .align 2
L561:
        .word 0x40000000, 0x00000000
        .ltorg
C292_end:
        @ 293: SUFDP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L562
        ldfd f1, [r2]
        adr r2, L563
        ldfd f2, [r2]
        sufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C293_end
        .align 2
L562:
        .word 0x00000000, 0x00000003
        .align 2
L563:
        .word 0x40000000, 0x00000000
        .ltorg
C293_end:
        @ 294: SUFDM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L564
        ldfd f1, [r2]
        adr r2, L565
        ldfd f2, [r2]
        sufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C294_end
        .align 2
L564:
        .word 0x00000000, 0x00000003
        .align 2
L565:
        .word 0x40000000, 0x00000000
        .ltorg
C294_end:
        @ 295: SUFDZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L566
        ldfd f1, [r2]
        adr r2, L567
        ldfd f2, [r2]
        sufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C295_end
        .align 2
L566:
        .word 0x00000000, 0x00000003
        .align 2
L567:
        .word 0x40000000, 0x00000000
        .ltorg
C295_end:
        @ 296: SUFE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L568
        ldfd f1, [r2]
        adr r2, L569
        ldfd f2, [r2]
        sufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C296_end
        .align 2
L568:
        .word 0x00000000, 0x00000003
        .align 2
L569:
        .word 0x40000000, 0x00000000
        .ltorg
C296_end:
        @ 297: SUFEP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L570
        ldfd f1, [r2]
        adr r2, L571
        ldfd f2, [r2]
        sufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C297_end
        .align 2
L570:
        .word 0x00000000, 0x00000003
        .align 2
L571:
        .word 0x40000000, 0x00000000
        .ltorg
C297_end:
        @ 298: SUFEM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L572
        ldfd f1, [r2]
        adr r2, L573
        ldfd f2, [r2]
        sufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C298_end
        .align 2
L572:
        .word 0x00000000, 0x00000003
        .align 2
L573:
        .word 0x40000000, 0x00000000
        .ltorg
C298_end:
        @ 299: SUFEZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L574
        ldfd f1, [r2]
        adr r2, L575
        ldfd f2, [r2]
        sufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C299_end
        .align 2
L574:
        .word 0x00000000, 0x00000003
        .align 2
L575:
        .word 0x40000000, 0x00000000
        .ltorg
C299_end:
        @ 300: SUFS 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L576
        ldfd f1, [r2]
        mvfd f2, #0
        sufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C300_end
        .align 2
L576:
        .word 0x3FF00000, 0x00000000
        .ltorg
C300_end:
        @ 301: SUFSP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L577
        ldfd f1, [r2]
        mvfd f2, #0
        sufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C301_end
        .align 2
L577:
        .word 0x3FF00000, 0x00000000
        .ltorg
C301_end:
        @ 302: SUFSM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L578
        ldfd f1, [r2]
        mvfd f2, #0
        sufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C302_end
        .align 2
L578:
        .word 0x3FF00000, 0x00000000
        .ltorg
C302_end:
        @ 303: SUFSZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L579
        ldfd f1, [r2]
        mvfd f2, #0
        sufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C303_end
        .align 2
L579:
        .word 0x3FF00000, 0x00000000
        .ltorg
C303_end:
        @ 304: SUFD 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L580
        ldfd f1, [r2]
        mvfd f2, #0
        sufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C304_end
        .align 2
L580:
        .word 0x3FF00000, 0x00000000
        .ltorg
C304_end:
        @ 305: SUFDP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L581
        ldfd f1, [r2]
        mvfd f2, #0
        sufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C305_end
        .align 2
L581:
        .word 0x3FF00000, 0x00000000
        .ltorg
C305_end:
        @ 306: SUFDM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L582
        ldfd f1, [r2]
        mvfd f2, #0
        sufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C306_end
        .align 2
L582:
        .word 0x3FF00000, 0x00000000
        .ltorg
C306_end:
        @ 307: SUFDZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L583
        ldfd f1, [r2]
        mvfd f2, #0
        sufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C307_end
        .align 2
L583:
        .word 0x3FF00000, 0x00000000
        .ltorg
C307_end:
        @ 308: SUFE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L584
        ldfd f1, [r2]
        mvfd f2, #0
        sufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C308_end
        .align 2
L584:
        .word 0x3FF00000, 0x00000000
        .ltorg
C308_end:
        @ 309: SUFEP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L585
        ldfd f1, [r2]
        mvfd f2, #0
        sufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C309_end
        .align 2
L585:
        .word 0x3FF00000, 0x00000000
        .ltorg
C309_end:
        @ 310: SUFEM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L586
        ldfd f1, [r2]
        mvfd f2, #0
        sufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C310_end
        .align 2
L586:
        .word 0x3FF00000, 0x00000000
        .ltorg
C310_end:
        @ 311: SUFEZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L587
        ldfd f1, [r2]
        mvfd f2, #0
        sufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C311_end
        .align 2
L587:
        .word 0x3FF00000, 0x00000000
        .ltorg
C311_end:
        @ 312: SUFS 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L588
        ldfd f1, [r2]
        adr r2, L589
        ldfd f2, [r2]
        sufs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C312_end
        .align 2
L588:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L589:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C312_end:
        @ 313: SUFSP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L590
        ldfd f1, [r2]
        adr r2, L591
        ldfd f2, [r2]
        sufsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C313_end
        .align 2
L590:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L591:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C313_end:
        @ 314: SUFSM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L592
        ldfd f1, [r2]
        adr r2, L593
        ldfd f2, [r2]
        sufsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C314_end
        .align 2
L592:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L593:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C314_end:
        @ 315: SUFSZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L594
        ldfd f1, [r2]
        adr r2, L595
        ldfd f2, [r2]
        sufsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C315_end
        .align 2
L594:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L595:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C315_end:
        @ 316: SUFD 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L596
        ldfd f1, [r2]
        adr r2, L597
        ldfd f2, [r2]
        sufd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C316_end
        .align 2
L596:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L597:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C316_end:
        @ 317: SUFDP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L598
        ldfd f1, [r2]
        adr r2, L599
        ldfd f2, [r2]
        sufdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C317_end
        .align 2
L598:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L599:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C317_end:
        @ 318: SUFDM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L600
        ldfd f1, [r2]
        adr r2, L601
        ldfd f2, [r2]
        sufdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C318_end
        .align 2
L600:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L601:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C318_end:
        @ 319: SUFDZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L602
        ldfd f1, [r2]
        adr r2, L603
        ldfd f2, [r2]
        sufdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C319_end
        .align 2
L602:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L603:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C319_end:
        @ 320: SUFE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L604
        ldfd f1, [r2]
        adr r2, L605
        ldfd f2, [r2]
        sufe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C320_end
        .align 2
L604:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L605:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C320_end:
        @ 321: SUFEP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L606
        ldfd f1, [r2]
        adr r2, L607
        ldfd f2, [r2]
        sufep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C321_end
        .align 2
L606:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L607:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C321_end:
        @ 322: SUFEM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L608
        ldfd f1, [r2]
        adr r2, L609
        ldfd f2, [r2]
        sufem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C322_end
        .align 2
L608:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L609:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C322_end:
        @ 323: SUFEZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L610
        ldfd f1, [r2]
        adr r2, L611
        ldfd f2, [r2]
        sufez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C323_end
        .align 2
L610:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L611:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C323_end:
        @ 324: RSFS 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L612
        ldfd f1, [r2]
        adr r2, L613
        ldfd f2, [r2]
        rsfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C324_end
        .align 2
L612:
        .word 0x3FF19999, 0x9999999A
        .align 2
L613:
        .word 0x400D9999, 0x9999999A
        .ltorg
C324_end:
        @ 325: RSFSP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L614
        ldfd f1, [r2]
        adr r2, L615
        ldfd f2, [r2]
        rsfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C325_end
        .align 2
L614:
        .word 0x3FF19999, 0x9999999A
        .align 2
L615:
        .word 0x400D9999, 0x9999999A
        .ltorg
C325_end:
        @ 326: RSFSM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L616
        ldfd f1, [r2]
        adr r2, L617
        ldfd f2, [r2]
        rsfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C326_end
        .align 2
L616:
        .word 0x3FF19999, 0x9999999A
        .align 2
L617:
        .word 0x400D9999, 0x9999999A
        .ltorg
C326_end:
        @ 327: RSFSZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L618
        ldfd f1, [r2]
        adr r2, L619
        ldfd f2, [r2]
        rsfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C327_end
        .align 2
L618:
        .word 0x3FF19999, 0x9999999A
        .align 2
L619:
        .word 0x400D9999, 0x9999999A
        .ltorg
C327_end:
        @ 328: RSFD 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L620
        ldfd f1, [r2]
        adr r2, L621
        ldfd f2, [r2]
        rsfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C328_end
        .align 2
L620:
        .word 0x3FF19999, 0x9999999A
        .align 2
L621:
        .word 0x400D9999, 0x9999999A
        .ltorg
C328_end:
        @ 329: RSFDP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L622
        ldfd f1, [r2]
        adr r2, L623
        ldfd f2, [r2]
        rsfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C329_end
        .align 2
L622:
        .word 0x3FF19999, 0x9999999A
        .align 2
L623:
        .word 0x400D9999, 0x9999999A
        .ltorg
C329_end:
        @ 330: RSFDM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L624
        ldfd f1, [r2]
        adr r2, L625
        ldfd f2, [r2]
        rsfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C330_end
        .align 2
L624:
        .word 0x3FF19999, 0x9999999A
        .align 2
L625:
        .word 0x400D9999, 0x9999999A
        .ltorg
C330_end:
        @ 331: RSFDZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L626
        ldfd f1, [r2]
        adr r2, L627
        ldfd f2, [r2]
        rsfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C331_end
        .align 2
L626:
        .word 0x3FF19999, 0x9999999A
        .align 2
L627:
        .word 0x400D9999, 0x9999999A
        .ltorg
C331_end:
        @ 332: RSFE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L628
        ldfd f1, [r2]
        adr r2, L629
        ldfd f2, [r2]
        rsfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C332_end
        .align 2
L628:
        .word 0x3FF19999, 0x9999999A
        .align 2
L629:
        .word 0x400D9999, 0x9999999A
        .ltorg
C332_end:
        @ 333: RSFEP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L630
        ldfd f1, [r2]
        adr r2, L631
        ldfd f2, [r2]
        rsfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C333_end
        .align 2
L630:
        .word 0x3FF19999, 0x9999999A
        .align 2
L631:
        .word 0x400D9999, 0x9999999A
        .ltorg
C333_end:
        @ 334: RSFEM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L632
        ldfd f1, [r2]
        adr r2, L633
        ldfd f2, [r2]
        rsfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C334_end
        .align 2
L632:
        .word 0x3FF19999, 0x9999999A
        .align 2
L633:
        .word 0x400D9999, 0x9999999A
        .ltorg
C334_end:
        @ 335: RSFEZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L634
        ldfd f1, [r2]
        adr r2, L635
        ldfd f2, [r2]
        rsfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C335_end
        .align 2
L634:
        .word 0x3FF19999, 0x9999999A
        .align 2
L635:
        .word 0x400D9999, 0x9999999A
        .ltorg
C335_end:
        @ 336: RSFS 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L636
        ldfs f1, [r2]
        adr r2, L637
        ldfs f2, [r2]
        rsfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C336_end
        .align 2
L636:
        .word 0x3FA00000
        .align 2
L637:
        .word 0x3DCCCCCD
        .ltorg
C336_end:
        @ 337: RSFSP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L638
        ldfs f1, [r2]
        adr r2, L639
        ldfs f2, [r2]
        rsfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C337_end
        .align 2
L638:
        .word 0x3FA00000
        .align 2
L639:
        .word 0x3DCCCCCD
        .ltorg
C337_end:
        @ 338: RSFSM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L640
        ldfs f1, [r2]
        adr r2, L641
        ldfs f2, [r2]
        rsfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C338_end
        .align 2
L640:
        .word 0x3FA00000
        .align 2
L641:
        .word 0x3DCCCCCD
        .ltorg
C338_end:
        @ 339: RSFSZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L642
        ldfs f1, [r2]
        adr r2, L643
        ldfs f2, [r2]
        rsfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C339_end
        .align 2
L642:
        .word 0x3FA00000
        .align 2
L643:
        .word 0x3DCCCCCD
        .ltorg
C339_end:
        @ 340: RSFD 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L644
        ldfs f1, [r2]
        adr r2, L645
        ldfs f2, [r2]
        rsfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C340_end
        .align 2
L644:
        .word 0x3FA00000
        .align 2
L645:
        .word 0x3DCCCCCD
        .ltorg
C340_end:
        @ 341: RSFDP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L646
        ldfs f1, [r2]
        adr r2, L647
        ldfs f2, [r2]
        rsfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C341_end
        .align 2
L646:
        .word 0x3FA00000
        .align 2
L647:
        .word 0x3DCCCCCD
        .ltorg
C341_end:
        @ 342: RSFDM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L648
        ldfs f1, [r2]
        adr r2, L649
        ldfs f2, [r2]
        rsfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C342_end
        .align 2
L648:
        .word 0x3FA00000
        .align 2
L649:
        .word 0x3DCCCCCD
        .ltorg
C342_end:
        @ 343: RSFDZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L650
        ldfs f1, [r2]
        adr r2, L651
        ldfs f2, [r2]
        rsfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C343_end
        .align 2
L650:
        .word 0x3FA00000
        .align 2
L651:
        .word 0x3DCCCCCD
        .ltorg
C343_end:
        @ 344: RSFE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L652
        ldfs f1, [r2]
        adr r2, L653
        ldfs f2, [r2]
        rsfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C344_end
        .align 2
L652:
        .word 0x3FA00000
        .align 2
L653:
        .word 0x3DCCCCCD
        .ltorg
C344_end:
        @ 345: RSFEP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L654
        ldfs f1, [r2]
        adr r2, L655
        ldfs f2, [r2]
        rsfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C345_end
        .align 2
L654:
        .word 0x3FA00000
        .align 2
L655:
        .word 0x3DCCCCCD
        .ltorg
C345_end:
        @ 346: RSFEM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L656
        ldfs f1, [r2]
        adr r2, L657
        ldfs f2, [r2]
        rsfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C346_end
        .align 2
L656:
        .word 0x3FA00000
        .align 2
L657:
        .word 0x3DCCCCCD
        .ltorg
C346_end:
        @ 347: RSFEZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L658
        ldfs f1, [r2]
        adr r2, L659
        ldfs f2, [r2]
        rsfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C347_end
        .align 2
L658:
        .word 0x3FA00000
        .align 2
L659:
        .word 0x3DCCCCCD
        .ltorg
C347_end:
        @ 348: RSFS -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L660
        ldfd f1, [r2]
        adr r2, L661
        ldfd f2, [r2]
        rsfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C348_end
        .align 2
L660:
        .word 0xC0180000, 0x00000000
        .align 2
L661:
        .word 0x3FD80000, 0x00000000
        .ltorg
C348_end:
        @ 349: RSFSP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L662
        ldfd f1, [r2]
        adr r2, L663
        ldfd f2, [r2]
        rsfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C349_end
        .align 2
L662:
        .word 0xC0180000, 0x00000000
        .align 2
L663:
        .word 0x3FD80000, 0x00000000
        .ltorg
C349_end:
        @ 350: RSFSM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L664
        ldfd f1, [r2]
        adr r2, L665
        ldfd f2, [r2]
        rsfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C350_end
        .align 2
L664:
        .word 0xC0180000, 0x00000000
        .align 2
L665:
        .word 0x3FD80000, 0x00000000
        .ltorg
C350_end:
        @ 351: RSFSZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L666
        ldfd f1, [r2]
        adr r2, L667
        ldfd f2, [r2]
        rsfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C351_end
        .align 2
L666:
        .word 0xC0180000, 0x00000000
        .align 2
L667:
        .word 0x3FD80000, 0x00000000
        .ltorg
C351_end:
        @ 352: RSFD -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L668
        ldfd f1, [r2]
        adr r2, L669
        ldfd f2, [r2]
        rsfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C352_end
        .align 2
L668:
        .word 0xC0180000, 0x00000000
        .align 2
L669:
        .word 0x3FD80000, 0x00000000
        .ltorg
C352_end:
        @ 353: RSFDP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L670
        ldfd f1, [r2]
        adr r2, L671
        ldfd f2, [r2]
        rsfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C353_end
        .align 2
L670:
        .word 0xC0180000, 0x00000000
        .align 2
L671:
        .word 0x3FD80000, 0x00000000
        .ltorg
C353_end:
        @ 354: RSFDM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L672
        ldfd f1, [r2]
        adr r2, L673
        ldfd f2, [r2]
        rsfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C354_end
        .align 2
L672:
        .word 0xC0180000, 0x00000000
        .align 2
L673:
        .word 0x3FD80000, 0x00000000
        .ltorg
C354_end:
        @ 355: RSFDZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L674
        ldfd f1, [r2]
        adr r2, L675
        ldfd f2, [r2]
        rsfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C355_end
        .align 2
L674:
        .word 0xC0180000, 0x00000000
        .align 2
L675:
        .word 0x3FD80000, 0x00000000
        .ltorg
C355_end:
        @ 356: RSFE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L676
        ldfd f1, [r2]
        adr r2, L677
        ldfd f2, [r2]
        rsfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C356_end
        .align 2
L676:
        .word 0xC0180000, 0x00000000
        .align 2
L677:
        .word 0x3FD80000, 0x00000000
        .ltorg
C356_end:
        @ 357: RSFEP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L678
        ldfd f1, [r2]
        adr r2, L679
        ldfd f2, [r2]
        rsfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C357_end
        .align 2
L678:
        .word 0xC0180000, 0x00000000
        .align 2
L679:
        .word 0x3FD80000, 0x00000000
        .ltorg
C357_end:
        @ 358: RSFEM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L680
        ldfd f1, [r2]
        adr r2, L681
        ldfd f2, [r2]
        rsfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C358_end
        .align 2
L680:
        .word 0xC0180000, 0x00000000
        .align 2
L681:
        .word 0x3FD80000, 0x00000000
        .ltorg
C358_end:
        @ 359: RSFEZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L682
        ldfd f1, [r2]
        adr r2, L683
        ldfd f2, [r2]
        rsfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C359_end
        .align 2
L682:
        .word 0xC0180000, 0x00000000
        .align 2
L683:
        .word 0x3FD80000, 0x00000000
        .ltorg
C359_end:
        @ 360: RSFS extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L684
        ldfe f1, [r2]
        adr r2, L685
        ldfd f2, [r2]
        rsfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C360_end
        .align 2
L684:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L685:
        .word 0x400D9999, 0x9999999A
        .ltorg
C360_end:
        @ 361: RSFSP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L686
        ldfe f1, [r2]
        adr r2, L687
        ldfd f2, [r2]
        rsfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C361_end
        .align 2
L686:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L687:
        .word 0x400D9999, 0x9999999A
        .ltorg
C361_end:
        @ 362: RSFSM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L688
        ldfe f1, [r2]
        adr r2, L689
        ldfd f2, [r2]
        rsfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C362_end
        .align 2
L688:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L689:
        .word 0x400D9999, 0x9999999A
        .ltorg
C362_end:
        @ 363: RSFSZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L690
        ldfe f1, [r2]
        adr r2, L691
        ldfd f2, [r2]
        rsfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C363_end
        .align 2
L690:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L691:
        .word 0x400D9999, 0x9999999A
        .ltorg
C363_end:
        @ 364: RSFD extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L692
        ldfe f1, [r2]
        adr r2, L693
        ldfd f2, [r2]
        rsfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C364_end
        .align 2
L692:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L693:
        .word 0x400D9999, 0x9999999A
        .ltorg
C364_end:
        @ 365: RSFDP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L694
        ldfe f1, [r2]
        adr r2, L695
        ldfd f2, [r2]
        rsfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C365_end
        .align 2
L694:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L695:
        .word 0x400D9999, 0x9999999A
        .ltorg
C365_end:
        @ 366: RSFDM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L696
        ldfe f1, [r2]
        adr r2, L697
        ldfd f2, [r2]
        rsfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C366_end
        .align 2
L696:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L697:
        .word 0x400D9999, 0x9999999A
        .ltorg
C366_end:
        @ 367: RSFDZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L698
        ldfe f1, [r2]
        adr r2, L699
        ldfd f2, [r2]
        rsfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C367_end
        .align 2
L698:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L699:
        .word 0x400D9999, 0x9999999A
        .ltorg
C367_end:
        @ 368: RSFE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L700
        ldfe f1, [r2]
        adr r2, L701
        ldfd f2, [r2]
        rsfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C368_end
        .align 2
L700:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L701:
        .word 0x400D9999, 0x9999999A
        .ltorg
C368_end:
        @ 369: RSFEP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L702
        ldfe f1, [r2]
        adr r2, L703
        ldfd f2, [r2]
        rsfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C369_end
        .align 2
L702:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L703:
        .word 0x400D9999, 0x9999999A
        .ltorg
C369_end:
        @ 370: RSFEM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L704
        ldfe f1, [r2]
        adr r2, L705
        ldfd f2, [r2]
        rsfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C370_end
        .align 2
L704:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L705:
        .word 0x400D9999, 0x9999999A
        .ltorg
C370_end:
        @ 371: RSFEZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L706
        ldfe f1, [r2]
        adr r2, L707
        ldfd f2, [r2]
        rsfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C371_end
        .align 2
L706:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L707:
        .word 0x400D9999, 0x9999999A
        .ltorg
C371_end:
        @ 372: RSFS infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L708
        ldfd f1, [r2]
        adr r2, L709
        ldfd f2, [r2]
        rsfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C372_end
        .align 2
L708:
        .word 0x7FF00000, 0x00000000
        .align 2
L709:
        .word 0x40000000, 0x00000000
        .ltorg
C372_end:
        @ 373: RSFSP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L710
        ldfd f1, [r2]
        adr r2, L711
        ldfd f2, [r2]
        rsfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C373_end
        .align 2
L710:
        .word 0x7FF00000, 0x00000000
        .align 2
L711:
        .word 0x40000000, 0x00000000
        .ltorg
C373_end:
        @ 374: RSFSM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L712
        ldfd f1, [r2]
        adr r2, L713
        ldfd f2, [r2]
        rsfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C374_end
        .align 2
L712:
        .word 0x7FF00000, 0x00000000
        .align 2
L713:
        .word 0x40000000, 0x00000000
        .ltorg
C374_end:
        @ 375: RSFSZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L714
        ldfd f1, [r2]
        adr r2, L715
        ldfd f2, [r2]
        rsfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C375_end
        .align 2
L714:
        .word 0x7FF00000, 0x00000000
        .align 2
L715:
        .word 0x40000000, 0x00000000
        .ltorg
C375_end:
        @ 376: RSFD infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L716
        ldfd f1, [r2]
        adr r2, L717
        ldfd f2, [r2]
        rsfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C376_end
        .align 2
L716:
        .word 0x7FF00000, 0x00000000
        .align 2
L717:
        .word 0x40000000, 0x00000000
        .ltorg
C376_end:
        @ 377: RSFDP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L718
        ldfd f1, [r2]
        adr r2, L719
        ldfd f2, [r2]
        rsfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C377_end
        .align 2
L718:
        .word 0x7FF00000, 0x00000000
        .align 2
L719:
        .word 0x40000000, 0x00000000
        .ltorg
C377_end:
        @ 378: RSFDM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L720
        ldfd f1, [r2]
        adr r2, L721
        ldfd f2, [r2]
        rsfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C378_end
        .align 2
L720:
        .word 0x7FF00000, 0x00000000
        .align 2
L721:
        .word 0x40000000, 0x00000000
        .ltorg
C378_end:
        @ 379: RSFDZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L722
        ldfd f1, [r2]
        adr r2, L723
        ldfd f2, [r2]
        rsfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C379_end
        .align 2
L722:
        .word 0x7FF00000, 0x00000000
        .align 2
L723:
        .word 0x40000000, 0x00000000
        .ltorg
C379_end:
        @ 380: RSFE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L724
        ldfd f1, [r2]
        adr r2, L725
        ldfd f2, [r2]
        rsfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C380_end
        .align 2
L724:
        .word 0x7FF00000, 0x00000000
        .align 2
L725:
        .word 0x40000000, 0x00000000
        .ltorg
C380_end:
        @ 381: RSFEP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L726
        ldfd f1, [r2]
        adr r2, L727
        ldfd f2, [r2]
        rsfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C381_end
        .align 2
L726:
        .word 0x7FF00000, 0x00000000
        .align 2
L727:
        .word 0x40000000, 0x00000000
        .ltorg
C381_end:
        @ 382: RSFEM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L728
        ldfd f1, [r2]
        adr r2, L729
        ldfd f2, [r2]
        rsfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C382_end
        .align 2
L728:
        .word 0x7FF00000, 0x00000000
        .align 2
L729:
        .word 0x40000000, 0x00000000
        .ltorg
C382_end:
        @ 383: RSFEZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L730
        ldfd f1, [r2]
        adr r2, L731
        ldfd f2, [r2]
        rsfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C383_end
        .align 2
L730:
        .word 0x7FF00000, 0x00000000
        .align 2
L731:
        .word 0x40000000, 0x00000000
        .ltorg
C383_end:
        @ 384: RSFS quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L732
        ldfd f1, [r2]
        adr r2, L733
        ldfd f2, [r2]
        rsfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C384_end
        .align 2
L732:
        .word 0x7FF80000, 0x00000001
        .align 2
L733:
        .word 0x40000000, 0x00000000
        .ltorg
C384_end:
        @ 385: RSFSP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L734
        ldfd f1, [r2]
        adr r2, L735
        ldfd f2, [r2]
        rsfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C385_end
        .align 2
L734:
        .word 0x7FF80000, 0x00000001
        .align 2
L735:
        .word 0x40000000, 0x00000000
        .ltorg
C385_end:
        @ 386: RSFSM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L736
        ldfd f1, [r2]
        adr r2, L737
        ldfd f2, [r2]
        rsfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C386_end
        .align 2
L736:
        .word 0x7FF80000, 0x00000001
        .align 2
L737:
        .word 0x40000000, 0x00000000
        .ltorg
C386_end:
        @ 387: RSFSZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L738
        ldfd f1, [r2]
        adr r2, L739
        ldfd f2, [r2]
        rsfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C387_end
        .align 2
L738:
        .word 0x7FF80000, 0x00000001
        .align 2
L739:
        .word 0x40000000, 0x00000000
        .ltorg
C387_end:
        @ 388: RSFD quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L740
        ldfd f1, [r2]
        adr r2, L741
        ldfd f2, [r2]
        rsfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C388_end
        .align 2
L740:
        .word 0x7FF80000, 0x00000001
        .align 2
L741:
        .word 0x40000000, 0x00000000
        .ltorg
C388_end:
        @ 389: RSFDP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L742
        ldfd f1, [r2]
        adr r2, L743
        ldfd f2, [r2]
        rsfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C389_end
        .align 2
L742:
        .word 0x7FF80000, 0x00000001
        .align 2
L743:
        .word 0x40000000, 0x00000000
        .ltorg
C389_end:
        @ 390: RSFDM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L744
        ldfd f1, [r2]
        adr r2, L745
        ldfd f2, [r2]
        rsfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C390_end
        .align 2
L744:
        .word 0x7FF80000, 0x00000001
        .align 2
L745:
        .word 0x40000000, 0x00000000
        .ltorg
C390_end:
        @ 391: RSFDZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L746
        ldfd f1, [r2]
        adr r2, L747
        ldfd f2, [r2]
        rsfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C391_end
        .align 2
L746:
        .word 0x7FF80000, 0x00000001
        .align 2
L747:
        .word 0x40000000, 0x00000000
        .ltorg
C391_end:
        @ 392: RSFE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L748
        ldfd f1, [r2]
        adr r2, L749
        ldfd f2, [r2]
        rsfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C392_end
        .align 2
L748:
        .word 0x7FF80000, 0x00000001
        .align 2
L749:
        .word 0x40000000, 0x00000000
        .ltorg
C392_end:
        @ 393: RSFEP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L750
        ldfd f1, [r2]
        adr r2, L751
        ldfd f2, [r2]
        rsfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C393_end
        .align 2
L750:
        .word 0x7FF80000, 0x00000001
        .align 2
L751:
        .word 0x40000000, 0x00000000
        .ltorg
C393_end:
        @ 394: RSFEM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L752
        ldfd f1, [r2]
        adr r2, L753
        ldfd f2, [r2]
        rsfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C394_end
        .align 2
L752:
        .word 0x7FF80000, 0x00000001
        .align 2
L753:
        .word 0x40000000, 0x00000000
        .ltorg
C394_end:
        @ 395: RSFEZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L754
        ldfd f1, [r2]
        adr r2, L755
        ldfd f2, [r2]
        rsfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C395_end
        .align 2
L754:
        .word 0x7FF80000, 0x00000001
        .align 2
L755:
        .word 0x40000000, 0x00000000
        .ltorg
C395_end:
        @ 396: RSFS denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L756
        ldfd f1, [r2]
        adr r2, L757
        ldfd f2, [r2]
        rsfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C396_end
        .align 2
L756:
        .word 0x00000000, 0x00000003
        .align 2
L757:
        .word 0x40000000, 0x00000000
        .ltorg
C396_end:
        @ 397: RSFSP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L758
        ldfd f1, [r2]
        adr r2, L759
        ldfd f2, [r2]
        rsfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C397_end
        .align 2
L758:
        .word 0x00000000, 0x00000003
        .align 2
L759:
        .word 0x40000000, 0x00000000
        .ltorg
C397_end:
        @ 398: RSFSM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L760
        ldfd f1, [r2]
        adr r2, L761
        ldfd f2, [r2]
        rsfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C398_end
        .align 2
L760:
        .word 0x00000000, 0x00000003
        .align 2
L761:
        .word 0x40000000, 0x00000000
        .ltorg
C398_end:
        @ 399: RSFSZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L762
        ldfd f1, [r2]
        adr r2, L763
        ldfd f2, [r2]
        rsfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C399_end
        .align 2
L762:
        .word 0x00000000, 0x00000003
        .align 2
L763:
        .word 0x40000000, 0x00000000
        .ltorg
C399_end:
        @ 400: RSFD denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L764
        ldfd f1, [r2]
        adr r2, L765
        ldfd f2, [r2]
        rsfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C400_end
        .align 2
L764:
        .word 0x00000000, 0x00000003
        .align 2
L765:
        .word 0x40000000, 0x00000000
        .ltorg
C400_end:
        @ 401: RSFDP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L766
        ldfd f1, [r2]
        adr r2, L767
        ldfd f2, [r2]
        rsfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C401_end
        .align 2
L766:
        .word 0x00000000, 0x00000003
        .align 2
L767:
        .word 0x40000000, 0x00000000
        .ltorg
C401_end:
        @ 402: RSFDM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L768
        ldfd f1, [r2]
        adr r2, L769
        ldfd f2, [r2]
        rsfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C402_end
        .align 2
L768:
        .word 0x00000000, 0x00000003
        .align 2
L769:
        .word 0x40000000, 0x00000000
        .ltorg
C402_end:
        @ 403: RSFDZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L770
        ldfd f1, [r2]
        adr r2, L771
        ldfd f2, [r2]
        rsfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C403_end
        .align 2
L770:
        .word 0x00000000, 0x00000003
        .align 2
L771:
        .word 0x40000000, 0x00000000
        .ltorg
C403_end:
        @ 404: RSFE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L772
        ldfd f1, [r2]
        adr r2, L773
        ldfd f2, [r2]
        rsfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C404_end
        .align 2
L772:
        .word 0x00000000, 0x00000003
        .align 2
L773:
        .word 0x40000000, 0x00000000
        .ltorg
C404_end:
        @ 405: RSFEP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L774
        ldfd f1, [r2]
        adr r2, L775
        ldfd f2, [r2]
        rsfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C405_end
        .align 2
L774:
        .word 0x00000000, 0x00000003
        .align 2
L775:
        .word 0x40000000, 0x00000000
        .ltorg
C405_end:
        @ 406: RSFEM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L776
        ldfd f1, [r2]
        adr r2, L777
        ldfd f2, [r2]
        rsfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C406_end
        .align 2
L776:
        .word 0x00000000, 0x00000003
        .align 2
L777:
        .word 0x40000000, 0x00000000
        .ltorg
C406_end:
        @ 407: RSFEZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L778
        ldfd f1, [r2]
        adr r2, L779
        ldfd f2, [r2]
        rsfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C407_end
        .align 2
L778:
        .word 0x00000000, 0x00000003
        .align 2
L779:
        .word 0x40000000, 0x00000000
        .ltorg
C407_end:
        @ 408: RSFS 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L780
        ldfd f1, [r2]
        mvfd f2, #0
        rsfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C408_end
        .align 2
L780:
        .word 0x3FF00000, 0x00000000
        .ltorg
C408_end:
        @ 409: RSFSP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L781
        ldfd f1, [r2]
        mvfd f2, #0
        rsfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C409_end
        .align 2
L781:
        .word 0x3FF00000, 0x00000000
        .ltorg
C409_end:
        @ 410: RSFSM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L782
        ldfd f1, [r2]
        mvfd f2, #0
        rsfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C410_end
        .align 2
L782:
        .word 0x3FF00000, 0x00000000
        .ltorg
C410_end:
        @ 411: RSFSZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L783
        ldfd f1, [r2]
        mvfd f2, #0
        rsfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C411_end
        .align 2
L783:
        .word 0x3FF00000, 0x00000000
        .ltorg
C411_end:
        @ 412: RSFD 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L784
        ldfd f1, [r2]
        mvfd f2, #0
        rsfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C412_end
        .align 2
L784:
        .word 0x3FF00000, 0x00000000
        .ltorg
C412_end:
        @ 413: RSFDP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L785
        ldfd f1, [r2]
        mvfd f2, #0
        rsfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C413_end
        .align 2
L785:
        .word 0x3FF00000, 0x00000000
        .ltorg
C413_end:
        @ 414: RSFDM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L786
        ldfd f1, [r2]
        mvfd f2, #0
        rsfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C414_end
        .align 2
L786:
        .word 0x3FF00000, 0x00000000
        .ltorg
C414_end:
        @ 415: RSFDZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L787
        ldfd f1, [r2]
        mvfd f2, #0
        rsfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C415_end
        .align 2
L787:
        .word 0x3FF00000, 0x00000000
        .ltorg
C415_end:
        @ 416: RSFE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L788
        ldfd f1, [r2]
        mvfd f2, #0
        rsfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C416_end
        .align 2
L788:
        .word 0x3FF00000, 0x00000000
        .ltorg
C416_end:
        @ 417: RSFEP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L789
        ldfd f1, [r2]
        mvfd f2, #0
        rsfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C417_end
        .align 2
L789:
        .word 0x3FF00000, 0x00000000
        .ltorg
C417_end:
        @ 418: RSFEM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L790
        ldfd f1, [r2]
        mvfd f2, #0
        rsfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C418_end
        .align 2
L790:
        .word 0x3FF00000, 0x00000000
        .ltorg
C418_end:
        @ 419: RSFEZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L791
        ldfd f1, [r2]
        mvfd f2, #0
        rsfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C419_end
        .align 2
L791:
        .word 0x3FF00000, 0x00000000
        .ltorg
C419_end:
        @ 420: RSFS 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L792
        ldfd f1, [r2]
        adr r2, L793
        ldfd f2, [r2]
        rsfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C420_end
        .align 2
L792:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L793:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C420_end:
        @ 421: RSFSP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L794
        ldfd f1, [r2]
        adr r2, L795
        ldfd f2, [r2]
        rsfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C421_end
        .align 2
L794:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L795:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C421_end:
        @ 422: RSFSM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L796
        ldfd f1, [r2]
        adr r2, L797
        ldfd f2, [r2]
        rsfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C422_end
        .align 2
L796:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L797:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C422_end:
        @ 423: RSFSZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L798
        ldfd f1, [r2]
        adr r2, L799
        ldfd f2, [r2]
        rsfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C423_end
        .align 2
L798:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L799:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C423_end:
        @ 424: RSFD 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L800
        ldfd f1, [r2]
        adr r2, L801
        ldfd f2, [r2]
        rsfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C424_end
        .align 2
L800:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L801:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C424_end:
        @ 425: RSFDP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L802
        ldfd f1, [r2]
        adr r2, L803
        ldfd f2, [r2]
        rsfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C425_end
        .align 2
L802:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L803:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C425_end:
        @ 426: RSFDM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L804
        ldfd f1, [r2]
        adr r2, L805
        ldfd f2, [r2]
        rsfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C426_end
        .align 2
L804:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L805:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C426_end:
        @ 427: RSFDZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L806
        ldfd f1, [r2]
        adr r2, L807
        ldfd f2, [r2]
        rsfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C427_end
        .align 2
L806:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L807:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C427_end:
        @ 428: RSFE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L808
        ldfd f1, [r2]
        adr r2, L809
        ldfd f2, [r2]
        rsfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C428_end
        .align 2
L808:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L809:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C428_end:
        @ 429: RSFEP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L810
        ldfd f1, [r2]
        adr r2, L811
        ldfd f2, [r2]
        rsfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C429_end
        .align 2
L810:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L811:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C429_end:
        @ 430: RSFEM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L812
        ldfd f1, [r2]
        adr r2, L813
        ldfd f2, [r2]
        rsfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C430_end
        .align 2
L812:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L813:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C430_end:
        @ 431: RSFEZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L814
        ldfd f1, [r2]
        adr r2, L815
        ldfd f2, [r2]
        rsfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C431_end
        .align 2
L814:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L815:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C431_end:
        @ 432: DVFS 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L816
        ldfd f1, [r2]
        adr r2, L817
        ldfd f2, [r2]
        dvfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C432_end
        .align 2
L816:
        .word 0x3FF19999, 0x9999999A
        .align 2
L817:
        .word 0x400D9999, 0x9999999A
        .ltorg
C432_end:
        @ 433: DVFSP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L818
        ldfd f1, [r2]
        adr r2, L819
        ldfd f2, [r2]
        dvfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C433_end
        .align 2
L818:
        .word 0x3FF19999, 0x9999999A
        .align 2
L819:
        .word 0x400D9999, 0x9999999A
        .ltorg
C433_end:
        @ 434: DVFSM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L820
        ldfd f1, [r2]
        adr r2, L821
        ldfd f2, [r2]
        dvfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C434_end
        .align 2
L820:
        .word 0x3FF19999, 0x9999999A
        .align 2
L821:
        .word 0x400D9999, 0x9999999A
        .ltorg
C434_end:
        @ 435: DVFSZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L822
        ldfd f1, [r2]
        adr r2, L823
        ldfd f2, [r2]
        dvfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C435_end
        .align 2
L822:
        .word 0x3FF19999, 0x9999999A
        .align 2
L823:
        .word 0x400D9999, 0x9999999A
        .ltorg
C435_end:
        @ 436: DVFD 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L824
        ldfd f1, [r2]
        adr r2, L825
        ldfd f2, [r2]
        dvfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C436_end
        .align 2
L824:
        .word 0x3FF19999, 0x9999999A
        .align 2
L825:
        .word 0x400D9999, 0x9999999A
        .ltorg
C436_end:
        @ 437: DVFDP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L826
        ldfd f1, [r2]
        adr r2, L827
        ldfd f2, [r2]
        dvfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C437_end
        .align 2
L826:
        .word 0x3FF19999, 0x9999999A
        .align 2
L827:
        .word 0x400D9999, 0x9999999A
        .ltorg
C437_end:
        @ 438: DVFDM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L828
        ldfd f1, [r2]
        adr r2, L829
        ldfd f2, [r2]
        dvfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C438_end
        .align 2
L828:
        .word 0x3FF19999, 0x9999999A
        .align 2
L829:
        .word 0x400D9999, 0x9999999A
        .ltorg
C438_end:
        @ 439: DVFDZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L830
        ldfd f1, [r2]
        adr r2, L831
        ldfd f2, [r2]
        dvfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C439_end
        .align 2
L830:
        .word 0x3FF19999, 0x9999999A
        .align 2
L831:
        .word 0x400D9999, 0x9999999A
        .ltorg
C439_end:
        @ 440: DVFE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L832
        ldfd f1, [r2]
        adr r2, L833
        ldfd f2, [r2]
        dvfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C440_end
        .align 2
L832:
        .word 0x3FF19999, 0x9999999A
        .align 2
L833:
        .word 0x400D9999, 0x9999999A
        .ltorg
C440_end:
        @ 441: DVFEP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L834
        ldfd f1, [r2]
        adr r2, L835
        ldfd f2, [r2]
        dvfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C441_end
        .align 2
L834:
        .word 0x3FF19999, 0x9999999A
        .align 2
L835:
        .word 0x400D9999, 0x9999999A
        .ltorg
C441_end:
        @ 442: DVFEM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L836
        ldfd f1, [r2]
        adr r2, L837
        ldfd f2, [r2]
        dvfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C442_end
        .align 2
L836:
        .word 0x3FF19999, 0x9999999A
        .align 2
L837:
        .word 0x400D9999, 0x9999999A
        .ltorg
C442_end:
        @ 443: DVFEZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L838
        ldfd f1, [r2]
        adr r2, L839
        ldfd f2, [r2]
        dvfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C443_end
        .align 2
L838:
        .word 0x3FF19999, 0x9999999A
        .align 2
L839:
        .word 0x400D9999, 0x9999999A
        .ltorg
C443_end:
        @ 444: DVFS 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L840
        ldfs f1, [r2]
        adr r2, L841
        ldfs f2, [r2]
        dvfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C444_end
        .align 2
L840:
        .word 0x3FA00000
        .align 2
L841:
        .word 0x3DCCCCCD
        .ltorg
C444_end:
        @ 445: DVFSP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L842
        ldfs f1, [r2]
        adr r2, L843
        ldfs f2, [r2]
        dvfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C445_end
        .align 2
L842:
        .word 0x3FA00000
        .align 2
L843:
        .word 0x3DCCCCCD
        .ltorg
C445_end:
        @ 446: DVFSM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L844
        ldfs f1, [r2]
        adr r2, L845
        ldfs f2, [r2]
        dvfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C446_end
        .align 2
L844:
        .word 0x3FA00000
        .align 2
L845:
        .word 0x3DCCCCCD
        .ltorg
C446_end:
        @ 447: DVFSZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L846
        ldfs f1, [r2]
        adr r2, L847
        ldfs f2, [r2]
        dvfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C447_end
        .align 2
L846:
        .word 0x3FA00000
        .align 2
L847:
        .word 0x3DCCCCCD
        .ltorg
C447_end:
        @ 448: DVFD 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L848
        ldfs f1, [r2]
        adr r2, L849
        ldfs f2, [r2]
        dvfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C448_end
        .align 2
L848:
        .word 0x3FA00000
        .align 2
L849:
        .word 0x3DCCCCCD
        .ltorg
C448_end:
        @ 449: DVFDP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L850
        ldfs f1, [r2]
        adr r2, L851
        ldfs f2, [r2]
        dvfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C449_end
        .align 2
L850:
        .word 0x3FA00000
        .align 2
L851:
        .word 0x3DCCCCCD
        .ltorg
C449_end:
        @ 450: DVFDM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L852
        ldfs f1, [r2]
        adr r2, L853
        ldfs f2, [r2]
        dvfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C450_end
        .align 2
L852:
        .word 0x3FA00000
        .align 2
L853:
        .word 0x3DCCCCCD
        .ltorg
C450_end:
        @ 451: DVFDZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L854
        ldfs f1, [r2]
        adr r2, L855
        ldfs f2, [r2]
        dvfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C451_end
        .align 2
L854:
        .word 0x3FA00000
        .align 2
L855:
        .word 0x3DCCCCCD
        .ltorg
C451_end:
        @ 452: DVFE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L856
        ldfs f1, [r2]
        adr r2, L857
        ldfs f2, [r2]
        dvfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C452_end
        .align 2
L856:
        .word 0x3FA00000
        .align 2
L857:
        .word 0x3DCCCCCD
        .ltorg
C452_end:
        @ 453: DVFEP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L858
        ldfs f1, [r2]
        adr r2, L859
        ldfs f2, [r2]
        dvfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C453_end
        .align 2
L858:
        .word 0x3FA00000
        .align 2
L859:
        .word 0x3DCCCCCD
        .ltorg
C453_end:
        @ 454: DVFEM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L860
        ldfs f1, [r2]
        adr r2, L861
        ldfs f2, [r2]
        dvfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C454_end
        .align 2
L860:
        .word 0x3FA00000
        .align 2
L861:
        .word 0x3DCCCCCD
        .ltorg
C454_end:
        @ 455: DVFEZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L862
        ldfs f1, [r2]
        adr r2, L863
        ldfs f2, [r2]
        dvfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C455_end
        .align 2
L862:
        .word 0x3FA00000
        .align 2
L863:
        .word 0x3DCCCCCD
        .ltorg
C455_end:
        @ 456: DVFS -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L864
        ldfd f1, [r2]
        adr r2, L865
        ldfd f2, [r2]
        dvfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C456_end
        .align 2
L864:
        .word 0xC0180000, 0x00000000
        .align 2
L865:
        .word 0x3FD80000, 0x00000000
        .ltorg
C456_end:
        @ 457: DVFSP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L866
        ldfd f1, [r2]
        adr r2, L867
        ldfd f2, [r2]
        dvfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C457_end
        .align 2
L866:
        .word 0xC0180000, 0x00000000
        .align 2
L867:
        .word 0x3FD80000, 0x00000000
        .ltorg
C457_end:
        @ 458: DVFSM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L868
        ldfd f1, [r2]
        adr r2, L869
        ldfd f2, [r2]
        dvfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C458_end
        .align 2
L868:
        .word 0xC0180000, 0x00000000
        .align 2
L869:
        .word 0x3FD80000, 0x00000000
        .ltorg
C458_end:
        @ 459: DVFSZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L870
        ldfd f1, [r2]
        adr r2, L871
        ldfd f2, [r2]
        dvfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C459_end
        .align 2
L870:
        .word 0xC0180000, 0x00000000
        .align 2
L871:
        .word 0x3FD80000, 0x00000000
        .ltorg
C459_end:
        @ 460: DVFD -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L872
        ldfd f1, [r2]
        adr r2, L873
        ldfd f2, [r2]
        dvfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C460_end
        .align 2
L872:
        .word 0xC0180000, 0x00000000
        .align 2
L873:
        .word 0x3FD80000, 0x00000000
        .ltorg
C460_end:
        @ 461: DVFDP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L874
        ldfd f1, [r2]
        adr r2, L875
        ldfd f2, [r2]
        dvfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C461_end
        .align 2
L874:
        .word 0xC0180000, 0x00000000
        .align 2
L875:
        .word 0x3FD80000, 0x00000000
        .ltorg
C461_end:
        @ 462: DVFDM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L876
        ldfd f1, [r2]
        adr r2, L877
        ldfd f2, [r2]
        dvfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C462_end
        .align 2
L876:
        .word 0xC0180000, 0x00000000
        .align 2
L877:
        .word 0x3FD80000, 0x00000000
        .ltorg
C462_end:
        @ 463: DVFDZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L878
        ldfd f1, [r2]
        adr r2, L879
        ldfd f2, [r2]
        dvfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C463_end
        .align 2
L878:
        .word 0xC0180000, 0x00000000
        .align 2
L879:
        .word 0x3FD80000, 0x00000000
        .ltorg
C463_end:
        @ 464: DVFE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L880
        ldfd f1, [r2]
        adr r2, L881
        ldfd f2, [r2]
        dvfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C464_end
        .align 2
L880:
        .word 0xC0180000, 0x00000000
        .align 2
L881:
        .word 0x3FD80000, 0x00000000
        .ltorg
C464_end:
        @ 465: DVFEP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L882
        ldfd f1, [r2]
        adr r2, L883
        ldfd f2, [r2]
        dvfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C465_end
        .align 2
L882:
        .word 0xC0180000, 0x00000000
        .align 2
L883:
        .word 0x3FD80000, 0x00000000
        .ltorg
C465_end:
        @ 466: DVFEM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L884
        ldfd f1, [r2]
        adr r2, L885
        ldfd f2, [r2]
        dvfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C466_end
        .align 2
L884:
        .word 0xC0180000, 0x00000000
        .align 2
L885:
        .word 0x3FD80000, 0x00000000
        .ltorg
C466_end:
        @ 467: DVFEZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L886
        ldfd f1, [r2]
        adr r2, L887
        ldfd f2, [r2]
        dvfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C467_end
        .align 2
L886:
        .word 0xC0180000, 0x00000000
        .align 2
L887:
        .word 0x3FD80000, 0x00000000
        .ltorg
C467_end:
        @ 468: DVFS extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L888
        ldfe f1, [r2]
        adr r2, L889
        ldfd f2, [r2]
        dvfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C468_end
        .align 2
L888:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L889:
        .word 0x400D9999, 0x9999999A
        .ltorg
C468_end:
        @ 469: DVFSP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L890
        ldfe f1, [r2]
        adr r2, L891
        ldfd f2, [r2]
        dvfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C469_end
        .align 2
L890:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L891:
        .word 0x400D9999, 0x9999999A
        .ltorg
C469_end:
        @ 470: DVFSM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L892
        ldfe f1, [r2]
        adr r2, L893
        ldfd f2, [r2]
        dvfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C470_end
        .align 2
L892:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L893:
        .word 0x400D9999, 0x9999999A
        .ltorg
C470_end:
        @ 471: DVFSZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L894
        ldfe f1, [r2]
        adr r2, L895
        ldfd f2, [r2]
        dvfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C471_end
        .align 2
L894:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L895:
        .word 0x400D9999, 0x9999999A
        .ltorg
C471_end:
        @ 472: DVFD extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L896
        ldfe f1, [r2]
        adr r2, L897
        ldfd f2, [r2]
        dvfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C472_end
        .align 2
L896:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L897:
        .word 0x400D9999, 0x9999999A
        .ltorg
C472_end:
        @ 473: DVFDP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L898
        ldfe f1, [r2]
        adr r2, L899
        ldfd f2, [r2]
        dvfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C473_end
        .align 2
L898:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L899:
        .word 0x400D9999, 0x9999999A
        .ltorg
C473_end:
        @ 474: DVFDM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L900
        ldfe f1, [r2]
        adr r2, L901
        ldfd f2, [r2]
        dvfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C474_end
        .align 2
L900:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L901:
        .word 0x400D9999, 0x9999999A
        .ltorg
C474_end:
        @ 475: DVFDZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L902
        ldfe f1, [r2]
        adr r2, L903
        ldfd f2, [r2]
        dvfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C475_end
        .align 2
L902:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L903:
        .word 0x400D9999, 0x9999999A
        .ltorg
C475_end:
        @ 476: DVFE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L904
        ldfe f1, [r2]
        adr r2, L905
        ldfd f2, [r2]
        dvfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C476_end
        .align 2
L904:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L905:
        .word 0x400D9999, 0x9999999A
        .ltorg
C476_end:
        @ 477: DVFEP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L906
        ldfe f1, [r2]
        adr r2, L907
        ldfd f2, [r2]
        dvfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C477_end
        .align 2
L906:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L907:
        .word 0x400D9999, 0x9999999A
        .ltorg
C477_end:
        @ 478: DVFEM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L908
        ldfe f1, [r2]
        adr r2, L909
        ldfd f2, [r2]
        dvfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C478_end
        .align 2
L908:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L909:
        .word 0x400D9999, 0x9999999A
        .ltorg
C478_end:
        @ 479: DVFEZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L910
        ldfe f1, [r2]
        adr r2, L911
        ldfd f2, [r2]
        dvfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C479_end
        .align 2
L910:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L911:
        .word 0x400D9999, 0x9999999A
        .ltorg
C479_end:
        @ 480: DVFS infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L912
        ldfd f1, [r2]
        adr r2, L913
        ldfd f2, [r2]
        dvfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C480_end
        .align 2
L912:
        .word 0x7FF00000, 0x00000000
        .align 2
L913:
        .word 0x40000000, 0x00000000
        .ltorg
C480_end:
        @ 481: DVFSP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L914
        ldfd f1, [r2]
        adr r2, L915
        ldfd f2, [r2]
        dvfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C481_end
        .align 2
L914:
        .word 0x7FF00000, 0x00000000
        .align 2
L915:
        .word 0x40000000, 0x00000000
        .ltorg
C481_end:
        @ 482: DVFSM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L916
        ldfd f1, [r2]
        adr r2, L917
        ldfd f2, [r2]
        dvfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C482_end
        .align 2
L916:
        .word 0x7FF00000, 0x00000000
        .align 2
L917:
        .word 0x40000000, 0x00000000
        .ltorg
C482_end:
        @ 483: DVFSZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L918
        ldfd f1, [r2]
        adr r2, L919
        ldfd f2, [r2]
        dvfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C483_end
        .align 2
L918:
        .word 0x7FF00000, 0x00000000
        .align 2
L919:
        .word 0x40000000, 0x00000000
        .ltorg
C483_end:
        @ 484: DVFD infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L920
        ldfd f1, [r2]
        adr r2, L921
        ldfd f2, [r2]
        dvfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C484_end
        .align 2
L920:
        .word 0x7FF00000, 0x00000000
        .align 2
L921:
        .word 0x40000000, 0x00000000
        .ltorg
C484_end:
        @ 485: DVFDP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L922
        ldfd f1, [r2]
        adr r2, L923
        ldfd f2, [r2]
        dvfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C485_end
        .align 2
L922:
        .word 0x7FF00000, 0x00000000
        .align 2
L923:
        .word 0x40000000, 0x00000000
        .ltorg
C485_end:
        @ 486: DVFDM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L924
        ldfd f1, [r2]
        adr r2, L925
        ldfd f2, [r2]
        dvfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C486_end
        .align 2
L924:
        .word 0x7FF00000, 0x00000000
        .align 2
L925:
        .word 0x40000000, 0x00000000
        .ltorg
C486_end:
        @ 487: DVFDZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L926
        ldfd f1, [r2]
        adr r2, L927
        ldfd f2, [r2]
        dvfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C487_end
        .align 2
L926:
        .word 0x7FF00000, 0x00000000
        .align 2
L927:
        .word 0x40000000, 0x00000000
        .ltorg
C487_end:
        @ 488: DVFE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L928
        ldfd f1, [r2]
        adr r2, L929
        ldfd f2, [r2]
        dvfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C488_end
        .align 2
L928:
        .word 0x7FF00000, 0x00000000
        .align 2
L929:
        .word 0x40000000, 0x00000000
        .ltorg
C488_end:
        @ 489: DVFEP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L930
        ldfd f1, [r2]
        adr r2, L931
        ldfd f2, [r2]
        dvfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C489_end
        .align 2
L930:
        .word 0x7FF00000, 0x00000000
        .align 2
L931:
        .word 0x40000000, 0x00000000
        .ltorg
C489_end:
        @ 490: DVFEM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L932
        ldfd f1, [r2]
        adr r2, L933
        ldfd f2, [r2]
        dvfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C490_end
        .align 2
L932:
        .word 0x7FF00000, 0x00000000
        .align 2
L933:
        .word 0x40000000, 0x00000000
        .ltorg
C490_end:
        @ 491: DVFEZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L934
        ldfd f1, [r2]
        adr r2, L935
        ldfd f2, [r2]
        dvfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C491_end
        .align 2
L934:
        .word 0x7FF00000, 0x00000000
        .align 2
L935:
        .word 0x40000000, 0x00000000
        .ltorg
C491_end:
        @ 492: DVFS quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L936
        ldfd f1, [r2]
        adr r2, L937
        ldfd f2, [r2]
        dvfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C492_end
        .align 2
L936:
        .word 0x7FF80000, 0x00000001
        .align 2
L937:
        .word 0x40000000, 0x00000000
        .ltorg
C492_end:
        @ 493: DVFSP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L938
        ldfd f1, [r2]
        adr r2, L939
        ldfd f2, [r2]
        dvfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C493_end
        .align 2
L938:
        .word 0x7FF80000, 0x00000001
        .align 2
L939:
        .word 0x40000000, 0x00000000
        .ltorg
C493_end:
        @ 494: DVFSM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L940
        ldfd f1, [r2]
        adr r2, L941
        ldfd f2, [r2]
        dvfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C494_end
        .align 2
L940:
        .word 0x7FF80000, 0x00000001
        .align 2
L941:
        .word 0x40000000, 0x00000000
        .ltorg
C494_end:
        @ 495: DVFSZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L942
        ldfd f1, [r2]
        adr r2, L943
        ldfd f2, [r2]
        dvfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C495_end
        .align 2
L942:
        .word 0x7FF80000, 0x00000001
        .align 2
L943:
        .word 0x40000000, 0x00000000
        .ltorg
C495_end:
        @ 496: DVFD quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L944
        ldfd f1, [r2]
        adr r2, L945
        ldfd f2, [r2]
        dvfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C496_end
        .align 2
L944:
        .word 0x7FF80000, 0x00000001
        .align 2
L945:
        .word 0x40000000, 0x00000000
        .ltorg
C496_end:
        @ 497: DVFDP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L946
        ldfd f1, [r2]
        adr r2, L947
        ldfd f2, [r2]
        dvfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C497_end
        .align 2
L946:
        .word 0x7FF80000, 0x00000001
        .align 2
L947:
        .word 0x40000000, 0x00000000
        .ltorg
C497_end:
        @ 498: DVFDM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L948
        ldfd f1, [r2]
        adr r2, L949
        ldfd f2, [r2]
        dvfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C498_end
        .align 2
L948:
        .word 0x7FF80000, 0x00000001
        .align 2
L949:
        .word 0x40000000, 0x00000000
        .ltorg
C498_end:
        @ 499: DVFDZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L950
        ldfd f1, [r2]
        adr r2, L951
        ldfd f2, [r2]
        dvfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C499_end
        .align 2
L950:
        .word 0x7FF80000, 0x00000001
        .align 2
L951:
        .word 0x40000000, 0x00000000
        .ltorg
C499_end:
        @ 500: DVFE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L952
        ldfd f1, [r2]
        adr r2, L953
        ldfd f2, [r2]
        dvfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C500_end
        .align 2
L952:
        .word 0x7FF80000, 0x00000001
        .align 2
L953:
        .word 0x40000000, 0x00000000
        .ltorg
C500_end:
        @ 501: DVFEP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L954
        ldfd f1, [r2]
        adr r2, L955
        ldfd f2, [r2]
        dvfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C501_end
        .align 2
L954:
        .word 0x7FF80000, 0x00000001
        .align 2
L955:
        .word 0x40000000, 0x00000000
        .ltorg
C501_end:
        @ 502: DVFEM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L956
        ldfd f1, [r2]
        adr r2, L957
        ldfd f2, [r2]
        dvfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C502_end
        .align 2
L956:
        .word 0x7FF80000, 0x00000001
        .align 2
L957:
        .word 0x40000000, 0x00000000
        .ltorg
C502_end:
        @ 503: DVFEZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L958
        ldfd f1, [r2]
        adr r2, L959
        ldfd f2, [r2]
        dvfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C503_end
        .align 2
L958:
        .word 0x7FF80000, 0x00000001
        .align 2
L959:
        .word 0x40000000, 0x00000000
        .ltorg
C503_end:
        @ 504: DVFS denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L960
        ldfd f1, [r2]
        adr r2, L961
        ldfd f2, [r2]
        dvfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C504_end
        .align 2
L960:
        .word 0x00000000, 0x00000003
        .align 2
L961:
        .word 0x40000000, 0x00000000
        .ltorg
C504_end:
        @ 505: DVFSP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L962
        ldfd f1, [r2]
        adr r2, L963
        ldfd f2, [r2]
        dvfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C505_end
        .align 2
L962:
        .word 0x00000000, 0x00000003
        .align 2
L963:
        .word 0x40000000, 0x00000000
        .ltorg
C505_end:
        @ 506: DVFSM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L964
        ldfd f1, [r2]
        adr r2, L965
        ldfd f2, [r2]
        dvfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C506_end
        .align 2
L964:
        .word 0x00000000, 0x00000003
        .align 2
L965:
        .word 0x40000000, 0x00000000
        .ltorg
C506_end:
        @ 507: DVFSZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L966
        ldfd f1, [r2]
        adr r2, L967
        ldfd f2, [r2]
        dvfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C507_end
        .align 2
L966:
        .word 0x00000000, 0x00000003
        .align 2
L967:
        .word 0x40000000, 0x00000000
        .ltorg
C507_end:
        @ 508: DVFD denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L968
        ldfd f1, [r2]
        adr r2, L969
        ldfd f2, [r2]
        dvfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C508_end
        .align 2
L968:
        .word 0x00000000, 0x00000003
        .align 2
L969:
        .word 0x40000000, 0x00000000
        .ltorg
C508_end:
        @ 509: DVFDP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L970
        ldfd f1, [r2]
        adr r2, L971
        ldfd f2, [r2]
        dvfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C509_end
        .align 2
L970:
        .word 0x00000000, 0x00000003
        .align 2
L971:
        .word 0x40000000, 0x00000000
        .ltorg
C509_end:
        @ 510: DVFDM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L972
        ldfd f1, [r2]
        adr r2, L973
        ldfd f2, [r2]
        dvfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C510_end
        .align 2
L972:
        .word 0x00000000, 0x00000003
        .align 2
L973:
        .word 0x40000000, 0x00000000
        .ltorg
C510_end:
        @ 511: DVFDZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L974
        ldfd f1, [r2]
        adr r2, L975
        ldfd f2, [r2]
        dvfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C511_end
        .align 2
L974:
        .word 0x00000000, 0x00000003
        .align 2
L975:
        .word 0x40000000, 0x00000000
        .ltorg
C511_end:
        @ 512: DVFE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L976
        ldfd f1, [r2]
        adr r2, L977
        ldfd f2, [r2]
        dvfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C512_end
        .align 2
L976:
        .word 0x00000000, 0x00000003
        .align 2
L977:
        .word 0x40000000, 0x00000000
        .ltorg
C512_end:
        @ 513: DVFEP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L978
        ldfd f1, [r2]
        adr r2, L979
        ldfd f2, [r2]
        dvfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C513_end
        .align 2
L978:
        .word 0x00000000, 0x00000003
        .align 2
L979:
        .word 0x40000000, 0x00000000
        .ltorg
C513_end:
        @ 514: DVFEM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L980
        ldfd f1, [r2]
        adr r2, L981
        ldfd f2, [r2]
        dvfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C514_end
        .align 2
L980:
        .word 0x00000000, 0x00000003
        .align 2
L981:
        .word 0x40000000, 0x00000000
        .ltorg
C514_end:
        @ 515: DVFEZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L982
        ldfd f1, [r2]
        adr r2, L983
        ldfd f2, [r2]
        dvfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C515_end
        .align 2
L982:
        .word 0x00000000, 0x00000003
        .align 2
L983:
        .word 0x40000000, 0x00000000
        .ltorg
C515_end:
        @ 516: DVFS 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L984
        ldfd f1, [r2]
        mvfd f2, #0
        dvfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C516_end
        .align 2
L984:
        .word 0x3FF00000, 0x00000000
        .ltorg
C516_end:
        @ 517: DVFSP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L985
        ldfd f1, [r2]
        mvfd f2, #0
        dvfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C517_end
        .align 2
L985:
        .word 0x3FF00000, 0x00000000
        .ltorg
C517_end:
        @ 518: DVFSM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L986
        ldfd f1, [r2]
        mvfd f2, #0
        dvfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C518_end
        .align 2
L986:
        .word 0x3FF00000, 0x00000000
        .ltorg
C518_end:
        @ 519: DVFSZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L987
        ldfd f1, [r2]
        mvfd f2, #0
        dvfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C519_end
        .align 2
L987:
        .word 0x3FF00000, 0x00000000
        .ltorg
C519_end:
        @ 520: DVFD 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L988
        ldfd f1, [r2]
        mvfd f2, #0
        dvfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C520_end
        .align 2
L988:
        .word 0x3FF00000, 0x00000000
        .ltorg
C520_end:
        @ 521: DVFDP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L989
        ldfd f1, [r2]
        mvfd f2, #0
        dvfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C521_end
        .align 2
L989:
        .word 0x3FF00000, 0x00000000
        .ltorg
C521_end:
        @ 522: DVFDM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L990
        ldfd f1, [r2]
        mvfd f2, #0
        dvfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C522_end
        .align 2
L990:
        .word 0x3FF00000, 0x00000000
        .ltorg
C522_end:
        @ 523: DVFDZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L991
        ldfd f1, [r2]
        mvfd f2, #0
        dvfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C523_end
        .align 2
L991:
        .word 0x3FF00000, 0x00000000
        .ltorg
C523_end:
        @ 524: DVFE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L992
        ldfd f1, [r2]
        mvfd f2, #0
        dvfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C524_end
        .align 2
L992:
        .word 0x3FF00000, 0x00000000
        .ltorg
C524_end:
        @ 525: DVFEP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L993
        ldfd f1, [r2]
        mvfd f2, #0
        dvfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C525_end
        .align 2
L993:
        .word 0x3FF00000, 0x00000000
        .ltorg
C525_end:
        @ 526: DVFEM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L994
        ldfd f1, [r2]
        mvfd f2, #0
        dvfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C526_end
        .align 2
L994:
        .word 0x3FF00000, 0x00000000
        .ltorg
C526_end:
        @ 527: DVFEZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L995
        ldfd f1, [r2]
        mvfd f2, #0
        dvfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C527_end
        .align 2
L995:
        .word 0x3FF00000, 0x00000000
        .ltorg
C527_end:
        @ 528: DVFS 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L996
        ldfd f1, [r2]
        adr r2, L997
        ldfd f2, [r2]
        dvfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C528_end
        .align 2
L996:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L997:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C528_end:
        @ 529: DVFSP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L998
        ldfd f1, [r2]
        adr r2, L999
        ldfd f2, [r2]
        dvfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C529_end
        .align 2
L998:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L999:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C529_end:
        @ 530: DVFSM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1000
        ldfd f1, [r2]
        adr r2, L1001
        ldfd f2, [r2]
        dvfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C530_end
        .align 2
L1000:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1001:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C530_end:
        @ 531: DVFSZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1002
        ldfd f1, [r2]
        adr r2, L1003
        ldfd f2, [r2]
        dvfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C531_end
        .align 2
L1002:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1003:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C531_end:
        @ 532: DVFD 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1004
        ldfd f1, [r2]
        adr r2, L1005
        ldfd f2, [r2]
        dvfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C532_end
        .align 2
L1004:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1005:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C532_end:
        @ 533: DVFDP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1006
        ldfd f1, [r2]
        adr r2, L1007
        ldfd f2, [r2]
        dvfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C533_end
        .align 2
L1006:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1007:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C533_end:
        @ 534: DVFDM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1008
        ldfd f1, [r2]
        adr r2, L1009
        ldfd f2, [r2]
        dvfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C534_end
        .align 2
L1008:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1009:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C534_end:
        @ 535: DVFDZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1010
        ldfd f1, [r2]
        adr r2, L1011
        ldfd f2, [r2]
        dvfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C535_end
        .align 2
L1010:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1011:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C535_end:
        @ 536: DVFE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1012
        ldfd f1, [r2]
        adr r2, L1013
        ldfd f2, [r2]
        dvfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C536_end
        .align 2
L1012:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1013:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C536_end:
        @ 537: DVFEP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1014
        ldfd f1, [r2]
        adr r2, L1015
        ldfd f2, [r2]
        dvfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C537_end
        .align 2
L1014:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1015:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C537_end:
        @ 538: DVFEM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1016
        ldfd f1, [r2]
        adr r2, L1017
        ldfd f2, [r2]
        dvfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C538_end
        .align 2
L1016:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1017:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C538_end:
        @ 539: DVFEZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1018
        ldfd f1, [r2]
        adr r2, L1019
        ldfd f2, [r2]
        dvfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C539_end
        .align 2
L1018:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1019:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C539_end:
        @ 540: RDFS 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1020
        ldfd f1, [r2]
        adr r2, L1021
        ldfd f2, [r2]
        rdfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C540_end
        .align 2
L1020:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1021:
        .word 0x400D9999, 0x9999999A
        .ltorg
C540_end:
        @ 541: RDFSP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1022
        ldfd f1, [r2]
        adr r2, L1023
        ldfd f2, [r2]
        rdfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C541_end
        .align 2
L1022:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1023:
        .word 0x400D9999, 0x9999999A
        .ltorg
C541_end:
        @ 542: RDFSM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1024
        ldfd f1, [r2]
        adr r2, L1025
        ldfd f2, [r2]
        rdfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C542_end
        .align 2
L1024:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1025:
        .word 0x400D9999, 0x9999999A
        .ltorg
C542_end:
        @ 543: RDFSZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1026
        ldfd f1, [r2]
        adr r2, L1027
        ldfd f2, [r2]
        rdfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C543_end
        .align 2
L1026:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1027:
        .word 0x400D9999, 0x9999999A
        .ltorg
C543_end:
        @ 544: RDFD 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1028
        ldfd f1, [r2]
        adr r2, L1029
        ldfd f2, [r2]
        rdfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C544_end
        .align 2
L1028:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1029:
        .word 0x400D9999, 0x9999999A
        .ltorg
C544_end:
        @ 545: RDFDP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1030
        ldfd f1, [r2]
        adr r2, L1031
        ldfd f2, [r2]
        rdfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C545_end
        .align 2
L1030:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1031:
        .word 0x400D9999, 0x9999999A
        .ltorg
C545_end:
        @ 546: RDFDM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1032
        ldfd f1, [r2]
        adr r2, L1033
        ldfd f2, [r2]
        rdfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C546_end
        .align 2
L1032:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1033:
        .word 0x400D9999, 0x9999999A
        .ltorg
C546_end:
        @ 547: RDFDZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1034
        ldfd f1, [r2]
        adr r2, L1035
        ldfd f2, [r2]
        rdfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C547_end
        .align 2
L1034:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1035:
        .word 0x400D9999, 0x9999999A
        .ltorg
C547_end:
        @ 548: RDFE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1036
        ldfd f1, [r2]
        adr r2, L1037
        ldfd f2, [r2]
        rdfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C548_end
        .align 2
L1036:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1037:
        .word 0x400D9999, 0x9999999A
        .ltorg
C548_end:
        @ 549: RDFEP 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1038
        ldfd f1, [r2]
        adr r2, L1039
        ldfd f2, [r2]
        rdfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C549_end
        .align 2
L1038:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1039:
        .word 0x400D9999, 0x9999999A
        .ltorg
C549_end:
        @ 550: RDFEM 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1040
        ldfd f1, [r2]
        adr r2, L1041
        ldfd f2, [r2]
        rdfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C550_end
        .align 2
L1040:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1041:
        .word 0x400D9999, 0x9999999A
        .ltorg
C550_end:
        @ 551: RDFEZ 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1042
        ldfd f1, [r2]
        adr r2, L1043
        ldfd f2, [r2]
        rdfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C551_end
        .align 2
L1042:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1043:
        .word 0x400D9999, 0x9999999A
        .ltorg
C551_end:
        @ 552: RDFS 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1044
        ldfs f1, [r2]
        adr r2, L1045
        ldfs f2, [r2]
        rdfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C552_end
        .align 2
L1044:
        .word 0x3FA00000
        .align 2
L1045:
        .word 0x3DCCCCCD
        .ltorg
C552_end:
        @ 553: RDFSP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1046
        ldfs f1, [r2]
        adr r2, L1047
        ldfs f2, [r2]
        rdfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C553_end
        .align 2
L1046:
        .word 0x3FA00000
        .align 2
L1047:
        .word 0x3DCCCCCD
        .ltorg
C553_end:
        @ 554: RDFSM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1048
        ldfs f1, [r2]
        adr r2, L1049
        ldfs f2, [r2]
        rdfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C554_end
        .align 2
L1048:
        .word 0x3FA00000
        .align 2
L1049:
        .word 0x3DCCCCCD
        .ltorg
C554_end:
        @ 555: RDFSZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1050
        ldfs f1, [r2]
        adr r2, L1051
        ldfs f2, [r2]
        rdfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C555_end
        .align 2
L1050:
        .word 0x3FA00000
        .align 2
L1051:
        .word 0x3DCCCCCD
        .ltorg
C555_end:
        @ 556: RDFD 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1052
        ldfs f1, [r2]
        adr r2, L1053
        ldfs f2, [r2]
        rdfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C556_end
        .align 2
L1052:
        .word 0x3FA00000
        .align 2
L1053:
        .word 0x3DCCCCCD
        .ltorg
C556_end:
        @ 557: RDFDP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1054
        ldfs f1, [r2]
        adr r2, L1055
        ldfs f2, [r2]
        rdfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C557_end
        .align 2
L1054:
        .word 0x3FA00000
        .align 2
L1055:
        .word 0x3DCCCCCD
        .ltorg
C557_end:
        @ 558: RDFDM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1056
        ldfs f1, [r2]
        adr r2, L1057
        ldfs f2, [r2]
        rdfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C558_end
        .align 2
L1056:
        .word 0x3FA00000
        .align 2
L1057:
        .word 0x3DCCCCCD
        .ltorg
C558_end:
        @ 559: RDFDZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1058
        ldfs f1, [r2]
        adr r2, L1059
        ldfs f2, [r2]
        rdfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C559_end
        .align 2
L1058:
        .word 0x3FA00000
        .align 2
L1059:
        .word 0x3DCCCCCD
        .ltorg
C559_end:
        @ 560: RDFE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1060
        ldfs f1, [r2]
        adr r2, L1061
        ldfs f2, [r2]
        rdfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C560_end
        .align 2
L1060:
        .word 0x3FA00000
        .align 2
L1061:
        .word 0x3DCCCCCD
        .ltorg
C560_end:
        @ 561: RDFEP 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1062
        ldfs f1, [r2]
        adr r2, L1063
        ldfs f2, [r2]
        rdfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C561_end
        .align 2
L1062:
        .word 0x3FA00000
        .align 2
L1063:
        .word 0x3DCCCCCD
        .ltorg
C561_end:
        @ 562: RDFEM 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1064
        ldfs f1, [r2]
        adr r2, L1065
        ldfs f2, [r2]
        rdfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C562_end
        .align 2
L1064:
        .word 0x3FA00000
        .align 2
L1065:
        .word 0x3DCCCCCD
        .ltorg
C562_end:
        @ 563: RDFEZ 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1066
        ldfs f1, [r2]
        adr r2, L1067
        ldfs f2, [r2]
        rdfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C563_end
        .align 2
L1066:
        .word 0x3FA00000
        .align 2
L1067:
        .word 0x3DCCCCCD
        .ltorg
C563_end:
        @ 564: RDFS -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1068
        ldfd f1, [r2]
        adr r2, L1069
        ldfd f2, [r2]
        rdfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C564_end
        .align 2
L1068:
        .word 0xC0180000, 0x00000000
        .align 2
L1069:
        .word 0x3FD80000, 0x00000000
        .ltorg
C564_end:
        @ 565: RDFSP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1070
        ldfd f1, [r2]
        adr r2, L1071
        ldfd f2, [r2]
        rdfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C565_end
        .align 2
L1070:
        .word 0xC0180000, 0x00000000
        .align 2
L1071:
        .word 0x3FD80000, 0x00000000
        .ltorg
C565_end:
        @ 566: RDFSM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1072
        ldfd f1, [r2]
        adr r2, L1073
        ldfd f2, [r2]
        rdfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C566_end
        .align 2
L1072:
        .word 0xC0180000, 0x00000000
        .align 2
L1073:
        .word 0x3FD80000, 0x00000000
        .ltorg
C566_end:
        @ 567: RDFSZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1074
        ldfd f1, [r2]
        adr r2, L1075
        ldfd f2, [r2]
        rdfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C567_end
        .align 2
L1074:
        .word 0xC0180000, 0x00000000
        .align 2
L1075:
        .word 0x3FD80000, 0x00000000
        .ltorg
C567_end:
        @ 568: RDFD -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1076
        ldfd f1, [r2]
        adr r2, L1077
        ldfd f2, [r2]
        rdfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C568_end
        .align 2
L1076:
        .word 0xC0180000, 0x00000000
        .align 2
L1077:
        .word 0x3FD80000, 0x00000000
        .ltorg
C568_end:
        @ 569: RDFDP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1078
        ldfd f1, [r2]
        adr r2, L1079
        ldfd f2, [r2]
        rdfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C569_end
        .align 2
L1078:
        .word 0xC0180000, 0x00000000
        .align 2
L1079:
        .word 0x3FD80000, 0x00000000
        .ltorg
C569_end:
        @ 570: RDFDM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1080
        ldfd f1, [r2]
        adr r2, L1081
        ldfd f2, [r2]
        rdfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C570_end
        .align 2
L1080:
        .word 0xC0180000, 0x00000000
        .align 2
L1081:
        .word 0x3FD80000, 0x00000000
        .ltorg
C570_end:
        @ 571: RDFDZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1082
        ldfd f1, [r2]
        adr r2, L1083
        ldfd f2, [r2]
        rdfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C571_end
        .align 2
L1082:
        .word 0xC0180000, 0x00000000
        .align 2
L1083:
        .word 0x3FD80000, 0x00000000
        .ltorg
C571_end:
        @ 572: RDFE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1084
        ldfd f1, [r2]
        adr r2, L1085
        ldfd f2, [r2]
        rdfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C572_end
        .align 2
L1084:
        .word 0xC0180000, 0x00000000
        .align 2
L1085:
        .word 0x3FD80000, 0x00000000
        .ltorg
C572_end:
        @ 573: RDFEP -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1086
        ldfd f1, [r2]
        adr r2, L1087
        ldfd f2, [r2]
        rdfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C573_end
        .align 2
L1086:
        .word 0xC0180000, 0x00000000
        .align 2
L1087:
        .word 0x3FD80000, 0x00000000
        .ltorg
C573_end:
        @ 574: RDFEM -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1088
        ldfd f1, [r2]
        adr r2, L1089
        ldfd f2, [r2]
        rdfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C574_end
        .align 2
L1088:
        .word 0xC0180000, 0x00000000
        .align 2
L1089:
        .word 0x3FD80000, 0x00000000
        .ltorg
C574_end:
        @ 575: RDFEZ -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1090
        ldfd f1, [r2]
        adr r2, L1091
        ldfd f2, [r2]
        rdfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C575_end
        .align 2
L1090:
        .word 0xC0180000, 0x00000000
        .align 2
L1091:
        .word 0x3FD80000, 0x00000000
        .ltorg
C575_end:
        @ 576: RDFS extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1092
        ldfe f1, [r2]
        adr r2, L1093
        ldfd f2, [r2]
        rdfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C576_end
        .align 2
L1092:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1093:
        .word 0x400D9999, 0x9999999A
        .ltorg
C576_end:
        @ 577: RDFSP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1094
        ldfe f1, [r2]
        adr r2, L1095
        ldfd f2, [r2]
        rdfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C577_end
        .align 2
L1094:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1095:
        .word 0x400D9999, 0x9999999A
        .ltorg
C577_end:
        @ 578: RDFSM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1096
        ldfe f1, [r2]
        adr r2, L1097
        ldfd f2, [r2]
        rdfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C578_end
        .align 2
L1096:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1097:
        .word 0x400D9999, 0x9999999A
        .ltorg
C578_end:
        @ 579: RDFSZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1098
        ldfe f1, [r2]
        adr r2, L1099
        ldfd f2, [r2]
        rdfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C579_end
        .align 2
L1098:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1099:
        .word 0x400D9999, 0x9999999A
        .ltorg
C579_end:
        @ 580: RDFD extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1100
        ldfe f1, [r2]
        adr r2, L1101
        ldfd f2, [r2]
        rdfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C580_end
        .align 2
L1100:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1101:
        .word 0x400D9999, 0x9999999A
        .ltorg
C580_end:
        @ 581: RDFDP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1102
        ldfe f1, [r2]
        adr r2, L1103
        ldfd f2, [r2]
        rdfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C581_end
        .align 2
L1102:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1103:
        .word 0x400D9999, 0x9999999A
        .ltorg
C581_end:
        @ 582: RDFDM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1104
        ldfe f1, [r2]
        adr r2, L1105
        ldfd f2, [r2]
        rdfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C582_end
        .align 2
L1104:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1105:
        .word 0x400D9999, 0x9999999A
        .ltorg
C582_end:
        @ 583: RDFDZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1106
        ldfe f1, [r2]
        adr r2, L1107
        ldfd f2, [r2]
        rdfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C583_end
        .align 2
L1106:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1107:
        .word 0x400D9999, 0x9999999A
        .ltorg
C583_end:
        @ 584: RDFE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1108
        ldfe f1, [r2]
        adr r2, L1109
        ldfd f2, [r2]
        rdfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C584_end
        .align 2
L1108:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1109:
        .word 0x400D9999, 0x9999999A
        .ltorg
C584_end:
        @ 585: RDFEP extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1110
        ldfe f1, [r2]
        adr r2, L1111
        ldfd f2, [r2]
        rdfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C585_end
        .align 2
L1110:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1111:
        .word 0x400D9999, 0x9999999A
        .ltorg
C585_end:
        @ 586: RDFEM extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1112
        ldfe f1, [r2]
        adr r2, L1113
        ldfd f2, [r2]
        rdfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C586_end
        .align 2
L1112:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1113:
        .word 0x400D9999, 0x9999999A
        .ltorg
C586_end:
        @ 587: RDFEZ extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1114
        ldfe f1, [r2]
        adr r2, L1115
        ldfd f2, [r2]
        rdfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C587_end
        .align 2
L1114:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1115:
        .word 0x400D9999, 0x9999999A
        .ltorg
C587_end:
        @ 588: RDFS infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1116
        ldfd f1, [r2]
        adr r2, L1117
        ldfd f2, [r2]
        rdfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C588_end
        .align 2
L1116:
        .word 0x7FF00000, 0x00000000
        .align 2
L1117:
        .word 0x40000000, 0x00000000
        .ltorg
C588_end:
        @ 589: RDFSP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1118
        ldfd f1, [r2]
        adr r2, L1119
        ldfd f2, [r2]
        rdfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C589_end
        .align 2
L1118:
        .word 0x7FF00000, 0x00000000
        .align 2
L1119:
        .word 0x40000000, 0x00000000
        .ltorg
C589_end:
        @ 590: RDFSM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1120
        ldfd f1, [r2]
        adr r2, L1121
        ldfd f2, [r2]
        rdfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C590_end
        .align 2
L1120:
        .word 0x7FF00000, 0x00000000
        .align 2
L1121:
        .word 0x40000000, 0x00000000
        .ltorg
C590_end:
        @ 591: RDFSZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1122
        ldfd f1, [r2]
        adr r2, L1123
        ldfd f2, [r2]
        rdfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C591_end
        .align 2
L1122:
        .word 0x7FF00000, 0x00000000
        .align 2
L1123:
        .word 0x40000000, 0x00000000
        .ltorg
C591_end:
        @ 592: RDFD infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1124
        ldfd f1, [r2]
        adr r2, L1125
        ldfd f2, [r2]
        rdfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C592_end
        .align 2
L1124:
        .word 0x7FF00000, 0x00000000
        .align 2
L1125:
        .word 0x40000000, 0x00000000
        .ltorg
C592_end:
        @ 593: RDFDP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1126
        ldfd f1, [r2]
        adr r2, L1127
        ldfd f2, [r2]
        rdfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C593_end
        .align 2
L1126:
        .word 0x7FF00000, 0x00000000
        .align 2
L1127:
        .word 0x40000000, 0x00000000
        .ltorg
C593_end:
        @ 594: RDFDM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1128
        ldfd f1, [r2]
        adr r2, L1129
        ldfd f2, [r2]
        rdfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C594_end
        .align 2
L1128:
        .word 0x7FF00000, 0x00000000
        .align 2
L1129:
        .word 0x40000000, 0x00000000
        .ltorg
C594_end:
        @ 595: RDFDZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1130
        ldfd f1, [r2]
        adr r2, L1131
        ldfd f2, [r2]
        rdfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C595_end
        .align 2
L1130:
        .word 0x7FF00000, 0x00000000
        .align 2
L1131:
        .word 0x40000000, 0x00000000
        .ltorg
C595_end:
        @ 596: RDFE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1132
        ldfd f1, [r2]
        adr r2, L1133
        ldfd f2, [r2]
        rdfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C596_end
        .align 2
L1132:
        .word 0x7FF00000, 0x00000000
        .align 2
L1133:
        .word 0x40000000, 0x00000000
        .ltorg
C596_end:
        @ 597: RDFEP infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1134
        ldfd f1, [r2]
        adr r2, L1135
        ldfd f2, [r2]
        rdfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C597_end
        .align 2
L1134:
        .word 0x7FF00000, 0x00000000
        .align 2
L1135:
        .word 0x40000000, 0x00000000
        .ltorg
C597_end:
        @ 598: RDFEM infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1136
        ldfd f1, [r2]
        adr r2, L1137
        ldfd f2, [r2]
        rdfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C598_end
        .align 2
L1136:
        .word 0x7FF00000, 0x00000000
        .align 2
L1137:
        .word 0x40000000, 0x00000000
        .ltorg
C598_end:
        @ 599: RDFEZ infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1138
        ldfd f1, [r2]
        adr r2, L1139
        ldfd f2, [r2]
        rdfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C599_end
        .align 2
L1138:
        .word 0x7FF00000, 0x00000000
        .align 2
L1139:
        .word 0x40000000, 0x00000000
        .ltorg
C599_end:
        @ 600: RDFS quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1140
        ldfd f1, [r2]
        adr r2, L1141
        ldfd f2, [r2]
        rdfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C600_end
        .align 2
L1140:
        .word 0x7FF80000, 0x00000001
        .align 2
L1141:
        .word 0x40000000, 0x00000000
        .ltorg
C600_end:
        @ 601: RDFSP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1142
        ldfd f1, [r2]
        adr r2, L1143
        ldfd f2, [r2]
        rdfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C601_end
        .align 2
L1142:
        .word 0x7FF80000, 0x00000001
        .align 2
L1143:
        .word 0x40000000, 0x00000000
        .ltorg
C601_end:
        @ 602: RDFSM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1144
        ldfd f1, [r2]
        adr r2, L1145
        ldfd f2, [r2]
        rdfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C602_end
        .align 2
L1144:
        .word 0x7FF80000, 0x00000001
        .align 2
L1145:
        .word 0x40000000, 0x00000000
        .ltorg
C602_end:
        @ 603: RDFSZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1146
        ldfd f1, [r2]
        adr r2, L1147
        ldfd f2, [r2]
        rdfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C603_end
        .align 2
L1146:
        .word 0x7FF80000, 0x00000001
        .align 2
L1147:
        .word 0x40000000, 0x00000000
        .ltorg
C603_end:
        @ 604: RDFD quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1148
        ldfd f1, [r2]
        adr r2, L1149
        ldfd f2, [r2]
        rdfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C604_end
        .align 2
L1148:
        .word 0x7FF80000, 0x00000001
        .align 2
L1149:
        .word 0x40000000, 0x00000000
        .ltorg
C604_end:
        @ 605: RDFDP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1150
        ldfd f1, [r2]
        adr r2, L1151
        ldfd f2, [r2]
        rdfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C605_end
        .align 2
L1150:
        .word 0x7FF80000, 0x00000001
        .align 2
L1151:
        .word 0x40000000, 0x00000000
        .ltorg
C605_end:
        @ 606: RDFDM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1152
        ldfd f1, [r2]
        adr r2, L1153
        ldfd f2, [r2]
        rdfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C606_end
        .align 2
L1152:
        .word 0x7FF80000, 0x00000001
        .align 2
L1153:
        .word 0x40000000, 0x00000000
        .ltorg
C606_end:
        @ 607: RDFDZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1154
        ldfd f1, [r2]
        adr r2, L1155
        ldfd f2, [r2]
        rdfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C607_end
        .align 2
L1154:
        .word 0x7FF80000, 0x00000001
        .align 2
L1155:
        .word 0x40000000, 0x00000000
        .ltorg
C607_end:
        @ 608: RDFE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1156
        ldfd f1, [r2]
        adr r2, L1157
        ldfd f2, [r2]
        rdfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C608_end
        .align 2
L1156:
        .word 0x7FF80000, 0x00000001
        .align 2
L1157:
        .word 0x40000000, 0x00000000
        .ltorg
C608_end:
        @ 609: RDFEP quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1158
        ldfd f1, [r2]
        adr r2, L1159
        ldfd f2, [r2]
        rdfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C609_end
        .align 2
L1158:
        .word 0x7FF80000, 0x00000001
        .align 2
L1159:
        .word 0x40000000, 0x00000000
        .ltorg
C609_end:
        @ 610: RDFEM quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1160
        ldfd f1, [r2]
        adr r2, L1161
        ldfd f2, [r2]
        rdfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C610_end
        .align 2
L1160:
        .word 0x7FF80000, 0x00000001
        .align 2
L1161:
        .word 0x40000000, 0x00000000
        .ltorg
C610_end:
        @ 611: RDFEZ quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1162
        ldfd f1, [r2]
        adr r2, L1163
        ldfd f2, [r2]
        rdfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C611_end
        .align 2
L1162:
        .word 0x7FF80000, 0x00000001
        .align 2
L1163:
        .word 0x40000000, 0x00000000
        .ltorg
C611_end:
        @ 612: RDFS denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1164
        ldfd f1, [r2]
        adr r2, L1165
        ldfd f2, [r2]
        rdfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C612_end
        .align 2
L1164:
        .word 0x00000000, 0x00000003
        .align 2
L1165:
        .word 0x40000000, 0x00000000
        .ltorg
C612_end:
        @ 613: RDFSP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1166
        ldfd f1, [r2]
        adr r2, L1167
        ldfd f2, [r2]
        rdfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C613_end
        .align 2
L1166:
        .word 0x00000000, 0x00000003
        .align 2
L1167:
        .word 0x40000000, 0x00000000
        .ltorg
C613_end:
        @ 614: RDFSM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1168
        ldfd f1, [r2]
        adr r2, L1169
        ldfd f2, [r2]
        rdfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C614_end
        .align 2
L1168:
        .word 0x00000000, 0x00000003
        .align 2
L1169:
        .word 0x40000000, 0x00000000
        .ltorg
C614_end:
        @ 615: RDFSZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1170
        ldfd f1, [r2]
        adr r2, L1171
        ldfd f2, [r2]
        rdfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C615_end
        .align 2
L1170:
        .word 0x00000000, 0x00000003
        .align 2
L1171:
        .word 0x40000000, 0x00000000
        .ltorg
C615_end:
        @ 616: RDFD denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1172
        ldfd f1, [r2]
        adr r2, L1173
        ldfd f2, [r2]
        rdfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C616_end
        .align 2
L1172:
        .word 0x00000000, 0x00000003
        .align 2
L1173:
        .word 0x40000000, 0x00000000
        .ltorg
C616_end:
        @ 617: RDFDP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1174
        ldfd f1, [r2]
        adr r2, L1175
        ldfd f2, [r2]
        rdfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C617_end
        .align 2
L1174:
        .word 0x00000000, 0x00000003
        .align 2
L1175:
        .word 0x40000000, 0x00000000
        .ltorg
C617_end:
        @ 618: RDFDM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1176
        ldfd f1, [r2]
        adr r2, L1177
        ldfd f2, [r2]
        rdfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C618_end
        .align 2
L1176:
        .word 0x00000000, 0x00000003
        .align 2
L1177:
        .word 0x40000000, 0x00000000
        .ltorg
C618_end:
        @ 619: RDFDZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1178
        ldfd f1, [r2]
        adr r2, L1179
        ldfd f2, [r2]
        rdfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C619_end
        .align 2
L1178:
        .word 0x00000000, 0x00000003
        .align 2
L1179:
        .word 0x40000000, 0x00000000
        .ltorg
C619_end:
        @ 620: RDFE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1180
        ldfd f1, [r2]
        adr r2, L1181
        ldfd f2, [r2]
        rdfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C620_end
        .align 2
L1180:
        .word 0x00000000, 0x00000003
        .align 2
L1181:
        .word 0x40000000, 0x00000000
        .ltorg
C620_end:
        @ 621: RDFEP denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1182
        ldfd f1, [r2]
        adr r2, L1183
        ldfd f2, [r2]
        rdfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C621_end
        .align 2
L1182:
        .word 0x00000000, 0x00000003
        .align 2
L1183:
        .word 0x40000000, 0x00000000
        .ltorg
C621_end:
        @ 622: RDFEM denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1184
        ldfd f1, [r2]
        adr r2, L1185
        ldfd f2, [r2]
        rdfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C622_end
        .align 2
L1184:
        .word 0x00000000, 0x00000003
        .align 2
L1185:
        .word 0x40000000, 0x00000000
        .ltorg
C622_end:
        @ 623: RDFEZ denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1186
        ldfd f1, [r2]
        adr r2, L1187
        ldfd f2, [r2]
        rdfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C623_end
        .align 2
L1186:
        .word 0x00000000, 0x00000003
        .align 2
L1187:
        .word 0x40000000, 0x00000000
        .ltorg
C623_end:
        @ 624: RDFS 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1188
        ldfd f1, [r2]
        mvfd f2, #0
        rdfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C624_end
        .align 2
L1188:
        .word 0x3FF00000, 0x00000000
        .ltorg
C624_end:
        @ 625: RDFSP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1189
        ldfd f1, [r2]
        mvfd f2, #0
        rdfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C625_end
        .align 2
L1189:
        .word 0x3FF00000, 0x00000000
        .ltorg
C625_end:
        @ 626: RDFSM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1190
        ldfd f1, [r2]
        mvfd f2, #0
        rdfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C626_end
        .align 2
L1190:
        .word 0x3FF00000, 0x00000000
        .ltorg
C626_end:
        @ 627: RDFSZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1191
        ldfd f1, [r2]
        mvfd f2, #0
        rdfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C627_end
        .align 2
L1191:
        .word 0x3FF00000, 0x00000000
        .ltorg
C627_end:
        @ 628: RDFD 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1192
        ldfd f1, [r2]
        mvfd f2, #0
        rdfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C628_end
        .align 2
L1192:
        .word 0x3FF00000, 0x00000000
        .ltorg
C628_end:
        @ 629: RDFDP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1193
        ldfd f1, [r2]
        mvfd f2, #0
        rdfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C629_end
        .align 2
L1193:
        .word 0x3FF00000, 0x00000000
        .ltorg
C629_end:
        @ 630: RDFDM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1194
        ldfd f1, [r2]
        mvfd f2, #0
        rdfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C630_end
        .align 2
L1194:
        .word 0x3FF00000, 0x00000000
        .ltorg
C630_end:
        @ 631: RDFDZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1195
        ldfd f1, [r2]
        mvfd f2, #0
        rdfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C631_end
        .align 2
L1195:
        .word 0x3FF00000, 0x00000000
        .ltorg
C631_end:
        @ 632: RDFE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1196
        ldfd f1, [r2]
        mvfd f2, #0
        rdfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C632_end
        .align 2
L1196:
        .word 0x3FF00000, 0x00000000
        .ltorg
C632_end:
        @ 633: RDFEP 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1197
        ldfd f1, [r2]
        mvfd f2, #0
        rdfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C633_end
        .align 2
L1197:
        .word 0x3FF00000, 0x00000000
        .ltorg
C633_end:
        @ 634: RDFEM 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1198
        ldfd f1, [r2]
        mvfd f2, #0
        rdfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C634_end
        .align 2
L1198:
        .word 0x3FF00000, 0x00000000
        .ltorg
C634_end:
        @ 635: RDFEZ 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1199
        ldfd f1, [r2]
        mvfd f2, #0
        rdfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C635_end
        .align 2
L1199:
        .word 0x3FF00000, 0x00000000
        .ltorg
C635_end:
        @ 636: RDFS 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1200
        ldfd f1, [r2]
        adr r2, L1201
        ldfd f2, [r2]
        rdfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C636_end
        .align 2
L1200:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1201:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C636_end:
        @ 637: RDFSP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1202
        ldfd f1, [r2]
        adr r2, L1203
        ldfd f2, [r2]
        rdfsp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C637_end
        .align 2
L1202:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1203:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C637_end:
        @ 638: RDFSM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1204
        ldfd f1, [r2]
        adr r2, L1205
        ldfd f2, [r2]
        rdfsm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C638_end
        .align 2
L1204:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1205:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C638_end:
        @ 639: RDFSZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1206
        ldfd f1, [r2]
        adr r2, L1207
        ldfd f2, [r2]
        rdfsz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C639_end
        .align 2
L1206:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1207:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C639_end:
        @ 640: RDFD 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1208
        ldfd f1, [r2]
        adr r2, L1209
        ldfd f2, [r2]
        rdfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C640_end
        .align 2
L1208:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1209:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C640_end:
        @ 641: RDFDP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1210
        ldfd f1, [r2]
        adr r2, L1211
        ldfd f2, [r2]
        rdfdp f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C641_end
        .align 2
L1210:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1211:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C641_end:
        @ 642: RDFDM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1212
        ldfd f1, [r2]
        adr r2, L1213
        ldfd f2, [r2]
        rdfdm f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C642_end
        .align 2
L1212:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1213:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C642_end:
        @ 643: RDFDZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1214
        ldfd f1, [r2]
        adr r2, L1215
        ldfd f2, [r2]
        rdfdz f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C643_end
        .align 2
L1214:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1215:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C643_end:
        @ 644: RDFE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1216
        ldfd f1, [r2]
        adr r2, L1217
        ldfd f2, [r2]
        rdfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C644_end
        .align 2
L1216:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1217:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C644_end:
        @ 645: RDFEP 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1218
        ldfd f1, [r2]
        adr r2, L1219
        ldfd f2, [r2]
        rdfep f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C645_end
        .align 2
L1218:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1219:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C645_end:
        @ 646: RDFEM 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1220
        ldfd f1, [r2]
        adr r2, L1221
        ldfd f2, [r2]
        rdfem f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C646_end
        .align 2
L1220:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1221:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C646_end:
        @ 647: RDFEZ 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1222
        ldfd f1, [r2]
        adr r2, L1223
        ldfd f2, [r2]
        rdfez f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C647_end
        .align 2
L1222:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1223:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C647_end:
        @ 648: POWS 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1224
        ldfd f1, [r2]
        adr r2, L1225
        ldfd f2, [r2]
        pows f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C648_end
        .align 2
L1224:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1225:
        .word 0x400D9999, 0x9999999A
        .ltorg
C648_end:
        @ 649: POWD 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1226
        ldfd f1, [r2]
        adr r2, L1227
        ldfd f2, [r2]
        powd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C649_end
        .align 2
L1226:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1227:
        .word 0x400D9999, 0x9999999A
        .ltorg
C649_end:
        @ 650: POWE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1228
        ldfd f1, [r2]
        adr r2, L1229
        ldfd f2, [r2]
        powe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C650_end
        .align 2
L1228:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1229:
        .word 0x400D9999, 0x9999999A
        .ltorg
C650_end:
        @ 651: POWS 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1230
        ldfs f1, [r2]
        adr r2, L1231
        ldfs f2, [r2]
        pows f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C651_end
        .align 2
L1230:
        .word 0x3FA00000
        .align 2
L1231:
        .word 0x3DCCCCCD
        .ltorg
C651_end:
        @ 652: POWD 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1232
        ldfs f1, [r2]
        adr r2, L1233
        ldfs f2, [r2]
        powd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C652_end
        .align 2
L1232:
        .word 0x3FA00000
        .align 2
L1233:
        .word 0x3DCCCCCD
        .ltorg
C652_end:
        @ 653: POWE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1234
        ldfs f1, [r2]
        adr r2, L1235
        ldfs f2, [r2]
        powe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C653_end
        .align 2
L1234:
        .word 0x3FA00000
        .align 2
L1235:
        .word 0x3DCCCCCD
        .ltorg
C653_end:
        @ 654: POWS -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1236
        ldfd f1, [r2]
        adr r2, L1237
        ldfd f2, [r2]
        pows f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C654_end
        .align 2
L1236:
        .word 0xC0180000, 0x00000000
        .align 2
L1237:
        .word 0x3FD80000, 0x00000000
        .ltorg
C654_end:
        @ 655: POWD -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1238
        ldfd f1, [r2]
        adr r2, L1239
        ldfd f2, [r2]
        powd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C655_end
        .align 2
L1238:
        .word 0xC0180000, 0x00000000
        .align 2
L1239:
        .word 0x3FD80000, 0x00000000
        .ltorg
C655_end:
        @ 656: POWE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1240
        ldfd f1, [r2]
        adr r2, L1241
        ldfd f2, [r2]
        powe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C656_end
        .align 2
L1240:
        .word 0xC0180000, 0x00000000
        .align 2
L1241:
        .word 0x3FD80000, 0x00000000
        .ltorg
C656_end:
        @ 657: POWS extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1242
        ldfe f1, [r2]
        adr r2, L1243
        ldfd f2, [r2]
        pows f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C657_end
        .align 2
L1242:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1243:
        .word 0x400D9999, 0x9999999A
        .ltorg
C657_end:
        @ 658: POWD extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1244
        ldfe f1, [r2]
        adr r2, L1245
        ldfd f2, [r2]
        powd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C658_end
        .align 2
L1244:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1245:
        .word 0x400D9999, 0x9999999A
        .ltorg
C658_end:
        @ 659: POWE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1246
        ldfe f1, [r2]
        adr r2, L1247
        ldfd f2, [r2]
        powe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C659_end
        .align 2
L1246:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1247:
        .word 0x400D9999, 0x9999999A
        .ltorg
C659_end:
        @ 660: POWS infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1248
        ldfd f1, [r2]
        adr r2, L1249
        ldfd f2, [r2]
        pows f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C660_end
        .align 2
L1248:
        .word 0x7FF00000, 0x00000000
        .align 2
L1249:
        .word 0x40000000, 0x00000000
        .ltorg
C660_end:
        @ 661: POWD infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1250
        ldfd f1, [r2]
        adr r2, L1251
        ldfd f2, [r2]
        powd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C661_end
        .align 2
L1250:
        .word 0x7FF00000, 0x00000000
        .align 2
L1251:
        .word 0x40000000, 0x00000000
        .ltorg
C661_end:
        @ 662: POWE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1252
        ldfd f1, [r2]
        adr r2, L1253
        ldfd f2, [r2]
        powe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C662_end
        .align 2
L1252:
        .word 0x7FF00000, 0x00000000
        .align 2
L1253:
        .word 0x40000000, 0x00000000
        .ltorg
C662_end:
        @ 663: POWS quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1254
        ldfd f1, [r2]
        adr r2, L1255
        ldfd f2, [r2]
        pows f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C663_end
        .align 2
L1254:
        .word 0x7FF80000, 0x00000001
        .align 2
L1255:
        .word 0x40000000, 0x00000000
        .ltorg
C663_end:
        @ 664: POWD quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1256
        ldfd f1, [r2]
        adr r2, L1257
        ldfd f2, [r2]
        powd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C664_end
        .align 2
L1256:
        .word 0x7FF80000, 0x00000001
        .align 2
L1257:
        .word 0x40000000, 0x00000000
        .ltorg
C664_end:
        @ 665: POWE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1258
        ldfd f1, [r2]
        adr r2, L1259
        ldfd f2, [r2]
        powe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C665_end
        .align 2
L1258:
        .word 0x7FF80000, 0x00000001
        .align 2
L1259:
        .word 0x40000000, 0x00000000
        .ltorg
C665_end:
        @ 666: POWS denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1260
        ldfd f1, [r2]
        adr r2, L1261
        ldfd f2, [r2]
        pows f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C666_end
        .align 2
L1260:
        .word 0x00000000, 0x00000003
        .align 2
L1261:
        .word 0x40000000, 0x00000000
        .ltorg
C666_end:
        @ 667: POWD denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1262
        ldfd f1, [r2]
        adr r2, L1263
        ldfd f2, [r2]
        powd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C667_end
        .align 2
L1262:
        .word 0x00000000, 0x00000003
        .align 2
L1263:
        .word 0x40000000, 0x00000000
        .ltorg
C667_end:
        @ 668: POWE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1264
        ldfd f1, [r2]
        adr r2, L1265
        ldfd f2, [r2]
        powe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C668_end
        .align 2
L1264:
        .word 0x00000000, 0x00000003
        .align 2
L1265:
        .word 0x40000000, 0x00000000
        .ltorg
C668_end:
        @ 669: POWS 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1266
        ldfd f1, [r2]
        mvfd f2, #0
        pows f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C669_end
        .align 2
L1266:
        .word 0x3FF00000, 0x00000000
        .ltorg
C669_end:
        @ 670: POWD 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1267
        ldfd f1, [r2]
        mvfd f2, #0
        powd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C670_end
        .align 2
L1267:
        .word 0x3FF00000, 0x00000000
        .ltorg
C670_end:
        @ 671: POWE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1268
        ldfd f1, [r2]
        mvfd f2, #0
        powe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C671_end
        .align 2
L1268:
        .word 0x3FF00000, 0x00000000
        .ltorg
C671_end:
        @ 672: POWS 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1269
        ldfd f1, [r2]
        adr r2, L1270
        ldfd f2, [r2]
        pows f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C672_end
        .align 2
L1269:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1270:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C672_end:
        @ 673: POWD 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1271
        ldfd f1, [r2]
        adr r2, L1272
        ldfd f2, [r2]
        powd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C673_end
        .align 2
L1271:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1272:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C673_end:
        @ 674: POWE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1273
        ldfd f1, [r2]
        adr r2, L1274
        ldfd f2, [r2]
        powe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C674_end
        .align 2
L1273:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1274:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C674_end:
        @ 675: RMFS 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1275
        ldfd f1, [r2]
        adr r2, L1276
        ldfd f2, [r2]
        rmfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C675_end
        .align 2
L1275:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1276:
        .word 0x400D9999, 0x9999999A
        .ltorg
C675_end:
        @ 676: RMFD 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1277
        ldfd f1, [r2]
        adr r2, L1278
        ldfd f2, [r2]
        rmfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C676_end
        .align 2
L1277:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1278:
        .word 0x400D9999, 0x9999999A
        .ltorg
C676_end:
        @ 677: RMFE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1279
        ldfd f1, [r2]
        adr r2, L1280
        ldfd f2, [r2]
        rmfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C677_end
        .align 2
L1279:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1280:
        .word 0x400D9999, 0x9999999A
        .ltorg
C677_end:
        @ 678: RMFS 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1281
        ldfs f1, [r2]
        adr r2, L1282
        ldfs f2, [r2]
        rmfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C678_end
        .align 2
L1281:
        .word 0x3FA00000
        .align 2
L1282:
        .word 0x3DCCCCCD
        .ltorg
C678_end:
        @ 679: RMFD 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1283
        ldfs f1, [r2]
        adr r2, L1284
        ldfs f2, [r2]
        rmfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C679_end
        .align 2
L1283:
        .word 0x3FA00000
        .align 2
L1284:
        .word 0x3DCCCCCD
        .ltorg
C679_end:
        @ 680: RMFE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1285
        ldfs f1, [r2]
        adr r2, L1286
        ldfs f2, [r2]
        rmfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C680_end
        .align 2
L1285:
        .word 0x3FA00000
        .align 2
L1286:
        .word 0x3DCCCCCD
        .ltorg
C680_end:
        @ 681: RMFS -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1287
        ldfd f1, [r2]
        adr r2, L1288
        ldfd f2, [r2]
        rmfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C681_end
        .align 2
L1287:
        .word 0xC0180000, 0x00000000
        .align 2
L1288:
        .word 0x3FD80000, 0x00000000
        .ltorg
C681_end:
        @ 682: RMFD -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1289
        ldfd f1, [r2]
        adr r2, L1290
        ldfd f2, [r2]
        rmfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C682_end
        .align 2
L1289:
        .word 0xC0180000, 0x00000000
        .align 2
L1290:
        .word 0x3FD80000, 0x00000000
        .ltorg
C682_end:
        @ 683: RMFE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1291
        ldfd f1, [r2]
        adr r2, L1292
        ldfd f2, [r2]
        rmfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C683_end
        .align 2
L1291:
        .word 0xC0180000, 0x00000000
        .align 2
L1292:
        .word 0x3FD80000, 0x00000000
        .ltorg
C683_end:
        @ 684: RMFS extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1293
        ldfe f1, [r2]
        adr r2, L1294
        ldfd f2, [r2]
        rmfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C684_end
        .align 2
L1293:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1294:
        .word 0x400D9999, 0x9999999A
        .ltorg
C684_end:
        @ 685: RMFD extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1295
        ldfe f1, [r2]
        adr r2, L1296
        ldfd f2, [r2]
        rmfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C685_end
        .align 2
L1295:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1296:
        .word 0x400D9999, 0x9999999A
        .ltorg
C685_end:
        @ 686: RMFE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1297
        ldfe f1, [r2]
        adr r2, L1298
        ldfd f2, [r2]
        rmfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C686_end
        .align 2
L1297:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1298:
        .word 0x400D9999, 0x9999999A
        .ltorg
C686_end:
        @ 687: RMFS infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1299
        ldfd f1, [r2]
        adr r2, L1300
        ldfd f2, [r2]
        rmfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C687_end
        .align 2
L1299:
        .word 0x7FF00000, 0x00000000
        .align 2
L1300:
        .word 0x40000000, 0x00000000
        .ltorg
C687_end:
        @ 688: RMFD infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1301
        ldfd f1, [r2]
        adr r2, L1302
        ldfd f2, [r2]
        rmfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C688_end
        .align 2
L1301:
        .word 0x7FF00000, 0x00000000
        .align 2
L1302:
        .word 0x40000000, 0x00000000
        .ltorg
C688_end:
        @ 689: RMFE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1303
        ldfd f1, [r2]
        adr r2, L1304
        ldfd f2, [r2]
        rmfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C689_end
        .align 2
L1303:
        .word 0x7FF00000, 0x00000000
        .align 2
L1304:
        .word 0x40000000, 0x00000000
        .ltorg
C689_end:
        @ 690: RMFS quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1305
        ldfd f1, [r2]
        adr r2, L1306
        ldfd f2, [r2]
        rmfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C690_end
        .align 2
L1305:
        .word 0x7FF80000, 0x00000001
        .align 2
L1306:
        .word 0x40000000, 0x00000000
        .ltorg
C690_end:
        @ 691: RMFD quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1307
        ldfd f1, [r2]
        adr r2, L1308
        ldfd f2, [r2]
        rmfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C691_end
        .align 2
L1307:
        .word 0x7FF80000, 0x00000001
        .align 2
L1308:
        .word 0x40000000, 0x00000000
        .ltorg
C691_end:
        @ 692: RMFE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1309
        ldfd f1, [r2]
        adr r2, L1310
        ldfd f2, [r2]
        rmfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C692_end
        .align 2
L1309:
        .word 0x7FF80000, 0x00000001
        .align 2
L1310:
        .word 0x40000000, 0x00000000
        .ltorg
C692_end:
        @ 693: RMFS denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1311
        ldfd f1, [r2]
        adr r2, L1312
        ldfd f2, [r2]
        rmfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C693_end
        .align 2
L1311:
        .word 0x00000000, 0x00000003
        .align 2
L1312:
        .word 0x40000000, 0x00000000
        .ltorg
C693_end:
        @ 694: RMFD denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1313
        ldfd f1, [r2]
        adr r2, L1314
        ldfd f2, [r2]
        rmfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C694_end
        .align 2
L1313:
        .word 0x00000000, 0x00000003
        .align 2
L1314:
        .word 0x40000000, 0x00000000
        .ltorg
C694_end:
        @ 695: RMFE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1315
        ldfd f1, [r2]
        adr r2, L1316
        ldfd f2, [r2]
        rmfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C695_end
        .align 2
L1315:
        .word 0x00000000, 0x00000003
        .align 2
L1316:
        .word 0x40000000, 0x00000000
        .ltorg
C695_end:
        @ 696: RMFS 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1317
        ldfd f1, [r2]
        mvfd f2, #0
        rmfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C696_end
        .align 2
L1317:
        .word 0x3FF00000, 0x00000000
        .ltorg
C696_end:
        @ 697: RMFD 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1318
        ldfd f1, [r2]
        mvfd f2, #0
        rmfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C697_end
        .align 2
L1318:
        .word 0x3FF00000, 0x00000000
        .ltorg
C697_end:
        @ 698: RMFE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1319
        ldfd f1, [r2]
        mvfd f2, #0
        rmfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C698_end
        .align 2
L1319:
        .word 0x3FF00000, 0x00000000
        .ltorg
C698_end:
        @ 699: RMFS 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1320
        ldfd f1, [r2]
        adr r2, L1321
        ldfd f2, [r2]
        rmfs f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C699_end
        .align 2
L1320:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1321:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C699_end:
        @ 700: RMFD 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1322
        ldfd f1, [r2]
        adr r2, L1323
        ldfd f2, [r2]
        rmfd f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C700_end
        .align 2
L1322:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1323:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C700_end:
        @ 701: RMFE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1324
        ldfd f1, [r2]
        adr r2, L1325
        ldfd f2, [r2]
        rmfe f0, f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C701_end
        .align 2
L1324:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1325:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C701_end:
        @ 702: MVFS 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1326
        ldfd f1, [r2]
        mvfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C702_end
        .align 2
L1326:
        .word 0x40000000, 0x00000000
        .ltorg
C702_end:
        @ 703: MVFSP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1327
        ldfd f1, [r2]
        mvfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C703_end
        .align 2
L1327:
        .word 0x40000000, 0x00000000
        .ltorg
C703_end:
        @ 704: MVFSM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1328
        ldfd f1, [r2]
        mvfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C704_end
        .align 2
L1328:
        .word 0x40000000, 0x00000000
        .ltorg
C704_end:
        @ 705: MVFSZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1329
        ldfd f1, [r2]
        mvfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C705_end
        .align 2
L1329:
        .word 0x40000000, 0x00000000
        .ltorg
C705_end:
        @ 706: MVFD 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1330
        ldfd f1, [r2]
        mvfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C706_end
        .align 2
L1330:
        .word 0x40000000, 0x00000000
        .ltorg
C706_end:
        @ 707: MVFDP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1331
        ldfd f1, [r2]
        mvfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C707_end
        .align 2
L1331:
        .word 0x40000000, 0x00000000
        .ltorg
C707_end:
        @ 708: MVFDM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1332
        ldfd f1, [r2]
        mvfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C708_end
        .align 2
L1332:
        .word 0x40000000, 0x00000000
        .ltorg
C708_end:
        @ 709: MVFDZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1333
        ldfd f1, [r2]
        mvfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C709_end
        .align 2
L1333:
        .word 0x40000000, 0x00000000
        .ltorg
C709_end:
        @ 710: MVFE 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1334
        ldfd f1, [r2]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C710_end
        .align 2
L1334:
        .word 0x40000000, 0x00000000
        .ltorg
C710_end:
        @ 711: MVFEP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1335
        ldfd f1, [r2]
        mvfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C711_end
        .align 2
L1335:
        .word 0x40000000, 0x00000000
        .ltorg
C711_end:
        @ 712: MVFEM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1336
        ldfd f1, [r2]
        mvfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C712_end
        .align 2
L1336:
        .word 0x40000000, 0x00000000
        .ltorg
C712_end:
        @ 713: MVFEZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1337
        ldfd f1, [r2]
        mvfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C713_end
        .align 2
L1337:
        .word 0x40000000, 0x00000000
        .ltorg
C713_end:
        @ 714: MVFS 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1338
        ldfd f1, [r2]
        mvfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C714_end
        .align 2
L1338:
        .word 0x40040000, 0x00000000
        .ltorg
C714_end:
        @ 715: MVFSP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1339
        ldfd f1, [r2]
        mvfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C715_end
        .align 2
L1339:
        .word 0x40040000, 0x00000000
        .ltorg
C715_end:
        @ 716: MVFSM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1340
        ldfd f1, [r2]
        mvfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C716_end
        .align 2
L1340:
        .word 0x40040000, 0x00000000
        .ltorg
C716_end:
        @ 717: MVFSZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1341
        ldfd f1, [r2]
        mvfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C717_end
        .align 2
L1341:
        .word 0x40040000, 0x00000000
        .ltorg
C717_end:
        @ 718: MVFD 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1342
        ldfd f1, [r2]
        mvfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C718_end
        .align 2
L1342:
        .word 0x40040000, 0x00000000
        .ltorg
C718_end:
        @ 719: MVFDP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1343
        ldfd f1, [r2]
        mvfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C719_end
        .align 2
L1343:
        .word 0x40040000, 0x00000000
        .ltorg
C719_end:
        @ 720: MVFDM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1344
        ldfd f1, [r2]
        mvfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C720_end
        .align 2
L1344:
        .word 0x40040000, 0x00000000
        .ltorg
C720_end:
        @ 721: MVFDZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1345
        ldfd f1, [r2]
        mvfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C721_end
        .align 2
L1345:
        .word 0x40040000, 0x00000000
        .ltorg
C721_end:
        @ 722: MVFE 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1346
        ldfd f1, [r2]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C722_end
        .align 2
L1346:
        .word 0x40040000, 0x00000000
        .ltorg
C722_end:
        @ 723: MVFEP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1347
        ldfd f1, [r2]
        mvfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C723_end
        .align 2
L1347:
        .word 0x40040000, 0x00000000
        .ltorg
C723_end:
        @ 724: MVFEM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1348
        ldfd f1, [r2]
        mvfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C724_end
        .align 2
L1348:
        .word 0x40040000, 0x00000000
        .ltorg
C724_end:
        @ 725: MVFEZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1349
        ldfd f1, [r2]
        mvfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C725_end
        .align 2
L1349:
        .word 0x40040000, 0x00000000
        .ltorg
C725_end:
        @ 726: MVFS 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1350
        ldfd f1, [r2]
        mvfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C726_end
        .align 2
L1350:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C726_end:
        @ 727: MVFSP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1351
        ldfd f1, [r2]
        mvfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C727_end
        .align 2
L1351:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C727_end:
        @ 728: MVFSM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1352
        ldfd f1, [r2]
        mvfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C728_end
        .align 2
L1352:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C728_end:
        @ 729: MVFSZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1353
        ldfd f1, [r2]
        mvfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C729_end
        .align 2
L1353:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C729_end:
        @ 730: MVFD 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1354
        ldfd f1, [r2]
        mvfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C730_end
        .align 2
L1354:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C730_end:
        @ 731: MVFDP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1355
        ldfd f1, [r2]
        mvfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C731_end
        .align 2
L1355:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C731_end:
        @ 732: MVFDM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1356
        ldfd f1, [r2]
        mvfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C732_end
        .align 2
L1356:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C732_end:
        @ 733: MVFDZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1357
        ldfd f1, [r2]
        mvfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C733_end
        .align 2
L1357:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C733_end:
        @ 734: MVFE 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1358
        ldfd f1, [r2]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C734_end
        .align 2
L1358:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C734_end:
        @ 735: MVFEP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1359
        ldfd f1, [r2]
        mvfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C735_end
        .align 2
L1359:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C735_end:
        @ 736: MVFEM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1360
        ldfd f1, [r2]
        mvfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C736_end
        .align 2
L1360:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C736_end:
        @ 737: MVFEZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1361
        ldfd f1, [r2]
        mvfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C737_end
        .align 2
L1361:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C737_end:
        @ 738: MVFS -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1362
        ldfs f1, [r2]
        mvfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C738_end
        .align 2
L1362:
        .word 0xC0E00000
        .ltorg
C738_end:
        @ 739: MVFSP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1363
        ldfs f1, [r2]
        mvfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C739_end
        .align 2
L1363:
        .word 0xC0E00000
        .ltorg
C739_end:
        @ 740: MVFSM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1364
        ldfs f1, [r2]
        mvfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C740_end
        .align 2
L1364:
        .word 0xC0E00000
        .ltorg
C740_end:
        @ 741: MVFSZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1365
        ldfs f1, [r2]
        mvfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C741_end
        .align 2
L1365:
        .word 0xC0E00000
        .ltorg
C741_end:
        @ 742: MVFD -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1366
        ldfs f1, [r2]
        mvfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C742_end
        .align 2
L1366:
        .word 0xC0E00000
        .ltorg
C742_end:
        @ 743: MVFDP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1367
        ldfs f1, [r2]
        mvfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C743_end
        .align 2
L1367:
        .word 0xC0E00000
        .ltorg
C743_end:
        @ 744: MVFDM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1368
        ldfs f1, [r2]
        mvfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C744_end
        .align 2
L1368:
        .word 0xC0E00000
        .ltorg
C744_end:
        @ 745: MVFDZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1369
        ldfs f1, [r2]
        mvfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C745_end
        .align 2
L1369:
        .word 0xC0E00000
        .ltorg
C745_end:
        @ 746: MVFE -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1370
        ldfs f1, [r2]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C746_end
        .align 2
L1370:
        .word 0xC0E00000
        .ltorg
C746_end:
        @ 747: MVFEP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1371
        ldfs f1, [r2]
        mvfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C747_end
        .align 2
L1371:
        .word 0xC0E00000
        .ltorg
C747_end:
        @ 748: MVFEM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1372
        ldfs f1, [r2]
        mvfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C748_end
        .align 2
L1372:
        .word 0xC0E00000
        .ltorg
C748_end:
        @ 749: MVFEZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1373
        ldfs f1, [r2]
        mvfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C749_end
        .align 2
L1373:
        .word 0xC0E00000
        .ltorg
C749_end:
        @ 750: MVFS extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1374
        ldfe f1, [r2]
        mvfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C750_end
        .align 2
L1374:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C750_end:
        @ 751: MVFSP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1375
        ldfe f1, [r2]
        mvfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C751_end
        .align 2
L1375:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C751_end:
        @ 752: MVFSM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1376
        ldfe f1, [r2]
        mvfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C752_end
        .align 2
L1376:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C752_end:
        @ 753: MVFSZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1377
        ldfe f1, [r2]
        mvfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C753_end
        .align 2
L1377:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C753_end:
        @ 754: MVFD extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1378
        ldfe f1, [r2]
        mvfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C754_end
        .align 2
L1378:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C754_end:
        @ 755: MVFDP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1379
        ldfe f1, [r2]
        mvfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C755_end
        .align 2
L1379:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C755_end:
        @ 756: MVFDM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1380
        ldfe f1, [r2]
        mvfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C756_end
        .align 2
L1380:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C756_end:
        @ 757: MVFDZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1381
        ldfe f1, [r2]
        mvfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C757_end
        .align 2
L1381:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C757_end:
        @ 758: MVFE extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1382
        ldfe f1, [r2]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C758_end
        .align 2
L1382:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C758_end:
        @ 759: MVFEP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1383
        ldfe f1, [r2]
        mvfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C759_end
        .align 2
L1383:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C759_end:
        @ 760: MVFEM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1384
        ldfe f1, [r2]
        mvfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C760_end
        .align 2
L1384:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C760_end:
        @ 761: MVFEZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1385
        ldfe f1, [r2]
        mvfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C761_end
        .align 2
L1385:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C761_end:
        @ 762: MVFS -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1386
        ldfd f1, [r2]
        mvfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C762_end
        .align 2
L1386:
        .word 0xFFF00000, 0x00000000
        .ltorg
C762_end:
        @ 763: MVFSP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1387
        ldfd f1, [r2]
        mvfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C763_end
        .align 2
L1387:
        .word 0xFFF00000, 0x00000000
        .ltorg
C763_end:
        @ 764: MVFSM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1388
        ldfd f1, [r2]
        mvfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C764_end
        .align 2
L1388:
        .word 0xFFF00000, 0x00000000
        .ltorg
C764_end:
        @ 765: MVFSZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1389
        ldfd f1, [r2]
        mvfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C765_end
        .align 2
L1389:
        .word 0xFFF00000, 0x00000000
        .ltorg
C765_end:
        @ 766: MVFD -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1390
        ldfd f1, [r2]
        mvfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C766_end
        .align 2
L1390:
        .word 0xFFF00000, 0x00000000
        .ltorg
C766_end:
        @ 767: MVFDP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1391
        ldfd f1, [r2]
        mvfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C767_end
        .align 2
L1391:
        .word 0xFFF00000, 0x00000000
        .ltorg
C767_end:
        @ 768: MVFDM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1392
        ldfd f1, [r2]
        mvfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C768_end
        .align 2
L1392:
        .word 0xFFF00000, 0x00000000
        .ltorg
C768_end:
        @ 769: MVFDZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1393
        ldfd f1, [r2]
        mvfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C769_end
        .align 2
L1393:
        .word 0xFFF00000, 0x00000000
        .ltorg
C769_end:
        @ 770: MVFE -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1394
        ldfd f1, [r2]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C770_end
        .align 2
L1394:
        .word 0xFFF00000, 0x00000000
        .ltorg
C770_end:
        @ 771: MVFEP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1395
        ldfd f1, [r2]
        mvfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C771_end
        .align 2
L1395:
        .word 0xFFF00000, 0x00000000
        .ltorg
C771_end:
        @ 772: MVFEM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1396
        ldfd f1, [r2]
        mvfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C772_end
        .align 2
L1396:
        .word 0xFFF00000, 0x00000000
        .ltorg
C772_end:
        @ 773: MVFEZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1397
        ldfd f1, [r2]
        mvfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C773_end
        .align 2
L1397:
        .word 0xFFF00000, 0x00000000
        .ltorg
C773_end:
        @ 774: MVFS signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1398
        ldfd f1, [r2]
        mvfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C774_end
        .align 2
L1398:
        .word 0x7FF00000, 0x00000001
        .ltorg
C774_end:
        @ 775: MVFSP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1399
        ldfd f1, [r2]
        mvfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C775_end
        .align 2
L1399:
        .word 0x7FF00000, 0x00000001
        .ltorg
C775_end:
        @ 776: MVFSM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1400
        ldfd f1, [r2]
        mvfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C776_end
        .align 2
L1400:
        .word 0x7FF00000, 0x00000001
        .ltorg
C776_end:
        @ 777: MVFSZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1401
        ldfd f1, [r2]
        mvfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C777_end
        .align 2
L1401:
        .word 0x7FF00000, 0x00000001
        .ltorg
C777_end:
        @ 778: MVFD signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1402
        ldfd f1, [r2]
        mvfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C778_end
        .align 2
L1402:
        .word 0x7FF00000, 0x00000001
        .ltorg
C778_end:
        @ 779: MVFDP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1403
        ldfd f1, [r2]
        mvfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C779_end
        .align 2
L1403:
        .word 0x7FF00000, 0x00000001
        .ltorg
C779_end:
        @ 780: MVFDM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1404
        ldfd f1, [r2]
        mvfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C780_end
        .align 2
L1404:
        .word 0x7FF00000, 0x00000001
        .ltorg
C780_end:
        @ 781: MVFDZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1405
        ldfd f1, [r2]
        mvfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C781_end
        .align 2
L1405:
        .word 0x7FF00000, 0x00000001
        .ltorg
C781_end:
        @ 782: MVFE signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1406
        ldfd f1, [r2]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C782_end
        .align 2
L1406:
        .word 0x7FF00000, 0x00000001
        .ltorg
C782_end:
        @ 783: MVFEP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1407
        ldfd f1, [r2]
        mvfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C783_end
        .align 2
L1407:
        .word 0x7FF00000, 0x00000001
        .ltorg
C783_end:
        @ 784: MVFEM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1408
        ldfd f1, [r2]
        mvfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C784_end
        .align 2
L1408:
        .word 0x7FF00000, 0x00000001
        .ltorg
C784_end:
        @ 785: MVFEZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1409
        ldfd f1, [r2]
        mvfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C785_end
        .align 2
L1409:
        .word 0x7FF00000, 0x00000001
        .ltorg
C785_end:
        @ 786: MVFS -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1410
        ldfd f1, [r2]
        mvfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C786_end
        .align 2
L1410:
        .word 0x80000000, 0x00000000
        .ltorg
C786_end:
        @ 787: MVFSP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1411
        ldfd f1, [r2]
        mvfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C787_end
        .align 2
L1411:
        .word 0x80000000, 0x00000000
        .ltorg
C787_end:
        @ 788: MVFSM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1412
        ldfd f1, [r2]
        mvfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C788_end
        .align 2
L1412:
        .word 0x80000000, 0x00000000
        .ltorg
C788_end:
        @ 789: MVFSZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1413
        ldfd f1, [r2]
        mvfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C789_end
        .align 2
L1413:
        .word 0x80000000, 0x00000000
        .ltorg
C789_end:
        @ 790: MVFD -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1414
        ldfd f1, [r2]
        mvfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C790_end
        .align 2
L1414:
        .word 0x80000000, 0x00000000
        .ltorg
C790_end:
        @ 791: MVFDP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1415
        ldfd f1, [r2]
        mvfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C791_end
        .align 2
L1415:
        .word 0x80000000, 0x00000000
        .ltorg
C791_end:
        @ 792: MVFDM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1416
        ldfd f1, [r2]
        mvfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C792_end
        .align 2
L1416:
        .word 0x80000000, 0x00000000
        .ltorg
C792_end:
        @ 793: MVFDZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1417
        ldfd f1, [r2]
        mvfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C793_end
        .align 2
L1417:
        .word 0x80000000, 0x00000000
        .ltorg
C793_end:
        @ 794: MVFE -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1418
        ldfd f1, [r2]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C794_end
        .align 2
L1418:
        .word 0x80000000, 0x00000000
        .ltorg
C794_end:
        @ 795: MVFEP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1419
        ldfd f1, [r2]
        mvfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C795_end
        .align 2
L1419:
        .word 0x80000000, 0x00000000
        .ltorg
C795_end:
        @ 796: MVFEM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1420
        ldfd f1, [r2]
        mvfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C796_end
        .align 2
L1420:
        .word 0x80000000, 0x00000000
        .ltorg
C796_end:
        @ 797: MVFEZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1421
        ldfd f1, [r2]
        mvfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C797_end
        .align 2
L1421:
        .word 0x80000000, 0x00000000
        .ltorg
C797_end:
        @ 798: MNFS 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1422
        ldfd f1, [r2]
        mnfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C798_end
        .align 2
L1422:
        .word 0x40000000, 0x00000000
        .ltorg
C798_end:
        @ 799: MNFSP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1423
        ldfd f1, [r2]
        mnfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C799_end
        .align 2
L1423:
        .word 0x40000000, 0x00000000
        .ltorg
C799_end:
        @ 800: MNFSM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1424
        ldfd f1, [r2]
        mnfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C800_end
        .align 2
L1424:
        .word 0x40000000, 0x00000000
        .ltorg
C800_end:
        @ 801: MNFSZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1425
        ldfd f1, [r2]
        mnfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C801_end
        .align 2
L1425:
        .word 0x40000000, 0x00000000
        .ltorg
C801_end:
        @ 802: MNFD 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1426
        ldfd f1, [r2]
        mnfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C802_end
        .align 2
L1426:
        .word 0x40000000, 0x00000000
        .ltorg
C802_end:
        @ 803: MNFDP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1427
        ldfd f1, [r2]
        mnfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C803_end
        .align 2
L1427:
        .word 0x40000000, 0x00000000
        .ltorg
C803_end:
        @ 804: MNFDM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1428
        ldfd f1, [r2]
        mnfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C804_end
        .align 2
L1428:
        .word 0x40000000, 0x00000000
        .ltorg
C804_end:
        @ 805: MNFDZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1429
        ldfd f1, [r2]
        mnfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C805_end
        .align 2
L1429:
        .word 0x40000000, 0x00000000
        .ltorg
C805_end:
        @ 806: MNFE 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1430
        ldfd f1, [r2]
        mnfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C806_end
        .align 2
L1430:
        .word 0x40000000, 0x00000000
        .ltorg
C806_end:
        @ 807: MNFEP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1431
        ldfd f1, [r2]
        mnfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C807_end
        .align 2
L1431:
        .word 0x40000000, 0x00000000
        .ltorg
C807_end:
        @ 808: MNFEM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1432
        ldfd f1, [r2]
        mnfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C808_end
        .align 2
L1432:
        .word 0x40000000, 0x00000000
        .ltorg
C808_end:
        @ 809: MNFEZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1433
        ldfd f1, [r2]
        mnfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C809_end
        .align 2
L1433:
        .word 0x40000000, 0x00000000
        .ltorg
C809_end:
        @ 810: MNFS 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1434
        ldfd f1, [r2]
        mnfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C810_end
        .align 2
L1434:
        .word 0x40040000, 0x00000000
        .ltorg
C810_end:
        @ 811: MNFSP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1435
        ldfd f1, [r2]
        mnfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C811_end
        .align 2
L1435:
        .word 0x40040000, 0x00000000
        .ltorg
C811_end:
        @ 812: MNFSM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1436
        ldfd f1, [r2]
        mnfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C812_end
        .align 2
L1436:
        .word 0x40040000, 0x00000000
        .ltorg
C812_end:
        @ 813: MNFSZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1437
        ldfd f1, [r2]
        mnfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C813_end
        .align 2
L1437:
        .word 0x40040000, 0x00000000
        .ltorg
C813_end:
        @ 814: MNFD 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1438
        ldfd f1, [r2]
        mnfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C814_end
        .align 2
L1438:
        .word 0x40040000, 0x00000000
        .ltorg
C814_end:
        @ 815: MNFDP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1439
        ldfd f1, [r2]
        mnfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C815_end
        .align 2
L1439:
        .word 0x40040000, 0x00000000
        .ltorg
C815_end:
        @ 816: MNFDM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1440
        ldfd f1, [r2]
        mnfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C816_end
        .align 2
L1440:
        .word 0x40040000, 0x00000000
        .ltorg
C816_end:
        @ 817: MNFDZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1441
        ldfd f1, [r2]
        mnfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C817_end
        .align 2
L1441:
        .word 0x40040000, 0x00000000
        .ltorg
C817_end:
        @ 818: MNFE 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1442
        ldfd f1, [r2]
        mnfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C818_end
        .align 2
L1442:
        .word 0x40040000, 0x00000000
        .ltorg
C818_end:
        @ 819: MNFEP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1443
        ldfd f1, [r2]
        mnfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C819_end
        .align 2
L1443:
        .word 0x40040000, 0x00000000
        .ltorg
C819_end:
        @ 820: MNFEM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1444
        ldfd f1, [r2]
        mnfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C820_end
        .align 2
L1444:
        .word 0x40040000, 0x00000000
        .ltorg
C820_end:
        @ 821: MNFEZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1445
        ldfd f1, [r2]
        mnfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C821_end
        .align 2
L1445:
        .word 0x40040000, 0x00000000
        .ltorg
C821_end:
        @ 822: MNFS 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1446
        ldfd f1, [r2]
        mnfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C822_end
        .align 2
L1446:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C822_end:
        @ 823: MNFSP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1447
        ldfd f1, [r2]
        mnfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C823_end
        .align 2
L1447:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C823_end:
        @ 824: MNFSM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1448
        ldfd f1, [r2]
        mnfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C824_end
        .align 2
L1448:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C824_end:
        @ 825: MNFSZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1449
        ldfd f1, [r2]
        mnfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C825_end
        .align 2
L1449:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C825_end:
        @ 826: MNFD 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1450
        ldfd f1, [r2]
        mnfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C826_end
        .align 2
L1450:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C826_end:
        @ 827: MNFDP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1451
        ldfd f1, [r2]
        mnfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C827_end
        .align 2
L1451:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C827_end:
        @ 828: MNFDM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1452
        ldfd f1, [r2]
        mnfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C828_end
        .align 2
L1452:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C828_end:
        @ 829: MNFDZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1453
        ldfd f1, [r2]
        mnfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C829_end
        .align 2
L1453:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C829_end:
        @ 830: MNFE 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1454
        ldfd f1, [r2]
        mnfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C830_end
        .align 2
L1454:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C830_end:
        @ 831: MNFEP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1455
        ldfd f1, [r2]
        mnfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C831_end
        .align 2
L1455:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C831_end:
        @ 832: MNFEM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1456
        ldfd f1, [r2]
        mnfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C832_end
        .align 2
L1456:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C832_end:
        @ 833: MNFEZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1457
        ldfd f1, [r2]
        mnfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C833_end
        .align 2
L1457:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C833_end:
        @ 834: MNFS -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1458
        ldfs f1, [r2]
        mnfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C834_end
        .align 2
L1458:
        .word 0xC0E00000
        .ltorg
C834_end:
        @ 835: MNFSP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1459
        ldfs f1, [r2]
        mnfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C835_end
        .align 2
L1459:
        .word 0xC0E00000
        .ltorg
C835_end:
        @ 836: MNFSM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1460
        ldfs f1, [r2]
        mnfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C836_end
        .align 2
L1460:
        .word 0xC0E00000
        .ltorg
C836_end:
        @ 837: MNFSZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1461
        ldfs f1, [r2]
        mnfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C837_end
        .align 2
L1461:
        .word 0xC0E00000
        .ltorg
C837_end:
        @ 838: MNFD -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1462
        ldfs f1, [r2]
        mnfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C838_end
        .align 2
L1462:
        .word 0xC0E00000
        .ltorg
C838_end:
        @ 839: MNFDP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1463
        ldfs f1, [r2]
        mnfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C839_end
        .align 2
L1463:
        .word 0xC0E00000
        .ltorg
C839_end:
        @ 840: MNFDM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1464
        ldfs f1, [r2]
        mnfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C840_end
        .align 2
L1464:
        .word 0xC0E00000
        .ltorg
C840_end:
        @ 841: MNFDZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1465
        ldfs f1, [r2]
        mnfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C841_end
        .align 2
L1465:
        .word 0xC0E00000
        .ltorg
C841_end:
        @ 842: MNFE -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1466
        ldfs f1, [r2]
        mnfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C842_end
        .align 2
L1466:
        .word 0xC0E00000
        .ltorg
C842_end:
        @ 843: MNFEP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1467
        ldfs f1, [r2]
        mnfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C843_end
        .align 2
L1467:
        .word 0xC0E00000
        .ltorg
C843_end:
        @ 844: MNFEM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1468
        ldfs f1, [r2]
        mnfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C844_end
        .align 2
L1468:
        .word 0xC0E00000
        .ltorg
C844_end:
        @ 845: MNFEZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1469
        ldfs f1, [r2]
        mnfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C845_end
        .align 2
L1469:
        .word 0xC0E00000
        .ltorg
C845_end:
        @ 846: MNFS extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1470
        ldfe f1, [r2]
        mnfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C846_end
        .align 2
L1470:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C846_end:
        @ 847: MNFSP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1471
        ldfe f1, [r2]
        mnfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C847_end
        .align 2
L1471:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C847_end:
        @ 848: MNFSM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1472
        ldfe f1, [r2]
        mnfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C848_end
        .align 2
L1472:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C848_end:
        @ 849: MNFSZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1473
        ldfe f1, [r2]
        mnfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C849_end
        .align 2
L1473:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C849_end:
        @ 850: MNFD extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1474
        ldfe f1, [r2]
        mnfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C850_end
        .align 2
L1474:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C850_end:
        @ 851: MNFDP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1475
        ldfe f1, [r2]
        mnfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C851_end
        .align 2
L1475:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C851_end:
        @ 852: MNFDM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1476
        ldfe f1, [r2]
        mnfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C852_end
        .align 2
L1476:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C852_end:
        @ 853: MNFDZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1477
        ldfe f1, [r2]
        mnfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C853_end
        .align 2
L1477:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C853_end:
        @ 854: MNFE extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1478
        ldfe f1, [r2]
        mnfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C854_end
        .align 2
L1478:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C854_end:
        @ 855: MNFEP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1479
        ldfe f1, [r2]
        mnfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C855_end
        .align 2
L1479:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C855_end:
        @ 856: MNFEM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1480
        ldfe f1, [r2]
        mnfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C856_end
        .align 2
L1480:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C856_end:
        @ 857: MNFEZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1481
        ldfe f1, [r2]
        mnfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C857_end
        .align 2
L1481:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C857_end:
        @ 858: MNFS -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1482
        ldfd f1, [r2]
        mnfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C858_end
        .align 2
L1482:
        .word 0xFFF00000, 0x00000000
        .ltorg
C858_end:
        @ 859: MNFSP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1483
        ldfd f1, [r2]
        mnfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C859_end
        .align 2
L1483:
        .word 0xFFF00000, 0x00000000
        .ltorg
C859_end:
        @ 860: MNFSM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1484
        ldfd f1, [r2]
        mnfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C860_end
        .align 2
L1484:
        .word 0xFFF00000, 0x00000000
        .ltorg
C860_end:
        @ 861: MNFSZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1485
        ldfd f1, [r2]
        mnfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C861_end
        .align 2
L1485:
        .word 0xFFF00000, 0x00000000
        .ltorg
C861_end:
        @ 862: MNFD -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1486
        ldfd f1, [r2]
        mnfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C862_end
        .align 2
L1486:
        .word 0xFFF00000, 0x00000000
        .ltorg
C862_end:
        @ 863: MNFDP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1487
        ldfd f1, [r2]
        mnfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C863_end
        .align 2
L1487:
        .word 0xFFF00000, 0x00000000
        .ltorg
C863_end:
        @ 864: MNFDM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1488
        ldfd f1, [r2]
        mnfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C864_end
        .align 2
L1488:
        .word 0xFFF00000, 0x00000000
        .ltorg
C864_end:
        @ 865: MNFDZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1489
        ldfd f1, [r2]
        mnfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C865_end
        .align 2
L1489:
        .word 0xFFF00000, 0x00000000
        .ltorg
C865_end:
        @ 866: MNFE -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1490
        ldfd f1, [r2]
        mnfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C866_end
        .align 2
L1490:
        .word 0xFFF00000, 0x00000000
        .ltorg
C866_end:
        @ 867: MNFEP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1491
        ldfd f1, [r2]
        mnfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C867_end
        .align 2
L1491:
        .word 0xFFF00000, 0x00000000
        .ltorg
C867_end:
        @ 868: MNFEM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1492
        ldfd f1, [r2]
        mnfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C868_end
        .align 2
L1492:
        .word 0xFFF00000, 0x00000000
        .ltorg
C868_end:
        @ 869: MNFEZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1493
        ldfd f1, [r2]
        mnfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C869_end
        .align 2
L1493:
        .word 0xFFF00000, 0x00000000
        .ltorg
C869_end:
        @ 870: MNFS signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1494
        ldfd f1, [r2]
        mnfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C870_end
        .align 2
L1494:
        .word 0x7FF00000, 0x00000001
        .ltorg
C870_end:
        @ 871: MNFSP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1495
        ldfd f1, [r2]
        mnfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C871_end
        .align 2
L1495:
        .word 0x7FF00000, 0x00000001
        .ltorg
C871_end:
        @ 872: MNFSM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1496
        ldfd f1, [r2]
        mnfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C872_end
        .align 2
L1496:
        .word 0x7FF00000, 0x00000001
        .ltorg
C872_end:
        @ 873: MNFSZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1497
        ldfd f1, [r2]
        mnfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C873_end
        .align 2
L1497:
        .word 0x7FF00000, 0x00000001
        .ltorg
C873_end:
        @ 874: MNFD signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1498
        ldfd f1, [r2]
        mnfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C874_end
        .align 2
L1498:
        .word 0x7FF00000, 0x00000001
        .ltorg
C874_end:
        @ 875: MNFDP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1499
        ldfd f1, [r2]
        mnfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C875_end
        .align 2
L1499:
        .word 0x7FF00000, 0x00000001
        .ltorg
C875_end:
        @ 876: MNFDM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1500
        ldfd f1, [r2]
        mnfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C876_end
        .align 2
L1500:
        .word 0x7FF00000, 0x00000001
        .ltorg
C876_end:
        @ 877: MNFDZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1501
        ldfd f1, [r2]
        mnfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C877_end
        .align 2
L1501:
        .word 0x7FF00000, 0x00000001
        .ltorg
C877_end:
        @ 878: MNFE signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1502
        ldfd f1, [r2]
        mnfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C878_end
        .align 2
L1502:
        .word 0x7FF00000, 0x00000001
        .ltorg
C878_end:
        @ 879: MNFEP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1503
        ldfd f1, [r2]
        mnfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C879_end
        .align 2
L1503:
        .word 0x7FF00000, 0x00000001
        .ltorg
C879_end:
        @ 880: MNFEM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1504
        ldfd f1, [r2]
        mnfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C880_end
        .align 2
L1504:
        .word 0x7FF00000, 0x00000001
        .ltorg
C880_end:
        @ 881: MNFEZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1505
        ldfd f1, [r2]
        mnfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C881_end
        .align 2
L1505:
        .word 0x7FF00000, 0x00000001
        .ltorg
C881_end:
        @ 882: MNFS -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1506
        ldfd f1, [r2]
        mnfs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C882_end
        .align 2
L1506:
        .word 0x80000000, 0x00000000
        .ltorg
C882_end:
        @ 883: MNFSP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1507
        ldfd f1, [r2]
        mnfsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C883_end
        .align 2
L1507:
        .word 0x80000000, 0x00000000
        .ltorg
C883_end:
        @ 884: MNFSM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1508
        ldfd f1, [r2]
        mnfsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C884_end
        .align 2
L1508:
        .word 0x80000000, 0x00000000
        .ltorg
C884_end:
        @ 885: MNFSZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1509
        ldfd f1, [r2]
        mnfsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C885_end
        .align 2
L1509:
        .word 0x80000000, 0x00000000
        .ltorg
C885_end:
        @ 886: MNFD -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1510
        ldfd f1, [r2]
        mnfd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C886_end
        .align 2
L1510:
        .word 0x80000000, 0x00000000
        .ltorg
C886_end:
        @ 887: MNFDP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1511
        ldfd f1, [r2]
        mnfdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C887_end
        .align 2
L1511:
        .word 0x80000000, 0x00000000
        .ltorg
C887_end:
        @ 888: MNFDM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1512
        ldfd f1, [r2]
        mnfdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C888_end
        .align 2
L1512:
        .word 0x80000000, 0x00000000
        .ltorg
C888_end:
        @ 889: MNFDZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1513
        ldfd f1, [r2]
        mnfdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C889_end
        .align 2
L1513:
        .word 0x80000000, 0x00000000
        .ltorg
C889_end:
        @ 890: MNFE -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1514
        ldfd f1, [r2]
        mnfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C890_end
        .align 2
L1514:
        .word 0x80000000, 0x00000000
        .ltorg
C890_end:
        @ 891: MNFEP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1515
        ldfd f1, [r2]
        mnfep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C891_end
        .align 2
L1515:
        .word 0x80000000, 0x00000000
        .ltorg
C891_end:
        @ 892: MNFEM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1516
        ldfd f1, [r2]
        mnfem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C892_end
        .align 2
L1516:
        .word 0x80000000, 0x00000000
        .ltorg
C892_end:
        @ 893: MNFEZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1517
        ldfd f1, [r2]
        mnfez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C893_end
        .align 2
L1517:
        .word 0x80000000, 0x00000000
        .ltorg
C893_end:
        @ 894: ABSS 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1518
        ldfd f1, [r2]
        abss f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C894_end
        .align 2
L1518:
        .word 0x40000000, 0x00000000
        .ltorg
C894_end:
        @ 895: ABSSP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1519
        ldfd f1, [r2]
        abssp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C895_end
        .align 2
L1519:
        .word 0x40000000, 0x00000000
        .ltorg
C895_end:
        @ 896: ABSSM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1520
        ldfd f1, [r2]
        abssm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C896_end
        .align 2
L1520:
        .word 0x40000000, 0x00000000
        .ltorg
C896_end:
        @ 897: ABSSZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1521
        ldfd f1, [r2]
        abssz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C897_end
        .align 2
L1521:
        .word 0x40000000, 0x00000000
        .ltorg
C897_end:
        @ 898: ABSD 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1522
        ldfd f1, [r2]
        absd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C898_end
        .align 2
L1522:
        .word 0x40000000, 0x00000000
        .ltorg
C898_end:
        @ 899: ABSDP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1523
        ldfd f1, [r2]
        absdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C899_end
        .align 2
L1523:
        .word 0x40000000, 0x00000000
        .ltorg
C899_end:
        @ 900: ABSDM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1524
        ldfd f1, [r2]
        absdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C900_end
        .align 2
L1524:
        .word 0x40000000, 0x00000000
        .ltorg
C900_end:
        @ 901: ABSDZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1525
        ldfd f1, [r2]
        absdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C901_end
        .align 2
L1525:
        .word 0x40000000, 0x00000000
        .ltorg
C901_end:
        @ 902: ABSE 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1526
        ldfd f1, [r2]
        abse f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C902_end
        .align 2
L1526:
        .word 0x40000000, 0x00000000
        .ltorg
C902_end:
        @ 903: ABSEP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1527
        ldfd f1, [r2]
        absep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C903_end
        .align 2
L1527:
        .word 0x40000000, 0x00000000
        .ltorg
C903_end:
        @ 904: ABSEM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1528
        ldfd f1, [r2]
        absem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C904_end
        .align 2
L1528:
        .word 0x40000000, 0x00000000
        .ltorg
C904_end:
        @ 905: ABSEZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1529
        ldfd f1, [r2]
        absez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C905_end
        .align 2
L1529:
        .word 0x40000000, 0x00000000
        .ltorg
C905_end:
        @ 906: ABSS 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1530
        ldfd f1, [r2]
        abss f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C906_end
        .align 2
L1530:
        .word 0x40040000, 0x00000000
        .ltorg
C906_end:
        @ 907: ABSSP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1531
        ldfd f1, [r2]
        abssp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C907_end
        .align 2
L1531:
        .word 0x40040000, 0x00000000
        .ltorg
C907_end:
        @ 908: ABSSM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1532
        ldfd f1, [r2]
        abssm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C908_end
        .align 2
L1532:
        .word 0x40040000, 0x00000000
        .ltorg
C908_end:
        @ 909: ABSSZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1533
        ldfd f1, [r2]
        abssz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C909_end
        .align 2
L1533:
        .word 0x40040000, 0x00000000
        .ltorg
C909_end:
        @ 910: ABSD 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1534
        ldfd f1, [r2]
        absd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C910_end
        .align 2
L1534:
        .word 0x40040000, 0x00000000
        .ltorg
C910_end:
        @ 911: ABSDP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1535
        ldfd f1, [r2]
        absdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C911_end
        .align 2
L1535:
        .word 0x40040000, 0x00000000
        .ltorg
C911_end:
        @ 912: ABSDM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1536
        ldfd f1, [r2]
        absdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C912_end
        .align 2
L1536:
        .word 0x40040000, 0x00000000
        .ltorg
C912_end:
        @ 913: ABSDZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1537
        ldfd f1, [r2]
        absdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C913_end
        .align 2
L1537:
        .word 0x40040000, 0x00000000
        .ltorg
C913_end:
        @ 914: ABSE 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1538
        ldfd f1, [r2]
        abse f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C914_end
        .align 2
L1538:
        .word 0x40040000, 0x00000000
        .ltorg
C914_end:
        @ 915: ABSEP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1539
        ldfd f1, [r2]
        absep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C915_end
        .align 2
L1539:
        .word 0x40040000, 0x00000000
        .ltorg
C915_end:
        @ 916: ABSEM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1540
        ldfd f1, [r2]
        absem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C916_end
        .align 2
L1540:
        .word 0x40040000, 0x00000000
        .ltorg
C916_end:
        @ 917: ABSEZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1541
        ldfd f1, [r2]
        absez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C917_end
        .align 2
L1541:
        .word 0x40040000, 0x00000000
        .ltorg
C917_end:
        @ 918: ABSS 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1542
        ldfd f1, [r2]
        abss f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C918_end
        .align 2
L1542:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C918_end:
        @ 919: ABSSP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1543
        ldfd f1, [r2]
        abssp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C919_end
        .align 2
L1543:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C919_end:
        @ 920: ABSSM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1544
        ldfd f1, [r2]
        abssm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C920_end
        .align 2
L1544:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C920_end:
        @ 921: ABSSZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1545
        ldfd f1, [r2]
        abssz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C921_end
        .align 2
L1545:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C921_end:
        @ 922: ABSD 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1546
        ldfd f1, [r2]
        absd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C922_end
        .align 2
L1546:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C922_end:
        @ 923: ABSDP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1547
        ldfd f1, [r2]
        absdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C923_end
        .align 2
L1547:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C923_end:
        @ 924: ABSDM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1548
        ldfd f1, [r2]
        absdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C924_end
        .align 2
L1548:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C924_end:
        @ 925: ABSDZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1549
        ldfd f1, [r2]
        absdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C925_end
        .align 2
L1549:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C925_end:
        @ 926: ABSE 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1550
        ldfd f1, [r2]
        abse f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C926_end
        .align 2
L1550:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C926_end:
        @ 927: ABSEP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1551
        ldfd f1, [r2]
        absep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C927_end
        .align 2
L1551:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C927_end:
        @ 928: ABSEM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1552
        ldfd f1, [r2]
        absem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C928_end
        .align 2
L1552:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C928_end:
        @ 929: ABSEZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1553
        ldfd f1, [r2]
        absez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C929_end
        .align 2
L1553:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C929_end:
        @ 930: ABSS -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1554
        ldfs f1, [r2]
        abss f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C930_end
        .align 2
L1554:
        .word 0xC0E00000
        .ltorg
C930_end:
        @ 931: ABSSP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1555
        ldfs f1, [r2]
        abssp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C931_end
        .align 2
L1555:
        .word 0xC0E00000
        .ltorg
C931_end:
        @ 932: ABSSM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1556
        ldfs f1, [r2]
        abssm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C932_end
        .align 2
L1556:
        .word 0xC0E00000
        .ltorg
C932_end:
        @ 933: ABSSZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1557
        ldfs f1, [r2]
        abssz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C933_end
        .align 2
L1557:
        .word 0xC0E00000
        .ltorg
C933_end:
        @ 934: ABSD -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1558
        ldfs f1, [r2]
        absd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C934_end
        .align 2
L1558:
        .word 0xC0E00000
        .ltorg
C934_end:
        @ 935: ABSDP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1559
        ldfs f1, [r2]
        absdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C935_end
        .align 2
L1559:
        .word 0xC0E00000
        .ltorg
C935_end:
        @ 936: ABSDM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1560
        ldfs f1, [r2]
        absdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C936_end
        .align 2
L1560:
        .word 0xC0E00000
        .ltorg
C936_end:
        @ 937: ABSDZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1561
        ldfs f1, [r2]
        absdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C937_end
        .align 2
L1561:
        .word 0xC0E00000
        .ltorg
C937_end:
        @ 938: ABSE -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1562
        ldfs f1, [r2]
        abse f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C938_end
        .align 2
L1562:
        .word 0xC0E00000
        .ltorg
C938_end:
        @ 939: ABSEP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1563
        ldfs f1, [r2]
        absep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C939_end
        .align 2
L1563:
        .word 0xC0E00000
        .ltorg
C939_end:
        @ 940: ABSEM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1564
        ldfs f1, [r2]
        absem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C940_end
        .align 2
L1564:
        .word 0xC0E00000
        .ltorg
C940_end:
        @ 941: ABSEZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1565
        ldfs f1, [r2]
        absez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C941_end
        .align 2
L1565:
        .word 0xC0E00000
        .ltorg
C941_end:
        @ 942: ABSS extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1566
        ldfe f1, [r2]
        abss f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C942_end
        .align 2
L1566:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C942_end:
        @ 943: ABSSP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1567
        ldfe f1, [r2]
        abssp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C943_end
        .align 2
L1567:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C943_end:
        @ 944: ABSSM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1568
        ldfe f1, [r2]
        abssm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C944_end
        .align 2
L1568:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C944_end:
        @ 945: ABSSZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1569
        ldfe f1, [r2]
        abssz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C945_end
        .align 2
L1569:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C945_end:
        @ 946: ABSD extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1570
        ldfe f1, [r2]
        absd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C946_end
        .align 2
L1570:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C946_end:
        @ 947: ABSDP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1571
        ldfe f1, [r2]
        absdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C947_end
        .align 2
L1571:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C947_end:
        @ 948: ABSDM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1572
        ldfe f1, [r2]
        absdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C948_end
        .align 2
L1572:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C948_end:
        @ 949: ABSDZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1573
        ldfe f1, [r2]
        absdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C949_end
        .align 2
L1573:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C949_end:
        @ 950: ABSE extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1574
        ldfe f1, [r2]
        abse f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C950_end
        .align 2
L1574:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C950_end:
        @ 951: ABSEP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1575
        ldfe f1, [r2]
        absep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C951_end
        .align 2
L1575:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C951_end:
        @ 952: ABSEM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1576
        ldfe f1, [r2]
        absem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C952_end
        .align 2
L1576:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C952_end:
        @ 953: ABSEZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1577
        ldfe f1, [r2]
        absez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C953_end
        .align 2
L1577:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C953_end:
        @ 954: ABSS -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1578
        ldfd f1, [r2]
        abss f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C954_end
        .align 2
L1578:
        .word 0xFFF00000, 0x00000000
        .ltorg
C954_end:
        @ 955: ABSSP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1579
        ldfd f1, [r2]
        abssp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C955_end
        .align 2
L1579:
        .word 0xFFF00000, 0x00000000
        .ltorg
C955_end:
        @ 956: ABSSM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1580
        ldfd f1, [r2]
        abssm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C956_end
        .align 2
L1580:
        .word 0xFFF00000, 0x00000000
        .ltorg
C956_end:
        @ 957: ABSSZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1581
        ldfd f1, [r2]
        abssz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C957_end
        .align 2
L1581:
        .word 0xFFF00000, 0x00000000
        .ltorg
C957_end:
        @ 958: ABSD -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1582
        ldfd f1, [r2]
        absd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C958_end
        .align 2
L1582:
        .word 0xFFF00000, 0x00000000
        .ltorg
C958_end:
        @ 959: ABSDP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1583
        ldfd f1, [r2]
        absdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C959_end
        .align 2
L1583:
        .word 0xFFF00000, 0x00000000
        .ltorg
C959_end:
        @ 960: ABSDM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1584
        ldfd f1, [r2]
        absdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C960_end
        .align 2
L1584:
        .word 0xFFF00000, 0x00000000
        .ltorg
C960_end:
        @ 961: ABSDZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1585
        ldfd f1, [r2]
        absdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C961_end
        .align 2
L1585:
        .word 0xFFF00000, 0x00000000
        .ltorg
C961_end:
        @ 962: ABSE -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1586
        ldfd f1, [r2]
        abse f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C962_end
        .align 2
L1586:
        .word 0xFFF00000, 0x00000000
        .ltorg
C962_end:
        @ 963: ABSEP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1587
        ldfd f1, [r2]
        absep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C963_end
        .align 2
L1587:
        .word 0xFFF00000, 0x00000000
        .ltorg
C963_end:
        @ 964: ABSEM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1588
        ldfd f1, [r2]
        absem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C964_end
        .align 2
L1588:
        .word 0xFFF00000, 0x00000000
        .ltorg
C964_end:
        @ 965: ABSEZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1589
        ldfd f1, [r2]
        absez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C965_end
        .align 2
L1589:
        .word 0xFFF00000, 0x00000000
        .ltorg
C965_end:
        @ 966: ABSS signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1590
        ldfd f1, [r2]
        abss f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C966_end
        .align 2
L1590:
        .word 0x7FF00000, 0x00000001
        .ltorg
C966_end:
        @ 967: ABSSP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1591
        ldfd f1, [r2]
        abssp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C967_end
        .align 2
L1591:
        .word 0x7FF00000, 0x00000001
        .ltorg
C967_end:
        @ 968: ABSSM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1592
        ldfd f1, [r2]
        abssm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C968_end
        .align 2
L1592:
        .word 0x7FF00000, 0x00000001
        .ltorg
C968_end:
        @ 969: ABSSZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1593
        ldfd f1, [r2]
        abssz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C969_end
        .align 2
L1593:
        .word 0x7FF00000, 0x00000001
        .ltorg
C969_end:
        @ 970: ABSD signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1594
        ldfd f1, [r2]
        absd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C970_end
        .align 2
L1594:
        .word 0x7FF00000, 0x00000001
        .ltorg
C970_end:
        @ 971: ABSDP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1595
        ldfd f1, [r2]
        absdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C971_end
        .align 2
L1595:
        .word 0x7FF00000, 0x00000001
        .ltorg
C971_end:
        @ 972: ABSDM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1596
        ldfd f1, [r2]
        absdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C972_end
        .align 2
L1596:
        .word 0x7FF00000, 0x00000001
        .ltorg
C972_end:
        @ 973: ABSDZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1597
        ldfd f1, [r2]
        absdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C973_end
        .align 2
L1597:
        .word 0x7FF00000, 0x00000001
        .ltorg
C973_end:
        @ 974: ABSE signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1598
        ldfd f1, [r2]
        abse f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C974_end
        .align 2
L1598:
        .word 0x7FF00000, 0x00000001
        .ltorg
C974_end:
        @ 975: ABSEP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1599
        ldfd f1, [r2]
        absep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C975_end
        .align 2
L1599:
        .word 0x7FF00000, 0x00000001
        .ltorg
C975_end:
        @ 976: ABSEM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1600
        ldfd f1, [r2]
        absem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C976_end
        .align 2
L1600:
        .word 0x7FF00000, 0x00000001
        .ltorg
C976_end:
        @ 977: ABSEZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1601
        ldfd f1, [r2]
        absez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C977_end
        .align 2
L1601:
        .word 0x7FF00000, 0x00000001
        .ltorg
C977_end:
        @ 978: ABSS -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1602
        ldfd f1, [r2]
        abss f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C978_end
        .align 2
L1602:
        .word 0x80000000, 0x00000000
        .ltorg
C978_end:
        @ 979: ABSSP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1603
        ldfd f1, [r2]
        abssp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C979_end
        .align 2
L1603:
        .word 0x80000000, 0x00000000
        .ltorg
C979_end:
        @ 980: ABSSM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1604
        ldfd f1, [r2]
        abssm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C980_end
        .align 2
L1604:
        .word 0x80000000, 0x00000000
        .ltorg
C980_end:
        @ 981: ABSSZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1605
        ldfd f1, [r2]
        abssz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C981_end
        .align 2
L1605:
        .word 0x80000000, 0x00000000
        .ltorg
C981_end:
        @ 982: ABSD -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1606
        ldfd f1, [r2]
        absd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C982_end
        .align 2
L1606:
        .word 0x80000000, 0x00000000
        .ltorg
C982_end:
        @ 983: ABSDP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1607
        ldfd f1, [r2]
        absdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C983_end
        .align 2
L1607:
        .word 0x80000000, 0x00000000
        .ltorg
C983_end:
        @ 984: ABSDM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1608
        ldfd f1, [r2]
        absdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C984_end
        .align 2
L1608:
        .word 0x80000000, 0x00000000
        .ltorg
C984_end:
        @ 985: ABSDZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1609
        ldfd f1, [r2]
        absdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C985_end
        .align 2
L1609:
        .word 0x80000000, 0x00000000
        .ltorg
C985_end:
        @ 986: ABSE -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1610
        ldfd f1, [r2]
        abse f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C986_end
        .align 2
L1610:
        .word 0x80000000, 0x00000000
        .ltorg
C986_end:
        @ 987: ABSEP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1611
        ldfd f1, [r2]
        absep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C987_end
        .align 2
L1611:
        .word 0x80000000, 0x00000000
        .ltorg
C987_end:
        @ 988: ABSEM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1612
        ldfd f1, [r2]
        absem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C988_end
        .align 2
L1612:
        .word 0x80000000, 0x00000000
        .ltorg
C988_end:
        @ 989: ABSEZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1613
        ldfd f1, [r2]
        absez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C989_end
        .align 2
L1613:
        .word 0x80000000, 0x00000000
        .ltorg
C989_end:
        @ 990: RNDS 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1614
        ldfd f1, [r2]
        rnds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C990_end
        .align 2
L1614:
        .word 0x40000000, 0x00000000
        .ltorg
C990_end:
        @ 991: RNDSP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1615
        ldfd f1, [r2]
        rndsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C991_end
        .align 2
L1615:
        .word 0x40000000, 0x00000000
        .ltorg
C991_end:
        @ 992: RNDSM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1616
        ldfd f1, [r2]
        rndsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C992_end
        .align 2
L1616:
        .word 0x40000000, 0x00000000
        .ltorg
C992_end:
        @ 993: RNDSZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1617
        ldfd f1, [r2]
        rndsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C993_end
        .align 2
L1617:
        .word 0x40000000, 0x00000000
        .ltorg
C993_end:
        @ 994: RNDD 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1618
        ldfd f1, [r2]
        rndd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C994_end
        .align 2
L1618:
        .word 0x40000000, 0x00000000
        .ltorg
C994_end:
        @ 995: RNDDP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1619
        ldfd f1, [r2]
        rnddp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C995_end
        .align 2
L1619:
        .word 0x40000000, 0x00000000
        .ltorg
C995_end:
        @ 996: RNDDM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1620
        ldfd f1, [r2]
        rnddm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C996_end
        .align 2
L1620:
        .word 0x40000000, 0x00000000
        .ltorg
C996_end:
        @ 997: RNDDZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1621
        ldfd f1, [r2]
        rnddz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C997_end
        .align 2
L1621:
        .word 0x40000000, 0x00000000
        .ltorg
C997_end:
        @ 998: RNDE 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1622
        ldfd f1, [r2]
        rnde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C998_end
        .align 2
L1622:
        .word 0x40000000, 0x00000000
        .ltorg
C998_end:
        @ 999: RNDEP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1623
        ldfd f1, [r2]
        rndep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C999_end
        .align 2
L1623:
        .word 0x40000000, 0x00000000
        .ltorg
C999_end:
        @ 1000: RNDEM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1624
        ldfd f1, [r2]
        rndem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1000_end
        .align 2
L1624:
        .word 0x40000000, 0x00000000
        .ltorg
C1000_end:
        @ 1001: RNDEZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1625
        ldfd f1, [r2]
        rndez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1001_end
        .align 2
L1625:
        .word 0x40000000, 0x00000000
        .ltorg
C1001_end:
        @ 1002: RNDS 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1626
        ldfd f1, [r2]
        rnds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1002_end
        .align 2
L1626:
        .word 0x40040000, 0x00000000
        .ltorg
C1002_end:
        @ 1003: RNDSP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1627
        ldfd f1, [r2]
        rndsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1003_end
        .align 2
L1627:
        .word 0x40040000, 0x00000000
        .ltorg
C1003_end:
        @ 1004: RNDSM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1628
        ldfd f1, [r2]
        rndsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1004_end
        .align 2
L1628:
        .word 0x40040000, 0x00000000
        .ltorg
C1004_end:
        @ 1005: RNDSZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1629
        ldfd f1, [r2]
        rndsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1005_end
        .align 2
L1629:
        .word 0x40040000, 0x00000000
        .ltorg
C1005_end:
        @ 1006: RNDD 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1630
        ldfd f1, [r2]
        rndd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1006_end
        .align 2
L1630:
        .word 0x40040000, 0x00000000
        .ltorg
C1006_end:
        @ 1007: RNDDP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1631
        ldfd f1, [r2]
        rnddp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1007_end
        .align 2
L1631:
        .word 0x40040000, 0x00000000
        .ltorg
C1007_end:
        @ 1008: RNDDM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1632
        ldfd f1, [r2]
        rnddm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1008_end
        .align 2
L1632:
        .word 0x40040000, 0x00000000
        .ltorg
C1008_end:
        @ 1009: RNDDZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1633
        ldfd f1, [r2]
        rnddz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1009_end
        .align 2
L1633:
        .word 0x40040000, 0x00000000
        .ltorg
C1009_end:
        @ 1010: RNDE 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1634
        ldfd f1, [r2]
        rnde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1010_end
        .align 2
L1634:
        .word 0x40040000, 0x00000000
        .ltorg
C1010_end:
        @ 1011: RNDEP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1635
        ldfd f1, [r2]
        rndep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1011_end
        .align 2
L1635:
        .word 0x40040000, 0x00000000
        .ltorg
C1011_end:
        @ 1012: RNDEM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1636
        ldfd f1, [r2]
        rndem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1012_end
        .align 2
L1636:
        .word 0x40040000, 0x00000000
        .ltorg
C1012_end:
        @ 1013: RNDEZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1637
        ldfd f1, [r2]
        rndez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1013_end
        .align 2
L1637:
        .word 0x40040000, 0x00000000
        .ltorg
C1013_end:
        @ 1014: RNDS 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1638
        ldfd f1, [r2]
        rnds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1014_end
        .align 2
L1638:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1014_end:
        @ 1015: RNDSP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1639
        ldfd f1, [r2]
        rndsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1015_end
        .align 2
L1639:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1015_end:
        @ 1016: RNDSM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1640
        ldfd f1, [r2]
        rndsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1016_end
        .align 2
L1640:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1016_end:
        @ 1017: RNDSZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1641
        ldfd f1, [r2]
        rndsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1017_end
        .align 2
L1641:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1017_end:
        @ 1018: RNDD 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1642
        ldfd f1, [r2]
        rndd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1018_end
        .align 2
L1642:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1018_end:
        @ 1019: RNDDP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1643
        ldfd f1, [r2]
        rnddp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1019_end
        .align 2
L1643:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1019_end:
        @ 1020: RNDDM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1644
        ldfd f1, [r2]
        rnddm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1020_end
        .align 2
L1644:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1020_end:
        @ 1021: RNDDZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1645
        ldfd f1, [r2]
        rnddz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1021_end
        .align 2
L1645:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1021_end:
        @ 1022: RNDE 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1646
        ldfd f1, [r2]
        rnde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1022_end
        .align 2
L1646:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1022_end:
        @ 1023: RNDEP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1647
        ldfd f1, [r2]
        rndep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1023_end
        .align 2
L1647:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1023_end:
        @ 1024: RNDEM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1648
        ldfd f1, [r2]
        rndem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1024_end
        .align 2
L1648:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1024_end:
        @ 1025: RNDEZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1649
        ldfd f1, [r2]
        rndez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1025_end
        .align 2
L1649:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1025_end:
        @ 1026: RNDS -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1650
        ldfs f1, [r2]
        rnds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1026_end
        .align 2
L1650:
        .word 0xC0E00000
        .ltorg
C1026_end:
        @ 1027: RNDSP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1651
        ldfs f1, [r2]
        rndsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1027_end
        .align 2
L1651:
        .word 0xC0E00000
        .ltorg
C1027_end:
        @ 1028: RNDSM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1652
        ldfs f1, [r2]
        rndsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1028_end
        .align 2
L1652:
        .word 0xC0E00000
        .ltorg
C1028_end:
        @ 1029: RNDSZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1653
        ldfs f1, [r2]
        rndsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1029_end
        .align 2
L1653:
        .word 0xC0E00000
        .ltorg
C1029_end:
        @ 1030: RNDD -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1654
        ldfs f1, [r2]
        rndd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1030_end
        .align 2
L1654:
        .word 0xC0E00000
        .ltorg
C1030_end:
        @ 1031: RNDDP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1655
        ldfs f1, [r2]
        rnddp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1031_end
        .align 2
L1655:
        .word 0xC0E00000
        .ltorg
C1031_end:
        @ 1032: RNDDM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1656
        ldfs f1, [r2]
        rnddm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1032_end
        .align 2
L1656:
        .word 0xC0E00000
        .ltorg
C1032_end:
        @ 1033: RNDDZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1657
        ldfs f1, [r2]
        rnddz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1033_end
        .align 2
L1657:
        .word 0xC0E00000
        .ltorg
C1033_end:
        @ 1034: RNDE -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1658
        ldfs f1, [r2]
        rnde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1034_end
        .align 2
L1658:
        .word 0xC0E00000
        .ltorg
C1034_end:
        @ 1035: RNDEP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1659
        ldfs f1, [r2]
        rndep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1035_end
        .align 2
L1659:
        .word 0xC0E00000
        .ltorg
C1035_end:
        @ 1036: RNDEM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1660
        ldfs f1, [r2]
        rndem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1036_end
        .align 2
L1660:
        .word 0xC0E00000
        .ltorg
C1036_end:
        @ 1037: RNDEZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1661
        ldfs f1, [r2]
        rndez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1037_end
        .align 2
L1661:
        .word 0xC0E00000
        .ltorg
C1037_end:
        @ 1038: RNDS extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1662
        ldfe f1, [r2]
        rnds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1038_end
        .align 2
L1662:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1038_end:
        @ 1039: RNDSP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1663
        ldfe f1, [r2]
        rndsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1039_end
        .align 2
L1663:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1039_end:
        @ 1040: RNDSM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1664
        ldfe f1, [r2]
        rndsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1040_end
        .align 2
L1664:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1040_end:
        @ 1041: RNDSZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1665
        ldfe f1, [r2]
        rndsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1041_end
        .align 2
L1665:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1041_end:
        @ 1042: RNDD extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1666
        ldfe f1, [r2]
        rndd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1042_end
        .align 2
L1666:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1042_end:
        @ 1043: RNDDP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1667
        ldfe f1, [r2]
        rnddp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1043_end
        .align 2
L1667:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1043_end:
        @ 1044: RNDDM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1668
        ldfe f1, [r2]
        rnddm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1044_end
        .align 2
L1668:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1044_end:
        @ 1045: RNDDZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1669
        ldfe f1, [r2]
        rnddz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1045_end
        .align 2
L1669:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1045_end:
        @ 1046: RNDE extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1670
        ldfe f1, [r2]
        rnde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1046_end
        .align 2
L1670:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1046_end:
        @ 1047: RNDEP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1671
        ldfe f1, [r2]
        rndep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1047_end
        .align 2
L1671:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1047_end:
        @ 1048: RNDEM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1672
        ldfe f1, [r2]
        rndem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1048_end
        .align 2
L1672:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1048_end:
        @ 1049: RNDEZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1673
        ldfe f1, [r2]
        rndez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1049_end
        .align 2
L1673:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1049_end:
        @ 1050: RNDS -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1674
        ldfd f1, [r2]
        rnds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1050_end
        .align 2
L1674:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1050_end:
        @ 1051: RNDSP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1675
        ldfd f1, [r2]
        rndsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1051_end
        .align 2
L1675:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1051_end:
        @ 1052: RNDSM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1676
        ldfd f1, [r2]
        rndsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1052_end
        .align 2
L1676:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1052_end:
        @ 1053: RNDSZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1677
        ldfd f1, [r2]
        rndsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1053_end
        .align 2
L1677:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1053_end:
        @ 1054: RNDD -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1678
        ldfd f1, [r2]
        rndd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1054_end
        .align 2
L1678:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1054_end:
        @ 1055: RNDDP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1679
        ldfd f1, [r2]
        rnddp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1055_end
        .align 2
L1679:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1055_end:
        @ 1056: RNDDM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1680
        ldfd f1, [r2]
        rnddm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1056_end
        .align 2
L1680:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1056_end:
        @ 1057: RNDDZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1681
        ldfd f1, [r2]
        rnddz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1057_end
        .align 2
L1681:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1057_end:
        @ 1058: RNDE -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1682
        ldfd f1, [r2]
        rnde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1058_end
        .align 2
L1682:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1058_end:
        @ 1059: RNDEP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1683
        ldfd f1, [r2]
        rndep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1059_end
        .align 2
L1683:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1059_end:
        @ 1060: RNDEM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1684
        ldfd f1, [r2]
        rndem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1060_end
        .align 2
L1684:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1060_end:
        @ 1061: RNDEZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1685
        ldfd f1, [r2]
        rndez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1061_end
        .align 2
L1685:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1061_end:
        @ 1062: RNDS signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1686
        ldfd f1, [r2]
        rnds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1062_end
        .align 2
L1686:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1062_end:
        @ 1063: RNDSP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1687
        ldfd f1, [r2]
        rndsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1063_end
        .align 2
L1687:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1063_end:
        @ 1064: RNDSM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1688
        ldfd f1, [r2]
        rndsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1064_end
        .align 2
L1688:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1064_end:
        @ 1065: RNDSZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1689
        ldfd f1, [r2]
        rndsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1065_end
        .align 2
L1689:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1065_end:
        @ 1066: RNDD signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1690
        ldfd f1, [r2]
        rndd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1066_end
        .align 2
L1690:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1066_end:
        @ 1067: RNDDP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1691
        ldfd f1, [r2]
        rnddp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1067_end
        .align 2
L1691:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1067_end:
        @ 1068: RNDDM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1692
        ldfd f1, [r2]
        rnddm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1068_end
        .align 2
L1692:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1068_end:
        @ 1069: RNDDZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1693
        ldfd f1, [r2]
        rnddz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1069_end
        .align 2
L1693:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1069_end:
        @ 1070: RNDE signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1694
        ldfd f1, [r2]
        rnde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1070_end
        .align 2
L1694:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1070_end:
        @ 1071: RNDEP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1695
        ldfd f1, [r2]
        rndep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1071_end
        .align 2
L1695:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1071_end:
        @ 1072: RNDEM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1696
        ldfd f1, [r2]
        rndem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1072_end
        .align 2
L1696:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1072_end:
        @ 1073: RNDEZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1697
        ldfd f1, [r2]
        rndez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1073_end
        .align 2
L1697:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1073_end:
        @ 1074: RNDS -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1698
        ldfd f1, [r2]
        rnds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1074_end
        .align 2
L1698:
        .word 0x80000000, 0x00000000
        .ltorg
C1074_end:
        @ 1075: RNDSP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1699
        ldfd f1, [r2]
        rndsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1075_end
        .align 2
L1699:
        .word 0x80000000, 0x00000000
        .ltorg
C1075_end:
        @ 1076: RNDSM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1700
        ldfd f1, [r2]
        rndsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1076_end
        .align 2
L1700:
        .word 0x80000000, 0x00000000
        .ltorg
C1076_end:
        @ 1077: RNDSZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1701
        ldfd f1, [r2]
        rndsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1077_end
        .align 2
L1701:
        .word 0x80000000, 0x00000000
        .ltorg
C1077_end:
        @ 1078: RNDD -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1702
        ldfd f1, [r2]
        rndd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1078_end
        .align 2
L1702:
        .word 0x80000000, 0x00000000
        .ltorg
C1078_end:
        @ 1079: RNDDP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1703
        ldfd f1, [r2]
        rnddp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1079_end
        .align 2
L1703:
        .word 0x80000000, 0x00000000
        .ltorg
C1079_end:
        @ 1080: RNDDM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1704
        ldfd f1, [r2]
        rnddm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1080_end
        .align 2
L1704:
        .word 0x80000000, 0x00000000
        .ltorg
C1080_end:
        @ 1081: RNDDZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1705
        ldfd f1, [r2]
        rnddz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1081_end
        .align 2
L1705:
        .word 0x80000000, 0x00000000
        .ltorg
C1081_end:
        @ 1082: RNDE -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1706
        ldfd f1, [r2]
        rnde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1082_end
        .align 2
L1706:
        .word 0x80000000, 0x00000000
        .ltorg
C1082_end:
        @ 1083: RNDEP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1707
        ldfd f1, [r2]
        rndep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1083_end
        .align 2
L1707:
        .word 0x80000000, 0x00000000
        .ltorg
C1083_end:
        @ 1084: RNDEM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1708
        ldfd f1, [r2]
        rndem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1084_end
        .align 2
L1708:
        .word 0x80000000, 0x00000000
        .ltorg
C1084_end:
        @ 1085: RNDEZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1709
        ldfd f1, [r2]
        rndez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1085_end
        .align 2
L1709:
        .word 0x80000000, 0x00000000
        .ltorg
C1085_end:
        @ 1086: SQTS 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1710
        ldfd f1, [r2]
        sqts f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1086_end
        .align 2
L1710:
        .word 0x40000000, 0x00000000
        .ltorg
C1086_end:
        @ 1087: SQTSP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1711
        ldfd f1, [r2]
        sqtsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1087_end
        .align 2
L1711:
        .word 0x40000000, 0x00000000
        .ltorg
C1087_end:
        @ 1088: SQTSM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1712
        ldfd f1, [r2]
        sqtsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1088_end
        .align 2
L1712:
        .word 0x40000000, 0x00000000
        .ltorg
C1088_end:
        @ 1089: SQTSZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1713
        ldfd f1, [r2]
        sqtsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1089_end
        .align 2
L1713:
        .word 0x40000000, 0x00000000
        .ltorg
C1089_end:
        @ 1090: SQTD 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1714
        ldfd f1, [r2]
        sqtd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1090_end
        .align 2
L1714:
        .word 0x40000000, 0x00000000
        .ltorg
C1090_end:
        @ 1091: SQTDP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1715
        ldfd f1, [r2]
        sqtdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1091_end
        .align 2
L1715:
        .word 0x40000000, 0x00000000
        .ltorg
C1091_end:
        @ 1092: SQTDM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1716
        ldfd f1, [r2]
        sqtdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1092_end
        .align 2
L1716:
        .word 0x40000000, 0x00000000
        .ltorg
C1092_end:
        @ 1093: SQTDZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1717
        ldfd f1, [r2]
        sqtdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1093_end
        .align 2
L1717:
        .word 0x40000000, 0x00000000
        .ltorg
C1093_end:
        @ 1094: SQTE 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1718
        ldfd f1, [r2]
        sqte f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1094_end
        .align 2
L1718:
        .word 0x40000000, 0x00000000
        .ltorg
C1094_end:
        @ 1095: SQTEP 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1719
        ldfd f1, [r2]
        sqtep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1095_end
        .align 2
L1719:
        .word 0x40000000, 0x00000000
        .ltorg
C1095_end:
        @ 1096: SQTEM 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1720
        ldfd f1, [r2]
        sqtem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1096_end
        .align 2
L1720:
        .word 0x40000000, 0x00000000
        .ltorg
C1096_end:
        @ 1097: SQTEZ 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1721
        ldfd f1, [r2]
        sqtez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1097_end
        .align 2
L1721:
        .word 0x40000000, 0x00000000
        .ltorg
C1097_end:
        @ 1098: SQTS 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1722
        ldfd f1, [r2]
        sqts f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1098_end
        .align 2
L1722:
        .word 0x40040000, 0x00000000
        .ltorg
C1098_end:
        @ 1099: SQTSP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1723
        ldfd f1, [r2]
        sqtsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1099_end
        .align 2
L1723:
        .word 0x40040000, 0x00000000
        .ltorg
C1099_end:
        @ 1100: SQTSM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1724
        ldfd f1, [r2]
        sqtsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1100_end
        .align 2
L1724:
        .word 0x40040000, 0x00000000
        .ltorg
C1100_end:
        @ 1101: SQTSZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1725
        ldfd f1, [r2]
        sqtsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1101_end
        .align 2
L1725:
        .word 0x40040000, 0x00000000
        .ltorg
C1101_end:
        @ 1102: SQTD 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1726
        ldfd f1, [r2]
        sqtd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1102_end
        .align 2
L1726:
        .word 0x40040000, 0x00000000
        .ltorg
C1102_end:
        @ 1103: SQTDP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1727
        ldfd f1, [r2]
        sqtdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1103_end
        .align 2
L1727:
        .word 0x40040000, 0x00000000
        .ltorg
C1103_end:
        @ 1104: SQTDM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1728
        ldfd f1, [r2]
        sqtdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1104_end
        .align 2
L1728:
        .word 0x40040000, 0x00000000
        .ltorg
C1104_end:
        @ 1105: SQTDZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1729
        ldfd f1, [r2]
        sqtdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1105_end
        .align 2
L1729:
        .word 0x40040000, 0x00000000
        .ltorg
C1105_end:
        @ 1106: SQTE 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1730
        ldfd f1, [r2]
        sqte f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1106_end
        .align 2
L1730:
        .word 0x40040000, 0x00000000
        .ltorg
C1106_end:
        @ 1107: SQTEP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1731
        ldfd f1, [r2]
        sqtep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1107_end
        .align 2
L1731:
        .word 0x40040000, 0x00000000
        .ltorg
C1107_end:
        @ 1108: SQTEM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1732
        ldfd f1, [r2]
        sqtem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1108_end
        .align 2
L1732:
        .word 0x40040000, 0x00000000
        .ltorg
C1108_end:
        @ 1109: SQTEZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1733
        ldfd f1, [r2]
        sqtez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1109_end
        .align 2
L1733:
        .word 0x40040000, 0x00000000
        .ltorg
C1109_end:
        @ 1110: SQTS 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1734
        ldfd f1, [r2]
        sqts f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1110_end
        .align 2
L1734:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1110_end:
        @ 1111: SQTSP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1735
        ldfd f1, [r2]
        sqtsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1111_end
        .align 2
L1735:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1111_end:
        @ 1112: SQTSM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1736
        ldfd f1, [r2]
        sqtsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1112_end
        .align 2
L1736:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1112_end:
        @ 1113: SQTSZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1737
        ldfd f1, [r2]
        sqtsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1113_end
        .align 2
L1737:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1113_end:
        @ 1114: SQTD 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1738
        ldfd f1, [r2]
        sqtd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1114_end
        .align 2
L1738:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1114_end:
        @ 1115: SQTDP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1739
        ldfd f1, [r2]
        sqtdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1115_end
        .align 2
L1739:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1115_end:
        @ 1116: SQTDM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1740
        ldfd f1, [r2]
        sqtdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1116_end
        .align 2
L1740:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1116_end:
        @ 1117: SQTDZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1741
        ldfd f1, [r2]
        sqtdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1117_end
        .align 2
L1741:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1117_end:
        @ 1118: SQTE 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1742
        ldfd f1, [r2]
        sqte f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1118_end
        .align 2
L1742:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1118_end:
        @ 1119: SQTEP 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1743
        ldfd f1, [r2]
        sqtep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1119_end
        .align 2
L1743:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1119_end:
        @ 1120: SQTEM 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1744
        ldfd f1, [r2]
        sqtem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1120_end
        .align 2
L1744:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1120_end:
        @ 1121: SQTEZ 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1745
        ldfd f1, [r2]
        sqtez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1121_end
        .align 2
L1745:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1121_end:
        @ 1122: SQTS -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1746
        ldfs f1, [r2]
        sqts f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1122_end
        .align 2
L1746:
        .word 0xC0E00000
        .ltorg
C1122_end:
        @ 1123: SQTSP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1747
        ldfs f1, [r2]
        sqtsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1123_end
        .align 2
L1747:
        .word 0xC0E00000
        .ltorg
C1123_end:
        @ 1124: SQTSM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1748
        ldfs f1, [r2]
        sqtsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1124_end
        .align 2
L1748:
        .word 0xC0E00000
        .ltorg
C1124_end:
        @ 1125: SQTSZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1749
        ldfs f1, [r2]
        sqtsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1125_end
        .align 2
L1749:
        .word 0xC0E00000
        .ltorg
C1125_end:
        @ 1126: SQTD -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1750
        ldfs f1, [r2]
        sqtd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1126_end
        .align 2
L1750:
        .word 0xC0E00000
        .ltorg
C1126_end:
        @ 1127: SQTDP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1751
        ldfs f1, [r2]
        sqtdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1127_end
        .align 2
L1751:
        .word 0xC0E00000
        .ltorg
C1127_end:
        @ 1128: SQTDM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1752
        ldfs f1, [r2]
        sqtdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1128_end
        .align 2
L1752:
        .word 0xC0E00000
        .ltorg
C1128_end:
        @ 1129: SQTDZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1753
        ldfs f1, [r2]
        sqtdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1129_end
        .align 2
L1753:
        .word 0xC0E00000
        .ltorg
C1129_end:
        @ 1130: SQTE -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1754
        ldfs f1, [r2]
        sqte f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1130_end
        .align 2
L1754:
        .word 0xC0E00000
        .ltorg
C1130_end:
        @ 1131: SQTEP -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1755
        ldfs f1, [r2]
        sqtep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1131_end
        .align 2
L1755:
        .word 0xC0E00000
        .ltorg
C1131_end:
        @ 1132: SQTEM -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1756
        ldfs f1, [r2]
        sqtem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1132_end
        .align 2
L1756:
        .word 0xC0E00000
        .ltorg
C1132_end:
        @ 1133: SQTEZ -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1757
        ldfs f1, [r2]
        sqtez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1133_end
        .align 2
L1757:
        .word 0xC0E00000
        .ltorg
C1133_end:
        @ 1134: SQTS extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1758
        ldfe f1, [r2]
        sqts f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1134_end
        .align 2
L1758:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1134_end:
        @ 1135: SQTSP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1759
        ldfe f1, [r2]
        sqtsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1135_end
        .align 2
L1759:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1135_end:
        @ 1136: SQTSM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1760
        ldfe f1, [r2]
        sqtsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1136_end
        .align 2
L1760:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1136_end:
        @ 1137: SQTSZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1761
        ldfe f1, [r2]
        sqtsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1137_end
        .align 2
L1761:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1137_end:
        @ 1138: SQTD extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1762
        ldfe f1, [r2]
        sqtd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1138_end
        .align 2
L1762:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1138_end:
        @ 1139: SQTDP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1763
        ldfe f1, [r2]
        sqtdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1139_end
        .align 2
L1763:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1139_end:
        @ 1140: SQTDM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1764
        ldfe f1, [r2]
        sqtdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1140_end
        .align 2
L1764:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1140_end:
        @ 1141: SQTDZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1765
        ldfe f1, [r2]
        sqtdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1141_end
        .align 2
L1765:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1141_end:
        @ 1142: SQTE extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1766
        ldfe f1, [r2]
        sqte f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1142_end
        .align 2
L1766:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1142_end:
        @ 1143: SQTEP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1767
        ldfe f1, [r2]
        sqtep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1143_end
        .align 2
L1767:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1143_end:
        @ 1144: SQTEM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1768
        ldfe f1, [r2]
        sqtem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1144_end
        .align 2
L1768:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1144_end:
        @ 1145: SQTEZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1769
        ldfe f1, [r2]
        sqtez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1145_end
        .align 2
L1769:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1145_end:
        @ 1146: SQTS -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1770
        ldfd f1, [r2]
        sqts f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1146_end
        .align 2
L1770:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1146_end:
        @ 1147: SQTSP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1771
        ldfd f1, [r2]
        sqtsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1147_end
        .align 2
L1771:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1147_end:
        @ 1148: SQTSM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1772
        ldfd f1, [r2]
        sqtsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1148_end
        .align 2
L1772:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1148_end:
        @ 1149: SQTSZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1773
        ldfd f1, [r2]
        sqtsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1149_end
        .align 2
L1773:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1149_end:
        @ 1150: SQTD -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1774
        ldfd f1, [r2]
        sqtd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1150_end
        .align 2
L1774:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1150_end:
        @ 1151: SQTDP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1775
        ldfd f1, [r2]
        sqtdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1151_end
        .align 2
L1775:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1151_end:
        @ 1152: SQTDM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1776
        ldfd f1, [r2]
        sqtdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1152_end
        .align 2
L1776:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1152_end:
        @ 1153: SQTDZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1777
        ldfd f1, [r2]
        sqtdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1153_end
        .align 2
L1777:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1153_end:
        @ 1154: SQTE -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1778
        ldfd f1, [r2]
        sqte f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1154_end
        .align 2
L1778:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1154_end:
        @ 1155: SQTEP -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1779
        ldfd f1, [r2]
        sqtep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1155_end
        .align 2
L1779:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1155_end:
        @ 1156: SQTEM -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1780
        ldfd f1, [r2]
        sqtem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1156_end
        .align 2
L1780:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1156_end:
        @ 1157: SQTEZ -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1781
        ldfd f1, [r2]
        sqtez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1157_end
        .align 2
L1781:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1157_end:
        @ 1158: SQTS signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1782
        ldfd f1, [r2]
        sqts f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1158_end
        .align 2
L1782:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1158_end:
        @ 1159: SQTSP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1783
        ldfd f1, [r2]
        sqtsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1159_end
        .align 2
L1783:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1159_end:
        @ 1160: SQTSM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1784
        ldfd f1, [r2]
        sqtsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1160_end
        .align 2
L1784:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1160_end:
        @ 1161: SQTSZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1785
        ldfd f1, [r2]
        sqtsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1161_end
        .align 2
L1785:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1161_end:
        @ 1162: SQTD signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1786
        ldfd f1, [r2]
        sqtd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1162_end
        .align 2
L1786:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1162_end:
        @ 1163: SQTDP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1787
        ldfd f1, [r2]
        sqtdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1163_end
        .align 2
L1787:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1163_end:
        @ 1164: SQTDM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1788
        ldfd f1, [r2]
        sqtdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1164_end
        .align 2
L1788:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1164_end:
        @ 1165: SQTDZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1789
        ldfd f1, [r2]
        sqtdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1165_end
        .align 2
L1789:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1165_end:
        @ 1166: SQTE signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1790
        ldfd f1, [r2]
        sqte f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1166_end
        .align 2
L1790:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1166_end:
        @ 1167: SQTEP signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1791
        ldfd f1, [r2]
        sqtep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1167_end
        .align 2
L1791:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1167_end:
        @ 1168: SQTEM signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1792
        ldfd f1, [r2]
        sqtem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1168_end
        .align 2
L1792:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1168_end:
        @ 1169: SQTEZ signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1793
        ldfd f1, [r2]
        sqtez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1169_end
        .align 2
L1793:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1169_end:
        @ 1170: SQTS -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1794
        ldfd f1, [r2]
        sqts f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1170_end
        .align 2
L1794:
        .word 0x80000000, 0x00000000
        .ltorg
C1170_end:
        @ 1171: SQTSP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1795
        ldfd f1, [r2]
        sqtsp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1171_end
        .align 2
L1795:
        .word 0x80000000, 0x00000000
        .ltorg
C1171_end:
        @ 1172: SQTSM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1796
        ldfd f1, [r2]
        sqtsm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1172_end
        .align 2
L1796:
        .word 0x80000000, 0x00000000
        .ltorg
C1172_end:
        @ 1173: SQTSZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1797
        ldfd f1, [r2]
        sqtsz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1173_end
        .align 2
L1797:
        .word 0x80000000, 0x00000000
        .ltorg
C1173_end:
        @ 1174: SQTD -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1798
        ldfd f1, [r2]
        sqtd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1174_end
        .align 2
L1798:
        .word 0x80000000, 0x00000000
        .ltorg
C1174_end:
        @ 1175: SQTDP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1799
        ldfd f1, [r2]
        sqtdp f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1175_end
        .align 2
L1799:
        .word 0x80000000, 0x00000000
        .ltorg
C1175_end:
        @ 1176: SQTDM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1800
        ldfd f1, [r2]
        sqtdm f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1176_end
        .align 2
L1800:
        .word 0x80000000, 0x00000000
        .ltorg
C1176_end:
        @ 1177: SQTDZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1801
        ldfd f1, [r2]
        sqtdz f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1177_end
        .align 2
L1801:
        .word 0x80000000, 0x00000000
        .ltorg
C1177_end:
        @ 1178: SQTE -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1802
        ldfd f1, [r2]
        sqte f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1178_end
        .align 2
L1802:
        .word 0x80000000, 0x00000000
        .ltorg
C1178_end:
        @ 1179: SQTEP -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1803
        ldfd f1, [r2]
        sqtep f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1179_end
        .align 2
L1803:
        .word 0x80000000, 0x00000000
        .ltorg
C1179_end:
        @ 1180: SQTEM -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1804
        ldfd f1, [r2]
        sqtem f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1180_end
        .align 2
L1804:
        .word 0x80000000, 0x00000000
        .ltorg
C1180_end:
        @ 1181: SQTEZ -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1805
        ldfd f1, [r2]
        sqtez f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1181_end
        .align 2
L1805:
        .word 0x80000000, 0x00000000
        .ltorg
C1181_end:
        @ 1182: SINS 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1806
        ldfd f1, [r2]
        sins f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1182_end
        .align 2
L1806:
        .word 0x40000000, 0x00000000
        .ltorg
C1182_end:
        @ 1183: SIND 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1807
        ldfd f1, [r2]
        sind f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1183_end
        .align 2
L1807:
        .word 0x40000000, 0x00000000
        .ltorg
C1183_end:
        @ 1184: SINE 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1808
        ldfd f1, [r2]
        sine f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1184_end
        .align 2
L1808:
        .word 0x40000000, 0x00000000
        .ltorg
C1184_end:
        @ 1185: SINS 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1809
        ldfd f1, [r2]
        sins f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1185_end
        .align 2
L1809:
        .word 0x40040000, 0x00000000
        .ltorg
C1185_end:
        @ 1186: SIND 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1810
        ldfd f1, [r2]
        sind f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1186_end
        .align 2
L1810:
        .word 0x40040000, 0x00000000
        .ltorg
C1186_end:
        @ 1187: SINE 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1811
        ldfd f1, [r2]
        sine f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1187_end
        .align 2
L1811:
        .word 0x40040000, 0x00000000
        .ltorg
C1187_end:
        @ 1188: SINS 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1812
        ldfd f1, [r2]
        sins f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1188_end
        .align 2
L1812:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1188_end:
        @ 1189: SIND 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1813
        ldfd f1, [r2]
        sind f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1189_end
        .align 2
L1813:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1189_end:
        @ 1190: SINE 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1814
        ldfd f1, [r2]
        sine f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1190_end
        .align 2
L1814:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1190_end:
        @ 1191: SINS -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1815
        ldfs f1, [r2]
        sins f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1191_end
        .align 2
L1815:
        .word 0xC0E00000
        .ltorg
C1191_end:
        @ 1192: SIND -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1816
        ldfs f1, [r2]
        sind f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1192_end
        .align 2
L1816:
        .word 0xC0E00000
        .ltorg
C1192_end:
        @ 1193: SINE -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1817
        ldfs f1, [r2]
        sine f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1193_end
        .align 2
L1817:
        .word 0xC0E00000
        .ltorg
C1193_end:
        @ 1194: SINS extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1818
        ldfe f1, [r2]
        sins f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1194_end
        .align 2
L1818:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1194_end:
        @ 1195: SIND extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1819
        ldfe f1, [r2]
        sind f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1195_end
        .align 2
L1819:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1195_end:
        @ 1196: SINE extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1820
        ldfe f1, [r2]
        sine f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1196_end
        .align 2
L1820:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1196_end:
        @ 1197: SINS -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1821
        ldfd f1, [r2]
        sins f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1197_end
        .align 2
L1821:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1197_end:
        @ 1198: SIND -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1822
        ldfd f1, [r2]
        sind f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1198_end
        .align 2
L1822:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1198_end:
        @ 1199: SINE -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1823
        ldfd f1, [r2]
        sine f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1199_end
        .align 2
L1823:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1199_end:
        @ 1200: SINS signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1824
        ldfd f1, [r2]
        sins f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1200_end
        .align 2
L1824:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1200_end:
        @ 1201: SIND signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1825
        ldfd f1, [r2]
        sind f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1201_end
        .align 2
L1825:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1201_end:
        @ 1202: SINE signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1826
        ldfd f1, [r2]
        sine f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1202_end
        .align 2
L1826:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1202_end:
        @ 1203: SINS -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1827
        ldfd f1, [r2]
        sins f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1203_end
        .align 2
L1827:
        .word 0x80000000, 0x00000000
        .ltorg
C1203_end:
        @ 1204: SIND -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1828
        ldfd f1, [r2]
        sind f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1204_end
        .align 2
L1828:
        .word 0x80000000, 0x00000000
        .ltorg
C1204_end:
        @ 1205: SINE -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1829
        ldfd f1, [r2]
        sine f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1205_end
        .align 2
L1829:
        .word 0x80000000, 0x00000000
        .ltorg
C1205_end:
        @ 1206: LOGS 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1830
        ldfd f1, [r2]
        logs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1206_end
        .align 2
L1830:
        .word 0x40000000, 0x00000000
        .ltorg
C1206_end:
        @ 1207: LOGD 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1831
        ldfd f1, [r2]
        logd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1207_end
        .align 2
L1831:
        .word 0x40000000, 0x00000000
        .ltorg
C1207_end:
        @ 1208: LOGE 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1832
        ldfd f1, [r2]
        loge f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1208_end
        .align 2
L1832:
        .word 0x40000000, 0x00000000
        .ltorg
C1208_end:
        @ 1209: LOGS 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1833
        ldfd f1, [r2]
        logs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1209_end
        .align 2
L1833:
        .word 0x40040000, 0x00000000
        .ltorg
C1209_end:
        @ 1210: LOGD 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1834
        ldfd f1, [r2]
        logd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1210_end
        .align 2
L1834:
        .word 0x40040000, 0x00000000
        .ltorg
C1210_end:
        @ 1211: LOGE 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1835
        ldfd f1, [r2]
        loge f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1211_end
        .align 2
L1835:
        .word 0x40040000, 0x00000000
        .ltorg
C1211_end:
        @ 1212: LOGS 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1836
        ldfd f1, [r2]
        logs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1212_end
        .align 2
L1836:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1212_end:
        @ 1213: LOGD 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1837
        ldfd f1, [r2]
        logd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1213_end
        .align 2
L1837:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1213_end:
        @ 1214: LOGE 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1838
        ldfd f1, [r2]
        loge f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1214_end
        .align 2
L1838:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1214_end:
        @ 1215: LOGS -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1839
        ldfs f1, [r2]
        logs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1215_end
        .align 2
L1839:
        .word 0xC0E00000
        .ltorg
C1215_end:
        @ 1216: LOGD -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1840
        ldfs f1, [r2]
        logd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1216_end
        .align 2
L1840:
        .word 0xC0E00000
        .ltorg
C1216_end:
        @ 1217: LOGE -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1841
        ldfs f1, [r2]
        loge f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1217_end
        .align 2
L1841:
        .word 0xC0E00000
        .ltorg
C1217_end:
        @ 1218: LOGS extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1842
        ldfe f1, [r2]
        logs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1218_end
        .align 2
L1842:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1218_end:
        @ 1219: LOGD extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1843
        ldfe f1, [r2]
        logd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1219_end
        .align 2
L1843:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1219_end:
        @ 1220: LOGE extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1844
        ldfe f1, [r2]
        loge f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1220_end
        .align 2
L1844:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1220_end:
        @ 1221: LOGS -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1845
        ldfd f1, [r2]
        logs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1221_end
        .align 2
L1845:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1221_end:
        @ 1222: LOGD -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1846
        ldfd f1, [r2]
        logd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1222_end
        .align 2
L1846:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1222_end:
        @ 1223: LOGE -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1847
        ldfd f1, [r2]
        loge f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1223_end
        .align 2
L1847:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1223_end:
        @ 1224: LOGS signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1848
        ldfd f1, [r2]
        logs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1224_end
        .align 2
L1848:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1224_end:
        @ 1225: LOGD signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1849
        ldfd f1, [r2]
        logd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1225_end
        .align 2
L1849:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1225_end:
        @ 1226: LOGE signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1850
        ldfd f1, [r2]
        loge f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1226_end
        .align 2
L1850:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1226_end:
        @ 1227: LOGS -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1851
        ldfd f1, [r2]
        logs f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1227_end
        .align 2
L1851:
        .word 0x80000000, 0x00000000
        .ltorg
C1227_end:
        @ 1228: LOGD -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1852
        ldfd f1, [r2]
        logd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1228_end
        .align 2
L1852:
        .word 0x80000000, 0x00000000
        .ltorg
C1228_end:
        @ 1229: LOGE -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1853
        ldfd f1, [r2]
        loge f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1229_end
        .align 2
L1853:
        .word 0x80000000, 0x00000000
        .ltorg
C1229_end:
        @ 1230: EXPS 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1854
        ldfd f1, [r2]
        exps f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1230_end
        .align 2
L1854:
        .word 0x40000000, 0x00000000
        .ltorg
C1230_end:
        @ 1231: EXPD 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1855
        ldfd f1, [r2]
        expd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1231_end
        .align 2
L1855:
        .word 0x40000000, 0x00000000
        .ltorg
C1231_end:
        @ 1232: EXPE 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1856
        ldfd f1, [r2]
        expe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1232_end
        .align 2
L1856:
        .word 0x40000000, 0x00000000
        .ltorg
C1232_end:
        @ 1233: EXPS 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1857
        ldfd f1, [r2]
        exps f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1233_end
        .align 2
L1857:
        .word 0x40040000, 0x00000000
        .ltorg
C1233_end:
        @ 1234: EXPD 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1858
        ldfd f1, [r2]
        expd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1234_end
        .align 2
L1858:
        .word 0x40040000, 0x00000000
        .ltorg
C1234_end:
        @ 1235: EXPE 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1859
        ldfd f1, [r2]
        expe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1235_end
        .align 2
L1859:
        .word 0x40040000, 0x00000000
        .ltorg
C1235_end:
        @ 1236: EXPS 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1860
        ldfd f1, [r2]
        exps f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1236_end
        .align 2
L1860:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1236_end:
        @ 1237: EXPD 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1861
        ldfd f1, [r2]
        expd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1237_end
        .align 2
L1861:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1237_end:
        @ 1238: EXPE 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1862
        ldfd f1, [r2]
        expe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1238_end
        .align 2
L1862:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1238_end:
        @ 1239: EXPS -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1863
        ldfs f1, [r2]
        exps f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1239_end
        .align 2
L1863:
        .word 0xC0E00000
        .ltorg
C1239_end:
        @ 1240: EXPD -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1864
        ldfs f1, [r2]
        expd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1240_end
        .align 2
L1864:
        .word 0xC0E00000
        .ltorg
C1240_end:
        @ 1241: EXPE -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1865
        ldfs f1, [r2]
        expe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1241_end
        .align 2
L1865:
        .word 0xC0E00000
        .ltorg
C1241_end:
        @ 1242: EXPS extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1866
        ldfe f1, [r2]
        exps f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1242_end
        .align 2
L1866:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1242_end:
        @ 1243: EXPD extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1867
        ldfe f1, [r2]
        expd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1243_end
        .align 2
L1867:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1243_end:
        @ 1244: EXPE extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1868
        ldfe f1, [r2]
        expe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1244_end
        .align 2
L1868:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1244_end:
        @ 1245: EXPS -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1869
        ldfd f1, [r2]
        exps f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1245_end
        .align 2
L1869:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1245_end:
        @ 1246: EXPD -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1870
        ldfd f1, [r2]
        expd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1246_end
        .align 2
L1870:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1246_end:
        @ 1247: EXPE -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1871
        ldfd f1, [r2]
        expe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1247_end
        .align 2
L1871:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1247_end:
        @ 1248: EXPS signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1872
        ldfd f1, [r2]
        exps f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1248_end
        .align 2
L1872:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1248_end:
        @ 1249: EXPD signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1873
        ldfd f1, [r2]
        expd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1249_end
        .align 2
L1873:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1249_end:
        @ 1250: EXPE signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1874
        ldfd f1, [r2]
        expe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1250_end
        .align 2
L1874:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1250_end:
        @ 1251: EXPS -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1875
        ldfd f1, [r2]
        exps f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1251_end
        .align 2
L1875:
        .word 0x80000000, 0x00000000
        .ltorg
C1251_end:
        @ 1252: EXPD -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1876
        ldfd f1, [r2]
        expd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1252_end
        .align 2
L1876:
        .word 0x80000000, 0x00000000
        .ltorg
C1252_end:
        @ 1253: EXPE -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1877
        ldfd f1, [r2]
        expe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1253_end
        .align 2
L1877:
        .word 0x80000000, 0x00000000
        .ltorg
C1253_end:
        @ 1254: URDS 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1878
        ldfd f1, [r2]
        urds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1254_end
        .align 2
L1878:
        .word 0x40000000, 0x00000000
        .ltorg
C1254_end:
        @ 1255: URDD 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1879
        ldfd f1, [r2]
        urdd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1255_end
        .align 2
L1879:
        .word 0x40000000, 0x00000000
        .ltorg
C1255_end:
        @ 1256: URDE 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1880
        ldfd f1, [r2]
        urde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1256_end
        .align 2
L1880:
        .word 0x40000000, 0x00000000
        .ltorg
C1256_end:
        @ 1257: URDS 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1881
        ldfd f1, [r2]
        urds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1257_end
        .align 2
L1881:
        .word 0x40040000, 0x00000000
        .ltorg
C1257_end:
        @ 1258: URDD 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1882
        ldfd f1, [r2]
        urdd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1258_end
        .align 2
L1882:
        .word 0x40040000, 0x00000000
        .ltorg
C1258_end:
        @ 1259: URDE 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1883
        ldfd f1, [r2]
        urde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1259_end
        .align 2
L1883:
        .word 0x40040000, 0x00000000
        .ltorg
C1259_end:
        @ 1260: URDS 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1884
        ldfd f1, [r2]
        urds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1260_end
        .align 2
L1884:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1260_end:
        @ 1261: URDD 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1885
        ldfd f1, [r2]
        urdd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1261_end
        .align 2
L1885:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1261_end:
        @ 1262: URDE 0.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1886
        ldfd f1, [r2]
        urde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1262_end
        .align 2
L1886:
        .word 0x3FB99999, 0x9999999A
        .ltorg
C1262_end:
        @ 1263: URDS -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1887
        ldfs f1, [r2]
        urds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1263_end
        .align 2
L1887:
        .word 0xC0E00000
        .ltorg
C1263_end:
        @ 1264: URDD -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1888
        ldfs f1, [r2]
        urdd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1264_end
        .align 2
L1888:
        .word 0xC0E00000
        .ltorg
C1264_end:
        @ 1265: URDE -7s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1889
        ldfs f1, [r2]
        urde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1265_end
        .align 2
L1889:
        .word 0xC0E00000
        .ltorg
C1265_end:
        @ 1266: URDS extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1890
        ldfe f1, [r2]
        urds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1266_end
        .align 2
L1890:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1266_end:
        @ 1267: URDD extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1891
        ldfe f1, [r2]
        urdd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1267_end
        .align 2
L1891:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1267_end:
        @ 1268: URDE extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1892
        ldfe f1, [r2]
        urde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1268_end
        .align 2
L1892:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1268_end:
        @ 1269: URDS -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1893
        ldfd f1, [r2]
        urds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1269_end
        .align 2
L1893:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1269_end:
        @ 1270: URDD -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1894
        ldfd f1, [r2]
        urdd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1270_end
        .align 2
L1894:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1270_end:
        @ 1271: URDE -infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1895
        ldfd f1, [r2]
        urde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1271_end
        .align 2
L1895:
        .word 0xFFF00000, 0x00000000
        .ltorg
C1271_end:
        @ 1272: URDS signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1896
        ldfd f1, [r2]
        urds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1272_end
        .align 2
L1896:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1272_end:
        @ 1273: URDD signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1897
        ldfd f1, [r2]
        urdd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1273_end
        .align 2
L1897:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1273_end:
        @ 1274: URDE signalling NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1898
        ldfd f1, [r2]
        urde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1274_end
        .align 2
L1898:
        .word 0x7FF00000, 0x00000001
        .ltorg
C1274_end:
        @ 1275: URDS -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1899
        ldfd f1, [r2]
        urds f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1275_end
        .align 2
L1899:
        .word 0x80000000, 0x00000000
        .ltorg
C1275_end:
        @ 1276: URDD -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1900
        ldfd f1, [r2]
        urdd f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1276_end
        .align 2
L1900:
        .word 0x80000000, 0x00000000
        .ltorg
C1276_end:
        @ 1277: URDE -0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1901
        ldfd f1, [r2]
        urde f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1277_end
        .align 2
L1901:
        .word 0x80000000, 0x00000000
        .ltorg
C1277_end:
        @ 1278: ADFD f0, f1, #10 (a constant)
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1902
        ldfd f1, [r2]
        adfd f0, f1, #10
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1278_end
        .align 2
L1902:
        .word 0x3FE00000, 0x00000000
        .ltorg
C1278_end:
        @ 1279: FLTS 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        flts f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1279_end
        .ltorg
C1279_end:
        @ 1280: FLTS -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        flts f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1280_end
        .ltorg
C1280_end:
        @ 1281: FLTS 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        flts f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1281_end
        .ltorg
C1281_end:
        @ 1282: FLTS 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        flts f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1282_end
        .ltorg
C1282_end:
        @ 1283: FLTSP 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltsp f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1283_end
        .ltorg
C1283_end:
        @ 1284: FLTSP -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltsp f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1284_end
        .ltorg
C1284_end:
        @ 1285: FLTSP 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltsp f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1285_end
        .ltorg
C1285_end:
        @ 1286: FLTSP 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltsp f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1286_end
        .ltorg
C1286_end:
        @ 1287: FLTSM 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltsm f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1287_end
        .ltorg
C1287_end:
        @ 1288: FLTSM -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltsm f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1288_end
        .ltorg
C1288_end:
        @ 1289: FLTSM 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltsm f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1289_end
        .ltorg
C1289_end:
        @ 1290: FLTSM 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltsm f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1290_end
        .ltorg
C1290_end:
        @ 1291: FLTSZ 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltsz f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1291_end
        .ltorg
C1291_end:
        @ 1292: FLTSZ -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltsz f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1292_end
        .ltorg
C1292_end:
        @ 1293: FLTSZ 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltsz f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1293_end
        .ltorg
C1293_end:
        @ 1294: FLTSZ 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltsz f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1294_end
        .ltorg
C1294_end:
        @ 1295: FLTD 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltd f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1295_end
        .ltorg
C1295_end:
        @ 1296: FLTD -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltd f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1296_end
        .ltorg
C1296_end:
        @ 1297: FLTD 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltd f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1297_end
        .ltorg
C1297_end:
        @ 1298: FLTD 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltd f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1298_end
        .ltorg
C1298_end:
        @ 1299: FLTDP 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltdp f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1299_end
        .ltorg
C1299_end:
        @ 1300: FLTDP -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltdp f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1300_end
        .ltorg
C1300_end:
        @ 1301: FLTDP 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltdp f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1301_end
        .ltorg
C1301_end:
        @ 1302: FLTDP 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltdp f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1302_end
        .ltorg
C1302_end:
        @ 1303: FLTDM 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltdm f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1303_end
        .ltorg
C1303_end:
        @ 1304: FLTDM -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltdm f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1304_end
        .ltorg
C1304_end:
        @ 1305: FLTDM 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltdm f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1305_end
        .ltorg
C1305_end:
        @ 1306: FLTDM 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltdm f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1306_end
        .ltorg
C1306_end:
        @ 1307: FLTDZ 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltdz f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1307_end
        .ltorg
C1307_end:
        @ 1308: FLTDZ -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltdz f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1308_end
        .ltorg
C1308_end:
        @ 1309: FLTDZ 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltdz f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1309_end
        .ltorg
C1309_end:
        @ 1310: FLTDZ 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltdz f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1310_end
        .ltorg
C1310_end:
        @ 1311: FLTE 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        flte f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1311_end
        .ltorg
C1311_end:
        @ 1312: FLTE -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        flte f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1312_end
        .ltorg
C1312_end:
        @ 1313: FLTE 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        flte f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1313_end
        .ltorg
C1313_end:
        @ 1314: FLTE 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        flte f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1314_end
        .ltorg
C1314_end:
        @ 1315: FLTEP 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltep f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1315_end
        .ltorg
C1315_end:
        @ 1316: FLTEP -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltep f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1316_end
        .ltorg
C1316_end:
        @ 1317: FLTEP 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltep f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1317_end
        .ltorg
C1317_end:
        @ 1318: FLTEP 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltep f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1318_end
        .ltorg
C1318_end:
        @ 1319: FLTEM 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltem f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1319_end
        .ltorg
C1319_end:
        @ 1320: FLTEM -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltem f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1320_end
        .ltorg
C1320_end:
        @ 1321: FLTEM 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltem f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1321_end
        .ltorg
C1321_end:
        @ 1322: FLTEM 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltem f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1322_end
        .ltorg
C1322_end:
        @ 1323: FLTEZ 7
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000007
        fltez f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1323_end
        .ltorg
C1323_end:
        @ 1324: FLTEZ -123456789
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0xF8A432EB
        fltez f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1324_end
        .ltorg
C1324_end:
        @ 1325: FLTEZ 2147483647
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x7FFFFFFF
        fltez f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1325_end
        .ltorg
C1325_end:
        @ 1326: FLTEZ 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000000
        fltez f0, r3
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1326_end
        .ltorg
C1326_end:
        @ 1327: FIX 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1903
        ldfd f1, [r2]
        fix r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1327_end
        .align 2
L1903:
        .word 0x40040000, 0x00000000
        .ltorg
C1327_end:
        @ 1328: FIXP 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1904
        ldfd f1, [r2]
        fixp r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1328_end
        .align 2
L1904:
        .word 0x40040000, 0x00000000
        .ltorg
C1328_end:
        @ 1329: FIXM 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1905
        ldfd f1, [r2]
        fixm r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1329_end
        .align 2
L1905:
        .word 0x40040000, 0x00000000
        .ltorg
C1329_end:
        @ 1330: FIXZ 2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1906
        ldfd f1, [r2]
        fixz r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1330_end
        .align 2
L1906:
        .word 0x40040000, 0x00000000
        .ltorg
C1330_end:
        @ 1331: FIX -2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1907
        ldfd f1, [r2]
        fix r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1331_end
        .align 2
L1907:
        .word 0xC0040000, 0x00000000
        .ltorg
C1331_end:
        @ 1332: FIXP -2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1908
        ldfd f1, [r2]
        fixp r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1332_end
        .align 2
L1908:
        .word 0xC0040000, 0x00000000
        .ltorg
C1332_end:
        @ 1333: FIXM -2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1909
        ldfd f1, [r2]
        fixm r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1333_end
        .align 2
L1909:
        .word 0xC0040000, 0x00000000
        .ltorg
C1333_end:
        @ 1334: FIXZ -2.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1910
        ldfd f1, [r2]
        fixz r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1334_end
        .align 2
L1910:
        .word 0xC0040000, 0x00000000
        .ltorg
C1334_end:
        @ 1335: FIX 3.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1911
        ldfd f1, [r2]
        fix r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1335_end
        .align 2
L1911:
        .word 0x400C0000, 0x00000000
        .ltorg
C1335_end:
        @ 1336: FIXP 3.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1912
        ldfd f1, [r2]
        fixp r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1336_end
        .align 2
L1912:
        .word 0x400C0000, 0x00000000
        .ltorg
C1336_end:
        @ 1337: FIXM 3.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1913
        ldfd f1, [r2]
        fixm r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1337_end
        .align 2
L1913:
        .word 0x400C0000, 0x00000000
        .ltorg
C1337_end:
        @ 1338: FIXZ 3.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1914
        ldfd f1, [r2]
        fixz r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1338_end
        .align 2
L1914:
        .word 0x400C0000, 0x00000000
        .ltorg
C1338_end:
        @ 1339: FIX -0.75d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1915
        ldfd f1, [r2]
        fix r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1339_end
        .align 2
L1915:
        .word 0xBFE80000, 0x00000000
        .ltorg
C1339_end:
        @ 1340: FIXP -0.75d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1916
        ldfd f1, [r2]
        fixp r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1340_end
        .align 2
L1916:
        .word 0xBFE80000, 0x00000000
        .ltorg
C1340_end:
        @ 1341: FIXM -0.75d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1917
        ldfd f1, [r2]
        fixm r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1341_end
        .align 2
L1917:
        .word 0xBFE80000, 0x00000000
        .ltorg
C1341_end:
        @ 1342: FIXZ -0.75d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1918
        ldfd f1, [r2]
        fixz r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1342_end
        .align 2
L1918:
        .word 0xBFE80000, 0x00000000
        .ltorg
C1342_end:
        @ 1343: FIX 1e10d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1919
        ldfd f1, [r2]
        fix r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1343_end
        .align 2
L1919:
        .word 0x4202A05F, 0x20000000
        .ltorg
C1343_end:
        @ 1344: FIXP 1e10d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1920
        ldfd f1, [r2]
        fixp r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1344_end
        .align 2
L1920:
        .word 0x4202A05F, 0x20000000
        .ltorg
C1344_end:
        @ 1345: FIXM 1e10d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1921
        ldfd f1, [r2]
        fixm r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1345_end
        .align 2
L1921:
        .word 0x4202A05F, 0x20000000
        .ltorg
C1345_end:
        @ 1346: FIXZ 1e10d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1922
        ldfd f1, [r2]
        fixz r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1346_end
        .align 2
L1922:
        .word 0x4202A05F, 0x20000000
        .ltorg
C1346_end:
        @ 1347: FIX -2147483648d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1923
        ldfd f1, [r2]
        fix r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1347_end
        .align 2
L1923:
        .word 0xC1E00000, 0x00000000
        .ltorg
C1347_end:
        @ 1348: FIXP -2147483648d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1924
        ldfd f1, [r2]
        fixp r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1348_end
        .align 2
L1924:
        .word 0xC1E00000, 0x00000000
        .ltorg
C1348_end:
        @ 1349: FIXM -2147483648d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1925
        ldfd f1, [r2]
        fixm r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1349_end
        .align 2
L1925:
        .word 0xC1E00000, 0x00000000
        .ltorg
C1349_end:
        @ 1350: FIXZ -2147483648d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1926
        ldfd f1, [r2]
        fixz r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1350_end
        .align 2
L1926:
        .word 0xC1E00000, 0x00000000
        .ltorg
C1350_end:
        @ 1351: FIX 2147483647.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1927
        ldfd f1, [r2]
        fix r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1351_end
        .align 2
L1927:
        .word 0x41DFFFFF, 0xFFE00000
        .ltorg
C1351_end:
        @ 1352: FIXP 2147483647.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1928
        ldfd f1, [r2]
        fixp r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1352_end
        .align 2
L1928:
        .word 0x41DFFFFF, 0xFFE00000
        .ltorg
C1352_end:
        @ 1353: FIXM 2147483647.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1929
        ldfd f1, [r2]
        fixm r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1353_end
        .align 2
L1929:
        .word 0x41DFFFFF, 0xFFE00000
        .ltorg
C1353_end:
        @ 1354: FIXZ 2147483647.5d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1930
        ldfd f1, [r2]
        fixz r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1354_end
        .align 2
L1930:
        .word 0x41DFFFFF, 0xFFE00000
        .ltorg
C1354_end:
        @ 1355: FIX extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1931
        ldfe f1, [r2]
        fix r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1355_end
        .align 2
L1931:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1355_end:
        @ 1356: FIXP extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1932
        ldfe f1, [r2]
        fixp r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1356_end
        .align 2
L1932:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1356_end:
        @ 1357: FIXM extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1933
        ldfe f1, [r2]
        fixm r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1357_end
        .align 2
L1933:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1357_end:
        @ 1358: FIXZ extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1934
        ldfe f1, [r2]
        fixz r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1358_end
        .align 2
L1934:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1358_end:
        @ 1359: FIX NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1935
        ldfd f1, [r2]
        fix r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1359_end
        .align 2
L1935:
        .word 0x7FF80000, 0x00000000
        .ltorg
C1359_end:
        @ 1360: FIXP NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1936
        ldfd f1, [r2]
        fixp r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1360_end
        .align 2
L1936:
        .word 0x7FF80000, 0x00000000
        .ltorg
C1360_end:
        @ 1361: FIXM NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1937
        ldfd f1, [r2]
        fixm r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1361_end
        .align 2
L1937:
        .word 0x7FF80000, 0x00000000
        .ltorg
C1361_end:
        @ 1362: FIXZ NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1938
        ldfd f1, [r2]
        fixz r4, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1362_end
        .align 2
L1938:
        .word 0x7FF80000, 0x00000000
        .ltorg
C1362_end:
        @ 1363: CMF 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1939
        ldfd f1, [r2]
        adr r2, L1940
        ldfd f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1363_end
        .align 2
L1939:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1940:
        .word 0x400D9999, 0x9999999A
        .ltorg
C1363_end:
        @ 1364: CMF 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1941
        ldfs f1, [r2]
        adr r2, L1942
        ldfs f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1364_end
        .align 2
L1941:
        .word 0x3FA00000
        .align 2
L1942:
        .word 0x3DCCCCCD
        .ltorg
C1364_end:
        @ 1365: CMF -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1943
        ldfd f1, [r2]
        adr r2, L1944
        ldfd f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1365_end
        .align 2
L1943:
        .word 0xC0180000, 0x00000000
        .align 2
L1944:
        .word 0x3FD80000, 0x00000000
        .ltorg
C1365_end:
        @ 1366: CMF extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1945
        ldfe f1, [r2]
        adr r2, L1946
        ldfd f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1366_end
        .align 2
L1945:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1946:
        .word 0x400D9999, 0x9999999A
        .ltorg
C1366_end:
        @ 1367: CMF infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1947
        ldfd f1, [r2]
        adr r2, L1948
        ldfd f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1367_end
        .align 2
L1947:
        .word 0x7FF00000, 0x00000000
        .align 2
L1948:
        .word 0x40000000, 0x00000000
        .ltorg
C1367_end:
        @ 1368: CMF quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1949
        ldfd f1, [r2]
        adr r2, L1950
        ldfd f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1368_end
        .align 2
L1949:
        .word 0x7FF80000, 0x00000001
        .align 2
L1950:
        .word 0x40000000, 0x00000000
        .ltorg
C1368_end:
        @ 1369: CMF denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1951
        ldfd f1, [r2]
        adr r2, L1952
        ldfd f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1369_end
        .align 2
L1951:
        .word 0x00000000, 0x00000003
        .align 2
L1952:
        .word 0x40000000, 0x00000000
        .ltorg
C1369_end:
        @ 1370: CMF 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1953
        ldfd f1, [r2]
        mvfd f2, #0
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1370_end
        .align 2
L1953:
        .word 0x3FF00000, 0x00000000
        .ltorg
C1370_end:
        @ 1371: CMF 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1954
        ldfd f1, [r2]
        adr r2, L1955
        ldfd f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1371_end
        .align 2
L1954:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1955:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C1371_end:
        @ 1372: CMF 2d, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1956
        ldfd f1, [r2]
        adr r2, L1957
        ldfd f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1372_end
        .align 2
L1956:
        .word 0x40000000, 0x00000000
        .align 2
L1957:
        .word 0x40000000, 0x00000000
        .ltorg
C1372_end:
        @ 1373: CMF 2d, -2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1958
        ldfd f1, [r2]
        adr r2, L1959
        ldfd f2, [r2]
        cmf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1373_end
        .align 2
L1958:
        .word 0x40000000, 0x00000000
        .align 2
L1959:
        .word 0xC0000000, 0x00000000
        .ltorg
C1373_end:
        @ 1374: CNF 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1960
        ldfd f1, [r2]
        adr r2, L1961
        ldfd f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1374_end
        .align 2
L1960:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1961:
        .word 0x400D9999, 0x9999999A
        .ltorg
C1374_end:
        @ 1375: CNF 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1962
        ldfs f1, [r2]
        adr r2, L1963
        ldfs f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1375_end
        .align 2
L1962:
        .word 0x3FA00000
        .align 2
L1963:
        .word 0x3DCCCCCD
        .ltorg
C1375_end:
        @ 1376: CNF -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1964
        ldfd f1, [r2]
        adr r2, L1965
        ldfd f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1376_end
        .align 2
L1964:
        .word 0xC0180000, 0x00000000
        .align 2
L1965:
        .word 0x3FD80000, 0x00000000
        .ltorg
C1376_end:
        @ 1377: CNF extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1966
        ldfe f1, [r2]
        adr r2, L1967
        ldfd f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1377_end
        .align 2
L1966:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1967:
        .word 0x400D9999, 0x9999999A
        .ltorg
C1377_end:
        @ 1378: CNF infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1968
        ldfd f1, [r2]
        adr r2, L1969
        ldfd f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1378_end
        .align 2
L1968:
        .word 0x7FF00000, 0x00000000
        .align 2
L1969:
        .word 0x40000000, 0x00000000
        .ltorg
C1378_end:
        @ 1379: CNF quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1970
        ldfd f1, [r2]
        adr r2, L1971
        ldfd f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1379_end
        .align 2
L1970:
        .word 0x7FF80000, 0x00000001
        .align 2
L1971:
        .word 0x40000000, 0x00000000
        .ltorg
C1379_end:
        @ 1380: CNF denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1972
        ldfd f1, [r2]
        adr r2, L1973
        ldfd f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1380_end
        .align 2
L1972:
        .word 0x00000000, 0x00000003
        .align 2
L1973:
        .word 0x40000000, 0x00000000
        .ltorg
C1380_end:
        @ 1381: CNF 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1974
        ldfd f1, [r2]
        mvfd f2, #0
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1381_end
        .align 2
L1974:
        .word 0x3FF00000, 0x00000000
        .ltorg
C1381_end:
        @ 1382: CNF 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1975
        ldfd f1, [r2]
        adr r2, L1976
        ldfd f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1382_end
        .align 2
L1975:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1976:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C1382_end:
        @ 1383: CNF 2d, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1977
        ldfd f1, [r2]
        adr r2, L1978
        ldfd f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1383_end
        .align 2
L1977:
        .word 0x40000000, 0x00000000
        .align 2
L1978:
        .word 0x40000000, 0x00000000
        .ltorg
C1383_end:
        @ 1384: CNF 2d, -2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1979
        ldfd f1, [r2]
        adr r2, L1980
        ldfd f2, [r2]
        cnf f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1384_end
        .align 2
L1979:
        .word 0x40000000, 0x00000000
        .align 2
L1980:
        .word 0xC0000000, 0x00000000
        .ltorg
C1384_end:
        @ 1385: CMFE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1981
        ldfd f1, [r2]
        adr r2, L1982
        ldfd f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1385_end
        .align 2
L1981:
        .word 0x3FF19999, 0x9999999A
        .align 2
L1982:
        .word 0x400D9999, 0x9999999A
        .ltorg
C1385_end:
        @ 1386: CMFE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1983
        ldfs f1, [r2]
        adr r2, L1984
        ldfs f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1386_end
        .align 2
L1983:
        .word 0x3FA00000
        .align 2
L1984:
        .word 0x3DCCCCCD
        .ltorg
C1386_end:
        @ 1387: CMFE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1985
        ldfd f1, [r2]
        adr r2, L1986
        ldfd f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1387_end
        .align 2
L1985:
        .word 0xC0180000, 0x00000000
        .align 2
L1986:
        .word 0x3FD80000, 0x00000000
        .ltorg
C1387_end:
        @ 1388: CMFE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1987
        ldfe f1, [r2]
        adr r2, L1988
        ldfd f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1388_end
        .align 2
L1987:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L1988:
        .word 0x400D9999, 0x9999999A
        .ltorg
C1388_end:
        @ 1389: CMFE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1989
        ldfd f1, [r2]
        adr r2, L1990
        ldfd f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1389_end
        .align 2
L1989:
        .word 0x7FF00000, 0x00000000
        .align 2
L1990:
        .word 0x40000000, 0x00000000
        .ltorg
C1389_end:
        @ 1390: CMFE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1991
        ldfd f1, [r2]
        adr r2, L1992
        ldfd f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1390_end
        .align 2
L1991:
        .word 0x7FF80000, 0x00000001
        .align 2
L1992:
        .word 0x40000000, 0x00000000
        .ltorg
C1390_end:
        @ 1391: CMFE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1993
        ldfd f1, [r2]
        adr r2, L1994
        ldfd f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1391_end
        .align 2
L1993:
        .word 0x00000000, 0x00000003
        .align 2
L1994:
        .word 0x40000000, 0x00000000
        .ltorg
C1391_end:
        @ 1392: CMFE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1995
        ldfd f1, [r2]
        mvfd f2, #0
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1392_end
        .align 2
L1995:
        .word 0x3FF00000, 0x00000000
        .ltorg
C1392_end:
        @ 1393: CMFE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1996
        ldfd f1, [r2]
        adr r2, L1997
        ldfd f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1393_end
        .align 2
L1996:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L1997:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C1393_end:
        @ 1394: CMFE 2d, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L1998
        ldfd f1, [r2]
        adr r2, L1999
        ldfd f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1394_end
        .align 2
L1998:
        .word 0x40000000, 0x00000000
        .align 2
L1999:
        .word 0x40000000, 0x00000000
        .ltorg
C1394_end:
        @ 1395: CMFE 2d, -2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2000
        ldfd f1, [r2]
        adr r2, L2001
        ldfd f2, [r2]
        cmfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1395_end
        .align 2
L2000:
        .word 0x40000000, 0x00000000
        .align 2
L2001:
        .word 0xC0000000, 0x00000000
        .ltorg
C1395_end:
        @ 1396: CNFE 1.1d, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2002
        ldfd f1, [r2]
        adr r2, L2003
        ldfd f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1396_end
        .align 2
L2002:
        .word 0x3FF19999, 0x9999999A
        .align 2
L2003:
        .word 0x400D9999, 0x9999999A
        .ltorg
C1396_end:
        @ 1397: CNFE 1.25s, 0.1s
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2004
        ldfs f1, [r2]
        adr r2, L2005
        ldfs f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1397_end
        .align 2
L2004:
        .word 0x3FA00000
        .align 2
L2005:
        .word 0x3DCCCCCD
        .ltorg
C1397_end:
        @ 1398: CNFE -6d, 0.375d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2006
        ldfd f1, [r2]
        adr r2, L2007
        ldfd f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1398_end
        .align 2
L2006:
        .word 0xC0180000, 0x00000000
        .align 2
L2007:
        .word 0x3FD80000, 0x00000000
        .ltorg
C1398_end:
        @ 1399: CNFE extended 4/3, 3.7d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2008
        ldfe f1, [r2]
        adr r2, L2009
        ldfd f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1399_end
        .align 2
L2008:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L2009:
        .word 0x400D9999, 0x9999999A
        .ltorg
C1399_end:
        @ 1400: CNFE infinity, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2010
        ldfd f1, [r2]
        adr r2, L2011
        ldfd f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1400_end
        .align 2
L2010:
        .word 0x7FF00000, 0x00000000
        .align 2
L2011:
        .word 0x40000000, 0x00000000
        .ltorg
C1400_end:
        @ 1401: CNFE quiet NaN, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2012
        ldfd f1, [r2]
        adr r2, L2013
        ldfd f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1401_end
        .align 2
L2012:
        .word 0x7FF80000, 0x00000001
        .align 2
L2013:
        .word 0x40000000, 0x00000000
        .ltorg
C1401_end:
        @ 1402: CNFE denormal, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2014
        ldfd f1, [r2]
        adr r2, L2015
        ldfd f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1402_end
        .align 2
L2014:
        .word 0x00000000, 0x00000003
        .align 2
L2015:
        .word 0x40000000, 0x00000000
        .ltorg
C1402_end:
        @ 1403: CNFE 1d, 0
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2016
        ldfd f1, [r2]
        mvfd f2, #0
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1403_end
        .align 2
L2016:
        .word 0x3FF00000, 0x00000000
        .ltorg
C1403_end:
        @ 1404: CNFE 1e300d, 1e300d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2017
        ldfd f1, [r2]
        adr r2, L2018
        ldfd f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1404_end
        .align 2
L2017:
        .word 0x7E37E43C, 0x8800759C
        .align 2
L2018:
        .word 0x7E37E43C, 0x8800759C
        .ltorg
C1404_end:
        @ 1405: CNFE 2d, 2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2019
        ldfd f1, [r2]
        adr r2, L2020
        ldfd f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1405_end
        .align 2
L2019:
        .word 0x40000000, 0x00000000
        .align 2
L2020:
        .word 0x40000000, 0x00000000
        .ltorg
C1405_end:
        @ 1406: CNFE 2d, -2d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2021
        ldfd f1, [r2]
        adr r2, L2022
        ldfd f2, [r2]
        cnfe f1, f2
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1406_end
        .align 2
L2021:
        .word 0x40000000, 0x00000000
        .align 2
L2022:
        .word 0xC0000000, 0x00000000
        .ltorg
C1406_end:
        @ 1407: WFS and RFS: the enables
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        ldr r3, =0x00000F00
        wfs r3
        rfs r4
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1407_end
        .ltorg
C1407_end:
        @ 1408: LDFD then STFD 1.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2023
        ldfd f1, [r2]
        add r5, r9, #64
        stfd f1, [r5, #-8]!
        ldmia r5, {r3, r4}
        eor r4, r4, r3
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1408_end
        .align 2
L2023:
        .word 0x3FF19999, 0x9999999A
        .ltorg
C1408_end:
        @ 1409: LDFD then STFS 1.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2024
        ldfd f1, [r2]
        add r5, r9, #64
        stfs f1, [r5]
        ldr r4, [r5]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1409_end
        .align 2
L2024:
        .word 0x3FF19999, 0x9999999A
        .ltorg
C1409_end:
        @ 1410: LDFD then STFP 1.1d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2025
        ldfd f1, [r2]
        add r5, r9, #64
        stfp f1, [r5]
        ldmia r5, {r1, r3, r4}
        eor r4, r4, r1
        eor r4, r4, r3
        ldfp f0, [r5]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1410_end
        .align 2
L2025:
        .word 0x3FF19999, 0x9999999A
        .ltorg
C1410_end:
        @ 1411: LDFD then STFD -0d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2026
        ldfd f1, [r2]
        add r5, r9, #64
        stfd f1, [r5, #-8]!
        ldmia r5, {r3, r4}
        eor r4, r4, r3
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1411_end
        .align 2
L2026:
        .word 0x80000000, 0x00000000
        .ltorg
C1411_end:
        @ 1412: LDFD then STFS -0d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2027
        ldfd f1, [r2]
        add r5, r9, #64
        stfs f1, [r5]
        ldr r4, [r5]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1412_end
        .align 2
L2027:
        .word 0x80000000, 0x00000000
        .ltorg
C1412_end:
        @ 1413: LDFD then STFP -0d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2028
        ldfd f1, [r2]
        add r5, r9, #64
        stfp f1, [r5]
        ldmia r5, {r1, r3, r4}
        eor r4, r4, r1
        eor r4, r4, r3
        ldfp f0, [r5]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1413_end
        .align 2
L2028:
        .word 0x80000000, 0x00000000
        .ltorg
C1413_end:
        @ 1414: LDFD then STFD 1e-310d (denormal)
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2029
        ldfd f1, [r2]
        add r5, r9, #64
        stfd f1, [r5, #-8]!
        ldmia r5, {r3, r4}
        eor r4, r4, r3
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1414_end
        .align 2
L2029:
        .word 0x00001268, 0x8B70E62B
        .ltorg
C1414_end:
        @ 1415: LDFD then STFS 1e-310d (denormal)
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2030
        ldfd f1, [r2]
        add r5, r9, #64
        stfs f1, [r5]
        ldr r4, [r5]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1415_end
        .align 2
L2030:
        .word 0x00001268, 0x8B70E62B
        .ltorg
C1415_end:
        @ 1416: LDFD then STFP 1e-310d (denormal)
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2031
        ldfd f1, [r2]
        add r5, r9, #64
        stfp f1, [r5]
        ldmia r5, {r1, r3, r4}
        eor r4, r4, r1
        eor r4, r4, r3
        ldfp f0, [r5]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1416_end
        .align 2
L2031:
        .word 0x00001268, 0x8B70E62B
        .ltorg
C1416_end:
        @ 1417: LDFD then STFD NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2032
        ldfd f1, [r2]
        add r5, r9, #64
        stfd f1, [r5, #-8]!
        ldmia r5, {r3, r4}
        eor r4, r4, r3
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1417_end
        .align 2
L2032:
        .word 0x7FF80000, 0x00000123
        .ltorg
C1417_end:
        @ 1418: LDFD then STFS NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2033
        ldfd f1, [r2]
        add r5, r9, #64
        stfs f1, [r5]
        ldr r4, [r5]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1418_end
        .align 2
L2033:
        .word 0x7FF80000, 0x00000123
        .ltorg
C1418_end:
        @ 1419: LDFD then STFP NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2034
        ldfd f1, [r2]
        add r5, r9, #64
        stfp f1, [r5]
        ldmia r5, {r1, r3, r4}
        eor r4, r4, r1
        eor r4, r4, r3
        ldfp f0, [r5]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1419_end
        .align 2
L2034:
        .word 0x7FF80000, 0x00000123
        .ltorg
C1419_end:
        @ 1420: LDFD then STFD 3d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2035
        ldfd f1, [r2]
        add r5, r9, #64
        stfd f1, [r5, #-8]!
        ldmia r5, {r3, r4}
        eor r4, r4, r3
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1420_end
        .align 2
L2035:
        .word 0x40080000, 0x00000000
        .ltorg
C1420_end:
        @ 1421: LDFD then STFS 3d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2036
        ldfd f1, [r2]
        add r5, r9, #64
        stfs f1, [r5]
        ldr r4, [r5]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1421_end
        .align 2
L2036:
        .word 0x40080000, 0x00000000
        .ltorg
C1421_end:
        @ 1422: LDFD then STFP 3d
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2037
        ldfd f1, [r2]
        add r5, r9, #64
        stfp f1, [r5]
        ldmia r5, {r1, r3, r4}
        eor r4, r4, r1
        eor r4, r4, r3
        ldfp f0, [r5]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1422_end
        .align 2
L2037:
        .word 0x40080000, 0x00000000
        .ltorg
C1422_end:
        @ 1423: STFD of 1.5: the high word first
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2038
        ldfd f1, [r2]
        add r5, r9, #64
        stfd f1, [r5]
        ldr r4, [r5]
        mvfe f0, f1
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1423_end
        .align 2
L2038:
        .word 0x3FF80000, 0x00000000
        .ltorg
C1423_end:
        @ 1424: LDFS 0.1s then STFE
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2039
        ldfs f0, [r2]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1424_end
        .align 2
L2039:
        .word 0x3DCCCCCD
        .ltorg
C1424_end:
        @ 1425: LDFE then STFE of extended 4/3
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2040
        ldfe f0, [r2]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1425_end
        .align 2
L2040:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .ltorg
C1425_end:
        @ 1426: LDFE of an unnormalised number
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2041
        ldfe f0, [r2]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1426_end
        .align 2
L2041:
        .word 0x00003FFF, 0x40000000, 0x00000000
        .ltorg
C1426_end:
        @ 1427: LDFE of an extended infinity
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2042
        ldfe f0, [r2]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1427_end
        .align 2
L2042:
        .word 0x00007FFF, 0x00000000, 0x00000000
        .ltorg
C1427_end:
        @ 1428: SFM and LFM of four registers, one of them a NaN
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2043
        ldfd f4, [r2]
        adr r2, L2044
        ldfe f5, [r2]
        adr r2, L2045
        ldfd f6, [r2]
        adr r2, L2046
        ldfs f7, [r2]
        add r5, r9, #128
        sfm f4, 4, [r5]
        mvfd f4, #0
        mvfd f5, #0
        mvfd f6, #0
        mvfd f7, #0
        lfm f4, 4, [r5]
        adfd f0, f4, f7
        ldr r4, [r5, #12]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1428_end
        .align 2
L2043:
        .word 0x3FD55555, 0x55555555
        .align 2
L2044:
        .word 0x00003FFF, 0xAAAAAAAA, 0xAAAAAAAB
        .align 2
L2045:
        .word 0x7FF80000, 0x00000001
        .align 2
L2046:
        .word 0xC0000000
        .ltorg
C1428_end:
        @ 1429: SFM and LFM with writeback
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2047
        ldfd f1, [r2]
        add r5, r9, #128
        mov r6, r5
        sfm f1, 1, [r5, #12]!
        sub r4, r5, r6
        lfm f0, 1, [r6, #12]
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1429_end
        .align 2
L2047:
        .word 0x40140000, 0x00000000
        .ltorg
C1429_end:
        @ 1430: LDFD with writeback, post-indexed
        mov r1, #0
        wfs r1
        mov r4, #0
        mvfe f0, #0
        msr cpsr_f, #0
        adr r2, L2048
        ldfd f1, [r2]
        add r5, r9, #128
        stfd f1, [r5]
        ldfd f0, [r5], #8
        sub r4, r5, r9
        stfe f0, [r10], #12
        rfs r1
        str r1, [r10], #4
        str r4, [r10], #4
        mrs r1, apsr
        and r1, r1, #0xF0000000
        str r1, [r10], #4
        b C1430_end
        .align 2
L2048:
        .word 0x401C0000, 0x00000000
        .ltorg
C1430_end:
        pop {r4-r11, pc}
        .ltorg
names:
        .asciz "ADFS 1.1d, 3.7d"
        .asciz "ADFSP 1.1d, 3.7d"
        .asciz "ADFSM 1.1d, 3.7d"
        .asciz "ADFSZ 1.1d, 3.7d"
        .asciz "ADFD 1.1d, 3.7d"
        .asciz "ADFDP 1.1d, 3.7d"
        .asciz "ADFDM 1.1d, 3.7d"
        .asciz "ADFDZ 1.1d, 3.7d"
        .asciz "ADFE 1.1d, 3.7d"
        .asciz "ADFEP 1.1d, 3.7d"
        .asciz "ADFEM 1.1d, 3.7d"
        .asciz "ADFEZ 1.1d, 3.7d"
        .asciz "ADFS 1.25s, 0.1s"
        .asciz "ADFSP 1.25s, 0.1s"
        .asciz "ADFSM 1.25s, 0.1s"
        .asciz "ADFSZ 1.25s, 0.1s"
        .asciz "ADFD 1.25s, 0.1s"
        .asciz "ADFDP 1.25s, 0.1s"
        .asciz "ADFDM 1.25s, 0.1s"
        .asciz "ADFDZ 1.25s, 0.1s"
        .asciz "ADFE 1.25s, 0.1s"
        .asciz "ADFEP 1.25s, 0.1s"
        .asciz "ADFEM 1.25s, 0.1s"
        .asciz "ADFEZ 1.25s, 0.1s"
        .asciz "ADFS -6d, 0.375d"
        .asciz "ADFSP -6d, 0.375d"
        .asciz "ADFSM -6d, 0.375d"
        .asciz "ADFSZ -6d, 0.375d"
        .asciz "ADFD -6d, 0.375d"
        .asciz "ADFDP -6d, 0.375d"
        .asciz "ADFDM -6d, 0.375d"
        .asciz "ADFDZ -6d, 0.375d"
        .asciz "ADFE -6d, 0.375d"
        .asciz "ADFEP -6d, 0.375d"
        .asciz "ADFEM -6d, 0.375d"
        .asciz "ADFEZ -6d, 0.375d"
        .asciz "ADFS extended 4/3, 3.7d"
        .asciz "ADFSP extended 4/3, 3.7d"
        .asciz "ADFSM extended 4/3, 3.7d"
        .asciz "ADFSZ extended 4/3, 3.7d"
        .asciz "ADFD extended 4/3, 3.7d"
        .asciz "ADFDP extended 4/3, 3.7d"
        .asciz "ADFDM extended 4/3, 3.7d"
        .asciz "ADFDZ extended 4/3, 3.7d"
        .asciz "ADFE extended 4/3, 3.7d"
        .asciz "ADFEP extended 4/3, 3.7d"
        .asciz "ADFEM extended 4/3, 3.7d"
        .asciz "ADFEZ extended 4/3, 3.7d"
        .asciz "ADFS infinity, 2d"
        .asciz "ADFSP infinity, 2d"
        .asciz "ADFSM infinity, 2d"
        .asciz "ADFSZ infinity, 2d"
        .asciz "ADFD infinity, 2d"
        .asciz "ADFDP infinity, 2d"
        .asciz "ADFDM infinity, 2d"
        .asciz "ADFDZ infinity, 2d"
        .asciz "ADFE infinity, 2d"
        .asciz "ADFEP infinity, 2d"
        .asciz "ADFEM infinity, 2d"
        .asciz "ADFEZ infinity, 2d"
        .asciz "ADFS quiet NaN, 2d"
        .asciz "ADFSP quiet NaN, 2d"
        .asciz "ADFSM quiet NaN, 2d"
        .asciz "ADFSZ quiet NaN, 2d"
        .asciz "ADFD quiet NaN, 2d"
        .asciz "ADFDP quiet NaN, 2d"
        .asciz "ADFDM quiet NaN, 2d"
        .asciz "ADFDZ quiet NaN, 2d"
        .asciz "ADFE quiet NaN, 2d"
        .asciz "ADFEP quiet NaN, 2d"
        .asciz "ADFEM quiet NaN, 2d"
        .asciz "ADFEZ quiet NaN, 2d"
        .asciz "ADFS denormal, 2d"
        .asciz "ADFSP denormal, 2d"
        .asciz "ADFSM denormal, 2d"
        .asciz "ADFSZ denormal, 2d"
        .asciz "ADFD denormal, 2d"
        .asciz "ADFDP denormal, 2d"
        .asciz "ADFDM denormal, 2d"
        .asciz "ADFDZ denormal, 2d"
        .asciz "ADFE denormal, 2d"
        .asciz "ADFEP denormal, 2d"
        .asciz "ADFEM denormal, 2d"
        .asciz "ADFEZ denormal, 2d"
        .asciz "ADFS 1d, 0"
        .asciz "ADFSP 1d, 0"
        .asciz "ADFSM 1d, 0"
        .asciz "ADFSZ 1d, 0"
        .asciz "ADFD 1d, 0"
        .asciz "ADFDP 1d, 0"
        .asciz "ADFDM 1d, 0"
        .asciz "ADFDZ 1d, 0"
        .asciz "ADFE 1d, 0"
        .asciz "ADFEP 1d, 0"
        .asciz "ADFEM 1d, 0"
        .asciz "ADFEZ 1d, 0"
        .asciz "ADFS 1e300d, 1e300d"
        .asciz "ADFSP 1e300d, 1e300d"
        .asciz "ADFSM 1e300d, 1e300d"
        .asciz "ADFSZ 1e300d, 1e300d"
        .asciz "ADFD 1e300d, 1e300d"
        .asciz "ADFDP 1e300d, 1e300d"
        .asciz "ADFDM 1e300d, 1e300d"
        .asciz "ADFDZ 1e300d, 1e300d"
        .asciz "ADFE 1e300d, 1e300d"
        .asciz "ADFEP 1e300d, 1e300d"
        .asciz "ADFEM 1e300d, 1e300d"
        .asciz "ADFEZ 1e300d, 1e300d"
        .asciz "MUFS 1.1d, 3.7d"
        .asciz "MUFSP 1.1d, 3.7d"
        .asciz "MUFSM 1.1d, 3.7d"
        .asciz "MUFSZ 1.1d, 3.7d"
        .asciz "MUFD 1.1d, 3.7d"
        .asciz "MUFDP 1.1d, 3.7d"
        .asciz "MUFDM 1.1d, 3.7d"
        .asciz "MUFDZ 1.1d, 3.7d"
        .asciz "MUFE 1.1d, 3.7d"
        .asciz "MUFEP 1.1d, 3.7d"
        .asciz "MUFEM 1.1d, 3.7d"
        .asciz "MUFEZ 1.1d, 3.7d"
        .asciz "MUFS 1.25s, 0.1s"
        .asciz "MUFSP 1.25s, 0.1s"
        .asciz "MUFSM 1.25s, 0.1s"
        .asciz "MUFSZ 1.25s, 0.1s"
        .asciz "MUFD 1.25s, 0.1s"
        .asciz "MUFDP 1.25s, 0.1s"
        .asciz "MUFDM 1.25s, 0.1s"
        .asciz "MUFDZ 1.25s, 0.1s"
        .asciz "MUFE 1.25s, 0.1s"
        .asciz "MUFEP 1.25s, 0.1s"
        .asciz "MUFEM 1.25s, 0.1s"
        .asciz "MUFEZ 1.25s, 0.1s"
        .asciz "MUFS -6d, 0.375d"
        .asciz "MUFSP -6d, 0.375d"
        .asciz "MUFSM -6d, 0.375d"
        .asciz "MUFSZ -6d, 0.375d"
        .asciz "MUFD -6d, 0.375d"
        .asciz "MUFDP -6d, 0.375d"
        .asciz "MUFDM -6d, 0.375d"
        .asciz "MUFDZ -6d, 0.375d"
        .asciz "MUFE -6d, 0.375d"
        .asciz "MUFEP -6d, 0.375d"
        .asciz "MUFEM -6d, 0.375d"
        .asciz "MUFEZ -6d, 0.375d"
        .asciz "MUFS extended 4/3, 3.7d"
        .asciz "MUFSP extended 4/3, 3.7d"
        .asciz "MUFSM extended 4/3, 3.7d"
        .asciz "MUFSZ extended 4/3, 3.7d"
        .asciz "MUFD extended 4/3, 3.7d"
        .asciz "MUFDP extended 4/3, 3.7d"
        .asciz "MUFDM extended 4/3, 3.7d"
        .asciz "MUFDZ extended 4/3, 3.7d"
        .asciz "MUFE extended 4/3, 3.7d"
        .asciz "MUFEP extended 4/3, 3.7d"
        .asciz "MUFEM extended 4/3, 3.7d"
        .asciz "MUFEZ extended 4/3, 3.7d"
        .asciz "MUFS infinity, 2d"
        .asciz "MUFSP infinity, 2d"
        .asciz "MUFSM infinity, 2d"
        .asciz "MUFSZ infinity, 2d"
        .asciz "MUFD infinity, 2d"
        .asciz "MUFDP infinity, 2d"
        .asciz "MUFDM infinity, 2d"
        .asciz "MUFDZ infinity, 2d"
        .asciz "MUFE infinity, 2d"
        .asciz "MUFEP infinity, 2d"
        .asciz "MUFEM infinity, 2d"
        .asciz "MUFEZ infinity, 2d"
        .asciz "MUFS quiet NaN, 2d"
        .asciz "MUFSP quiet NaN, 2d"
        .asciz "MUFSM quiet NaN, 2d"
        .asciz "MUFSZ quiet NaN, 2d"
        .asciz "MUFD quiet NaN, 2d"
        .asciz "MUFDP quiet NaN, 2d"
        .asciz "MUFDM quiet NaN, 2d"
        .asciz "MUFDZ quiet NaN, 2d"
        .asciz "MUFE quiet NaN, 2d"
        .asciz "MUFEP quiet NaN, 2d"
        .asciz "MUFEM quiet NaN, 2d"
        .asciz "MUFEZ quiet NaN, 2d"
        .asciz "MUFS denormal, 2d"
        .asciz "MUFSP denormal, 2d"
        .asciz "MUFSM denormal, 2d"
        .asciz "MUFSZ denormal, 2d"
        .asciz "MUFD denormal, 2d"
        .asciz "MUFDP denormal, 2d"
        .asciz "MUFDM denormal, 2d"
        .asciz "MUFDZ denormal, 2d"
        .asciz "MUFE denormal, 2d"
        .asciz "MUFEP denormal, 2d"
        .asciz "MUFEM denormal, 2d"
        .asciz "MUFEZ denormal, 2d"
        .asciz "MUFS 1d, 0"
        .asciz "MUFSP 1d, 0"
        .asciz "MUFSM 1d, 0"
        .asciz "MUFSZ 1d, 0"
        .asciz "MUFD 1d, 0"
        .asciz "MUFDP 1d, 0"
        .asciz "MUFDM 1d, 0"
        .asciz "MUFDZ 1d, 0"
        .asciz "MUFE 1d, 0"
        .asciz "MUFEP 1d, 0"
        .asciz "MUFEM 1d, 0"
        .asciz "MUFEZ 1d, 0"
        .asciz "MUFS 1e300d, 1e300d"
        .asciz "MUFSP 1e300d, 1e300d"
        .asciz "MUFSM 1e300d, 1e300d"
        .asciz "MUFSZ 1e300d, 1e300d"
        .asciz "MUFD 1e300d, 1e300d"
        .asciz "MUFDP 1e300d, 1e300d"
        .asciz "MUFDM 1e300d, 1e300d"
        .asciz "MUFDZ 1e300d, 1e300d"
        .asciz "MUFE 1e300d, 1e300d"
        .asciz "MUFEP 1e300d, 1e300d"
        .asciz "MUFEM 1e300d, 1e300d"
        .asciz "MUFEZ 1e300d, 1e300d"
        .asciz "SUFS 1.1d, 3.7d"
        .asciz "SUFSP 1.1d, 3.7d"
        .asciz "SUFSM 1.1d, 3.7d"
        .asciz "SUFSZ 1.1d, 3.7d"
        .asciz "SUFD 1.1d, 3.7d"
        .asciz "SUFDP 1.1d, 3.7d"
        .asciz "SUFDM 1.1d, 3.7d"
        .asciz "SUFDZ 1.1d, 3.7d"
        .asciz "SUFE 1.1d, 3.7d"
        .asciz "SUFEP 1.1d, 3.7d"
        .asciz "SUFEM 1.1d, 3.7d"
        .asciz "SUFEZ 1.1d, 3.7d"
        .asciz "SUFS 1.25s, 0.1s"
        .asciz "SUFSP 1.25s, 0.1s"
        .asciz "SUFSM 1.25s, 0.1s"
        .asciz "SUFSZ 1.25s, 0.1s"
        .asciz "SUFD 1.25s, 0.1s"
        .asciz "SUFDP 1.25s, 0.1s"
        .asciz "SUFDM 1.25s, 0.1s"
        .asciz "SUFDZ 1.25s, 0.1s"
        .asciz "SUFE 1.25s, 0.1s"
        .asciz "SUFEP 1.25s, 0.1s"
        .asciz "SUFEM 1.25s, 0.1s"
        .asciz "SUFEZ 1.25s, 0.1s"
        .asciz "SUFS -6d, 0.375d"
        .asciz "SUFSP -6d, 0.375d"
        .asciz "SUFSM -6d, 0.375d"
        .asciz "SUFSZ -6d, 0.375d"
        .asciz "SUFD -6d, 0.375d"
        .asciz "SUFDP -6d, 0.375d"
        .asciz "SUFDM -6d, 0.375d"
        .asciz "SUFDZ -6d, 0.375d"
        .asciz "SUFE -6d, 0.375d"
        .asciz "SUFEP -6d, 0.375d"
        .asciz "SUFEM -6d, 0.375d"
        .asciz "SUFEZ -6d, 0.375d"
        .asciz "SUFS extended 4/3, 3.7d"
        .asciz "SUFSP extended 4/3, 3.7d"
        .asciz "SUFSM extended 4/3, 3.7d"
        .asciz "SUFSZ extended 4/3, 3.7d"
        .asciz "SUFD extended 4/3, 3.7d"
        .asciz "SUFDP extended 4/3, 3.7d"
        .asciz "SUFDM extended 4/3, 3.7d"
        .asciz "SUFDZ extended 4/3, 3.7d"
        .asciz "SUFE extended 4/3, 3.7d"
        .asciz "SUFEP extended 4/3, 3.7d"
        .asciz "SUFEM extended 4/3, 3.7d"
        .asciz "SUFEZ extended 4/3, 3.7d"
        .asciz "SUFS infinity, 2d"
        .asciz "SUFSP infinity, 2d"
        .asciz "SUFSM infinity, 2d"
        .asciz "SUFSZ infinity, 2d"
        .asciz "SUFD infinity, 2d"
        .asciz "SUFDP infinity, 2d"
        .asciz "SUFDM infinity, 2d"
        .asciz "SUFDZ infinity, 2d"
        .asciz "SUFE infinity, 2d"
        .asciz "SUFEP infinity, 2d"
        .asciz "SUFEM infinity, 2d"
        .asciz "SUFEZ infinity, 2d"
        .asciz "SUFS quiet NaN, 2d"
        .asciz "SUFSP quiet NaN, 2d"
        .asciz "SUFSM quiet NaN, 2d"
        .asciz "SUFSZ quiet NaN, 2d"
        .asciz "SUFD quiet NaN, 2d"
        .asciz "SUFDP quiet NaN, 2d"
        .asciz "SUFDM quiet NaN, 2d"
        .asciz "SUFDZ quiet NaN, 2d"
        .asciz "SUFE quiet NaN, 2d"
        .asciz "SUFEP quiet NaN, 2d"
        .asciz "SUFEM quiet NaN, 2d"
        .asciz "SUFEZ quiet NaN, 2d"
        .asciz "SUFS denormal, 2d"
        .asciz "SUFSP denormal, 2d"
        .asciz "SUFSM denormal, 2d"
        .asciz "SUFSZ denormal, 2d"
        .asciz "SUFD denormal, 2d"
        .asciz "SUFDP denormal, 2d"
        .asciz "SUFDM denormal, 2d"
        .asciz "SUFDZ denormal, 2d"
        .asciz "SUFE denormal, 2d"
        .asciz "SUFEP denormal, 2d"
        .asciz "SUFEM denormal, 2d"
        .asciz "SUFEZ denormal, 2d"
        .asciz "SUFS 1d, 0"
        .asciz "SUFSP 1d, 0"
        .asciz "SUFSM 1d, 0"
        .asciz "SUFSZ 1d, 0"
        .asciz "SUFD 1d, 0"
        .asciz "SUFDP 1d, 0"
        .asciz "SUFDM 1d, 0"
        .asciz "SUFDZ 1d, 0"
        .asciz "SUFE 1d, 0"
        .asciz "SUFEP 1d, 0"
        .asciz "SUFEM 1d, 0"
        .asciz "SUFEZ 1d, 0"
        .asciz "SUFS 1e300d, 1e300d"
        .asciz "SUFSP 1e300d, 1e300d"
        .asciz "SUFSM 1e300d, 1e300d"
        .asciz "SUFSZ 1e300d, 1e300d"
        .asciz "SUFD 1e300d, 1e300d"
        .asciz "SUFDP 1e300d, 1e300d"
        .asciz "SUFDM 1e300d, 1e300d"
        .asciz "SUFDZ 1e300d, 1e300d"
        .asciz "SUFE 1e300d, 1e300d"
        .asciz "SUFEP 1e300d, 1e300d"
        .asciz "SUFEM 1e300d, 1e300d"
        .asciz "SUFEZ 1e300d, 1e300d"
        .asciz "RSFS 1.1d, 3.7d"
        .asciz "RSFSP 1.1d, 3.7d"
        .asciz "RSFSM 1.1d, 3.7d"
        .asciz "RSFSZ 1.1d, 3.7d"
        .asciz "RSFD 1.1d, 3.7d"
        .asciz "RSFDP 1.1d, 3.7d"
        .asciz "RSFDM 1.1d, 3.7d"
        .asciz "RSFDZ 1.1d, 3.7d"
        .asciz "RSFE 1.1d, 3.7d"
        .asciz "RSFEP 1.1d, 3.7d"
        .asciz "RSFEM 1.1d, 3.7d"
        .asciz "RSFEZ 1.1d, 3.7d"
        .asciz "RSFS 1.25s, 0.1s"
        .asciz "RSFSP 1.25s, 0.1s"
        .asciz "RSFSM 1.25s, 0.1s"
        .asciz "RSFSZ 1.25s, 0.1s"
        .asciz "RSFD 1.25s, 0.1s"
        .asciz "RSFDP 1.25s, 0.1s"
        .asciz "RSFDM 1.25s, 0.1s"
        .asciz "RSFDZ 1.25s, 0.1s"
        .asciz "RSFE 1.25s, 0.1s"
        .asciz "RSFEP 1.25s, 0.1s"
        .asciz "RSFEM 1.25s, 0.1s"
        .asciz "RSFEZ 1.25s, 0.1s"
        .asciz "RSFS -6d, 0.375d"
        .asciz "RSFSP -6d, 0.375d"
        .asciz "RSFSM -6d, 0.375d"
        .asciz "RSFSZ -6d, 0.375d"
        .asciz "RSFD -6d, 0.375d"
        .asciz "RSFDP -6d, 0.375d"
        .asciz "RSFDM -6d, 0.375d"
        .asciz "RSFDZ -6d, 0.375d"
        .asciz "RSFE -6d, 0.375d"
        .asciz "RSFEP -6d, 0.375d"
        .asciz "RSFEM -6d, 0.375d"
        .asciz "RSFEZ -6d, 0.375d"
        .asciz "RSFS extended 4/3, 3.7d"
        .asciz "RSFSP extended 4/3, 3.7d"
        .asciz "RSFSM extended 4/3, 3.7d"
        .asciz "RSFSZ extended 4/3, 3.7d"
        .asciz "RSFD extended 4/3, 3.7d"
        .asciz "RSFDP extended 4/3, 3.7d"
        .asciz "RSFDM extended 4/3, 3.7d"
        .asciz "RSFDZ extended 4/3, 3.7d"
        .asciz "RSFE extended 4/3, 3.7d"
        .asciz "RSFEP extended 4/3, 3.7d"
        .asciz "RSFEM extended 4/3, 3.7d"
        .asciz "RSFEZ extended 4/3, 3.7d"
        .asciz "RSFS infinity, 2d"
        .asciz "RSFSP infinity, 2d"
        .asciz "RSFSM infinity, 2d"
        .asciz "RSFSZ infinity, 2d"
        .asciz "RSFD infinity, 2d"
        .asciz "RSFDP infinity, 2d"
        .asciz "RSFDM infinity, 2d"
        .asciz "RSFDZ infinity, 2d"
        .asciz "RSFE infinity, 2d"
        .asciz "RSFEP infinity, 2d"
        .asciz "RSFEM infinity, 2d"
        .asciz "RSFEZ infinity, 2d"
        .asciz "RSFS quiet NaN, 2d"
        .asciz "RSFSP quiet NaN, 2d"
        .asciz "RSFSM quiet NaN, 2d"
        .asciz "RSFSZ quiet NaN, 2d"
        .asciz "RSFD quiet NaN, 2d"
        .asciz "RSFDP quiet NaN, 2d"
        .asciz "RSFDM quiet NaN, 2d"
        .asciz "RSFDZ quiet NaN, 2d"
        .asciz "RSFE quiet NaN, 2d"
        .asciz "RSFEP quiet NaN, 2d"
        .asciz "RSFEM quiet NaN, 2d"
        .asciz "RSFEZ quiet NaN, 2d"
        .asciz "RSFS denormal, 2d"
        .asciz "RSFSP denormal, 2d"
        .asciz "RSFSM denormal, 2d"
        .asciz "RSFSZ denormal, 2d"
        .asciz "RSFD denormal, 2d"
        .asciz "RSFDP denormal, 2d"
        .asciz "RSFDM denormal, 2d"
        .asciz "RSFDZ denormal, 2d"
        .asciz "RSFE denormal, 2d"
        .asciz "RSFEP denormal, 2d"
        .asciz "RSFEM denormal, 2d"
        .asciz "RSFEZ denormal, 2d"
        .asciz "RSFS 1d, 0"
        .asciz "RSFSP 1d, 0"
        .asciz "RSFSM 1d, 0"
        .asciz "RSFSZ 1d, 0"
        .asciz "RSFD 1d, 0"
        .asciz "RSFDP 1d, 0"
        .asciz "RSFDM 1d, 0"
        .asciz "RSFDZ 1d, 0"
        .asciz "RSFE 1d, 0"
        .asciz "RSFEP 1d, 0"
        .asciz "RSFEM 1d, 0"
        .asciz "RSFEZ 1d, 0"
        .asciz "RSFS 1e300d, 1e300d"
        .asciz "RSFSP 1e300d, 1e300d"
        .asciz "RSFSM 1e300d, 1e300d"
        .asciz "RSFSZ 1e300d, 1e300d"
        .asciz "RSFD 1e300d, 1e300d"
        .asciz "RSFDP 1e300d, 1e300d"
        .asciz "RSFDM 1e300d, 1e300d"
        .asciz "RSFDZ 1e300d, 1e300d"
        .asciz "RSFE 1e300d, 1e300d"
        .asciz "RSFEP 1e300d, 1e300d"
        .asciz "RSFEM 1e300d, 1e300d"
        .asciz "RSFEZ 1e300d, 1e300d"
        .asciz "DVFS 1.1d, 3.7d"
        .asciz "DVFSP 1.1d, 3.7d"
        .asciz "DVFSM 1.1d, 3.7d"
        .asciz "DVFSZ 1.1d, 3.7d"
        .asciz "DVFD 1.1d, 3.7d"
        .asciz "DVFDP 1.1d, 3.7d"
        .asciz "DVFDM 1.1d, 3.7d"
        .asciz "DVFDZ 1.1d, 3.7d"
        .asciz "DVFE 1.1d, 3.7d"
        .asciz "DVFEP 1.1d, 3.7d"
        .asciz "DVFEM 1.1d, 3.7d"
        .asciz "DVFEZ 1.1d, 3.7d"
        .asciz "DVFS 1.25s, 0.1s"
        .asciz "DVFSP 1.25s, 0.1s"
        .asciz "DVFSM 1.25s, 0.1s"
        .asciz "DVFSZ 1.25s, 0.1s"
        .asciz "DVFD 1.25s, 0.1s"
        .asciz "DVFDP 1.25s, 0.1s"
        .asciz "DVFDM 1.25s, 0.1s"
        .asciz "DVFDZ 1.25s, 0.1s"
        .asciz "DVFE 1.25s, 0.1s"
        .asciz "DVFEP 1.25s, 0.1s"
        .asciz "DVFEM 1.25s, 0.1s"
        .asciz "DVFEZ 1.25s, 0.1s"
        .asciz "DVFS -6d, 0.375d"
        .asciz "DVFSP -6d, 0.375d"
        .asciz "DVFSM -6d, 0.375d"
        .asciz "DVFSZ -6d, 0.375d"
        .asciz "DVFD -6d, 0.375d"
        .asciz "DVFDP -6d, 0.375d"
        .asciz "DVFDM -6d, 0.375d"
        .asciz "DVFDZ -6d, 0.375d"
        .asciz "DVFE -6d, 0.375d"
        .asciz "DVFEP -6d, 0.375d"
        .asciz "DVFEM -6d, 0.375d"
        .asciz "DVFEZ -6d, 0.375d"
        .asciz "DVFS extended 4/3, 3.7d"
        .asciz "DVFSP extended 4/3, 3.7d"
        .asciz "DVFSM extended 4/3, 3.7d"
        .asciz "DVFSZ extended 4/3, 3.7d"
        .asciz "DVFD extended 4/3, 3.7d"
        .asciz "DVFDP extended 4/3, 3.7d"
        .asciz "DVFDM extended 4/3, 3.7d"
        .asciz "DVFDZ extended 4/3, 3.7d"
        .asciz "DVFE extended 4/3, 3.7d"
        .asciz "DVFEP extended 4/3, 3.7d"
        .asciz "DVFEM extended 4/3, 3.7d"
        .asciz "DVFEZ extended 4/3, 3.7d"
        .asciz "DVFS infinity, 2d"
        .asciz "DVFSP infinity, 2d"
        .asciz "DVFSM infinity, 2d"
        .asciz "DVFSZ infinity, 2d"
        .asciz "DVFD infinity, 2d"
        .asciz "DVFDP infinity, 2d"
        .asciz "DVFDM infinity, 2d"
        .asciz "DVFDZ infinity, 2d"
        .asciz "DVFE infinity, 2d"
        .asciz "DVFEP infinity, 2d"
        .asciz "DVFEM infinity, 2d"
        .asciz "DVFEZ infinity, 2d"
        .asciz "DVFS quiet NaN, 2d"
        .asciz "DVFSP quiet NaN, 2d"
        .asciz "DVFSM quiet NaN, 2d"
        .asciz "DVFSZ quiet NaN, 2d"
        .asciz "DVFD quiet NaN, 2d"
        .asciz "DVFDP quiet NaN, 2d"
        .asciz "DVFDM quiet NaN, 2d"
        .asciz "DVFDZ quiet NaN, 2d"
        .asciz "DVFE quiet NaN, 2d"
        .asciz "DVFEP quiet NaN, 2d"
        .asciz "DVFEM quiet NaN, 2d"
        .asciz "DVFEZ quiet NaN, 2d"
        .asciz "DVFS denormal, 2d"
        .asciz "DVFSP denormal, 2d"
        .asciz "DVFSM denormal, 2d"
        .asciz "DVFSZ denormal, 2d"
        .asciz "DVFD denormal, 2d"
        .asciz "DVFDP denormal, 2d"
        .asciz "DVFDM denormal, 2d"
        .asciz "DVFDZ denormal, 2d"
        .asciz "DVFE denormal, 2d"
        .asciz "DVFEP denormal, 2d"
        .asciz "DVFEM denormal, 2d"
        .asciz "DVFEZ denormal, 2d"
        .asciz "DVFS 1d, 0"
        .asciz "DVFSP 1d, 0"
        .asciz "DVFSM 1d, 0"
        .asciz "DVFSZ 1d, 0"
        .asciz "DVFD 1d, 0"
        .asciz "DVFDP 1d, 0"
        .asciz "DVFDM 1d, 0"
        .asciz "DVFDZ 1d, 0"
        .asciz "DVFE 1d, 0"
        .asciz "DVFEP 1d, 0"
        .asciz "DVFEM 1d, 0"
        .asciz "DVFEZ 1d, 0"
        .asciz "DVFS 1e300d, 1e300d"
        .asciz "DVFSP 1e300d, 1e300d"
        .asciz "DVFSM 1e300d, 1e300d"
        .asciz "DVFSZ 1e300d, 1e300d"
        .asciz "DVFD 1e300d, 1e300d"
        .asciz "DVFDP 1e300d, 1e300d"
        .asciz "DVFDM 1e300d, 1e300d"
        .asciz "DVFDZ 1e300d, 1e300d"
        .asciz "DVFE 1e300d, 1e300d"
        .asciz "DVFEP 1e300d, 1e300d"
        .asciz "DVFEM 1e300d, 1e300d"
        .asciz "DVFEZ 1e300d, 1e300d"
        .asciz "RDFS 1.1d, 3.7d"
        .asciz "RDFSP 1.1d, 3.7d"
        .asciz "RDFSM 1.1d, 3.7d"
        .asciz "RDFSZ 1.1d, 3.7d"
        .asciz "RDFD 1.1d, 3.7d"
        .asciz "RDFDP 1.1d, 3.7d"
        .asciz "RDFDM 1.1d, 3.7d"
        .asciz "RDFDZ 1.1d, 3.7d"
        .asciz "RDFE 1.1d, 3.7d"
        .asciz "RDFEP 1.1d, 3.7d"
        .asciz "RDFEM 1.1d, 3.7d"
        .asciz "RDFEZ 1.1d, 3.7d"
        .asciz "RDFS 1.25s, 0.1s"
        .asciz "RDFSP 1.25s, 0.1s"
        .asciz "RDFSM 1.25s, 0.1s"
        .asciz "RDFSZ 1.25s, 0.1s"
        .asciz "RDFD 1.25s, 0.1s"
        .asciz "RDFDP 1.25s, 0.1s"
        .asciz "RDFDM 1.25s, 0.1s"
        .asciz "RDFDZ 1.25s, 0.1s"
        .asciz "RDFE 1.25s, 0.1s"
        .asciz "RDFEP 1.25s, 0.1s"
        .asciz "RDFEM 1.25s, 0.1s"
        .asciz "RDFEZ 1.25s, 0.1s"
        .asciz "RDFS -6d, 0.375d"
        .asciz "RDFSP -6d, 0.375d"
        .asciz "RDFSM -6d, 0.375d"
        .asciz "RDFSZ -6d, 0.375d"
        .asciz "RDFD -6d, 0.375d"
        .asciz "RDFDP -6d, 0.375d"
        .asciz "RDFDM -6d, 0.375d"
        .asciz "RDFDZ -6d, 0.375d"
        .asciz "RDFE -6d, 0.375d"
        .asciz "RDFEP -6d, 0.375d"
        .asciz "RDFEM -6d, 0.375d"
        .asciz "RDFEZ -6d, 0.375d"
        .asciz "RDFS extended 4/3, 3.7d"
        .asciz "RDFSP extended 4/3, 3.7d"
        .asciz "RDFSM extended 4/3, 3.7d"
        .asciz "RDFSZ extended 4/3, 3.7d"
        .asciz "RDFD extended 4/3, 3.7d"
        .asciz "RDFDP extended 4/3, 3.7d"
        .asciz "RDFDM extended 4/3, 3.7d"
        .asciz "RDFDZ extended 4/3, 3.7d"
        .asciz "RDFE extended 4/3, 3.7d"
        .asciz "RDFEP extended 4/3, 3.7d"
        .asciz "RDFEM extended 4/3, 3.7d"
        .asciz "RDFEZ extended 4/3, 3.7d"
        .asciz "RDFS infinity, 2d"
        .asciz "RDFSP infinity, 2d"
        .asciz "RDFSM infinity, 2d"
        .asciz "RDFSZ infinity, 2d"
        .asciz "RDFD infinity, 2d"
        .asciz "RDFDP infinity, 2d"
        .asciz "RDFDM infinity, 2d"
        .asciz "RDFDZ infinity, 2d"
        .asciz "RDFE infinity, 2d"
        .asciz "RDFEP infinity, 2d"
        .asciz "RDFEM infinity, 2d"
        .asciz "RDFEZ infinity, 2d"
        .asciz "RDFS quiet NaN, 2d"
        .asciz "RDFSP quiet NaN, 2d"
        .asciz "RDFSM quiet NaN, 2d"
        .asciz "RDFSZ quiet NaN, 2d"
        .asciz "RDFD quiet NaN, 2d"
        .asciz "RDFDP quiet NaN, 2d"
        .asciz "RDFDM quiet NaN, 2d"
        .asciz "RDFDZ quiet NaN, 2d"
        .asciz "RDFE quiet NaN, 2d"
        .asciz "RDFEP quiet NaN, 2d"
        .asciz "RDFEM quiet NaN, 2d"
        .asciz "RDFEZ quiet NaN, 2d"
        .asciz "RDFS denormal, 2d"
        .asciz "RDFSP denormal, 2d"
        .asciz "RDFSM denormal, 2d"
        .asciz "RDFSZ denormal, 2d"
        .asciz "RDFD denormal, 2d"
        .asciz "RDFDP denormal, 2d"
        .asciz "RDFDM denormal, 2d"
        .asciz "RDFDZ denormal, 2d"
        .asciz "RDFE denormal, 2d"
        .asciz "RDFEP denormal, 2d"
        .asciz "RDFEM denormal, 2d"
        .asciz "RDFEZ denormal, 2d"
        .asciz "RDFS 1d, 0"
        .asciz "RDFSP 1d, 0"
        .asciz "RDFSM 1d, 0"
        .asciz "RDFSZ 1d, 0"
        .asciz "RDFD 1d, 0"
        .asciz "RDFDP 1d, 0"
        .asciz "RDFDM 1d, 0"
        .asciz "RDFDZ 1d, 0"
        .asciz "RDFE 1d, 0"
        .asciz "RDFEP 1d, 0"
        .asciz "RDFEM 1d, 0"
        .asciz "RDFEZ 1d, 0"
        .asciz "RDFS 1e300d, 1e300d"
        .asciz "RDFSP 1e300d, 1e300d"
        .asciz "RDFSM 1e300d, 1e300d"
        .asciz "RDFSZ 1e300d, 1e300d"
        .asciz "RDFD 1e300d, 1e300d"
        .asciz "RDFDP 1e300d, 1e300d"
        .asciz "RDFDM 1e300d, 1e300d"
        .asciz "RDFDZ 1e300d, 1e300d"
        .asciz "RDFE 1e300d, 1e300d"
        .asciz "RDFEP 1e300d, 1e300d"
        .asciz "RDFEM 1e300d, 1e300d"
        .asciz "RDFEZ 1e300d, 1e300d"
        .asciz "POWS 1.1d, 3.7d"
        .asciz "POWD 1.1d, 3.7d"
        .asciz "POWE 1.1d, 3.7d"
        .asciz "POWS 1.25s, 0.1s"
        .asciz "POWD 1.25s, 0.1s"
        .asciz "POWE 1.25s, 0.1s"
        .asciz "POWS -6d, 0.375d"
        .asciz "POWD -6d, 0.375d"
        .asciz "POWE -6d, 0.375d"
        .asciz "POWS extended 4/3, 3.7d"
        .asciz "POWD extended 4/3, 3.7d"
        .asciz "POWE extended 4/3, 3.7d"
        .asciz "POWS infinity, 2d"
        .asciz "POWD infinity, 2d"
        .asciz "POWE infinity, 2d"
        .asciz "POWS quiet NaN, 2d"
        .asciz "POWD quiet NaN, 2d"
        .asciz "POWE quiet NaN, 2d"
        .asciz "POWS denormal, 2d"
        .asciz "POWD denormal, 2d"
        .asciz "POWE denormal, 2d"
        .asciz "POWS 1d, 0"
        .asciz "POWD 1d, 0"
        .asciz "POWE 1d, 0"
        .asciz "POWS 1e300d, 1e300d"
        .asciz "POWD 1e300d, 1e300d"
        .asciz "POWE 1e300d, 1e300d"
        .asciz "RMFS 1.1d, 3.7d"
        .asciz "RMFD 1.1d, 3.7d"
        .asciz "RMFE 1.1d, 3.7d"
        .asciz "RMFS 1.25s, 0.1s"
        .asciz "RMFD 1.25s, 0.1s"
        .asciz "RMFE 1.25s, 0.1s"
        .asciz "RMFS -6d, 0.375d"
        .asciz "RMFD -6d, 0.375d"
        .asciz "RMFE -6d, 0.375d"
        .asciz "RMFS extended 4/3, 3.7d"
        .asciz "RMFD extended 4/3, 3.7d"
        .asciz "RMFE extended 4/3, 3.7d"
        .asciz "RMFS infinity, 2d"
        .asciz "RMFD infinity, 2d"
        .asciz "RMFE infinity, 2d"
        .asciz "RMFS quiet NaN, 2d"
        .asciz "RMFD quiet NaN, 2d"
        .asciz "RMFE quiet NaN, 2d"
        .asciz "RMFS denormal, 2d"
        .asciz "RMFD denormal, 2d"
        .asciz "RMFE denormal, 2d"
        .asciz "RMFS 1d, 0"
        .asciz "RMFD 1d, 0"
        .asciz "RMFE 1d, 0"
        .asciz "RMFS 1e300d, 1e300d"
        .asciz "RMFD 1e300d, 1e300d"
        .asciz "RMFE 1e300d, 1e300d"
        .asciz "MVFS 2d"
        .asciz "MVFSP 2d"
        .asciz "MVFSM 2d"
        .asciz "MVFSZ 2d"
        .asciz "MVFD 2d"
        .asciz "MVFDP 2d"
        .asciz "MVFDM 2d"
        .asciz "MVFDZ 2d"
        .asciz "MVFE 2d"
        .asciz "MVFEP 2d"
        .asciz "MVFEM 2d"
        .asciz "MVFEZ 2d"
        .asciz "MVFS 2.5d"
        .asciz "MVFSP 2.5d"
        .asciz "MVFSM 2.5d"
        .asciz "MVFSZ 2.5d"
        .asciz "MVFD 2.5d"
        .asciz "MVFDP 2.5d"
        .asciz "MVFDM 2.5d"
        .asciz "MVFDZ 2.5d"
        .asciz "MVFE 2.5d"
        .asciz "MVFEP 2.5d"
        .asciz "MVFEM 2.5d"
        .asciz "MVFEZ 2.5d"
        .asciz "MVFS 0.1d"
        .asciz "MVFSP 0.1d"
        .asciz "MVFSM 0.1d"
        .asciz "MVFSZ 0.1d"
        .asciz "MVFD 0.1d"
        .asciz "MVFDP 0.1d"
        .asciz "MVFDM 0.1d"
        .asciz "MVFDZ 0.1d"
        .asciz "MVFE 0.1d"
        .asciz "MVFEP 0.1d"
        .asciz "MVFEM 0.1d"
        .asciz "MVFEZ 0.1d"
        .asciz "MVFS -7s"
        .asciz "MVFSP -7s"
        .asciz "MVFSM -7s"
        .asciz "MVFSZ -7s"
        .asciz "MVFD -7s"
        .asciz "MVFDP -7s"
        .asciz "MVFDM -7s"
        .asciz "MVFDZ -7s"
        .asciz "MVFE -7s"
        .asciz "MVFEP -7s"
        .asciz "MVFEM -7s"
        .asciz "MVFEZ -7s"
        .asciz "MVFS extended 4/3"
        .asciz "MVFSP extended 4/3"
        .asciz "MVFSM extended 4/3"
        .asciz "MVFSZ extended 4/3"
        .asciz "MVFD extended 4/3"
        .asciz "MVFDP extended 4/3"
        .asciz "MVFDM extended 4/3"
        .asciz "MVFDZ extended 4/3"
        .asciz "MVFE extended 4/3"
        .asciz "MVFEP extended 4/3"
        .asciz "MVFEM extended 4/3"
        .asciz "MVFEZ extended 4/3"
        .asciz "MVFS -infinity"
        .asciz "MVFSP -infinity"
        .asciz "MVFSM -infinity"
        .asciz "MVFSZ -infinity"
        .asciz "MVFD -infinity"
        .asciz "MVFDP -infinity"
        .asciz "MVFDM -infinity"
        .asciz "MVFDZ -infinity"
        .asciz "MVFE -infinity"
        .asciz "MVFEP -infinity"
        .asciz "MVFEM -infinity"
        .asciz "MVFEZ -infinity"
        .asciz "MVFS signalling NaN"
        .asciz "MVFSP signalling NaN"
        .asciz "MVFSM signalling NaN"
        .asciz "MVFSZ signalling NaN"
        .asciz "MVFD signalling NaN"
        .asciz "MVFDP signalling NaN"
        .asciz "MVFDM signalling NaN"
        .asciz "MVFDZ signalling NaN"
        .asciz "MVFE signalling NaN"
        .asciz "MVFEP signalling NaN"
        .asciz "MVFEM signalling NaN"
        .asciz "MVFEZ signalling NaN"
        .asciz "MVFS -0"
        .asciz "MVFSP -0"
        .asciz "MVFSM -0"
        .asciz "MVFSZ -0"
        .asciz "MVFD -0"
        .asciz "MVFDP -0"
        .asciz "MVFDM -0"
        .asciz "MVFDZ -0"
        .asciz "MVFE -0"
        .asciz "MVFEP -0"
        .asciz "MVFEM -0"
        .asciz "MVFEZ -0"
        .asciz "MNFS 2d"
        .asciz "MNFSP 2d"
        .asciz "MNFSM 2d"
        .asciz "MNFSZ 2d"
        .asciz "MNFD 2d"
        .asciz "MNFDP 2d"
        .asciz "MNFDM 2d"
        .asciz "MNFDZ 2d"
        .asciz "MNFE 2d"
        .asciz "MNFEP 2d"
        .asciz "MNFEM 2d"
        .asciz "MNFEZ 2d"
        .asciz "MNFS 2.5d"
        .asciz "MNFSP 2.5d"
        .asciz "MNFSM 2.5d"
        .asciz "MNFSZ 2.5d"
        .asciz "MNFD 2.5d"
        .asciz "MNFDP 2.5d"
        .asciz "MNFDM 2.5d"
        .asciz "MNFDZ 2.5d"
        .asciz "MNFE 2.5d"
        .asciz "MNFEP 2.5d"
        .asciz "MNFEM 2.5d"
        .asciz "MNFEZ 2.5d"
        .asciz "MNFS 0.1d"
        .asciz "MNFSP 0.1d"
        .asciz "MNFSM 0.1d"
        .asciz "MNFSZ 0.1d"
        .asciz "MNFD 0.1d"
        .asciz "MNFDP 0.1d"
        .asciz "MNFDM 0.1d"
        .asciz "MNFDZ 0.1d"
        .asciz "MNFE 0.1d"
        .asciz "MNFEP 0.1d"
        .asciz "MNFEM 0.1d"
        .asciz "MNFEZ 0.1d"
        .asciz "MNFS -7s"
        .asciz "MNFSP -7s"
        .asciz "MNFSM -7s"
        .asciz "MNFSZ -7s"
        .asciz "MNFD -7s"
        .asciz "MNFDP -7s"
        .asciz "MNFDM -7s"
        .asciz "MNFDZ -7s"
        .asciz "MNFE -7s"
        .asciz "MNFEP -7s"
        .asciz "MNFEM -7s"
        .asciz "MNFEZ -7s"
        .asciz "MNFS extended 4/3"
        .asciz "MNFSP extended 4/3"
        .asciz "MNFSM extended 4/3"
        .asciz "MNFSZ extended 4/3"
        .asciz "MNFD extended 4/3"
        .asciz "MNFDP extended 4/3"
        .asciz "MNFDM extended 4/3"
        .asciz "MNFDZ extended 4/3"
        .asciz "MNFE extended 4/3"
        .asciz "MNFEP extended 4/3"
        .asciz "MNFEM extended 4/3"
        .asciz "MNFEZ extended 4/3"
        .asciz "MNFS -infinity"
        .asciz "MNFSP -infinity"
        .asciz "MNFSM -infinity"
        .asciz "MNFSZ -infinity"
        .asciz "MNFD -infinity"
        .asciz "MNFDP -infinity"
        .asciz "MNFDM -infinity"
        .asciz "MNFDZ -infinity"
        .asciz "MNFE -infinity"
        .asciz "MNFEP -infinity"
        .asciz "MNFEM -infinity"
        .asciz "MNFEZ -infinity"
        .asciz "MNFS signalling NaN"
        .asciz "MNFSP signalling NaN"
        .asciz "MNFSM signalling NaN"
        .asciz "MNFSZ signalling NaN"
        .asciz "MNFD signalling NaN"
        .asciz "MNFDP signalling NaN"
        .asciz "MNFDM signalling NaN"
        .asciz "MNFDZ signalling NaN"
        .asciz "MNFE signalling NaN"
        .asciz "MNFEP signalling NaN"
        .asciz "MNFEM signalling NaN"
        .asciz "MNFEZ signalling NaN"
        .asciz "MNFS -0"
        .asciz "MNFSP -0"
        .asciz "MNFSM -0"
        .asciz "MNFSZ -0"
        .asciz "MNFD -0"
        .asciz "MNFDP -0"
        .asciz "MNFDM -0"
        .asciz "MNFDZ -0"
        .asciz "MNFE -0"
        .asciz "MNFEP -0"
        .asciz "MNFEM -0"
        .asciz "MNFEZ -0"
        .asciz "ABSS 2d"
        .asciz "ABSSP 2d"
        .asciz "ABSSM 2d"
        .asciz "ABSSZ 2d"
        .asciz "ABSD 2d"
        .asciz "ABSDP 2d"
        .asciz "ABSDM 2d"
        .asciz "ABSDZ 2d"
        .asciz "ABSE 2d"
        .asciz "ABSEP 2d"
        .asciz "ABSEM 2d"
        .asciz "ABSEZ 2d"
        .asciz "ABSS 2.5d"
        .asciz "ABSSP 2.5d"
        .asciz "ABSSM 2.5d"
        .asciz "ABSSZ 2.5d"
        .asciz "ABSD 2.5d"
        .asciz "ABSDP 2.5d"
        .asciz "ABSDM 2.5d"
        .asciz "ABSDZ 2.5d"
        .asciz "ABSE 2.5d"
        .asciz "ABSEP 2.5d"
        .asciz "ABSEM 2.5d"
        .asciz "ABSEZ 2.5d"
        .asciz "ABSS 0.1d"
        .asciz "ABSSP 0.1d"
        .asciz "ABSSM 0.1d"
        .asciz "ABSSZ 0.1d"
        .asciz "ABSD 0.1d"
        .asciz "ABSDP 0.1d"
        .asciz "ABSDM 0.1d"
        .asciz "ABSDZ 0.1d"
        .asciz "ABSE 0.1d"
        .asciz "ABSEP 0.1d"
        .asciz "ABSEM 0.1d"
        .asciz "ABSEZ 0.1d"
        .asciz "ABSS -7s"
        .asciz "ABSSP -7s"
        .asciz "ABSSM -7s"
        .asciz "ABSSZ -7s"
        .asciz "ABSD -7s"
        .asciz "ABSDP -7s"
        .asciz "ABSDM -7s"
        .asciz "ABSDZ -7s"
        .asciz "ABSE -7s"
        .asciz "ABSEP -7s"
        .asciz "ABSEM -7s"
        .asciz "ABSEZ -7s"
        .asciz "ABSS extended 4/3"
        .asciz "ABSSP extended 4/3"
        .asciz "ABSSM extended 4/3"
        .asciz "ABSSZ extended 4/3"
        .asciz "ABSD extended 4/3"
        .asciz "ABSDP extended 4/3"
        .asciz "ABSDM extended 4/3"
        .asciz "ABSDZ extended 4/3"
        .asciz "ABSE extended 4/3"
        .asciz "ABSEP extended 4/3"
        .asciz "ABSEM extended 4/3"
        .asciz "ABSEZ extended 4/3"
        .asciz "ABSS -infinity"
        .asciz "ABSSP -infinity"
        .asciz "ABSSM -infinity"
        .asciz "ABSSZ -infinity"
        .asciz "ABSD -infinity"
        .asciz "ABSDP -infinity"
        .asciz "ABSDM -infinity"
        .asciz "ABSDZ -infinity"
        .asciz "ABSE -infinity"
        .asciz "ABSEP -infinity"
        .asciz "ABSEM -infinity"
        .asciz "ABSEZ -infinity"
        .asciz "ABSS signalling NaN"
        .asciz "ABSSP signalling NaN"
        .asciz "ABSSM signalling NaN"
        .asciz "ABSSZ signalling NaN"
        .asciz "ABSD signalling NaN"
        .asciz "ABSDP signalling NaN"
        .asciz "ABSDM signalling NaN"
        .asciz "ABSDZ signalling NaN"
        .asciz "ABSE signalling NaN"
        .asciz "ABSEP signalling NaN"
        .asciz "ABSEM signalling NaN"
        .asciz "ABSEZ signalling NaN"
        .asciz "ABSS -0"
        .asciz "ABSSP -0"
        .asciz "ABSSM -0"
        .asciz "ABSSZ -0"
        .asciz "ABSD -0"
        .asciz "ABSDP -0"
        .asciz "ABSDM -0"
        .asciz "ABSDZ -0"
        .asciz "ABSE -0"
        .asciz "ABSEP -0"
        .asciz "ABSEM -0"
        .asciz "ABSEZ -0"
        .asciz "RNDS 2d"
        .asciz "RNDSP 2d"
        .asciz "RNDSM 2d"
        .asciz "RNDSZ 2d"
        .asciz "RNDD 2d"
        .asciz "RNDDP 2d"
        .asciz "RNDDM 2d"
        .asciz "RNDDZ 2d"
        .asciz "RNDE 2d"
        .asciz "RNDEP 2d"
        .asciz "RNDEM 2d"
        .asciz "RNDEZ 2d"
        .asciz "RNDS 2.5d"
        .asciz "RNDSP 2.5d"
        .asciz "RNDSM 2.5d"
        .asciz "RNDSZ 2.5d"
        .asciz "RNDD 2.5d"
        .asciz "RNDDP 2.5d"
        .asciz "RNDDM 2.5d"
        .asciz "RNDDZ 2.5d"
        .asciz "RNDE 2.5d"
        .asciz "RNDEP 2.5d"
        .asciz "RNDEM 2.5d"
        .asciz "RNDEZ 2.5d"
        .asciz "RNDS 0.1d"
        .asciz "RNDSP 0.1d"
        .asciz "RNDSM 0.1d"
        .asciz "RNDSZ 0.1d"
        .asciz "RNDD 0.1d"
        .asciz "RNDDP 0.1d"
        .asciz "RNDDM 0.1d"
        .asciz "RNDDZ 0.1d"
        .asciz "RNDE 0.1d"
        .asciz "RNDEP 0.1d"
        .asciz "RNDEM 0.1d"
        .asciz "RNDEZ 0.1d"
        .asciz "RNDS -7s"
        .asciz "RNDSP -7s"
        .asciz "RNDSM -7s"
        .asciz "RNDSZ -7s"
        .asciz "RNDD -7s"
        .asciz "RNDDP -7s"
        .asciz "RNDDM -7s"
        .asciz "RNDDZ -7s"
        .asciz "RNDE -7s"
        .asciz "RNDEP -7s"
        .asciz "RNDEM -7s"
        .asciz "RNDEZ -7s"
        .asciz "RNDS extended 4/3"
        .asciz "RNDSP extended 4/3"
        .asciz "RNDSM extended 4/3"
        .asciz "RNDSZ extended 4/3"
        .asciz "RNDD extended 4/3"
        .asciz "RNDDP extended 4/3"
        .asciz "RNDDM extended 4/3"
        .asciz "RNDDZ extended 4/3"
        .asciz "RNDE extended 4/3"
        .asciz "RNDEP extended 4/3"
        .asciz "RNDEM extended 4/3"
        .asciz "RNDEZ extended 4/3"
        .asciz "RNDS -infinity"
        .asciz "RNDSP -infinity"
        .asciz "RNDSM -infinity"
        .asciz "RNDSZ -infinity"
        .asciz "RNDD -infinity"
        .asciz "RNDDP -infinity"
        .asciz "RNDDM -infinity"
        .asciz "RNDDZ -infinity"
        .asciz "RNDE -infinity"
        .asciz "RNDEP -infinity"
        .asciz "RNDEM -infinity"
        .asciz "RNDEZ -infinity"
        .asciz "RNDS signalling NaN"
        .asciz "RNDSP signalling NaN"
        .asciz "RNDSM signalling NaN"
        .asciz "RNDSZ signalling NaN"
        .asciz "RNDD signalling NaN"
        .asciz "RNDDP signalling NaN"
        .asciz "RNDDM signalling NaN"
        .asciz "RNDDZ signalling NaN"
        .asciz "RNDE signalling NaN"
        .asciz "RNDEP signalling NaN"
        .asciz "RNDEM signalling NaN"
        .asciz "RNDEZ signalling NaN"
        .asciz "RNDS -0"
        .asciz "RNDSP -0"
        .asciz "RNDSM -0"
        .asciz "RNDSZ -0"
        .asciz "RNDD -0"
        .asciz "RNDDP -0"
        .asciz "RNDDM -0"
        .asciz "RNDDZ -0"
        .asciz "RNDE -0"
        .asciz "RNDEP -0"
        .asciz "RNDEM -0"
        .asciz "RNDEZ -0"
        .asciz "SQTS 2d"
        .asciz "SQTSP 2d"
        .asciz "SQTSM 2d"
        .asciz "SQTSZ 2d"
        .asciz "SQTD 2d"
        .asciz "SQTDP 2d"
        .asciz "SQTDM 2d"
        .asciz "SQTDZ 2d"
        .asciz "SQTE 2d"
        .asciz "SQTEP 2d"
        .asciz "SQTEM 2d"
        .asciz "SQTEZ 2d"
        .asciz "SQTS 2.5d"
        .asciz "SQTSP 2.5d"
        .asciz "SQTSM 2.5d"
        .asciz "SQTSZ 2.5d"
        .asciz "SQTD 2.5d"
        .asciz "SQTDP 2.5d"
        .asciz "SQTDM 2.5d"
        .asciz "SQTDZ 2.5d"
        .asciz "SQTE 2.5d"
        .asciz "SQTEP 2.5d"
        .asciz "SQTEM 2.5d"
        .asciz "SQTEZ 2.5d"
        .asciz "SQTS 0.1d"
        .asciz "SQTSP 0.1d"
        .asciz "SQTSM 0.1d"
        .asciz "SQTSZ 0.1d"
        .asciz "SQTD 0.1d"
        .asciz "SQTDP 0.1d"
        .asciz "SQTDM 0.1d"
        .asciz "SQTDZ 0.1d"
        .asciz "SQTE 0.1d"
        .asciz "SQTEP 0.1d"
        .asciz "SQTEM 0.1d"
        .asciz "SQTEZ 0.1d"
        .asciz "SQTS -7s"
        .asciz "SQTSP -7s"
        .asciz "SQTSM -7s"
        .asciz "SQTSZ -7s"
        .asciz "SQTD -7s"
        .asciz "SQTDP -7s"
        .asciz "SQTDM -7s"
        .asciz "SQTDZ -7s"
        .asciz "SQTE -7s"
        .asciz "SQTEP -7s"
        .asciz "SQTEM -7s"
        .asciz "SQTEZ -7s"
        .asciz "SQTS extended 4/3"
        .asciz "SQTSP extended 4/3"
        .asciz "SQTSM extended 4/3"
        .asciz "SQTSZ extended 4/3"
        .asciz "SQTD extended 4/3"
        .asciz "SQTDP extended 4/3"
        .asciz "SQTDM extended 4/3"
        .asciz "SQTDZ extended 4/3"
        .asciz "SQTE extended 4/3"
        .asciz "SQTEP extended 4/3"
        .asciz "SQTEM extended 4/3"
        .asciz "SQTEZ extended 4/3"
        .asciz "SQTS -infinity"
        .asciz "SQTSP -infinity"
        .asciz "SQTSM -infinity"
        .asciz "SQTSZ -infinity"
        .asciz "SQTD -infinity"
        .asciz "SQTDP -infinity"
        .asciz "SQTDM -infinity"
        .asciz "SQTDZ -infinity"
        .asciz "SQTE -infinity"
        .asciz "SQTEP -infinity"
        .asciz "SQTEM -infinity"
        .asciz "SQTEZ -infinity"
        .asciz "SQTS signalling NaN"
        .asciz "SQTSP signalling NaN"
        .asciz "SQTSM signalling NaN"
        .asciz "SQTSZ signalling NaN"
        .asciz "SQTD signalling NaN"
        .asciz "SQTDP signalling NaN"
        .asciz "SQTDM signalling NaN"
        .asciz "SQTDZ signalling NaN"
        .asciz "SQTE signalling NaN"
        .asciz "SQTEP signalling NaN"
        .asciz "SQTEM signalling NaN"
        .asciz "SQTEZ signalling NaN"
        .asciz "SQTS -0"
        .asciz "SQTSP -0"
        .asciz "SQTSM -0"
        .asciz "SQTSZ -0"
        .asciz "SQTD -0"
        .asciz "SQTDP -0"
        .asciz "SQTDM -0"
        .asciz "SQTDZ -0"
        .asciz "SQTE -0"
        .asciz "SQTEP -0"
        .asciz "SQTEM -0"
        .asciz "SQTEZ -0"
        .asciz "SINS 2d"
        .asciz "SIND 2d"
        .asciz "SINE 2d"
        .asciz "SINS 2.5d"
        .asciz "SIND 2.5d"
        .asciz "SINE 2.5d"
        .asciz "SINS 0.1d"
        .asciz "SIND 0.1d"
        .asciz "SINE 0.1d"
        .asciz "SINS -7s"
        .asciz "SIND -7s"
        .asciz "SINE -7s"
        .asciz "SINS extended 4/3"
        .asciz "SIND extended 4/3"
        .asciz "SINE extended 4/3"
        .asciz "SINS -infinity"
        .asciz "SIND -infinity"
        .asciz "SINE -infinity"
        .asciz "SINS signalling NaN"
        .asciz "SIND signalling NaN"
        .asciz "SINE signalling NaN"
        .asciz "SINS -0"
        .asciz "SIND -0"
        .asciz "SINE -0"
        .asciz "LOGS 2d"
        .asciz "LOGD 2d"
        .asciz "LOGE 2d"
        .asciz "LOGS 2.5d"
        .asciz "LOGD 2.5d"
        .asciz "LOGE 2.5d"
        .asciz "LOGS 0.1d"
        .asciz "LOGD 0.1d"
        .asciz "LOGE 0.1d"
        .asciz "LOGS -7s"
        .asciz "LOGD -7s"
        .asciz "LOGE -7s"
        .asciz "LOGS extended 4/3"
        .asciz "LOGD extended 4/3"
        .asciz "LOGE extended 4/3"
        .asciz "LOGS -infinity"
        .asciz "LOGD -infinity"
        .asciz "LOGE -infinity"
        .asciz "LOGS signalling NaN"
        .asciz "LOGD signalling NaN"
        .asciz "LOGE signalling NaN"
        .asciz "LOGS -0"
        .asciz "LOGD -0"
        .asciz "LOGE -0"
        .asciz "EXPS 2d"
        .asciz "EXPD 2d"
        .asciz "EXPE 2d"
        .asciz "EXPS 2.5d"
        .asciz "EXPD 2.5d"
        .asciz "EXPE 2.5d"
        .asciz "EXPS 0.1d"
        .asciz "EXPD 0.1d"
        .asciz "EXPE 0.1d"
        .asciz "EXPS -7s"
        .asciz "EXPD -7s"
        .asciz "EXPE -7s"
        .asciz "EXPS extended 4/3"
        .asciz "EXPD extended 4/3"
        .asciz "EXPE extended 4/3"
        .asciz "EXPS -infinity"
        .asciz "EXPD -infinity"
        .asciz "EXPE -infinity"
        .asciz "EXPS signalling NaN"
        .asciz "EXPD signalling NaN"
        .asciz "EXPE signalling NaN"
        .asciz "EXPS -0"
        .asciz "EXPD -0"
        .asciz "EXPE -0"
        .asciz "URDS 2d"
        .asciz "URDD 2d"
        .asciz "URDE 2d"
        .asciz "URDS 2.5d"
        .asciz "URDD 2.5d"
        .asciz "URDE 2.5d"
        .asciz "URDS 0.1d"
        .asciz "URDD 0.1d"
        .asciz "URDE 0.1d"
        .asciz "URDS -7s"
        .asciz "URDD -7s"
        .asciz "URDE -7s"
        .asciz "URDS extended 4/3"
        .asciz "URDD extended 4/3"
        .asciz "URDE extended 4/3"
        .asciz "URDS -infinity"
        .asciz "URDD -infinity"
        .asciz "URDE -infinity"
        .asciz "URDS signalling NaN"
        .asciz "URDD signalling NaN"
        .asciz "URDE signalling NaN"
        .asciz "URDS -0"
        .asciz "URDD -0"
        .asciz "URDE -0"
        .asciz "ADFD f0, f1, #10 (a constant)"
        .asciz "FLTS 7"
        .asciz "FLTS -123456789"
        .asciz "FLTS 2147483647"
        .asciz "FLTS 0"
        .asciz "FLTSP 7"
        .asciz "FLTSP -123456789"
        .asciz "FLTSP 2147483647"
        .asciz "FLTSP 0"
        .asciz "FLTSM 7"
        .asciz "FLTSM -123456789"
        .asciz "FLTSM 2147483647"
        .asciz "FLTSM 0"
        .asciz "FLTSZ 7"
        .asciz "FLTSZ -123456789"
        .asciz "FLTSZ 2147483647"
        .asciz "FLTSZ 0"
        .asciz "FLTD 7"
        .asciz "FLTD -123456789"
        .asciz "FLTD 2147483647"
        .asciz "FLTD 0"
        .asciz "FLTDP 7"
        .asciz "FLTDP -123456789"
        .asciz "FLTDP 2147483647"
        .asciz "FLTDP 0"
        .asciz "FLTDM 7"
        .asciz "FLTDM -123456789"
        .asciz "FLTDM 2147483647"
        .asciz "FLTDM 0"
        .asciz "FLTDZ 7"
        .asciz "FLTDZ -123456789"
        .asciz "FLTDZ 2147483647"
        .asciz "FLTDZ 0"
        .asciz "FLTE 7"
        .asciz "FLTE -123456789"
        .asciz "FLTE 2147483647"
        .asciz "FLTE 0"
        .asciz "FLTEP 7"
        .asciz "FLTEP -123456789"
        .asciz "FLTEP 2147483647"
        .asciz "FLTEP 0"
        .asciz "FLTEM 7"
        .asciz "FLTEM -123456789"
        .asciz "FLTEM 2147483647"
        .asciz "FLTEM 0"
        .asciz "FLTEZ 7"
        .asciz "FLTEZ -123456789"
        .asciz "FLTEZ 2147483647"
        .asciz "FLTEZ 0"
        .asciz "FIX 2.5d"
        .asciz "FIXP 2.5d"
        .asciz "FIXM 2.5d"
        .asciz "FIXZ 2.5d"
        .asciz "FIX -2.5d"
        .asciz "FIXP -2.5d"
        .asciz "FIXM -2.5d"
        .asciz "FIXZ -2.5d"
        .asciz "FIX 3.5d"
        .asciz "FIXP 3.5d"
        .asciz "FIXM 3.5d"
        .asciz "FIXZ 3.5d"
        .asciz "FIX -0.75d"
        .asciz "FIXP -0.75d"
        .asciz "FIXM -0.75d"
        .asciz "FIXZ -0.75d"
        .asciz "FIX 1e10d"
        .asciz "FIXP 1e10d"
        .asciz "FIXM 1e10d"
        .asciz "FIXZ 1e10d"
        .asciz "FIX -2147483648d"
        .asciz "FIXP -2147483648d"
        .asciz "FIXM -2147483648d"
        .asciz "FIXZ -2147483648d"
        .asciz "FIX 2147483647.5d"
        .asciz "FIXP 2147483647.5d"
        .asciz "FIXM 2147483647.5d"
        .asciz "FIXZ 2147483647.5d"
        .asciz "FIX extended 4/3"
        .asciz "FIXP extended 4/3"
        .asciz "FIXM extended 4/3"
        .asciz "FIXZ extended 4/3"
        .asciz "FIX NaN"
        .asciz "FIXP NaN"
        .asciz "FIXM NaN"
        .asciz "FIXZ NaN"
        .asciz "CMF 1.1d, 3.7d"
        .asciz "CMF 1.25s, 0.1s"
        .asciz "CMF -6d, 0.375d"
        .asciz "CMF extended 4/3, 3.7d"
        .asciz "CMF infinity, 2d"
        .asciz "CMF quiet NaN, 2d"
        .asciz "CMF denormal, 2d"
        .asciz "CMF 1d, 0"
        .asciz "CMF 1e300d, 1e300d"
        .asciz "CMF 2d, 2d"
        .asciz "CMF 2d, -2d"
        .asciz "CNF 1.1d, 3.7d"
        .asciz "CNF 1.25s, 0.1s"
        .asciz "CNF -6d, 0.375d"
        .asciz "CNF extended 4/3, 3.7d"
        .asciz "CNF infinity, 2d"
        .asciz "CNF quiet NaN, 2d"
        .asciz "CNF denormal, 2d"
        .asciz "CNF 1d, 0"
        .asciz "CNF 1e300d, 1e300d"
        .asciz "CNF 2d, 2d"
        .asciz "CNF 2d, -2d"
        .asciz "CMFE 1.1d, 3.7d"
        .asciz "CMFE 1.25s, 0.1s"
        .asciz "CMFE -6d, 0.375d"
        .asciz "CMFE extended 4/3, 3.7d"
        .asciz "CMFE infinity, 2d"
        .asciz "CMFE quiet NaN, 2d"
        .asciz "CMFE denormal, 2d"
        .asciz "CMFE 1d, 0"
        .asciz "CMFE 1e300d, 1e300d"
        .asciz "CMFE 2d, 2d"
        .asciz "CMFE 2d, -2d"
        .asciz "CNFE 1.1d, 3.7d"
        .asciz "CNFE 1.25s, 0.1s"
        .asciz "CNFE -6d, 0.375d"
        .asciz "CNFE extended 4/3, 3.7d"
        .asciz "CNFE infinity, 2d"
        .asciz "CNFE quiet NaN, 2d"
        .asciz "CNFE denormal, 2d"
        .asciz "CNFE 1d, 0"
        .asciz "CNFE 1e300d, 1e300d"
        .asciz "CNFE 2d, 2d"
        .asciz "CNFE 2d, -2d"
        .asciz "WFS and RFS: the enables"
        .asciz "LDFD then STFD 1.1d"
        .asciz "LDFD then STFS 1.1d"
        .asciz "LDFD then STFP 1.1d"
        .asciz "LDFD then STFD -0d"
        .asciz "LDFD then STFS -0d"
        .asciz "LDFD then STFP -0d"
        .asciz "LDFD then STFD 1e-310d (denormal)"
        .asciz "LDFD then STFS 1e-310d (denormal)"
        .asciz "LDFD then STFP 1e-310d (denormal)"
        .asciz "LDFD then STFD NaN"
        .asciz "LDFD then STFS NaN"
        .asciz "LDFD then STFP NaN"
        .asciz "LDFD then STFD 3d"
        .asciz "LDFD then STFS 3d"
        .asciz "LDFD then STFP 3d"
        .asciz "STFD of 1.5: the high word first"
        .asciz "LDFS 0.1s then STFE"
        .asciz "LDFE then STFE of extended 4/3"
        .asciz "LDFE of an unnormalised number"
        .asciz "LDFE of an extended infinity"
        .asciz "SFM and LFM of four registers, one of them a NaN"
        .asciz "SFM and LFM with writeback"
        .asciz "LDFD with writeback, post-indexed"
        .align 2
expected:
        .word 0, 0, 0x00004001
        .word 0, 1, 0x99999A00
        .word 0, 2, 0x00000000
        .word 0, 3, 0x01000010
        .word 1, 0, 0x00004001
        .word 1, 1, 0x99999A00
        .word 1, 2, 0x00000000
        .word 1, 3, 0x01000010
        .word 2, 0, 0x00004001
        .word 2, 1, 0x99999900
        .word 2, 2, 0x00000000
        .word 2, 3, 0x01000010
        .word 3, 0, 0x00004001
        .word 3, 1, 0x99999900
        .word 3, 2, 0x00000000
        .word 3, 3, 0x01000010
        .word 4, 0, 0x00004001
        .word 4, 1, 0x99999999
        .word 4, 2, 0x9999A000
        .word 4, 3, 0x01000010
        .word 5, 0, 0x00004001
        .word 5, 1, 0x99999999
        .word 5, 2, 0x9999A000
        .word 5, 3, 0x01000010
        .word 6, 0, 0x00004001
        .word 6, 1, 0x99999999
        .word 6, 2, 0x99999800
        .word 6, 3, 0x01000010
        .word 7, 0, 0x00004001
        .word 7, 1, 0x99999999
        .word 7, 2, 0x99999800
        .word 7, 3, 0x01000010
        .word 12, 0, 0x00003FFF
        .word 12, 1, 0xACCCCD00
        .word 12, 2, 0x00000000
        .word 12, 3, 0x01000010
        .word 13, 0, 0x00003FFF
        .word 13, 1, 0xACCCCD00
        .word 13, 2, 0x00000000
        .word 13, 3, 0x01000010
        .word 14, 0, 0x00003FFF
        .word 14, 1, 0xACCCCC00
        .word 14, 2, 0x00000000
        .word 14, 3, 0x01000010
        .word 15, 0, 0x00003FFF
        .word 15, 1, 0xACCCCC00
        .word 15, 2, 0x00000000
        .word 15, 3, 0x01000010
        .word 16, 0, 0x00003FFF
        .word 16, 1, 0xACCCCCD0
        .word 16, 2, 0x00000000
        .word 16, 3, 0x01000000
        .word 17, 0, 0x00003FFF
        .word 17, 1, 0xACCCCCD0
        .word 17, 2, 0x00000000
        .word 17, 3, 0x01000000
        .word 18, 0, 0x00003FFF
        .word 18, 1, 0xACCCCCD0
        .word 18, 2, 0x00000000
        .word 18, 3, 0x01000000
        .word 19, 0, 0x00003FFF
        .word 19, 1, 0xACCCCCD0
        .word 19, 2, 0x00000000
        .word 19, 3, 0x01000000
        .word 24, 0, 0x80004001
        .word 24, 1, 0xB4000000
        .word 24, 2, 0x00000000
        .word 24, 3, 0x01000000
        .word 25, 0, 0x80004001
        .word 25, 1, 0xB4000000
        .word 25, 2, 0x00000000
        .word 25, 3, 0x01000000
        .word 26, 0, 0x80004001
        .word 26, 1, 0xB4000000
        .word 26, 2, 0x00000000
        .word 26, 3, 0x01000000
        .word 27, 0, 0x80004001
        .word 27, 1, 0xB4000000
        .word 27, 2, 0x00000000
        .word 27, 3, 0x01000000
        .word 28, 0, 0x80004001
        .word 28, 1, 0xB4000000
        .word 28, 2, 0x00000000
        .word 28, 3, 0x01000000
        .word 29, 0, 0x80004001
        .word 29, 1, 0xB4000000
        .word 29, 2, 0x00000000
        .word 29, 3, 0x01000000
        .word 30, 0, 0x80004001
        .word 30, 1, 0xB4000000
        .word 30, 2, 0x00000000
        .word 30, 3, 0x01000000
        .word 31, 0, 0x80004001
        .word 31, 1, 0xB4000000
        .word 31, 2, 0x00000000
        .word 31, 3, 0x01000000
        .word 84, 0, 0x00003FFF
        .word 84, 1, 0x80000000
        .word 84, 2, 0x00000000
        .word 84, 3, 0x01000000
        .word 85, 0, 0x00003FFF
        .word 85, 1, 0x80000000
        .word 85, 2, 0x00000000
        .word 85, 3, 0x01000000
        .word 86, 0, 0x00003FFF
        .word 86, 1, 0x80000000
        .word 86, 2, 0x00000000
        .word 86, 3, 0x01000000
        .word 87, 0, 0x00003FFF
        .word 87, 1, 0x80000000
        .word 87, 2, 0x00000000
        .word 87, 3, 0x01000000
        .word 88, 0, 0x00003FFF
        .word 88, 1, 0x80000000
        .word 88, 2, 0x00000000
        .word 88, 3, 0x01000000
        .word 89, 0, 0x00003FFF
        .word 89, 1, 0x80000000
        .word 89, 2, 0x00000000
        .word 89, 3, 0x01000000
        .word 90, 0, 0x00003FFF
        .word 90, 1, 0x80000000
        .word 90, 2, 0x00000000
        .word 90, 3, 0x01000000
        .word 91, 0, 0x00003FFF
        .word 91, 1, 0x80000000
        .word 91, 2, 0x00000000
        .word 91, 3, 0x01000000
        .word 108, 0, 0x00004001
        .word 108, 1, 0x823D7100
        .word 108, 2, 0x00000000
        .word 108, 3, 0x01000010
        .word 109, 0, 0x00004001
        .word 109, 1, 0x823D7100
        .word 109, 2, 0x00000000
        .word 109, 3, 0x01000010
        .word 110, 0, 0x00004001
        .word 110, 1, 0x823D7000
        .word 110, 2, 0x00000000
        .word 110, 3, 0x01000010
        .word 111, 0, 0x00004001
        .word 111, 1, 0x823D7000
        .word 111, 2, 0x00000000
        .word 111, 3, 0x01000010
        .word 112, 0, 0x00004001
        .word 112, 1, 0x823D70A3
        .word 112, 2, 0xD70A4000
        .word 112, 3, 0x01000010
        .word 113, 0, 0x00004001
        .word 113, 1, 0x823D70A3
        .word 113, 2, 0xD70A4800
        .word 113, 3, 0x01000010
        .word 114, 0, 0x00004001
        .word 114, 1, 0x823D70A3
        .word 114, 2, 0xD70A4000
        .word 114, 3, 0x01000010
        .word 115, 0, 0x00004001
        .word 115, 1, 0x823D70A3
        .word 115, 2, 0xD70A4000
        .word 115, 3, 0x01000010
        .word 120, 0, 0x00003FFC
        .word 120, 1, 0x80000000
        .word 120, 2, 0x00000000
        .word 120, 3, 0x01000010
        .word 121, 0, 0x00003FFC
        .word 121, 1, 0x80000100
        .word 121, 2, 0x00000000
        .word 121, 3, 0x01000010
        .word 122, 0, 0x00003FFC
        .word 122, 1, 0x80000000
        .word 122, 2, 0x00000000
        .word 122, 3, 0x01000010
        .word 123, 0, 0x00003FFC
        .word 123, 1, 0x80000000
        .word 123, 2, 0x00000000
        .word 123, 3, 0x01000010
        .word 124, 0, 0x00003FFC
        .word 124, 1, 0x80000020
        .word 124, 2, 0x00000000
        .word 124, 3, 0x01000000
        .word 125, 0, 0x00003FFC
        .word 125, 1, 0x80000020
        .word 125, 2, 0x00000000
        .word 125, 3, 0x01000000
        .word 126, 0, 0x00003FFC
        .word 126, 1, 0x80000020
        .word 126, 2, 0x00000000
        .word 126, 3, 0x01000000
        .word 127, 0, 0x00003FFC
        .word 127, 1, 0x80000020
        .word 127, 2, 0x00000000
        .word 127, 3, 0x01000000
        .word 132, 0, 0x80004000
        .word 132, 1, 0x90000000
        .word 132, 2, 0x00000000
        .word 132, 3, 0x01000000
        .word 133, 0, 0x80004000
        .word 133, 1, 0x90000000
        .word 133, 2, 0x00000000
        .word 133, 3, 0x01000000
        .word 134, 0, 0x80004000
        .word 134, 1, 0x90000000
        .word 134, 2, 0x00000000
        .word 134, 3, 0x01000000
        .word 135, 0, 0x80004000
        .word 135, 1, 0x90000000
        .word 135, 2, 0x00000000
        .word 135, 3, 0x01000000
        .word 136, 0, 0x80004000
        .word 136, 1, 0x90000000
        .word 136, 2, 0x00000000
        .word 136, 3, 0x01000000
        .word 137, 0, 0x80004000
        .word 137, 1, 0x90000000
        .word 137, 2, 0x00000000
        .word 137, 3, 0x01000000
        .word 138, 0, 0x80004000
        .word 138, 1, 0x90000000
        .word 138, 2, 0x00000000
        .word 138, 3, 0x01000000
        .word 139, 0, 0x80004000
        .word 139, 1, 0x90000000
        .word 139, 2, 0x00000000
        .word 139, 3, 0x01000000
        .word 192, 0, 0x00000000
        .word 192, 1, 0x00000000
        .word 192, 2, 0x00000000
        .word 192, 3, 0x01000000
        .word 193, 0, 0x00000000
        .word 193, 1, 0x00000000
        .word 193, 2, 0x00000000
        .word 193, 3, 0x01000000
        .word 194, 0, 0x00000000
        .word 194, 1, 0x00000000
        .word 194, 2, 0x00000000
        .word 194, 3, 0x01000000
        .word 195, 0, 0x00000000
        .word 195, 1, 0x00000000
        .word 195, 2, 0x00000000
        .word 195, 3, 0x01000000
        .word 196, 0, 0x00000000
        .word 196, 1, 0x00000000
        .word 196, 2, 0x00000000
        .word 196, 3, 0x01000000
        .word 197, 0, 0x00000000
        .word 197, 1, 0x00000000
        .word 197, 2, 0x00000000
        .word 197, 3, 0x01000000
        .word 198, 0, 0x00000000
        .word 198, 1, 0x00000000
        .word 198, 2, 0x00000000
        .word 198, 3, 0x01000000
        .word 199, 0, 0x00000000
        .word 199, 1, 0x00000000
        .word 199, 2, 0x00000000
        .word 199, 3, 0x01000000
        .word 216, 0, 0x80004000
        .word 216, 1, 0xA6666600
        .word 216, 2, 0x00000000
        .word 216, 3, 0x01000010
        .word 217, 0, 0x80004000
        .word 217, 1, 0xA6666600
        .word 217, 2, 0x00000000
        .word 217, 3, 0x01000010
        .word 218, 0, 0x80004000
        .word 218, 1, 0xA6666700
        .word 218, 2, 0x00000000
        .word 218, 3, 0x01000010
        .word 219, 0, 0x80004000
        .word 219, 1, 0xA6666600
        .word 219, 2, 0x00000000
        .word 219, 3, 0x01000010
        .word 220, 0, 0x80004000
        .word 220, 1, 0xA6666666
        .word 220, 2, 0x66666800
        .word 220, 3, 0x01000000
        .word 221, 0, 0x80004000
        .word 221, 1, 0xA6666666
        .word 221, 2, 0x66666800
        .word 221, 3, 0x01000000
        .word 222, 0, 0x80004000
        .word 222, 1, 0xA6666666
        .word 222, 2, 0x66666800
        .word 222, 3, 0x01000000
        .word 223, 0, 0x80004000
        .word 223, 1, 0xA6666666
        .word 223, 2, 0x66666800
        .word 223, 3, 0x01000000
        .word 228, 0, 0x00003FFF
        .word 228, 1, 0x93333300
        .word 228, 2, 0x00000000
        .word 228, 3, 0x01000010
        .word 229, 0, 0x00003FFF
        .word 229, 1, 0x93333400
        .word 229, 2, 0x00000000
        .word 229, 3, 0x01000010
        .word 230, 0, 0x00003FFF
        .word 230, 1, 0x93333300
        .word 230, 2, 0x00000000
        .word 230, 3, 0x01000010
        .word 231, 0, 0x00003FFF
        .word 231, 1, 0x93333300
        .word 231, 2, 0x00000000
        .word 231, 3, 0x01000010
        .word 232, 0, 0x00003FFF
        .word 232, 1, 0x93333330
        .word 232, 2, 0x00000000
        .word 232, 3, 0x01000000
        .word 233, 0, 0x00003FFF
        .word 233, 1, 0x93333330
        .word 233, 2, 0x00000000
        .word 233, 3, 0x01000000
        .word 234, 0, 0x00003FFF
        .word 234, 1, 0x93333330
        .word 234, 2, 0x00000000
        .word 234, 3, 0x01000000
        .word 235, 0, 0x00003FFF
        .word 235, 1, 0x93333330
        .word 235, 2, 0x00000000
        .word 235, 3, 0x01000000
        .word 240, 0, 0x80004001
        .word 240, 1, 0xCC000000
        .word 240, 2, 0x00000000
        .word 240, 3, 0x01000000
        .word 241, 0, 0x80004001
        .word 241, 1, 0xCC000000
        .word 241, 2, 0x00000000
        .word 241, 3, 0x01000000
        .word 242, 0, 0x80004001
        .word 242, 1, 0xCC000000
        .word 242, 2, 0x00000000
        .word 242, 3, 0x01000000
        .word 243, 0, 0x80004001
        .word 243, 1, 0xCC000000
        .word 243, 2, 0x00000000
        .word 243, 3, 0x01000000
        .word 244, 0, 0x80004001
        .word 244, 1, 0xCC000000
        .word 244, 2, 0x00000000
        .word 244, 3, 0x01000000
        .word 245, 0, 0x80004001
        .word 245, 1, 0xCC000000
        .word 245, 2, 0x00000000
        .word 245, 3, 0x01000000
        .word 246, 0, 0x80004001
        .word 246, 1, 0xCC000000
        .word 246, 2, 0x00000000
        .word 246, 3, 0x01000000
        .word 247, 0, 0x80004001
        .word 247, 1, 0xCC000000
        .word 247, 2, 0x00000000
        .word 247, 3, 0x01000000
        .word 300, 0, 0x00003FFF
        .word 300, 1, 0x80000000
        .word 300, 2, 0x00000000
        .word 300, 3, 0x01000000
        .word 301, 0, 0x00003FFF
        .word 301, 1, 0x80000000
        .word 301, 2, 0x00000000
        .word 301, 3, 0x01000000
        .word 302, 0, 0x00003FFF
        .word 302, 1, 0x80000000
        .word 302, 2, 0x00000000
        .word 302, 3, 0x01000000
        .word 303, 0, 0x00003FFF
        .word 303, 1, 0x80000000
        .word 303, 2, 0x00000000
        .word 303, 3, 0x01000000
        .word 304, 0, 0x00003FFF
        .word 304, 1, 0x80000000
        .word 304, 2, 0x00000000
        .word 304, 3, 0x01000000
        .word 305, 0, 0x00003FFF
        .word 305, 1, 0x80000000
        .word 305, 2, 0x00000000
        .word 305, 3, 0x01000000
        .word 306, 0, 0x00003FFF
        .word 306, 1, 0x80000000
        .word 306, 2, 0x00000000
        .word 306, 3, 0x01000000
        .word 307, 0, 0x00003FFF
        .word 307, 1, 0x80000000
        .word 307, 2, 0x00000000
        .word 307, 3, 0x01000000
        .word 324, 0, 0x00004000
        .word 324, 1, 0xA6666600
        .word 324, 2, 0x00000000
        .word 324, 3, 0x01000010
        .word 325, 0, 0x00004000
        .word 325, 1, 0xA6666700
        .word 325, 2, 0x00000000
        .word 325, 3, 0x01000010
        .word 326, 0, 0x00004000
        .word 326, 1, 0xA6666600
        .word 326, 2, 0x00000000
        .word 326, 3, 0x01000010
        .word 327, 0, 0x00004000
        .word 327, 1, 0xA6666600
        .word 327, 2, 0x00000000
        .word 327, 3, 0x01000010
        .word 328, 0, 0x00004000
        .word 328, 1, 0xA6666666
        .word 328, 2, 0x66666800
        .word 328, 3, 0x01000000
        .word 329, 0, 0x00004000
        .word 329, 1, 0xA6666666
        .word 329, 2, 0x66666800
        .word 329, 3, 0x01000000
        .word 330, 0, 0x00004000
        .word 330, 1, 0xA6666666
        .word 330, 2, 0x66666800
        .word 330, 3, 0x01000000
        .word 331, 0, 0x00004000
        .word 331, 1, 0xA6666666
        .word 331, 2, 0x66666800
        .word 331, 3, 0x01000000
        .word 336, 0, 0x80003FFF
        .word 336, 1, 0x93333300
        .word 336, 2, 0x00000000
        .word 336, 3, 0x01000010
        .word 337, 0, 0x80003FFF
        .word 337, 1, 0x93333300
        .word 337, 2, 0x00000000
        .word 337, 3, 0x01000010
        .word 338, 0, 0x80003FFF
        .word 338, 1, 0x93333400
        .word 338, 2, 0x00000000
        .word 338, 3, 0x01000010
        .word 339, 0, 0x80003FFF
        .word 339, 1, 0x93333300
        .word 339, 2, 0x00000000
        .word 339, 3, 0x01000010
        .word 340, 0, 0x80003FFF
        .word 340, 1, 0x93333330
        .word 340, 2, 0x00000000
        .word 340, 3, 0x01000000
        .word 341, 0, 0x80003FFF
        .word 341, 1, 0x93333330
        .word 341, 2, 0x00000000
        .word 341, 3, 0x01000000
        .word 342, 0, 0x80003FFF
        .word 342, 1, 0x93333330
        .word 342, 2, 0x00000000
        .word 342, 3, 0x01000000
        .word 343, 0, 0x80003FFF
        .word 343, 1, 0x93333330
        .word 343, 2, 0x00000000
        .word 343, 3, 0x01000000
        .word 348, 0, 0x00004001
        .word 348, 1, 0xCC000000
        .word 348, 2, 0x00000000
        .word 348, 3, 0x01000000
        .word 349, 0, 0x00004001
        .word 349, 1, 0xCC000000
        .word 349, 2, 0x00000000
        .word 349, 3, 0x01000000
        .word 350, 0, 0x00004001
        .word 350, 1, 0xCC000000
        .word 350, 2, 0x00000000
        .word 350, 3, 0x01000000
        .word 351, 0, 0x00004001
        .word 351, 1, 0xCC000000
        .word 351, 2, 0x00000000
        .word 351, 3, 0x01000000
        .word 352, 0, 0x00004001
        .word 352, 1, 0xCC000000
        .word 352, 2, 0x00000000
        .word 352, 3, 0x01000000
        .word 353, 0, 0x00004001
        .word 353, 1, 0xCC000000
        .word 353, 2, 0x00000000
        .word 353, 3, 0x01000000
        .word 354, 0, 0x00004001
        .word 354, 1, 0xCC000000
        .word 354, 2, 0x00000000
        .word 354, 3, 0x01000000
        .word 355, 0, 0x00004001
        .word 355, 1, 0xCC000000
        .word 355, 2, 0x00000000
        .word 355, 3, 0x01000000
        .word 408, 0, 0x80003FFF
        .word 408, 1, 0x80000000
        .word 408, 2, 0x00000000
        .word 408, 3, 0x01000000
        .word 409, 0, 0x80003FFF
        .word 409, 1, 0x80000000
        .word 409, 2, 0x00000000
        .word 409, 3, 0x01000000
        .word 410, 0, 0x80003FFF
        .word 410, 1, 0x80000000
        .word 410, 2, 0x00000000
        .word 410, 3, 0x01000000
        .word 411, 0, 0x80003FFF
        .word 411, 1, 0x80000000
        .word 411, 2, 0x00000000
        .word 411, 3, 0x01000000
        .word 412, 0, 0x80003FFF
        .word 412, 1, 0x80000000
        .word 412, 2, 0x00000000
        .word 412, 3, 0x01000000
        .word 413, 0, 0x80003FFF
        .word 413, 1, 0x80000000
        .word 413, 2, 0x00000000
        .word 413, 3, 0x01000000
        .word 414, 0, 0x80003FFF
        .word 414, 1, 0x80000000
        .word 414, 2, 0x00000000
        .word 414, 3, 0x01000000
        .word 415, 0, 0x80003FFF
        .word 415, 1, 0x80000000
        .word 415, 2, 0x00000000
        .word 415, 3, 0x01000000
        .word 432, 0, 0x00003FFD
        .word 432, 1, 0x98375A00
        .word 432, 2, 0x00000000
        .word 432, 3, 0x01000010
        .word 433, 0, 0x00003FFD
        .word 433, 1, 0x98375A00
        .word 433, 2, 0x00000000
        .word 433, 3, 0x01000010
        .word 434, 0, 0x00003FFD
        .word 434, 1, 0x98375900
        .word 434, 2, 0x00000000
        .word 434, 3, 0x01000010
        .word 435, 0, 0x00003FFD
        .word 435, 1, 0x98375900
        .word 435, 2, 0x00000000
        .word 435, 3, 0x01000010
        .word 436, 0, 0x00003FFD
        .word 436, 1, 0x983759F2
        .word 436, 2, 0x29837800
        .word 436, 3, 0x01000010
        .word 437, 0, 0x00003FFD
        .word 437, 1, 0x983759F2
        .word 437, 2, 0x29837800
        .word 437, 3, 0x01000010
        .word 438, 0, 0x00003FFD
        .word 438, 1, 0x983759F2
        .word 438, 2, 0x29837000
        .word 438, 3, 0x01000010
        .word 439, 0, 0x00003FFD
        .word 439, 1, 0x983759F2
        .word 439, 2, 0x29837000
        .word 439, 3, 0x01000010
        .word 444, 0, 0x00004002
        .word 444, 1, 0xC8000000
        .word 444, 2, 0x00000000
        .word 444, 3, 0x01000010
        .word 445, 0, 0x00004002
        .word 445, 1, 0xC8000000
        .word 445, 2, 0x00000000
        .word 445, 3, 0x01000010
        .word 446, 0, 0x00004002
        .word 446, 1, 0xC7FFFF00
        .word 446, 2, 0x00000000
        .word 446, 3, 0x01000010
        .word 447, 0, 0x00004002
        .word 447, 1, 0xC7FFFF00
        .word 447, 2, 0x00000000
        .word 447, 3, 0x01000010
        .word 448, 0, 0x00004002
        .word 448, 1, 0xC7FFFFCE
        .word 448, 2, 0x00001000
        .word 448, 3, 0x01000010
        .word 449, 0, 0x00004002
        .word 449, 1, 0xC7FFFFCE
        .word 449, 2, 0x00001000
        .word 449, 3, 0x01000010
        .word 450, 0, 0x00004002
        .word 450, 1, 0xC7FFFFCE
        .word 450, 2, 0x00000800
        .word 450, 3, 0x01000010
        .word 451, 0, 0x00004002
        .word 451, 1, 0xC7FFFFCE
        .word 451, 2, 0x00000800
        .word 451, 3, 0x01000010
        .word 456, 0, 0x80004003
        .word 456, 1, 0x80000000
        .word 456, 2, 0x00000000
        .word 456, 3, 0x01000000
        .word 457, 0, 0x80004003
        .word 457, 1, 0x80000000
        .word 457, 2, 0x00000000
        .word 457, 3, 0x01000000
        .word 458, 0, 0x80004003
        .word 458, 1, 0x80000000
        .word 458, 2, 0x00000000
        .word 458, 3, 0x01000000
        .word 459, 0, 0x80004003
        .word 459, 1, 0x80000000
        .word 459, 2, 0x00000000
        .word 459, 3, 0x01000000
        .word 460, 0, 0x80004003
        .word 460, 1, 0x80000000
        .word 460, 2, 0x00000000
        .word 460, 3, 0x01000000
        .word 461, 0, 0x80004003
        .word 461, 1, 0x80000000
        .word 461, 2, 0x00000000
        .word 461, 3, 0x01000000
        .word 462, 0, 0x80004003
        .word 462, 1, 0x80000000
        .word 462, 2, 0x00000000
        .word 462, 3, 0x01000000
        .word 463, 0, 0x80004003
        .word 463, 1, 0x80000000
        .word 463, 2, 0x00000000
        .word 463, 3, 0x01000000
        .word 540, 0, 0x00004000
        .word 540, 1, 0xD745D100
        .word 540, 2, 0x00000000
        .word 540, 3, 0x01000010
        .word 541, 0, 0x00004000
        .word 541, 1, 0xD745D200
        .word 541, 2, 0x00000000
        .word 541, 3, 0x01000010
        .word 542, 0, 0x00004000
        .word 542, 1, 0xD745D100
        .word 542, 2, 0x00000000
        .word 542, 3, 0x01000010
        .word 543, 0, 0x00004000
        .word 543, 1, 0xD745D100
        .word 543, 2, 0x00000000
        .word 543, 3, 0x01000010
        .word 544, 0, 0x00004000
        .word 544, 1, 0xD745D174
        .word 544, 2, 0x5D174000
        .word 544, 3, 0x01000010
        .word 545, 0, 0x00004000
        .word 545, 1, 0xD745D174
        .word 545, 2, 0x5D174800
        .word 545, 3, 0x01000010
        .word 546, 0, 0x00004000
        .word 546, 1, 0xD745D174
        .word 546, 2, 0x5D174000
        .word 546, 3, 0x01000010
        .word 547, 0, 0x00004000
        .word 547, 1, 0xD745D174
        .word 547, 2, 0x5D174000
        .word 547, 3, 0x01000010
        .word 552, 0, 0x00003FFB
        .word 552, 1, 0xA3D70A00
        .word 552, 2, 0x00000000
        .word 552, 3, 0x01000010
        .word 553, 0, 0x00003FFB
        .word 553, 1, 0xA3D70B00
        .word 553, 2, 0x00000000
        .word 553, 3, 0x01000010
        .word 554, 0, 0x00003FFB
        .word 554, 1, 0xA3D70A00
        .word 554, 2, 0x00000000
        .word 554, 3, 0x01000010
        .word 555, 0, 0x00003FFB
        .word 555, 1, 0xA3D70A00
        .word 555, 2, 0x00000000
        .word 555, 3, 0x01000010
        .word 556, 0, 0x00003FFB
        .word 556, 1, 0xA3D70A66
        .word 556, 2, 0x66666800
        .word 556, 3, 0x01000010
        .word 557, 0, 0x00003FFB
        .word 557, 1, 0xA3D70A66
        .word 557, 2, 0x66666800
        .word 557, 3, 0x01000010
        .word 558, 0, 0x00003FFB
        .word 558, 1, 0xA3D70A66
        .word 558, 2, 0x66666000
        .word 558, 3, 0x01000010
        .word 559, 0, 0x00003FFB
        .word 559, 1, 0xA3D70A66
        .word 559, 2, 0x66666000
        .word 559, 3, 0x01000010
        .word 564, 0, 0x80003FFB
        .word 564, 1, 0x80000000
        .word 564, 2, 0x00000000
        .word 564, 3, 0x01000000
        .word 565, 0, 0x80003FFB
        .word 565, 1, 0x80000000
        .word 565, 2, 0x00000000
        .word 565, 3, 0x01000000
        .word 566, 0, 0x80003FFB
        .word 566, 1, 0x80000000
        .word 566, 2, 0x00000000
        .word 566, 3, 0x01000000
        .word 567, 0, 0x80003FFB
        .word 567, 1, 0x80000000
        .word 567, 2, 0x00000000
        .word 567, 3, 0x01000000
        .word 568, 0, 0x80003FFB
        .word 568, 1, 0x80000000
        .word 568, 2, 0x00000000
        .word 568, 3, 0x01000000
        .word 569, 0, 0x80003FFB
        .word 569, 1, 0x80000000
        .word 569, 2, 0x00000000
        .word 569, 3, 0x01000000
        .word 570, 0, 0x80003FFB
        .word 570, 1, 0x80000000
        .word 570, 2, 0x00000000
        .word 570, 3, 0x01000000
        .word 571, 0, 0x80003FFB
        .word 571, 1, 0x80000000
        .word 571, 2, 0x00000000
        .word 571, 3, 0x01000000
        .word 624, 0, 0x00000000
        .word 624, 1, 0x00000000
        .word 624, 2, 0x00000000
        .word 624, 3, 0x01000000
        .word 625, 0, 0x00000000
        .word 625, 1, 0x00000000
        .word 625, 2, 0x00000000
        .word 625, 3, 0x01000000
        .word 626, 0, 0x00000000
        .word 626, 1, 0x00000000
        .word 626, 2, 0x00000000
        .word 626, 3, 0x01000000
        .word 627, 0, 0x00000000
        .word 627, 1, 0x00000000
        .word 627, 2, 0x00000000
        .word 627, 3, 0x01000000
        .word 628, 0, 0x00000000
        .word 628, 1, 0x00000000
        .word 628, 2, 0x00000000
        .word 628, 3, 0x01000000
        .word 629, 0, 0x00000000
        .word 629, 1, 0x00000000
        .word 629, 2, 0x00000000
        .word 629, 3, 0x01000000
        .word 630, 0, 0x00000000
        .word 630, 1, 0x00000000
        .word 630, 2, 0x00000000
        .word 630, 3, 0x01000000
        .word 631, 0, 0x00000000
        .word 631, 1, 0x00000000
        .word 631, 2, 0x00000000
        .word 631, 3, 0x01000000
        .word 702, 0, 0x00004000
        .word 702, 1, 0x80000000
        .word 702, 2, 0x00000000
        .word 702, 3, 0x01000000
        .word 703, 0, 0x00004000
        .word 703, 1, 0x80000000
        .word 703, 2, 0x00000000
        .word 703, 3, 0x01000000
        .word 704, 0, 0x00004000
        .word 704, 1, 0x80000000
        .word 704, 2, 0x00000000
        .word 704, 3, 0x01000000
        .word 705, 0, 0x00004000
        .word 705, 1, 0x80000000
        .word 705, 2, 0x00000000
        .word 705, 3, 0x01000000
        .word 706, 0, 0x00004000
        .word 706, 1, 0x80000000
        .word 706, 2, 0x00000000
        .word 706, 3, 0x01000000
        .word 707, 0, 0x00004000
        .word 707, 1, 0x80000000
        .word 707, 2, 0x00000000
        .word 707, 3, 0x01000000
        .word 708, 0, 0x00004000
        .word 708, 1, 0x80000000
        .word 708, 2, 0x00000000
        .word 708, 3, 0x01000000
        .word 709, 0, 0x00004000
        .word 709, 1, 0x80000000
        .word 709, 2, 0x00000000
        .word 709, 3, 0x01000000
        .word 714, 0, 0x00004000
        .word 714, 1, 0xA0000000
        .word 714, 2, 0x00000000
        .word 714, 3, 0x01000000
        .word 715, 0, 0x00004000
        .word 715, 1, 0xA0000000
        .word 715, 2, 0x00000000
        .word 715, 3, 0x01000000
        .word 716, 0, 0x00004000
        .word 716, 1, 0xA0000000
        .word 716, 2, 0x00000000
        .word 716, 3, 0x01000000
        .word 717, 0, 0x00004000
        .word 717, 1, 0xA0000000
        .word 717, 2, 0x00000000
        .word 717, 3, 0x01000000
        .word 718, 0, 0x00004000
        .word 718, 1, 0xA0000000
        .word 718, 2, 0x00000000
        .word 718, 3, 0x01000000
        .word 719, 0, 0x00004000
        .word 719, 1, 0xA0000000
        .word 719, 2, 0x00000000
        .word 719, 3, 0x01000000
        .word 720, 0, 0x00004000
        .word 720, 1, 0xA0000000
        .word 720, 2, 0x00000000
        .word 720, 3, 0x01000000
        .word 721, 0, 0x00004000
        .word 721, 1, 0xA0000000
        .word 721, 2, 0x00000000
        .word 721, 3, 0x01000000
        .word 726, 0, 0x00003FFB
        .word 726, 1, 0xCCCCCD00
        .word 726, 2, 0x00000000
        .word 726, 3, 0x01000010
        .word 727, 0, 0x00003FFB
        .word 727, 1, 0xCCCCCD00
        .word 727, 2, 0x00000000
        .word 727, 3, 0x01000010
        .word 728, 0, 0x00003FFB
        .word 728, 1, 0xCCCCCC00
        .word 728, 2, 0x00000000
        .word 728, 3, 0x01000010
        .word 729, 0, 0x00003FFB
        .word 729, 1, 0xCCCCCC00
        .word 729, 2, 0x00000000
        .word 729, 3, 0x01000010
        .word 730, 0, 0x00003FFB
        .word 730, 1, 0xCCCCCCCC
        .word 730, 2, 0xCCCCD000
        .word 730, 3, 0x01000000
        .word 731, 0, 0x00003FFB
        .word 731, 1, 0xCCCCCCCC
        .word 731, 2, 0xCCCCD000
        .word 731, 3, 0x01000000
        .word 732, 0, 0x00003FFB
        .word 732, 1, 0xCCCCCCCC
        .word 732, 2, 0xCCCCD000
        .word 732, 3, 0x01000000
        .word 733, 0, 0x00003FFB
        .word 733, 1, 0xCCCCCCCC
        .word 733, 2, 0xCCCCD000
        .word 733, 3, 0x01000000
        .word 738, 0, 0x80004001
        .word 738, 1, 0xE0000000
        .word 738, 2, 0x00000000
        .word 738, 3, 0x01000000
        .word 739, 0, 0x80004001
        .word 739, 1, 0xE0000000
        .word 739, 2, 0x00000000
        .word 739, 3, 0x01000000
        .word 740, 0, 0x80004001
        .word 740, 1, 0xE0000000
        .word 740, 2, 0x00000000
        .word 740, 3, 0x01000000
        .word 741, 0, 0x80004001
        .word 741, 1, 0xE0000000
        .word 741, 2, 0x00000000
        .word 741, 3, 0x01000000
        .word 742, 0, 0x80004001
        .word 742, 1, 0xE0000000
        .word 742, 2, 0x00000000
        .word 742, 3, 0x01000000
        .word 743, 0, 0x80004001
        .word 743, 1, 0xE0000000
        .word 743, 2, 0x00000000
        .word 743, 3, 0x01000000
        .word 744, 0, 0x80004001
        .word 744, 1, 0xE0000000
        .word 744, 2, 0x00000000
        .word 744, 3, 0x01000000
        .word 745, 0, 0x80004001
        .word 745, 1, 0xE0000000
        .word 745, 2, 0x00000000
        .word 745, 3, 0x01000000
        .word 798, 0, 0x80004000
        .word 798, 1, 0x80000000
        .word 798, 2, 0x00000000
        .word 798, 3, 0x01000000
        .word 799, 0, 0x80004000
        .word 799, 1, 0x80000000
        .word 799, 2, 0x00000000
        .word 799, 3, 0x01000000
        .word 800, 0, 0x80004000
        .word 800, 1, 0x80000000
        .word 800, 2, 0x00000000
        .word 800, 3, 0x01000000
        .word 801, 0, 0x80004000
        .word 801, 1, 0x80000000
        .word 801, 2, 0x00000000
        .word 801, 3, 0x01000000
        .word 802, 0, 0x80004000
        .word 802, 1, 0x80000000
        .word 802, 2, 0x00000000
        .word 802, 3, 0x01000000
        .word 803, 0, 0x80004000
        .word 803, 1, 0x80000000
        .word 803, 2, 0x00000000
        .word 803, 3, 0x01000000
        .word 804, 0, 0x80004000
        .word 804, 1, 0x80000000
        .word 804, 2, 0x00000000
        .word 804, 3, 0x01000000
        .word 805, 0, 0x80004000
        .word 805, 1, 0x80000000
        .word 805, 2, 0x00000000
        .word 805, 3, 0x01000000
        .word 810, 0, 0x80004000
        .word 810, 1, 0xA0000000
        .word 810, 2, 0x00000000
        .word 810, 3, 0x01000000
        .word 811, 0, 0x80004000
        .word 811, 1, 0xA0000000
        .word 811, 2, 0x00000000
        .word 811, 3, 0x01000000
        .word 812, 0, 0x80004000
        .word 812, 1, 0xA0000000
        .word 812, 2, 0x00000000
        .word 812, 3, 0x01000000
        .word 813, 0, 0x80004000
        .word 813, 1, 0xA0000000
        .word 813, 2, 0x00000000
        .word 813, 3, 0x01000000
        .word 814, 0, 0x80004000
        .word 814, 1, 0xA0000000
        .word 814, 2, 0x00000000
        .word 814, 3, 0x01000000
        .word 815, 0, 0x80004000
        .word 815, 1, 0xA0000000
        .word 815, 2, 0x00000000
        .word 815, 3, 0x01000000
        .word 816, 0, 0x80004000
        .word 816, 1, 0xA0000000
        .word 816, 2, 0x00000000
        .word 816, 3, 0x01000000
        .word 817, 0, 0x80004000
        .word 817, 1, 0xA0000000
        .word 817, 2, 0x00000000
        .word 817, 3, 0x01000000
        .word 822, 0, 0x80003FFB
        .word 822, 1, 0xCCCCCD00
        .word 822, 2, 0x00000000
        .word 822, 3, 0x01000010
        .word 823, 0, 0x80003FFB
        .word 823, 1, 0xCCCCCC00
        .word 823, 2, 0x00000000
        .word 823, 3, 0x01000010
        .word 824, 0, 0x80003FFB
        .word 824, 1, 0xCCCCCD00
        .word 824, 2, 0x00000000
        .word 824, 3, 0x01000010
        .word 825, 0, 0x80003FFB
        .word 825, 1, 0xCCCCCC00
        .word 825, 2, 0x00000000
        .word 825, 3, 0x01000010
        .word 826, 0, 0x80003FFB
        .word 826, 1, 0xCCCCCCCC
        .word 826, 2, 0xCCCCD000
        .word 826, 3, 0x01000000
        .word 827, 0, 0x80003FFB
        .word 827, 1, 0xCCCCCCCC
        .word 827, 2, 0xCCCCD000
        .word 827, 3, 0x01000000
        .word 828, 0, 0x80003FFB
        .word 828, 1, 0xCCCCCCCC
        .word 828, 2, 0xCCCCD000
        .word 828, 3, 0x01000000
        .word 829, 0, 0x80003FFB
        .word 829, 1, 0xCCCCCCCC
        .word 829, 2, 0xCCCCD000
        .word 829, 3, 0x01000000
        .word 834, 0, 0x00004001
        .word 834, 1, 0xE0000000
        .word 834, 2, 0x00000000
        .word 834, 3, 0x01000000
        .word 835, 0, 0x00004001
        .word 835, 1, 0xE0000000
        .word 835, 2, 0x00000000
        .word 835, 3, 0x01000000
        .word 836, 0, 0x00004001
        .word 836, 1, 0xE0000000
        .word 836, 2, 0x00000000
        .word 836, 3, 0x01000000
        .word 837, 0, 0x00004001
        .word 837, 1, 0xE0000000
        .word 837, 2, 0x00000000
        .word 837, 3, 0x01000000
        .word 838, 0, 0x00004001
        .word 838, 1, 0xE0000000
        .word 838, 2, 0x00000000
        .word 838, 3, 0x01000000
        .word 839, 0, 0x00004001
        .word 839, 1, 0xE0000000
        .word 839, 2, 0x00000000
        .word 839, 3, 0x01000000
        .word 840, 0, 0x00004001
        .word 840, 1, 0xE0000000
        .word 840, 2, 0x00000000
        .word 840, 3, 0x01000000
        .word 841, 0, 0x00004001
        .word 841, 1, 0xE0000000
        .word 841, 2, 0x00000000
        .word 841, 3, 0x01000000
        .word 894, 0, 0x00004000
        .word 894, 1, 0x80000000
        .word 894, 2, 0x00000000
        .word 894, 3, 0x01000000
        .word 895, 0, 0x00004000
        .word 895, 1, 0x80000000
        .word 895, 2, 0x00000000
        .word 895, 3, 0x01000000
        .word 896, 0, 0x00004000
        .word 896, 1, 0x80000000
        .word 896, 2, 0x00000000
        .word 896, 3, 0x01000000
        .word 897, 0, 0x00004000
        .word 897, 1, 0x80000000
        .word 897, 2, 0x00000000
        .word 897, 3, 0x01000000
        .word 898, 0, 0x00004000
        .word 898, 1, 0x80000000
        .word 898, 2, 0x00000000
        .word 898, 3, 0x01000000
        .word 899, 0, 0x00004000
        .word 899, 1, 0x80000000
        .word 899, 2, 0x00000000
        .word 899, 3, 0x01000000
        .word 900, 0, 0x00004000
        .word 900, 1, 0x80000000
        .word 900, 2, 0x00000000
        .word 900, 3, 0x01000000
        .word 901, 0, 0x00004000
        .word 901, 1, 0x80000000
        .word 901, 2, 0x00000000
        .word 901, 3, 0x01000000
        .word 906, 0, 0x00004000
        .word 906, 1, 0xA0000000
        .word 906, 2, 0x00000000
        .word 906, 3, 0x01000000
        .word 907, 0, 0x00004000
        .word 907, 1, 0xA0000000
        .word 907, 2, 0x00000000
        .word 907, 3, 0x01000000
        .word 908, 0, 0x00004000
        .word 908, 1, 0xA0000000
        .word 908, 2, 0x00000000
        .word 908, 3, 0x01000000
        .word 909, 0, 0x00004000
        .word 909, 1, 0xA0000000
        .word 909, 2, 0x00000000
        .word 909, 3, 0x01000000
        .word 910, 0, 0x00004000
        .word 910, 1, 0xA0000000
        .word 910, 2, 0x00000000
        .word 910, 3, 0x01000000
        .word 911, 0, 0x00004000
        .word 911, 1, 0xA0000000
        .word 911, 2, 0x00000000
        .word 911, 3, 0x01000000
        .word 912, 0, 0x00004000
        .word 912, 1, 0xA0000000
        .word 912, 2, 0x00000000
        .word 912, 3, 0x01000000
        .word 913, 0, 0x00004000
        .word 913, 1, 0xA0000000
        .word 913, 2, 0x00000000
        .word 913, 3, 0x01000000
        .word 918, 0, 0x00003FFB
        .word 918, 1, 0xCCCCCD00
        .word 918, 2, 0x00000000
        .word 918, 3, 0x01000010
        .word 919, 0, 0x00003FFB
        .word 919, 1, 0xCCCCCD00
        .word 919, 2, 0x00000000
        .word 919, 3, 0x01000010
        .word 920, 0, 0x00003FFB
        .word 920, 1, 0xCCCCCC00
        .word 920, 2, 0x00000000
        .word 920, 3, 0x01000010
        .word 921, 0, 0x00003FFB
        .word 921, 1, 0xCCCCCC00
        .word 921, 2, 0x00000000
        .word 921, 3, 0x01000010
        .word 922, 0, 0x00003FFB
        .word 922, 1, 0xCCCCCCCC
        .word 922, 2, 0xCCCCD000
        .word 922, 3, 0x01000000
        .word 923, 0, 0x00003FFB
        .word 923, 1, 0xCCCCCCCC
        .word 923, 2, 0xCCCCD000
        .word 923, 3, 0x01000000
        .word 924, 0, 0x00003FFB
        .word 924, 1, 0xCCCCCCCC
        .word 924, 2, 0xCCCCD000
        .word 924, 3, 0x01000000
        .word 925, 0, 0x00003FFB
        .word 925, 1, 0xCCCCCCCC
        .word 925, 2, 0xCCCCD000
        .word 925, 3, 0x01000000
        .word 930, 0, 0x00004001
        .word 930, 1, 0xE0000000
        .word 930, 2, 0x00000000
        .word 930, 3, 0x01000000
        .word 931, 0, 0x00004001
        .word 931, 1, 0xE0000000
        .word 931, 2, 0x00000000
        .word 931, 3, 0x01000000
        .word 932, 0, 0x00004001
        .word 932, 1, 0xE0000000
        .word 932, 2, 0x00000000
        .word 932, 3, 0x01000000
        .word 933, 0, 0x00004001
        .word 933, 1, 0xE0000000
        .word 933, 2, 0x00000000
        .word 933, 3, 0x01000000
        .word 934, 0, 0x00004001
        .word 934, 1, 0xE0000000
        .word 934, 2, 0x00000000
        .word 934, 3, 0x01000000
        .word 935, 0, 0x00004001
        .word 935, 1, 0xE0000000
        .word 935, 2, 0x00000000
        .word 935, 3, 0x01000000
        .word 936, 0, 0x00004001
        .word 936, 1, 0xE0000000
        .word 936, 2, 0x00000000
        .word 936, 3, 0x01000000
        .word 937, 0, 0x00004001
        .word 937, 1, 0xE0000000
        .word 937, 2, 0x00000000
        .word 937, 3, 0x01000000
        .word 1278, 0, 0x00004002
        .word 1278, 1, 0xA8000000
        .word 1278, 2, 0x00000000
        .word 1278, 3, 0x01000000
        .word 1279, 0, 0x00004001
        .word 1279, 1, 0xE0000000
        .word 1279, 2, 0x00000000
        .word 1279, 3, 0x01000000
        .word 1280, 0, 0x80004019
        .word 1280, 1, 0xEB79A300
        .word 1280, 2, 0x00000000
        .word 1280, 3, 0x01000010
        .word 1281, 0, 0x0000401E
        .word 1281, 1, 0x80000000
        .word 1281, 2, 0x00000000
        .word 1281, 3, 0x01000010
        .word 1282, 0, 0x00000000
        .word 1282, 1, 0x00000000
        .word 1282, 2, 0x00000000
        .word 1282, 3, 0x01000000
        .word 1283, 0, 0x00004001
        .word 1283, 1, 0xE0000000
        .word 1283, 2, 0x00000000
        .word 1283, 3, 0x01000000
        .word 1284, 0, 0x80004019
        .word 1284, 1, 0xEB79A200
        .word 1284, 2, 0x00000000
        .word 1284, 3, 0x01000010
        .word 1285, 0, 0x0000401E
        .word 1285, 1, 0x80000000
        .word 1285, 2, 0x00000000
        .word 1285, 3, 0x01000010
        .word 1286, 0, 0x00000000
        .word 1286, 1, 0x00000000
        .word 1286, 2, 0x00000000
        .word 1286, 3, 0x01000000
        .word 1287, 0, 0x00004001
        .word 1287, 1, 0xE0000000
        .word 1287, 2, 0x00000000
        .word 1287, 3, 0x01000000
        .word 1288, 0, 0x80004019
        .word 1288, 1, 0xEB79A300
        .word 1288, 2, 0x00000000
        .word 1288, 3, 0x01000010
        .word 1289, 0, 0x0000401D
        .word 1289, 1, 0xFFFFFF00
        .word 1289, 2, 0x00000000
        .word 1289, 3, 0x01000010
        .word 1290, 0, 0x00000000
        .word 1290, 1, 0x00000000
        .word 1290, 2, 0x00000000
        .word 1290, 3, 0x01000000
        .word 1291, 0, 0x00004001
        .word 1291, 1, 0xE0000000
        .word 1291, 2, 0x00000000
        .word 1291, 3, 0x01000000
        .word 1292, 0, 0x80004019
        .word 1292, 1, 0xEB79A200
        .word 1292, 2, 0x00000000
        .word 1292, 3, 0x01000010
        .word 1293, 0, 0x0000401D
        .word 1293, 1, 0xFFFFFF00
        .word 1293, 2, 0x00000000
        .word 1293, 3, 0x01000010
        .word 1294, 0, 0x00000000
        .word 1294, 1, 0x00000000
        .word 1294, 2, 0x00000000
        .word 1294, 3, 0x01000000
        .word 1295, 0, 0x00004001
        .word 1295, 1, 0xE0000000
        .word 1295, 2, 0x00000000
        .word 1295, 3, 0x01000000
        .word 1296, 0, 0x80004019
        .word 1296, 1, 0xEB79A2A0
        .word 1296, 2, 0x00000000
        .word 1296, 3, 0x01000000
        .word 1297, 0, 0x0000401D
        .word 1297, 1, 0xFFFFFFFE
        .word 1297, 2, 0x00000000
        .word 1297, 3, 0x01000000
        .word 1298, 0, 0x00000000
        .word 1298, 1, 0x00000000
        .word 1298, 2, 0x00000000
        .word 1298, 3, 0x01000000
        .word 1299, 0, 0x00004001
        .word 1299, 1, 0xE0000000
        .word 1299, 2, 0x00000000
        .word 1299, 3, 0x01000000
        .word 1300, 0, 0x80004019
        .word 1300, 1, 0xEB79A2A0
        .word 1300, 2, 0x00000000
        .word 1300, 3, 0x01000000
        .word 1301, 0, 0x0000401D
        .word 1301, 1, 0xFFFFFFFE
        .word 1301, 2, 0x00000000
        .word 1301, 3, 0x01000000
        .word 1302, 0, 0x00000000
        .word 1302, 1, 0x00000000
        .word 1302, 2, 0x00000000
        .word 1302, 3, 0x01000000
        .word 1303, 0, 0x00004001
        .word 1303, 1, 0xE0000000
        .word 1303, 2, 0x00000000
        .word 1303, 3, 0x01000000
        .word 1304, 0, 0x80004019
        .word 1304, 1, 0xEB79A2A0
        .word 1304, 2, 0x00000000
        .word 1304, 3, 0x01000000
        .word 1305, 0, 0x0000401D
        .word 1305, 1, 0xFFFFFFFE
        .word 1305, 2, 0x00000000
        .word 1305, 3, 0x01000000
        .word 1306, 0, 0x00000000
        .word 1306, 1, 0x00000000
        .word 1306, 2, 0x00000000
        .word 1306, 3, 0x01000000
        .word 1307, 0, 0x00004001
        .word 1307, 1, 0xE0000000
        .word 1307, 2, 0x00000000
        .word 1307, 3, 0x01000000
        .word 1308, 0, 0x80004019
        .word 1308, 1, 0xEB79A2A0
        .word 1308, 2, 0x00000000
        .word 1308, 3, 0x01000000
        .word 1309, 0, 0x0000401D
        .word 1309, 1, 0xFFFFFFFE
        .word 1309, 2, 0x00000000
        .word 1309, 3, 0x01000000
        .word 1310, 0, 0x00000000
        .word 1310, 1, 0x00000000
        .word 1310, 2, 0x00000000
        .word 1310, 3, 0x01000000
        .word 1327, 3, 0x01000010
        .word 1327, 4, 0x00000002
        .word 1328, 3, 0x01000010
        .word 1328, 4, 0x00000003
        .word 1329, 3, 0x01000010
        .word 1329, 4, 0x00000002
        .word 1330, 3, 0x01000010
        .word 1330, 4, 0x00000002
        .word 1331, 3, 0x01000010
        .word 1331, 4, 0xFFFFFFFE
        .word 1332, 3, 0x01000010
        .word 1332, 4, 0xFFFFFFFE
        .word 1333, 3, 0x01000010
        .word 1333, 4, 0xFFFFFFFD
        .word 1334, 3, 0x01000010
        .word 1334, 4, 0xFFFFFFFE
        .word 1335, 3, 0x01000010
        .word 1335, 4, 0x00000004
        .word 1336, 3, 0x01000010
        .word 1336, 4, 0x00000004
        .word 1337, 3, 0x01000010
        .word 1337, 4, 0x00000003
        .word 1338, 3, 0x01000010
        .word 1338, 4, 0x00000003
        .word 1339, 3, 0x01000010
        .word 1339, 4, 0xFFFFFFFF
        .word 1340, 3, 0x01000010
        .word 1340, 4, 0x00000000
        .word 1341, 3, 0x01000010
        .word 1341, 4, 0xFFFFFFFF
        .word 1342, 3, 0x01000010
        .word 1342, 4, 0x00000000
        .word 1347, 3, 0x01000000
        .word 1347, 4, 0x80000000
        .word 1348, 3, 0x01000000
        .word 1348, 4, 0x80000000
        .word 1349, 3, 0x01000000
        .word 1349, 4, 0x80000000
        .word 1350, 3, 0x01000000
        .word 1350, 4, 0x80000000
        .word 1363, 3, 0x01000000
        .word 1363, 5, 0x80000000
        .word 1364, 3, 0x01000000
        .word 1364, 5, 0x20000000
        .word 1365, 3, 0x01000000
        .word 1365, 5, 0x80000000
        .word 1370, 3, 0x01000000
        .word 1370, 5, 0x20000000
        .word 1372, 3, 0x01000000
        .word 1372, 5, 0x60000000
        .word 1373, 3, 0x01000000
        .word 1373, 5, 0x20000000
        .word 1374, 3, 0x01000000
        .word 1374, 5, 0x20000000
        .word 1375, 3, 0x01000000
        .word 1375, 5, 0x20000000
        .word 1376, 3, 0x01000000
        .word 1376, 5, 0x80000000
        .word 1381, 3, 0x01000000
        .word 1381, 5, 0x20000000
        .word 1383, 3, 0x01000000
        .word 1383, 5, 0x20000000
        .word 1384, 3, 0x01000000
        .word 1384, 5, 0x60000000
        .word 1385, 3, 0x01000000
        .word 1385, 5, 0x80000000
        .word 1386, 3, 0x01000000
        .word 1386, 5, 0x20000000
        .word 1387, 3, 0x01000000
        .word 1387, 5, 0x80000000
        .word 1392, 3, 0x01000000
        .word 1392, 5, 0x20000000
        .word 1394, 3, 0x01000000
        .word 1394, 5, 0x60000000
        .word 1395, 3, 0x01000000
        .word 1395, 5, 0x20000000
        .word 1396, 3, 0x01000000
        .word 1396, 5, 0x20000000
        .word 1397, 3, 0x01000000
        .word 1397, 5, 0x20000000
        .word 1398, 3, 0x01000000
        .word 1398, 5, 0x80000000
        .word 1403, 3, 0x01000000
        .word 1403, 5, 0x20000000
        .word 1405, 3, 0x01000000
        .word 1405, 5, 0x20000000
        .word 1406, 3, 0x01000000
        .word 1406, 5, 0x60000000
        .word 1407, 4, 0x01000F00
        .word 1423, 4, 0x3FF80000
        .word 1424, 0, 0x00003FFB
        .word 1424, 1, 0xCCCCCD00
        .word 1424, 2, 0x00000000
        .word 1425, 0, 0x00003FFF
        .word 1425, 1, 0xAAAAAAAA
        .word 1425, 2, 0xAAAAAAAB
        .word 0xFFFFFFFF
        .set NCASES, 1431
