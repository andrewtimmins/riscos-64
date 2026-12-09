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

/* ScintillaRISCOS.cxx: a Scintilla view in a Wimp window (ScintillaRISCOS.h
 * describes how the window, its scrolling and its painting fit). */

#include "ScintillaRISCOS.h"

#include "CaseConvert.h"
#include "UniConversion.h"

extern "C" {
#include "kernel.h"
#include "osthread.h"
#include "swis.h"
}

using namespace Scintilla;
using namespace Scintilla::Internal;

#ifndef OS_Byte
#define OS_Byte 0x06
#endif

std::string ScintillaRISCOS::clipboard;
std::function<void(const std::string &)> ScintillaRISCOS::onCopy;
std::function<bool(ScintillaRISCOS *)> ScintillaRISCOS::onPaste;

/* --- the timer thread ------------------------------------------------------------ */

namespace Scintilla::Internal {

class TickerService {
public:
	struct Ticker {
		ScintillaRISCOS *owner;
		int reason;
		uint64_t period, next;
		bool active, due;
	};
	static constexpr size_t maxTickers = 64;
	Ticker tickers[maxTickers] = {};
	osmutex_t lock = OSMUTEX_INIT;
	oscond_t wake = OSCOND_INIT;
	volatile uint32_t *word = nullptr;
	uint32_t bit = 1;
	bool started = false;
	osthread_t thread {};

	static void Entry(void *self) {
		static_cast<TickerService *>(self)->Run();
	}

	/* The thread: no malloc, no Scintilla; the table and the word only. */
	void Run() {
		osmutex_lock(&lock);
		for (;;) {
			const uint64_t now = RiscOS::NowNs();
			int64_t wait = -1;
			bool fire = false;
			for (Ticker &t : tickers) {
				if (!t.active)
					continue;
				if (now >= t.next) {
					t.due = true;
					t.next = now + t.period;
					fire = true;
				}
				const int64_t left = static_cast<int64_t>(t.next - now);
				if (wait < 0 || left < wait)
					wait = left;
			}
			if (fire && word != nullptr)
				__atomic_or_fetch(word, bit, __ATOMIC_RELEASE);
			(void)oscond_wait(&wake, &lock, wait);
		}
	}

	void Start(ScintillaRISCOS *owner, int reason, int millis) {
		osmutex_lock(&lock);
		Ticker *slot = nullptr;
		for (Ticker &t : tickers)
			if (t.active && t.owner == owner && t.reason == reason)
				slot = &t;
		if (slot == nullptr)
			for (Ticker &t : tickers)
				if (!t.active) {
					slot = &t;
					break;
				}
		if (slot != nullptr) {
			slot->owner = owner;
			slot->reason = reason;
			slot->period = static_cast<uint64_t>(millis < 1 ? 1 : millis) * 1000000u;
			slot->next = RiscOS::NowNs() + slot->period;
			slot->active = true;
			slot->due = false;
		}
		if (!started) {
			osthread_attr_t attr = OSTHREAD_ATTR_DEFAULT;
			attr.detached = true;
			attr.name = "Studio timers";
			started = osthread_create(&thread, &attr, Entry, this) == nullptr;
		}
		oscond_signal(&wake);
		osmutex_unlock(&lock);
	}

	void Cancel(ScintillaRISCOS *owner, int reason) {
		osmutex_lock(&lock);
		for (Ticker &t : tickers)
			if (t.active && t.owner == owner && (reason < 0 || t.reason == reason))
				t.active = t.due = false;
		osmutex_unlock(&lock);
	}

	bool Running(ScintillaRISCOS *owner, int reason) {
		osmutex_lock(&lock);
		bool r = false;
		for (Ticker &t : tickers)
			if (t.active && t.owner == owner && t.reason == reason)
				r = true;
		osmutex_unlock(&lock);
		return r;
	}

