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

/* p_term.cxx: parts/term in the window (Doc.Plans.DevTools 9.1 Q11, 10.6
 * "Building and errors"): three panels on the library's models.
 *
 *   Terminal   the terminal sessions, one shown at a time; Menu lists
 *              them, makes another and closes one.  Keys go to the
 *              session's input line, which is drawn at the cursor.
 *   Build      the build's session: Build (make -C the folder, or the
 *              choice "buildcommand") and Run (the target "run"), each
 *              with a key; every file is saved first.
 *   Problems   what throwback and GCC's own lines said, by file: a click
 *              opens the place; each is marked in its file's margin and
 *              underlined; next and previous error have keys.
 */

#include "studio.h"
#include "mono.h"
#include "project.h"
#include "buildplan.h"
#include "../parts/panel.h"

extern "C" {
#include "term.h"
#include "git.h"
}

namespace {

constexpr int PAD = 8, ROW = 44;
constexpr int K_LEFT = 0x18C, K_RIGHT = 0x18D, K_DOWN = 0x18E, K_UP = 0x18F, K_END = 0x18B;

term_manager_t *manager = nullptr;
problems_t *probs = nullptr;
term_throwback_t *throwback = nullptr;
term_build_t *build = nullptr;
term_session_t *current = nullptr;             /* the Terminal panel's */

extern const studio_panel terminalPanel, buildPanel, problemsPanel;

uint32_t Rgb(const char *name, uint32_t otherwise) {
	const long c = studio_theme_colour(name);
	return c < 0 ? otherwise : static_cast<uint32_t>(c);
}

bool Dark() {
	const uint32_t c = Rgb("panel", 0xFFFFFF);
	return ((c >> 16) & 0xFF) * 3 + ((c >> 8) & 0xFF) * 6 + (c & 0xFF) < 1280;
}

/* The sixteen ANSI colours on a dark and on a light panel (each at least
 * 4.5 to 1 on the built-in themes' panels). */
uint32_t Ansi(unsigned n) {
	static const uint32_t dark[16] = { 0x7F8792, 0xF4777B, 0x8CD17D, 0xE5C07B, 0x7AB6FF, 0xD79BF0, 0x5CCFE6, 0xD8DEE9,
					   0x9AA3AE, 0xFF9A9E, 0xA8E69B, 0xF2D793, 0x9CC9FF, 0xE5B8F7, 0x8BE1F2, 0xFFFFFF };
	static const uint32_t light[16] = { 0x000000, 0xA1131A, 0x0B6B1D, 0x6E5600, 0x0B4FB3, 0x7A1FA2, 0x00626F, 0x555B66,
					    0x444A54, 0xB3161E, 0x0A5F1A, 0x5F4A00, 0x0A45A0, 0x6B1B8F, 0x005560, 0x1A1D21 };
	return (Dark() ? dark : light)[n & 15];
}

/* --- a session's screen in a window ---------------------------------------------- */

struct ScreenView {
	int32_t win = 0;
	term_session_t *session = nullptr;
	const studio_panel *panel = nullptr;
	bool follow = true, visible = false;
	int w = 0, h = 0;

	int ExtentH() const {
		if (session == nullptr)
			return std::max(h, 4);
		term_screen_t *sc = term_session_screen(session);
		const long lines = static_cast<long>(term_screen_end(sc) - term_screen_first(sc));
		return std::max(h, static_cast<int>(lines) * mono::Get().lineH + 2 * PAD);
	}

	int32_t Create() {
		win = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL, 10, 4096, 4096, 255);
		return win;
	}

	void Changed() {
		if (win == 0)
			return;
		const int eh = ExtentH();
		wimp::SetExtent(win, 4096, eh);
		if (follow && visible)
			mono::ScrollTo(win, -(eh - h));
		wimp::ForceRedraw(win, 0, -eh, 4096, 0);
	}

	void Show(term_session_t *s) {
		session = s;
		follow = true;
		Changed();
	}

	uint32_t Colour(uint32_t c, uint32_t normal) const {
		if (c & TERM_COLOUR_DEFAULT)
			return normal;
		if (c & TERM_COLOUR_INDEXED)
			return Ansi(c & 15);
		return c & 0xFFFFFF;
	}

