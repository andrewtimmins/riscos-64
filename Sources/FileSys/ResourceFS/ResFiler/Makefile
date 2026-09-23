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

# Nothing is exported: h.resfiler and h.wimpdefs are internal.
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
