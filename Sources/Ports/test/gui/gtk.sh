#!/bin/sh
# tgui: a GTK 3 program on the WaylandServer (gtk3-hello unless
# named: sh gtk.sh <program>).  Log in RAM, copied to $T/gtk.log at the end.
. /ADFS/HardDisc/Scratch/tgui/env.sh
[ -s $H/gschemas.compiled ] || cp $T/usr/share/glib-2.0/schemas/gschemas.compiled $H/gschemas.compiled
export GDK_BACKEND=wayland GSETTINGS_BACKEND=memory GSETTINGS_SCHEMA_DIR=$H
export GTK_A11Y=none NO_AT_BRIDGE=1 GTK_USE_PORTAL=0 GIO_USE_VFS=local
# No D-Bus session bus here: say so, so GApplication does not try to start one.
export DBUS_SESSION_BUS_ADDRESS=disabled:
# XKB data (xkeyboard-config, a subset staged here): GDK compiles a default
# keymap from rules evdev before the server's arrives.
export XKB_CONFIG_ROOT=$T/usr/share/xkb
L=/dev/shm/tgui-gtk.log
P=${1:-gtk3-hello}; [ $# -gt 0 ] && shift
{ echo "start $P $(date)"; echo "WAYLAND_DISPLAY=$WAYLAND_DISPLAY"; } > $L
cd $T/home
[ -n "$TGUI_DEBUG" ] && export WAYLAND_DEBUG=client G_MESSAGES_DEBUG=all
# TGUI_TIME=1: the time to the first frame, from the protocol log (the
# first buffer attached to a surface), as "first frame after <n> s".
if [ -n "$TGUI_TIME" ]; then
  export WAYLAND_DEBUG=client; s0=$(date +%s)
  $(ram $P) "$@" >> $L 2>&1 &
  pid=$!
  while kill -0 $pid 2>/dev/null && ! grep -q 'wl_surface#[0-9]*\.attach(wl_buffer' $L; do sleep 1; done
  echo "first frame after $(( $(date +%s) - s0 )) s" > $T/$P.time; cp $T/$P.time /dev/shm/tgui-$P.time
  unset WAYLAND_DEBUG
  wait $pid
else
  $(ram $P) "$@" >> $L 2>&1
fi
echo "exit $? $(date)" >> $L
cp $L $T/gtk.log