	void Draw(int32_t *b) {
		const mono::Font &f = mono::Get();
		const uint32_t back = Rgb("panel", 0xFFFFFF), fore = Rgb("paneltext", 0);
		mono::Redraw(win, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
			wimp::Fill(cx0, cy0, cx1, cy1, back);
			if (session == nullptr) {
				wimp::Text(ox + PAD + 8, oy - PAD - ROW / 2,
					   panel == &buildPanel ? "Nothing has been built: Build is Ctrl-F5" : "No terminal: Menu makes one",
					   fore, back);
				return;
			}
			term_lock(manager);
			term_screen_t *sc = term_session_screen(session);
			const uint64_t first = term_screen_first(sc), end = term_screen_end(sc);
			uint64_t cursorLine = 0;
			unsigned cursorColumn = 0;
			bool cursorOn = false;
			term_screen_cursor(sc, &cursorLine, &cursorColumn, &cursorOn);
			const long top = std::max<long>(0, (oy - PAD - cy1) / f.lineH);
			const long bottom = (oy - PAD - cy0) / f.lineH;
			for (long r = top; r <= bottom && first + static_cast<uint64_t>(r) < end; r++) {
				const uint64_t serial = first + static_cast<uint64_t>(r);
				const int y0 = oy - PAD - static_cast<int>(r + 1) * f.lineH;
				unsigned length = 0;
				const term_cell_t *cells = term_screen_line(sc, serial, &length);
				unsigned c = 0;
				while (cells != nullptr && c < length) {
					/* a run in one colour and weight */
					unsigned e = c;
					std::string run;
					const term_cell_t &k = cells[c];
					while (e < length && cells[e].fg == k.fg && cells[e].bg == k.bg && cells[e].attr == k.attr && e - c < 240) {
						const uint32_t ch = cells[e].ch == 0 ? ' ' : cells[e].ch;
						if (ch < 0x80)
							run += static_cast<char>(ch);
						else if (ch < 0x800) {
							run += static_cast<char>(0xC0 | (ch >> 6));
							run += static_cast<char>(0x80 | (ch & 0x3F));
						} else if (ch < 0x10000) {
							run += static_cast<char>(0xE0 | (ch >> 12));
							run += static_cast<char>(0x80 | ((ch >> 6) & 0x3F));
							run += static_cast<char>(0x80 | (ch & 0x3F));
						} else {
							run += static_cast<char>(0xF0 | ((ch >> 18) & 7));
							run += static_cast<char>(0x80 | ((ch >> 12) & 0x3F));
							run += static_cast<char>(0x80 | ((ch >> 6) & 0x3F));
							run += static_cast<char>(0x80 | (ch & 0x3F));
						}
						e++;
					}
					uint32_t fg = Colour(k.fg, fore), bg = Colour(k.bg, back);
					if (k.attr & TERM_REVERSE)
						std::swap(fg, bg);
					const int x = ox + PAD + static_cast<int>(c) * f.cellW;
					if (bg != back)
						wimp::Fill(x, y0, x + static_cast<int>(e - c) * f.cellW, y0 + f.lineH, bg);
					mono::Paint(x, y0, run.data(), run.size(), fg, bg, (k.attr & TERM_BOLD) != 0);
					if (k.attr & TERM_UNDERLINE)
						wimp::Fill(x, y0 + 2, x + static_cast<int>(e - c) * f.cellW, y0 + 4, fg);
					c = e;
				}
				if (serial == cursorLine && term_session_state(session) != TERM_ENDED) {
					/* the line being typed, which the child has not been sent yet */
					size_t at = 0;
					const char *typed = term_input_text(session, &at);
					const int x = ox + PAD + static_cast<int>(cursorColumn) * f.cellW;
					if (typed != nullptr && *typed)
						mono::Paint(x, y0, typed, strlen(typed), fore, back);
					if (cursorOn)
						wimp::Fill(x + static_cast<int>(at) * f.cellW, y0, x + static_cast<int>(at) * f.cellW + 4,
							   y0 + f.lineH, Rgb("accent", fore));
				}
			}
			term_unlock(manager);
		});
	}

	/* A key while the window has the caret; false if it is not the
	 * terminal's to use. */
	bool Key(int code) {
		if (session == nullptr || term_session_state(session) == TERM_ENDED)
			return false;
		static const struct { int code; term_key_t key; } keys[] = {
			{ 13, TERM_KEY_ENTER }, { 8, TERM_KEY_BACKSPACE }, { 127, TERM_KEY_DELETE }, { K_LEFT, TERM_KEY_LEFT },
			{ K_RIGHT, TERM_KEY_RIGHT }, { 30, TERM_KEY_HOME }, { K_END, TERM_KEY_END }, { K_UP, TERM_KEY_UP },
			{ K_DOWN, TERM_KEY_DOWN }, { 21, TERM_KEY_CLEAR },
		};
		follow = true;
		for (const auto &k : keys)
			if (k.code == code) {
				term_input_key(session, k.key);
				Changed();
				return true;
			}
		if (code == 27) {
			term_session_escape(session);
			return true;
		}
		if (code >= 0x100)
			return false;
		if (code < 32) {
			/* Ctrl and a letter goes as it is (Ctrl-C, Ctrl-D) */
			const char c = static_cast<char>(code);
			term_session_send(session, &c, 1);
			return true;
		}
		char utf8[2];
		size_t n = 1;
		if (code < 0x80)
			utf8[0] = static_cast<char>(code);
		else {
			utf8[0] = static_cast<char>(0xC0 | (code >> 6));
			utf8[1] = static_cast<char>(0x80 | (code & 0x3F));
			n = 2;
		}
		term_input_type(session, utf8, n);
		Changed();
		return true;
	}
};

ScreenView termView, buildView;

/* --- the Problems panel ---------------------------------------------------------- */

int32_t probWin = 0;
int probW = 0, probH = 0, probSel = -1;
struct ProbRow {
	int index;                              /* a problem, or -1 for a file's heading */
	std::string file;
	unsigned count;
};
std::vector<ProbRow> probRows;

void ProblemsRows() {
	probRows.clear();
	problems_lock(probs);
	const unsigned files = problems_files(probs);
	for (unsigned f = 0; f < files; f++) {
		unsigned first = 0, count = 0;
		const char *name = problems_file(probs, f, &first, &count);
		probRows.push_back({ -1, name != nullptr ? name : "", count });
		for (unsigned i = 0; i < count; i++)
			probRows.push_back({ static_cast<int>(first + i), name != nullptr ? name : "", 0 });
	}
	problems_unlock(probs);
}

int MarkKind(problem_severity_t s) {
	return s >= PROBLEM_ERROR ? STUDIO_MARK_ERROR : s == PROBLEM_WARNING ? STUDIO_MARK_WARNING : STUDIO_MARK_INFO;
}

void ProblemsChanged(void *) {
	ProblemsRows();
	studio_marks_clear("problems", nullptr);
	problems_lock(probs);
	const unsigned n = problems_count(probs);
	for (unsigned i = 0; i < n; i++) {
		const problem_t *p = problems_at(probs, i);
		if (p != nullptr && p->severity != PROBLEM_NOTE && p->line > 0)
			studio_mark("problems", p->file, static_cast<int>(p->line), MarkKind(p->severity), p->text);
	}
	const unsigned shown = problems_count_of(probs, PROBLEM_ERROR) + problems_count_of(probs, PROBLEM_SERIOUS) +
			       problems_count_of(probs, PROBLEM_WARNING);
	problems_unlock(probs);
	studio_panel_badge(&problemsPanel, shown > 0 ? static_cast<int>(shown) : -1);
	probSel = -1;
	if (probWin != 0) {
		const int eh = std::max(probH, static_cast<int>(probRows.size()) * ROW + ROW);
		wimp::SetExtent(probWin, 4096, eh);
		wimp::ForceRedraw(probWin, 0, -eh, 4096, 0);
	}
}

/* The problem last gone to: stepping on from it starts at its own place,
 * not the caret's (a problem with no column puts the caret at column 1,
 * which is after it). */
std::string lastFile;
int lastLine = 0, lastColumn = 0;

void ProblemGo(int index) {
	char file[512];
	int line = 0, column = 0;
	problems_lock(probs);
	const problem_t *p = index >= 0 ? problems_at(probs, static_cast<unsigned>(index)) : nullptr;
	if (p != nullptr) {
		snprintf(file, sizeof file, "%s", p->file);
		line = static_cast<int>(p->line);
		column = static_cast<int>(p->column);
		studio_status(p->text);
		lastFile = file;
		lastLine = line;
		lastColumn = column;
	}
	problems_unlock(probs);
	if (p == nullptr)
		return;
	for (size_t r = 0; r < probRows.size(); r++)
		if (probRows[r].index == index)
			probSel = static_cast<int>(r);
	if (probWin != 0)
		wimp::ForceRedraw(probWin, 0, -1000000, 4096, 0);
	studio_open_at(file, line > 0 ? line : 1, column);
}

void ProblemStep(int direction) {
	int line = 0, column = 0;
	const std::string path = studio_active_path();
	View *v = frame::Active();
	if (v != nullptr) {
		const sptr_t pos = v->Send(SCI_GETCURRENTPOS);
		line = static_cast<int>(v->Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(pos))) + 1;
		column = static_cast<int>(v->Send(SCI_GETCOLUMN, static_cast<uptr_t>(pos))) + 1;
	}
	if (strcasecmp(lastFile.c_str(), path.c_str()) == 0 && lastLine == line)
		column = lastColumn;
	problems_lock(probs);
	/* from the problem at the caret if there is one in this file, else
	 * from the start or the end */
	bool here = false;
	for (unsigned i = 0; i < problems_count(probs) && !here; i++)
		here = strcasecmp(problems_at(probs, i)->file, path.c_str()) == 0;
	const int next = problems_step(probs, here ? path.c_str() : nullptr, static_cast<uint32_t>(line),
				       static_cast<uint32_t>(column), direction);
	problems_unlock(probs);
	if (next < 0)
		studio_status("There are no problems");
	else
		ProblemGo(next);
}

