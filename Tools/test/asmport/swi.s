; SWIs: by name, with the X bit, OS_WriteI+n, an inline string after
; OS_WriteS, a number, and V coming back from an X SWI.
        AREA    |SWIs|, CODE, READONLY
        EXPORT  swis
        EXPORT  errors
swis    STMFD   SP!,{R14}
        MOV     R0,#"H"
        SWI     OS_WriteC
        SWI     "OS_WriteC"
        SWI     OS_WriteI+"i"
        SWI     OS_WriteS
        =       " there", 0
        ALIGN
        MOV     R0,#5
        MOV     R1,#6
        SWI     &400C7
        LDMFD   SP!,{PC}

errors  STMFD   SP!,{R14}
        MOV     R0,#"!"
        SWI     XOS_WriteC              ; the stub fails this one
        MOVVS   R2,#1
        MOVVC   R2,#2
        MOV     R0,#"?"
        SWI     XOS_WriteC
        MOVVS   R3,#1
        MOVVC   R3,#2
        LDMFD   SP!,{PC}
        END
