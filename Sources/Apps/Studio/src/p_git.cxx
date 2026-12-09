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

/* p_git.cxx: parts/git and parts/diff in the window (Doc.Plans.DevTools
 * 10.6, "Version control").
 *
 *   - the folder's repository is asked for its status and its unstaged
 *     changes when the folder is opened, when a file is saved and after
 *     each thing done here: the files' states go beside their names in
 *     the sidebar, the changed lines in the margins;
 *   - the Git panel: the branch, a line for the commit's message with
 *     Commit beside it, and the files that differ, each with a box that
 *     is ticked when it is staged (a click stages or unstages) and a
 *     name that opens its diff;
 *   - the Diff tab: the file as the last commit has it beside the file
 *     as it is, by parts/diff's own line diff.
 *
 * git is !Unix's; with none, nothing here is registered and the feature
 * is not seen.  git's worker sets a bit of the Wimp's poll word
 * (git_wake_word), and git_poll runs on the window's thread. */

#include "studio.h"
#include "mono.h"
#include "../parts/panel.h"
#include "../parts/tabkind.h"

extern "C" {
#include "git.h"
#include "diff.h"
}

namespace {

constexpr int ROW = 44, TOP = 132, BOX = 28;

git_repo *repo = nullptr;
git_result *status = nullptr;                  /* kept: the panel's list */
std::string statusError;
int32_t panelWin = 0;
int panelW = 0, panelH = 0;
int32_t messageIcon = -1, commitIcon = -1;
char message[256];
extern const studio_panel gitPanel;
extern const studio_tabkind diffKind;

uint32_t Rgb(const char *name, uint32_t otherwise) {
	const long c = studio_theme_colour(name);
	return c < 0 ? otherwise : static_cast<uint32_t>(c);
}

void Refresh();

void RedrawPanel() {
	if (panelWin == 0)
		return;
	const int rows = status != nullptr && status->status != nullptr ? static_cast<int>(status->status->count) : 0;
	const int eh = std::max(panelH, TOP + rows * ROW + ROW);
	wimp::SetExtent(panelWin, 4096, eh);
	wimp::ForceRedraw(panelWin, 0, -eh, 4096, 0);
}

/* --- status and changes ---------------------------------------------------------- */

const char *Letter(const git_file &f, int *kind) {
	switch (f.state) {
	case GIT_FILE_ADDED: *kind = STUDIO_MARK_ADDED; return "A";
	case GIT_FILE_DELETED: *kind = STUDIO_MARK_REMOVED; return "D";
	case GIT_FILE_RENAMED: *kind = STUDIO_MARK_CHANGED; return "R";
	case GIT_FILE_COPIED: *kind = STUDIO_MARK_CHANGED; return "C";
	case GIT_FILE_TYPE_CHANGED: *kind = STUDIO_MARK_CHANGED; return "T";
	case GIT_FILE_UNTRACKED: *kind = STUDIO_MARK_ADDED; return "U";
	case GIT_FILE_IGNORED: *kind = STUDIO_MARK_INFO; return "I";
	case GIT_FILE_CONFLICTED: *kind = STUDIO_MARK_ERROR; return "!";
	default: *kind = STUDIO_MARK_CHANGED; return "M";
	}
}

void StatusDone(git_repo *r, git_result *result, void *) {
	if (r != repo)
		return;
	studio_file_states_clear("git");
	if (status != nullptr)
		git_result_free(status);
	status = nullptr;
	statusError.clear();
	if (result->error != GIT_OK || result->status == nullptr) {
		studio_status_item("git", "", nullptr);
		statusError = result->message != nullptr && *result->message ? result->message : "git gave no status";
		studio_panel_badge(&gitPanel, -1);
		RedrawPanel();
		return;
	}
	git_result_keep(result);
	status = result;
	/* the branch, at the left of the status bar: a click shows this panel */
	studio_status_item("git", status->status->branch != nullptr ? status->status->branch : "detached", "panel.git");
	int shown = 0;
	for (size_t i = 0; i < status->status->count; i++) {
		const git_file &f = status->status->files[i];
		char path[768];
		int kind = 0;
		const char *letter = Letter(f, &kind);
		if (f.state == GIT_FILE_IGNORED)
			continue;
		shown++;
		if (git_riscos_name(repo, f.name, path, sizeof path))
			studio_file_state("git", path, letter, kind);
	}
	studio_panel_badge(&gitPanel, shown > 0 ? shown : -1);
	RedrawPanel();
}

void DiffDone(git_repo *r, git_result *result, void *) {
	if (r != repo)
		return;
	studio_marks_clear("git", nullptr);
	if (result->error != GIT_OK || result->changes == nullptr)
		return;
	for (size_t i = 0; i < result->changes->count; i++) {
		const git_file_changes &f = result->changes->files[i];
		char path[768];
		if (f.binary || !git_riscos_name(repo, f.name, path, sizeof path))
			continue;
		size_t made = 0;
		for (size_t k = 0; k < f.count && made < 4000; k++) {
			const git_lines &l = f.lines[k];
			if (l.kind == GIT_LINES_DELETED) {
				studio_mark("git", path, static_cast<int>(std::max<size_t>(l.first, 1)), STUDIO_MARK_REMOVED, "");
				made++;
				continue;
			}
			for (size_t n = 0; n < l.count && made < 4000; n++, made++)
				studio_mark("git", path, static_cast<int>(l.first + n),
					    l.kind == GIT_LINES_ADDED ? STUDIO_MARK_ADDED : STUDIO_MARK_CHANGED, "");
		}
	}
}

void Refresh() {
	if (repo == nullptr)
		return;
	(void)git_request_status(repo, StatusDone, nullptr);
	(void)git_request_diff(repo, GIT_DIFF_UNSTAGED, nullptr, DiffDone, nullptr);
}

void Changed(git_repo *r, git_result *result, void *what) {
	if (r != repo)
		return;
	if (result->error != GIT_OK)
		studio_status((std::string("git: ") + (result->message != nullptr && *result->message ? result->message : "it failed")).c_str());
	else if (result->commit != nullptr) {
		studio_status((std::string("Committed ") + (result->commit->hash ? result->commit->hash : "") + ": " +
			       (result->commit->subject ? result->commit->subject : "")).c_str());
		message[0] = 0;
	} else if (what != nullptr)
		studio_status(static_cast<const char *>(what));
	Refresh();
}

void OpenRepo() {
	const char *folder = studio_folder();
	if (repo != nullptr)
		git_close(repo);
	repo = nullptr;
	if (status != nullptr)
		git_result_free(status);
	status = nullptr;
	statusError.clear();
	studio_file_states_clear("git");
	studio_marks_clear("git", nullptr);
	studio_status_item("git", "", nullptr);
	studio_panel_badge(&gitPanel, -1);
	if (*folder)
		repo = git_open(folder);
	Refresh();
	RedrawPanel();
}

void Commit() {
	if (repo == nullptr)
		return;
	if (message[0] == 0) {
		studio_status("Type what the commit is for first");
		return;
	}
	bool staged = false;
	if (status != nullptr && status->status != nullptr)
		for (size_t i = 0; i < status->status->count; i++)
			staged = staged || status->status->files[i].staged;
	if (!staged) {
		studio_status("Nothing is staged: tick the files to commit");
		return;
	}
	(void)git_request_commit(repo, message, Changed, nullptr);
}

void Polled() {
	(void)git_poll();
}

/* --- the Diff tab ---------------------------------------------------------------- */

struct DiffTab {
	std::string path, title, oldText, newText, note;
	diff_t *d = nullptr;
	struct Row {
		long a, b;                      /* line numbers, -1 for none */
		char kind;                      /* ' ' the same, '-' gone, '+' new, '~' changed */
	};
	std::vector<Row> rows;
	int32_t win = 0;
	int w = 0, h = 0;
};
std::vector<DiffTab *> diffTabs;

void BuildRows(DiffTab &t) {
	t.rows.clear();
	if (t.d != nullptr)
		diff_free(t.d);
	t.d = diff_buffers(t.oldText.data(), t.oldText.size(), t.newText.data(), t.newText.size());
	if (t.d == nullptr)
		return;
	size_t a = 0, b = 0;
	const size_t hunks = diff_hunk_count(t.d), na = diff_line_count(t.d, 0), nb = diff_line_count(t.d, 1);
	for (size_t i = 0; i <= hunks; i++) {
		const diff_hunk *hk = i < hunks ? diff_hunk_at(t.d, i) : nullptr;
		const size_t untilA = hk != nullptr ? hk->a_start : na;
		for (; a < untilA && b < nb; a++, b++)
			t.rows.push_back({ static_cast<long>(a), static_cast<long>(b), ' ' });
		if (hk == nullptr)
			break;
		const size_t n = std::max(hk->a_count, hk->b_count);
		for (size_t k = 0; k < n; k++) {
			const bool ha = k < hk->a_count, hb = k < hk->b_count;
			t.rows.push_back({ ha ? static_cast<long>(hk->a_start + k) : -1, hb ? static_cast<long>(hk->b_start + k) : -1,
					   ha && hb ? '~' : ha ? '-' : '+' });
		}
		a = hk->a_start + hk->a_count;
		b = hk->b_start + hk->b_count;
	}
	if (t.win != 0) {
		const int eh = std::max(t.h, static_cast<int>(t.rows.size() + 2) * mono::Get().lineH);
		wimp::SetExtent(t.win, 4096, eh);
		wimp::ForceRedraw(t.win, 0, -eh, 4096, 0);
	}
}

void ShowDone(git_repo *, git_result *result, void *handle) {
	DiffTab *t = static_cast<DiffTab *>(handle);
	if (std::find(diffTabs.begin(), diffTabs.end(), t) == diffTabs.end())
		return;                                 /* closed while git ran */
	if (result->error == GIT_OK && result->text != nullptr)
		t->oldText.assign(result->text, result->text_len);
	else
		t->note = "Not in the last commit: all of it is new";
	BuildRows(*t);
}

void *DiffOpen(const char *path, int32_t *window) {
	char name[768];
	const char *file = strncmp(path, "diff:", 5) == 0 ? path + 5 : path;
	auto t = std::make_unique<DiffTab>();
	t->path = file;
	t->title = "Diff: " + Leaf(file);
	if (!FileRead(file, t->newText, nullptr))
		t->note = "The file is not there now";
	t->win = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL, 3, 4096, 4096, 255);
	if (t->win == 0)
		return nullptr;
	*window = t->win;
	diffTabs.push_back(t.get());
	if (repo == nullptr || !git_relative_name(repo, file, name, sizeof name) ||
	    !git_request_show(repo, "HEAD", name, ShowDone, t.get()))
		BuildRows(*t);
	return t.release();
}