void DrawProblems(int32_t *b) {
	const uint32_t back = Rgb("panel", 0xFFFFFF), fore = Rgb("paneltext", 0), sel = Rgb("sidebarselection", 0xD0D8E8);
	mono::Redraw(probWin, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
		wimp::Fill(cx0, cy0, cx1, cy1, back);
		if (probRows.empty()) {
			wimp::Text(ox + 16, oy - ROW / 2, "No problems: a build's errors and warnings are listed here", fore, back);
			return;
		}
		problems_lock(probs);
		const int top = std::max(0, (oy - cy1) / ROW), bottom = (oy - cy0) / ROW;
		for (int r = top; r <= bottom && r < static_cast<int>(probRows.size()); r++) {
			const ProbRow &row = probRows[static_cast<size_t>(r)];
			const int y1 = oy - r * ROW, mid = y1 - ROW / 2;
			const uint32_t bg = r == probSel ? sel : back;
			if (r == probSel)
				wimp::Fill(cx0, y1 - ROW, cx1, y1, bg);
			if (row.index < 0) {
				char head[600];
				snprintf(head, sizeof head, "%s   (%u)", row.file.c_str(), row.count);
				wimp::Text(ox + 16, mid, head, Rgb("accent", fore), bg);
				continue;
			}
			const problem_t *p = problems_at(probs, static_cast<unsigned>(row.index));
			if (p == nullptr)
				continue;
			static const char *const kinds[] = { "note", "info", "warning", "error", "error" };
			static const char *const tokens[] = { "token comment", "token comment", "token number", "token error", "token error" };
			char where[48], text[400];
			if (p->column > 0)
				snprintf(where, sizeof where, "%u:%u", static_cast<unsigned>(p->line), static_cast<unsigned>(p->column));
			else
				snprintf(where, sizeof where, "%u", static_cast<unsigned>(p->line));
			snprintf(text, sizeof text, "%s%s%s%s", p->text, p->name != nullptr && *p->name ? "  [" : "",
				 p->name != nullptr ? p->name : "", p->name != nullptr && *p->name ? "]" : "");
			wimp::Text(ox + 48, mid, kinds[p->severity], Rgb(tokens[p->severity], fore), bg);
			wimp::Text(ox + 200, mid, where, fore, bg);
			wimp::Text(ox + 340, mid, wimp::Fit(text, std::max(200, probW - 380)).c_str(), fore, bg);
		}
		problems_unlock(probs);
	});
}

/* --- names ------------------------------------------------------------------------ */

/* GCC prints names as the build's folder sees them, Unix's way; throwback
 * gives whole RISC OS names.  One spelling, so that both are one file
 * and it can be opened. */
bool FullName(void *, const char *name, char *out, size_t size) {
	const std::string folder = studio_folder();
	if (name[0] == '/')
		return git_name_to_riscos(name, out, size);
	if (!folder.empty() && strncasecmp(name, folder.c_str(), folder.size()) == 0 && name[folder.size()] == '.') {
		const char *rest = name + folder.size() + 1;
		char swapped[512];
		if (strchr(rest, '/') == nullptr || !git_name_swap(rest, swapped, sizeof swapped))
			return false;
		return snprintf(out, size, "%s.%s", folder.c_str(), swapped) < static_cast<int>(size);
	}
	return false;
}

/* --- sessions and builds --------------------------------------------------------- */

void Output(void *, term_session_t *s, uint64_t, uint64_t) {
	if (s == termView.session)
		termView.Changed();
	if (s == buildView.session)
		buildView.Changed();
}

void State(void *, term_session_t *s, term_state_t state) {
	if (state == TERM_ENDED && s != buildView.session)
		studio_status((std::string(term_session_title(s)) + " has ended").c_str());
	Output(nullptr, s, 0, 0);
}

void Input(void *, term_session_t *s) { Output(nullptr, s, 0, 0); }

const term_events_t events = { Output, State, nullptr, nullptr, Input, nullptr };

void BuildStarted(void *, term_session_t *s) {
	buildView.Show(s);
	studio_status("Building...");
}

/* What is being run, for what the status bar says when it ends. */
std::string lastLabel = "Build";
bool runAfter = false;                          /* Run: the build is for running what it makes */
buildplan::Plan runPlan;

void PerformRun(const buildplan::Plan &p);

/* Why a build that stopped did, in plain words (make's own line is in the Build panel). */
std::string WhyFailed(unsigned errors) {
	const std::string line = term_build_why(build);
	const size_t at = line.find("No rule to make target");
	if (at != std::string::npos) {
		const size_t a = line.find('\'', at), b = a == std::string::npos ? a : line.find('\'', a + 1);
		const std::string what = b != std::string::npos ? line.substr(a, b - a + 1) : "a file";
		return "make could not find " + what + ": a source file is missing, or the Makefile names it wrongly";
	}
	if (line.find("not found") != std::string::npos || line.find("Bad command") != std::string::npos ||
	    line.find("Unknown command") != std::string::npos)
		return "a tool the build needs was not found: the SDK is not set up in this session (double-click !SDKSetup in the SDK's folder)";
	if (errors > 0)
		return std::to_string(errors) + (errors == 1 ? " error" : " errors") + ": see Problems, and click one to go to its line";
	if (!line.empty())
		return "make stopped: " + line;
	return "see the Build panel";
}

unsigned lastErrors = 0;                /* the last build's, for studio_build_failed */

void BuildFinished(void *, unsigned errors, unsigned warnings) {
	char text[200];
	const bool failed = term_build_failed(build) || errors > 0;
	lastErrors = errors;
	const bool check = lastLabel == "Check 64-bit port";
	if (check) {
		const unsigned n = errors + warnings;
		snprintf(text, sizeof text, n == 0 ? "Check finished: nothing found that 64-bit RISC OS will trip over"
						   : "Check finished: %u thing%s to look at, listed in Problems", n, n == 1 ? "" : "s");
	} else if (failed)
		snprintf(text, sizeof text, "%s failed: %s", lastLabel.c_str(), WhyFailed(errors).c_str());
	else
		snprintf(text, sizeof text, "%s finished: %u error%s, %u warning%s", lastLabel.c_str(), errors, errors == 1 ? "" : "s",
			 warnings, warnings == 1 ? "" : "s");
	studio_status(text);
	project::Forget();                       /* a command may have made the folder a project (Import DDE project) */
	buildplan::Invalidate();
	if (errors > 0 || (check && errors + warnings > 0) || (failed && !check))
		studio_panel_show(&problemsPanel);
	if (runAfter) {
		runAfter = false;
		if (!failed) {
			static buildplan::Plan *later = nullptr;
			delete later;
			later = new buildplan::Plan(runPlan);
			studio_wake([](void *p) { PerformRun(*static_cast<buildplan::Plan *>(p)); }, later);
		} else
			studio_status((std::string("Not run: ") + text).c_str());
	}
}

const term_build_events_t buildEvents = { BuildStarted, BuildFinished };

void NewTerminal() {
	term_options_t o = {};
	o.columns = 100;
	o.rows = 30;
	term_session_t *s = term_session_open(manager, &o);
	if (s == nullptr) {
		studio_status("The terminal could not be started (is the TaskWindow module loaded?)");
		return;
	}
	current = s;
	termView.Show(s);
	studio_panel_show(&terminalPanel);
	if (termView.win != 0)
		wimp::SetCaret(termView.win);
}

void CloseTerminal() {
	if (current == nullptr)
		return;
	term_session_close(current);
	current = nullptr;
	for (unsigned i = 0; i < term_session_count(manager); i++) {
		term_session_t *s = term_session_at(manager, i);
		if (s != term_build_session(build))
			current = s;
	}
	termView.Show(current);
}

std::vector<term_session_t *> Terminals() {
	std::vector<term_session_t *> out;
	for (unsigned i = 0; i < term_session_count(manager); i++) {
		term_session_t *s = term_session_at(manager, i);
		if (s != term_build_session(build))
			out.push_back(s);
	}
	return out;
}

/* Start a command in the Build panel: saved first, the SDK known, the output read for GCC's lines. */
bool Launch(const std::string &command, const std::string &where, const char *label, bool needsSdk = true) {
	if (term_build_running(build)) {
		studio_status("A build is running: stop it first (Tools > Stop)");
		return false;
	}
	if (needsSdk && !buildplan::SdkReady()) {
		/* said here, not left to make ("No rule to make target
		 * '/Makefiles/CApp'", as the board showed) */
		wimp::Report("The RiscOS-64 SDK has not been set up since the computer started: open its folder ($.Developer) in a directory display, or double-click its !SDKSetup, and try again");
		return false;
	}
	(void)RunCommand("file.saveall");
	term_build_options_t o = {};
	std::string made;
	for (const char c : command) {
		made += c;
		if (c == '%')
			made += '%';
	}
	o.folder = where.c_str();
	o.command = made.c_str();
	lastLabel = label;
	if (!term_build_start(build, &o)) {
		studio_status("The build could not be started (is the TaskWindow module loaded?)");
		return false;
	}
	studio_status((std::string(label) + " running: " + command).c_str());
	buildView.Show(term_build_session(build));
	studio_panel_show(&buildPanel);
	return true;
}

/* A program, a module or a file in a Terminal tab of its own: its output is seen, and keys reach it. */
void RunInTerminal(const std::string &name, const std::string &command) {
	term_options_t o = {};
	o.columns = 100;
	o.rows = 30;
	o.command = command.c_str();
	o.name = name.c_str();
	o.quit = false;
	term_session_t *s = term_session_open(manager, &o);
	if (s == nullptr) {
		studio_status("The program could not be started (is the TaskWindow module loaded?)");
		return;
	}
	current = s;
	termView.Show(s);
	studio_panel_show(&terminalPanel);
	studio_status(("Running " + name).c_str());
}

void PerformRun(const buildplan::Plan &p) {
	int type = 0;
	switch (p.runKind) {
	case buildplan::R_APP:
		if (!FileInfo(p.runPath, &type, nullptr, nullptr) || type != 2) {
			studio_status(("The build did not make " + p.runPath + ": see the Build panel").c_str());
			return;
		}
		(void)_swix(Wimp_StartTask, _IN(0), ("Filer_Run " + p.runPath).c_str());
		studio_status(("Started " + Leaf(p.runPath)).c_str());
		break;
	case buildplan::R_PROGRAM:
		if (!FileInfo(p.runPath, &type, nullptr, nullptr) || type != 1) {
			studio_status(("The build did not make " + p.runPath + ": see the Build panel").c_str());
			return;
		}
		RunInTerminal(Leaf(p.runPath), "Run " + p.runPath);
		break;
	case buildplan::R_MODULE:
		if (!FileInfo(p.runPath, &type, nullptr, nullptr) || type != 1) {
			studio_status(("The build did not make " + p.runPath + ": see the Build panel").c_str());
			return;
		}
		RunInTerminal("Load " + Leaf(p.runPath), "RMLoad " + p.runPath);
		break;
	case buildplan::R_BASIC:
		RunInTerminal(Leaf(p.runPath), "Run " + p.runPath);
		break;
	case buildplan::R_OBEY:
		RunInTerminal(Leaf(p.runPath), "Obey " + p.runPath);
		break;
	default:
		break;
	}
}

/* the SDK is needed for its makefiles and its compiler; a Makefile of the person's own is make's business */
bool NeedsSdk(const buildplan::Plan &p) { return !p.makefileKind.empty() || p.buildKind == buildplan::B_LONE; }

const char *Profile() { return settings.profile == "debug" ? "debug" : "release"; }

void DoBuild() {
	const buildplan::Plan &p = buildplan::Current();
	if (!p.build) {
		studio_status(p.buildWhy.c_str());
		return;
	}
	const std::string command = settings.buildCommand.empty() || p.buildKind != buildplan::B_MAKE
					    ? buildplan::BuildCommand(p, Profile()) : settings.buildCommand;
	runAfter = false;
	(void)Launch(command, p.root, "Build", NeedsSdk(p));
}

void DoRun() {
	const buildplan::Plan p = buildplan::Current();
	if (!p.run) {
		studio_status(p.runWhy.c_str());
		return;
	}
	if (p.runKind == buildplan::R_BASIC || p.runKind == buildplan::R_OBEY || !p.build) {
		(void)RunCommand("file.saveall");
		PerformRun(p);
		return;
	}
	if (p.runKind == buildplan::R_MAKE) {
		runAfter = false;
		(void)Launch(buildplan::BuildCommand(p, Profile()) + " " + (settings.runTarget.empty() ? "run" : settings.runTarget), p.root, "Run", NeedsSdk(p));
		return;
	}
	runPlan = p;
	runAfter = Launch(buildplan::BuildCommand(p, Profile()), p.root, "Build", NeedsSdk(p));
}

void DoClean() {
	const buildplan::Plan &p = buildplan::Current();
	if (!p.clean) {
		studio_status(p.cleanWhy.c_str());
		return;
	}
	runAfter = false;
	(void)Launch(buildplan::CleanCommand(p), p.root, "Clean", NeedsSdk(p));
}

void DoCheck() {
	const buildplan::Plan &p = buildplan::Current();
	if (!p.check) {
		studio_status(p.checkWhy.c_str());
		return;
	}
	runAfter = false;
	(void)Launch(buildplan::CheckCommand(p), p.root.empty() ? studio_folder() : p.root, "Check 64-bit port");
}

/* Import DDE project: ddeproject over the folder. */
void DoImport() {
	const std::string folder = studio_folder();
	if (folder.empty()) {
		studio_status("Open the DDE project's folder first");
		return;
	}
	runAfter = false;
	(void)Launch("ddeproject " + project::PosixName(folder), folder, "Import");
}

