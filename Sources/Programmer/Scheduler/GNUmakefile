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
# Scheduler: scheduled jobs (Doc.Plans.ScheduledJobs), in both ROMs.
#
#   gmake            build work/Scheduler
#   gmake test-host  c.when's rules and next runs on this computer (test.when)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module when
OBJECTS  := $(OBJ)/SchedulerHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE test-host
.SECONDARY:

all: $(WORK)/Scheduler

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/SchedulerHdr.s $(OBJ)/SchedulerHdr.h &: cmhg/SchedulerHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SchedulerHdr.s -d $(OBJ)/SchedulerHdr.h cmhg/SchedulerHdr

$(OBJ)/SchedulerHdr.o: $(OBJ)/SchedulerHdr.s
	$(AS) -o $@ $<

# The SWIs' numbers (h.scheduler), which Configure's page copies too, and
# the rules (h.when).
$(OBJ)/scheduler.h: h/scheduler
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/when.h: h/when
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/SchedulerHdr.h $(OBJ)/scheduler.h $(OBJ)/when.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/Scheduler.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Scheduler: $(WORK)/Scheduler.elf | tools
	$(BIN)/modlink -o $@ $<

HOSTCC ?= cc
test-host: $(WORK)/host/when
	$(WORK)/host/when

$(WORK)/host/when: c/when h/when test/when
	@mkdir -p $(WORK)/host/inc
	@ln -sf ../../../h/when $(WORK)/host/inc/when.h
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c c/when -x c test/when -o $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
