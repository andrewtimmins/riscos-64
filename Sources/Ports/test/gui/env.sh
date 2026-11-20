# tgui: the environment for the staged GUI programs (not installed in !Unix)
T=/ADFS/HardDisc/Scratch/tgui
# Fonts, their fontconfig cache and configuration in RAM (/dev/shm/tgui-fc),
# copied once: read from the card while it was busy, a GTK program's first
# font lookups took minutes.
F=/dev/shm/tgui-fc
if [ ! -s $F/fonts.conf ]; then
  [ -d $F ] || mkdir $F
  [ -d $F/fonts ] || mkdir $F/fonts
  [ -d $F/cache ] || mkdir $F/cache
  cp $T/usr/share/fonts/dejavu/*.ttf $F/fonts/
  sed -e "s#<dir>.*</dir>#<dir>$F/fonts</dir>#" -e "s#<cachedir>.*</cachedir>#<cachedir>$F/cache</cachedir>#" \
    $T/etc/fonts/fonts.conf > $F/fonts.conf.new && mv $F/fonts.conf.new $F/fonts.conf
fi
export FONTCONFIG_FILE=$F/fonts.conf
export HOME=${HOME:-$T/home}
[ -n "$XDG_RUNTIME_DIR" ] || XDG_RUNTIME_DIR=/dev/shm/run/$(id -u)
[ -d "$XDG_RUNTIME_DIR" ] || XDG_RUNTIME_DIR=/tmp
export XDG_RUNTIME_DIR
# The XDG places in RAM too (empty but for what is copied there): toolkits
# look in each for themes, icons and settings at start, and every look on
# the busy card cost seconds.
H=/dev/shm/tgui-home
for d in $H $H/config $H/data $H/cache $H/share $H/xdg; do [ -d $d ] || mkdir $d; done
export XDG_CONFIG_HOME=$H/config XDG_DATA_HOME=$H/data XDG_CACHE_HOME=$H/cache
export XDG_DATA_DIRS=$H/share XDG_CONFIG_DIRS=$H/xdg
if [ -z "$WAYLAND_DISPLAY" ]; then
  if [ -n "$XDG_RUNTIME_DIR" ] && [ -e "$XDG_RUNTIME_DIR/wayland-0" ]; then export WAYLAND_DISPLAY=wayland-0
  elif [ -e /dev/shm/run/$(id -u)/wayland-0 ]; then export XDG_RUNTIME_DIR=/dev/shm/run/$(id -u) WAYLAND_DISPLAY=wayland-0
  elif [ -e /dev/shm/wayland/wayland-0 ]; then export WAYLAND_DISPLAY=/dev/shm/wayland/wayland-0
  else for s in /dev/shm/run/*/wayland-0; do [ -e "$s" ] && export WAYLAND_DISPLAY=$s; done
  fi
fi
# ram <program>: the program copied into RAM (/dev/shm/tgui-bin) once and
# that copy's path printed.  Run from the card, a 16 MB static GTK program
# took minutes faulting its pages in while the card was busy.
ram() {
  [ -d /dev/shm/tgui-bin ] || mkdir /dev/shm/tgui-bin
  if [ ! -x /dev/shm/tgui-bin/$1 ] || [ $T/usr/bin/$1 -nt /dev/shm/tgui-bin/$1 ]; then
    cp $T/usr/bin/$1 /dev/shm/tgui-bin/$1.new && chmod 755 /dev/shm/tgui-bin/$1.new && mv /dev/shm/tgui-bin/$1.new /dev/shm/tgui-bin/$1
  fi
  if [ -x /dev/shm/tgui-bin/$1 ]; then echo /dev/shm/tgui-bin/$1; else echo $T/usr/bin/$1; fi
}
