REM NestTest: nested windows on the RiscOS-64 Wimp, against s.Wimp02 and s.NewSWIs
DIM b% 1024, w% 256, m% 64
SYS "Wimp_Initialise",310,&4B534154,"NestTest",0 TO ,task%
f%=OPENOUT("RAM::RamDisc0.$.nest")
PROCwin(400,300,1100,800,0,-1000,1400,0,&FF000002,1)
parent%=h%
PROCwin(0,0,200,60,0,-60,200,0,&80800000,11)
bar%=h%
PROCwin(0,0,300,200,0,-200,300,0,&80000000,14)
inner%=h%
PROCopen(parent%,400,300,1100,800,0,0,-1)
REM a child over the parent's border: left and bottom edges with the parent's, over its horizontal scroll bar
PROCopennest(bar%,402,256,602,296,0,0,-1,parent%,&550000)
REM a child in the work area, following the work area origin (al_s everywhere)
PROCopennest(inner%,500,500,800,700,0,0,-1,parent%,0)
PROCreport
REM the parent moved: both children must follow
PROCopen(parent%,300,200,1000,700,0,0,-1)
PROCreport
REM the parent scrolled: only inner% follows the origin
PROCopen(parent%,300,200,1000,700,100,0,-1)
PROCreport
quit%=FALSE
REPEAT
SYS "Wimp_Poll",&3831,b% TO r%
IF r%=1 THEN PROCredraw
IF r%=2 THEN SYS "Wimp_OpenWindow",,b%
IF r%=3 THEN quit%=TRUE
IF r%=17 OR r%=18 THEN IF b%!16=0 THEN quit%=TRUE
UNTIL quit%
PROCwrite("closing parent")
b%!0=parent%:SYS "Wimp_CloseWindow",,b%
PROCreport
CLOSE#f%
SYS "Wimp_CloseDown",task%,&4B534154
END
DEF PROCwin(x0%,y0%,x1%,y1%,ex0%,ey0%,ex1%,ey1%,fl%,bg%)
w%!0=x0%:w%!4=y0%:w%!8=x1%:w%!12=y1%:w%!16=0:w%!20=0:w%!24=-1:w%!28=fl%
w%?32=7:w%?33=2:w%?34=7:w%?35=bg%:w%?36=3:w%?37=1:w%?38=12:w%?39=0
w%!40=ex0%:w%!44=ey0%:w%!48=ex1%:w%!52=ey1%:w%!56=&19:w%!60=3<<12:w%!64=1:w%!68=0
$(w%+72)="NestTest":w%!84=0
SYS "Wimp_CreateWindow",,w% TO h%
ENDPROC
DEF PROCopen(h%,x0%,y0%,x1%,y1%,sx%,sy%,bh%)
b%!0=h%:b%!4=x0%:b%!8=y0%:b%!12=x1%:b%!16=y1%:b%!20=sx%:b%!24=sy%:b%!28=bh%
SYS "Wimp_OpenWindow",,b%
ENDPROC
DEF PROCopennest(h%,x0%,y0%,x1%,y1%,sx%,sy%,bh%,p%,al%)
LOCAL r2%
b%!0=h%:b%!4=x0%:b%!8=y0%:b%!12=x1%:b%!16=y1%:b%!20=sx%:b%!24=sy%:b%!28=bh%:b%!32=0
SYS "Wimp_OpenWindow",,b%,&4B534154,p%,al% TO ,,r2%
PROCwrite("open "+STR$h%+" in "+STR$p%+" R2 out "+STR$r2%)
ENDPROC
DEF PROCreport
LOCAL p%,a%,r2%,s%
PROCstate(parent%)
PROCstate(bar%)
PROCstate(inner%)
SYS "Wimp_Extend",6,bar% TO ,p%
PROCwrite("Extend 6 of bar: "+STR$p%)
SYS "Wimp_Extend",7,parent% TO ,p%
SYS "Wimp_Extend",8,parent% TO ,a%
PROCwrite("Extend 7,8 of parent: "+STR$p%+" "+STR$a%)
SYS "Wimp_Extend",9,p% TO ,s%
SYS "Wimp_Extend",10,a% TO ,r2%
PROCwrite("Extend 9 of front, 10 of back: "+STR$s%+" "+STR$r2%)
ENDPROC
DEF PROCstate(h%)
LOCAL r2%,r3%,r4%
b%!0=h%
SYS "Wimp_GetWindowState",,b%,&4B534154 TO ,,r2%,r3%,r4%
PROCwrite("state "+STR$h%+": "+STR$(b%!4)+","+STR$(b%!8)+","+STR$(b%!12)+","+STR$(b%!16)+" sc "+STR$(b%!20)+","+STR$(b%!24)+" behind "+STR$(b%!28)+" flags &"+STR$~(b%!32)+" R2 "+STR$r2%+" parent "+STR$r3%+" align &"+STR$~r4%)
ENDPROC
DEF PROCwrite(s$)
BPUT#f%,s$
ENDPROC
DEF PROCredraw
LOCAL more%
SYS "Wimp_RedrawWindow",,b% TO more%
REPEAT
IF more% THEN SYS "Wimp_GetRectangle",,b% TO more%
UNTIL more%=0
ENDPROC
