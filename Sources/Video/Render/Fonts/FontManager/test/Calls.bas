REM Calls: the Font Manager SWIs that 5.30 has and this one lacked
REM (08/11/2026), each called with the same arguments on RISC OS 5.30
REM and on the board, one line a call into the file named in the first
REM DATA line.  The two files must be the same, but for the lines the
REM ReadMe names.
DIM s% 256,b% 256,blk% 64,m% 64,buf% 8192,mm% 16384,md% 16384,sel% 64
READ out$
o%=OPENOUT(out$)
ON ERROR BPUT#o%,"error line "+STR$ERL:CLOSE#o%:END
SYS "Font_FindFont",,"Homerton.Medium",192,192,0,0 TO hm%
PROCsync
SYS "Font_FindFont",,"Trinity.Medium",240,240,0,0 TO tm%
PROCsync
SYS "Font_FindFont",,"Corpus.Medium",192,192,0,0 TO cm%
PROCsync
SYS "Font_FindFont",,"Homerton.Medium.Oblique",192,192,0,0 TO ho%
PROCsync
SYS "Font_FindFont",,"Homerton.Medium\ELatin1",192,192,0,0 TO hl%
PROCsync
REM --- Font_StringWidth, Font_StringBBox, Font_FindCaret(J) ---
REPEAT
READ t$
IF t$<>"" THEN PROCstrings(t$)
UNTIL t$=""
REM --- Font_ScanString with its flags ---
$s%="AVATAR Toyota WAVE"
PROCscan(tm%,s%,&100,"plain")
PROCsync
PROCscan(tm%,s%,&300,"kern")
PROCsync
PROCscan(tm%,s%,&700,"kern-rl")
PROCsync
blk%!0=1000:blk%!4=0:blk%!8=200:blk%!12=0:blk%!16=32
PROCscanb(tm%,s%,&140120,"blk-bbox-split")
PROCsync
PROCscanb(tm%,s%,&140320,"blk-bbox-kern")
PROCsync
m%!0=&10000:m%!4=&4000:m%!8=-&4000:m%!12=&10000:m%!16=0:m%!20=0
PROCscanm(tm%,s%,&1C0160,"matrix")
PROCsync
PROCscan(tm%,s%,&20100,"caret")
PROCsync
PROCscan(tm%,s%,&10,"osunits")
PROCsync
PROCscan(tm%,s%,&800,"bit11")
PROCsync
REM a string that changes font and colour, for Font_FutureFont/RGB
$s%="ab"+CHR$26+CHR$cm%+"cd"+CHR$18+CHR$3+CHR$5+CHR$2+"ef"+CHR$17+CHR$7+"gh"
SYS "Font_SetFontColours",hm%,0,7,14
PROCsync
SYS "Font_SetFont",hm%
PROCsync
SYS "XFont_ScanString",hm%,s%,&100,&7FFFFFFF,&7FFFFFFF TO ,a%,,c%,d%;v%
PROCsync
PROCline("colours scan",v%,a%-s%,c%,d%,0)
PROCsync
SYS "Font_FutureFont" TO a%,b1%,c%,d%
PROCsync
PROCline("futurefont",0,(a%=cm%)-(a%=hm%)*2,b1%,c%,d%)
PROCsync
SYS "Font_CurrentFont" TO a%,b1%,c%,d%
PROCsync
PROCline("currentfont",0,(a%=cm%)-(a%=hm%)*2,b1%,c%,d%)
PROCsync
SYS "XFont_StringWidth",,s%,4000,&7FFFFFFF,32,&7FFFFFFF TO ,a%,c%,d%;v%
PROCsync
SYS "Font_FutureFont" TO a%,b1%,c%,d%
PROCsync
PROCline("futurefont short",0,(a%=cm%)-(a%=hm%)*2,b1%,c%,d%)
PROCsync
SYS "XFont_CurrentRGB" TO e%,a%,c%,d%;v%
PROCsync
PROCerr("currentrgb logical",v%,e%,a%,c%,d%)
PROCsync
$s%="xy"+CHR$19+CHR$255+CHR$0+CHR$0+CHR$0+CHR$0+CHR$255+CHR$14+"z"
SYS "XFont_ScanString",hm%,s%,&100,&7FFFFFFF,&7FFFFFFF TO ,a%,,c%,d%;v%
PROCsync
SYS "XFont_FutureRGB" TO e%,a%,c%,d%;v%
PROCsync
PROCerr("futurergb",v%,(e%=hm%)-(e%=cm%)*2,a%,c%,d%)
PROCsync
SYS "XFont_CurrentRGB" TO e%,a%,c%,d%;v%
PROCsync
PROCerr("currentrgb still",v%,e%,a%,c%,d%)
PROCsync
SYS "ColourTrans_SetFontColours",hm%,&FFFFFF00,&00000000,14
PROCsync
SYS "XFont_CurrentRGB" TO e%,a%,c%,d%;v%
PROCsync
PROCerr("currentrgb set",v%,(e%=hm%),a%,c%,d%)
PROCsync
REM --- thresholds ---
SYS "Font_SetFontColours",hm%,0,7,6
PROCsync
SYS "Font_ReadThresholds",,b%
PROCsync
PROCbytes("readthresholds 6",b%,9)
PROCsync
?b%=6:b%?1=1:b%?2=3:b%?3=5:b%?4=7:b%?5=9:b%?6=11:b%?7=13
SYS "XFont_SetThresholds",,b% TO e%;v%
PROCsync
PROCerr("setthresholds",v%,0,0,0,0)
PROCsync
FOR i%=0 TO 15:b%?i%=0:NEXT
SYS "Font_ReadThresholds",,b%
PROCsync
PROCbytes("readthresholds after",b%,9)
PROCsync
?b%=-3 AND 255:b%?1=4:b%?2=8:b%?3=12:b%?4=14
SYS "XFont_SetThresholds",,b%
PROCsync
SYS "Font_ReadThresholds",,b%
PROCsync
PROCbytes("readthresholds -3",b%,6)
PROCsync
?b%=15:b%?1=1
SYS "XFont_SetThresholds",,b% TO e%;v%
PROCsync
PROCerr("setthresholds 15",v%,0,0,0,0)
PROCsync
REM restore the defaults
?b%=6:b%?1=3:b%?2=5:b%?3=8:b%?4=10:b%?5=12:b%?6=14:b%?7=255
SYS "XFont_SetThresholds",,b%
PROCsync
?b%=-3 AND 255:b%?1=4:b%?2=8:b%?3=12:b%?4=255
SYS "XFont_SetThresholds",,b%
PROCsync
SYS "Font_SetFontColours",hm%,0,7,14
PROCsync
REM --- font strings ---
PROCfield("\FHomerton.Medium\ELatin1",ASC"F")
PROCsync
PROCfield("\FHomerton.Medium\ELatin1",ASC"E")
PROCsync
PROCfield("\FHomerton.Medium\ELatin1",ASC"M")
PROCsync
PROCfield("Homerton.Medium",ASC"F")
PROCsync
PROCfield("Homerton.Medium",ASC"E")
PROCsync
PROCfield("Homerton.Medium \ELatin1",ASC"E")
PROCsync
PROCfield("Trinity.Bold\M 65536 0 13930 65536 0 0\ELatin2",ASC"M")
PROCsync
PROCapply("\FTrinity.Medium\ELatin1","\FCorpus.Bold")
PROCsync
PROCapply("Trinity.Medium","\ELatin2")
PROCsync
PROCapply("\FTrinity.Medium\ELatin1","\E")
PROCsync
PROCapply("Trinity.Medium\ELatin1","\FHomerton.Bold\M 1 2 3 4 5 6")
PROCsync
PROCapply("\FTrinity.Medium\f1 Trinity Medium","\f")
PROCsync
PROCapplyn("\FTrinity.Medium\ELatin1","\FCorpus.Bold",10)
PROCsync
REM --- a font's files ---
PROCprefix(hm%,"homerton",256)
PROCsync
PROCprefix(ho%,"oblique",256)
PROCsync
PROCprefix(hm%,"short",8)
PROCsync
PROCprefix(0,"handle0",256)
PROCsync
PROCprefix(250,"handle250",256)
PROCsync
PROCencfile(hm%,"homerton")
PROCsync
PROCencfile(hl%,"latin1")
PROCsync
PROCencfile(ho%,"oblique")
PROCsync
PROClookup(hm%,0,0,"homerton")
PROCsync
PROClookup(cm%,0,0,"corpus")
PROCsync
PROClookup(hm%,1,0,"flags1")
PROCsync
PROClookup(hm%,0,s%,"name")
PROCsync
PROClookup(0,0,0,"handle0")
PROCsync
PROClookup(250,0,0,"handle250")
PROCsync
REM --- Font_DecodeMenu (before Font_UnCacheFile: after it, 5.30 hangs in Font_ListFonts, 11/11/2026) ---
SYS "Font_ListFonts",,mm%,&80000,16384,md%,16384,0
PROCsync
FOR fi%=0 TO 3
FOR si%=-1 TO 1
PROCdecodei(fi%,si%)
NEXT
NEXT
PROCsync
SYS "XFont_UnCacheFile",,"Resources:$.Resources.Fonts.Homerton.Medium.IntMetric0",0 TO e%;v%
PROCsync
PROCerr("uncache 0",v%,0,0,0,0)
PROCsync
SYS "XFont_UnCacheFile",,"Resources:$.Resources.Fonts.Homerton.Medium.IntMetric0",1 TO e%;v%
PROCsync
PROCerr("uncache 1",v%,0,0,0,0)
PROCsync
SYS "XFont_StringWidth",,"Homerton",&7FFFFFFF,&7FFFFFFF,32,&7FFFFFFF TO ,,c%;v%
PROCsync
PROCerr("after uncache width",v%,c%,0,0,0)
PROCsync
REM --- Font_ReadFontMetrics ---
PROCmetrics(hm%,"homerton")
PROCsync
PROCmetrics(tm%,"trinity")
PROCsync
PROCmetrics(cm%,"corpus")
PROCsync
PROCmetrics(ho%,"oblique")
PROCsync
PROCmetrics(0,"handle0")
PROCsync
REM --- Font_Caret: no error, both kinds ---
SYS "XFont_Caret",7,40,&10,-100,-100 TO e%;v%
PROCsync
PROCerr("caret os",v%,0,0,0,0)
PROCsync
SYS "XFont_Caret",7,40,&30,-100,-100 TO e%;v%
PROCsync
PROCerr("caret double",v%,0,0,0,0)
PROCsync
SYS "XFont_Caret",7,40,0,-40000,-40000 TO e%;v%
PROCsync
PROCerr("caret mp",v%,0,0,0,0)
PROCsync
REM --- Font_MakeBitmap, the errors (12/11/2026): reserved bits, 1 bpp
REM with sub-pixels, a handle not open.  A real file needs a writable
REM font directory; ROM fonts give ResourceFS's error (see ReadMe).
PROCmakebitmap("reserved",hm%,&10)
PROCsync
PROCmakebitmap("1bpp subpixel",hm%,2)
PROCsync
PROCmakebitmap("no handle",200,1)
PROCsync
REM --- Font_SwitchOutputToBuffer with a rubout box and an underline,
REM and a background colour change part way (12/11/2026) ---
blk%!0=0:blk%!4=0:blk%!8=0:blk%!12=0
blk%!16=8000:blk%!20=16000:blk%!24=90000:blk%!28=32000
PROCbuffer("plain",CHR$19+CHR$255+CHR$255+CHR$255+CHR$0+CHR$0+CHR$0+CHR$14+"Hello",&122)
PROCsync
PROCbuffer("underline",CHR$19+CHR$255+CHR$255+CHR$255+CHR$0+CHR$0+CHR$0+CHR$14+CHR$25+CHR$(256-20)+CHR$12+"Hello",&122)
PROCsync
PROCbuffer("colour change",CHR$19+CHR$255+CHR$255+CHR$255+CHR$0+CHR$0+CHR$0+CHR$14+CHR$25+CHR$(256-20)+CHR$12+"He"+CHR$19+CHR$255+CHR$0+CHR$0+CHR$0+CHR$0+CHR$255+CHR$14+"llo",&122)
PROCsync
CLOSE#o%
END
DEF PROCsync
CLOSE#o%:o%=OPENUP(out$):PTR#o%=EXT#o%
ENDPROC
DEF PROCline(t$,v%,a%,b%,c%,d%)
BPUT#o%,t$+" "+STR$a%+" "+STR$b%+" "+STR$c%+" "+STR$d%
ENDPROC
DEF PROCerr(t$,v%,e%,a%,c%,d%)
IF v% AND 1 THEN BPUT#o%,t$+" E"+STR$~(!e%) ELSE PROCline(t$,0,e%,a%,c%,d%)
ENDPROC
DEF PROCbytes(t$,a%,n%)
LOCAL i%,r$
r$=t$
FOR i%=0 TO n%-1
r$=r$+" "+STR$(a%?i%)
NEXT
BPUT#o%,r$
ENDPROC
DEF PROCstrings(t$)
LOCAL h%,f%,a%,b1%,c%,d%,e%,v%,x%
FOR f%=0 TO 3
IF f%=0 THEN h%=hm%
IF f%=1 THEN h%=tm%
IF f%=2 THEN h%=cm%
IF f%=3 THEN h%=ho%
$s%=t$
SYS "Font_SetFont",h%
SYS "XFont_StringWidth",,s%,&7FFFFFFF,&7FFFFFFF,32,&7FFFFFFF TO ,a%,b1%,c%,d%,e%;v%
PROCerr(t$+" "+STR$f%+" width",v%,a%-s%,b1%,c%,d%)
w%=b1%
SYS "XFont_StringWidth",,s%,w% DIV 2,&7FFFFFFF,32,&7FFFFFFF TO ,a%,b1%,c%,d%,e%;v%
PROCerr(t$+" "+STR$f%+" half",v%,a%-s%,b1%,c%,d%)
SYS "XFont_StringWidth",,s%,w% DIV 2,&7FFFFFFF,-1,&7FFFFFFF TO ,a%,b1%,c%,d%,e%;v%
PROCerr(t$+" "+STR$f%+" half-1",v%,a%-s%,b1%,c%,d%)
SYS "XFont_StringBBox",,s% TO ,a%,b1%,c%,d%;v%
PROCerr(t$+" "+STR$f%+" bbox",v%,a%,b1%,c%,d%)
FOR x%=0 TO 4
SYS "XFont_FindCaret",,s%,w%*x% DIV 3-500,0 TO ,a%,b1%,c%,d%,e%;v%
PROCerr(t$+" "+STR$f%+" caret"+STR$x%,v%,a%-s%,b1%,c%,e%)
NEXT
SYS "XFont_FindCaretJ",,s%,w% DIV 2,0,3000,0 TO ,a%,b1%,c%,d%,e%;v%
PROCerr(t$+" "+STR$f%+" caretj",v%,a%-s%,b1%,c%,e%)
NEXT
ENDPROC
DEF PROCscan(h%,a%,f%,t$)
LOCAL e%,b1%,c%,d%,g%,v%
SYS "XFont_ScanString",h%,a%,f%,&7FFFFFFF,&7FFFFFFF,0,0,0 TO e%,b1%,,c%,d%,,,g%;v%
PROCerr("scan "+t$,v%,b1%-a%,c%,d%,g%)
SYS "XFont_ScanString",h%,a%,f%,30000,&7FFFFFFF,0,0,0 TO e%,b1%,,c%,d%,,,g%;v%
PROCerr("scan "+t$+" 30000",v%,b1%-a%,c%,d%,g%)
ENDPROC
DEF PROCscanb(h%,a%,f%,t$)
LOCAL e%,b1%,c%,d%,g%,v%
SYS "XFont_ScanString",h%,a%,f%,&7FFFFFFF,&7FFFFFFF,blk%,0,0 TO e%,b1%,,c%,d%,,,g%;v%
PROCerr("scan "+t$,v%,b1%-a%,c%,d%,g%)
IF (v% AND 1)=0 THEN PROCline("scan "+t$+" box",0,blk%!20,blk%!24,blk%!28,blk%!32)
ENDPROC
DEF PROCscanm(h%,a%,f%,t$)
LOCAL e%,b1%,c%,d%,g%,v%,i%
SYS "XFont_ScanString",h%,a%,f%,&7FFFFFFF,&7FFFFFFF,blk%,m%,0 TO e%,b1%,,c%,d%,,,g%;v%
PROCerr("scan "+t$,v%,b1%-a%,c%,d%,g%)
IF (v% AND 1)=0 THEN PROCline("scan "+t$+" box",0,blk%!20,blk%!24,blk%!28,blk%!32)
IF (v% AND 1)=0 THEN PROCline("scan "+t$+" matrix",0,m%!0,m%!4,m%!8,m%!12)
ENDPROC
DEF PROCfield(t$,c%)
LOCAL a%,d%
$s%=t$
SYS "Font_FindField",,s%,c% TO ,a%,d%
BPUT#o%,"field "+t$+" "+CHR$c%+" "+STR$(a%-s%)+" "+STR$d%
ENDPROC
DEF PROCapply(a$,b$)
LOCAL e%,v%,c%,d%
$s%=a$:$b%=b$
SYS "XFont_ApplyFields",s%,b%,0,1 TO ,,,c%;v%
SYS "XFont_ApplyFields",s%,b%,buf%,256 TO e%,,,d%;v%
IF v% AND 1 THEN BPUT#o%,"apply "+a$+" "+b$+" E"+STR$~(!e%) ELSE BPUT#o%,"apply "+a$+" + "+b$+" = "+FNs(buf%)+" count "+STR$c%+" left "+STR$d%+" r0 "+STR$(e%-b%)
ENDPROC
DEF PROCapplyn(a$,b$,n%)
LOCAL e%,v%,d%
$s%=a$:$b%=b$
SYS "XFont_ApplyFields",s%,b%,buf%,n% TO e%,,,d%;v%
IF v% AND 1 THEN BPUT#o%,"applyn "+a$+" E"+STR$~(!e%) ELSE BPUT#o%,"applyn "+FNs(buf%)+" "+STR$d%
ENDPROC
DEF PROCprefix(h%,t$,n%)
LOCAL e%,a%,d%,v%
SYS "XFont_ReadFontPrefix",h%,buf%,n% TO e%,a%,d%;v%
IF v% AND 1 THEN BPUT#o%,"prefix "+t$+" E"+STR$~(!e%) ELSE BPUT#o%,"prefix "+t$+" "+FNs(buf%)+" end "+STR$(a%-buf%)+" left "+STR$d%
ENDPROC
DEF PROCencfile(h%,t$)
LOCAL e%,a%,d%,v%
SYS "XFont_ReadEncodingFilename",h%,buf%,256 TO e%,a%,d%;v%
IF v% AND 1 THEN BPUT#o%,"encfile "+t$+" E"+STR$~(!e%) ELSE BPUT#o%,"encfile "+t$+" "+FNs(buf%)+" r0 "+STR$(e%-buf%)+" end "+STR$(a%-buf%)+" left "+STR$d%
ENDPROC
DEF PROClookup(h%,f%,n%,t$)
LOCAL e%,d%,v%
SYS "XFont_LookupFont",h%,n%,f% TO e%,,d%;v%
IF v% AND 1 THEN BPUT#o%,"lookup "+t$+" E"+STR$~(!e%) ELSE BPUT#o%,"lookup "+t$+" "+STR$~d%
ENDPROC
DEF PROCmetrics(h%,t$)
LOCAL e%,a%,b1%,c%,d%,g%,k%,v%,i%,r$
SYS "XFont_ReadFontMetrics",h%,0,0,0,0,0,0,0 TO e%,a%,b1%,c%,d%,g%,k%;v%
IF v% AND 1 THEN BPUT#o%,"metrics "+t$+" E"+STR$~(!e%):ENDPROC
BPUT#o%,"metrics "+t$+" sizes "+STR$~e%+" "+STR$a%+" "+STR$b1%+" "+STR$c%+" "+STR$d%+" "+STR$g%+" "+STR$k%
IF t$="oblique" THEN ENDPROC
REM 5.30 hangs in this call on Homerton.Medium.Oblique (08/11/2026)
SYS "XFont_ReadFontMetrics",h%,buf%,buf%+4096,0,0,0,0,0 TO e%;v%
IF v% AND 1 THEN BPUT#o%,"metrics "+t$+" E"+STR$~(!e%):ENDPROC
r$="metrics "+t$+" A"
FOR i%=0 TO 3:r$=r$+" "+STR$(buf%!(65*16+i%*4)):NEXT
r$=r$+" g"
FOR i%=0 TO 3:r$=r$+" "+STR$(buf%!(103*16+i%*4)):NEXT
BPUT#o%,r$
r$="metrics "+t$+" x"
FOR i%=32 TO 40:r$=r$+" "+STR$(buf%!(4096+i%*4)):NEXT
BPUT#o%,r$
IF d%>0 THEN SYS "XFont_ReadFontMetrics",h%,0,0,0,buf%,0,0,0 TO e%;v%
IF d%>0 THEN r$="metrics "+t$+" misc":FOR i%=0 TO 13:r$=r$+" "+STR$(buf%!(i%*4)):NEXT:BPUT#o%,r$
REM 12/11/2026: the kern data, old form (R5) and new (R6)
IF g%>0 AND g%<=8192 THEN SYS "XFont_ReadFontMetrics",h%,0,0,0,0,buf%,0,0 TO e%;v%:PROCkerns(t$+" old",v%,e%,g%)
IF k%>0 AND k%<=8192 THEN SYS "XFont_ReadFontMetrics",h%,0,0,0,0,0,buf%,0 TO e%;v%:PROCkerns(t$+" new",v%,e%,k%)
ENDPROC
DEF PROCkerns(t$,v%,e%,n%)
LOCAL i%,r$,c%
IF v% AND 1 THEN BPUT#o%,"kerns "+t$+" E"+STR$~(!e%):ENDPROC
r$="kerns "+t$+" index"
FOR i%=0 TO 8:r$=r$+" "+STR$(buf%!(i%*4)):NEXT
r$=r$+" end "+STR$(buf%!1024)+" flags "+STR$~(buf%!1028)+" "+STR$(buf%!1032)+" "+STR$(buf%!1036)
BPUT#o%,r$
r$="kerns "+t$+" data"
FOR i%=1040 TO 1040+11*4 STEP 4:r$=r$+" "+STR$~(buf%!i%):NEXT
BPUT#o%,r$
c%=0:FOR i%=0 TO n%-4 STEP 4:c%=(c%*3+buf%!i%) AND &FFFFFF:NEXT
BPUT#o%,"kerns "+t$+" sum "+STR$~c%
ENDPROC
DEF PROCmakebitmap(t$,r1%,f%)
LOCAL e%,v%
SYS "XFont_MakeBitmap",,r1%,192,192,90,90,f% TO e%;v%
PROCerr("makebitmap "+t$,v%,0,0,0,0)
ENDPROC
DEF PROCbuffer(t$,a$,f%)
LOCAL e%,v%,a%,p%,n%,r$
REM count, then the objects
SYS "XFont_SwitchOutputToBuffer",1,8 TO e%;v%
IF v% AND 1 THEN BPUT#o%,"buffer "+t$+" E"+STR$~(!e%):ENDPROC
$s%=a$
SYS "XFont_Paint",hm%,s%,f%,10000,20000,blk%,0,0 TO e%;v%
SYS "XFont_SwitchOutputToBuffer",0,0 TO ,a%
IF v% AND 1 THEN BPUT#o%,"buffer "+t$+" count E"+STR$~(!e%):ENDPROC
BPUT#o%,"buffer "+t$+" count "+STR$(a%-8)
!mm%=0:mm%!4=16000
SYS "XFont_SwitchOutputToBuffer",0,mm% TO e%;v%
SYS "XFont_Paint",hm%,s%,f%,10000,20000,blk%,0,0 TO e%;v%
SYS "XFont_SwitchOutputToBuffer",0,0 TO ,a%
IF v% AND 1 THEN BPUT#o%,"buffer "+t$+" E"+STR$~(!e%):ENDPROC
BPUT#o%,"buffer "+t$+" used "+STR$(a%-mm%)+" left "+STR$(a%!4)
p%=mm%:n%=0
IF p%>=a% THEN ENDPROC
REPEAT
r$="buffer "+t$+" obj "+STR$n%+" type "+STR$(!p%)+" size "+STR$(p%!4)
r$=r$+" box "+STR$(p%!8)+" "+STR$(p%!12)+" "+STR$(p%!16)+" "+STR$(p%!20)+" fill "+STR$~(p%!24)
BPUT#o%,r$
IF p%!4<=0 THEN p%=a% ELSE p%+=p%!4
n%+=1
UNTIL p%>=a% OR n%>=40
ENDPROC
DEF PROCdecodei(a1%,a2%)
LOCAL e%,d%,v%,a%
sel%!0=a1%:sel%!4=a2%:sel%!8=-1
SYS "XFont_DecodeMenu",0,mm%,sel%,0,0 TO e%,,a%,,d%;v%
IF v% AND 1 THEN BPUT#o%,"decode "+STR$a1%+" "+STR$a2%+" E"+STR$~(!e%):ENDPROC
SYS "XFont_DecodeMenu",0,mm%,sel%,buf%,256 TO e%,,a%;v%
IF v% AND 1 THEN BPUT#o%,"decode "+STR$a1%+" "+STR$a2%+" E"+STR$~(!e%):ENDPROC
BPUT#o%,"decode "+STR$a1%+" "+STR$a2%+" "+FNs(buf%)+" size "+STR$d%+" used "+STR$((a%-sel%) DIV 4)
PROCsync
ENDPROC
DEF PROCdecode(fam$,sub$)
LOCAL e%,d%,v%,f%,a%,sm%
f%=FNfind(mm%,fam$)
IF f%<0 THEN BPUT#o%,"decode "+fam$+" no family":ENDPROC
sel%!0=f%:sel%!4=-1:sel%!8=-1
IF sub$<>"" THEN sm%=(mm%+28+24*f%)!4:sel%!4=FNfind(sm%,sub$)
SYS "XFont_DecodeMenu",0,mm%,sel%,0,0 TO e%,,a%,,d%;v%
IF v% AND 1 THEN BPUT#o%,"decode "+fam$+" "+sub$+" E"+STR$~(!e%):ENDPROC
SYS "XFont_DecodeMenu",0,mm%,sel%,buf%,256 TO e%,,a%;v%
IF v% AND 1 THEN BPUT#o%,"decode "+fam$+" "+sub$+" E"+STR$~(!e%):ENDPROC
BPUT#o%,"decode "+fam$+" "+sub$+" "+FNs(buf%)+" size "+STR$d%+" used "+STR$((a%-sel%) DIV 4)
ENDPROC
DEF FNfind(mn%,t$)
LOCAL i%,it%,f%,q%
f%=-1
i%=0
REPEAT
it%=mn%+28+24*i%
q%=it%!12
IF (it%!8 AND &100)=0 THEN q%=md%
IF q%>=md% AND q%<md%+16384 THEN IF FNtext(it%)=t$ THEN f%=i%
i%=i%+1
UNTIL (!it% AND &80)<>0 OR i%>40 OR f%>=0
=f%
DEF FNs(p%)
LOCAL r$
r$=""
REPEAT
IF ?p%>=32 THEN r$=r$+CHR$(?p%)
p%=p%+1
UNTIL ?(p%-1)<32 OR LEN(r$)>200
=r$
DEF FNtext(it%)
LOCAL p%,r$
IF (it%!8 AND &100) THEN p%=it%!12 ELSE p%=it%+12
r$=""
REPEAT
IF ?p%>=32 THEN r$=r$+CHR$(?p%)
p%=p%+1
UNTIL ?(p%-1)<32 OR LEN(r$)>40
=r$
DATA "OUTPUT"
DATA "Hello World","AVATAR Toyota WAVE","ffi fl Wolf","","",""
