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
# TryBoot, a disc module: *TryBoot <kernel file> (ReadMe).
#
#   gmake          build work/TryBoot
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module tidy
OBJECTS  := $(OBJ)/TryBootHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/TryBoot $(WORK)/TryBootRK $(WORK)/TryBoot5

# The same command for RK3399 machines (c.rk3399): U-Boot's boot.scr and
# PMUGRF_OS_REG1 rather than the Pi's firmware and partitions.  Title
# TryBoot as well; Images.RK3399 puts it in the ROM in place of this one.
ORK      := $(WORK)/ork

$(ORK)/TryBootHdr.s $(ORK)/TryBootHdr.h &: cmhg/TryBootRKHdr VersionNum | tools libraries
	@mkdir -p $(ORK)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(ORK)/TryBootHdr.s -d $(ORK)/TryBootHdr.h cmhg/TryBootRKHdr

$(ORK)/TryBootHdr.o: $(ORK)/TryBootHdr.s
	$(AS) -o $@ $<

$(ORK)/rk3399.o: c/rk3399 $(ORK)/TryBootHdr.h | libraries
	$(CC) $(PRIVILEGED_CFLAGS) -I$(ORK) -I$(KERNELLIB)/$(WORK)/inc -x c -c -o $@ $<

$(WORK)/TryBootRK.elf: $(ORK)/TryBootHdr.o $(ORK)/rk3399.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(ORK)/TryBootHdr.o \
	      $(ORK)/rk3399.o $(LIBRARIES) $(LIBGCC)

$(WORK)/TryBootRK: $(WORK)/TryBootRK.elf | tools
	$(BIN)/modlink -o $@ $<

# The same command for the Raspberry Pi 5 (c.pi5): the firmware's tryboot
# flag and config.txt's [tryboot] section.  Title TryBoot as well;
# Images.BCM2712 puts it in the ROM.
O5       := $(WORK)/o5

$(O5)/TryBootHdr.s $(O5)/TryBootHdr.h &: cmhg/TryBoot5Hdr VersionNum | tools libraries
	@mkdir -p $(O5)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(O5)/TryBootHdr.s -d $(O5)/TryBootHdr.h cmhg/TryBoot5Hdr

$(O5)/TryBootHdr.o: $(O5)/TryBootHdr.s
	$(AS) -o $@ $<

$(O5)/pi5.o: c/pi5 $(O5)/TryBootHdr.h | libraries
	$(CC) $(PRIVILEGED_CFLAGS) -I$(O5) -I$(KERNELLIB)/$(WORK)/inc -x c -c -o $@ $<

$(WORK)/TryBoot5.elf: $(O5)/TryBootHdr.o $(O5)/pi5.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(O5)/TryBootHdr.o \
	      $(O5)/pi5.o $(LIBRARIES) $(LIBGCC)

$(WORK)/TryBoot5: $(WORK)/TryBoot5.elf | tools
	$(BIN)/modlink -o $@ $<

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/TryBootHdr.s $(OBJ)/TryBootHdr.h &: cmhg/TryBootHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/TryBootHdr.s -d $(OBJ)/TryBootHdr.h cmhg/TryBootHdr

$(OBJ)/TryBootHdr.o: $(OBJ)/TryBootHdr.s
	$(AS) -o $@ $<

$(OBJ)/tidy.h: h/tidy
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/TryBootHdr.h $(OBJ)/tidy.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/TryBoot.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/TryBoot: $(WORK)/TryBoot.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
