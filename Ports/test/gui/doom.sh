#!/bin/sh
# tgui: Chocolate Doom (Freedoom: Phase 1) on SDL2 on the WaylandServer.
# The WAD, its configuration and the log are kept in RAM (/dev/shm): read
# in place from the card, with thousands of small reads, it took minutes.
# The log is copied to $T/doom.log when it ends.
. /ADFS/HardDisc/Scratch/tgui/env.sh
export SDL_VIDEODRIVER=wayland SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy
D=/dev/shm/tgui-doom; [ -d $D ] || mkdir $D   # not -p: mkdir -p stops at /dev (EPERM, fixed in CLib 20/11)
{ echo "start $(date)"; echo "WAYLAND_DISPLAY=$WAYLAND_DISPLAY"; } > $D/log
[ -s $D/freedoom1.wad ] || cp $T/usr/share/games/doom/freedoom1.wad $D/freedoom1.wad
echo "wad in RAM $(date)" >> $D/log
cd $D
${DOOM:-$(ram chocolate-doom)} -iwad $D/freedoom1.wad -window -geometry 640x400 -nosound -nomusic \
  -config $D/default.cfg -extraconfig $D/chocolate-doom.cfg >> $D/log 2>&1
echo "exit $? $(date)" >> $D/log
cp $D/log $T/doom.log
