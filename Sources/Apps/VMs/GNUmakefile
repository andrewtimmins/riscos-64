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
TW      := ../../Desktop/TaskWindow
# The Risc PC (h.rpc, h.rpcvm): its devices, and the Translator's interpreter built as its processor.
TRANS   := ../../Programmer/Translator
RPC_OBJ := $(OBJ)/rpc.o $(OBJ)/rpcmem.o $(OBJ)/iomd.o $(OBJ)/vidc20.o $(OBJ)/rpcps2.o $(OBJ)/rpcide.o $(OBJ)/rpcvm.o \
           $(OBJ)/armsys.o
VMM_OBJ := $(OBJ)/vmm.o $(OBJ)/vdev.o $(OBJ)/vnet.o $(OBJ)/vmdef.o $(OBJ)/qcow2.o $(OBJ)/vgpu.o $(OBJ)/v9p.o $(OBJ)/vshare.o \
           $(OBJ)/vdisc.o $(OBJ)/vmterm.o $(OBJ)/vt.o $(RPC_OBJ)
CFLAGS_VMS := -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-function -I$(WORK)/inc -I../../Lib/CLib/riscos64/h

.PHONY: all clean headers
.DEFAULT_GOAL := all

# zlib (CLib's port, static) for the Risc PC's downloads, which are zip archives (c.vmzip).
ZLIB := $(SDK_DIR)/riscos64/lib/libz.a
$(ZLIB): | $(SDK_LIBS)
	$(MAKE) -s -C ../../Lib/zlib install
.SECONDARY:

# The RiscOS-64 guest (Guests.RiscOS64, below).
VIRT_IMAGE := ../../../Images/Virt/work/Image
GUEST_RO   := $(if $(wildcard $(VIRT_IMAGE)),$(APP)/Guests/RiscOS64)

APP_OBJS := $(OBJ)/vms.o $(OBJ)/vmlayout.o $(OBJ)/vmkeys.o $(OBJ)/vmcat.o $(OBJ)/vmget.o $(OBJ)/rpcget.o \
            $(OBJ)/rpcdisc.o $(OBJ)/adfsimg.o $(OBJ)/vmzip.o $(OBJ)/plugin.o $(OBJ)/uikit.o $(OBJ)/uipage.o $(VMM_OBJ)
UI_HDRS  := $(WORK)/inc/plugin.h $(WORK)/inc/uipage.h $(WORK)/inc/vmpage.h $(WORK)/inc/vmkeys.h

all: $(WORK)/vmrun,e1f $(APP)/!RunImage,e1f $(APP)/vmrun,e1f $(APP)/Templates,fec $(APP)/Messages,fff \
     $(APP)/!Run,feb $(APP)/!Boot,feb $(APP)/!Help,fff $(APP)/!Sprites,ff9 $(APP)/Glyphs,ff9 $(APP)/Glyphs11,ff9 $(APP)/Catalogue,fff $(APP)/Guests/UEFI $(GUEST_RO)

headers:
	$(call link_headers,$(WORK)/inc)
	@ln -sf $(abspath $(CFG)/h/plugin) $(WORK)/inc/plugin.h
	@ln -sf $(abspath $(CFG)/h/uipage) $(WORK)/inc/uipage.h
	@ln -sf $(abspath $(TW)/h/vt) $(WORK)/inc/vt.h
	@ln -sf $(abspath $(TRANS)/h/arm) $(WORK)/inc/arm.h

$(OBJ)/%.o: c/% h/vmm h/vmint h/vmdef h/vmpage h/vmkeys h/vmcat h/vmget h/qcow2 h/vgpu h/v9p h/vmterm h/rpc h/rpcvm \
            h/adfsimg h/vmzip h/rpcdisc h/rpcget $(ZLIB) $(TRANS)/h/arm $(CFG)/h/uipage $(CFG)/h/plugin $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) $(CFLAGS_VMS) -DARM_SYSTEM -x c -c -o $@ $<

$(OBJ)/armsys.o: $(TRANS)/c/arm $(TRANS)/h/arm $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) $(CFLAGS_VMS) -O2 -DARM_SYSTEM -x c -c -o $@ $<

