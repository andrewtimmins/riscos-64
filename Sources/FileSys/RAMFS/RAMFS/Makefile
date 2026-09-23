# Copyright 1996 Acorn Computers Ltd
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
# Makefile for RAMFS, the C port
#

COMPONENT   = RAMFS
TARGET      = RAMFS
CMHGFILE    = RAMFSHdr

# hdr.RAMFS is the exported SWI constants, unchanged from the assembler
# version because it is a header rather than code.
ASMHDRS     = RAMFS

# No C headers are exported: h.ramfs and h.ro64 are internal.
HDRS        =

CMHGDEPENDS = ramfs

OBJS        = ramfs discrec lowlevel

ROMCDEFINES = -DROM

# AsmUtils supplies Image_RO_Base, which FileCore_Create needs in order to
# turn the veneer addresses into module-relative offsets.
LIBS        = ${ASMUTILS}

include CModule

# Dynamic dependencies:
