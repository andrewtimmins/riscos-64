; Flags, condition codes and the barrel shifter.  Every routine takes
; R0 and R1 (and R4's bit 0 as the carry in) and returns the result in R2
; and the flags in R3 as N + 2Z + 4C + 8V.

        MACRO
$l      GETFLAGS
        MOV     R3,#0
        ORRMI   R3,R3,#1
        ORREQ   R3,R3,#2
        ORRCS   R3,R3,#4
        ORRVS   R3,R3,#8
        MEND

        AREA    |Flags|, CODE, READONLY
        EXPORT  adds
        EXPORT  subs
        EXPORT  rsbs
        EXPORT  adcs
        EXPORT  sbcs
        EXPORT  rscs
        EXPORT  cmp
        EXPORT  cmn
        EXPORT  tst
        EXPORT  teq
        EXPORT  tstimm
        EXPORT  shifts

adds  ADDS    R2,R0,R1
        GETFLAGS
        MOV     PC,R14
subs  SUBS    R2,R0,R1
        GETFLAGS
        MOV     PC,R14
rsbs  RSBS    R2,R0,R1
        GETFLAGS
        MOV     PC,R14
adcs  MOVS    R4,R4,LSR #1
        ADCS    R2,R0,R1
        GETFLAGS
        MOV     PC,R14
sbcs  MOVS    R4,R4,LSR #1
        SBCS    R2,R0,R1
        GETFLAGS
        MOV     PC,R14
rscs  MOVS    R4,R4,LSR #1
        RSCS    R2,R0,R1
        GETFLAGS
        MOV     PC,R14
cmp   CMP     R0,R1
        MOV     R2,#0
        GETFLAGS
        MOV     PC,R14
cmn   CMN     R0,R1
        MOV     R2,#0
        GETFLAGS
        MOV     PC,R14
; TST and TEQ leave C and V alone (here C=1, V=0 from CMP R5,R5)
tst   CMP     R5,R5
        TST     R0,R1
        MOV     R2,#0
        GETFLAGS
        MOV     PC,R14
teq   CMP     R5,R5
        TEQ     R0,R1
        MOV     R2,#0
        GETFLAGS
        MOV     PC,R14
; a rotated immediate sets C to its top bit, an unrotated one leaves it
tstimm MOV    R5,#0
        ADDS    R5,R5,#0                ; C=0
        TST     R0,#&FF000000           ; C=1
        MOV     R2,#0
        GETFLAGS
        MOV     R6,R3
        TEQ     R0,#&100                ; C=0
        GETFLAGS
        ORR     R2,R6,R3,LSL #4
        MOV     PC,R14
; shifted operands: MOVS by 1..8 and by register, N/Z/C
shifts
        MOVS    R2,R0,LSL R1
        GETFLAGS
        MOV     R5,R2
        MOV     R6,R3
        MOVS    R2,R0,LSR R1
        GETFLAGS
        MOV     R7,R2
        MOV     R8,R3
        MOVS    R2,R0,ASR R1
        GETFLAGS
        MOV     R9,R2
        MOV     R10,R3
        MOVS    R2,R0,ROR R1
        GETFLAGS
        MOV     PC,R14
        END
