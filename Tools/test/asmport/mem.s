; LDR and STR in all their addressing modes, bytes and halfwords, signed
; loads, register offsets with shifts, an unaligned word.

        AREA    |Mem|, CODE, READONLY
        EXPORT  load1
        EXPORT  load2
        EXPORT  store1

table   DCD     &11223344, &55667788, &99AABBCC, &DDEEFF00
bytes   DCB     1,2,3,4,&FF,&80,&7F,0
        ALIGN
halves  DCW     &1234, &8001, &FFFE, 0
out     %       64

load1   ADR     R11,table
        MOV     R12,R11
        LDR     R0,[R12]
        LDR     R1,[R12,#4]
        LDR     R2,[R12,#8]!            ; r12 = table+8
        LDR     R3,[R12],#4             ; load [table+8], then r12 = table+12
        LDR     R4,[R12,#-4]
        LDR     R5,[R12]
        SUB     R6,R12,R11              ; 12
        ADD     R8,R11,#1
        LDR     R7,[R8]                 ; unaligned: rotated
        MOV     R9,#2
        LDR     R10,[R11,R9,LSL #2]     ; table[2]
        MOV     PC,R14

load2   ADR     R11,bytes
        ADR     R10,halves
        LDRB    R0,[R11,#4]             ; &FF
        LDRSB   R1,[R11,#4]             ; &FFFFFFFF
        LDRSB   R2,[R11,#6]             ; &7F
        MOV     R4,#5
        LDRB    R3,[R11,R4]             ; &80
        LDRH    R5,[R10,#2]             ; &8001
        LDRSH   R6,[R10,#2]             ; &FFFF8001
        LDRSH   R7,[R10,#4]             ; &FFFFFFFE
        LDRH    R8,[R10,#4]             ; &FFFE
        LDRB    R9,[R11],#1             ; 1, then r11 = bytes+1
        LDRB    R12,[R11,#-1]!          ; 1, r11 = bytes
        MOV     PC,R14

store1  ADR     R11,out
        LDR     R0,=&AABBCCDD
        STR     R0,[R11]
        STRB    R0,[R11,#4]
        STRH    R0,[R11,#6]
        MOV     R3,#2
        STR     R0,[R11,R3,LSL #2]      ; out+8
        STR     R0,[R11,#12]!           ; out+12, r11 = out+12
        STR     R0,[R11],#4             ; out+12 again, r11 = out+16
        STRB    R0,[R11,#-1]
        SUB     R1,R11,#16              ; = out
        MOV     PC,R14
        END