void DiffClose(void *instance) {
	DiffTab *t = static_cast<DiffTab *>(instance);
	diffTabs.erase(std::remove(diffTabs.begin(), diffTabs.end(), t), diffTabs.end());
	if (t->d != nullptr)
		diff_free(t->d);
	if (t->win != 0)
		(void)_swix(Wimp_DeleteWindow, _IN(1), &t->win);
	delete t;
}

void DrawDiff(DiffTab &t, int32_t *b) {
	const mono::Font &f = mono::Get();
	const uint32_t back = Rgb("background", 0xFFFFFF), fore = Rgb("text", 0), dim = Rgb("linenumbers", 0x707070);
	const bool dark = ((back >> 16) & 0xFF) + ((back >> 8) & 0xFF) + (back & 0xFF) < 384;
	const uint32_t gone = dark ? 0x4A2226 : 0xFFE3E3, added = dark ? 0x1F3D27 : 0xDDF5DD, blank = dark ? 0x2A2A2A : 0xF0F0F0;
	const int half = std::max(200, t.w / 2), num = 6 * f.cellW;
	mono::Redraw(t.win, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
		wimp::Fill(cx0, cy0, cx1, cy1, back);
		const long top = std::max<long>(0, (oy - cy1) / f.lineH), bottom = (oy - cy0) / f.lineH;
		for (long r = top; r <= bottom; r++) {
			const int y0 = oy - static_cast<int>(r + 1) * f.lineH;
			if (r == 0) {
				const std::string head = t.note.empty() ? "The last commit" : t.note;
				wimp::Text(ox + 16, y0 + f.lineH / 2, head.c_str(), dim, back);
				wimp::Text(ox + half + 16, y0 + f.lineH / 2, "The file now", dim, back);
				continue;
			}
			if (r - 1 >= static_cast<long>(t.rows.size()) || t.d == nullptr)
				break;
			const DiffTab::Row &row = t.rows[static_cast<size_t>(r - 1)];
			for (int side = 0; side < 2; side++) {
				const long n = side == 0 ? row.a : row.b;
				const int x = ox + side * half;
				const uint32_t bg = row.kind == ' ' ? back : n < 0 ? blank : side == 0 ? gone : added;
				if (bg != back)
					wimp::Fill(x, y0, x + half - 4, y0 + f.lineH, bg);
				if (n < 0)
					continue;
				char number[16];
				const int digits = snprintf(number, sizeof number, "%5ld", n + 1);
				mono::Paint(x, y0, number, static_cast<size_t>(digits), dim, bg);
				size_t len = 0;
				const char *line = diff_line(t.d, side, static_cast<size_t>(n), &len);
				while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
					len--;
				/* tabs as spaces, and no more than the half holds */
				std::string shown;
				const size_t room = static_cast<size_t>(std::max(1, (half - num - 8) / f.cellW));
				size_t cells = 0;
				for (size_t i = 0; i < len && cells < room; i++) {
					if (line[i] == '\t') {
						do {
							shown += ' ';
							cells++;
						} while (cells % 4 != 0 && cells < room);
					} else {
						shown += line[i];
						if ((static_cast<unsigned char>(line[i]) & 0xC0) != 0x80)
							cells++;
					}
				}
				mono::Paint(x + num, y0, shown.data(), shown.size(), fore, bg);
			}
		}
	});
}