	/* On the program's thread: run what is due. */
	void RunDue() {
		struct { ScintillaRISCOS *owner; int reason; } due[maxTickers];
		size_t n = 0;
		osmutex_lock(&lock);
		for (Ticker &t : tickers)
			if (t.active && t.due) {
				t.due = false;
				due[n].owner = t.owner;
				due[n].reason = t.reason;
				n++;
			}
		osmutex_unlock(&lock);
		for (size_t i = 0; i < n; i++)
			if (Running(due[i].owner, due[i].reason)) {
				due[i].owner->TickFor(static_cast<Editor::TickReason>(due[i].reason));
				due[i].owner->Flush();
			}
	}
};

}

namespace {

TickerService &Tickers() {
	static TickerService service;
	return service;
}

}

void ScintillaRISCOS::SetPollWord(volatile uint32_t *word, uint32_t bit) {
	Tickers().word = word;
	Tickers().bit = bit;
}

void ScintillaRISCOS::RunTimers() {
	Tickers().RunDue();
}

bool ScintillaRISCOS::FineTickerRunning(TickReason reason) {
	return Tickers().Running(this, static_cast<int>(reason));
}

void ScintillaRISCOS::FineTickerStart(TickReason reason, int millis, int) {
	Tickers().Start(this, static_cast<int>(reason), millis);
}

void ScintillaRISCOS::FineTickerCancel(TickReason reason) {
	Tickers().Cancel(this, static_cast<int>(reason));
}

/* --- making and ending ----------------------------------------------------------- */

ScintillaRISCOS::ScintillaRISCOS(int32_t window_) : window(window_) {
	wMain = static_cast<RiscOSView *>(this);
	Initialise();
}

ScintillaRISCOS::~ScintillaRISCOS() {
	Tickers().Cancel(this, -1);
	Finalise();
	/* nothing below this may reach the views through a Window */
	ct.wCallTip = nullptr;
	wMain = nullptr;
}

void ScintillaRISCOS::Initialise() {
	RiscOS::ReadMode();
	ReadState();
	/* Straight to the screen, one pass per line: no pixmaps to copy and
	 * no blending of text over what is there (PlatRISCOS). */
	view.bufferedDraw = false;
	view.phasesDraw = PhasesDraw::One;
	pdoc->dbcsCodePage = CpUtf8;
	displayPopupMenu = PopUp::Never;
	imeInteraction = IMEInteraction::Inline;
}

void ScintillaRISCOS::Finalise() {
	ScintillaBase::Finalise();
}

/* --- the window's geometry ------------------------------------------------------- */

void ScintillaRISCOS::ReadState() {
	int32_t s[9] = { window };
	if (_swix(Wimp_GetWindowState, _IN(1), s) != nullptr)
		return;
	visible[0] = s[1];
	visible[1] = s[2];
	visible[2] = s[3];
	visible[3] = s[4];
	scrollX = s[5];
	scrollY = s[6];
}

int ScintillaRISCOS::LineHeightOS() const noexcept {
	const int lh = vs.lineHeight > 0 ? vs.lineHeight : 16;
	return lh << RiscOS::YEig();
}

PRectangle ScintillaRISCOS::ViewClient() const {
	return PRectangle(0, 0, (visible[2] - visible[0]) >> RiscOS::XEig(), (visible[3] - visible[1]) >> RiscOS::YEig());
}

PRectangle ScintillaRISCOS::ViewScreen() const {
	const int h = RiscOS::ScreenHeightPx() << RiscOS::YEig();
	return PRectangle(visible[0] >> RiscOS::XEig(), (h - visible[3]) >> RiscOS::YEig(),
			  visible[2] >> RiscOS::XEig(), (h - visible[1]) >> RiscOS::YEig());
}

Point ScintillaRISCOS::ClientPoint(int32_t x, int32_t y) const noexcept {
	return Point(static_cast<XYPOSITION>((x - visible[0]) >> RiscOS::XEig()),
		     static_cast<XYPOSITION>((visible[3] - 1 - y) >> RiscOS::YEig()));
}

