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

/* ScintillaRISCOS.h: a Scintilla view in a Wimp window (Doc.Plans.DevTools
 * 1.2).  The program owns the window and its Wimp_Poll loop and hands
 * each event for the window to the view; the view turns them into
 * Scintilla's calls and paints with PlatRISCOS.
 *
 * The text area is the window's whole visible area.  The window's work
 * area is the document: its extent follows Scintilla's scroll range, and
 * its scroll offsets are Scintilla's top line and x offset, so the Wimp's
 * own scrolling (which copies what is already on the screen) moves the
 * text and only the uncovered part is painted.  Scroll offsets are kept to
 * whole lines.
 *
 * Painting what Scintilla invalidates is done at once with
 * Wimp_UpdateWindow when the program calls Flush() after each event, not
 * by Wimp_ForceRedraw and a later Redraw_Window_Request: a keystroke is on
 * the screen before Wimp_Poll is called again.
 *
 * Timers (the caret's blink, scrolling while a drag is outside the
 * window) are one OS_Thread for the program, which sleeps on OS_Futex
 * until the soonest is due and then sets a bit in the program's poll word;
 * the program calls RunTimers() when it sees it (Pollword_NonZero).  The
 * thread touches nothing but the timers' table and the poll word. */

#ifndef SCINTILLARISCOS_H
#define SCINTILLARISCOS_H

#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <stdexcept>
#include <new>
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <set>
#include <optional>
#include <algorithm>
#include <memory>
#include <functional>

#include "ScintillaTypes.h"
#include "ScintillaMessages.h"
#include "ScintillaStructures.h"
#include "Scintilla.h"
#include "Debugging.h"
#include "Geometry.h"
#include "Platform.h"
#include "ILoader.h"
#include "ILexer.h"
#include "CharacterCategoryMap.h"
#include "Position.h"
#include "UniqueString.h"
#include "SplitVector.h"
#include "Partitioning.h"
#include "RunStyles.h"
#include "ContractionState.h"
#include "CellBuffer.h"
#include "CallTip.h"
#include "KeyMap.h"
#include "Indicator.h"
#include "LineMarker.h"
#include "Style.h"
#include "AutoComplete.h"
#include "ViewStyle.h"
#include "CharClassify.h"
#include "Decoration.h"
#include "CaseFolder.h"
#include "Document.h"
#include "Selection.h"
#include "PositionCache.h"
#include "EditModel.h"
#include "MarginView.h"
#include "EditView.h"
#include "Editor.h"
#include "ScintillaBase.h"

#include "PlatRISCOS.h"
#include "RiscOSKeys.h"

namespace Scintilla::Internal {

class ScintillaRISCOS : public ScintillaBase, public RiscOSView {
public:
	/* The view of an open Wimp window; the window's flags should ask for
	 * Scroll_Request events (bit 8) and its work area for button type 10
	 * (click, drag, double). */
	explicit ScintillaRISCOS(int32_t window_);
	~ScintillaRISCOS() override;

	int32_t WindowHandle() const noexcept { return window; }

	Scintilla::sptr_t Send(Scintilla::Message m, Scintilla::uptr_t w = 0, Scintilla::sptr_t l = 0) {
		return WndProc(m, w, l);
	}
	Scintilla::sptr_t Send(unsigned int m, Scintilla::uptr_t w = 0, Scintilla::sptr_t l = 0) {
		return WndProc(static_cast<Scintilla::Message>(m), w, l);
	}

	/* Scintilla's notifications, to the program. */
	std::function<void(const Scintilla::NotificationData &)> onNotify;

	/* --- the Wimp's events for this window --- */
	void RedrawEvent(int32_t *block);               /* Redraw_Window_Request */
	void Open(int32_t *block);                   /* Open_Window_Request */
	void ScrollRequest(const int32_t *block);    /* Scroll_Request */
	void Click(const int32_t *block);            /* Mouse_Click in the window */
	void DragEnd();                              /* User_Drag_Box */
	void PointerMoved();                         /* on each poll while Dragging() */
	bool Key(int code);                          /* Key_Pressed: false to pass it on */
	void Focus(bool on);                         /* Gain_Caret, Lose_Caret */
	void ModeChanged();                          /* Message_ModeChange */
	/* Before any other event: a click that was not the start of a drag
	 * is released (the Wimp reports no button release). */
	void EndClick();

