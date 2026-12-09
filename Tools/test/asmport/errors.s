; Things that cannot be converted safely: each is reported with file:line,
; never guessed.  (errors.expect lists what the report must say.)
        AREA    |Bad|, CODE, READONLY
start   MOV     R0,#1
        STR     R0,start
        ADD     PC,R14,#4
        LDR     R0,[PC,#8]
        MRS     R0,CPSR
        LDFD    F0,[R1]
        TEQP    PC,#0
        MOV     PC,#&8000
        MOV     R0,R15
        BL      nowhere
        MOV     R1,#2
        SWI     OS_WriteS
        MOV     PC,R14
fall    MOV     R0,#1
tbl     DCD     &E1A00000
        DCD     fall - start
        END
