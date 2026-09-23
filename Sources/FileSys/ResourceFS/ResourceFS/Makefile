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
# Makefile for ResourceFS, the C port
#

COMPONENT   = ResourceFS
TARGET      = ResourceFS
CMHGFILE    = ResourceFSHdr

# hdr.ResourceFS is the exported SWI numbers and the ResourceFile macro that
# builds a file area.  It is carried over from the original unchanged, because
# it is a header rather than code.
ASMHDRS     = ResourceFS

# No C headers are exported: h.resourcefs is internal.
HDRS        =

# c.module is the only source that includes the CMHG-generated header.
CMHGDEPENDS = module

OBJS        = module files find fsentry msgs regstub

ROMCDEFINES = -DROM

# AsmUtils supplies Image_RO_Base, which OS_FSControl 12 needs in order to
# turn the veneer addresses into module-relative offsets.
LIBS        = ${ASMUTILS}

include CModule

# Dynamic dependencies:
