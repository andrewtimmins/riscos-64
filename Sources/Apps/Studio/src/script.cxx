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

/* script.cxx: !Studio -script <file>: the program worked by a list of
 * clicks and keys instead of by a person, on a real machine, so that
 * what is on the screen can be checked (a screenshot after each step)
 * before anybody is asked to try it (Doc.Plans.DevTools 11.6).
 *
 * Nothing here calls the program's own routines: a click is a Mouse_Click
 * event sent to the window with Wimp_SendMessage, so it comes back from
 * Wimp_Poll and goes down the same path as a person's; the same for keys
 * and menu choices.  The pointer is not moved, so the script can run
 * while somebody is using the machine.  What it cannot do is prove that
 * the Wimp would have sent the click to that window (something on top of
 * it): the screenshot is for that.
 *
 * One line is run each fifth of a second.  What is asked about goes to
 * the report, <file>-out.  The lines (numbers decimal, or &hex):
 *
 *   tool <command>            click the toolbar button that runs it
 *   tab <n> | tabclose <n>    click a tab, or its cross
 *   side <row> [menu]         click a row of the folder list (-1: heading)
 *   strip <n>                 click a panel's name
 *   click <window> <x> <y> [<buttons> [<icon>]]
 *                             in a window by name (frame, side, editor,
 *                             tab, palette...) or handle: x, y from the
 *                             top left of its work area, y downwards
 *   bar [menu]                click the icon on the icon bar
 *   wheel <window> <notches>  the wheel over a pane ("panel": the panel
 *                             in front): an extended Scroll_Request,
 *                             as WindowScroll sends; positive is up
 *   barclick <window> <percent>
 *                             click that pane's scroll bar (ours:
 *                             wimp.h) that far down it
 *   menu <a> [<b>...]         choose from the menu that is open
 *   warn <x> <y> <a> [<b>...] the pointer over that item's arrow: its box
 *                             opens as its submenu at x, y on the screen
 *   sub <x> <y> <path>        open a submenu (path 4 or 3.10) at x, y
 *   menuplace                 where the menu was opened, into the report
 *   boxclick <box> <icon> [<buttons>]   an icon of save, close, quitbox
 *   boxkey <box> <code>       a key to one of them
 *   savename <text>           the save box's name, as if typed
 *   template <file> <name> <x> <y> [fileicon <n> <hex type> <name icon> <text>]
 *                             a window from a Templates file, opened there
 *   boxat <x> <y>             where a box that opens "by the pointer" goes
 *   ask                       what a box is asking, into the report
 *   menuclose
 *   key <code> | type <text>  to the window with the caret
 *   do <command>              a command by its id, as the palette runs it
 *   drop <path> [<window>]    Message_DataLoad, as a drag from the Filer
 *   help <window> <x> <y>     Message_HelpRequest; the reply is reported
 *   open <x0> <y0> <x1> <y1>  move and size the frame
 *   wait <centiseconds>
 *   rest <command> | off      as if the pointer rested on that toolbar button
 *   shot <leaf>               *ScreenShot (RemoteDebug.s) beside the script: the screen now
 *   state                     what is showing, into the report
 *   say <text>                into the report
 *   quit
 *
 * and whatever verbs the parts have registered (the Designer's: p_design).
 */

#include "studio.h"
#include "wimp.h"

extern "C" {
#include "appspace.h"
}

