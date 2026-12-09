        AREA    |Mul|, CODE, READONLY
        EXPORT  mul
        EXPORT  mla
        EXPORT  umull
        EXPORT  smull
        EXPORT  umlal
        EXPORT  smlal
        EXPORT  muls
mul     MUL     R2,R0,R1
        MOV     PC,R14
mla     MLA     R2,R0,R1,R3
        MOV     PC,R14
umull   UMULL   R2,R3,R0,R1
        MOV     PC,R14
smull   SMULL   R2,R3,R0,R1
        MOV     PC,R14
umlal   UMLAL   R2,R3,R0,R1
        MOV     PC,R14
smlal   SMLAL   R2,R3,R0,R1
        MOV     PC,R14
muls    MULS    R2,R0,R1
        MOVMI   R3,#1
        MOVEQ   R3,#2
        MOVPL   R4,#1
        MOV     PC,R14
        END
