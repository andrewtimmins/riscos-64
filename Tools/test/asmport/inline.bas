10 REM BBC BASIC inline assembler fragment: converted by asmport -basic
20 size%=8
30 DIM code% 256
40 FOR pass%=0 TO 2 STEP 2
50 P%=code%
60 [OPT pass%
70 .addsq
80 MUL R2,R0,R0
90 ADD R0,R2,#size%
100 MOV PC,R14
110 .count
120 MOV R1,#0
130 .cloop
140 CMP R0,#0
150 MOVEQ R0,R1
160 MOVEQ PC,R14
170 AND R2,R0,#1
180 ADD R1,R1,R2
190 MOV R0,R0,LSR #1
200 B cloop
210 .letter MOV R0,#ASC"A" : ORR R0,R0,#&20 : MOV PC,R14
220 .table EQUD &100 : EQUW 2 : EQUB 3 : EQUS "ab" : EQUB 0
230 .shift MOV R0,#1<<4 : ADD R0,R0,#%101 : EOR R0,R0,#size% AND 3 : MOV PC,R14
240 ]
250 NEXT
