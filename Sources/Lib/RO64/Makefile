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
# Makefile for RO64, the word-size portability header shared by every
# component of the C port.
#

COMPONENT = RO64

# Header only: h.ro64 is all inline functions, typedefs and static assertions,
# so there is no object code and no library to build.  An empty LIBRARIES is
# how ARLib/Mem does the same thing upstream.  "amu export" copies the header
# to <Lib$Dir>.RO64.h.ro64, and components include it as "RO64/ro64.h", the
# same way they reach "AsmUtils/rminfo.h".
LIBRARIES =
HDRS      = ro64

include CLibrary

# Dynamic dependencies:
