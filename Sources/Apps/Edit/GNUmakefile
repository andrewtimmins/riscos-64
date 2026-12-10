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
# !Edit: RISC OS Open's Sources.Apps.EditApp (RISC_OSLib C, with the text
# editor txt* in Sources.Lib.RISC_OSLib) ported to AArch64: a native static
# program (Doc.SDK 16.7), with the original's Templates, Messages, Sprites and
# !Help (Common.rlibapp.mk).  Its BASIC tokeniser is c.bastxt in the library
# (the original found the BASIC module's by an offset), and its Throwback
# window is c.throwback here (new: the original has none).
#
#   gmake          work/!Edit, ready for $.!Boot.RO800Hook.Apps

COMPONENT := Edit
SOURCES   := edit editv message slist throwback
EXTRA_CFLAGS := -funsigned-char
include ../Common/rlibapp.mk
