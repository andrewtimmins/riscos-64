# Copyright 1996 Acorn Computers Ltd
# Copyright 2021 RISC OS Open Ltd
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
# !Paint: RISC OS Open's Sources.Apps.Paint (RISC_OSLib C) ported to AArch64:
# a native static program on the SDK and RISC_OSLib (Doc.SDK 16.7), with the
# original's Templates, Messages, Sprites and !Help (Common.rlibapp.mk).  The
# one ARM assembler routine (BrushTransFunc) is c.BrushTransFunc.
#
#   gmake          work/!Paint, ready for $.Apps

COMPONENT := Paint
STD       := gnu99
SOURCES   := ColourPanel Colours Export Main Menus PSprite SprWindow Tools ToolWindow AltRename \
             PaintLib CnPDrag Clipboard Drawfile PaintChoice BrushTransFunc
include ../Common/rlibapp.mk
