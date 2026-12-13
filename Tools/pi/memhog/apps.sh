#!/bin/sh
# tswap's load test: Linux desktop programs started one after another,
# with /proc/meminfo after each, then memhog on top; whatever ends early
# shows in the counts of running programs.
D=/ADFS/HardDisc/Scratch/tswap
L=$D/apps.log
U=/ADFS/HardDisc/Apps/Linux
: > $L
mi() {
  echo "== $1 at $(date +%T)" >> $L
  grep -E '^(MemFree|MemAvailable|SwapTotal|SwapFree):' /proc/meminfo | tr -s ' ' | tr '\n' ' ' >> $L
  echo >> $L
  for p in /proc/[0-9]*; do cat $p/comm 2>/dev/null; done | sort | uniq -c | \
    grep -E 'soffice|gimp|Mini|WebKit|inkscape|abiword|thunder|memhog' | tr -s ' ' | tr '\n' ';' >> $L
  echo >> $L
}
mi start
UNIXGUI_LAUNCHED=1 sh /opt/unixgui/launch $U/!LibreOffice LibreOffice soffice --writer > /dev/null 2>&1 &
sleep 45; mi libreoffice
UNIXGUI_LAUNCHED=1 sh /opt/unixgui/launch $U/!GIMP GIMP gimp-3.0 > /dev/null 2>&1 &
sleep 45; mi gimp
UNIXGUI_LAUNCHED=1 sh /opt/unixgui/launch $U/!Web Web MiniBrowser > /dev/null 2>&1 &
sleep 35; mi web
UNIXGUI_LAUNCHED=1 sh /opt/unixgui/launch $U/!Inkscape Inkscape inkscape > /dev/null 2>&1 &
sleep 45; mi inkscape
UNIXGUI_LAUNCHED=1 sh /opt/unixgui/launch $U/!AbiWord AbiWord abiword > /dev/null 2>&1 &
sleep 25; mi abiword
$D/memhog ${1:-300} 50 >> $L 2>&1
echo "memhog exit $?" >> $L
mi end
echo "DONE" >> $L
