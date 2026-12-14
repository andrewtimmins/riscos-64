#!/bin/bash
# Host test for riscos-gtk-chooser (tappmenu): the module, built for the
# host, turns a GtkFileChooserDialog into the portal's Save and Open boxes.
# Needs Xvfb, dbus-run-session, python3-gi and the host's GTK 3 headers.
# Usage: run.sh (from anywhere); exit status 0 when every case passes.
set -u
here=$(cd "$(dirname "$0")" && pwd)
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
cc -shared -fPIC -O2 -Wall -o "$t/libriscos-gtk-chooser.so" "$here/../files/chooser.c" \
  $(pkg-config --cflags --libs gtk+-3.0) || exit 1
cc -O2 -Wall -o "$t/dialog" "$here/dialog.c" $(pkg-config --cflags --libs gtk+-3.0) || exit 1
fail=0
check() { # name expected-output-pattern expected-log-pattern mode answer
  local out
  out=$(ANSWER="$5" GTK_USE_PORTAL=1 GTK_MODULES="$t/libriscos-gtk-chooser.so" T="$t" \
    timeout 30 xvfb-run -a dbus-run-session -- bash -c '
      python3 "'"$here"'/portal.py" "$T/log" & p=$!
      for i in $(seq 50); do grep -q ready "$T/log" 2>/dev/null && break; sleep 0.1; done
      "$T/dialog" '"$4"'; kill $p' 2>/dev/null | grep '^response=')
  if [[ "$out" =~ $2 ]] && grep -Eq "$3" "$t/log"; then echo "PASS $1"
  else echo "FAIL $1: $out / $(cat "$t/log")"; fail=1; fi
}
check save-ok 'response=-3 file=/tmp/a b.txt mapped=0' '^SaveFile title=Save Document current_name=Untitled.txt' save '/tmp/a b.txt'
check open-ok 'response=-3 file=/tmp/x.txt mapped=0' '^OpenFile title=Open Document' open /tmp/x.txt
check resave 'response=-3 file=/tmp/new.txt mapped=0' '^SaveFile title=Save Document current_name= current_file=/tmp/old.txt' resave /tmp/new.txt
check save-cancel 'response=-6 file=\(none\) mapped=0' '^SaveFile' save ''
exit $fail
