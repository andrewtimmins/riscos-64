#!/bin/sh
# Mousepad (Xfce's text editor) on the WaylandServer, through gtk.sh, with
# GtkSourceView's language definitions and style schemes copied into the
# XDG data directory in RAM (env.sh's $H/share) once.  sh mousepad.sh
# [file]: a file to open (the ReadMe here if none).
. /ADFS/HardDisc/Scratch/tgui/env.sh
if [ ! -d $H/share/gtksourceview-4/language-specs ]; then
  [ -d $H/share/gtksourceview-4 ] || mkdir $H/share/gtksourceview-4
  cp -r $T/usr/share/gtksourceview-4/language-specs $T/usr/share/gtksourceview-4/styles $H/share/gtksourceview-4/
fi
exec sh $T/gtk.sh mousepad "${1:-$T/home/hello.c}"
