REM Paint: Font_Paint through a matrix (R2 bit 6, control code 27),
REM measured by the pixels: Trinity.Medium 24pt "Hafgy" into a 32 bpp
REM sprite, black on white, then how many pixels are inked and the box
REM they make (pixels, x from the left, y from the bottom).  One line a
REM paint into the file named in the first DATA line.
DIM area% 400000,m% 64,s% 64
READ out$
o%=OPENOUT(out$)
ON ERROR BPUT#o%,"error line "+STR$ERL:CLOSE#o%:END
w%=320:h%=240
!area%=400000:area%!8=16
SYS "OS_SpriteOp",256+9,area%
SYS "OS_SpriteOp",256+15,area%,"t",0,w%,h%,&301680B5
SYS "OS_SpriteOp",256+24,area%,"t" TO ,,sp%
data%=sp%+sp%!32
SYS "Font_FindFont",,"Trinity.Medium",384,384,0,0 TO f%
$s%="Hafgy"
PROCpaint("unit",&10000,0,0,&10000,0,0,&150)
PROCpaint("scale2",&20000,0,0,&20000,0,0,&150)
PROCpaint("rotate30",56756,32768,-32768,56756,0,0,&150)
PROCpaint("shear",&10000,0,16384,&10000,0,0,&150)
PROCpaint("squash",&10000,0,0,&8000,0,0,&150)
PROCpaint("mirror",-&10000,0,0,&10000,0,0,&150)
PROCpaint("move-os",&10000,0,0,&10000,50,20,&150)
PROCpaint("move-mp",&10000,0,0,&10000,20000,8000,&140)
PROCpaint("rot-move-os",56756,32768,-32768,56756,50,20,&150)
PROCpaint("rot-move-mp",56756,32768,-32768,56756,20000,8000,&140)
PROCpaint("scale2-move-mp",&20000,0,0,&20000,20000,8000,&140)
REM control code 27 (Matrix00) in the string: rotate 30 from the start
$s%=CHR$27
!(s%+4)=56756:!(s%+8)=32768:!(s%+12)=-32768:!(s%+16)=56756
$(s%+20)="Hafgy"
PROCpaint1("code27",&110)
CLOSE#o%
END
DEF PROCclear
LOCAL i%
FOR i%=0 TO w%*h%-1:data%!(i%*4)=&FFFFFF:NEXT
ENDPROC
DEF PROCpaint(t$,a%,b%,c%,d%,e%,g%,fl%)
m%!0=a%:m%!4=b%:m%!8=c%:m%!12=d%:m%!16=e%:m%!20=g%
PROCclear
PROCdo(s%,fl%,t$)
ENDPROC
DEF PROCpaint1(t$,fl%)
PROCclear
PROCdo(s%,fl%,t$)
ENDPROC
DEF PROCdo(st%,fl%,t$)
LOCAL r0%,r1%,r2%,r3%,x%,y%,v%,e%
SYS "OS_SpriteOp",256+60,area%,"t",0 TO r0%,r1%,r2%,r3%
SYS "ColourTrans_SetFontColours",f%,&FFFFFF00,0,14
IF fl% AND &10 THEN x%=200:y%=160 ELSE x%=200*400:y%=160*400
SYS "XFont_Paint",f%,st%,fl%,x%,y%,0,m% TO e%;v%
SYS "OS_SpriteOp",r0%,r1%,r2%,r3%
IF v% AND 1 THEN BPUT#o%,t$+" E"+STR$~(!e%):ENDPROC
PROCmeasure(t$)
ENDPROC
DEF PROCmeasure(t$)
LOCAL i%,j%,n%,x0%,y0%,x1%,y1%,c%,sum%
n%=0:x0%=9999:y0%=9999:x1%=-1:y1%=-1:sum%=0
FOR j%=0 TO h%-1
FOR i%=0 TO w%-1
c%=data%!((j%*w%+i%)*4) AND &FFFFFF
IF c%<>&FFFFFF THEN n%=n%+1:sum%=sum%+(255-(c% AND 255)):IF i%<x0% THEN x0%=i%
IF c%<>&FFFFFF THEN IF i%>x1% THEN x1%=i%
IF c%<>&FFFFFF THEN IF h%-1-j%<y0% THEN y0%=h%-1-j%
IF c%<>&FFFFFF THEN IF h%-1-j%>y1% THEN y1%=h%-1-j%
NEXT
NEXT
BPUT#o%,t$+" inked "+STR$n%+" ink "+STR$sum%+" box "+STR$x0%+" "+STR$y0%+" "+STR$x1%+" "+STR$y1%
ENDPROC
DATA "OUTPUT"
