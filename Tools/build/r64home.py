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
"""r64home: where the build keeps what is not in the tree, for Python
scripts (Tools/build/home.sh is the same rule for shell, Tools/mk/home.mk
for make; BUILDING.md, "Where things go").  A script loads it with

    sys.path.insert(0, os.path.join(TREE, "Tools", "build"))
    import r64home
"""
import os

_TREE = os.path.normpath(os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", ".."))


def home(tree=_TREE):
    """RISCOS64_HOME: set; else the tree's parent where it holds
    ports-cache, Reference or gccbuild (the original build machine); else
    $XDG_CACHE_HOME/riscos64 (~/.cache/riscos64)."""
    h = os.environ.get("RISCOS64_HOME")
    if h:
        return h
    parent = os.path.dirname(os.path.abspath(tree))
    if any(os.path.exists(os.path.join(parent, n)) for n in ("ports-cache", "Reference", "gccbuild")):
        return parent
    return os.path.join(os.environ.get("XDG_CACHE_HOME") or os.path.expanduser("~/.cache"), "riscos64")


def ports_cache(tree=_TREE):
    """PORTS_CACHE, or RISCOS64_HOME/ports-cache."""
    return os.environ.get("PORTS_CACHE") or os.path.join(home(tree), "ports-cache")


def reference(tree=_TREE):
    """REFERENCE_DIR, or RISCOS64_HOME/Reference (Tools/build/fetchref)."""
    return os.environ.get("REFERENCE_DIR") or os.path.join(home(tree), "Reference")
