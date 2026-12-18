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
# The sweep's places: debcore beside it (..), the work directory
# (SWEEP_WORK, default $PORTS_CACHE/sweep) holding closures.json,
# analysis.json and the rest, debsyms/ (each .deb's ELF symbols, cached),
# and ours/ (host copies of !Unix.lib and !UnixGUI.lib: SWEEP_OURS).
import os, sys
MK = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
sys.path.insert(0, MK)
sys.path.insert(0, os.path.join(MK, "..", "..", "..", "Tools", "build"))
import r64home  # noqa: E402
W = os.environ.get("SWEEP_WORK") or os.path.join(r64home.ports_cache(), "sweep")
os.makedirs(W, exist_ok=True)
SYMS = os.path.join(W, "debsyms")
os.makedirs(SYMS, exist_ok=True)
OURS = os.environ.get("SWEEP_OURS") or os.path.join(W, "ours")
COMPAT = os.path.join(MK, "..", "AppStore", "compatibility")
os.chdir(W)