void TermMenu(void *, int item) {
	const std::vector<term_session_t *> list = Terminals();
	if (item == 0)
		NewTerminal();
	else if (item == 1)
		CloseTerminal();
	else if (item - 2 < static_cast<int>(list.size())) {
		current = list[static_cast<size_t>(item - 2)];
		termView.Show(current);
	}
}

void BuildMenu(void *, int item) {
	static const char *const ids[] = { "build.build", "build.run", "build.clean", "build.stop" };
	if (item >= 0 && item < 4)
		(void)RunCommand(ids[item]);
}

/* --- the panels ------------------------------------------------------------------ */

bool ViewEvent(ScreenView &v, int reason, int32_t *b) {
	switch (reason) {
	case 1:
		v.Draw(b);
		return true;
	case 2: {
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		/* following the output only while the bottom is in sight */
		v.follow = -b[6] + (b[4] - b[2]) >= v.ExtentH() - mono::Get().lineH;
		return true;
	}
	case 6:
		if (b[2] & 2) {
			if (&v == &termView) {
				static std::vector<std::string> names;
				static const char *items[24];
				const std::vector<term_session_t *> list = Terminals();
				names.assign({ "New terminal", current != nullptr ? "Close|" : "-Close|" });
				for (term_session_t *s : list)
					names.push_back(std::string(s == current ? ">" : "") + term_session_title(s));
				const int n = static_cast<int>(std::min<size_t>(names.size(), 24));
				for (int i = 0; i < n; i++)
					items[i] = names[static_cast<size_t>(i)].c_str();
				studio_menu("Terminal", items, n, b[0], b[1], TermMenu, nullptr);
			} else {
				static const char *const items[] = { "Build", "Run", "Clean", "Stop" };
				studio_menu("Build", items, 4, b[0], b[1], BuildMenu, nullptr);
			}
		} else
			wimp::SetCaret(v.win);
		return true;
	case 8: {
		const int code = b[6];
		if (v.Key(code))
			return true;
		const Command *c = code >= 0x180 ? CommandForKey(code) : nullptr;
		if (c != nullptr)
			c->run();
		else
			(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(code));
		return true;
	}
	default:
		return false;
	}
}

int32_t TermCreate(void *v) { return static_cast<ScreenView *>(v)->Create(); }
bool TermOwns(void *v, int32_t w) { return w != 0 && w == static_cast<ScreenView *>(v)->win; }
bool TermEvent(void *v, int reason, int32_t *b) { return ViewEvent(*static_cast<ScreenView *>(v), reason, b); }
void TermShown(void *p, bool visible, int w, int h) {
	ScreenView &v = *static_cast<ScreenView *>(p);
	v.visible = visible;
	v.w = w;
	v.h = h;
	if (visible)
		v.Changed();
}
void TermTheme(void *v) { static_cast<ScreenView *>(v)->Changed(); }

/* Messages are the library's whichever panel is in front, so one panel
 * takes them for all three. */
bool TermMessage(void *, int reason, int32_t *b) {
	const uint32_t *block = reinterpret_cast<const uint32_t *>(b);
	if (term_manager_message(manager, reason, block))
		return true;
	return reason != 19 && term_throwback_message(throwback, block);
}

bool BuildMayQuit(void *) {
	if (build == nullptr || !term_build_running(build))
		return true;
	_kernel_oserror e = { 0, "A build is running. Quit and stop it?" };
	long click = 0;
	(void)_swix(Wimp_ReportError, _INR(0, 2) | _OUT(1), &e, 0x13L, "Studio", &click);
	return click == 1;
}

int32_t ProbCreate(void *) { return probWin = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL, 3, 4096, 4096, 255); }
bool ProbOwns(void *, int32_t w) { return w != 0 && w == probWin; }
bool ProbEvent(void *, int reason, int32_t *b) {
	switch (reason) {
	case 1:
		DrawProblems(b);
		return true;
	case 2:
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	case 6: {
		wimp::State s {};
		if (!wimp::GetState(probWin, s) || (b[2] & 2))
			return true;
		const int row = ((s.y1 - s.sy) - b[1]) / ROW;
		if (row >= 0 && row < static_cast<int>(probRows.size()) && probRows[static_cast<size_t>(row)].index >= 0)
			ProblemGo(probRows[static_cast<size_t>(row)].index);
		return true;
	}
	default:
		return false;
	}
}
void ProbShown(void *, bool, int w, int h) {
	probW = w;
	probH = h;
	if (probWin != 0)
		wimp::SetExtent(probWin, 4096, std::max(h, static_cast<int>(probRows.size()) * ROW + ROW));
}
void ProbTheme(void *) {
	if (probWin != 0)
		wimp::ForceRedraw(probWin, 0, -1000000, 4096, 0);
}

const studio_panel terminalPanel = { "Terminal", &termView, TermCreate, TermOwns, TermEvent, TermMessage, TermShown,
				     TermTheme, nullptr, nullptr };
const studio_panel buildPanel = { "Build", &buildView, TermCreate, TermOwns, TermEvent, nullptr, TermShown, TermTheme,
				  nullptr, BuildMayQuit };
const studio_panel problemsPanel = { "Problems", nullptr, ProbCreate, ProbOwns, ProbEvent, nullptr, ProbShown, ProbTheme,
				     nullptr, nullptr };

void Watch(int what, const char *) {
	if (what != STUDIO_QUIT || manager == nullptr)
		return;
	term_throwback_unregister(studio_task());
	term_build_free(build);
	term_manager_free(manager);             /* every child is told to die */
	manager = nullptr;
	build = nullptr;
	termView.session = buildView.session = current = nullptr;
}

}

extern "C" void studio_part_term_init(void) {
	const int32_t task = studio_task();
	manager = term_manager_new(task, &term_port_riscos, &events, nullptr);
	probs = problems_new();
	if (manager == nullptr || probs == nullptr)
		return;
	problems_names(probs, FullName, nullptr);
	problems_watch(probs, ProblemsChanged, nullptr);
	throwback = term_throwback_new(probs);
	build = term_build_new(manager, probs, &buildEvents, nullptr);
	termView.panel = &terminalPanel;
	buildView.panel = &buildPanel;
	const char *why = nullptr;
	/* another editor has throwback: said, and left alone (Q6) */
	/* (no DDEUtils at all, "SWI not known", is nobody's business) */
	if (!term_throwback_register(task, &why) && why != nullptr && strstr(why, "not known") == nullptr)
		studio_status((std::string("Throwback is not ours: ") + why).c_str());
	studio_panel_register(&terminalPanel);
	studio_panel_register(&buildPanel);
	studio_panel_register(&problemsPanel);
	/* Ctrl-F5 and Shift-Ctrl-F5, Ctrl-F9 and Shift-Ctrl-F9, Ctrl-F10:
	 * keys Edit leaves alone (commands.cxx) */
	studio_command_register("build.build", "Build: make in the project's folder (or compile a lone C file)", DoBuild, 0x1A5);
	studio_command_register("build.run", "Run: build, then run what was made; a BASIC or Obey file is run as it is", DoRun, 0x1B5);
	studio_command_register("build.clean", "Clean: remove what the build made (make clean)", DoClean, 0);
	/* The SDK's portcheck over the folder: GCC-form lines, so what it finds is listed in
	 * Problems like a compiler's (Doc.SDK 16-PortingOldApps) */
	studio_command_register("build.portcheck", "Check 64-bit port: portcheck over the project's C and assembler sources, results in Problems",
				DoCheck, 0);
	/* A DDE-style Makefile (AMU's) made into one of the SDK's, which is what makes a folder
	 * a project (Doc.SDK 17-FromTheDDE); the old one is kept as Makefile.dde */
	studio_command_register("project.importdde", "Import a DDE project: ddeproject turns the folder's Makefile into the SDK's form",
				DoImport, 0);
	studio_command_register("build.stop", "Stop the build", [] { if (build != nullptr) term_build_stop(build); }, 0);
	studio_command_register("problem.next", "Next problem", [] { ProblemStep(1); }, 0x1A9);
	studio_command_register("problem.previous", "Previous problem", [] { ProblemStep(-1); }, 0x1B9);
	studio_command_register("problem.clear", "Clear the problems",
				[] { problems_clear(probs, PROBLEM_FROM_THROWBACK | PROBLEM_FROM_BUILD); }, 0);
	studio_command_register("term.new", "New terminal", NewTerminal, 0x1EA);
	studio_command_register("term.close", "Close the terminal", CloseTerminal, 0);
	studio_command_register("panel.terminal", "Show the terminal", [] { studio_panel_show(&terminalPanel); }, 0);
	studio_command_register("panel.build", "Show the build's output", [] { studio_panel_show(&buildPanel); }, 0);
	studio_command_register("panel.problems", "Show the problems", [] { studio_panel_show(&problemsPanel); }, 0);
	studio_command_register("panel.hide", "Hide the panels", [] { studio_panel_hide(); }, 0);
	studio_watch(Watch);
}

/* For the tests: the models. */
extern "C" problems_t *studio_term_problems(void) { return probs; }
extern "C" term_manager_t *studio_term_manager(void) { return manager; }
extern "C" term_build_t *studio_term_build(void) { return build; }

bool studio_build_running() { return build != nullptr && term_build_running(build); }
bool studio_build_failed() { return build != nullptr && (term_build_failed(build) || lastErrors > 0); }
