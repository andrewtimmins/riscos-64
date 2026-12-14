#!/bin/sh
# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# migrate-apps.sh ROOT dry|apply [LOG]: $.AppsUnix and $.AppsWin become
# $.Apps.Linux and $.Apps.Windows on a card made before them (CardImage
# 2.4).  Run on the board by !Unix's sh (Tools.card.cardupdate migrate
# puts it there and runs it with WimpTask Sh); ROOT is the HardDisc as
# POSIX names it (/ADFS/HardDisc, /FatFS/HardDisc).  "dry" changes nothing
# and says what "apply" would do.  It is a one-off step, never run at boot.
#
#   1. each application in AppsUnix and AppsWin renamed into Apps/Linux and
#      Apps/Windows: a rename on one disc, nothing copied, no space needed.
#      An application whose name the new folder has already is left where
#      it is (CLASH).  Each moved application's own top two levels are
#      searched for the old names (NAMES): its !Run uses <Obey$Dir>, so it
#      runs wherever it is, but anything listed names the old folder.
#   2. the AppStore's installed lists moved out of !UnixGUI (which card
#      updates replace) into !Boot.Choices.Unix.var.lib.appstore, its
#      catalogue and cache there deleted (CardImage 2.6); then the records
#      that hold the old paths, rewritten: the AppStore's
#      installed lists (in !UnixGUI, in Choices.Unix.var.lib.appstore, in
#      each home's .local/share/appstore), and each home's Wine registry
#      (.wine/*.reg) and Wine's desktop entries (.local/share/applications);
#      each home's FileIndex index is deleted, so it is made again.
#      Configure's Wayland per-program settings are keyed by name, not path,
#      and need nothing.
#   3. for one release: on ADFS G the old names become symbolic links to
#      the new folders; on FatFS (no links) each old folder stays, holding
#      only a ReadMe that says where its applications went.  The next
#      release deletes them.
# The last line of the log is "END <moved> moved, <problems> problems".
R=${1:?usage: migrate-apps.sh ROOT dry|apply [LOG]}
MODE=${2:?usage: migrate-apps.sh ROOT dry|apply [LOG]}
LOG=${3:-}
case $MODE in dry|apply) ;; *) echo "migrate-apps: dry or apply, not $MODE" >&2; exit 2 ;; esac
[ -n "$LOG" ] && exec >"$LOG" 2>&1
say() { echo "$*"; }
moved=0; problems=0; clash_AppsUnix=0; clash_AppsWin=0
say "migrate-apps: $R, $MODE run, $(date '+%d/%m/%Y %H:%M')"
[ -d "$R/!Boot" ] || { say "ERROR $R has no !Boot: not a HardDisc"; say "END 0 moved, 1 problems"; exit 1; }

# --- 1. the applications ---------------------------------------------------
for pair in AppsUnix:Linux AppsWin:Windows; do
  old=${pair%%:*}; new=${pair#*:}
  src=$R/$old; dst=$R/Apps/$new
  if [ -L "$src" ]; then say "SKIP $old is a link already: migrated before"; continue; fi
  [ -d "$src" ] || { say "SKIP there is no $old"; continue; }
  if [ "$MODE" = apply ]; then
    mkdir -p "$dst" || { say "PROBLEM cannot make Apps/$new"; problems=$((problems + 1)); continue; }
  fi
  for a in "$src"/* "$src"/.appstore-new; do
    [ -e "$a" ] || continue
    leaf=${a##*/}
    case $leaf in ReadMe|ReadMe,fff) continue ;; .appstore-new)
      say "TIDY $old/$leaf (a half-made install)"
      [ "$MODE" = apply ] && rm -rf "$a"
      continue ;;
    esac
    if [ -e "$dst/$leaf" ]; then
      say "CLASH $old/$leaf: Apps/$new/$leaf is there already, so it is left in $old"
      eval "clash_$old=1"
      problems=$((problems + 1)); continue
    fi
    hits=$(find "$a" -maxdepth 2 -type f 2>/dev/null | while read -r f; do
             grep -lI -e AppsUnix -e AppsWin "$f" 2>/dev/null; done | head -5 | tr '\n' ' ')
    [ -n "$hits" ] && say "NAMES $old/$leaf names the old folder in: $hits"
    say "MOVE $old/$leaf to Apps/$new/$leaf"
    if [ "$MODE" = apply ]; then
      if mv "$a" "$dst/$leaf"; then moved=$((moved + 1))
      else say "PROBLEM $old/$leaf was not moved"; problems=$((problems + 1)); fi
    else
      moved=$((moved + 1))
    fi
  done
done

# --- 2. the records --------------------------------------------------------
# The AppStore's state out of !UnixGUI, which card updates replace, into
# !Boot.Choices.Unix.var.lib.appstore (/var/lib/appstore; CardImage 2.6):
# the installed lists move, the catalogue and cache (made again) go.
old_state="$R/!Boot/Resources/!UnixGUI/appstore"
new_state="$R/!Boot/Choices/Unix/var/lib/appstore"
if [ -d "$old_state" ]; then
  for f in installed.json installed; do
    [ -f "$old_state/$f" ] || continue
    if [ -f "$new_state/$f" ]; then
      say "CLASH !UnixGUI.appstore.$f: Choices.Unix.var.lib.appstore has one already, so it is left"
      problems=$((problems + 1)); continue
    fi
    say "STATE !UnixGUI.appstore.$f to Choices.Unix.var.lib.appstore"
    [ "$MODE" = apply ] && mkdir -p "$new_state" && mv "$old_state/$f" "$new_state/$f"
  done
  say "STATE !UnixGUI.appstore's catalogue and cache deleted (made again)"
  [ "$MODE" = apply ] && rm -rf "$old_state/cache" "$old_state/catalogue" "$old_state/work" "$old_state/winwork" &&
    rmdir "$old_state" 2>/dev/null
fi

rewrite() {   # rewrite <file>: the old folders' names made the new ones'
  f=$1
  grep -qI -e AppsUnix -e AppsWin "$f" 2>/dev/null || return 0
  say "RECORD $f"
  [ "$MODE" = apply ] || return 0
  # Windows names with the backslash doubled (.reg files) first, then single,
  # then POSIX and RISC OS names.
  if sed -e 's/\\\\AppsWin\\\\/\\\\Apps\\\\Windows\\\\/g' -e 's/\\AppsWin\\/\\Apps\\Windows\\/g' \
         -e 's#/AppsUnix#/Apps/Linux#g' -e 's#/AppsWin#/Apps/Windows#g' \
         -e 's/\.AppsUnix/.Apps.Linux/g' -e 's/\.AppsWin/.Apps.Windows/g' "$f" > "$f.migrate-new" &&
     mv "$f.migrate-new" "$f"; then :
  else
    say "PROBLEM $f was not rewritten"; problems=$((problems + 1)); rm -f "$f.migrate-new"
  fi
}
[ "$MODE" = dry ] && old_records="$old_state/installed.json $old_state/installed" || old_records=
for f in $old_records \
         "$R/!Boot/Choices/Unix/var/lib/appstore/installed.json" \
         "$R/!Boot/Choices/Unix/var/lib/appstore/installed"; do
  [ -f "$f" ] && rewrite "$f"
done
if [ -d "$R/Home" ]; then
  for h in "$R/Home"/*; do
    [ -d "$h" ] || continue
    for f in "$h/.local/share/appstore/installed.json" "$h/.local/share/appstore/installed" "$h/.wine"/*.reg; do
      [ -f "$f" ] && rewrite "$f"
    done
    if [ -d "$h/.local/share/applications" ]; then
      find "$h/.local/share/applications" -type f -name '*.desktop' 2>/dev/null | while read -r f; do
        rewrite "$f"
      done
    fi
    if [ -f "$h/.cache/FileIndex/Index" ]; then
      say "INDEX $h/.cache/FileIndex/Index deleted, to be made again"
      [ "$MODE" = apply ] && rm -f "$h/.cache/FileIndex/Index"
    fi
  done
fi

# --- 3. the old names, for one release --------------------------------------
for pair in AppsUnix:Linux AppsWin:Windows; do
  old=${pair%%:*}; new=${pair#*:}
  src=$R/$old
  [ -L "$src" ] && continue
  [ -d "$src" ] || continue
  if [ "$MODE" = dry ]; then
    eval "left=\$clash_$old"; [ "$left" = 1 ] && left="what clashed" || left=
  else
    left=$(ls -A "$src" 2>/dev/null | grep -v -e '^ReadMe$' -e '^ReadMe,fff$' | head -1)
  fi
  if [ -n "$left" ]; then
    say "KEEP $old: it still holds $left (see CLASH above), so it stays a folder"
    continue
  fi
  say "LINK $old to Apps/$new (a symbolic link on ADFS G; a folder with a ReadMe on FatFS)"
  [ "$MODE" = apply ] || continue
  rm -f "$src/ReadMe" "$src/ReadMe,fff"
  if rmdir "$src" && ln -s "Apps/$new" "$src" 2>/dev/null; then
    say "LINKED $old"
  else
    mkdir -p "$src"
    printf '%s\n' "$old has moved: its applications are in \$.Apps.$new now." \
      "This folder is kept for one release, so that anything that still looks" \
      "here finds this note; the next release deletes it." > "$src/ReadMe,fff"
    say "README $old (this filing system has no links)"
  fi
done
say "END $moved moved, $problems problems"
[ "$problems" -eq 0 ]
