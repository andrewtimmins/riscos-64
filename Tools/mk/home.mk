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
# home.mk: RISCOS64_HOME, where the build keeps what is not in the tree
# (BUILDING.md, "Where things go"; Tools/build/home.sh is the same rule):
# $(RISCOS64_HOME) if set; else the tree's parent if it holds ports-cache,
# Reference or gccbuild (the original build machine); else
# $(XDG_CACHE_HOME)/riscos64 (~/.cache/riscos64).  And the paths under it
# that makefiles use, each of which may be set on its own:
#
#   PORTS_CACHE   the ports' downloads
#   REFERENCE_DIR RISC OS Open's HardDisc4 5.30 (Tools/build/fetchref)

R64_TREE := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))../..)

ifeq ($(RISCOS64_HOME),)
  RISCOS64_HOME := $(if $(wildcard $(abspath $(R64_TREE)/..)/ports-cache $(abspath $(R64_TREE)/..)/Reference \
                     $(abspath $(R64_TREE)/..)/gccbuild),$(abspath $(R64_TREE)/..),$(or \
                     $(XDG_CACHE_HOME),$(HOME)/.cache)/riscos64)
endif

PORTS_CACHE ?= $(RISCOS64_HOME)/ports-cache
REFERENCE_DIR ?= $(RISCOS64_HOME)/Reference
