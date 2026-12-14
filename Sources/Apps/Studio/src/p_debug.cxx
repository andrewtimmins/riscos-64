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

/* p_debug.cxx: the Debug panel (Doc.Plans.DevTools G12; design
 * Backups/debugger/Debugger.md, studio-debug.png), on DebugLib, the same
 * engine as !Debug.
 *
 * Debug on the toolbar (Ctrl-F5) builds the project with the Debug
 * profile if it needs it and starts what Run would start under the
 * debugger, stopped at main.  Breakpoints are set by a click in the
 * margin beside a line (Ctrl-F9 at the caret); the line the program has
 * stopped at is marked with an arrow and a tint, and the file is opened
 * there.  The panel has the moving buttons (Continue, Pause, Stop, Step
 * over Ctrl-F10, Step in Ctrl-F11, Step out Ctrl-Shift-F11, Run to the
 * caret, Open in Debug) and three columns: the stack, the variables (a
 * tree: a click on an arrow opens a structure, an array or a pointer)
 * and the watches or breakpoints.  Open in Debug hands the program to
 * !Debug (Message_DebugSession &83204), for its own windows. */

#include <set>

#include "studio.h"
#include "wimp.h"
#include "mono.h"
#include "buildplan.h"
#include "project.h"
#include "../parts/panel.h"

extern "C" {
#include "debuglib.h"
#include "filenames.h"
}

namespace {

constexpr int ROW = 40, HEAD = 40;
constexpr int Message_DebugSession = 0x83204;

const toolbar::Button tools[] = {
	{ "dcontinue", "debug.start", "Continue. Starts the program under the debugger, or lets it carry on (Ctrl-F5)", false },
	{ "dpause", "debug.pause", "Pause. Stops the program where it is", false },
	{ "dstop", "debug.stop", "Stop. Ends the program", false },
	{ "dover", "debug.over", "Step over. To the next line, over any call (Ctrl-F10)", true },
	{ "din", "debug.in", "Step in. To the next line, into a call (Ctrl-F11)", false },
	{ "dout", "debug.out", "Step out. Back to the caller (Ctrl-Shift-F11)", false },
	{ "dcursor", "debug.cursor", "Run to the caret. Carries on to the line the caret is on", false },
	{ "dopen", "debug.handover", "Open in Debug. Hands the program to !Debug, with its own windows", true },
};
constexpr int TOOLS = static_cast<int>(sizeof tools / sizeof tools[0]);

int32_t win = 0;
int panelW = 0, panelH = 0;
dl_session *session = nullptr;
dl_image *image = nullptr;
std::string imagePath;
bool pendingBuild = false, toMain = false;
int mainBp = -1, frameShown = 0, rightTab = 0;
std::vector<std::string> watches;
std::set<std::string> opened;

struct Row {
	int indent = 0;
	char arrow = 0;
	std::string name, type, value, path;
	int tag = 0;
	bool mark = false;
};
std::vector<Row> stackRows, varRows, rightRows;

extern const studio_panel debugPanel;

uint32_t Rgb(const char *name, uint32_t otherwise) {
	const long c = studio_theme_colour(name);
	return c < 0 ? otherwise : static_cast<uint32_t>(c);
}

/* The compiler writes a source's POSIX name into the debug information
 * (/FatFS/HardDisc/Proj/c/main); the editor's tabs have RISC OS names
 * (FatFS::HardDisc.$.Proj.c.main).  Each way: */
std::string RiscosName(const char *posix) {
	char buf[1024];
	int type = 0;
	if (posix != nullptr && posix[0] == '/' && filename_to_riscos(posix, buf, sizeof buf, &type) == 0)
		return buf;
	return posix != nullptr ? posix : "";
}

std::string PosixName(const char *riscos) {
	char buf[1024];
	if (riscos != nullptr && riscos[0] != '/' && filename_to_posix(riscos, buf, sizeof buf) == 0)
		return buf;
	return riscos != nullptr ? riscos : "";
}

/* --- the marks in the editor ------------------------------------------------------ */

void Marks() {
	studio_marks_clear("debug", nullptr);
	if (session == nullptr)
		return;
	for (unsigned i = 0; i < dl_break_count(session); i++) {
		const dl_breakpoint *b = dl_break_get(session, i);
		if (b->kind == DL_BP_LINE)
			studio_mark("debug", RiscosName(b->where).c_str(), static_cast<int>(b->line),
				    b->enabled ? STUDIO_MARK_BREAKPOINT : STUDIO_MARK_BREAKPOINT_OFF, "Breakpoint");
	}
	const char *file = nullptr;
	unsigned line = 0;
	if (dl_session_state(session) == DL_STATE_STOPPED && dl_session_where(session, frameShown, &file, &line)) {
		const std::string name = RiscosName(file);
		studio_mark("debug", name.c_str(), static_cast<int>(line), STUDIO_MARK_CURRENT, dl_session_status(session));
		studio_mark("debug", name.c_str(), static_cast<int>(line), STUDIO_MARK_CURRENT_LINE, "");
	}
}

/* --- the rows --------------------------------------------------------------------- */

void ValueRows(std::vector<Row> &rows, dl_scope *sc, const std::string &name, const std::string &path,
	       const dl_value *v, int indent) {
	Row r;
	char buf[400];
	const unsigned n = dl_children(sc, v);
	r.indent = indent;
	r.arrow = n == 0 ? 0 : opened.count(path) ? 'v' : '>';
	r.name = name;
	dl_type_name(sc->img, v->type, buf, sizeof buf);
	r.type = buf;
	dl_format(sc, v, buf, sizeof buf);
	r.value = buf;
	r.path = path;
	rows.push_back(r);
	if (r.arrow == 'v' && indent < 8 && rows.size() < 1000)
		for (unsigned i = 0; i < n && i < 200; i++) {
			char cname[96];
			dl_value c;
			if (!dl_child(sc, v, i, cname, sizeof cname, &c))
				break;
			ValueRows(rows, sc, cname, path + (cname[0] == '[' ? "" : ".") + cname, &c, indent + 1);
		}
}

void Fill() {
	stackRows.clear();
	varRows.clear();
	rightRows.clear();
	if (session == nullptr)
		return;
	const bool stopped = dl_session_state(session) == DL_STATE_STOPPED;
	if (stopped) {
		dl_frame f[64];
		const int n = dl_session_stack(session, f, 64);
		for (int i = 0; i < n; i++) {
			Row r;
			const uint64_t look = i == 0 ? f[i].pc : f[i].pc - 1;
			uint64_t off = 0;
			const char *fn = dl_function_of(image, look, nullptr, nullptr);
			if (fn == nullptr)
				fn = dl_symbol_of(image, look, &off);
			r.name = fn != nullptr ? fn : "?";
			const char *file;
			unsigned line;
			if (dl_session_where(session, i, &file, &line)) {
				const char *leaf = strrchr(file, '/');
				r.value = std::string(leaf ? leaf + 1 : file) + " " + std::to_string(line);
			} else
				r.value = "(no source)";
			r.tag = i;
			r.mark = i == frameShown;
			stackRows.push_back(r);
		}
		dl_scope sc;
		if (dl_session_scope(session, frameShown, &sc)) {
			const char *names[256];
			std::vector<dl_value> vals(256);
			const unsigned k = dl_variables(&sc, false, names, vals.data(), 256);
			for (unsigned i = 0; i < k && i < 256; i++)
				ValueRows(varRows, &sc, names[i], names[i], &vals[i], 0);
			if (rightTab == 0)
				for (size_t i = 0; i < watches.size(); i++) {
					Row r;
					dl_value v;
					char buf[400];
					r.name = watches[i];
					r.tag = static_cast<int>(i);
					if (dl_evaluate(&sc, watches[i].c_str(), &v)) {
						dl_format(&sc, &v, buf, sizeof buf);
						r.value = buf;
					} else
						r.value = v.text;
					rightRows.push_back(r);
				}
		}
	}
	if (rightTab == 0) {
		Row add;
		add.name = "Click to watch an expression";
		add.tag = -1;
		rightRows.push_back(add);
	} else
		for (unsigned i = 0; i < dl_break_count(session); i++) {
			const dl_breakpoint *b = dl_break_get(session, i);
			Row r;
			const char *leaf = strrchr(b->where, '/');
			r.name = b->kind == DL_BP_LINE ? std::string(leaf ? leaf + 1 : b->where) + ", line " + std::to_string(b->line)
						       : std::string(b->where);
			r.value = std::to_string(b->hits);
			r.tag = b->id;
			r.mark = b->enabled;
			rightRows.push_back(r);
		}
}

void Changed() {
	Fill();
	Marks();
	if (session != nullptr) {
		studio_status_item("debug", dl_session_status(session), "debug.panel");
		const char *file;
		unsigned line;
		if (dl_session_state(session) == DL_STATE_STOPPED && dl_session_where(session, frameShown, &file, &line))
			studio_open_at(RiscosName(file).c_str(), static_cast<int>(line), 1);
	}
	if (win != 0)
		wimp::ForceRedraw(win, 0, -10000000, 4096, 0);
}

/* --- starting --------------------------------------------------------------------- */

/* A file's date stamp (centiseconds since 1900), or 0 if it is not there
 * or has none. */
uint64_t Stamp(const std::string &name) {
	long type = 0, load = 0, exec = 0;
	if (_swix(OS_File, _INR(0, 1) | _OUT(0) | _OUTR(2, 3), 17L, name.c_str(), &type, &load, &exec) != nullptr || type != 1)
		return 0;
	if ((static_cast<uint32_t>(load) & 0xFFF00000u) != 0xFFF00000u)
		return 0;
	return (static_cast<uint64_t>(static_cast<uint32_t>(load) & 0xFFu) << 32) | static_cast<uint32_t>(exec);
}

std::string ImageOf(const buildplan::Plan &p) {
	if (p.runKind == buildplan::R_APP)
		return p.runPath + ".!RunImage";
	return p.runPath;
}

void End() {
	if (session != nullptr) {
		if (dl_session_state(session) == DL_STATE_RUNNING || dl_session_state(session) == DL_STATE_STOPPED)
			dl_session_kill(session);
		dl_session_free(session);
		session = nullptr;
	}
	if (image != nullptr) {
		dl_image_close(image);
		image = nullptr;
	}
	studio_marks_clear("debug", nullptr);
	studio_status_item("debug", "", nullptr);
}

void Begin() {
	char err[256];
	dl_transport t;
	End();
	if ((image = dl_image_open(imagePath.c_str(), err, sizeof err)) == nullptr) {
		frame::Status(err);
		return;
	}
	if (!dl_transport_local(&t, err, sizeof err)) {
		frame::Status(err);
		return;
	}
	session = dl_session_new(image, &t);
	if (!dl_session_run(session, nullptr, err, sizeof err)) {
		frame::Status(std::string("Debug: ") + err);
		End();
		return;
	}
	studio_panel_show(&debugPanel);
	mainBp = dl_break_function(session, "main", err, sizeof err);
	toMain = mainBp >= 0 && dl_session_continue(session);
	Changed();
}

void Start() {
	if (session != nullptr && dl_session_state(session) == DL_STATE_STOPPED) {
		(void)dl_session_continue(session);
		Changed();
		return;
	}
	const buildplan::Plan &p = buildplan::Current();
	if (!p.run || (p.runKind != buildplan::R_APP && p.runKind != buildplan::R_PROGRAM)) {
		frame::Status("Debug: " + (p.run ? std::string("only a program or an application can be debugged") : p.runWhy));
		return;
	}
	imagePath = ImageOf(p);
	/* Built for debugging first: the Debug profile, and Build. */
	if (settings.profile != "debug")
		project::SetProfile("debug");
	/* Built since the source last changed (and saved): no build again. */
	const uint64_t made = Stamp(imagePath), changed = Stamp(p.subject);
	const bool fresh = made != 0 && changed != 0 && made >= changed && !frame::IsModified(p.subject);
	if (p.build && !fresh && studio_command("build.build")) {
		pendingBuild = true;
		frame::Status("Debug: building with the Debug profile first");
		return;
	}
	Begin();
}

bool Idle(void *) {
	if (pendingBuild && !studio_build_running()) {
		pendingBuild = false;
		if (studio_build_failed())
			frame::Status("Debug: the build failed; see Problems");
		else
			Begin();
	}
	if (session != nullptr && dl_session_state(session) == DL_STATE_RUNNING && dl_session_poll(session, 10)) {
		frameShown = 0;
		if (toMain && dl_session_state(session) == DL_STATE_STOPPED) {
			toMain = false;
			(void)dl_break_remove(session, mainBp);
		}
		Changed();
	}
	return session != nullptr && dl_session_state(session) == DL_STATE_RUNNING;
}

/* --- the commands ----------------------------------------------------------------- */

void Move(bool (*fn)(dl_session *)) {
	if (session == nullptr || !fn(session))
		return;
	frameShown = 0;
	Changed();
}

void CmdContinue() { Start(); }
void CmdPause() {
	if (session != nullptr)
		(void)dl_session_pause(session);
}
void CmdStop() {
	End();
	Changed();
}
void CmdOver() { Move(dl_session_step_over); }
void CmdIn() { Move(dl_session_step_in); }
void CmdOut() { Move(dl_session_step_out); }

/* The caret's line in the file in front. */
bool CaretLine(std::string &path, int &line) {
	View *v = frame::Active();
	const char *p = studio_active_path();
	if (v == nullptr || p == nullptr || *p == 0)
		return false;
	path = p;
	line = static_cast<int>(v->Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(v->Send(SCI_GETCURRENTPOS)))) + 1;
	return true;
}