bool DiffOwns(void *instance, int32_t w) { return w != 0 && static_cast<DiffTab *>(instance)->win == w; }
bool DiffEvent(void *instance, int reason, int32_t *b) {
	DiffTab &t = *static_cast<DiffTab *>(instance);
	if (reason == 1) {
		DrawDiff(t, b);
		return true;
	}
	if (reason == 2) {
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	}
	return false;
}
void DiffShown(void *instance, bool, int w, int h) {
	DiffTab &t = *static_cast<DiffTab *>(instance);
	t.w = w;
	t.h = h;
	wimp::SetExtent(t.win, 4096, std::max(h, static_cast<int>(t.rows.size() + 2) * mono::Get().lineH));
}
void DiffTheme(void *instance) { wimp::ForceRedraw(static_cast<DiffTab *>(instance)->win, 0, -10000000, 4096, 0); }
const char *DiffTitle(void *instance) { return static_cast<DiffTab *>(instance)->title.c_str(); }

const studio_tabkind diffKind = { "Diff", nullptr, DiffOpen, DiffClose, DiffOwns, DiffEvent, nullptr, DiffShown, DiffTheme,
				  DiffTitle, nullptr, nullptr, nullptr, nullptr, nullptr };

void OpenDiff(const std::string &path) {
	studio_tab_open(&diffKind, ("diff:" + path).c_str());
}

