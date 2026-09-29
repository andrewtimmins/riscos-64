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
# What every RiscOS-64 makefile needs, for the OS and for the host tools:
# the GNU make version, and the rule for RISC OS-style sources.  Included by
# aarch64.mk; the host tools' makefile includes it directly.

ifeq ($(filter 4.% 5.%,$(MAKE_VERSION)),)
  $(error GNU make 4 or later is needed; this is $(MAKE_VERSION).  On the Mac run gmake)
endif

# --- RISC OS-style sources ---------------------------------------------------
#
# Sources keep the RISC OS layout: c/name and h/name, with no extension.
# $(call link_headers,dir) links each h/name into dir as name.h, so that
# "#include "kernel.h"" resolves as it always has, and each h/d/name into
# dir/d as name.h, which is how POSIX's <sys/stat.h> and the rest are
# reached by the names ported software includes them by; $(call link_headers,dir,
# src) does the same for src/h.  Compile c/name with "-x c".

define link_headers
@mkdir -p $(1)
@for h in $(if $(2),$(2)/)h/*; do \
   if [ -d "$$h" ]; then \
     mkdir -p "$(1)/$$(basename $$h)"; \
     for i in "$$h"/*; do \
       ln -sf "$$(cd "$$(dirname "$$i")" && pwd)/$$(basename "$$i")" \
              "$(1)/$$(basename $$h)/$$(basename $$i).h"; \
     done; \
   else \
     ln -sf "$$(cd "$$(dirname "$$h")" && pwd)/$$(basename "$$h")" "$(1)/$$(basename $$h).h"; \
   fi; \
 done
endef
