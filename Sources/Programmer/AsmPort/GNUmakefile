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
# AsmDemo: a Wimp application written in ARM assembler (s.DemoApp), converted
# to C by Tools.asmport and built with the SDK (Doc.Plans.AsmPort).
#
#   gmake          work/AsmDemo,e1f
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
WORK     := work

.PHONY: all tools clean
all: $(WORK)/AsmDemo,e1f

tools:
	@$(MAKE) -s -C $(TOOLS)

# The SDK's headers include asmport.h under that name.
$(WORK)/DemoApp.c: s/DemoApp | tools
	@mkdir -p $(WORK)
	$(BIN)/asmport -fl -o $@ -r $(WORK)/DemoApp.report $<

$(WORK)/DemoApp.o: $(WORK)/DemoApp.c $(SDK_LIBS)
	$(CC) $(SDK_CFLAGS) -Wno-unused-label -x c -c -o $@ $<

$(WORK)/AsmDemo: $(WORK)/DemoApp.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $<

$(WORK)/AsmDemo,e1f: $(WORK)/AsmDemo
	$(CROSS)strip -o $@ $<

-include $(wildcard $(WORK)/*.d)

clean:
	rm -rf $(WORK)
