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
# AArch64, the architecture library for RiscOS-64: the generic timer,
# CPU identification, barriers, and taking and reporting exceptions at EL1.
# The kernel and every HAL link it.  See ReadMe.
#
#   gmake          build work/libaarch64.a and the headers in work/inc
#   gmake clean

include ../../../Tools/mk/aarch64.mk

WORK     := work
INC      := $(WORK)/inc
OBJ      := $(WORK)/o

C_SOURCES := exception relocate
S_SOURCES := vectors page hyp
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .o,$(S_SOURCES) $(C_SOURCES)))

# Like KernelLib's RISC OS interface, this library calls nothing it does not
# define, except the hook each component provides.
ALLOWED_UNDEFINED := exception_handler

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(INC)

.PHONY: all headers clean
.SECONDARY:

all: $(WORK)/libaarch64.a

headers:
	$(call link_headers,$(INC))

$(OBJ)/%.o: c/% | headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.o: s/% | headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

$(WORK)/libaarch64.a: $(OBJECTS)
	@defined="$$($(NM) -g --defined-only $^ | awk 'NF == 3 {print $$3}' | tr '\n' ' ')"; \
	 for u in $$($(NM) -u $^ | awk 'NF == 2 {print $$2}' | sort -u); do \
	   case " $$defined $(ALLOWED_UNDEFINED) " in \
	     *" $$u "*) ;; \
	     *) echo "AArch64 calls $$u, which it does not define"; exit 1;; \
	   esac; \
	 done
	rm -f $@
	$(AR) rcs $@ $^

-include $(DEPENDENCIES)

clean:
	rm -rf $(WORK)
