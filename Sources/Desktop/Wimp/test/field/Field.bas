REM Field: writable icons whose text is wider than the icon (tfield, 09/12/2026)
REM icon 0: writable, left-justified, 400 wide, beside an OK button (icon 1)
REM icon 2: writable, right-justified; icon 3: writable, centred
REM icon 4: not writable, text too long (not to change); icon 5: the caret, read back
REM The text must stay inside each field and scroll so that the caret shows
DIM b% 1024, w% 512, f0% 256, f2% 256, f3% 256, ok% 16, t4% 128, lab% 128, ti% 32
SYS "Wimp_Initialise",310,&4B534154,"Field",0 TO ,task%
$ti%="Field"
$f0%="":$f2%="":$f3%=""
$ok%="OK"
$t4%="A label that is far too long for the box it is in, 0123456789"
$lab%="caret: none"
w%!0=200:w%!4=300:w%!8=900:w%!12=800:w%!16=0:w%!20=0:w%!24=-1:w%!28=&FF000002
w%?32=7:w%?33=2:w%?34=7:w%?35=1:w%?36=3:w%?37=1:w%?38=12:w%?39=0
w%!40=0:w%!44=-500:w%!48=700:w%!52=0
w%!56=&119:w%!60=3<<12:w%!64=1:w%!68=0
w%!72=ti%:w%!76=-1:w%!80=32
w%!84=6
PROCicon(0,16,-80,416,-24,&0700F135,f0%,-1,200)
PROCicon(1,440,-80,600,-24,&C7003135,ok%,-1,16)
PROCicon(2,16,-160,416,-104,&0700F335,f2%,-1,200)
PROCicon(3,16,-240,416,-184,&0700F13D,f3%,-1,200)
PROCicon(4,16,-320,416,-264,&07000135,t4%,-1,128)
PROCicon(5,16,-400,680,-344,&07000131,lab%,-1,128)
SYS "Wimp_CreateWindow",,w% TO wh%
b%!0=wh%:b%!4=200:b%!8=300:b%!12=900:b%!16=800:b%!20=0:b%!24=0:b%!28=-1
SYS "Wimp_OpenWindow",,b%
SYS "Wimp_SetCaretPosition",wh%,0,0,0,-1,0
last$=""
REM gone by itself after ten minutes, so a test leaves nothing behind
SYS "OS_ReadMonotonicTime" TO end%
end%+=60000
quit%=FALSE
REPEAT
SYS "OS_ReadMonotonicTime" TO now%
SYS "Wimp_PollIdle",0,b%,now%+20 TO r%
CASE r% OF
WHEN 0:PROCstatus
WHEN 1:PROCredraw
WHEN 2:SYS "Wimp_OpenWindow",,b%
WHEN 3:quit%=TRUE
WHEN 8:SYS "Wimp_ProcessKey",b%!24:PROCstatus
WHEN 17,18:IF b%!16=0 THEN quit%=TRUE
ENDCASE
UNTIL quit% OR now%-end%>0
SYS "Wimp_CloseDown",task%,&4B534154
END
DEF PROCicon(i%,x0%,y0%,x1%,y1%,f%,d0%,d1%,d2%)
LOCAL o%
o%=88+i%*32
w%!o%=x0%:w%!(o%+4)=y0%:w%!(o%+8)=x1%:w%!(o%+12)=y1%
w%!(o%+16)=f%:w%!(o%+20)=d0%:w%!(o%+24)=d1%:w%!(o%+28)=d2%
ENDPROC
DEF PROCredraw
LOCAL more%
SYS "Wimp_RedrawWindow",,b% TO more%
IF more%=0 THEN ENDPROC
REPEAT
SYS "Wimp_GetRectangle",,b% TO more%
UNTIL more%=0
ENDPROC
DEF PROCstatus
LOCAL s$
SYS "Wimp_GetCaretPosition",,b%+512
IF b%!512<>wh% THEN s$="caret: none" ELSE s$="caret: icon "+STR$(b%!516)+" x "+STR$(b%!520)+" index "+STR$(b%!532)
IF s$=last$ THEN ENDPROC
last$=s$
$lab%=s$
b%!0=wh%:b%!4=5:b%!8=0:b%!12=0
SYS "Wimp_SetIconState",,b%
ENDPROC
