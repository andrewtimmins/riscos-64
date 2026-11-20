#!/bin/sh
# Mousepad (Xfce's text editor) on the WaylandServer, through gtk.sh, with
# GtkSourceView's language definitions and style schemes copied into the
# XDG data directory in RAM (env.sh's $H/share) once.  sh mousepad.sh
# [file]: a file to open (the ReadMe here if none).
. /ADFS/HardDisc/Scratch/tgui/env.sh
# Only the commoner languages: GtkSourceView reads every definition it is
# given at the first look, and copying all 150 from a busy card took
# eight minutes (MOUSEPAD_LANGS=all for every one).
G=$T/usr/share/gtksourceview-4
if [ ! -d $H/share/gtksourceview-4/language-specs ]; then
  [ -d $H/share/gtksourceview-4 ] || mkdir $H/share/gtksourceview-4
  mkdir $H/share/gtksourceview-4/language-specs
  cp -r $G/styles $H/share/gtksourceview-4/
  if [ "$MOUSEPAD_LANGS" = all ]; then cp $G/language-specs/* $H/share/gtksourceview-4/language-specs/
  else
    for l in def c chdr cpp cpphdr sh python3 python makefile xml html css js json markdown diff ini \
             changelog perl lua rust go java yaml toml meson cmake desktop; do
      [ -e $G/language-specs/$l.lang ] && cp $G/language-specs/$l.lang $H/share/gtksourceview-4/language-specs/
    done
    cp $G/language-specs/*.rng $H/share/gtksourceview-4/language-specs/ 2>/dev/null
  fi
fi
exec sh $T/gtk.sh mousepad "${1:-$T/home/hello.c}"
