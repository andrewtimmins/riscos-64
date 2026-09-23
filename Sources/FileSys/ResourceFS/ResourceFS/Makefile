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

# No C headers are exported: h.resourcefs and h.ro64 are internal.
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
o.find:	c.find
o.find:	C:h.kernel
o.find:	C:h.swis
o.find:	C:Global.h.FSNumbers
o.find:	C:Global.h.NewErrors
o.find:	C:Interface.h.HighFSI
o.find:	h.ro64
o.find:	C:h.kernel
o.find:	h.resourcefs
o.find:	h.ro64
o.fsentry:	c.fsentry
o.fsentry:	C:h.kernel
o.fsentry:	C:h.swis
o.fsentry:	C:Global.h.FSNumbers
o.fsentry:	C:Global.h.NewErrors
o.fsentry:	C:Interface.h.HighFSI
o.fsentry:	C:Interface.h.LowFSI
o.fsentry:	h.ro64
o.fsentry:	C:h.kernel
o.fsentry:	h.resourcefs
o.fsentry:	h.ro64
o.msgs:	c.msgs
o.msgs:	C:h.kernel
o.msgs:	C:h.swis
o.msgs:	h.ro64
o.msgs:	C:h.kernel
o.msgs:	h.resourcefs
o.msgs:	h.ro64
o.regstub:	c.regstub
o.regstub:	h.ro64
o.regstub:	C:h.kernel
o.regstub:	h.resourcefs
o.regstub:	h.ro64
o.files:	c.files
o.files:	C:h.kernel
o.files:	C:h.swis
o.files:	C:Global.h.FSNumbers
o.files:	C:Global.h.ModHand
o.files:	C:Global.h.NewErrors
o.files:	C:Global.h.UpCall
o.files:	h.ro64
o.files:	C:h.kernel
o.files:	h.resourcefs
o.files:	h.ro64
h.ResourceFSHdr:	cmhg.ResourceFSHdr
h.ResourceFSHdr:	VersionNum
o.ResourceFSHdr:	cmhg.ResourceFSHdr
o.ResourceFSHdr:	VersionNum
o.module:	c.module
o.module:	C:h.kernel
o.module:	C:h.swis
o.module:	C:Global.h.FSNumbers
o.module:	C:Global.h.NewErrors
o.module:	C:Global.h.Services
o.module:	C:Global.h.UpCall
o.module:	C:Interface.h.HighFSI
o.module:	C:Interface.h.LowFSI
o.module:	C:AsmUtils.h.rminfo
o.module:	h.ro64
o.module:	C:h.kernel
o.module:	h.resourcefs
o.module:	h.ro64
o.module:	h.ResourceFSHdr
