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

/* clip.cxx: the Global Clipboard (the RISC OS 3 PRM's data transfer
 * protocol with Message_ClaimEntity and Message_DataRequest).
 *
 * Copy: the text is kept (View::clipboard) and the clipboard claimed with
 * a broadcast Message_ClaimEntity (flags 4); another's claim ends ours.
 * When another program asks (Message_DataRequest, flags 4) it is offered
 * Message_DataSave, and given the text by RAM transfer (Message_RAMFetch
 * answered with Wimp_TransferBlock and Message_RAMTransmit) or as a file
 * (Message_DataSaveAck answered by saving it and Message_DataLoad).
 *
 * Paste when another program owns the clipboard: Message_DataRequest is
 * broadcast, recorded; the owner's Message_DataSave is answered with
 * Message_DataSaveAck for <Wimp$Scrap>, and its Message_DataLoad's file is
 * read, pasted and deleted.  If nobody answers (the request comes back)
 * what was last copied here is pasted. */

#include "studio.h"
#include "wimp.h"

namespace {

enum { M_DATASAVE = 1, M_DATASAVEACK = 2, M_DATALOAD = 3, M_DATALOADACK = 4, M_RAMFETCH = 6, M_RAMTRANSMIT = 7,
       M_CLAIMENTITY = 15, M_DATAREQUEST = 16 };

int32_t task = 0;
bool owner = false;
View *pasteInto = nullptr;
int32_t requestRef = 0;
size_t ramSent = 0;

void Send(int kind, int32_t *b, int32_t to) {
	(void)_swix(Wimp_SendMessage, _INR(0, 2), static_cast<long>(kind), b, static_cast<long>(to));
}

bool StillThere(View *v) {
	bool there = false;
	frame::EachView([&](View &each) { there = there || &each == v; });
	return there;
}

void PasteLocal() {
	if (pasteInto != nullptr && StillThere(pasteInto)) {
		pasteInto->PasteText(View::clipboard);
		pasteInto->Flush();
	}
	pasteInto = nullptr;
}

}

namespace clip {

void Start(int32_t task_) {
	task = task_;
	View::onCopy = [](const std::string &) {
		if (owner)
			return;
		int32_t b[6] = { 24, 0, 0, 0, M_CLAIMENTITY, 4 };
		Send(17, b, 0);
		owner = true;
	};
	View::onPaste = [](View *v) {
		if (owner)
			return false;
		int32_t b[12] = { 48, 0, 0, 0, M_DATAREQUEST, v->WindowHandle(), 0, 0, 0, 4, 0xFFF, -1 };
		Send(18, b, 0);
		requestRef = b[2];
		pasteInto = v;
		return true;
	};
}

bool Message(int reason, int32_t *b) {
	const int action = b[4];
	if (reason == 19) {
		if (action == M_DATAREQUEST && pasteInto != nullptr) {
			PasteLocal();                              /* nobody owns it */
			return true;
		}
		return false;
	}
	switch (action) {
	case M_CLAIMENTITY:
		if (b[1] != task && (b[5] & 4))
			owner = false;
		return true;
	case M_DATAREQUEST:
		if (owner && (b[9] & 4) && b[1] != task) {
			int32_t r[16] = {};
			r[0] = 60;
			r[3] = b[2];
			r[4] = M_DATASAVE;
			r[5] = b[5]; r[6] = b[6]; r[7] = b[7]; r[8] = b[8];
			r[9] = static_cast<int32_t>(View::clipboard.size());
			r[10] = 0xFFF;
			strcpy(reinterpret_cast<char *>(r + 11), "Clipboard");
			ramSent = 0;
			Send(17, r, b[1]);
		}
		return true;
	case M_RAMFETCH:
		if (owner) {
			const size_t room = static_cast<size_t>(std::max(b[6], 0));
			const size_t n = std::min(room, View::clipboard.size() - std::min(ramSent, View::clipboard.size()));
			if (n > 0)
				(void)_swix(Wimp_TransferBlock, _INR(0, 4), static_cast<long>(task), View::clipboard.data() + ramSent,
					    static_cast<long>(b[1]), static_cast<long>(static_cast<uint32_t>(b[5])), static_cast<long>(n));
			ramSent += n;
			b[3] = b[2];
			b[4] = M_RAMTRANSMIT;
			b[6] = static_cast<int32_t>(n);
			/* a full buffer says there is more: the receiver asks again */
			Send(n == room ? 18 : 17, b, b[1]);
			return true;
		}
		return false;
	case M_DATASAVEACK:
		if (owner && b[1] != task) {
			const char *path = reinterpret_cast<const char *>(b + 11);
			if (FileWrite(path, View::clipboard, 0xFFF)) {
				b[3] = b[2];
				b[4] = M_DATALOAD;
				b[9] = static_cast<int32_t>(View::clipboard.size());
				Send(17, b, b[1]);
			}
			return true;
		}
		return false;
	case M_DATASAVE:
		if (pasteInto != nullptr && b[1] != task) {
			b[0] = 64;
			b[3] = b[2];
			b[4] = M_DATASAVEACK;
			b[9] = -1;                                 /* not a safe place */
			strcpy(reinterpret_cast<char *>(b + 11), "<Wimp$Scrap>");
			Send(17, b, b[1]);
			return true;
		}
		return false;
	case M_DATALOAD:
		if (pasteInto != nullptr && b[1] != task) {
			const char *path = reinterpret_cast<const char *>(b + 11);
			std::string text;
			if (FileRead(path, text, nullptr) && StillThere(pasteInto)) {
				pasteInto->PasteText(text);
				pasteInto->Flush();
			}
			pasteInto = nullptr;
			(void)_swix(OS_File, _INR(0, 1), 6L, path);
			b[3] = b[2];
			b[4] = M_DATALOADACK;
			Send(17, b, b[1]);
			return true;
		}
		return false;
	default:
		return false;
	}
}

}
