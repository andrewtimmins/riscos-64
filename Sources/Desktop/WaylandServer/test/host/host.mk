# host.mk: the server's protocol code on Linux, under the address and
# undefined-behaviour sanitizers, with a fake Wimp (fakewimp.c) and real
# Wayland clients on a real socket.  From the WaylandServer directory:
#
#   gmake test        (the GNUmakefile's: gmake -f test/host/host.mk test)
#
# libwayland is the vendored 1.23.1 (Sources.Lib.wayland), built here for
# the host with the host's libffi.

HOST     := work/host
WL       := ../../Lib/wayland
CC_HOST  ?= gcc
SAN      := -fsanitize=address,undefined -fno-omit-frame-pointer
WL_FLAGS := -include $(WL)/riscos64/config.h -I$(WL)/riscos64 -I$(WL)/upstream/src -I$(WL)/riscos64/protocols \
            -I$(HOST)/inc -fno-pie -O1 -g -w $(shell pkg-config --cflags libffi)
FLAGS    := -fno-pie -std=gnu11 -O1 -g -Wall -Wno-unused-parameter -D_GNU_SOURCE $(SAN) \
            -Itest/host/include -I$(WL)/riscos64 -I$(WL)/upstream/src -I$(HOST)/inc

WL_COMMON := connection.c wayland-util.c wayland-os.c
WL_SERVER := $(addprefix $(HOST)/wl/,$(WL_COMMON:.c=.o) event-loop.o wayland-server.o wayland-shm.o)
WL_CLIENT := $(addprefix $(HOST)/wl/,$(WL_COMMON:.c=.o) wayland-client.o)
WL_PROTO  := $(addprefix $(HOST)/wl/,wayland-protocol.o xdg-shell-protocol.o \
               xdg-decoration-unstable-v1-protocol.o viewporter-protocol.o \
               fractional-scale-v1-protocol.o presentation-time-protocol.o \
               linux-dmabuf-v1-protocol.o server-decoration-protocol.o \
               riscos-scroll-v1-protocol.o riscos-menu-v1-protocol.o \
               wayland-drm-protocol.o)

.PHONY: test
.SECONDARY:

$(HOST)/inc/wayland-version.h: h/keys h/ext h/iconbar h/frames h/xwm h/appmenu h/portal h/dbus ../../Lib/KernelLib/h/latin1
	@mkdir -p $(HOST)/inc
	cp $(WL)/riscos64/wayland-version.h $@
	cp h/keys $(HOST)/inc/keys.h
	cp h/ext $(HOST)/inc/ext.h
	cp h/iconbar $(HOST)/inc/iconbar.h
	cp h/frames $(HOST)/inc/frames.h
	cp h/xwm $(HOST)/inc/xwm.h
	cp ../../Lib/KernelLib/h/latin1 $(HOST)/inc/latin1.h
	cp h/appmenu $(HOST)/inc/appmenu.h
	cp h/portal $(HOST)/inc/portal.h
	cp h/dbus $(HOST)/inc/dbus.h

# Upstream's sources include "../config.h": compiled from a copy beside one.
$(HOST)/wlsrc/src/%.c: $(WL)/upstream/src/%.c
	@mkdir -p $(HOST)/wlsrc/src
	cp $(WL)/riscos64/config.h $(HOST)/wlsrc/config.h
	cp $< $@

$(HOST)/wl/%.o: $(HOST)/wlsrc/src/%.c $(HOST)/inc/wayland-version.h
	@mkdir -p $(HOST)/wl
	$(CC_HOST) $(WL_FLAGS) -c -o $@ $<

$(HOST)/wl/%.o: $(WL)/riscos64/%.c
	@mkdir -p $(HOST)/wl
	$(CC_HOST) $(WL_FLAGS) -c -o $@ $<

$(HOST)/server.o: c/server ../../Lib/KernelLib/h/latin1 h/keys h/ext h/frames h/iconbar h/xwm $(HOST)/inc/wayland-version.h
	@mkdir -p $(HOST)
	$(CC_HOST) $(FLAGS) -x c -c -o $@ $<

$(HOST)/keys.o: c/keys h/keys $(HOST)/inc/wayland-version.h
	@mkdir -p $(HOST)
	$(CC_HOST) $(FLAGS) -x c -c -o $@ $<

$(HOST)/keymap.o: s/keymap Resources/Keymaps/gb
	@mkdir -p $(HOST)
	$(CC_HOST) -x assembler -c -o $@ $<

$(HOST)/ext.o: c/ext h/ext $(HOST)/inc/wayland-version.h
	@mkdir -p $(HOST)
	$(CC_HOST) $(FLAGS) -x c -c -o $@ $<

$(HOST)/iconbar.o: c/iconbar h/iconbar $(HOST)/inc/wayland-version.h
	@mkdir -p $(HOST)
	$(CC_HOST) $(FLAGS) -x c -c -o $@ $<

$(HOST)/frames.o: c/frames h/frames h/iconbar $(HOST)/inc/wayland-version.h
	@mkdir -p $(HOST)
	$(CC_HOST) $(FLAGS) -x c -c -o $@ $<

$(HOST)/latin1.o: ../../Lib/KernelLib/c/latin1 ../../Lib/KernelLib/h/latin1 $(HOST)/inc/wayland-version.h
	@mkdir -p $(HOST)
	$(CC_HOST) $(FLAGS) -x c -c -o $@ $<

$(HOST)/fakewimp.o: test/host/fakewimp.c h/xwm $(HOST)/inc/wayland-version.h
	@mkdir -p $(HOST)
	$(CC_HOST) $(FLAGS) -c -o $@ $<

# Without PIE: the server's RAM transfer buffer and window titles must be
# below 4 GB, as on RISC OS, for a message's 32-bit word to name them.
$(HOST)/server: $(HOST)/server.o $(HOST)/keys.o $(HOST)/keymap.o $(HOST)/ext.o $(HOST)/iconbar.o \
                $(HOST)/frames.o $(HOST)/latin1.o \
                $(HOST)/fakewimp.o \
                $(WL_SERVER) $(WL_PROTO)
	$(CC_HOST) $(SAN) -no-pie -o $@ $^ $(shell pkg-config --libs libffi) -lpthread

$(HOST)/%: test/clients/%.c test/clients/wl-common.h $(WL_CLIENT) $(WL_PROTO) \
           $(HOST)/inc/wayland-version.h
	$(CC_HOST) $(FLAGS) -no-pie -Itest/clients -o $@ $< $(WL_CLIENT) $(WL_PROTO) $(shell pkg-config --libs libffi) -lpthread

# Step 5's clients too (Doc.Plans.Wayland 12.9), but wl-dmabuf, which needs
# the GPU driver.
HOST_CLIENTS := $(HOST)/wl-stress $(HOST)/wl-test $(HOST)/wl-clip $(HOST)/wl-kdedeco $(HOST)/wl-framelate $(HOST)/wl-frames $(HOST)/wl-winframe $(HOST)/wl-csd $(HOST)/wl-edge \
                $(addprefix $(HOST)/,wl-viewport wl-fracscale wl-presentation wl-alpha)

# Under each alphabet (KernelLib h.latin1): Latin1, UTF8, and UTF8 with the
# RISC OS program a translated one, which reads and writes Latin-1.
test: $(HOST)/server $(HOST_CLIENTS)
	@WL_FAKE_ALPHABET=101 test/host/run $(HOST)
	@WL_FAKE_ALPHABET=111 test/host/run $(HOST)
	@WL_FAKE_ALPHABET=111 WL_FAKE_TRANSLATED=1 test/host/run $(HOST)
