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

/* welcome.cxx: the Welcome tab, what the window shows when the last tab
 * has been closed (Doc.Plans.DevTools 13): things to start with, how a
 * file or a folder is opened on RISC OS (dragged, or double-clicked:
 * there is no Open, 12.2), and the folders that were open lately. */

#include "studio.h"
#include "wimp.h"
#include "../parts/tabkind.h"

namespace welcome {

namespace {

constexpr int ROW = 52, LEFT = 96, TOP = 80;
int32_t window = 0;
int instances = 0;

struct Row {
	std::string text, command, folder;
	bool heading = false, note = false;
};

std::vector<Row> Rows() {
	std::vector<Row> rows;
	rows.push_back({ "Start", "", "", true, false });
	rows.push_back({ "New file", "file.new", "", false, false });
	rows.push_back({ "New Templates file", "file.newtemplates", "", false, false });
	rows.push_back({ "New project: a program, an application, a module or a library", "project.new", "", false, false });
	rows.push_back({ "Every command, by name (F10)", "palette.commands", "", false, false });
	rows.push_back({ "", "", "", false, true });
	rows.push_back({ "Open", "", "", true, false });
	rows.push_back({ "Double-click a file, or drag it to this window or to the Studio icon.", "", "", false, true });
	rows.push_back({ "Drag a folder here to list its files at the left.", "", "", false, true });
	rows.push_back({ "", "", "", false, true });
	rows.push_back({ "Help", "", "", true, false });
	rows.push_back({ "Studio's help", "help.studio", "", false, false });
	rows.push_back({ "The SDK's guide: where to start", "help.sdk.ReadMe", "", false, false });
	const std::vector<std::string> recent = frame::RecentFolders();
	if (!recent.empty()) {
		rows.push_back({ "", "", "", false, true });
		rows.push_back({ "Recent folders", "", "", true, false });
		for (const std::string &f : recent)
			rows.push_back({ f, "", f, false, false });
	}
	return rows;
}

uint32_t Rgb(const char *name, uint32_t otherwise) {
	const long c = studio_theme_colour(name);
	return c < 0 ? otherwise : static_cast<uint32_t>(c);
}

void Redraw(int32_t *b) {
	long more = 0;
	b[0] = window;
	if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more) != nullptr)
		return;
	const uint32_t back = Rgb("background", 0xFFFFFF), ink = Rgb("text", 0x1F2328), faint = Rgb("linenumbers", 0x5F6B76),
		       accent = Rgb("accent", 0x1F5FC4);
	const std::vector<Row> rows = Rows();
	while (more != 0) {
		const int ox = b[1] - b[5], oy = b[4] - b[6];
		wimp::Fill(b[7], b[8], b[9], b[10], back);
		wimp::Text(ox + LEFT, oy - TOP / 2 - 8, "Studio", ink, back);
		wimp::Fill(ox + LEFT, oy - TOP - 2, ox + LEFT + 640, oy - TOP, Rgb("border", 0xC8CDD3));
		for (size_t i = 0; i < rows.size(); i++) {
			const Row &r = rows[i];
			const int mid = oy - TOP - 24 - static_cast<int>(i) * ROW - ROW / 2;
			if (r.text.empty())
				continue;
			if (r.heading)
				wimp::Text(ox + LEFT, mid, r.text.c_str(), faint, back);
			else if (r.note)
				wimp::Text(ox + LEFT + 24, mid, r.text.c_str(), ink, back);
			else {
				/* something to click: in the accent colour, a bullet
				 * before it */
				wimp::Dot(ox + LEFT + 8, mid, 5, accent);
				wimp::Text(ox + LEFT + 32, mid, r.text.c_str(), accent, back);
			}
		}
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more) != nullptr)
			break;
	}
}

void Click(const int32_t *b) {
	wimp::State s {};
	if ((b[2] & 5) == 0 || !wimp::GetState(window, s))
		return;
	const int y = (s.y1 - s.sy) - b[1] - TOP - 24;
	const std::vector<Row> rows = Rows();
	const int i = y < 0 ? -1 : y / ROW;
	if (i < 0 || i >= static_cast<int>(rows.size()))
		return;
	const Row r = rows[static_cast<size_t>(i)];
	if (!r.folder.empty())
		frame::OpenFolder(r.folder);
	else if (!r.command.empty()) {
		if (!RunCommand(r.command.c_str()))
			frame::Do(r.command.c_str());
	}
}

void *Open(const char *, int32_t *win) {
	if (window == 0)
		window = wimp::Create(wimp::WF_NEW, 3, 4096, 4096, 255);
	if (window == 0)
		return nullptr;
	*win = window;
	instances++;
	return &window;
}

void Close(void *) {
	instances--;
}

bool Owns(void *, int32_t w) { return w != 0 && w == window; }

bool Event(void *, int reason, int32_t *b) {
	switch (reason) {
	case 1:
		Redraw(b);
		return true;
	case 2:
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	case 6:
		Click(b);
		return true;
	default:
		return false;
	}
}

void ThemeChanged(void *) {
	if (window != 0)
		wimp::ForceRedraw(window, 0, -8192, 8192, 0);
}

const char *Title(void *) { return "Welcome"; }

const studio_tabkind kind = { "Welcome", nullptr, Open, Close, Owns, Event, nullptr, nullptr, ThemeChanged, Title, nullptr,
			      nullptr, nullptr, nullptr, nullptr };

}

void Start() {
	studio_tabkind_register(&kind);
}

void Show() {
	studio_tab_open(&kind, "");
}

bool Is(const void *k) { return k == &kind; }

}
