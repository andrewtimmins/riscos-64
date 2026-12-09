/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* RiscOSKeys.h: Wimp key codes (Key_Pressed) as Scintilla's keys.  No SWIs,
 * so that it is tested on the host (test/hosttest). */

#ifndef RISCOSKEYS_H
#define RISCOSKEYS_H

#include <cstdint>

#include "ScintillaTypes.h"

namespace Scintilla::Internal {

/* The Wimp's codes for keys that are not characters: the cursor keys are
 * &18C-&18F, with &10 added for Shift and &20 for Ctrl; Page Down and Page
 * Up are &19E and &19F, the same codes as Shift and a cursor key, told
 * apart by whether Shift is held; Copy (End) &18B; Insert &1CD; Home 30.
 * shift and ctrl are what is held now (OS_Byte 121).  True, with key and
 * mods, for a key Scintilla handles; false for a character or a key that
 * is the program's (function keys). */
bool RiscOSKeyToScintilla(int code, bool shift, bool ctrl, Scintilla::Keys &key, Scintilla::KeyMod &mods);

}

#endif
