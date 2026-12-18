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
# home.sh: where the build keeps what is not in the tree (BUILDING.md,
# "Where things go").  Sourced by shell scripts; Tools/mk/home.mk is the
# same rule for makefiles and Tools/build/home.py for Python.
#
#   riscos64_home <tree>   prints RISCOS64_HOME:
#     $RISCOS64_HOME if it is set;
#     else the tree's parent, if it holds ports-cache, Reference or
#       gccbuild (the original build machine, /projects/riscos-64, keeps
#       them there);
#     else ${XDG_CACHE_HOME:-~/.cache}/riscos64.
#
# Under it: ports-cache (PORTS_CACHE: downloads for the ports), Reference
# (REFERENCE_DIR: RISC OS Open's HardDisc4 5.30, for the card), toolchain (the
# cross compiler that "./build toolchain" installs), gccbuild and SDK
# (compiler builds from source).

riscos64_home() {
  if [ -n "${RISCOS64_HOME:-}" ]; then
    printf '%s\n' "$RISCOS64_HOME"
    return
  fi
  _r64_parent=$(cd "$1/.." && pwd)
  if [ -e "$_r64_parent/ports-cache" ] || [ -e "$_r64_parent/Reference" ] || [ -e "$_r64_parent/gccbuild" ]; then
    printf '%s\n' "$_r64_parent"
  else
    printf '%s\n' "${XDG_CACHE_HOME:-$HOME/.cache}/riscos64"
  fi
}