void CmdCursor() {
	std::string path;
	int line;
	if (session != nullptr && CaretLine(path, line) && dl_session_run_to(session, path.c_str(), static_cast<unsigned>(line))) {
		frameShown = 0;
		Changed();
	}
}

bool ToggleAt(const char *path, int line) {
	if (session == nullptr)
		return false;
	char err[200];
	const std::string posix = PosixName(path);
	const int id = dl_break_at_line(session, posix.c_str(), static_cast<unsigned>(line));
	if (id >= 0)
		(void)dl_break_remove(session, id);
	else if (dl_break_line(session, posix.c_str(), static_cast<unsigned>(line), err, sizeof err) < 0)
		frame::Status(err);
	Changed();
	return true;
}

void CmdToggle() {
	std::string path;
	int line;
	if (CaretLine(path, line))
		(void)ToggleAt(path.c_str(), line);
}

/* Open in Debug: the program let go here and taken by !Debug, which
 * attaches to it and shows it in its own windows. */
void CmdHandOver() {
	if (session == nullptr)
		return;
	const unsigned task = dl_session_task(session);
	const std::string path = imagePath;
	if (dl_session_state(session) == DL_STATE_STOPPED)
		dl_session_detach(session);
	dl_session_free(session);
	session = nullptr;
	dl_image_close(image);
	image = nullptr;
	studio_marks_clear("debug", nullptr);
	int32_t b[64] = {};
	b[3] = 0;
	b[4] = Message_DebugSession;
	b[5] = static_cast<int32_t>(task);
	snprintf(reinterpret_cast<char *>(&b[6]), 200, "%s", path.c_str());
	b[0] = static_cast<int32_t>((24 + path.size() + 1 + 3) & ~3u);
	(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, 0L);
	/* !Debug not running: start it, attaching. */
	char cmd[400];
	snprintf(cmd, sizeof cmd, "Run <Debug$Dir>.!Run -attach %u %s", task, path.c_str());
	(void)_swix(Wimp_StartTask, _IN(0), cmd);
	Changed();
}

/* --- the window ------------------------------------------------------------------- */

int State(int i) {
	const int st = session != nullptr ? dl_session_state(session) : DL_STATE_IDLE;
	const std::string c = tools[i].command;
	if (c == "debug.start")
		return st == DL_STATE_RUNNING ? toolbar::OFF : toolbar::NORMAL;
	if (c == "debug.pause")
		return st == DL_STATE_RUNNING ? toolbar::NORMAL : toolbar::OFF;
	if (c == "debug.stop" || c == "debug.handover")
		return st == DL_STATE_RUNNING || st == DL_STATE_STOPPED ? toolbar::NORMAL : toolbar::OFF;
	return st == DL_STATE_STOPPED ? toolbar::NORMAL : toolbar::OFF;
}

int32_t Create(void *) {
	win = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL, 3, 4096, 4096, 255);
	return win;
}

void Column(int ox, int oy, int x0, int x1, const char *title, const std::vector<Row> &rows, uint32_t fore, uint32_t back,
	    uint32_t dim, bool tree, int cy0, int cy1) {
	(void)cy0;
	(void)cy1;
	wimp::Text(ox + x0 + 16, oy - toolbar::H - HEAD / 2, title, fore, back);
	int y = oy - toolbar::H - HEAD;
	const int nameW = tree ? (x1 - x0) * 45 / 100 : (x1 - x0) * 55 / 100;
	for (const Row &r : rows) {
		const int mid = y - ROW / 2;
		int x = ox + x0 + 16 + r.indent * 24;
		if (r.mark)
			wimp::Fill(ox + x0 + 4, y - ROW + 2, ox + x1 - 4, y - 2, Rgb("sidebarselection", 0xD0E4FF));
		if (r.arrow == '>') {
			wimp::Fill(x + 4, mid - 8, x + 8, mid + 8, dim);
			wimp::Fill(x + 8, mid - 4, x + 12, mid + 4, dim);
			x += 24;
		} else if (r.arrow == 'v') {
			wimp::Fill(x, mid + 2, x + 16, mid + 6, dim);
			wimp::Fill(x + 4, mid - 4, x + 12, mid + 2, dim);
			x += 24;
		}
		wimp::Text(x, mid, wimp::Fit(r.name, std::max(60, nameW - (x - ox - x0))).c_str(), r.tag == -1 ? dim : fore,
			   r.mark ? Rgb("sidebarselection", 0xD0E4FF) : back);
		/* values, addresses and places in the editor's fixed-width font */
		{
			const mono::Font &f = mono::Get();
			const size_t room = static_cast<size_t>(std::max(4, (x1 - x0 - nameW - 16) / std::max(4, f.cellW)));
			std::string v = r.value;
			if (v.size() > room)
				v = v.substr(0, room - 3) + "...";
			mono::Paint(ox + x0 + nameW, mid - f.lineH / 2, v.c_str(), v.size(), fore,
				    r.mark ? Rgb("sidebarselection", 0xD0E4FF) : back);
		}
		y -= ROW;
	}
}