/* --- the panel ------------------------------------------------------------------- */

void PlaceIcons() {
	if (panelWin == 0 || messageIcon < 0)
		return;
	const int w = std::max(panelW, 600);
	(void)_swix(Wimp_ResizeIcon, _INR(0, 5), static_cast<long>(panelWin), static_cast<long>(messageIcon), 16L, -120L,
		    static_cast<long>(w - 260), -64L);
	(void)_swix(Wimp_ResizeIcon, _INR(0, 5), static_cast<long>(panelWin), static_cast<long>(commitIcon),
		    static_cast<long>(w - 244), -120L, static_cast<long>(w - 60), -64L);
}

/* The field and the button are the Wimp's to draw: the Wimp's colours
 * nearest the theme's. */
void IconTheme() {
	wimp::IconColours(panelWin, messageIcon, Rgb("paneltext", 0), Rgb("input", 0xFFFFFF));
	wimp::IconColours(panelWin, commitIcon, Rgb("paneltext", 0), Rgb("border", 0xDDDDDD));
}

int32_t PanelCreate(void *) {
	static char valid[] = "Pptr_write";
	panelWin = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL, 3, 4096, 4096, 255);
	if (panelWin == 0)
		return 0;
	struct { int32_t window, x0, y0, x1, y1; uint32_t flags; uint32_t data[3]; } ic = {};
	long handle = -1;
	ic.window = panelWin;
	ic.x0 = 16; ic.y0 = -120; ic.x1 = 800; ic.y1 = -64;
	ic.flags = 0x1u | 0x4u | 0x10u | 0x20u | 0x100u | (15u << 12) | (7u << 24);
	ic.data[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(message));
	ic.data[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(valid));
	ic.data[2] = sizeof message;
	if (_swix(Wimp_CreateIcon, _INR(0, 1) | _OUT(0), 0L, &ic, &handle) == nullptr)
		messageIcon = static_cast<int32_t>(handle);
	ic.x0 = 816; ic.x1 = 1000;
	ic.flags = 0x1u | 0x4u | 0x8u | 0x10u | 0x20u | (3u << 12) | (7u << 24) | (1u << 28);
	memset(ic.data, 0, sizeof ic.data);
	memcpy(ic.data, "Commit", 7);
	if (_swix(Wimp_CreateIcon, _INR(0, 1) | _OUT(0), 0L, &ic, &handle) == nullptr)
		commitIcon = static_cast<int32_t>(handle);
	IconTheme();
	return panelWin;
}

void DrawPanel(int32_t *b) {
	const uint32_t back = Rgb("panel", 0xFFFFFF), fore = Rgb("paneltext", 0), accent = Rgb("accent", 0);
	mono::Redraw(panelWin, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
		wimp::Fill(cx0, cy0, cx1, cy1, back);
		std::string head;
		if (repo == nullptr)
			head = "The folder is not in a git repository";
		else if (!statusError.empty())
			head = "git: " + statusError;
		else if (status == nullptr || status->status == nullptr)
			head = "Asking git...";
		else {
			const git_status &s = *status->status;
			head = std::string("On ") + (s.branch != nullptr ? s.branch : "no branch (detached)");
			if (s.ahead > 0)
				head += ", " + std::to_string(s.ahead) + " ahead";
			if (s.behind > 0)
				head += ", " + std::to_string(s.behind) + " behind";
			if (s.count == 0)
				head += ": nothing has changed";
		}
		wimp::Text(ox + 16, oy - 32, head.c_str(), accent, back);
		if (status == nullptr || status->status == nullptr)
			return;
		const int top = std::max(0, (oy - TOP - cy1) / ROW), bottom = (oy - TOP - cy0) / ROW;
		for (int r = top; r <= bottom && r < static_cast<int>(status->status->count); r++) {
			const git_file &f = status->status->files[r];
			const int y1 = oy - TOP - r * ROW, mid = y1 - ROW / 2;
			int kind = 0;
			const char *letter = Letter(f, &kind);
			/* the box: ticked when all of it is staged, half when some is */
			const int bx = ox + 16, by = mid - BOX / 2;
			wimp::Fill(bx, by, bx + BOX, by + BOX, fore);
			wimp::Fill(bx + 4, by + 4, bx + BOX - 4, by + BOX - 4, back);
			if (f.staged)
				wimp::Fill(bx + 8, by + (f.unstaged ? BOX / 2 - 2 : 8), bx + BOX - 8, by + (f.unstaged ? BOX / 2 + 2 : BOX - 8), accent);
			wimp::Text(ox + 64, mid, letter, accent, back);
			wimp::Text(ox + 104, mid, wimp::Fit(f.name, std::max(200, panelW - 200)).c_str(), fore, back);
		}
	});
}

