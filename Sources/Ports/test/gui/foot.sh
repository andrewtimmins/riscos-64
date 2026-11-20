#!/bin/sh
# tgui: foot on the WaylandServer.  Its log is kept in RAM while it runs
# and copied to $T/foot.log when it ends.
. /ADFS/HardDisc/Scratch/tgui/env.sh
L=/dev/shm/tgui-foot.log
{ echo "start $(date)"; echo "WAYLAND_DISPLAY=$WAYLAND_DISPLAY XDG_RUNTIME_DIR=$XDG_RUNTIME_DIR"; } > $L
SH=/bin/sh; [ -x /usr/bin/bash ] && SH=/usr/bin/bash
cd $HOME 2>/dev/null || cd $T/home
# A pty has no foreground process group of its own here (TIOCGPGRP answers
# the console's), so an interactive shell is stopped by SIGTTIN/SIGTTOU as
# if in the background: the shell runs without job control (+m) with both
# signals ignored (inherited across exec), which lets its reads and
# tcsetattr through.
# bash is still stopped there (it looks for its controlling terminal, the
# console here); /bin/sh (Dash) without job control is not.  FOOT_SHELL
# picks another.
$(ram foot) -c $T/etc/foot.ini /bin/sh -c "trap '' TTOU TTIN TSTP; exec ${FOOT_SHELL:-/bin/sh +m -i}" >> $L 2>&1
echo "exit $? $(date)" >> $L
cp $L $T/foot.log
