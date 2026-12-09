; LDM and STM: all four modes, writeback, the base register in the list,
; PUSH and POP.  The driver puts the base in R10 (the middle of "buf").

        AREA    |Block|, CODE, READONLY
        EXPORT  stmia
        EXPORT  stmib
        EXPORT  stmda
        EXPORT  stmdb
        EXPORT  ldmia
        EXPORT  ldmib
        EXPORT  ldmda
        EXPORT  ldmdb
        EXPORT  baseinlist
        EXPORT  pushpop
        EXPORT  stmfd_ldmfd
buf     %       128

stmia   STMIA   R10,{R0-R3}
        MOV     PC,R14
stmib   STMIB   R10,{R0-R3}
        MOV     PC,R14
stmda   STMDA   R10,{R0-R3}
        MOV     PC,R14
stmdb   STMDB   R10!,{R0-R3}
        MOV     PC,R14
ldmia   LDMIA   R10!,{R0-R2}
        MOV     PC,R14
ldmib   LDMIB   R10,{R0,R2,R4}
        MOV     PC,R14
ldmda   LDMDA   R10!,{R0-R2}
        MOV     PC,R14
ldmdb   LDMDB   R10,{R5-R7}
        MOV     PC,R14
; LDMIA R10,{R10,R1}: R10 gets the first word, R1 the second (the
; address is the original R10).  STMIA R10!,{R10,R1}: stores the original.
baseinlist
        LDMIA   R10,{R1,R10}
        MOV     PC,R14
pushpop MOV     R4,#44
        MOV     R5,#55
        PUSH    {R4,R5,R14}
        MOV     R4,#0
        MOV     R5,#0
        POP     {R4,R5,R14}
        MOV     PC,R14
stmfd_ldmfd
        STMFD   R13!,{R0-R2,R14}
        MOV     R0,#0
        MOV     R1,#0
        MOV     R2,#0
        LDMFD   R13!,{R0-R2,R14}
        MOV     PC,R14
        END
