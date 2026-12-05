REM EmojiIcon (tfonts0512, 05/12/2026): a window with a writable icon
REM whose font is a dropped-in TrueType font found with \EUTF8, holding
REM colour emoji between the letters as text (the Font Manager takes them
REM from the colour font, Doc.Plans.Fonts 4).  The caret is put at the
REM end.  The window's close icon quits; it quits by itself after a
REM minute and a half.  DATA: the font identifier and size in points.
DIM blk% 2000,txt% 256,val% 16
READ font$,pt%
SYS "Wimp_Initialise",310,&4B534154,"EmojiIcon" TO ,task%
SYS "Font_FindFont",,font$,pt%*16,pt%*16,0,0 TO fh%
e$=CHR$&F0+CHR$&9F+CHR$&98+CHR$&80+CHR$&F0+CHR$&9F+CHR$&8E+CHR$&89
e$=e$+CHR$&E2+CHR$&9D+CHR$&A4+CHR$&F0+CHR$&9F+CHR$&91+CHR$&8D+CHR$&F0+CHR$&9F+CHR$&90+CHR$&B1
$txt%="Emoji "+e$+" as text, "+CHR$&C3+CHR$&A9+"t"+CHR$&C3+CHR$&A9+" "+CHR$&F0+CHR$&9F+CHR$&9A+CHR$&80
len%=0
REPEAT len%=len%+1:UNTIL txt%?len%<32
$val%=""
blk%!0=300:blk%!4=500:blk%!8=1500:blk%!12=700
blk%!16=0:blk%!20=0:blk%!24=-1
blk%!28=&87000012
blk%?32=7:blk%?33=2:blk%?34=7:blk%?35=0
blk%?36=3:blk%?37=1:blk%?38=12:blk%?39=0
blk%!40=0:blk%!44=-200:blk%!48=1200:blk%!52=0
blk%!56=&19:blk%!60=0:blk%!64=1:blk%!68=0
$(blk%+72)="EmojiIcon"
blk%!84=1
blk%!88=40:blk%!92=-160:blk%!96=1160:blk%!100=-40
blk%!104=1 OR 4 OR 16 OR 32 OR 64 OR 256 OR (15<<12) OR (fh%<<24)
blk%!108=txt%:blk%!112=val%:blk%!116=255
SYS "Wimp_CreateWindow",,blk% TO wh%
!blk%=wh%
SYS "Wimp_GetWindowState",,blk%
blk%!28=-1
SYS "Wimp_OpenWindow",,blk%
SYS "Wimp_SetCaretPosition",wh%,0,0,0,-1,len%
SYS "OS_ReadMonotonicTime" TO start%
quit%=FALSE
REPEAT
  SYS "OS_ReadMonotonicTime" TO now%
  SYS "Wimp_PollIdle",0,blk%,now%+100 TO reason%
  CASE reason% OF
    WHEN 2:SYS "Wimp_OpenWindow",,blk%
    WHEN 3:quit%=TRUE
    WHEN 17,18:IF blk%!16=0 THEN quit%=TRUE
  ENDCASE
  SYS "OS_ReadMonotonicTime" TO now%
  IF now%-start%>9000 THEN quit%=TRUE
UNTIL quit%
SYS "Font_LoseFont",fh%
SYS "Wimp_CloseDown",task%,&4B534154
END
DATA DejaVuSans.Book\EUTF8,20
