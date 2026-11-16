REM CharBBox: Font_CharBBox on a few fonts, sizes and characters, both
REM unit flags, before and after the character is painted (so cached),
REM only to 127 for Selwyn: 5.30 hangs on its code 128 (07/11/2026),
REM one line a call into the file named in the first DATA line.  Run it
REM on RISC OS 5.30 and on the board: the two files must be the same.
DIM s% 16,ch%(40)
READ out$
n%=0
REPEAT
READ c%
IF c%>=0 THEN ch%(n%)=c%:n%=n%+1
UNTIL c%<0
o%=OPENOUT(out$)
SYS "OS_ReadModeVariable",-1,4 TO ,,ex%
SYS "OS_ReadModeVariable",-1,5 TO ,,ey%
BPUT#o%,"eig "+STR$ex%+" "+STR$ey%
REPEAT
READ f$,z%
IF f$<>"" THEN PROCfont(f$,z%)
UNTIL f$=""
PROCbb(0,65,0,"handle0")
PROCbb(300,65,0,"handle300")
PROCbb(200,65,0,"handle200")
SYS "Font_FindFont",,"Homerton.Medium",192,192,0,0 TO h%
PROCbb(h%,&80000000,0,"code80000000")
PROCbb(h%,65,1,"flags1")
PROCbb(h%,65,&20,"flags20")
SYS "Font_LoseFont",h%
CLOSE#o%
END
DEF PROCfont(f$,z%)
LOCAL h%,i%,c%,v%,t$
SYS "XFont_FindFont",,f$,z%,z%,0,0 TO h%;v%
IF v% AND 1 THEN BPUT#o%,f$+" "+STR$z%+" findfont E"+STR$~(!h%):ENDPROC
FOR i%=0 TO n%-1
c%=ch%(i%)
IF f$="Selwyn" AND c%>127 THEN c%=-1
IF c%>=0 THEN PROCchar(h%,c%,f$+" "+STR$z%+" "+STR$c%)
NEXT
SYS "Font_LoseFont",h%
ENDPROC
DEF PROCchar(h%,c%,t$)
PROCbb(h%,c%,0,t$+" mp")
PROCbb(h%,c%,16,t$+" os")
?s%=c%:s%?1=0
IF c%<256 THEN SYS "XFont_Paint",h%,s%,&110,-4000,-4000
PROCbb(h%,c%,16,t$+" os-painted")
ENDPROC
DEF PROCbb(h%,c%,f%,t$)
LOCAL e%,a%,b%,d%,g%,v%
SYS "XFont_CharBBox",h%,c%,f% TO e%,a%,b%,d%,g%;v%
IF v% AND 1 THEN BPUT#o%,t$+" E"+STR$~(!e%) ELSE BPUT#o%,t$+" "+STR$a%+" "+STR$b%+" "+STR$d%+" "+STR$g%
ENDPROC
DATA "OUTPUT"
DATA 65,103,106,87,32,46,233,197,1,4,128,255,300,-1
DATA "Homerton.Medium",192,"Homerton.Medium",320,"Trinity.Medium",168
DATA "Corpus.Medium",192,"Homerton.Medium.Oblique",192,"Trinity.Bold.Italic",240
DATA "Sidney",192,"Selwyn",192,"",0
