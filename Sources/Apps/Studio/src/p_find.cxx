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

/* p_find.cxx: find in folder (Doc.Plans.DevTools 10.6, "Search"): the
 * Search panel.  The words are typed in the line at its top (Return
 * searches; the box beside it is "match case"), the matches are listed
 * by file below, and a click opens the place.
 *
 * The search runs on a worker thread (OS_Thread: osthread.h, never
 * pthreads; 10.4), which by osthread.h's rule calls no malloc and no
 * stdio.  So the window's thread gives it all it needs before it
 * starts: the names of the folder's files in one block, a buffer a file
 * is loaded into (OS_File 16; a file that does not fit is passed over
 * and counted), and a fixed table for the matches.  The worker calls
 * only SWIs and the string functions, and says it has finished with
 * studio_wake.  One search at a time: a new one stops the one running
 * and starts when that has said so. */

#include "studio.h"
#include "mono.h"
#include "../parts/panel.h"

extern "C" {
#include "osthread.h"
}

namespace {

constexpr int ROW = 44, TOP = 76;
constexpr size_t MAX_HITS = 2000, MAX_FILE = 2u << 20, HIT_TEXT = 120;

struct Hit {
	uint32_t file, line, column;
	char text[HIT_TEXT];
};

struct Job {
	char query[256];
	size_t queryLength;
	bool matchCase;
	char *names;                    /* each ended by 0, the last by two */
	uint32_t files;
	char *buffer;                   /* MAX_FILE + 1 bytes */
	Hit *hits;                      /* MAX_HITS */
	volatile uint32_t found, searched, skipped;
	volatile bool stop, more;
	osthread_t thread;
};

Job *running = nullptr, *shown = nullptr;
bool again = false, matchCase = false;
int32_t win = 0, queryIcon = -1;
int panelW = 0, panelH = 0;
char query[256];
struct Row {
	int hit;                        /* -1: a file's heading */
	uint32_t file, count;
};
std::vector<Row> rows;
std::vector<const char *> fileNames;    /* into shown->names */
extern const studio_panel findPanel;

uint32_t Rgb(const char *name, uint32_t otherwise) {
	const long c = studio_theme_colour(name);
	return c < 0 ? otherwise : static_cast<uint32_t>(c);
}

/* --- the worker: SWIs and the string functions only ------------------------------ */

inline char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

const char *FindIn(const char *line, size_t length, const Job &j) {
	if (j.queryLength == 0 || length < j.queryLength)
		return nullptr;
	const char first = j.matchCase ? j.query[0] : Lower(j.query[0]);
	for (size_t i = 0; i + j.queryLength <= length; i++) {
		if ((j.matchCase ? line[i] : Lower(line[i])) != first)
			continue;
		size_t k = 1;
		while (k < j.queryLength && (j.matchCase ? line[i + k] : Lower(line[i + k])) == j.query[k])
			k++;
		if (k == j.queryLength)
			return line + i;
	}
	return nullptr;
}

void SearchFile(Job &j, uint32_t index, const char *name) {
	long type = 0, length = 0;
	if (_swix(OS_File, _INR(0, 1) | _OUT(0) | _OUT(4), 17L, name, &type, &length) != nullptr || type != 1)
		return;
	if (length <= 0 || static_cast<size_t>(length) > MAX_FILE) {
		if (length > 0)
			j.skipped = j.skipped + 1;
		return;
	}
	if (_swix(OS_File, _INR(0, 3), 16L, name, j.buffer, 0L) != nullptr)
		return;
	const size_t size = static_cast<size_t>(length);
	/* not text: a 0 near its start */
	if (memchr(j.buffer, 0, std::min<size_t>(size, 1024)) != nullptr)
		return;
	j.searched = j.searched + 1;
	uint32_t line = 1;
	size_t at = 0;
	while (at < size && !j.stop) {
		const char *start = j.buffer + at;
		const char *end = static_cast<const char *>(memchr(start, '\n', size - at));
		size_t n = end != nullptr ? static_cast<size_t>(end - start) : size - at;
		const size_t next = at + n + 1;
		if (n > 0 && start[n - 1] == '\r')
			n--;
		const char *hit = FindIn(start, n, j);
		if (hit != nullptr) {
			const uint32_t k = j.found;
			if (k >= MAX_HITS) {
				j.more = true;
				return;
			}
			Hit &h = j.hits[k];
			h.file = index;
			h.line = line;
			h.column = static_cast<uint32_t>(hit - start) + 1;
			/* the line from its first word, cut to fit */
			size_t lead = 0;
			while (lead < n && (start[lead] == ' ' || start[lead] == '\t'))
				lead++;
			const size_t copy = std::min(n - lead, HIT_TEXT - 1);
			memcpy(h.text, start + lead, copy);
			h.text[copy] = 0;
			for (size_t c = 0; c < copy; c++)
				if (h.text[c] == '\t')
					h.text[c] = ' ';
			j.found = k + 1;
		}
		line++;
		at = next;
	}
}

void Done(void *data);

void Worker(void *data) {
	Job &j = *static_cast<Job *>(data);
	const char *name = j.names;
	if (!j.matchCase)
		for (size_t i = 0; i < j.queryLength; i++)
			j.query[i] = Lower(j.query[i]);
	for (uint32_t i = 0; i < j.files && !j.stop && !j.more; i++) {
		SearchFile(j, i, name);
		name += strlen(name) + 1;
	}
	studio_wake(Done, &j);
}

/* --- the window's thread --------------------------------------------------------- */

void FreeJob(Job *j) {
	if (j == nullptr)
		return;
	free(j->names);
	free(j->buffer);
	free(j->hits);
	free(j);
}

void Layout() {
	rows.clear();
	fileNames.clear();
	if (shown != nullptr) {
		const char *name = shown->names;
		for (uint32_t i = 0; i < shown->files; i++) {
			fileNames.push_back(name);
			name += strlen(name) + 1;
		}
		for (uint32_t i = 0; i < shown->found; i++) {
			const Hit &h = shown->hits[i];
			if (rows.empty() || rows.back().file != h.file)
				rows.push_back({ -1, h.file, 0 });
			rows.push_back({ static_cast<int>(i), h.file, 0 });
		}
		uint32_t *count = nullptr;
		for (Row &r : rows) {
			if (r.hit < 0) {
				count = &r.count;
				continue;
			}
			if (count != nullptr)
				(*count)++;
		}
	}
	studio_panel_badge(&findPanel, shown != nullptr && shown->found > 0 ? static_cast<int>(shown->found) : -1);
	if (win != 0) {
		const int eh = std::max(panelH, TOP + static_cast<int>(rows.size() + 1) * ROW);
		wimp::SetExtent(win, 4096, eh);
		wimp::ForceRedraw(win, 0, -eh, 4096, 0);
	}
}

void Start();

void Done(void *data) {
	Job *j = static_cast<Job *>(data);
	if (j != running)
		return;
	running = nullptr;
	if (j->stop) {
		FreeJob(j);
		if (again)
			Start();
		return;
	}
	FreeJob(shown);
	shown = j;
	Layout();
	char text[160];
	uint32_t files = 0;
	for (const Row &r : rows)
		files += r.hit < 0;
	snprintf(text, sizeof text, "%s%u match%s in %u file%s%s", j->more ? "The first " : "", static_cast<unsigned>(j->found),
		 j->found == 1 ? "" : "es", static_cast<unsigned>(files), files == 1 ? "" : "s",
		 j->skipped > 0 ? " (files over 2 MB were not searched)" : "");
	studio_status(text);
}

void Start() {
	again = false;
	if (running != nullptr) {
		running->stop = true;
		again = true;
		return;
	}
	const std::string folder = frame::Folder();
	if (folder.empty()) {
		studio_status("Open a folder first: this searches its files");
		return;
	}
	if (query[0] == 0) {
		studio_status("Type what to find, then Return");
		return;
	}
	const std::vector<std::string> &files = frame::FolderFiles();
	size_t bytes = 1;
	for (const std::string &f : files)
		bytes += folder.size() + 1 + f.size() + 1;
	Job *j = static_cast<Job *>(calloc(1, sizeof(Job)));
	if (j == nullptr)
		return;
	j->names = static_cast<char *>(malloc(bytes));
	j->buffer = static_cast<char *>(malloc(MAX_FILE + 1));
	j->hits = static_cast<Hit *>(malloc(MAX_HITS * sizeof(Hit)));
	if (j->names == nullptr || j->buffer == nullptr || j->hits == nullptr) {
		FreeJob(j);
		studio_status("There is not the memory to search");
		return;
	}
	char *at = j->names;
	for (const std::string &f : files) {
		const std::string full = folder + "." + f;
		memcpy(at, full.c_str(), full.size() + 1);
		at += full.size() + 1;
	}
	*at = 0;
	j->files = static_cast<uint32_t>(files.size());
	snprintf(j->query, sizeof j->query, "%s", query);
	j->queryLength = strlen(j->query);
	j->matchCase = matchCase;
	running = j;
	studio_status("Searching...");
	osthread_attr_t attr = OSTHREAD_ATTR_DEFAULT;
	attr.detached = true;
	attr.name = "StudioFind";
	if (osthread_create(&j->thread, &attr, Worker, j) != nullptr) {
		running = nullptr;
		FreeJob(j);
		studio_status("The search could not be started");
	}
}

void Go(int row) {
	if (shown == nullptr || row < 0 || row >= static_cast<int>(rows.size()))
		return;
	const Row &r = rows[static_cast<size_t>(row)];
	if (r.hit < 0) {
		studio_open_at(fileNames[r.file], 0, 0);
		return;
	}
	const Hit &h = shown->hits[r.hit];
	studio_open_at(fileNames[h.file], static_cast<int>(h.line), static_cast<int>(h.column));
}

/* The field is the Wimp's to draw: the Wimp's colours nearest the
 * theme's for a field and its text. */
void IconTheme() {
	wimp::IconColours(win, queryIcon, Rgb("paneltext", 0), Rgb("input", 0xFFFFFF));
}

int32_t Create(void *) {
	static char valid[] = "Pptr_write";
	win = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL, 3, 4096, 4096, 255);
	if (win == 0)
		return 0;
	struct { int32_t window, x0, y0, x1, y1; uint32_t flags; uint32_t data[3]; } ic = {};
	long handle = -1;
	ic.window = win;
	ic.x0 = 16; ic.y0 = -68; ic.x1 = 900; ic.y1 = -12;
	ic.flags = 0x1u | 0x4u | 0x10u | 0x20u | 0x100u | (15u << 12) | (7u << 24);
	ic.data[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(query));
	ic.data[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(valid));
	ic.data[2] = sizeof query;
	if (_swix(Wimp_CreateIcon, _INR(0, 1) | _OUT(0), 0L, &ic, &handle) == nullptr)
		queryIcon = static_cast<int32_t>(handle);
	IconTheme();
	return win;
}

void Draw(int32_t *b) {
	const uint32_t back = Rgb("panel", 0xFFFFFF), fore = Rgb("paneltext", 0), accent = Rgb("accent", 0),
		       dim = Rgb("linenumbers", 0x707070);
	mono::Redraw(win, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
		wimp::Fill(cx0, cy0, cx1, cy1, back);
		/* match case: a box and its name, right of the line */
		wimp::Fill(ox + 924, oy - 54, ox + 952, oy - 26, fore);
		wimp::Fill(ox + 928, oy - 50, ox + 948, oy - 30, back);
		if (matchCase)
			wimp::Fill(ox + 932, oy - 46, ox + 944, oy - 34, accent);
		wimp::Text(ox + 968, oy - 40, "Match case", fore, back);
		if (shown == nullptr) {
			wimp::Text(ox + 16, oy - TOP - ROW / 2, "Find in the folder: type the words above, then Return", dim, back);
			return;
		}
		const int top = std::max(0, (oy - TOP - cy1) / ROW), bottom = (oy - TOP - cy0) / ROW;
		for (int r = top; r <= bottom && r < static_cast<int>(rows.size()); r++) {
			const Row &row = rows[static_cast<size_t>(r)];
			const int mid = oy - TOP - r * ROW - ROW / 2;
			if (row.hit < 0) {
				char head[700];
				const size_t skip = frame::Folder().size() + 1;
				const char *name = fileNames[row.file];
				snprintf(head, sizeof head, "%s   (%u)", strlen(name) > skip ? name + skip : name, static_cast<unsigned>(row.count));
				wimp::Text(ox + 16, mid, head, accent, back);
				continue;
			}
			const Hit &h = shown->hits[row.hit];
			char where[24];
			snprintf(where, sizeof where, "%u", static_cast<unsigned>(h.line));
			wimp::Text(ox + 48, mid, where, dim, back);
			wimp::Text(ox + 160, mid, wimp::Fit(h.text, std::max(200, panelW - 220)).c_str(), fore, back);
		}
	});
}

bool Owns(void *, int32_t w) { return w != 0 && w == win; }

bool Event(void *, int reason, int32_t *b) {
	switch (reason) {
	case 1:
		Draw(b);
		return true;
	case 2:
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	case 6: {
		wimp::State s {};
		if ((b[2] & 2) || b[4] >= 0 || !wimp::GetState(win, s))
			return true;
		const int x = b[0] - (s.x0 - s.sx), y = (s.y1 - s.sy) - b[1];
		if (y < TOP) {
			if (x >= 916) {
				matchCase = !matchCase;
				wimp::ForceRedraw(win, 900, -TOP, 4096, 0);
			}
			return true;
		}
		Go((y - TOP) / ROW);
		return true;
	}
	case 8:
		if (b[6] == 13)
			Start();
		else {
			const Command *c = b[6] >= 0x180 ? CommandForKey(b[6]) : nullptr;
			if (c != nullptr)
				c->run();
			else
				(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(b[6]));
		}
		return true;
	default:
		return false;
	}
}

void Shown(void *, bool visible, int w, int h) {
	panelW = w;
	panelH = h;
	if (visible && win != 0)
		wimp::SetExtent(win, 4096, std::max(h, TOP + static_cast<int>(rows.size() + 1) * ROW));
}

void ThemeChanged(void *) {
	IconTheme();
	if (win != 0)
		wimp::ForceRedraw(win, 0, -10000000, 4096, 0);
}

bool MayQuit(void *) {
	if (running != nullptr)
		running->stop = true;                   /* it ends at its next line; its memory goes with the task */
	return true;
}

const studio_panel findPanel = { "Search", nullptr, Create, Owns, Event, nullptr, Shown, ThemeChanged, nullptr, MayQuit };

void Open() {
	/* the selection, if it is a word or two on one line, is what to find */
	View *v = frame::Active();
	if (v != nullptr) {
		const sptr_t a = v->Send(SCI_GETSELECTIONSTART), e = v->Send(SCI_GETSELECTIONEND);
		if (e > a && e - a < 200) {
			std::string sel(static_cast<size_t>(e - a), 0);
			Sci_TextRangeFull tr = { { a, e }, sel.data() };
			v->Send(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<sptr_t>(&tr));
			if (sel.find('\n') == std::string::npos && sel.find('\r') == std::string::npos)
				snprintf(query, sizeof query, "%s", sel.c_str());
		}
	}
	studio_panel_show(&findPanel);
	if (win != 0 && queryIcon >= 0) {
		const int32_t state[4] = { win, queryIcon, 0, 0 };
		(void)_swix(Wimp_SetIconState, _IN(1), state);
		(void)_swix(Wimp_SetCaretPosition, _INR(0, 5), static_cast<long>(win), static_cast<long>(queryIcon), 0L, 0L, -1L,
			    static_cast<long>(strlen(query)));
	}
}

}

extern "C" void studio_part_find_init(void) {
	studio_panel_register(&findPanel);
	/* Shift-F4: beside F4, find in the file */
	studio_command_register("find.folder", "Find in folder...", Open, 0x194);
}

/* For the tests: the line to type in, a search as Return starts, and
 * what it found. */
extern "C" char *studio_find_query(void) { return query; }
extern "C" void studio_find_start(void) { Start(); }
extern "C" unsigned studio_find_count(void) { return shown != nullptr ? shown->found : 0; }
extern "C" void studio_find_go(int row) { Go(row); }
