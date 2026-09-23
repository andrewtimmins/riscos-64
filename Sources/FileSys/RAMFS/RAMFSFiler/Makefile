# Copyright 1994 Acorn Computers Ltd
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
# Makefile for RAMFSFiler, the C port
#

COMPONENT   = RAMFSFiler
TARGET      = RAMFSFiler
CMHGFILE    = RAMFSFilerHdr

# Nothing is exported: this module has no SWIs and no public constants.
HDRS        =
ASMHDRS     =

CMHGDEPENDS = module

OBJS        = module front events menus msgs

# Stack checking must be ON for this component, which is why CFLAGS is
# overridden here. CModule defaults to ${C_NO_STKCHK} (-zps1), which is right
# for an ordinary module: its SWI and service handlers run on the SVC stack,
# which must not be extended. This module is different, because
# module-is-runnable means main() runs as a Wimp task on a real application
# stack that the C library has to grow on demand. Built with -zps1 the checks
# are absent, the stack silently runs off its end and the task dies with
# "abort on data transfer" at a wild address during startup.
# OmniClient, the other Wimp-task-as-module in the tree, does the same thing.
CFLAGS      = ${C_STKCHK}

ROMCDEFINES = -DROM

# AsmUtils supplies Image_RO_Base, which the Service_Memory handler needs in
# order to recognise its own application space.
LIBS        = ${ASMUTILS}

include CModule

# Dynamic dependencies:
