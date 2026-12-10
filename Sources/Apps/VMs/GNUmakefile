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
# !VMs and vmrun (Doc.Plans.Hypervisor 9): the virtual machine monitor (c.vmm, c.vdev, c.vnet,
# c.vmdef) as a program of its own, vmrun (*VMStart, *VMList, *VMStop), and !VMs, the desktop app
# built as Configure's pages and !Printers are (c.plugin, c.uikit, c.uipage).
#
#   gmake          work/vmrun,e1f and work/!VMs
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK    := work
OBJ     := $(WORK)/o
APP     := $(WORK)/!VMs
CFG     := ../../SystemRes/DesktopBoot/Configure
VMM_OBJ := $(OBJ)/vmm.o $(OBJ)/vdev.o $(OBJ)/vnet.o $(OBJ)/vmdef.o
CFLAGS_VMS := -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-function -I$(WORK)/inc -I../../Lib/CLib/riscos64/h

.PHONY: all clean headers
.SECONDARY:

all: $(WORK)/vmrun,e1f

headers:
	$(call link_headers,$(WORK)/inc)

$(OBJ)/%.o: c/% h/vmm h/vmint h/vmdef $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) $(CFLAGS_VMS) -x c -c -o $@ $<

$(WORK)/vmrun: $(OBJ)/vmrun.o $(VMM_OBJ) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/vmrun.o $(VMM_OBJ)

$(WORK)/vmrun,e1f: $(WORK)/vmrun
	$(CROSS)strip -o $@ $<

clean:
	rm -rf work