/* --- invalidation and painting --------------------------------------------------- */

namespace {

PRectangle Clip(PRectangle a, PRectangle b) noexcept {
	return PRectangle(std::max(a.left, b.left), std::max(a.top, b.top), std::min(a.right, b.right),
			  std::min(a.bottom, b.bottom));
}

}

void ScintillaRISCOS::ViewInvalidate(PRectangle rc) {
	const PRectangle client = ViewClient();
	rc = Clip(rc, client);
	if (rc.Empty())
		return;
	if (!hasPending)
		pending = rc;
	else
		pending = PRectangle(std::min(pending.left, rc.left), std::min(pending.top, rc.top),
				     std::max(pending.right, rc.right), std::max(pending.bottom, rc.bottom));
	hasPending = true;
}

void ScintillaRISCOS::ViewInvalidateAll() {
	pending = ViewClient();
	hasPending = !pending.Empty();
}

void ScintillaRISCOS::PaintOne(const int32_t *r) {
	/* r: the redraw block; the visible area at r[1..4], the clip at r[7..10] */
	RiscOSDrawTarget target;
	target.ox = r[1];
	target.oy = r[4];
	for (int i = 0; i < 4; i++)
		target.clip[i] = r[7 + i];
	const int xe = RiscOS::XEig(), ye = RiscOS::YEig();
	const int unitX = 1 << xe, unitY = 1 << ye;
	PRectangle rc(static_cast<XYPOSITION>((r[7] - target.ox) >> xe),
		      static_cast<XYPOSITION>((target.oy - r[10]) >> ye),
		      static_cast<XYPOSITION>((r[9] - target.ox + unitX - 1) >> xe),
		      static_cast<XYPOSITION>((target.oy - r[8] + unitY - 1) >> ye));
	paintState = PaintState::painting;
	rcPaint = rc;
	paintingAllText = rcPaint.Contains(GetClientRectangle());
	std::unique_ptr<Surface> surface = Surface::Allocate(technology);
	surface->Init(&target, wMain.GetID());
	surface->SetMode(CurrentSurfaceMode());
	Paint(surface.get(), rc);
	surface->Release();
}

void ScintillaRISCOS::PaintRectangles(int32_t *block, bool more) {
	bool abandoned = false;
	while (more) {
		PaintOne(block);
		if (paintState == PaintState::abandoned)
			abandoned = true;
		long m = 0;
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), block, &m) != nullptr)
			break;
		more = m != 0;
	}
	paintState = PaintState::notPainting;
	if (abandoned)
		ViewInvalidateAll();
}

void ScintillaRISCOS::RedrawEvent(int32_t *block) {
	long more = 0;
	block[0] = window;
	if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), block, &more) != nullptr)
		return;
	PaintRectangles(block, more != 0);
}

