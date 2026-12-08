/* headless.cxx: !Studio run on this computer against host/fakeos (a Wimp,
 * a Font Manager and a filing system that only keep the books), driven
 * by the events the real Wimp would send.  It proves the program's own
 * logic and that nothing falls over; it proves nothing about how it
 * looks or how fast it is: that is the board's to say (speed.cxx).
 *
 *   headless <Resources/Themes directory>
 */

#include "studio.h"
#include "wimp.h"
#include "host/fakeos.h"
#include "../parts/panel.h"
#include "../parts/tabkind.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

int32_t taskHandle = 0x4001;
volatile uint32_t pollWord = 0;
bool quitNow = false;
std::string studioDir = "studio";

namespace frame {
void Settle();
}

namespace {

int failures = 0, checks = 0;

#define CHECK(cond, what) \
	do { \
		checks++; \
		if (!(cond)) { \
			failures++; \
			printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what); \
		} \
	} while (0)

std::string Slurp(const std::string &path) {
	std::ifstream f(path, std::ios::binary);
	std::stringstream s;
	s << f.rdbuf();
	return s.str();
}

void Spit(const std::string &path, const std::string &text) {
	std::ofstream f(path, std::ios::binary);
	f << text;
}

/* --- the parts that need no Wimp ------------------------------------------------- */

void Themes(const std::string &dir) {
	static const char *const names[] = { "Light", "Dark", "Classic", "Contrast" };
	for (const char *name : names) {
		Theme t;
		int bad = 0;
		const std::string text = Slurp(dir + "/" + name);
		CHECK(!text.empty(), "a theme file is there");
		CHECK(ThemeParse(t, text, &bad), "a theme file is understood");
		if (bad)
			printf("  %s: line %d\n", name, bad);
		const double need = strcmp(name, "Contrast") == 0 ? 7.0 : 4.5;
		for (int k = 0; k < T_COUNT; k++) {
			const double r = ContrastRatio(t.tok[k].fg, t.col[C_BACK]);
			if (r < need)
				printf("  %s: token %s is %.2f to 1 on the background\n", name, tokNames[k], r);
			CHECK(r >= need, "a token colour has the contrast WCAG asks");
			if (ContrastRatio(t.tok[k].fg, t.col[C_SELECTION]) < 3.0)
				printf("  %s: token %s is %.2f to 1 on the selection\n", name, tokNames[k], ContrastRatio(t.tok[k].fg, t.col[C_SELECTION]));
			CHECK(ContrastRatio(t.tok[k].fg, t.col[C_SELECTION]) >= 3.0, "a token can be read on the selection");
		}
		static const int pairs[][2] = { { C_TEXT, C_BACK }, { C_LINENUMBERS, C_MARGIN }, { C_SIDEBARTEXT, C_SIDEBAR },
						{ C_SIDEBARTEXT, C_SIDEBARSEL }, { C_TABTEXT, C_TAB }, { C_TABTEXT, C_TABBAR },
						{ C_TABACTIVETEXT, C_TABACTIVE }, { C_STATUSTEXT, C_STATUS },
						{ C_PANELTEXT, C_PANEL }, { C_ACCENT, C_SIDEBAR }, { C_TEXT, C_CURRENTLINE },
						{ C_TEXT, C_BRACE }, { C_CARET, C_BACK } };
		for (const auto &p : pairs) {
			const double r = ContrastRatio(t.col[p[0]], t.col[p[1]]);
			if (r < need)
				printf("  %s: %s on %s is %.2f to 1\n", name, colNames[p[0]], colNames[p[1]], r);
			CHECK(r >= need, "a pair of the window's colours has the contrast WCAG asks");
		}
	}
	Theme t;
	int bad = 0;
	CHECK(!ThemeParse(t, "background: red\n", &bad) && bad == 1, "a bad colour is refused with its line");
	CHECK(ThemeParse(t, "[c]\ntoken keyword: #112233 bold italic\n", &bad) && t.lang["c"][T_KEYWORD].fg == 0x112233 &&
		      t.lang["c"][T_KEYWORD].bold && t.lang["c"][T_KEYWORD].italic,
	      "a language's own token colour");
	CHECK(ContrastRatio(0, 0xFFFFFF) > 20.9, "black on white is 21 to 1");
}