void Draw(int32_t *b) {
	const uint32_t back = Rgb("panel", 0xFFFFFF), fore = Rgb("paneltext", 0), dim = Rgb("linenumbers", 0x707070),
		       line = Rgb("border", 0xC8CDD3);
	long more = 0;
	if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more) != nullptr)
		return;
	const int w = std::max(panelW, 1200), c1 = w * 26 / 100, c2 = w * 66 / 100;
	while (more != 0) {
		const int ox = b[1] - b[5], oy = b[4] - b[6];
		wimp::Fill(b[7], b[8], b[9], b[10], back);
		toolbar::Draw(tools, TOOLS, ox, oy, w, State, 0, 0);
		if (session != nullptr) {
			const char *st = dl_session_status(session);
			wimp::Text(ox + toolbar::Width(tools, TOOLS) + 16, oy - toolbar::H / 2,
				   wimp::Fit(st, std::max(100, w - toolbar::Width(tools, TOOLS) - 32)).c_str(), dim, back);
		} else
			wimp::Text(ox + toolbar::Width(tools, TOOLS) + 16, oy - toolbar::H / 2,
				   "Debug (Ctrl-F5) builds for debugging and starts the program, stopped at main", dim, back);
		wimp::Fill(ox + c1, b[8], ox + c1 + 2, oy - toolbar::H, line);
		wimp::Fill(ox + c2, b[8], ox + c2 + 2, oy - toolbar::H, line);
		Column(ox, oy, 0, c1, "Stack", stackRows, fore, back, dim, false, b[8], b[10]);
		Column(ox, oy, c1, c2, "Variables", varRows, fore, back, dim, true, b[8], b[10]);
		Column(ox, oy, c2, w, rightTab == 0 ? "Watches  |  Breakpoints" : "Breakpoints  |  Watches",
		       rightRows, fore, back, dim, false, b[8], b[10]);
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more) != nullptr)
			break;
	}
}

bool Owns(void *, int32_t w) { return w != 0 && w == win; }

