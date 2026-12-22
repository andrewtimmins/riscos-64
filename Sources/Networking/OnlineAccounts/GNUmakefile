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
# OnlineAccounts (Doc.Plans.OnlineAccounts 3): one place to sign in, for
# every program.  The OAuth messages (c.oauth) and providers (c.providers)
# are plain C, checked on this computer by test/ (gmake -C test run); the
# HTTP client is WebDAV's c.http and the JSON reader CloudFS's c.json,
# compiled here unchanged; https through AcornSSL; secrets in the Keyring
# module.  test/mockoauth.py is a stand-in provider for QEMU and boards.

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
MBEDTLS   := ../../Lib/mbedTLS
WEBDAV    := ../WebDAV
CLOUDFS   := ../CloudFS
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module providers oauth signin store tokens ask
OBJECTS   := $(OBJ)/OnlineAccountsHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(OBJ)/dav_http.o $(OBJ)/cloud_json.o $(OBJ)/resources.s.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
             -I$(KERNELLIB)/$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"' \
             -DDAV_FS_NUMBER=158u -DHTTP_AGENT='"RiscOS-64-OnlineAccounts/0.01"'

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a
HEADERS   := $(OBJ)/OnlineAccountsHdr.h h/oa $(WEBDAV)/h/dav $(CLOUDFS)/h/cloud

.PHONY: all headers libraries tools clean test oaswis tests FORCE
.SECONDARY:

all: $(WORK)/OnlineAccounts

test:
	@$(MAKE) -s -C test run

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,../Internet)
	$(call link_headers,$(WORK)/inc,$(WEBDAV))
	$(call link_headers,$(WORK)/inc,$(CLOUDFS))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/OnlineAccountsHdr.s $(OBJ)/OnlineAccountsHdr.h &: cmhg/OnlineAccountsHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/OnlineAccountsHdr.s -d $(OBJ)/OnlineAccountsHdr.h cmhg/OnlineAccountsHdr

$(OBJ)/OnlineAccountsHdr.o: $(OBJ)/OnlineAccountsHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/dav_%.o: $(WEBDAV)/c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/cloud_%.o: $(CLOUDFS)/c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The desktop task (c.task): a program on CLib in the module's ResourceFS,
# started with each desktop (*Desktop_OnlineAccounts), as AcornURI's is.
$(OBJ)/sdk/task.o: c/task $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -x c -c -o $@ $<

$(WORK)/OATask.elf: $(OBJ)/sdk/task.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $<

$(WORK)/OATask,e1f: $(WORK)/OATask.elf
	$(CROSS)strip -o $@ $<

RES_NAME  := OnlineAccounts
RES_FILES := Messages
RES_EXTRA := $(WORK)/OATask,e1f Resources.OnlineAccounts.OATask
include $(TOOLS)/mk/resources.mk

$(WORK)/OnlineAccounts.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) $(LIBGCC)

$(WORK)/OnlineAccounts: $(WORK)/OnlineAccounts.elf | tools
	$(BIN)/modlink -o $@ $<

# oaswis (test/c/oaswis): a program on CLib calling the SWIs, for QEMU and
# boards; not in the ROM.
oaswis: $(WORK)/oaswis,e1f

$(OBJ)/sdk/oaswis.o: test/c/oaswis $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -x c -c -o $@ $<

$(WORK)/oaswis,e1f: $(OBJ)/sdk/oaswis.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $(WORK)/oaswis.elf $<
	$(CROSS)strip -o $@ $(WORK)/oaswis.elf

# oaapp (a third-party program on <oauth.h>) and fakebrowser (a stand-in
# browser for AcornURI's http:), test/c, for QEMU and boards; not in the ROM.
tests: oaswis $(WORK)/oaapp,e1f $(WORK)/fakebrowser,e1f

$(OBJ)/sdk/%.o: test/c/% $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -x c -c -o $@ $<

$(WORK)/%,e1f: $(OBJ)/sdk/%.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $(WORK)/$*.elf $<
	$(CROSS)strip -o $@ $(WORK)/$*.elf

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
