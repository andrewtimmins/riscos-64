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
# A module's own files for ResourceFS, as every RiscOS-64 module carries
# them, in the ROM or loaded: what 32-bit RISC OS's standalone modules did
# (BuildSys Makefiles.CModule:422-428), for every build, so there is no
# central module of everyone's files.
#
# Set, before including this:
#
#   RES_NAME   the module's directory in ResourceFS: Resources.<RES_NAME>
#   RES_FILES  its files, in Resources/UK, as they are called there
#   RES_EXTRA  optionally, pairs of a file and its whole name in
#              ResourceFS, for any that belong elsewhere (MessageTrans's
#              Global.Messages)
#   OBJ, BIN   as the module's makefile has them
#
# and it makes $(OBJ)/resources.s.o, with Resources(), which returns the
# block, for the module to give to ResourceFS (the C library's
# resourcefiles.h).  Resources/UK/Messages becomes
# Resources:$.Resources.<RES_NAME>.Messages.

RES_SOURCES := $(addprefix Resources/UK/,$(RES_FILES)) \
               $(if $(RES_EXTRA),$(foreach p,$(shell seq 1 2 $(words $(RES_EXTRA))),$(word $(p),$(RES_EXTRA))))
RES_PAIRS   := $(foreach f,$(RES_FILES),Resources/UK/$(f) Resources.$(RES_NAME).$(f)) \
               $(RES_EXTRA)

# The including makefile too: RES_EXTRA's names are in it, and a name
# changed there with no file changed left the old block in the module
# (05/11/2026, the translator's Modules.32bit: "Directory not found").
RES_MAKEFILE := $(firstword $(MAKEFILE_LIST))

$(OBJ)/resources.s: $(RES_SOURCES) $(BIN)/resgen $(RES_MAKEFILE)
	@mkdir -p $(OBJ)
	$(BIN)/resgen Resources $@ $(RES_PAIRS)

$(OBJ)/resources.s.o: $(OBJ)/resources.s
	$(AS) -o $@ $<
