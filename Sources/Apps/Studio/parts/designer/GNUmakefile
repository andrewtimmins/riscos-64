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
# The Designer, !Studio's Templates editor (Doc.Plans.DevTools, 4 and
# 9.1): a part of !Studio, built into it by Sources.Apps.Studio's own
# makefile, which compiles c.tfile, c.model, c.export and c.designer with
# the SDK and takes h.designer as the interface.  This makefile is the
# part's own host tests.
#
#   gmake test     c.tfile, c.model and c.export built for the host and
#                  run against every Templates file in REFERENCE (5.30's
#                  HardDisc4) and, where the 32-bit tree is there, RISCOS;
#                  then c.designer compiled against test/stub, which
#                  proves only that it is C
#   gmake clean

# REFERENCE_DIR (Tools/mk/home.mk); the 32-bit tree (RISCOS32, default
# RiscOS beside this tree).
include ../../../../../Tools/mk/home.mk
REFERENCE ?= $(REFERENCE_DIR)/HardDisc4-5.30
RISCOS    ?= $(or $(RISCOS32),$(abspath $(R64_TREE)/..)/RiscOS)

# Real files the model test edits and undoes.
MODEL_FILES ?= "$(REFERENCE)/HardDisc4/Apps/!Squash/Templates,fec" \
               "$(REFERENCE)/HardDisc4/Apps/!Maestro/Templates,fec" \
               "$(REFERENCE)/HardDisc4/Apps/!Omni/Templates,fec"

WORK   := work
HOSTCC ?= cc
HOSTCFLAGS := -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/inc

.PHONY: test headers clean

headers:
	@mkdir -p $(WORK)/inc $(WORK)/test
	@for h in h/*; do ln -sf "$$(pwd)/$$h" "$(WORK)/inc/$$(basename $$h).h"; done

test: headers
	$(HOSTCC) $(HOSTCFLAGS) -x c c/tfile -x c test/tfiletest.c -o $(WORK)/test/tfiletest
	find $(REFERENCE) -iname '*,fec' -print0 | xargs -0 $(WORK)/test/tfiletest
	if [ -d $(RISCOS) ]; then \
	  find $(RISCOS) -iname '*,fec' -not -name '._*' -print0 | xargs -0 $(WORK)/test/tfiletest; \
	fi
	$(HOSTCC) $(HOSTCFLAGS) -x c c/tfile -x c c/model -x c c/export -x c test/modeltest.c \
	  -o $(WORK)/test/modeltest
	$(WORK)/test/modeltest $(MODEL_FILES)
	$(HOSTCC) -O2 -Wall -Wextra -Werror -fsyntax-only -Itest/stub -I$(WORK)/inc -x c c/designer
	@echo "designer: c.designer compiles (against test/stub; not run)"

clean:
	rm -rf work
