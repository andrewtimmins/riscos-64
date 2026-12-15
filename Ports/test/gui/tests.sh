#!/bin/sh
# tgui: the CLib tests added on tgui and tgtk2 (output in tests.log)
T=/ADFS/HardDisc/Scratch/tgui
{ for t in t_fallocate t_ctty t_mkdirx t_dlself; do [ -x $T/usr/bin/$t ] || continue; $T/usr/bin/$t $T/home/$t.out; echo "$t rc $?"; cat $T/home/$t.out; done; echo done; } > $T/tests.log 2>&1
