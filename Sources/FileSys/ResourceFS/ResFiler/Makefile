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
# Makefile for ResourceFiler, the C port
#

COMPONENT   = ResourceFiler
TARGET      = ResFiler
CMHGFILE    = ResFilerHdr

# Nothing is exported: h.resfiler, h.wimpdefs and h.ro64 are internal.
HDRS        =

# c.module is the only source that includes the CMHG-generated header.
CMHGDEPENDS = module

OBJS        = module front events menus msgs

ROMCDEFINES = -DROM

# main() runs on an application stack that the C library has to be able to
# grow, so stack checking has to be on.  CModule's default is -zps1, which
# turns it off; that is right for a SWI handler on the SVC stack and wrong
# here.  See RAMFSFiler's Doc.Port.
CFLAGS      = ${C_STKCHK}

# AsmUtils supplies Image_RO_Base, which the Service_Memory handler compares
# against to recognise its own application space.
LIBS        = ${ASMUTILS}

include CModule

# Dynamic dependencies:
o.ResFilerHdr:	cmhg.ResFilerHdr
o.ResFilerHdr:	C:Global.h.Services
o.ResFilerHdr:	VersionNum
h.ResFilerHdr:	cmhg.ResFilerHdr
h.ResFilerHdr:	C:Global.h.Services
h.ResFilerHdr:	VersionNum
o.front:	c.front
o.front:	C:h.kernel
o.front:	C:h.swis
o.front:	C:Global.h.FSNumbers
o.front:	C:Global.h.Messages
o.front:	C:Global.h.OsBytes
o.front:	C:Global.h.Services
o.front:	C:Global.h.Sprite
o.front:	C:Global.h.VduExt
o.front:	C:Interface.h.HighFSI
o.front:	h.ro64
o.front:	C:h.kernel
o.front:	h.resfiler
o.front:	h.ro64
o.front:	h.wimpdefs
o.front:	h.ro64
o.events:	c.events
o.events:	C:h.kernel
o.events:	C:h.swis
o.events:	C:Global.h.FSNumbers
o.events:	C:Global.h.Messages
o.events:	h.ro64
o.events:	C:h.kernel
o.events:	h.resfiler
o.events:	h.ro64
o.events:	h.wimpdefs
o.events:	h.ro64
o.menus:	c.menus
o.menus:	C:h.kernel
o.menus:	C:h.swis
o.menus:	h.ro64
o.menus:	C:h.kernel
o.menus:	h.resfiler
o.menus:	h.ro64
o.menus:	h.wimpdefs
o.menus:	h.ro64
o.msgs:	c.msgs
o.msgs:	C:h.kernel
o.msgs:	C:h.swis
o.msgs:	h.ro64
o.msgs:	C:h.kernel
o.msgs:	h.resfiler
o.msgs:	h.ro64
o.msgs:	h.wimpdefs
o.msgs:	h.ro64
o.module:	c.module
o.module:	C:h.kernel
o.module:	C:h.swis
o.module:	C:Global.h.ModHand
o.module:	C:Global.h.Services
o.module:	C:Global.h.Variables
o.module:	C:AsmUtils.h.rminfo
o.module:	h.ro64
o.module:	C:h.kernel
o.module:	h.resfiler
o.module:	h.ro64
o.module:	h.wimpdefs
o.module:	h.ro64
o.module:	h.ResFilerHdr
