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
# The security audit's measurement tools (Doc.Plans.Security, 2): never
# part of an image.
#
#   gmake    work/SecFault (a module that faults on request) and
#            work/SecProbe (a program that tries the machine-wide calls)

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../../Sources/Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all clean
.SECONDARY:

all: $(WORK)/SecFault,ffa $(WORK)/SecProbe,e1f

$(OBJ)/SecFaultHdr.s $(OBJ)/SecFaultHdr.h &: cmhg/SecFaultHdr VersionNum
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SecFaultHdr.s -d $(OBJ)/SecFaultHdr.h cmhg/SecFaultHdr

$(OBJ)/SecFaultHdr.o: $(OBJ)/SecFaultHdr.s
	$(AS) -o $@ $<

$(OBJ)/secfault.o: c/secfault $(OBJ)/SecFaultHdr.h
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/SecFault.elf: $(OBJ)/SecFaultHdr.o $(OBJ)/secfault.o $(TOOLS)/mk/module.ld
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJ)/SecFaultHdr.o \
	      $(OBJ)/secfault.o $(LIBRARIES) $(LIBGCC)

$(WORK)/SecFault,ffa: $(WORK)/SecFault.elf
	$(BIN)/modlink -o $@ $<

$(OBJ)/secprobe.o: c/secprobe
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/SecProbe,e1f: $(OBJ)/secprobe.o $(PROGRAM_LD)
	$(LD) $(PROGRAM_LDFLAGS) -T $(PROGRAM_LD) -u _start -o $(WORK)/SecProbe.elf $(OBJ)/secprobe.o \
	      $(LIBRARIES) $(LIBGCC)
	$(CROSS)strip -o $@ $(WORK)/SecProbe.elf

clean:
	rm -rf $(WORK)
