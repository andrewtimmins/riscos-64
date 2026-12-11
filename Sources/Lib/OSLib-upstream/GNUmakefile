# OSLib 7.00 for RiscOS-64: builds DefMod for the host, then OSLib's C headers
# and an AArch64 veneer library from OSLib's own SWI definitions.
#
# This directory is OSLib's, under OSLib's licence (GNU General Public
# Licence version 1 or later, with its linking exception: ReadMe,
# Doc.Licences.OldLibraries), not the Apache-2.0 the rest of the tree is.
#
#   gmake              work/include/oslib/*.h and work/liboslib.a
#   gmake test         no SWI of the tree is missing from OSLib's definitions
#                      (check.py); every header compiles (-Wall -Werror), liboslib.a
#                      links, and the layout of the blocks the system reads is checked
#   gmake clean
#
# What is where:
#   upstream/          OSLib 7.00, as released (SourceForge ro-oslib, 09/12/2012)
#   riscos64/          RiscOS-64's changes: patches to DefMod and Types.h, a new
#                      DefMod back end for AArch64 (aarch64.c), the list of
#                      types that are 32-bit words in a block (Wide64), and the
#                      three veneers OSLib writes by hand (veneers/exceptions.c)
#
# Needs: the host's cc, bison and patch; aarch64-elf-as and -gcc and -ar.

CROSS   ?= aarch64-elf-
CC      := $(CROSS)gcc
AR      := $(CROSS)ar
export OSLIB_AS ?= $(CROSS)as

UP      := $(abspath upstream)
RS      := $(abspath riscos64)
WORK    := $(abspath work)
INC     := $(WORK)/include/oslib
LIB     := $(WORK)/liboslib.a
DEFMOD  := $(WORK)/tools/DefMod2/defmod
WIDE    := $(RS)/Wide64
BYTEWIDE := $(UP)/Source/ByteWide

