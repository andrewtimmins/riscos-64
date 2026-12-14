#!/bin/sh
# manifest.sh OUT: run on a board (WimpTask Sh), the runtime's manifest:
# one line a file, "md5  path", for !Unix's lib and libexec and !UnixGUI
# (its launcher, helpers, libraries and data), less the AppStore's shared
# libraries (lib/aarch64-linux-gnu: each board's own installs), caches and
# backups (-prev, -old, ~old, ~new).  Tools.runtime.checkruntime compares
# it with the tree's reference (runtime.manifest).
OUT=${1:-/tmp/runtime.manifest}
cd / || exit 1
{
  echo "# runtime manifest $(uname -n) $(date)"
  find /usr/lib /usr/libexec /opt/unixgui -type f 2>/dev/null |
    grep -v '^/opt/unixgui/lib/aarch64-linux-gnu/\|^/opt/unixgui/cache/\|^/opt/unixgui/appstore/' |
    grep -v -- 'prev[0-9]*$\|-modes\.log$\|__pycache__\|\.pyc$\|-prev\|-old\|~old\|~new\|\.rdtree-modes\|-c[0-9][0-9]prev\|-tchrome-prev\|-ff$\|\.new$\|-twin$' |
    sort | while IFS= read -r f; do md5sum "$f"; done
} > "$OUT.part" && mv "$OUT.part" "$OUT"
