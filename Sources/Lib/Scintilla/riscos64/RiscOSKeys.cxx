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

/* RiscOSKeys.cxx: Wimp key codes as Scintilla's keys (RiscOSKeys.h). */

#include "RiscOSKeys.h"

using namespace Scintilla;

namespace Scintilla::Internal {

bool RiscOSKeyToScintilla(int code, bool shift, bool ctrl, Keys &key, KeyMod &mods) {
	mods = KeyMod::Norm;
	if (code >= 0x180 && code < 0x200) {
		const int base = code & ~0x30;
		const bool codeShift = (code & 0x10) != 0;
		const bool codeCtrl = (code & 0x20) != 0;
		if (codeCtrl)
			mods = mods | KeyMod::Ctrl;
		switch (base) {
		case 0x18C: key = Keys::Left; break;
		case 0x18D: key = Keys::Right; break;
		case 0x18E: key = codeShift && !shift ? Keys::Next : Keys::Down; break;
		case 0x18F: key = codeShift && !shift ? Keys::Prior : Keys::Up; break;
		case 0x18B: key = Keys::End; break;
		case 0x18A: key = Keys::Tab; break;
		case 0x1CD: key = Keys::Insert; break;
		default: return false;
		}
		if (codeShift && shift)
			mods = mods | KeyMod::Shift;
		return true;
	}
	switch (code) {
	case 30:  key = Keys::Home; break;
	case 8:   key = Keys::Back; break;
	case 127: key = Keys::Delete; break;
	case 13:  key = Keys::Return; break;
	case 27:  key = Keys::Escape; break;
	case 9:   key = Keys::Tab; break;
	default:
		if (code >= 1 && code <= 26) {         /* Ctrl and a letter */
			key = static_cast<Keys>('A' + code - 1);
			mods = KeyMod::Ctrl;
			if (shift)
				mods = mods | KeyMod::Shift;
			return true;
		}
		return false;
	}
	if (shift)
		mods = mods | KeyMod::Shift;
	if (ctrl)
		mods = mods | KeyMod::Ctrl;
	return true;
}

}