void Logic() {
	CHECK(strcmp(LanguageFor("ADFS::HardDisc4.$.Src.c.main", 0xFFF)->name, "C") == 0, "c.main is C");
	CHECK(strcmp(LanguageFor("ADFS::HardDisc4.$.Src.h.main", 0xFFF)->name, "C") == 0, "h.main is C");
	CHECK(strcmp(LanguageFor("$.Src.main/c", 0xFFF)->name, "C") == 0, "main/c is C");
	CHECK(strcmp(LanguageFor("$.Src.Thing/cxx", 0xFFF)->name, "C++") == 0, "Thing/cxx is C++");
	CHECK(strcmp(LanguageFor("$.Src.Makefile", 0xFFF)->name, "Makefile") == 0, "Makefile");
	CHECK(strcmp(LanguageFor("$.Src.tool/py", 0xFFF)->name, "Python") == 0, "tool/py is Python");
	CHECK(strcmp(LanguageFor("$.Src.ReadMe", 0xFFF)->name, "Text") == 0, "ReadMe is text");
	CHECK(strcmp(LanguageFor("$.Src.page", 0xFAF)->name, "HTML") == 0, "type FAF is HTML");
	CHECK(TokOfTags("comment line") == T_COMMENT && TokOfTags("literal string") == T_STRING &&
		      TokOfTags("literal numeric") == T_NUMBER && TokOfTags("keyword") == T_KEYWORD,
	      "the lexers' tags");
	Settings s;
	SettingsParse(s, "theme: Dark\nfontsize: 14\nminimap: no\nkeymap: Modern\ntabwidth: 99\n");
	CHECK(s.theme == "Dark" && s.fontSize == 14 && !s.minimap && s.keymap == "Modern" && s.tabWidth == 16, "choices read");
	Settings again;
	SettingsParse(again, SettingsText(s));
	CHECK(SettingsText(again) == SettingsText(s), "choices written and read are the same");
	/* no key does two things in either set */
	for (int modern = 0; modern < 2; modern++)
		for (const Command &a : Commands())
			for (const Command &b : Commands()) {
				const int ka = modern ? a.modernKey : a.editKey, kb = modern ? b.modernKey : b.editKey;
				if (&a != &b && ka != 0 && ka == kb)
					printf("  %s and %s share %s\n", a.id, b.id, KeyName(ka).c_str());
				CHECK(&a == &b || ka == 0 || ka != kb, "one key, one command");
			}
	CHECK(KeyName(0x183) == "F3" && KeyName(0x1A2) == "Ctrl-F2" && KeyName(19) == "Ctrl-S" && KeyName(0x1CA) == "F10", "key names");
	settings.keymap = "Edit";
	CHECK(CommandForKey(0x183) != nullptr && strcmp(CommandForKey(0x183)->id, "file.save") == 0, "F3 saves (Edit)");
	CHECK(strcmp(CommandForKey(0x188)->id, "edit.undo") == 0 && strcmp(CommandForKey(0x184)->id, "find.open") == 0, "F8, F4 (Edit)");
	CHECK(CommandForKey(13) == nullptr && CommandForKey(8) == nullptr, "Return and Backspace are never commands");
}

/* --- the program, driven --------------------------------------------------------- */

int32_t block[320];

void Key(int code) {
	memset(block, 0, sizeof block);
	block[0] = fake::caretWindow;
	block[6] = code;
	frame::Event(8, block);
}

void Type(const char *text) {
	for (const char *p = text; *p; p++)
		Key(*p == 10 ? 13 : static_cast<unsigned char>(*p));   /* Return is 13 */
}

void RedrawAll() {
	for (FakeWindow *w : fake::OpenWindows()) {
		memset(block, 0, sizeof block);
		block[0] = w->handle;
		frame::Event(1, block);
	}
}

long Send(unsigned m, uptr_t w = 0, sptr_t l = 0) {
	View *v = frame::Active();
	return v != nullptr ? static_cast<long>(v->Send(m, w, l)) : -1;
}

std::string Text() {
	View *v = frame::Active();
	if (v == nullptr)
		return std::string();
	return std::string(reinterpret_cast<const char *>(v->Send(SCI_GETCHARACTERPOINTER)), static_cast<size_t>(v->Send(SCI_GETLENGTH)));
}