bool PanelOwns(void *, int32_t w) { return w != 0 && w == panelWin; }

void Click(int row, bool box) {
	if (repo == nullptr || status == nullptr || status->status == nullptr || row < 0 ||
	    row >= static_cast<int>(status->status->count))
		return;
	const git_file &f = status->status->files[row];
	if (box) {
		const char *names[1] = { f.name };
		static const char staged[] = "Staged", unstaged[] = "Unstaged";
		/* wholly staged: take it out; else put all of it in */
		if (f.staged && !f.unstaged)
			(void)git_request_unstage(repo, names, 1, Changed, const_cast<char *>(unstaged));
		else
			(void)git_request_stage(repo, names, 1, Changed, const_cast<char *>(staged));
		return;
	}
	char path[768];
	if (git_riscos_name(repo, f.name, path, sizeof path))
		OpenDiff(path);
}

bool PanelEvent(void *, int reason, int32_t *b) {
	switch (reason) {
	case 1:
		DrawPanel(b);
		return true;
	case 2:
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	case 6: {
		wimp::State s {};
		if (b[2] & 2)
			return true;
		if (b[4] == commitIcon && commitIcon >= 0) {
			Commit();
			return true;
		}
		if (b[4] >= 0 || !wimp::GetState(panelWin, s))
			return true;
		const int y = (s.y1 - s.sy) - b[1] - TOP, x = b[0] - (s.x0 - s.sx);
		if (y >= 0)
			Click(y / ROW, x < 60);
		return true;
	}
	case 8:
		if (b[6] == 13)
			Commit();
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

void PanelShown(void *, bool, int w, int h) {
	panelW = w;
	panelH = h;
	PlaceIcons();
	RedrawPanel();
}

void PanelTheme(void *) { IconTheme(); RedrawPanel(); }

const studio_panel gitPanel = { "Git", nullptr, PanelCreate, PanelOwns, PanelEvent, nullptr, PanelShown, PanelTheme, nullptr,
				nullptr };

void Watch(int what, const char *) {
	if (what == STUDIO_FOLDER)
		OpenRepo();
	else if (what == STUDIO_SAVED)
		Refresh();
	else if (what == STUDIO_QUIT) {
		if (repo != nullptr)
			git_close(repo);
		repo = nullptr;
		git_shutdown();
	}
}

}

extern "C" void studio_part_git_init(void) {
	volatile uint32_t *word = nullptr;
	git_names_use_system();
	if (!git_available())
		return;                                 /* no git: the feature is not there */
	const uint32_t bit = studio_poll_bit(Polled, &word);
	if (bit != 0)
		git_wake_word(word, bit);
	studio_panel_register(&gitPanel);
	studio_tabkind_register(&diffKind);
	studio_command_register("git.refresh", "Git: read the status again", Refresh, 0);
	studio_command_register("git.diff", "Git: compare this file with the last commit", [] {
		const char *path = studio_active_path();
		if (*path && strncmp(path, "diff:", 5) != 0)
			OpenDiff(path);
	}, 0);
	studio_command_register("git.commit", "Git: commit what is staged", [] { studio_panel_show(&gitPanel); Commit(); }, 0);
	studio_command_register("panel.git", "Show the Git panel", [] { studio_panel_show(&gitPanel); }, 0);
	studio_watch(Watch);
	OpenRepo();
}

/* For the tests: the commit's message line. */
extern "C" char *studio_git_message(void) { return message; }
extern "C" int32_t studio_git_commit_icon(void) { return commitIcon; }