	/* Paint what has been invalidated, scroll and resize the work area as
	 * Scintilla asks: after every event the program has handled. */
	void Flush();

	/* Idle styling and wrapping want null events while this is true. */
	bool WantsIdle() const noexcept { return idleOn; }
	void RunIdle();
	bool Dragging() const noexcept { return dragging; }
	/* A click is down and has not become a drag: the program calls
	 * EndClick() when it sees the buttons are up (null events). */
	bool ClickPending() const noexcept { return clickDown && !dragging; }

	/* The program's poll word and the bit the timer thread sets in it. */
	static void SetPollWord(volatile uint32_t *word, uint32_t bit);
	static void RunTimers();

	/* For the measurement harness: invalidate everything and paint it now. */
	void PaintAllNow();
	/* The clipboard.  What was last copied here is kept for the whole
	 * program; the program that speaks the Global Clipboard protocol
	 * sets onCopy (to claim it: Message_ClaimEntity) and onPaste (true if
	 * another program owns it and has been asked: PasteText is called
	 * when its data arrives; false to paste what was copied here). */
	static std::string clipboard;
	static std::function<void(const std::string &)> onCopy;
	static std::function<bool(ScintillaRISCOS *)> onPaste;
	void PasteText(std::string_view text);

private:
	int32_t window;
	int32_t visible[4] = { 0, 0, 0, 0 };         /* x0, y0, x1, y1 in OS units */
	int32_t scrollX = 0, scrollY = 0;
	PRectangle pending;
	bool hasPending = false;
	bool scrollPending = false;
	bool extentPending = true;
	bool wimpScrolling = false;
	bool idleOn = false;
	bool idleWorkPending = false;
	bool captured = false;
	bool dragging = false;
	bool clickDown = false;
	bool hasFocus = false;
	Point lastPoint;
	Scintilla::KeyMod lastMods = Scintilla::KeyMod::Norm;
	Sci::Line vMax = 0;
	int hMax = 0;
	int32_t extentNow[2] = { 0, 0 };
	std::unique_ptr<RiscOSPopup> callTip;
	std::string utf8Pending;                     /* a UTF-8 character arriving a byte at a time */

	/* RiscOSView */
	PRectangle ViewClient() const override;
	PRectangle ViewScreen() const override;
	void ViewInvalidate(PRectangle rc) override;
	void ViewInvalidateAll() override;

	void ReadState();
	int LineHeightOS() const noexcept;
	Point ClientPoint(int32_t x, int32_t y) const noexcept;
	void PaintRectangles(int32_t *block, bool more);
	void PaintOne(const int32_t *block);
	void SyncFromWimp();
	unsigned int NowMs() const noexcept;
	Scintilla::KeyMod Modifiers() const noexcept;

	/* Editor and ScintillaBase */
	void Initialise() override;
	void Finalise() override;
	void ScrollText(Sci::Line linesToMove) override;
	void SetVerticalScrollPos() override;
	void SetHorizontalScrollPos() override;
	bool ModifyScrollBars(Sci::Line nMax, Sci::Line nPage) override;
	void Copy() override;
	void CopyToClipboard(const SelectionText &selectedText) override;
	void Paste() override;
	void ClaimSelection() override;
	void NotifyChange() override;
	void NotifyParent(Scintilla::NotificationData scn) override;
	bool FineTickerRunning(TickReason reason) override;
	void FineTickerStart(TickReason reason, int millis, int tolerance) override;
	void FineTickerCancel(TickReason reason) override;
	bool SetIdle(bool on) override;
	void QueueIdleWork(WorkItems items, Sci::Position upTo) override;
	void SetMouseCapture(bool on) override;
	bool HaveMouseCapture() override;
	void StartDrag() override;
	std::unique_ptr<CaseFolder> CaseFolderForEncoding() override;
	std::string CaseMapString(const std::string &s, CaseMapping caseMapping) override;
	void CreateCallTipWindow(PRectangle rc) override;
	void AddToPopUp(const char *label, int cmd, bool enabled) override;
	std::string UTF8FromEncoded(std::string_view encoded) const override;
	std::string EncodedFromUTF8(std::string_view utf8) const override;
	Scintilla::sptr_t DefWndProc(Scintilla::Message iMessage, Scintilla::uptr_t wParam, Scintilla::sptr_t lParam) override;

	friend class TickerService;
};

}

#endif