bool Inside(const FakeWindow *in, const FakeWindow *out) {
	return in->x0 >= out->x0 && in->x1 <= out->x1 && in->y0 >= out->y0 && in->y1 <= out->y1;
}

/* a part: a panel and a tab kind that only count what they are told */
int panelShown = 0, panelEvents = 0, kindOpened = 0;
int32_t panelWindow = 0, kindWindow = 0;
int32_t PanelCreate(void *) { return panelWindow = wimp::Create(wimp::WF_NEW, 3, 4096, 4096, 1); }
bool PanelOwns(void *, int32_t w) { return w == panelWindow; }
bool PanelEvent(void *, int, int32_t *) { panelEvents++; return true; }
void PanelShown(void *, bool visible, int, int) { panelShown += visible ? 1 : -1; }
const studio_panel testPanel = { "Problems", nullptr, PanelCreate, PanelOwns, PanelEvent, nullptr, PanelShown, nullptr, nullptr, nullptr };
bool KindClaims(const char *path, int) { return strstr(path, "Templates") != nullptr; }
void *KindOpen(const char *, int32_t *window) {
	kindOpened++;
	*window = kindWindow = wimp::Create(wimp::WF_NEW, 3, 4096, 4096, 1);
	return &kindOpened;
}
void KindClose(void *) { kindOpened--; }
bool KindOwns(void *, int32_t w) { return w == kindWindow; }
const studio_tabkind testKind = { "Design", KindClaims, KindOpen, KindClose, KindOwns, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
int Completer(void *, const char *, const char *, const char *prefix, char *out, size_t size) {
	if (strncmp(prefix, "Wimp_", 5) != 0)
		return 0;
	snprintf(out, size, "Wimp_Initialise\nWimp_Poll\n");
	return 2;
}
const char *CallTip(void *, const char *, const char *word) {
	return strcmp(word, "Wimp_Poll") == 0 ? "Wimp_Poll(mask, block)" : nullptr;
}
const studio_completion testCompletion = { nullptr, Completer, CallTip, nullptr };

void Program(const std::string &themes) {
	char rootTemplate[] = "/tmp/studiotestXXXXXX";
	const char *made = mkdtemp(rootTemplate);
	if (made == nullptr) {
		printf("FAILED: no temporary directory\n");
		failures++;
		return;
	}
	fake::root = made;
	mkdir((fake::root + "/proj").c_str(), 0777);
	mkdir((fake::root + "/proj/c").c_str(), 0777);
	mkdir((fake::root + "/proj/h").c_str(), 0777);
	mkdir((fake::root + "/scrap").c_str(), 0777);
	std::string source = "#include <stdio.h>\n\n/* a comment */\nstatic int counter = 42;\n\n";
	for (int i = 0; i < 120; i++) {
		char fn[200];
		snprintf(fn, sizeof fn, "int function_%d(int value)\n{\n\tprintf(\"%%d\\n\", value + counter);\n\treturn value * %d;\n}\n\n", i, i);
		source += fn;
	}
	Spit(fake::root + "/proj/c/main", source);
	Spit(fake::root + "/proj/h/defs", "#define LIMIT 10\n");
	Spit(fake::root + "/proj/Makefile", "all:\n\techo done\n");
	Spit(fake::root + "/proj/Templates", "not text");
	Spit(fake::root + "/latin", "caf\xE9\r\nline two\r\n");
	mkdir((fake::root + "/studio").c_str(), 0777);
	mkdir((fake::root + "/studio/Themes").c_str(), 0777);
	for (const char *name : { "Light", "Dark", "Classic", "Contrast" })
		Spit(fake::root + "/studio/Themes/" + name, Slurp(themes + "/" + name));

	settings = Settings();
	settings.folder.clear();
	Scintilla::Internal::RiscOS::ReadMode();
	View::SetPollWord(&pollWord, 1);
	clip::Start(taskHandle);
	frame::Start();
	studio_panel_register(&testPanel);
	studio_tabkind_register(&testKind);
	studio_completion_register(&testCompletion);
	frame::Show();
	const FakeWindow *fw = fake::Window(frame::Handle());
	CHECK(fw != nullptr && fw->open, "the frame is open");
	CHECK(frame::Active() != nullptr, "there is an editor");
	CHECK(fake::caretWindow == frame::Active()->WindowHandle(), "the editor has the caret");
	for (const FakeWindow *w : fake::OpenWindows())
		if (w->parent == fw->handle)
			CHECK(Inside(w, fw), "a nested window is inside the frame");

	/* a C file: loaded, coloured, painted */
	frame::OpenFile("proj.c.main");
	CHECK(Text() == source, "the file's text is the document's");
	const long before = fake::fontPaints;
	RedrawAll();
	CHECK(fake::fontPaints > before + 20, "painting the window paints text");
	Send(SCI_COLOURISE, 0, -1);
	const long kw = static_cast<long>(source.find("static"));
	CHECK(Send(SCI_GETSTYLEAT, static_cast<uptr_t>(kw)) == SCE_C_WORD, "static is a keyword to the lexer");
	CHECK(Send(SCI_GETSTYLEAT, static_cast<uptr_t>(kw + 7)) == SCE_C_WORD2, "int is a type");
	Theme light;
	CHECK(Send(SCI_STYLEGETFORE, SCE_C_WORD) == (static_cast<long>((light.tok[T_KEYWORD].fg & 0xFF) << 16) |
						     static_cast<long>(light.tok[T_KEYWORD].fg & 0xFF00) |
						     static_cast<long>(light.tok[T_KEYWORD].fg >> 16)),
	      "keywords are the theme's keyword colour");
	CHECK(Send(SCI_STYLEGETITALIC, SCE_C_COMMENT) == 1, "comments are italic");
	CHECK(Send(SCI_GETLAYOUTTHREADS) == 1, "one layout thread");

	/* typing, undo with Edit's F8, the title's star */
	Send(SCI_GOTOPOS, 0);
	Type("xy");
	CHECK(Text().compare(0, 3, "xy#") == 0, "typed characters go in");
	Key(0x188);
	Key(0x188);
	CHECK(Text() == source, "F8 undoes (Edit's key)");
	/* Edit's cursor keys: Ctrl-Down is the end of the text, Shift-Right a word */
	Key(0x1AE);
	CHECK(Send(SCI_GETCURRENTPOS) == static_cast<long>(source.size()), "Ctrl-Down goes to the end (Edit)");
	Key(0x1AF);
	CHECK(Send(SCI_GETCURRENTPOS) == 0, "Ctrl-Up goes to the start (Edit)");
	fake::shiftHeld = true;
	Key(0x19D);
	fake::shiftHeld = false;
	CHECK(Send(SCI_GETCURRENTPOS) == 1 && Send(SCI_GETSELECTIONSTART) == Send(SCI_GETSELECTIONEND), "Shift-Right moves a word, selecting nothing (Edit)");
	Key(0x18B);
	CHECK(Text().size() == source.size() - 1, "Copy (End) deletes forwards (Edit)");
	Key(0x188);

	/* auto-indent, brackets, completion from the file's words and a part's source */
	Send(SCI_GOTOPOS, static_cast<uptr_t>(source.find("{\n") + 1));
	Key(13);
	Type("pri");
	CHECK(Send(SCI_AUTOCACTIVE) == 1, "typing pri offers the file's words");
	Key(13);
	const std::string line = Text().substr(source.find("{\n") + 2, 7);
	CHECK(line == "\tprintf", "the completion is taken, on an indented line");
	Type("(");
	CHECK(Text().substr(source.find("{\n") + 9, 2) == "()", "a bracket is closed");
	Type(")");
	CHECK(Text().substr(source.find("{\n") + 9, 3) == "();" || Text().substr(source.find("{\n") + 9, 3) == "()\n", "typing the closer keeps one");
	Type(";\n");
	Type("Wimp_P");
	CHECK(Send(SCI_AUTOCACTIVE) == 1, "a part's completion source is asked");
	Key(13);
	Type("(");
	CHECK(Send(SCI_CALLTIPACTIVE) == 1, "a part's call tip is shown");
	Key(27);
	while (Send(SCI_CANUNDO))
		Send(SCI_UNDO);
	CHECK(Text() == source, "undo takes it all back");

	/* find, replace all */
	Send(SCI_GOTOPOS, 0);
	frame::Do("find.open");
	CHECK(fake::caretWindow != frame::Active()->WindowHandle(), "the find field has the caret");
	Type("counter");
	Key(13);
	CHECK(Send(SCI_GETSELECTIONSTART) == static_cast<long>(source.find("counter")), "Return finds the first");
	Key(13);
	CHECK(Send(SCI_GETSELECTIONSTART) == static_cast<long>(source.find("counter", source.find("counter") + 1)), "and again the next");
	Key(9);
	Type("total");
	frame::Do("find.replaceall");
	CHECK(Text().find("counter") == std::string::npos && Text().find("value + total") != std::string::npos, "replace all");
	Send(SCI_UNDO);
	CHECK(Text() == source, "replace all is one undo");
	frame::Do("find.close");
	CHECK(fake::caretWindow == frame::Active()->WindowHandle(), "closing the find bar gives the editor the caret");

	/* the palette: a command by name, go to line */
	frame::Do("palette.commands");
	Type("side by side");
	Key(13);
	int editors = 0;
	for (const FakeWindow *w : fake::OpenWindows())
		if (w->parent == fw->handle && (w->flags & (1u << 28)))
			editors++;
	CHECK(editors == 2, "the palette ran Split: two editors");
	frame::Do("view.unsplit");
	frame::Do("go.line");
	Type("120");
	Key(13);
	CHECK(Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(Send(SCI_GETCURRENTPOS))) == 119, "go to line 120");

	/* cursors, bookmarks, folding */
	Send(SCI_GOTOPOS, 0);
	frame::Do("cursor.below");
	CHECK(Send(SCI_GETSELECTIONS) == 2, "a second cursor");
	Type("Z");
	CHECK(Text().compare(0, 1, "Z") == 0 && Text()[source.find('\n') + 2] == 'Z', "typing at both cursors");
	Send(SCI_UNDO);
	Send(SCI_GOTOLINE, 10);
	frame::Do("bookmark.toggle");
	Send(SCI_GOTOLINE, 0);
	frame::Do("bookmark.next");
	CHECK(Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(Send(SCI_GETCURRENTPOS))) == 10, "next bookmark");
	frame::Do("fold.all");
	CHECK(Send(SCI_GETLINEVISIBLE, 7) == 0, "fold all hides a function's body");
	frame::Do("fold.none");
	CHECK(Send(SCI_GETLINEVISIBLE, 7) == 1, "unfold all shows it");
	Send(SCI_GOTOLINE, 3);
	frame::Do("edit.comment");
	CHECK(Text().find("// static int") != std::string::npos || Text().find("// ") != std::string::npos, "comment a line");
	Send(SCI_UNDO);

	/* save with F3 */
	Send(SCI_GOTOPOS, 0);
	Type("// saved\n");
	Key(0x183);
	if (Slurp(fake::root + "/proj/c/main").compare(0, 9, "// saved\n") != 0)
		printf("  file starts [%s], text starts [%s], status?\n", Slurp(fake::root + "/proj/c/main").substr(0, 20).c_str(), Text().substr(0, 20).c_str());
	CHECK(Slurp(fake::root + "/proj/c/main").compare(0, 9, "// saved\n") == 0, "F3 saves the file");
	Spit(fake::root + "/proj/c/main", source);

	/* the folder: sidebar, quick open */
	frame::OpenFolder("proj");
	RedrawAll();
	frame::Do("palette.files");
	Type("defs");
	Key(13);
	CHECK(Text() == "#define LIMIT 10\n", "quick open opens h.defs");
	frame::OpenFile("proj.Makefile");
	CHECK(Text().compare(0, 4, "all:") == 0, "the Makefile opens");

	/* Latin 1 and CRLF are kept */
	frame::OpenFile("latin");
	CHECK(Send(SCI_GETCODEPAGE) == 0 && Send(SCI_GETEOLMODE) == SC_EOL_CRLF, "a Latin 1, CRLF file is seen for what it is");
	RedrawAll();

	/* a part's tab kind and panel */
	frame::OpenFile("proj.Templates");
	CHECK(kindOpened == 1 && fake::Window(kindWindow) != nullptr && fake::Window(kindWindow)->open, "a part's tab kind takes its file");
	studio_panel_show(&testPanel);
	CHECK(panelShown == 1 && fake::Window(panelWindow)->open && Inside(fake::Window(panelWindow), fw), "a part's panel opens in the frame");
	memset(block, 0, sizeof block);
	block[0] = panelWindow;
	frame::Event(1, block);
	CHECK(panelEvents == 1, "a panel is given its window's events");
	studio_panel_hide();
	CHECK(panelShown == 0 && !fake::Window(panelWindow)->open, "and closes");
	frame::Do("file.close");
	CHECK(kindOpened == 0, "closing the tab closes the part's instance");
	studio_mark("test", "proj.c.main", 4, STUDIO_MARK_ERROR, "an error");
	studio_open_at("proj.c.main", 4, 1);
	CHECK(Send(SCI_MARKERGET, 3) != 0, "a part's mark is on its line");
	studio_marks_clear("test", nullptr);
	CHECK(Send(SCI_MARKERGET, 3) == 0, "and is cleared");

	/* themes */
	frame::Do("theme.Dark");
	CHECK(studio_theme_colour("background") == 0x1E1F22, "the Dark theme is read from its file");
	CHECK(Send(SCI_STYLEGETBACK, STYLE_DEFAULT) == 0x221F1E, "and is on the editor");
	RedrawAll();
	frame::Do("theme.Nothing");
	CHECK(studio_theme_colour("background") == 0xFFFFFF, "a theme that is not there leaves the built-in one");
	frame::Do("theme.");
	CHECK(studio_theme_colour("status") == 0x0B5CAD, "following the desktop: Light");

	/* the clipboard */
	fake::messages.clear();
	Send(SCI_SETSEL, 0, 8);
	frame::Do("edit.copy");
	CHECK(!fake::messages.empty() && fake::messages[0].block[4] == 15 && fake::messages[0].to == 0, "copy claims the clipboard");
	CHECK(View::clipboard == Text().substr(0, 8), "and keeps the text");
	fake::messages.clear();
	int32_t request[12] = { 48, 0x5002, 77, 0, 16, 0x999, 0, 0, 0, 4, 0xFFF, -1 };
	CHECK(clip::Message(17, request), "a request for the clipboard is ours to answer");
	CHECK(fake::messages.size() == 1 && fake::messages[0].block[4] == 1 && fake::messages[0].to == 0x5002 &&
		      fake::messages[0].block[3] == 77 && fake::messages[0].block[9] == 8,
	      "with Message_DataSave to the asker");

	/* the speed test's whole path (its numbers mean nothing here) */
	speed::Run("scrap.report");
	const std::string report = Slurp(fake::root + "/scrap/report");
	if (getenv("STUDIO_TEST_REPORT"))
		printf("%s", report.c_str());
	CHECK(report.find("10,000 line C file: 1000") != std::string::npos, "the speed report has the 10,000 line file");
	CHECK(report.find("50,000 line C file: 5000") != std::string::npos, "and the 50,000 line file");
	CHECK(report.find("10 MB file") != std::string::npos && report.find("key, whole window") != std::string::npos, "and the 10 MB file and the keys");

	/* closing */
	fake::reportErrors = 0;
	CHECK(frame::MayQuit() && fake::reportErrors == 0, "nothing unsaved: quit without asking");
	Send(SCI_GOTOPOS, 0);
	Type("q");
	CHECK(frame::MayQuit() && fake::reportErrors == 1, "something unsaved: the person is asked");
	memset(block, 0, sizeof block);
	block[0] = frame::Handle();
	frame::Event(3, block);
	CHECK(!fake::Window(frame::Handle())->open, "the close icon closes the window");
	std::error_code ec;
	std::filesystem::remove_all(fake::root, ec);
}

}

int main(int argc, char *argv[]) {
	if (argc < 2) {
		fprintf(stderr, "headless <Resources/Themes directory>\n");
		return 2;
	}
	Themes(argv[1]);
	Logic();
	Program(argv[1]);
	printf("headless: %d checks, %d failed\n", checks, failures);
	return failures == 0 ? 0 : 1;
}
