; 26-bit idioms (asmport -26): BL keeps the flags in R14, MOVS PC,R14
; and LDMFD {PC}^ give them back, ORRS/BICS PC,R14,#flag is the error
; return, TEQP sets the flags.
        AREA    |RT26|, CODE, READONLY
        EXPORT  test26
        EXPORT  teqp

preserve
        CMP     R0,#99                  ; clobber the flags
        MOVS    PC,R14                  ; and give the caller's back
seterr  ORRS    PC,R14,#&20000000       ; return with C set
clrerr  BICS    PC,R14,#&20000000       ; return with C clear
popret  STMFD   SP!,{R4,R14}
        CMP     R0,#99
        LDMFD   SP!,{R4,PC}^            ; flags restored from the saved R14

test26  STMFD   SP!,{R14}
        MOV     R0,#0
        CMP     R0,#1                   ; N set, Z clear, C clear
        BL      preserve
        MOVMI   R1,#1
        MOVPL   R1,#2
        BL      seterr
        MOVCS   R2,#1
        MOVCC   R2,#2
        BL      clrerr
        MOVCC   R3,#1
        MOVCS   R3,#2
        CMP     R0,#0                   ; Z set
        BL      popret
        MOVEQ   R4,#1
        MOVNE   R4,#2
        LDMFD   SP!,{PC}

teqp    MOV     R0,#0
        ADDS    R0,R0,#0                ; N0 Z1 C0 V0
        TEQP    PC,#&60000000           ; Z and C toggled: Z0 C1
        MOVEQ   R1,#1
        MOVNE   R1,#2
        MOVCS   R2,#1
        MOVCC   R2,#2
        MOV     PC,R14
        END
