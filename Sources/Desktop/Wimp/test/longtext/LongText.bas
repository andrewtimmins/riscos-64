REM LongText: icon and menu text longer than 63 characters (twtext, 29/11/2026)
REM icon 0: 200 characters on one line; icon 1: the same 200 formatted (L40)
REM icon 2: writable, a 100-byte buffer; icon 3: what has been typed so far
REM Menu over the window: a 120-character item and a writable item (buffer 100)
REM Each cell of ten characters ends with its offset, so a cut shows where it is
DIM b% 1024, w% 512, t% 256, wr% 128, mt% 256, mw% 128, m% 200, v% 32, lab% 64, ti% 160
out$="ADFS::HardDisc.$.Scratch.twtext.out"
SYS "Wimp_Initialise",310,&4B534154,"LongText",0 TO ,task%
PROCfill(t%,200)
PROCfill(mt%,120)
PROCfill(ti%,150)
wr%?0=0
$mw%="type here"
$v%="L40"
$lab%="Typed: 0"
SYS "OS_ReadModeVariable",-1,11 TO ,,xw%
SYS "OS_ReadModeVariable",-1,4 TO ,,xe%
wide%=(xw%+1)<<xe%
IF wide%>3600 THEN wide%=3600
w%!0=40:w%!4=300:w%!8=wide%-80:w%!12=900:w%!16=0:w%!20=0:w%!24=-1:w%!28=&FF000002
w%?32=7:w%?33=2:w%?34=7:w%?35=1:w%?36=3:w%?37=1:w%?38=12:w%?39=0
w%!40=0:w%!44=-600:w%!48=wide%-120:w%!52=0
w%!56=&119:w%!60=3<<12:w%!64=1:w%!68=0
w%!72=ti%:w%!76=-1:w%!80=151
w%!84=4
PROCicon(0,8,-80,wide%-136,-20,&07000135,t%,-1,201)
PROCicon(1,8,-300,1400,-100,&07000135,t%,v%,201)
PROCicon(2,8,-380,wide%-136,-320,&0700F135,wr%,-1,100)
PROCicon(3,8,-460,1400,-400,&07000131,lab%,-1,64)
SYS "Wimp_CreateWindow",,w% TO wh%
b%!0=wh%:b%!4=40:b%!8=300:b%!12=wide%-80:b%!16=900:b%!20=0:b%!24=0:b%!28=-1
SYS "Wimp_OpenWindow",,b%
SYS "Wimp_SetCaretPosition",wh%,2,0,0,-1,0
$m%="LongText"
m%?12=7:m%?13=2:m%?14=7:m%?15=0:m%!16=300:m%!20=44:m%!24=0
m%!28=0:m%!32=-1:m%!36=&07000121:m%!40=mt%:m%!44=-1:m%!48=121
m%!52=&84:m%!56=-1:m%!60=&07000121:m%!64=mw%:m%!68=-1:m%!72=100
lastt%=-1:lastm%=-1
REM gone by itself after three minutes, so a test leaves nothing behind
SYS "OS_ReadMonotonicTime" TO end%
end%+=18000
quit%=FALSE
REPEAT
SYS "OS_ReadMonotonicTime" TO now%
SYS "Wimp_PollIdle",0,b%,now%+50 TO r%
CASE r% OF
WHEN 0:PROCstatus
WHEN 1:PROCredraw
WHEN 2:SYS "Wimp_OpenWindow",,b%
WHEN 3:quit%=TRUE
WHEN 6:IF b%!8=2 THEN SYS "Wimp_CreateMenu",,m%,b%!0-64,b%!4
WHEN 8:SYS "Wimp_ProcessKey",b%!24:PROCstatus
WHEN 9:lastm%=-1:PROCstatus
WHEN 17,18:IF b%!16=0 THEN quit%=TRUE
ENDCASE
UNTIL quit% OR now%-end%>0
SYS "Wimp_CloseDown",task%,&4B534154
END
DEF PROCfill(a%,n%)
LOCAL k%,j%,s$
FOR k%=0 TO n% DIV 10-1
s$=STR$((k%+1)*10)
FOR j%=0 TO 9-LEN(s$)
a%?(k%*10+j%)=ASC(".")
NEXT
$(a%+k%*10+10-LEN(s$))=s$
NEXT
a%?n%=0
ENDPROC
DEF PROCicon(i%,x0%,y0%,x1%,y1%,f%,d0%,d1%,d2%)
LOCAL o%
o%=88+i%*32
w%!o%=x0%:w%!(o%+4)=y0%:w%!(o%+8)=x1%:w%!(o%+12)=y1%
w%!(o%+16)=f%:w%!(o%+20)=d0%:w%!(o%+24)=d1%:w%!(o%+28)=d2%
ENDPROC
DEF FNlen(a%)
LOCAL n%
n%=-1
REPEAT
n%+=1
UNTIL a%?n%<32
=n%
DEF PROCstatus
LOCAL n%,mn%,f%
n%=FNlen(wr%):mn%=FNlen(mw%)
IF n%=lastt% AND mn%=lastm% THEN ENDPROC
lastt%=n%:lastm%=mn%
$lab%="Typed: "+STR$(n%)+" of 99; menu item: "+STR$(mn%)
b%!0=wh%:b%!4=3:b%!8=0:b%!12=0
SYS "Wimp_SetIconState",,b%
f%=OPENOUT(out$)
BPUT#f%,"typed="+STR$(n%)+" menu="+STR$(mn%)+" icon0="+STR$(FNlen(t%))+" item0="+STR$(FNlen(mt%))
CLOSE#f%
ENDPROC
DEF PROCredraw
LOCAL more%
SYS "Wimp_RedrawWindow",,b% TO more%
REPEAT
IF more% THEN SYS "Wimp_GetRectangle",,b% TO more%
UNTIL more%=0
ENDPROC