namespace script {

namespace {

std::vector<std::string> lines;
size_t at = 0;
long due = 0;
bool running = false;
std::string reportFile;
std::vector<bool (*)(const std::vector<std::string> &, std::string &)> verbs;

long Now() {
	long t = 0;
	(void)_swix(OS_ReadMonotonicTime, _OUT(0), &t);
	return t;
}

long Number(const std::string &s) {
	if (s.empty())
		return 0;
	if (s[0] == '&')
		return static_cast<long>(strtoul(s.c_str() + 1, nullptr, 16));
	return strtol(s.c_str(), nullptr, 0);
}

int32_t Window(const std::string &name) {
	const int32_t named = frame::WindowNamed(name);
	if (named != 0)
		return named;
	return static_cast<int32_t>(Number(name));
}

void Click(int32_t window, int x, int y, int buttons, int icon) {
	int32_t b[8] = { x, y, buttons, window, icon, 0, 0, 0 };
	if (window == -2)
		(void)_swix(Wimp_SendMessage, _INR(0, 3), 6L, b, -2L, static_cast<long>(icon));
	else
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 6L, b, static_cast<long>(window));
}

/* A place in a window's work area (y downwards) on the screen. */
bool OnScreen(int32_t window, int wx, int wy, int *x, int *y) {
	wimp::State s {};
	if (!wimp::GetState(window, s))
		return false;
	*x = s.x0 - s.sx + wx;
	*y = s.y1 - s.sy - wy;
	return true;
}

void Key(int code) {
	int32_t caret[6] = {};
	if (_swix(Wimp_GetCaretPosition, _IN(1), caret) != nullptr || caret[0] <= 0) {
		Say("key: no window has the caret");
		return;
	}
	int32_t b[8] = { caret[0], caret[1], caret[2], caret[3], caret[4], caret[5], code, 0 };
	(void)_swix(Wimp_SendMessage, _INR(0, 2), 8L, b, static_cast<long>(caret[0]));
}

void Drop(const std::string &path, int32_t window) {
	int32_t b[64] = {};
	int type = 0, filetype = 0xFFF;
	long size = 0;
	(void)FileInfo(path, &type, &size, &filetype);
	wimp::State s {};
	(void)wimp::GetState(window, s);
	b[0] = 256;
	b[4] = 3;                                       /* Message_DataLoad */
	b[5] = window;
	b[6] = -1;
	b[7] = (s.x0 + s.x1) / 2;
	b[8] = (s.y0 + s.y1) / 2;
	b[9] = static_cast<int32_t>(size);
	b[10] = type == 2 ? (path.find(".!") != std::string::npos ? 0x2000 : 0x1000) : filetype;
	snprintf(reinterpret_cast<char *>(b + 11), 200, "%s", path.c_str());
	(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, static_cast<long>(taskHandle));
}

void Run(const std::string &line) {
	std::vector<std::string> w;
	size_t i = 0;
	while (i < line.size()) {
		while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
			i++;
		size_t e = i;
		while (e < line.size() && line[e] != ' ' && line[e] != '\t')
			e++;
		if (e > i)
			w.push_back(line.substr(i, e - i));
		i = e;
	}
	if (w.empty() || w[0][0] == '#' || w[0][0] == '|')
		return;
	const std::string &v = w[0];
	auto arg = [&](size_t n) { return n < w.size() ? w[n] : std::string(); };
	const std::string rest = line.size() > v.size() + 1 ? line.substr(line.find(v) + v.size() + 1) : std::string();
	int x = 0, y = 0;
	/* a place given as +n, +n is from the top left of the menu that is
	 * open: n to the right and n down */
	auto place = [&](size_t n, bool isY) {
		const std::string a = arg(n);
		int mx = 0, my = 0;
		wimp::MenuPlace(&mx, &my);
		if (!a.empty() && a[0] == '+')
			return isY ? my - static_cast<int>(Number(a.substr(1))) : mx + static_cast<int>(Number(a.substr(1)));
		return static_cast<int>(Number(a));
	};
	if (v == "wait") {
		due = Now() + Number(arg(1));
	} else if (v == "tool" || v == "tab" || v == "tabclose" || v == "strip") {
		const bool tool = v == "tool";
		if (frame::PlaceOf(tool ? arg(1) : v, tool ? 0 : static_cast<int>(Number(arg(1))), &x, &y))
			Click(frame::Handle(), x, y, 4, -1);
		else
			Say(v + " " + arg(1) + ": not there");
	} else if (v == "side") {
		if (frame::PlaceOf("side", static_cast<int>(Number(arg(1))), &x, &y))
			Click(frame::WindowNamed("side"), x, y, arg(2) == "menu" ? 2 : 4, -1);
		else
			Say("side: the folder list is not open");
	} else if (v == "click") {
		const int32_t win = Window(arg(1));
		if (win != 0 && OnScreen(win, static_cast<int>(Number(arg(2))), static_cast<int>(Number(arg(3))), &x, &y))
			Click(win, x, y, w.size() > 4 ? static_cast<int>(Number(arg(4))) : 4, w.size() > 5 ? static_cast<int>(Number(arg(5))) : -1);
		else
			Say("click " + arg(1) + ": no such window open");
	} else if (v == "wheel") {
		const int32_t win = Window(arg(1));
		wimp::State s {};
		if (win != 0 && wimp::GetState(win, s)) {
			int32_t b[10] = { win, s.x0, s.y0, s.x1, s.y1, s.sx, s.sy, s.behind, 0, static_cast<int32_t>(Number(arg(2)) * 4) };
			(void)_swix(Wimp_SendMessage, _INR(0, 2), 10L, b, static_cast<long>(win));
		} else
			Say("wheel " + arg(1) + ": no such window open");
	} else if (v == "barclick") {
		const int32_t bar = wimp::BarOf(Window(arg(1)));
		wimp::State s {};
		if (bar != 0 && wimp::GetState(bar, s))
			Click(bar, (s.x0 + s.x1) / 2, s.y1 - static_cast<int>((s.y1 - s.y0) * Number(arg(2)) / 100) - 2, 4, -1);
		else
			Say("barclick " + arg(1) + ": it has no scroll bar open");
	} else if (v == "bar") {
		int32_t st[10] = { -2, barIconHandle };
		(void)_swix(Wimp_GetIconState, _IN(1), st);
		Click(-2, (st[2] + st[4]) / 2, 40, arg(1) == "menu" ? 2 : 4, barIconHandle);
	} else if (v == "menu") {
		int32_t b[12];
		size_t k = 0;
		for (; k + 1 < w.size() && k < 10; k++)
			b[k] = static_cast<int32_t>(Number(w[k + 1]));
		b[k] = -1;
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 9L, b, static_cast<long>(taskHandle));
	} else if (v == "warn") {
		/* the pointer over a menu item's arrow: Message_MenuWarning as
		 * the Wimp sends it, the submenu to open at x, y on the screen */
		int32_t b[64] = {};
		size_t k = 0;
		b[0] = 64;
		b[4] = 0x400C0;
		b[5] = 1;
		b[6] = place(1, false);
		b[7] = place(2, true);
		for (; k + 3 < w.size() && k < 8; k++)
			b[8 + k] = static_cast<int32_t>(Number(w[k + 3]));
		b[8 + k] = -1;
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, static_cast<long>(taskHandle));
	} else if (v == "sub") {
		wimp::MenuSub(arg(3), place(1, false), place(2, true));
	} else if (v == "menuplace") {
		wimp::MenuPlace(&x, &y);
		Say("menu at " + std::to_string(x) + "," + std::to_string(y) + " item height " + std::to_string(wimp::MenuItemHeight()));
	} else if (v == "boxclick") {
		/* an icon of one of the boxes (save, close, quitbox): Select, or
		 * the buttons given */
		const int32_t win = Window(arg(1));
		if (win != 0)
			Click(win, 0, 0, w.size() > 3 ? static_cast<int>(Number(arg(3))) : 4, static_cast<int>(Number(arg(2))));
		else
			Say("boxclick " + arg(1) + ": not made");
	} else if (v == "savename") {
		/* what would be typed into the save box's name */
		if (shell::saveWin != 0) {
			snprintf(shell::saveName, 256, "%s", arg(1).c_str());
			int32_t st[4] = { shell::saveWin, 1, 0, 0 };
			(void)_swix(Wimp_SetIconState, _IN(1), st);
		}
	} else if (v == "boxkey") {
		int32_t b[8] = { Window(arg(1)), -1, 0, 0, 0, 0, static_cast<int32_t>(Number(arg(2))), 0 };
		if (b[0] != 0)
			(void)_swix(Wimp_SendMessage, _INR(0, 2), 8L, b, static_cast<long>(b[0]));
	} else if (v == "template") {
		/* a window out of any Templates file, opened at x, y: another
		 * program's box as this machine's Wimp draws it, to set ours
		 * beside.  "fileicon <n> <type> <name icon> <text>" does to it
		 * what RISC_OSLib's c.fileicon does to a save box's icon. */
		long windowBytes = 0, indirectBytes = 0, position = 0, handle = 0;
		char wanted[12];
		snprintf(wanted, sizeof wanted, "%s", arg(2).c_str());
		if (_swix(Wimp_OpenTemplate, _IN(1), arg(1).c_str()) != nullptr) {
			Say("template: no such file");
			return;
		}
		if (_swix(Wimp_LoadTemplate, _INR(1, 6) | _OUT(1) | _OUT(2) | _OUT(6), 0L, 0L, 0L, -1L, wanted, 0L, &windowBytes,
			  &indirectBytes, &position) == nullptr && windowBytes > 0 && position != 0) {
			char *window = static_cast<char *>(appspace_malloc(static_cast<size_t>(windowBytes)));
			char *work = static_cast<char *>(appspace_malloc(static_cast<size_t>(indirectBytes) + 4));
			snprintf(wanted, sizeof wanted, "%s", arg(2).c_str());
			if (window != nullptr && work != nullptr &&
			    _swix(Wimp_LoadTemplate, _INR(1, 6), window, work, work + indirectBytes, -1L, wanted, 0L) == nullptr)
				(void)_swix(Wimp_CreateWindow, _IN(1) | _OUT(0), window, &handle);
			if (handle != 0) {
				const int32_t *def = reinterpret_cast<const int32_t *>(window);
				const int wd = def[2] - def[0], ht = def[3] - def[1];
				x = static_cast<int>(Number(arg(3)));
				y = static_cast<int>(Number(arg(4)));
				if (arg(5) == "fileicon") {
					struct { int32_t window, icon; int32_t box[4]; uint32_t flags; uint32_t data[3]; } st = {};
					st.window = static_cast<int32_t>(handle);
					st.icon = static_cast<int32_t>(Number(arg(6)));
					if (_swix(Wimp_GetIconState, _IN(1), &st) == nullptr) {
						struct { int32_t window; int32_t box[4]; uint32_t flags; uint32_t data[3]; } ic = {};
						int32_t del[2] = { st.window, st.icon };
						ic.window = st.window;
						memcpy(ic.box, st.box, sizeof ic.box);
						ic.flags = (st.flags & ~1u) | 2u | 0x100u;
						memcpy(ic.data, st.data, sizeof ic.data);
						snprintf(reinterpret_cast<char *>(static_cast<uintptr_t>(st.data[0])), 12, "file_%s", arg(7).c_str());
						ic.data[1] = 1;
						(void)_swix(Wimp_DeleteIcon, _IN(1), del);
						(void)_swix(Wimp_CreateIcon, _INR(0, 1), 0L, &ic);
					}
					struct { int32_t window, icon; int32_t box[4]; uint32_t flags; uint32_t data[3]; } nm = {};
					nm.window = static_cast<int32_t>(handle);
					nm.icon = static_cast<int32_t>(Number(arg(8)));
					if (_swix(Wimp_GetIconState, _IN(1), &nm) == nullptr && (nm.flags & 0x100u))
						snprintf(reinterpret_cast<char *>(static_cast<uintptr_t>(nm.data[0])), nm.data[2], "%s", arg(9).c_str());
				}
				int32_t open[8] = { static_cast<int32_t>(handle), x, y - ht, x + wd, y, 0, 0, -1 };
				(void)_swix(Wimp_OpenWindow, _IN(1), open);
				Say("template " + arg(2) + ": window " + std::to_string(handle) + ", " + std::to_string(wd) + " by " + std::to_string(ht));
			}
		} else
			Say("template: no window " + arg(2));
		(void)_swix(Wimp_CloseTemplate, 0);
	} else if (v == "nocaret") {
		shell::testNoCaret = arg(1) != "off";
	} else if (v == "boxat") {
		shell::boxAtX = static_cast<int>(Number(arg(1)));
		shell::boxAtY = static_cast<int>(Number(arg(2)));
	} else if (v == "ask") {
		Say("asking: " + shell::AskText());
	} else if (v == "menuclose") {
		wimp::MenuClose();
	} else if (v == "key") {
		Key(static_cast<int>(Number(arg(1))));
	} else if (v == "type") {
		for (char c : rest)
			Key(static_cast<unsigned char>(c));
	} else if (v == "do") {
		if (!RunCommand(arg(1).c_str()))
			frame::Do(arg(1).c_str());
	} else if (v == "drop") {
		Drop(arg(1), w.size() > 2 ? Window(arg(2)) : frame::Handle());
	} else if (v == "help") {
		const int32_t win = Window(arg(1));
		int32_t b[64] = {};
		if (win != 0 && OnScreen(win, static_cast<int>(Number(arg(2))), static_cast<int>(Number(arg(3))), &x, &y)) {
			b[0] = 40;
			b[4] = 0x502;
			b[5] = x;
			b[6] = y;
			b[8] = win;
			b[9] = -1;
			(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, static_cast<long>(taskHandle));
		}
	} else if (v == "open") {
		int32_t b[8] = { frame::Handle(), static_cast<int32_t>(Number(arg(1))), static_cast<int32_t>(Number(arg(2))),
				 static_cast<int32_t>(Number(arg(3))), static_cast<int32_t>(Number(arg(4))), 0, 0, -1 };
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 2L, b, static_cast<long>(b[0]));
	} else if (v == "rest") {
		/* as if the pointer rested on a toolbar button (the tip): "rest
		 * off" lets the real pointer say again */
		if (arg(1) == "off")
			frame::FakePointer(0, 0, 0);
		else if (frame::PlaceOf(arg(1), 0, &x, &y))
			frame::FakePointer(frame::Handle(), x, y);
		else if (w.size() > 3 && OnScreen(Window(arg(1)), static_cast<int>(Number(arg(2))), static_cast<int>(Number(arg(3))), &x, &y))
			frame::FakePointer(Window(arg(1)), x, y);
	} else if (v == "shot") {
		/* the screen as it is now, a sprite file beside the script */
		const std::string to = Parent(reportFile) + "." + arg(1);
		if (_swix(OS_CLI, _IN(0), ("ScreenShot " + to).c_str()) != nullptr)
			Say("shot " + arg(1) + ": *ScreenShot failed");
		else
			Say("shot " + arg(1));
	} else if (v == "state") {
		Say(frame::Describe());
	} else if (v == "say") {
		Say(rest);
	} else if (v == "quit") {
		quitNow = true;
	} else {
		std::string report;
		for (auto verb : verbs)
			if (verb(w, report)) {
				if (!report.empty())
					Say(report);
				return;
			}
		Say("not understood: " + line);
	}
}

}

void Register(bool (*verb)(const std::vector<std::string> &, std::string &)) { verbs.push_back(verb); }

void Say(const std::string &line) {
	if (reportFile.empty())
		return;
	std::string all;
	(void)FileRead(reportFile, all, nullptr);
	all += line;
	if (all.empty() || all.back() != '\n')
		all += '\n';
	(void)FileWrite(reportFile, all, 0xFFF);
}

void Start(const std::string &file) {
	std::string text;
	if (!FileRead(file, text, nullptr))
		return;
	size_t i = 0;
	while (i < text.size()) {
		size_t e = text.find_first_of("\r\n", i);
		if (e == std::string::npos)
			e = text.size();
		lines.push_back(text.substr(i, e - i));
		i = e + 1;
	}
	reportFile = file + "-out";
	(void)FileWrite(reportFile, std::string(), 0xFFF);
	running = !lines.empty();
	due = Now() + 100;
}

bool Running() { return running; }

void Tick() {
	if (!running || Now() - due < 0)
		return;
	if (at >= lines.size()) {
		running = false;
		Say("end");
		return;
	}
	due = Now() + 20;
	Run(lines[at++]);
}

}
