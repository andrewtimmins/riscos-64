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

/* PlatRISCOS.h: Scintilla's platform layer on RISC OS (Doc.Plans.DevTools
 * 1.2).  Scintilla's coordinates are screen pixels with y down, measured
 * from the top left of the view's visible area; the screen's are OS units
 * with y up.  A pixel (x, y) is the OS unit rectangle from
 * (ox + x << xeig, oy - (y + 1) << yeig) to (ox + (x + 1) << xeig,
 * oy - y << yeig), where (ox, oy) is the visible area's top left.
 *
 *   Font     a Font Manager font found with the UTF8 encoding
 *   Surface  ColourTrans and OS_Plot for shapes, Font_Paint for text,
 *            Font_ScanString (one call per character, cached) to measure
 *   Window   a RiscOSView (below), which the editor's view implements
 */

#ifndef PLATRISCOS_H
#define PLATRISCOS_H

#include <cstdint>
#include <functional>

namespace Scintilla::Internal {

/* What Window's members ask of whoever owns the Wimp window. */
class RiscOSView {
public:
	virtual ~RiscOSView() = default;
	virtual PRectangle ViewClient() const = 0;          /* (0, 0, width, height) in pixels */
	virtual PRectangle ViewScreen() const = 0;          /* the visible area, in pixels, y down */
	virtual void ViewInvalidate(PRectangle rc) = 0;
	virtual void ViewInvalidateAll() = 0;
	virtual void ViewSetPosition(PRectangle) {}
	virtual void ViewShow(bool) {}
};

/* Where a drawing surface puts pixel (0, 0): the screen's OS units of the
 * visible area's top left, and the Wimp's clip rectangle for this pass
 * (OS units, x1 and y1 exclusive), which SetClip intersects with. */
struct RiscOSDrawTarget {
	int32_t ox = 0, oy = 0;
	int32_t clip[4] = { 0, 0, 0, 0 };
};

namespace RiscOS {

/* The mode's eigen factors and the screen's size, read again on a mode
 * change (Message_ModeChange). */
void ReadMode() noexcept;
int XEig() noexcept;
int YEig() noexcept;
int ScreenWidthPx() noexcept;
int ScreenHeightPx() noexcept;

/* Monotonic time. */
uint64_t NowNs() noexcept;

/* Counters for the measurement harness: calls, and (only while timing is
 * set, since reading the clock twice a call is not free) nanoseconds
 * spent in the Font Manager and in plotting since the last reset. */
extern bool timing;
struct Counters {
	uint64_t paintCalls, paintNs;
	uint64_t scanCalls, scanNs;
	uint64_t plotCalls, plotNs;
	uint64_t colourCalls;
	uint64_t colourClashes;                /* runs painted again: another task had changed the font colours */
};
Counters &Count() noexcept;
void ResetCounters() noexcept;

/* The graphics window (VDU 24) in OS units, x1 and y1 exclusive. */
void SetGraphicsWindow(const int32_t clip[4]) noexcept;

/* The events of the pop-up windows (the completion list, the call tip):
 * the program offers each Redraw_Window_Request (1), Open_Window_Request
 * (2), Close_Window_Request (3) and Mouse_Click (6) here first; true if
 * the window was a pop-up's and the event has been dealt with. */
bool PopupEvent(int reason, int32_t *block);

}

/* A Wimp window without furniture, above the others, that something
 * paints with a Surface: the completion list and the call tip.  It never
 * takes the caret; the keys stay the editor's. */
class RiscOSPopup : public RiscOSView {
public:
	std::function<void(Surface *, PRectangle)> paint;
	/* a click at a pixel; buttons as Mouse_Click gives them */
	std::function<void(Point, int)> click;

	RiscOSPopup();
	~RiscOSPopup() override;
	RiscOSPopup(const RiscOSPopup &) = delete;
	RiscOSPopup &operator=(const RiscOSPopup &) = delete;

	int32_t Handle() const noexcept { return window; }
	bool Shown() const noexcept { return shown; }
	void Redraw(int32_t *block, bool update);

	PRectangle ViewClient() const override;
	PRectangle ViewScreen() const override;
	void ViewInvalidate(PRectangle rc) override;
	void ViewInvalidateAll() override;
	void ViewSetPosition(PRectangle rc) override;       /* screen pixels, y down */
	void ViewShow(bool show) override;

private:
	int32_t window = 0;
	bool shown = false;
	PRectangle place;
};

}

#endif