void WatchTyped(const std::string &text) {
	if (!text.empty())
		watches.push_back(text);
	Changed();
}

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
		if (!wimp::GetState(win, s))
			return true;
		const int x = b[0] - (s.x0 - s.sx), y = (s.y1 - s.sy) - b[1];
		if (y < toolbar::H) {
			const int i = toolbar::Hit(tools, TOOLS, x, y);
			if (i >= 0 && State(i) != toolbar::OFF)
				(void)studio_command(tools[i].command);
			return true;
		}
		const int w = std::max(panelW, 1200), c1 = w * 26 / 100, c2 = w * 66 / 100;
		if (y < toolbar::H + HEAD) {
			if (x >= c2) {
				rightTab = 1 - rightTab;
				Changed();
			}
			return true;
		}
		const int row = (y - toolbar::H - HEAD) / ROW;
		if (x < c1) {
			if (row >= 0 && row < static_cast<int>(stackRows.size())) {
				frameShown = stackRows[static_cast<size_t>(row)].tag;
				Changed();
			}
		} else if (x < c2) {
			if (row >= 0 && row < static_cast<int>(varRows.size())) {
				const Row &r = varRows[static_cast<size_t>(row)];
				if (r.arrow != 0) {
					if (opened.count(r.path))
						opened.erase(r.path);
					else
						opened.insert(r.path);
					Changed();
				}
			}
		} else if (row >= 0 && row < static_cast<int>(rightRows.size())) {
			const Row &r = rightRows[static_cast<size_t>(row)];
			if (rightTab == 0 && r.tag == -1) {
				/* the expression from the selection in the editor, as Find takes it */
				View *v = frame::Active();
				std::string sel;
				if (v != nullptr) {
					const sptr_t a = v->Send(SCI_GETSELECTIONSTART), e = v->Send(SCI_GETSELECTIONEND);
					if (e > a && e - a < 200) {
						sel.assign(static_cast<size_t>(e - a), 0);
						Sci_TextRangeFull tr = { { a, e }, sel.data() };
						v->Send(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<sptr_t>(&tr));
					}
				}
				if (sel.empty())
					frame::Status("Debug: select an expression in the editor, then click here to watch it");
				else
					WatchTyped(sel);
			} else if (rightTab == 0 && (b[2] & 1) != 0 && r.tag >= 0) {
				watches.erase(watches.begin() + r.tag);       /* Adjust: no longer watched */
				Changed();
			} else if (rightTab == 1 && session != nullptr) {
				const dl_breakpoint *k = nullptr;
				for (unsigned i = 0; i < dl_break_count(session); i++)
					if (dl_break_get(session, i)->id == r.tag)
						k = dl_break_get(session, i);
				if (k != nullptr) {
					if ((b[2] & 1) != 0)
						(void)dl_break_remove(session, r.tag);
					else
						(void)dl_break_enable(session, r.tag, !k->enabled);
					Changed();
				}
			}
		}
		return true;
	}
	default:
		return false;
	}
}

void Shown(void *, bool visible, int w, int h) {
	panelW = w;
	panelH = h;
	if (visible && win != 0)
		wimp::SetExtent(win, 4096, std::max(h, 2000));
}

void ThemeChanged(void *) {
	if (win != 0)
		wimp::ForceRedraw(win, 0, -10000000, 4096, 0);
}

bool MayQuit(void *) {
	End();
	return true;
}

bool IdleThunk(void *d) { return Idle(d); }

const studio_panel debugPanel = { "Debug", nullptr, Create, Owns, Event, nullptr, Shown, ThemeChanged, IdleThunk, MayQuit };

bool Margin(const char *path, int line) {
	if (session == nullptr)
		return false;                   /* a bookmark, as before */
	return ToggleAt(path, line);
}

void Panel() { studio_panel_show(&debugPanel); }

}

extern "C" void studio_part_debug_init(void) {
	studio_panel_register(&debugPanel);
	studio_margin_click(Margin);
	studio_command_register("debug.start", "Debug: start, or continue", CmdContinue, 0x1A5);
	studio_command_register("debug.pause", "Debug: pause", CmdPause, 0);
	studio_command_register("debug.stop", "Debug: stop the program", CmdStop, 0);
	studio_command_register("debug.over", "Debug: step over", CmdOver, 0x1EA);
	studio_command_register("debug.in", "Debug: step in", CmdIn, 0x1EB);
	studio_command_register("debug.out", "Debug: step out", CmdOut, 0x1FB);
	studio_command_register("debug.cursor", "Debug: run to the caret", CmdCursor, 0);
	studio_command_register("debug.toggle", "Debug: breakpoint on this line", CmdToggle, 0x1A9);
	studio_command_register("debug.handover", "Debug: open in !Debug", CmdHandOver, 0);
	studio_command_register("debug.panel", "Debug: show the panel", Panel, 0);
}