void ScintillaRISCOS::Flush() {
	for (int pass = 0; pass < 2; pass++) {
		if (idleWorkPending) {
			idleWorkPending = false;
			IdleWork();
		}
		if (scrollPending) {
			int32_t s[9] = { window };
			scrollPending = false;
			if (_swix(Wimp_GetWindowState, _IN(1), s) == nullptr) {
				s[5] = xOffset << RiscOS::XEig();
				s[6] = -static_cast<int32_t>(topLine) * LineHeightOS();
				if (extentPending) {
					/* the extent first, or the Wimp would clamp the scroll */
					const int32_t h = static_cast<int32_t>(vMax) * LineHeightOS() + (s[4] - s[2]);
					const int32_t w = std::max(hMax << RiscOS::XEig(), s[3] - s[1]);
					int32_t e[4] = { 0, -h, w, 0 };
					(void)_swix(Wimp_SetExtent, _INR(0, 1), static_cast<long>(window), e);
					extentNow[0] = w;
					extentNow[1] = h;
					extentPending = false;
				}
				(void)_swix(Wimp_OpenWindow, _IN(1), s);
				ReadState();
			}
		}
		if (extentPending) {
			const int32_t h = static_cast<int32_t>(vMax) * LineHeightOS() + (visible[3] - visible[1]);
			const int32_t w = std::max(hMax << RiscOS::XEig(), visible[2] - visible[0]);
			extentPending = false;
			if (h != extentNow[1] || w != extentNow[0]) {
				int32_t e[4] = { 0, -h, w, 0 };
				(void)_swix(Wimp_SetExtent, _INR(0, 1), static_cast<long>(window), e);
				extentNow[0] = w;
				extentNow[1] = h;
			}
		}
		if (!hasPending)
			return;
		hasPending = false;
		const int xe = RiscOS::XEig(), ye = RiscOS::YEig();
		int32_t block[11] = { window };
		block[1] = scrollX + (static_cast<int32_t>(pending.left) << xe);
		block[2] = scrollY - (static_cast<int32_t>(pending.bottom) << ye);
		block[3] = scrollX + (static_cast<int32_t>(pending.right) << xe);
		block[4] = scrollY - (static_cast<int32_t>(pending.top) << ye);
		long more = 0;
		if (_swix(Wimp_UpdateWindow, _IN(1) | _OUT(0), block, &more) != nullptr)
			return;
		PaintRectangles(block, more != 0);
		if (!hasPending)
			return;
	}
}

void ScintillaRISCOS::PaintAllNow() {
	ViewInvalidateAll();
	Flush();
}

/* --- scrolling ------------------------------------------------------------------- */

void ScintillaRISCOS::ScrollText(Sci::Line linesToMove) {
	/* The Wimp moves what is on the screen when the window is opened at
	 * its new scroll offset (Flush, or the Wimp's own scrolling); what was
	 * waiting to be painted moves with it. */
	if (hasPending) {
		const XYPOSITION dy = static_cast<XYPOSITION>(linesToMove * vs.lineHeight);
		pending.top += dy;
		pending.bottom += dy;
		pending = Clip(pending, ViewClient());
		hasPending = !pending.Empty();
	}
}

void ScintillaRISCOS::SetVerticalScrollPos() {
	Editor::SetVerticalScrollPos();
	if (!wimpScrolling)
		scrollPending = true;
}

void ScintillaRISCOS::SetHorizontalScrollPos() {
	if (!wimpScrolling)
		scrollPending = true;
}

bool ScintillaRISCOS::ModifyScrollBars(Sci::Line nMax, Sci::Line nPage) {
	const Sci::Line v = std::max<Sci::Line>(nMax - nPage + 1, 0);
	const int h = std::max(scrollWidth, 0);
	const bool modified = v != vMax || h != hMax;
	vMax = v;
	hMax = h;
	extentPending = true;
	return modified;
}

/* The Wimp's scroll offsets as Scintilla's top line and x offset. */
void ScintillaRISCOS::SyncFromWimp() {
	const int lh = LineHeightOS();
	const Sci::Line top = lh > 0 ? (-scrollY + lh / 2) / lh : 0;
	wimpScrolling = true;
	if (top != topLine)
		ScrollTo(top, false);
	const int x = scrollX >> RiscOS::XEig();
	if (x != xOffset)
		HorizontalScrollTo(x);
	wimpScrolling = false;
}

void ScintillaRISCOS::Open(int32_t *block) {
	const int32_t oldW = visible[2] - visible[0], oldH = visible[3] - visible[1];
	const int lh = LineHeightOS();
	/* whole lines */
	if (lh > 0) {
		const int32_t line = (-block[6] + lh / 2) / lh;
		block[6] = -line * lh;
	}
	block[0] = window;
	(void)_swix(Wimp_OpenWindow, _IN(1), block);
	ReadState();
	if (visible[2] - visible[0] != oldW || visible[3] - visible[1] != oldH) {
		ChangeSize();
		extentPending = true;
	}
	SyncFromWimp();
	/* the Wimp may have clamped the offset to a part line at the end */
	if (lh > 0 && (-scrollY) % lh != 0)
		scrollPending = true;
}

void ScintillaRISCOS::ScrollRequest(const int32_t *block) {
	const int32_t dx = block[8], dy = block[9];
	if (dy != 0) {
		const Sci::Line page = std::max<Sci::Line>(LinesOnScreen() - 1, 1);
		Sci::Line by;
		if (dy == 2 || dy == -2)
			by = dy > 0 ? -page : page;
		else
			by = -dy;                              /* +1 is up a line */
		ScrollTo(topLine + by);
	}
	if (dx != 0) {
		const int page = static_cast<int>(GetTextRectangle().Width());
		const int step = static_cast<int>(vs.aveCharWidth) * 4;
		int by;
		if (dx == 2 || dx == -2)
			by = dx > 0 ? page : -page;
		else
			by = dx * step;
		HorizontalScrollTo(xOffset + by);
	}
}

/* --- the mouse ------------------------------------------------------------------- */

unsigned int ScintillaRISCOS::NowMs() const noexcept {
	return static_cast<unsigned int>(RiscOS::NowNs() / 1000000u);
}

namespace {

bool Held(int internal) noexcept {
	long r = 0;
	(void)_swix(OS_Byte, _INR(0, 1) | _OUT(1), 121L, static_cast<long>(internal ^ 0x80), &r);
	return (r & 0xFF) == 0xFF;
}

}

KeyMod ScintillaRISCOS::Modifiers() const noexcept {
	KeyMod m = KeyMod::Norm;
	if (Held(0)) m = m | KeyMod::Shift;
	if (Held(1)) m = m | KeyMod::Ctrl;
	if (Held(2)) m = m | KeyMod::Alt;
	return m;
}

void ScintillaRISCOS::EndClick() {
	if (clickDown && !dragging) {
		clickDown = false;
		ButtonUpWithModifiers(lastPoint, NowMs(), lastMods);
	}
}

void ScintillaRISCOS::Click(const int32_t *block) {
	const int32_t buttons = block[2];
	const Point pt = ClientPoint(block[0], block[1]);
	KeyMod mods = Modifiers();
	if (!hasFocus)
		(void)_swix(Wimp_SetCaretPosition, _INR(0, 5), static_cast<long>(window), -1L, 0L, 0L, 1L << 25, 0L);
	if (buttons & 2)                                   /* Menu: the program's */
		return;
	if (buttons & (0x40 | 0x10)) {                     /* a drag: Select or Adjust */
		if (!clickDown) {
			if (buttons & 0x10)
				mods = mods | KeyMod::Shift;
			ButtonDownWithModifiers(pt, NowMs(), mods);
		}
		clickDown = true;
		dragging = true;
		lastPoint = pt;
		lastMods = mods;
		int32_t box[10] = { window, 7, block[0], block[1], block[0], block[1],
				    -0x7FFFFFFF, -0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF };
		(void)_swix(Wimp_DragBox, _IN(1), box);
		return;
	}
	EndClick();
	if (buttons & (0x400 | 4 | 0x100 | 1)) {
		if (buttons & (0x100 | 1))                 /* Adjust extends, as in Edit */
			mods = mods | KeyMod::Shift;
		ButtonDownWithModifiers(pt, NowMs(), mods);
		clickDown = true;
		lastPoint = pt;
		lastMods = mods;
	}
}

void ScintillaRISCOS::PointerMoved() {
	if (!dragging)
		return;
	int32_t p[5];
	if (_swix(Wimp_GetPointerInfo, _IN(1), p) != nullptr)
		return;
	const Point pt = ClientPoint(p[0], p[1]);
	if (pt.x != lastPoint.x || pt.y != lastPoint.y) {
		lastPoint = pt;
		ButtonMoveWithModifiers(pt, NowMs(), lastMods);
	}
}

void ScintillaRISCOS::DragEnd() {
	if (!dragging)
		return;
	PointerMoved();
	dragging = false;
	clickDown = false;
	ButtonUpWithModifiers(lastPoint, NowMs(), lastMods);
}

void ScintillaRISCOS::SetMouseCapture(bool on) {
	captured = on;
}

bool ScintillaRISCOS::HaveMouseCapture() {
	return captured;
}

void ScintillaRISCOS::StartDrag() {
	/* Moving a selection within the view: Scintilla drops it on release.
	 * Dragging it out to another program is the data transfer protocol
	 * (2b). */
	inDragDrop = DragDrop::dragging;
}

/* --- keys and focus -------------------------------------------------------------- */

bool ScintillaRISCOS::Key(int code) {
	const KeyMod held = Modifiers();
	const bool shift = (static_cast<int>(held) & static_cast<int>(KeyMod::Shift)) != 0;
	const bool ctrl = (static_cast<int>(held) & static_cast<int>(KeyMod::Ctrl)) != 0;
	Keys key;
	KeyMod mods;
	if (RiscOSKeyToScintilla(code, shift, ctrl, key, mods)) {
		bool consumed = false;
		utf8Pending.clear();
		KeyDownWithModifiers(key, mods, &consumed);
		return consumed || code < 32 || code == 127 || (code >= 0x180 && code < 0x200);
	}
	if (code >= 32 && code < 256 && code != 127) {
		/* The alphabet: UTF8 (OS_Byte 71 says 111) sends a character's
		 * bytes one Key_Pressed each; Latin 1 sends one code. */
		long alphabet = 0;
		(void)_swix(OS_Byte, _INR(0, 1) | _OUT(1), 71L, 127L, &alphabet);
		if (code < 0x80) {
			utf8Pending.clear();
			const char c = static_cast<char>(code);
			InsertCharacter(std::string_view(&c, 1), CharacterSource::DirectInput);
		} else if ((alphabet & 0xFF) == 111) {
			if (code >= 0xC0)
				utf8Pending.assign(1, static_cast<char>(code));
			else if (!utf8Pending.empty())
				utf8Pending += static_cast<char>(code);
			if (!utf8Pending.empty() &&
			    static_cast<int>(utf8Pending.size()) ==
				    UTF8BytesOfLead[static_cast<unsigned char>(utf8Pending[0])]) {
				InsertCharacter(utf8Pending, CharacterSource::DirectInput);
				utf8Pending.clear();
			}
		} else {
			char u[2] = { static_cast<char>(0xC0 | (code >> 6)), static_cast<char>(0x80 | (code & 0x3F)) };
			InsertCharacter(std::string_view(u, 2), CharacterSource::DirectInput);
		}
		return true;
	}
	return false;
}

void ScintillaRISCOS::Focus(bool on) {
	hasFocus = on;
	SetFocusState(on);
}

void ScintillaRISCOS::ModeChanged() {
	RiscOS::ReadMode();
	ReadState();
	InvalidateStyleRedraw();
	ChangeSize();
	extentPending = true;
}

/* --- idle work ------------------------------------------------------------------- */

bool ScintillaRISCOS::SetIdle(bool on) {
	idleOn = on;
	return true;
}

void ScintillaRISCOS::RunIdle() {
	if (idleOn && !Idle())
		idleOn = false;
	Flush();
}

void ScintillaRISCOS::QueueIdleWork(WorkItems items, Sci::Position upTo) {
	Editor::QueueIdleWork(items, upTo);
	idleWorkPending = true;
}

/* --- the clipboard (ScintillaRISCOS.h) ---------------------------------------- */

void ScintillaRISCOS::Copy() {
	if (!sel.Empty()) {
		SelectionText st;
		CopySelectionRange(&st);
		CopyToClipboard(st);
	}
}

