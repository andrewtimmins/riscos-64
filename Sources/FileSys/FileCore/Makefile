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
# Makefile for FileCore, the C port
#
# FileCore 4.00, the C FileCore, under the real identity (cmhg.FileCoreHdr).
# Soft-loading it replaces the FileCore in ROM.

COMPONENT   = FileCore
TARGET      = FileCore
CMHGFILE    = FileCoreHdr

# Nothing is exported yet: the headers in h are internal.
HDRS        =

CMHGDEPENDS = module swis

# The format engine (portable; also built on the host by Test.host), then
# the RISC OS side.
ENGINE      = blockdev checks discrec newmap mapedit dir dirwrite engine ops \
              layout
OBJS        = ${ENGINE} riscosimg instance fsface swis commands ClientCall \
              module

ROMCDEFINES = -DROM

LIBS        = ${ASMUTILS}

include CModule

# Dynamic dependencies:
