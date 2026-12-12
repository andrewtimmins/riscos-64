# StartOrder: the start-up modules, one per board (Doc.Interface.BootDevices
# 3): BCM2712Start (Raspberry Pi 5), BCM2837Start (Raspberry Pi 3),
# RK3399Start (Pinebook Pro) and VirtStart (QEMU's virt), each c.common
# and c.sim with its board's file; BCM2712Start has c.eeprom as well.
# "gmake test" runs the host tests (test/).

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

BOARDS   := BCM2712 BCM2837 RK3399 Virt
src_BCM2712 := common sim eeprom bcm2712
src_BCM2837 := common sim bcm2837
src_RK3399  := common sim rk3399
src_Virt    := common sim virt

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(foreach b,$(BOARDS),$(WORK)/$(b)Start)

define board
$(WORK)/o$(1)/StartHdr.s $(WORK)/o$(1)/StartHdr.h &: cmhg/$(1)StartHdr VersionNum | tools libraries
	@mkdir -p $(WORK)/o$(1)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(WORK)/o$(1)/StartHdr.s -d $(WORK)/o$(1)/StartHdr.h cmhg/$(1)StartHdr

$(WORK)/o$(1)/StartHdr.o: $(WORK)/o$(1)/StartHdr.s
	$(AS) -o $$@ $$<

$(WORK)/o$(1)/%.o: c/% h/startorder h/eeprom $(WORK)/o$(1)/StartHdr.h | libraries headers
	$(CC) $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(WORK)/o$(1) -I$(KERNELLIB)/$(WORK)/inc -x c -c -o $$@ $$<

$(WORK)/$(1)Start.elf: $(WORK)/o$(1)/StartHdr.o $(addprefix $(WORK)/o$(1)/,$(addsuffix .o,$(src_$(1)))) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $$@ $(WORK)/o$(1)/StartHdr.o \
	      $(addprefix $(WORK)/o$(1)/,$(addsuffix .o,$(src_$(1)))) $(LIBRARIES) $(LIBGCC)

$(WORK)/$(1)Start: $(WORK)/$(1)Start.elf | tools
	$(BIN)/modlink -o $$@ $$<
endef
$(foreach b,$(BOARDS),$(eval $(call board,$(b))))

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
