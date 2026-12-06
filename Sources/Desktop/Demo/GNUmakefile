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
# WimpDemo: its programs, built on CLib (Tools.mk.sdk/mk; Doc.Plans.SDK,
# 6), carried as files by a module of its own, on KernelLib
# (Tools.mk.resources/mk), as the Filer is.
#
#   gmake          build work/WimpDemo (the module) and work/DemoTask
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/WimpDemo

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/DemoHdr.s $(OBJ)/DemoHdr.h &: cmhg/DemoHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/DemoHdr.s -d $(OBJ)/DemoHdr.h cmhg/DemoHdr

$(OBJ)/DemoHdr.o: $(OBJ)/DemoHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/DemoHdr.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The programs, on CLib (Tools.mk.sdk/mk).
$(OBJ)/sdk/%.o: c/% $(OBJ)/DemoHdr.h $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ) -I$(WORK)/inc -x c -c -o $@ $<

headers:
	$(call link_headers,$(WORK)/inc)

# The Filer itself: an ELF program at &8000, entered at the C library's
# _start.
$(WORK)/DemoTask: $(OBJ)/sdk/wimpdemo.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/wimpdemo.o

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/WimpDemo,e1f: $(WORK)/DemoTask
	$(CROSS)strip -o $@ $<

# The template file the template task loads, made here (mktemplates) so
# that what is in it is written down and not a binary nobody can read.
$(WORK)/Templates: mktemplates
	@mkdir -p $(WORK)
	@python3 mktemplates $@ > /dev/null

# The SMP showcase (*WimpDemo SMP): c.smpdemo, the window and the icon
# bar, and c.smpwork, the workload and its clocks.
$(WORK)/SMPTask: $(OBJ)/sdk/smpdemo.o $(OBJ)/sdk/smpwork.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/smpdemo.o $(OBJ)/sdk/smpwork.o

$(WORK)/SMPDemo,e1f: $(WORK)/SMPTask
	$(CROSS)strip -o $@ $<

# The surface demo (*WimpDemo Surface): c.surfdemo.
$(WORK)/SurfTask: $(OBJ)/sdk/surfdemo.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/surfdemo.o

$(WORK)/SurfDemo,e1f: $(WORK)/SurfTask
	$(CROSS)strip -o $@ $<

$(WORK)/TmplTask: $(OBJ)/sdk/tmpldemo.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/tmpldemo.o

$(WORK)/TmplDemo,e1f: $(WORK)/TmplTask
	$(CROSS)strip -o $@ $<

# !Example, an application as a user meets one: an icon on the icon bar,
# a window from its Templates, a menu with a Program info window on it,
# and Quit.  Its window templates and its icon sprite are made by
# mkexample so that both are written down and not binaries.
$(WORK)/ExampleTask: $(OBJ)/sdk/example.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/example.o

$(WORK)/Example,e1f: $(WORK)/ExampleTask
	$(CROSS)strip -o $@ $<

$(WORK)/ExTemplates $(WORK)/ExSprites,ff9 &: mkexample
	@mkdir -p $(WORK)
	@python3 mkexample $(WORK)/ExTemplates $(WORK)/ExSprites,ff9 > /dev/null

RES_NAME  := WimpDemo
RES_FILES :=
RES_EXTRA := $(WORK)/WimpDemo,e1f Resources.WimpDemo.WimpDemo \
             $(WORK)/TmplDemo,e1f Resources.WimpDemo.TmplDemo \
             $(WORK)/SMPDemo,e1f Resources.WimpDemo.SMPDemo \
             $(WORK)/SurfDemo,e1f Resources.WimpDemo.SurfDemo \
             $(WORK)/Templates Resources.WimpDemo.Templates
# !Example is no longer carried in the ROM (Andy, 12/11/2026: "can we not
# have these in rom/firmware but on the sd card instead"): it is built here
# and goes on the card as $.Apps.!Example (Images.BCM2837, the card image).
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES) $(WORK)/Example,e1f $(WORK)/ExSprites,ff9 $(WORK)/ExTemplates

$(WORK)/WimpDemo.elf: $(OBJ)/DemoHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                   $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/DemoHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/WimpDemo: $(WORK)/WimpDemo.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