# The SWI definitions.  Core, Computer and User get veneers and headers;
# the Toolbox's get headers only (RiscOS-64 has no Toolbox modules yet).
VENEER_SWIS  := $(sort $(wildcard $(UP)/Source/Core/oslib/*.swi \
                  $(UP)/Source/Computer/oslib/*.swi $(UP)/Source/User/oslib/*.swi))
# RiscOS-64's own SWIs, which OSLib 7.00 has no definition for: made from the
# tree's SWI definitions by riscos64/tools/mkswi.py (so they cannot drift), and
# written by hand in riscos64/swi where the tree has none (Doc.SDK 16.6).
TREE         := $(abspath ../../..)
$(shell mkdir -p $(WORK)/swi && python3 -I $(RS)/tools/mkswi.py $(TREE) $(WORK)/swi >/dev/null)
OWN_SWIS     := $(sort $(wildcard $(WORK)/swi/*.swi $(RS)/swi/*.swi))
VENEER_SWIS  := $(VENEER_SWIS) $(OWN_SWIS)
HEADER_SWIS  := $(VENEER_SWIS) $(sort $(wildcard $(UP)/Source/Toolbox/oslib/*.swi))
lower = $(shell echo $(1) | tr A-Z a-z)
modname = $(basename $(notdir $(1)))

HEADERS := $(foreach s,$(HEADER_SWIS),$(INC)/$(call lower,$(call modname,$(s))).h)
STAMPS  := $(foreach s,$(VENEER_SWIS),$(WORK)/obj/$(call modname,$(s)).stamp)
# The hand-written headers: Types.h (patched), Macros.h and the 32-bit-handle
# synonym headers.
HAND := $(wildcard $(UP)/Source/Types/oslib/*.h $(UP)/Source/Macros/oslib/*.h)
HANDHDRS := $(foreach h,$(HAND),$(INC)/$(call lower,$(notdir $(h))))

.PHONY: all test clean
all: $(LIB) $(HEADERS) $(HANDHDRS)

# DefMod: OSLib's tool, built for this machine, with the AArch64 patches.
$(DEFMOD): $(wildcard $(RS)/DefMod2/*) $(RS)/patches/defmod.patch
	rm -rf $(WORK)/tools
	mkdir -p $(WORK)/tools
	cp -r $(UP)/Tools/DefMod2 $(UP)/Tools/support $(UP)/Tools/oslib $(WORK)/tools/
	cd $(WORK)/tools/DefMod2 && patch -s -p1 < $(RS)/patches/defmod.patch
	cp $(RS)/DefMod2/aarch64.c $(RS)/DefMod2/aarch64.h $(WORK)/tools/DefMod2/
	$(MAKE) -C $(WORK)/tools/DefMod2 \
	  CFLAGS="-g -std=gnu89 -w -fcommon -DUNIX -DEXECUTE_ON_UNIX -D__swi -include stdbool.h -include stdint.h"

# A header from its definition.
define HEADER_RULE
$(INC)/$(call lower,$(call modname,$(1))).h: $(1) $(DEFMOD) $(WIDE)
	@mkdir -p $(INC)
	$(DEFMOD) -aarch64 -wide $(WIDE) -h < $(1) > $$@.tmp && mv $$@.tmp $$@
endef
$(foreach s,$(HEADER_SWIS),$(eval $(call HEADER_RULE,$(s))))

# Its veneers: the X and plain forms of every SWI, one object each (so that a
# program links only what it calls).  DefMod writes a file in its current
# directory, so each module has one of its own.
define VENEER_RULE
$(WORK)/obj/$(call modname,$(1)).stamp: $(1) $(DEFMOD) $(WIDE) $(BYTEWIDE)
	rm -rf $(WORK)/obj/$(call modname,$(1))
	mkdir -p $(WORK)/obj/$(call modname,$(1))
	cd $(WORK)/obj/$(call modname,$(1)) && $(DEFMOD) -l -o . -asmtype gccaarch64 \
	  -wide $(WIDE) -byte_wide $(BYTEWIDE) -32bit < $(1) > /dev/null
	touch $$@
endef
$(foreach s,$(VENEER_SWIS),$(eval $(call VENEER_RULE,$(s))))

# The six veneers written by hand replace DefMod's for the same SWIs.
$(WORK)/exceptions.o: $(RS)/veneers/exceptions.c $(INC)/os.h $(INC)/osheap.h $(INC)/types.h $(HANDHDRS)
	$(CC) -O2 -Wall -fPIC -ffreestanding -fno-builtin -I$(WORK)/include -c -o $@ $<

HANDWRITTEN := xos_read_var_val_size os_read_var_val_size xos_change_dynamic_area_no_fail \
               os_change_dynamic_area_no_fail xosheap_resize_no_fail osheap_resize_no_fail

$(LIB): $(STAMPS) $(WORK)/exceptions.o
	@for n in $(HANDWRITTEN); do rm -f $(WORK)/obj/*/$$n.o; done
	rm -f $@
	find $(WORK)/obj -name '*.o' | sort > $(WORK)/objects.txt
	$(AR) rcs $@ $(WORK)/exceptions.o @$(WORK)/objects.txt
	@echo "liboslib.a: $$(wc -l < $(WORK)/objects.txt) veneers and the hand-written ones"

# Types.h is OSLib's, with RiscOS-64's os_ptr32 added.
$(INC)/types.h: $(UP)/Source/Types/oslib/Types.h $(RS)/patches/types.patch
	@mkdir -p $(INC)
	cp $< $@
	patch -s $@ < $(RS)/patches/types.patch
$(INC)/macros.h: $(UP)/Source/Macros/oslib/Macros.h
	@mkdir -p $(INC)
	cp $< $@
# The synonym headers are OSLib's Wimp32.h and the like: lower-cased as the
# generated headers include them.
define HAND_RULE
$(INC)/$(call lower,$(notdir $(1))): $(1)
	@mkdir -p $(INC)
	cp $(1) $$@
endef
$(foreach h,$(filter-out %/Types.h %/Macros.h,$(HAND)),$(eval $(call HAND_RULE,$(h))))

# The drift check first (riscos64/tools/check.py): every SWI in the kernel's
# table and the modules' cmhg headers has an OSLib definition or is named in
# riscos64/swi/UNDEFINED; then RiscOS-64's tests of the headers and library.
test: all
	python3 -I $(RS)/tools/check.py $(TREE) $(WORK)
	$(MAKE) -C ../OSLib test

clean:
	rm -rf $(WORK)
