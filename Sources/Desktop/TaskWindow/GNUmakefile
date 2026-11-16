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
# TaskWindow: a command-line program running in a window on the desktop.
# A program (Tools.mk.program/ld) carried as a file by a module of its
# own (Tools.mk.resources/mk), which also gives the *TaskWindow command
# and the TaskWindow_TaskInfo SWI.
#
#   gmake          build work/TaskWindow (the module) and work/TaskWindowTask
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/TaskWindow

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/TaskWindowHdr.s $(OBJ)/TaskWindowHdr.h &: cmhg/TaskWindowHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/TaskWindowHdr.s -d $(OBJ)/TaskWindowHdr.h cmhg/TaskWindowHdr

$(OBJ)/TaskWindowHdr.o: $(OBJ)/TaskWindowHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/TaskWindowHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The task itself: an ELF program at &8000, entered at the C library's
# _start.  c.taskwin is the task and the command it runs; c.window is the
# window it opens when no editor gives it one.
TASK_OBJS := $(OBJ)/taskwin.o $(OBJ)/window.o

$(WORK)/TaskWindowTask: $(TASK_OBJS) $(PROGRAM_LD) $(LIBRARIES)
	$(LD) $(PROGRAM_LDFLAGS) -T $(PROGRAM_LD) -u _start -o $@ $(TASK_OBJS) \
	      $(LIBRARIES) $(LIBGCC)

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/TaskWindow,e1f: $(WORK)/TaskWindowTask
	$(CROSS)strip -o $@ $<

# The program is the only resource: this task builds its window itself
# rather than loading a template, because the 32-bit TaskWindow has no
# windows of its own at all (its window is !Edit's).
# The command line a window with no command of its own runs (c.cli): a
# program like the window's own, carried in the same place.
CLI_OBJS := $(OBJ)/cli.o

$(WORK)/CLITask: $(CLI_OBJS) $(PROGRAM_LD) $(LIBRARIES)
	$(LD) $(PROGRAM_LDFLAGS) -T $(PROGRAM_LD) -u _start -o $@ $(CLI_OBJS) \
	      $(LIBRARIES) $(LIBGCC)

$(WORK)/CLI,e1f: $(WORK)/CLITask
	$(CROSS)strip -o $@ $<

RES_NAME  := TaskWindow
RES_FILES :=
RES_EXTRA := $(WORK)/TaskWindow,e1f Resources.TaskWindow.TaskWindow \
             $(WORK)/CLI,e1f Resources.TaskWindow.CLI \
             Resources/UK/Messages Resources.TaskWindow.Messages
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/TaskWindow.elf: $(OBJ)/TaskWindowHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                   $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/TaskWindowHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/TaskWindow: $(WORK)/TaskWindow.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
