REM FontSnap (tfonts0512, 05/12/2026): fonts painted into a 32 bpp
REM sprite at 90 dpi, black on white, anti-aliased, and the sprite saved,
REM so that two kernels can be compared pixel for pixel; and Font_ListFonts'
REM identifiers written to a text file.  DATA: the sprite file, the list
REM file, then the fonts, one a line with the size in points and whether
REM to kern (1) and the emoji string in UTF-8 (2), ended by "end".  A font that is not there gives its line as
REM "missing" and no pixels.
DIM s% 300,u% 300
READ out$,list$
SYS "Wimp_Initialise",310,&4B534154,"FontSnap" TO ,task%
w%=1400:h%=1100
size%=w%*h%*4+4096
SYS "OS_DynamicArea",0,-1,size%,-1,&80,size%,0,0,"FontSnap" TO ,da%,,area%
ON ERROR SYS "OS_DynamicArea",1,da%:SYS "Wimp_CloseDown",task%,&4B534154:END
!area%=size%:area%!8=16
SYS "OS_SpriteOp",256+9,area%
SYS "OS_SpriteOp",256+15,area%,"t",0,w%,h%,&301680B5
SYS "OS_SpriteOp",256+60,area%,"t",0 TO r0%,r1%,r2%,r3%
SYS "ColourTrans_SetGCOL",&FFFFFF00,,,&80,0
SYS "OS_WriteC",16
SYS "ColourTrans_SetFontColours",0,&FFFFFF00,&00000000,14
y%=h%*2-60
REPEAT
  READ f$,pt%,k%
  IF f$<>"end" THEN PROCline(f$,pt%,k%)
UNTIL f$="end"
SYS "OS_SpriteOp",r0%,r1%,r2%,r3%
SYS "OS_SpriteOp",256+12,area%,out$
o%=OPENOUT(list$)
c%=0
REPEAT
  SYS "Font_ListFonts",0,s%,c% OR (1<<16) OR (1<<18),300,0 TO ,,c%
  IF c%<>-1 THEN BPUT#o%,$s%
UNTIL c%=-1
CLOSE#o%
SYS "OS_DynamicArea",1,da%
SYS "Wimp_CloseDown",task%,&4B534154
END
DEF PROCline(f$,pt%,k%)
LOCAL h%,t$
t$="Hamburgefonstiv AVATAR Wave 0123 "+CHR$163+CHR$128+" fi"
IF (k% AND 2)<>0 THEN t$="Caf"+CHR$&C3+CHR$&A9+" "+CHR$&F0+CHR$&9F+CHR$&98+CHR$&80+" emoji "+CHR$&F0+CHR$&9F+CHR$&8E+CHR$&89+CHR$&E2+CHR$&9D+CHR$&A4+CHR$&F0+CHR$&9F+CHR$&91+CHR$&8D+" text"
SYS "XFont_FindFont",,f$,pt%*16,pt%*16,0,0 TO h%;flags%
IF (flags% AND 1)<>0 THEN ENDPROC
$u%=t$
SYS "Font_Paint",h%,u%,&310 OR ((k% AND 1)<<9),20,y%
SYS "Font_LoseFont",h%
y%=y%-pt%*4-16
ENDPROC
DATA ADFS::HardDisc.$.Scratch.tfonts.Snap,ADFS::HardDisc.$.Scratch.tfonts.List
DATA Homerton.Medium,12,0
DATA Homerton.Bold,12,0
DATA Homerton.Medium.Oblique,12,0
DATA Trinity.Medium,12,0
DATA Trinity.Bold.Italic,12,0
DATA Corpus.Medium,12,0
DATA Corpus.Bold,12,0
DATA Homerton.Medium,24,1
DATA Trinity.Medium,24,1
DATA Corpus.Medium,24,0
DATA Homerton.Medium\EUTF8,14,2
DATA Inter.Regular,12,0
DATA Inter.SemiBold,14,0
DATA Inter.Regular,24,1
DATA NotoSans.Regular,14,0
DATA DejaVuSans.Book,14,0
DATA DejaVuSans.Bold,24,1
DATA P052.Roman,24,1
DATA ArchivoSemiBold.Regular,24,1
DATA C059.Roman,24,1
DATA DejaVuSans.Book\EUTF8,24,2
DATA NotoColorEmoji.Regular\EUTF8,24,2
DATA end,0,0
