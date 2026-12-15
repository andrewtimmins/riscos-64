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
#
# wayland 1.23.1 (upstream/, as released 11/07/2024, MIT): libwayland's
# server and client libraries for native programs, on the SDK (Sources.
# Lib.CLib, port.mk) and libffi (Sources.Lib.libffi, installed in the SDK
# first).  The WaylandServer is built on the server library and our test
# clients on the client one (Doc.Plans.Wayland 5.3).
#
# riscos64/ holds what meson would have made: config.h, wayland-version.h,
# and the protocols' C files and headers, made once on the host by
# upstream's own wayland-scanner 1.23.1 (src/scanner.c, built with the
# host's cc and expat) from upstream's protocol/wayland.xml and, in
# riscos64/protocols, wayland-protocols 1.45's xdg-shell, viewporter,
# xdg-decoration-unstable-v1 and, for Doc.Plans.Wayland's step 5,
# fractional-scale-v1, presentation-time and linux-dmabuf-v1; and KDE's
# server-decoration (KDE's org_kde_kwin_server_decoration interface, which
# GTK 3 asks for before drawing its own title bar: Doc.Plans.Wayland 13),
# from our own description of that interface (07/12/2026: the same names,
# requests, events and values as plasma-wayland-protocols' LGPL file, our
# own text, Apache; the generated code is the same, comments apart:
# Tools.licence ReadMe); and our own riscos-scroll-v1
# and riscos-menu-v1 (Doc.Plans.Wayland 14: a toplevel's Wimp scroll bars
# scroll its main view; a popup menu's title); and Mesa 25.2.8's
# wayland-drm.xml (src/egl/wayland/wayland-drm; Copyright 2008-2011
# Kristian Hoegsberg and Intel, MIT-style, its notice in the generated
# files), by which Mesa's EGL finds the DRM device the server's GPU
# buffers come from (Doc.Plans.GPU, "DRM device for Mesa"); and, for
# Linux programs' menu bars as RISC OS menus (tappmenu, 14/12/2026), our
# own descriptions of KDE's org_kde_kwin_appmenu (Qt, Firefox) and of
# GTK's gtk_shell1 version 1 (set_dbus_properties), made as
# server-decoration's was:
#
#   wayland-scanner server-header|client-header|private-code <xml> <out>
#
# Nothing of upstream's is changed.
#
#   gmake          work/libwayland.a (server, client and the protocols)
#   gmake install  libwayland.a and the headers into the SDK

PORT         := wayland
PORT_SOURCES := $(addprefix upstream/src/,connection.c wayland-util.c wayland-os.c \
                event-loop.c wayland-server.c wayland-shm.c wayland-client.c) \
                $(addprefix riscos64/,wayland-protocol.c xdg-shell-protocol.c \
                viewporter-protocol.c xdg-decoration-unstable-v1-protocol.c \
                fractional-scale-v1-protocol.c presentation-time-protocol.c \
                linux-dmabuf-v1-protocol.c server-decoration-protocol.c \
                riscos-scroll-v1-protocol.c riscos-menu-v1-protocol.c \
                wayland-drm-protocol.c kde-appmenu-protocol.c gtk-shell-protocol.c)
PROTOCOL_HEADERS := wayland-server-protocol.h wayland-client-protocol.h \
                    $(foreach p,xdg-shell viewporter xdg-decoration-unstable-v1 \
                      fractional-scale-v1 presentation-time linux-dmabuf-v1 server-decoration \
                      riscos-scroll-v1 riscos-menu-v1 wayland-drm kde-appmenu gtk-shell,\
                      $(p)-server-protocol.h $(p)-client-protocol.h)
PORT_HEADERS := $(foreach h,wayland-server.h wayland-server-core.h wayland-client.h \
                  wayland-client-core.h wayland-util.h,upstream/src/$(h)=$(h)) \
                riscos64/wayland-version.h=wayland-version.h \
                $(foreach h,$(PROTOCOL_HEADERS),riscos64/$(h)=$(h))
# Upstream's sources include "../config.h" from src/; riscos64/protocols/..
# is riscos64, where ours is.  The rest have no include of it.
PORT_CFLAGS  := -include riscos64/config.h -Iriscos64/protocols -Iriscos64 -Iupstream/src \
                -fvisibility=hidden -Wall -Wno-unused-parameter
PORT_TESTS   :=

include ../CLib/port.mk
