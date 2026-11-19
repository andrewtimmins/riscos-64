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
# WaylandServer (Doc.Plans.Wayland 5): the module, on KernelLib, carrying
# in its ResourceFS files the server program (c.server, c.keys, on CLib,
# libwayland and libffi: Sources.Lib.wayland and Sources.Lib.libffi,
# installed in the SDK first), the keymaps (Resources/Keymaps, xkbcomp's
# resolved output for evdev, pc105 and the layout), and the test clients:
# weston 14.0.1's simple-shm and simple-damage (test/weston: those files of
# the release, untouched, MIT; test/riscos64 what its meson would have
# made, and the one Linux header they use).
#
#   gmake          build work/WaylandServer, and the clients in work/
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
FFI       := ../../Lib/libffi
WAYLAND   := ../../Lib/wayland
SDKLIB    := $(SDK_DIR)/riscos64/lib

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools ports clean FORCE
.SECONDARY:

all: $(WORK)/WaylandServer

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

# libffi, then libwayland, into the SDK, every time (each is up to date
# quickly); the programs are relinked when either library changed.
$(SDKLIB)/libffi.a: FORCE $(SDK_LIBC)
	@$(MAKE) -s -C $(FFI) install > /dev/null

$(SDKLIB)/libwayland.a: FORCE $(SDKLIB)/libffi.a
	@$(MAKE) -s -C $(WAYLAND) install > /dev/null

ports: $(SDKLIB)/libwayland.a

$(OBJ)/WaylandHdr.s $(OBJ)/WaylandHdr.h &: cmhg/WaylandHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/WaylandHdr.s -d $(OBJ)/WaylandHdr.h cmhg/WaylandHdr

$(OBJ)/WaylandHdr.o: $(OBJ)/WaylandHdr.s
	$(AS) -o $@ $<

$(OBJ)/module.o: c/module $(OBJ)/WaylandHdr.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The server, on CLib.
SERVER_CFLAGS := $(SDK_CFLAGS) -I$(WORK)/inc -Wno-unused-parameter
headers:
	$(call link_headers,$(WORK)/inc)

$(OBJ)/sdk/%.o: c/% h/keys $(SDK_LIBC) | ports headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SERVER_CFLAGS) -x c -c -o $@ $<

# The gb keymap built in (s.keymap): the program needs no file to give one.
$(OBJ)/sdk/keymap.o: s/keymap Resources/Keymaps/gb
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_FLAGS) -x assembler -c -o $@ $<

SERVER_OBJS := $(OBJ)/sdk/server.o $(OBJ)/sdk/keys.o $(OBJ)/sdk/keymap.o
$(WORK)/ServerTask: $(SERVER_OBJS) $(SDKLIB)/libwayland.a $(SDKLIB)/libffi.a
	$(CC) $(SDK_LDFLAGS) -o $@ $(SERVER_OBJS) -lwayland -lffi

$(WORK)/Server,e1f: $(WORK)/ServerTask
	$(CROSS)strip -o $@ $<

# weston's simple clients, as upstream builds them, on CLib.
WESTON        := test/weston
CLIENT_CFLAGS := $(SDK_FLAGS) -MMD -MP -std=gnu11 -O2 -g -D_GNU_SOURCE -Wall \
                 -Wno-unused-parameter -Wno-missing-field-initializers \
                 -include test/riscos64/config.h -Itest/riscos64 -I$(WESTON) -I$(WESTON)/include
$(OBJ)/weston/%.o: $(WESTON)/%.c $(SDK_LIBC) | ports
	@mkdir -p $(dir $@)
	$(CC) $(CLIENT_CFLAGS) -c -o $@ $<

# Upstream asserts that it connected; with no server that is a SIGABRT and
# nothing said.  wl_display_connect is wrapped (test/riscos64/connect.c) to
# say so and exit, upstream's files left as they are.
CONNECT_WRAP := -Wl,--wrap=wl_display_connect
$(OBJ)/connect.o: test/riscos64/connect.c $(SDK_LIBC) | ports
	@mkdir -p $(OBJ)
	$(CC) $(CLIENT_CFLAGS) -c -o $@ $<

$(WORK)/simple-shm: $(OBJ)/weston/clients/simple-shm.o $(OBJ)/weston/shared/os-compatibility.o \
                    $(OBJ)/connect.o $(SDKLIB)/libwayland.a
	$(CC) $(SDK_LDFLAGS) $(CONNECT_WRAP) -o $@ $(filter %.o,$^) -lwayland -lffi

$(WORK)/simple-damage: $(OBJ)/weston/clients/simple-damage.o $(OBJ)/weston/shared/os-compatibility.o \
                       $(OBJ)/connect.o $(SDKLIB)/libwayland.a
	$(CC) $(SDK_LDFLAGS) $(CONNECT_WRAP) -o $@ $(filter %.o,$^) -lwayland -lffi -lm

# Our own test clients (test/clients), one file each, on CLib and libwayland.
OUR_CLIENTS   := wl-stress wl-test wl-clip
OWN_CFLAGS    := $(SDK_FLAGS) -MMD -MP -std=gnu11 -O2 -g -D_GNU_SOURCE -Wall -Wextra \
                 -Wno-unused-parameter -Wno-missing-field-initializers
$(OBJ)/clients/%.o: test/clients/%.c $(SDK_LIBC) | ports
	@mkdir -p $(dir $@)
	$(CC) $(OWN_CFLAGS) -c -o $@ $<

$(addprefix $(WORK)/,$(OUR_CLIENTS)): $(WORK)/%: $(OBJ)/clients/%.o $(SDKLIB)/libwayland.a
	$(CC) $(SDK_LDFLAGS) -o $@ $< -lwayland -lffi -lm

$(WORK)/%,e1f: $(WORK)/%
	$(CROSS)strip -o $@ $<

RES_NAME  := WaylandServer
RES_FILES :=
RES_EXTRA := $(WORK)/Server,e1f Resources.WaylandServer.Server \
             Resources/Keymaps/gb Resources.WaylandServer.Keymaps.gb \
             $(WORK)/simple-shm,e1f Resources.WaylandServer.Clients.simple-shm \
             $(WORK)/simple-damage,e1f Resources.WaylandServer.Clients.simple-damage \
             $(foreach c,$(OUR_CLIENTS),$(WORK)/$(c),e1f Resources.WaylandServer.Clients.$(c))
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/WaylandServer.elf: $(OBJ)/WaylandHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                           $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/WaylandHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/WaylandServer: $(WORK)/WaylandServer.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d $(OBJ)/weston/*/*.d $(OBJ)/clients/*.d)

clean:
	rm -rf $(WORK)

# The host test (test/host): the protocol code on Linux with a fake Wimp,
# under the sanitizers, with the test clients.
.PHONY: test
test:
	@$(MAKE) -s -f test/host/host.mk test
