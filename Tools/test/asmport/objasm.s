; The ObjAsm subset: AREA, EXPORT, IMPORT, EQU, RN, RLIST, GBLA and SETA,
; MACRO, IF/ELSE/ENDIF, WHILE, DCD/DCB/DCW/%, ALIGN, ^ and #, local labels,
; ADR, LDR =, addresses in data (DCD label), calls through a table of
; routines, and a jump table.

        AREA    |ObjAsm|, CODE, READONLY
        IMPORT  nothing_here
        EXPORT  sizes
        EXPORT  macros
        EXPORT  conds
        EXPORT  loops
        EXPORT  callall
        EXPORT  jumptab
        EXPORT  maps
        EXPORT  strlen

Count   EQU     4
Flag    *       Count * 2 + 1
Mask    EQU     (1 :SHL: 5) :OR: &F0
tmp     RN      7
acc     RN      8
Saved   RLIST   {R4-R6,R14}

        GBLA    n
n       SETA    3
        GBLL    big
big     SETL    {FALSE}

        MACRO
$l      Twice   $r
$l      ADD     $r,$r,$r
        MEND

        MACRO
        Load    $r,$v=7
        MOV     $r,#$v
        MEND

        ^       0,R12
fldA    #       4
fldB    #       8
fldC    #       1
fldSize #       0

words   DCD     1, 2, 3, Count, Flag
wend
bytes   DCB     "abc",0,&41,'B'
        ALIGN
half    DCW     &BEEF, &CAFE
        ALIGN
        %       12
ptrs    DCD     inc, dec, dbl
here    DCD     words
        DCD     words + 8
size    DCD     wend - words
msg     =       "hello", 0
        ALIGN

sizes   LDR     R0,size                 ; 20: the distance, computed by the tool
        ADR     R1,words
        LDR     R2,[R1,#12]             ; Count
        LDR     R3,[R1,#16]             ; Flag
        LDR     R4,=Mask
        LDR     R5,=words
        LDR     R6,here
        LDR     R6,[R6,#8]              ; words[2] = 3 through DCD words
        MOV     PC,R14

macros  Load    R0
        Load    R1,100
        Twice   R1
        MOV     R2,#n                   ; the variable's value now
        MOV     PC,R14

conds   MOV     R0,#0
        [       big
        MOV     R0,#1
        |
        MOV     R0,#2
        ]
        [       Count = 4 :LAND: :DEF: Flag
        ADD     R0,R0,#10
        ]
        MOV     PC,R14

loops   MOV     R0,#0
c       SETA    0
        WHILE   c < 4
        ADD     R0,R0,#c
c       SETA    c + 1
        WEND
        MOV     R1,#0
10      ADD     R1,R1,#1
        CMP     R1,#5
        BLT     %B10
        MOV     R2,#0
        B       %F20
        MOV     R2,#99
20      ADD     R2,R2,#1
        MOV     PC,R14

inc     ADD     R0,R0,#1
        MOV     PC,R14
dec     SUB     R0,R0,#1
        MOV     PC,LR
dbl     ADD     R0,R0,R0
        MOV     PC,R14

; call each routine in the table through a register: MOV LR,PC / MOV PC,Rn
callall STMFD   SP!,Saved
        MOV     R0,#5
        ADR     R4,ptrs
        MOV     R5,#0
1       LDR     R6,[R4,R5,LSL #2]
        MOV     LR,PC
        MOV     PC,R6
        ADD     R5,R5,#1
        CMP     R5,#3
        BNE     %B1
        LDR     R6,[R4]                 ; and once through LDR PC
        MOV     LR,PC
        MOV     PC,R6
        LDMFD   SP!,{R4-R6,PC}

; R0 = case: a jump table
jumptab CMP     R0,#3
        MOVHI   R0,#-1
        MOVHI   PC,R14
        ADD     PC,PC,R0,LSL #2
        NOP
        B       case0
        B       case1
        B       case2
        B       case3
case0   MOV     R0,#10
        MOV     PC,R14
case1   MOV     R0,#11
        MOV     PC,R14
case2   MOV     R0,#12
        MOV     PC,R14
case3   MOV     R0,#13
        MOV     PC,R14

; the ^ map: offsets from R12
maps    MOV     R0,#fldA
        MOV     R1,#fldB
        MOV     R2,#fldC
        MOV     R3,#fldSize
        MOV     PC,R14

; R0 = address of a zero-terminated string; returns its length
strlen  MOV     R1,#0
5       LDRB    R2,[R0,R1]
        CMPS    R2,#0
        ADDNE   R1,R1,#1
        BNE     %B5
        MOV     R0,R1
        MOV     PC,LR
        END
