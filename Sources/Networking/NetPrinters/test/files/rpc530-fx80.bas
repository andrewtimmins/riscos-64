1 REM As rpc530-lj4.bas for the Epson FX-80 (PDumperDM, mode 0, 60x72 dpi,
2 REM A4 (Generic DP)); setdrv2 is the PDHOST_SETDRIVER dump of that job.
3 REM Output has the same ESC/P framing and extent (422 x 722 dots) as ours.
10 REM RISC OS 5.30's PDriverDP and PDumperLJ given the configuration
20 REM NetPrinters' c.pdumper gives the PDumper (pdhost PDHOST_SETDRIVER),
30 REM printing the shapes of NetPrinters test files.shapes.ps
40 ON ERROR PRINT "Error: ";REPORT$;" at line ";ERL:END
50 OSCLI "RMEnsure PDriver 0 RMLoad HostFS:$.Printing.!Printers.Modules.PDriver"
60 OSCLI "RMEnsure PDriverDP 0 RMLoad HostFS:$.Printing.!Printers.Modules.PDriverDP"
70 OSCLI "RMEnsure PDumperSupport 0 RMLoad HostFS:$.Printing.!Printers.Modules.PDumperSpt"
80 OSCLI "RMEnsure PDumperDM 0 RMLoad HostFS:$.Printing.!Printers.PDumpers.PDumperDM"
90 f%=OPENIN "HostFS:$.Scratch.tpo.setdrv2"
100 num%=VAL GET$#f%:flags%=VAL GET$#f%:pal$=GET$#f%:cmd$=GET$#f%
110 DIM blk% 256:FOR i%=0 TO 255:blk%?i%=VAL GET$#f%:NEXT:CLOSE#f%
120 PRINT "PDumper ";num%;" flags &";~flags%
130 SYS "PDriver_SelectDriver",7
140 SYS "PDriver_SetInfo",,60,72,0,"FX-80",60,72,0
150 SYS "PDriver_SetPageSize",,595350,841995,17293,56700,578057,819882
160 SYS "PDriver_SetDriver",,num%,0,"HostFS:$.Printing.!Printers.Palettes.0",blk%,flags%
170 out%=OPENOUT "HostFS:$.Scratch.tpo.fx80_530"
180 SYS "PDriver_SelectJob",out%,"tpo" TO old%
190 DIM r% 16,m% 16,p% 8,b% 16
200 !r%=0:r%!4=0:r%!8=1489:r%!12=2105
210 !m%=&10000:m%!4=0:m%!8=0:m%!12=&10000
220 !p%=0:p%!4=0
230 SYS "PDriver_GiveRectangle",1,r%,m%,p%,&FFFFFF00
240 SYS "PDriver_DrawPage",1,b%,0,0 TO more%,,id%
250 IF more%=0 THEN 320
255 SYS "ColourTrans_SetGCOL",&FFFFFF00,,,0,0:RECTANGLE FILL 0,0,1489,2105
260 SYS "ColourTrans_SetGCOL",&FF000000,,,0,0:RECTANGLE FILL 180,1000,500,500
270 SYS "ColourTrans_SetGCOL",&0000FF00,,,0,0:RECTANGLE FILL 750,1000,500,500
280 SYS "ColourTrans_SetGCOL",&00990000,,,0,0:CIRCLE FILL 750,625,250
290 SYS "ColourTrans_SetGCOL",&00000000,,,0,0:RECTANGLE FILL 180,245,1127,10
300 SYS "PDriver_GetRectangle",,b% TO more%,,id%
310 GOTO 250
320 SYS "PDriver_EndJob",out%
330 CLOSE#out%
340 SYS "PDriver_SelectJob",old%
350 PRINT "Printed ";EXT#(OPENIN "HostFS:$.Scratch.tpo.fx80_530");" bytes"