# TaskWindow's VT engine (xterm subset, 256 colours), for the console terminal (c.vmterm).
$(OBJ)/vt.o: $(TW)/c/vt $(TW)/h/vt $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

# Configure's plug-in protocol and the Network page's helpers, as !Printers takes them.
$(OBJ)/plugin.o: $(CFG)/c/plugin $(CFG)/h/plugin $(CFG)/h/uipage $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/uikit.o: $(CFG)/c/uikit $(CFG)/h/uipage $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/uipage.o: $(CFG)/c/uipage $(CFG)/h/uipage $(CFG)/h/plugin $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/VMs.elf: $(APP_OBJS) $(SDK_LIBS) $(ZLIB)
	$(CC) $(SDK_LDFLAGS) -o $@ $(APP_OBJS) $(ZLIB)

$(APP)/!RunImage,e1f: $(WORK)/VMs.elf
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<
$(APP)/vmrun,e1f: $(WORK)/vmrun,e1f
	@mkdir -p $(APP)
	cp $< $@
$(APP)/Templates,fec: mkres ../../../Tools/mk/wimpgrid.py
	@mkdir -p $(APP)
	python3 -I mkres $@
$(APP)/!Sprites,ff9: mksprite $(CFG)/mkicons
	@mkdir -p $(APP)
	python3 mksprite $@
$(APP)/Glyphs,ff9 $(APP)/Glyphs11,ff9 &: mkglyphs
	@mkdir -p $(APP)
	python3 -I mkglyphs $(APP)/Glyphs,ff9 $(APP)/Glyphs11,ff9
# The RiscOS-64 guest (the wizard's RiscOS-64 machines boot Guests.RiscOS64): Images.Virt's image, when it
# has been built (gmake in Images/Virt first; without it the wizard says the guest is missing).
$(APP)/Guests/RiscOS64: $(VIRT_IMAGE)
	@mkdir -p $(APP)/Guests
	cp $< $@

$(APP)/Guests/UEFI: Resources/Guests/UEFI Resources/Guests/UEFI-copyright Resources/Guests/UEFI-source
	@mkdir -p $(APP)/Guests
	cp Resources/Guests/UEFI Resources/Guests/UEFI-copyright Resources/Guests/UEFI-source $(APP)/Guests/
$(APP)/Catalogue,fff: Resources/Catalogue
	@mkdir -p $(APP)
	cp $< $@
$(APP)/Messages,fff: Messages
	@mkdir -p $(APP)
	cp $< $@
$(APP)/!Run,feb: !Run,feb
	@mkdir -p $(APP)
	cp '$<' '$@'
$(APP)/!Boot,feb: !Boot,feb
	@mkdir -p $(APP)
	cp '$<' '$@'
$(APP)/!Help,fff: !Help,fff
	@mkdir -p $(APP)
	cp '$<' '$@'

$(WORK)/vmrun: $(OBJ)/vmrun.o $(VMM_OBJ) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/vmrun.o $(VMM_OBJ)

$(WORK)/vmrun,e1f: $(WORK)/vmrun
	$(CROSS)strip -o $@ $<

clean:
	rm -rf work

# The Risc PC job on the board without the desktop (test/board/rpcgettest.c): gmake test-board.
.PHONY: test-board
test-board: $(WORK)/rpcgettest,e1f
$(WORK)/rpcgettest,e1f: test/board/rpcgettest.c $(OBJ)/rpcget.o $(OBJ)/rpcdisc.o $(OBJ)/adfsimg.o $(OBJ)/vmzip.o \
                        $(OBJ)/vmget.o $(OBJ)/vmcat.o $(VMM_OBJ) $(SDK_LIBS) $(ZLIB) | headers
	$(CC) $(SDK_CFLAGS) $(CFLAGS_VMS) -DARM_SYSTEM -o $(WORK)/rpcgettest $< $(OBJ)/rpcget.o $(OBJ)/rpcdisc.o \
	  $(OBJ)/adfsimg.o $(OBJ)/vmzip.o $(OBJ)/vmget.o $(OBJ)/vmcat.o $(VMM_OBJ) $(ZLIB)
	$(CROSS)strip -o $@ $(WORK)/rpcgettest