void ScintillaRISCOS::CopyToClipboard(const SelectionText &selectedText) {
	clipboard.assign(selectedText.Data(), selectedText.Length());
	if (onCopy)
		onCopy(clipboard);
}

void ScintillaRISCOS::Paste() {
	if (onPaste && onPaste(this))
		return;
	PasteText(clipboard);
}

void ScintillaRISCOS::PasteText(std::string_view text) {
	if (text.empty() || pdoc->IsReadOnly())
		return;
	UndoGroup ug(pdoc);
	ClearSelection(multiPasteMode == MultiPaste::Each);
	InsertPasteShape(text, PasteShape::stream);
	EnsureCaretVisible();
}

void ScintillaRISCOS::ClaimSelection() {}

/* --- the rest of ScintillaBase --------------------------------------------------- */

void ScintillaRISCOS::NotifyChange() {}

void ScintillaRISCOS::NotifyParent(NotificationData scn) {
	if (onNotify)
		onNotify(scn);
}

std::unique_ptr<CaseFolder> ScintillaRISCOS::CaseFolderForEncoding() {
	if (pdoc->dbcsCodePage == CpUtf8)
		return std::make_unique<CaseFolderUnicode>();
	return Editor::CaseFolderForEncoding();
}

std::string ScintillaRISCOS::CaseMapString(const std::string &s, CaseMapping caseMapping) {
	if (s.empty() || caseMapping == CaseMapping::same)
		return s;
	if (pdoc->dbcsCodePage == CpUtf8) {
		std::string mapped(s.length() * maxExpansionCaseConversion, 0);
		const size_t n = CaseConvertString(mapped.data(), mapped.length(), s.c_str(), s.length(),
						   caseMapping == CaseMapping::upper ? CaseConversion::upper : CaseConversion::lower);
		mapped.resize(n);
		return mapped;
	}
	return Editor::CaseMapString(s, caseMapping);
}

void ScintillaRISCOS::CreateCallTipWindow(PRectangle) {
	if (!callTip) {
		callTip = std::make_unique<RiscOSPopup>();
		callTip->paint = [this](Surface *s, PRectangle) { ct.PaintCT(s); };
		callTip->click = [this](Point pt, int) {
			ct.MouseClick(pt);
			CallTipClick();
			Flush();
		};
	}
	ct.wCallTip = static_cast<RiscOSView *>(callTip.get());
}

void ScintillaRISCOS::AddToPopUp(const char *, int, bool) {}

std::string ScintillaRISCOS::UTF8FromEncoded(std::string_view encoded) const {
	if (IsUnicodeMode())
		return std::string(encoded);
	std::string out;                                   /* Latin 1 */
	for (unsigned char c : encoded) {
		if (c < 0x80)
			out += static_cast<char>(c);
		else {
			out += static_cast<char>(0xC0 | (c >> 6));
			out += static_cast<char>(0x80 | (c & 0x3F));
		}
	}
	return out;
}

std::string ScintillaRISCOS::EncodedFromUTF8(std::string_view utf8) const {
	if (IsUnicodeMode())
		return std::string(utf8);
	std::string out;
	for (size_t i = 0; i < utf8.size(); i++) {
		const unsigned char c = static_cast<unsigned char>(utf8[i]);
		if (c < 0x80)
			out += static_cast<char>(c);
		else if ((c & 0xE0) == 0xC0 && i + 1 < utf8.size()) {
			const unsigned int cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu);
			out += cp < 0x100 ? static_cast<char>(cp) : '?';
			i++;
		} else {
			out += '?';
			while (i + 1 < utf8.size() && (static_cast<unsigned char>(utf8[i + 1]) & 0xC0) == 0x80)
				i++;
		}
	}
	return out;
}

sptr_t ScintillaRISCOS::DefWndProc(Message, uptr_t, sptr_t) {
	return 0;
}
