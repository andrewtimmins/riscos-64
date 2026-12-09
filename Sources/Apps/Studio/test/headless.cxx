/* headless.cxx: !Studio run on this computer against host/fakeos (a Wimp,
 * a Font Manager and a filing system that only keep the books), driven
 * by the events the real Wimp would send.  It proves the program's own
 * logic and that nothing falls over; it proves nothing about how it
 * looks or how fast it is: that is the board's to say (speed.cxx).
 *
 *   headless <Resources/Themes directory>
 */

#include "studio.h"
#include "project.h"
#include "buildplan.h"
#include "wimp.h"
#include "host/fakeos.h"
#include "BBCBasic.h"
#include "RiscOSLexers.h"
#include "../parts/panel.h"
#include "../parts/tabkind.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

extern "C" {
#include "term.h"
#include "git.h"
#include "model.h"
#include "export.h"
}

/* What stands in for the two files of the parts that are the real
 * desktop's: parts/term's c.riscos (the port goes to the fake Wimp) and
 * parts/git's c.gitnames (names turn by swapping '.' and '/', the test's
 * files being named from the root: proj.c.main is /proj/c/main). */
static bool PortSend(void *, int event, int32_t to, uint32_t *block) {
	return _swix(Wimp_SendMessage, _INR(0, 2), static_cast<long>(event), block, static_cast<long>(to)) == nullptr;
}
static bool PortStart(void *, const char *command) {
	return _swix(Wimp_StartTask, _IN(0), command) == nullptr;
}
static int NameSwap(const char *from, char *buffer, size_t size, bool toPosix) {
	const char *p = !toPosix && *from == '/' ? from + 1 : from;
	const size_t n = strlen(p) + (toPosix ? 1 : 0);
	if (n + 1 > size)
		return 1;
	char *out = buffer;
	if (toPosix)
		*out++ = '/';
	for (; *p; p++)
		*out++ = *p == '.' ? '/' : *p == '/' ? '.' : *p;
	*out = 0;
	return 0;
}
static int ToPosix(const char *from, char *buffer, size_t size) { return NameSwap(from, buffer, size, true); }
static int ToRiscos(const char *from, char *buffer, size_t size) { return NameSwap(from, buffer, size, false); }
extern "C" {
const term_port_t term_port_riscos = { nullptr, PortSend, PortStart };
bool term_throwback_register(int32_t, const char **) { return true; }
void term_throwback_unregister(int32_t) {}
void git_names_use_system(void) { git_name_resolvers(ToPosix, ToRiscos); }
}

int32_t taskHandle = 0x4001;
int32_t barIconHandle = -1;
volatile uint32_t pollWord = 0;
bool quitNow = false;
std::string studioDir = "studio";

namespace frame {
void Settle();
}

/* The parts' own doors for this test (src/p_*.cxx). */
extern "C" {
problems_t *studio_term_problems(void);
term_manager_t *studio_term_manager(void);
term_build_t *studio_term_build(void);
char *studio_git_message(void);
dm_t *studio_design_model(void);
void studio_design_set(int field, const char *text);
char *studio_find_query(void);
void studio_find_start(void);
unsigned studio_find_count(void);
void studio_find_go(int row);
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

/* A click with Select on an icon of one of the boxes. */
void BoxClick(int32_t window, int icon, int buttons = 4) {
	int32_t b[64] = { 0, 0, buttons, window, icon };
	frame::Event(6, b);
}

/* A choice from the menu that is open. */
void Choose(std::initializer_list<int> path) {
	int32_t b[64];
	int n = 0;
	for (int i : path)
		b[n++] = i;
	b[n] = -1;
	frame::Event(9, b);
}

void MenuClick() {
	int32_t b[64] = { 400, 400, 2, frame::Handle(), -1 };
	frame::Event(6, b);
}

/* The pointer over the arrow of a menu item (Message_MenuWarning). */
bool Warn(std::initializer_list<int> path) {
	int32_t m[64] = {};
	int n = 8;
	m[0] = 64; m[4] = 0x400C0; m[5] = 1; m[6] = 500; m[7] = 500;
	for (int i : path)
		m[n++] = i;
	m[n] = -1;
	return frame::Message(17, m);
}

void Key(int code);
void Type(const char *text);
void Focus();

/* RISC OS's conventions (Doc.Plans.DevTools 12): the window's menu, the
 * save box, the boxes that ask about unsaved work. */
void Conventions() {
	const std::string root = fake::root;
	frame::Show();
	frame::OpenFile("proj.h.defs");
	const std::string defs = Slurp(root + "/proj/h/defs");
	/* no Save as, no Open */
	{
		bool saveAs = false, open = false;
		for (const Command &c : Commands()) {
			const std::string name = c.name;
			if (name.find("Save as") != std::string::npos || strcmp(c.id, "file.saveas") == 0 || strcmp(c.id, "file.savebox") == 0)
				saveAs = true;
			if (name.compare(0, 4, "Open") == 0)
				open = true;
		}
		CHECK(!saveAs, "there is no Save as command");
		CHECK(!open, "there is no Open command (F2 is Edit's Name of new file)");
		int x = 0, y = 0;
		CHECK(!frame::PlaceOf("file.open", 0, &x, &y) && frame::PlaceOf("file.savenow", 0, &x, &y), "the toolbar has Save and no Open");
	}
	/* the menu: Misc, Save, Select, Edit, Display as Edit's */
	{
		const long before = fake::menusOpened;
		MenuClick();
		CHECK(fake::menusOpened == before + 1 && fake::menuOpened != -1, "Menu in the window opens its menu");
		const int32_t *menu = reinterpret_cast<const int32_t *>(fake::menuOpened);
		CHECK(strcmp(reinterpret_cast<const char *>(menu), "Studio") == 0, "titled with the program's name");
		static const char *const top[] = { "Misc", "Save  F3", "Select", "Edit", "Display" };
		bool same = true, arrows = true;
		for (int i = 0; i < 5; i++) {
			const int32_t *item = menu + 7 + 6 * i;
			same = same && strncmp(reinterpret_cast<const char *>(item + 3), top[i], 12) == 0;
			arrows = arrows && item[1] != -1;
		}
		CHECK(same, "its first items are Edit's: Misc, Save F3, Select, Edit, Display");
		CHECK(arrows, "each with a submenu");
		CHECK((menu[7 + 6 * 1] & 8) != 0, "Save's submenu is a box: the Wimp warns first");
		/* Save >: the save box as the submenu */
		const long opened = fake::menusOpened;
		CHECK(Warn({ 1 }) && fake::menusOpened == opened + 1 && fake::menuOpened == shell::saveWin && shell::saveWin != 0,
		      "the pointer over Save's arrow opens the save box as its submenu");
		CHECK(strcmp(shell::saveName, "proj.h.defs") == 0, "with the file's whole name, to save where it is");
		CHECK(fake::Window(shell::saveWin)->extent[2] - fake::Window(shell::saveWin)->extent[0] == 274 &&
			      fake::Window(shell::saveWin)->extent[3] - fake::Window(shell::saveWin)->extent[1] == 188 &&
			      (fake::Window(shell::saveWin)->flags == 0x84000052u),
		      "the box is Edit's xfer_send: 274 by 188, flags &84000052");
		CHECK(fake::iconFlags[shell::saveWin].size() == 3 && fake::iconFlags[shell::saveWin][0] == 0x1701313Du &&
			      fake::iconFlags[shell::saveWin][1] == 0x0700F13Du && fake::iconFlags[shell::saveWin][2] == 0x1700611Au,
		      "with its three icons' flags: OK, the name, the file");
		/* a click on Save itself saves a file that has a name */
		Focus();
		frame::Active()->Send(SCI_GOTOPOS, 0);
		Type("/");
		MenuClick();
		Choose({ 1 });
		CHECK(Slurp(root + "/proj/h/defs") == "/" + defs, "a click on Save saves a file that has a name");
		/* a ticked item */
		const bool side = settings.sidebar;
		MenuClick();
		Choose({ 4, 1 });
		CHECK(settings.sidebar != side, "Display > Folder list turns the folder list off");
		MenuClick();
		Choose({ 4, 1 });
		/* Adjust leaves the menu up */
		MenuClick();
		fake::pointerButtons = 1;
		const long again = fake::menusOpened;
		Choose({ 4, 2 });
		CHECK(fake::menusOpened == again + 1, "a choice made with Adjust leaves the menu open");
		fake::pointerButtons = 0;
		MenuClick();
		Choose({ 4, 2 });
		/* the toolbar goes and comes back */
		MenuClick();
		Choose({ 4, 0 });
		int x = 0, y = 0;
		CHECK(!settings.toolbar, "Display > Toolbar hides the toolbar");
		MenuClick();
		Choose({ 4, 0 });
		CHECK(settings.toolbar && frame::PlaceOf("file.savenow", 0, &x, &y), "and shows it again");
	}
	/* F3 is the save box, and Selection */
	{
		Focus();
		const long opened = fake::menusOpened;
		Key(0x183);
		CHECK(fake::menusOpened == opened + 1 && fake::menuOpened == shell::saveWin, "F3 opens the same save box");
		{
			int32_t esc[64] = { shell::saveWin };
			esc[6] = 27;
			frame::Event(8, esc);
		}
		CHECK(fake::menuOpened == -1, "Escape takes it away");
		Focus();
		/* Select > Save: the selection, named Selection (Edit's) */
		MenuClick();
		{
			const long n = fake::menusOpened;
			(void)Warn({ 2, 0 });
			CHECK(fake::menusOpened == n, "with nothing selected Select > Save opens no box");
		}
		frame::Active()->Send(SCI_SETSEL, 0, 8);
		MenuClick();
		CHECK(Warn({ 2, 0 }) && fake::menuOpened == shell::saveWin && strcmp(shell::saveName, "Selection") == 0,
		      "Select > Save opens the save box named Selection");
		BoxClick(shell::saveWin, 0);
		CHECK(fake::reportErrors == 1, "which, not being a whole name, must be dragged");
		fake::reportErrors = 0;
		strcpy(shell::saveName, "proj.Part");
		BoxClick(shell::saveWin, 0);
		CHECK(Slurp(root + "/proj/Part") == ("/" + defs).substr(0, 8), "the selection is saved");
		CHECK(frame::ActivePath(nullptr) == "proj.h.defs", "and the tab keeps its name");
		/* a new file: its name is the tab's, with no directory */
		frame::NewFile();
		Type("new");
		Key(0x183);
		CHECK(strchr(shell::saveName, '.') == nullptr && shell::saveName[0] != 0, "a file never saved has a leaf name only, to be dragged");
	}
	{
		int32_t b[64] = { shell::saveWin };
		b[6] = 13;
		const long was = fake::reportErrors;
		frame::Event(8, b);
		CHECK(fake::reportErrors == was + 1 && fake::lastReport == "To save, drag the icon to a directory display",
		      "Return with no directory says to drag the icon");
		fake::reportErrors = 0;
		b[6] = 27;
		frame::Event(8, b);
	}
	/* closing a modified tab: Discard, Cancel, Save */
	{
		const std::vector<std::pair<std::string, long>> before = frame::OpenPaths(nullptr);
		RunCommand("file.close");
		CHECK(shell::asking == shell::closeWin && shell::asking != 0 && fake::menuOpened == shell::closeWin &&
			      shell::AskText() == "This file has been modified" && fake::reportErrors == 0,
		      "closing a modified tab asks in Edit's box, not an error box");
		CHECK(frame::ActiveTitle().compare(0, 8, "Untitled") == 0 || !frame::ActiveTitle().empty(), "the tab is still there");
		BoxClick(shell::closeWin, 2);
		CHECK(shell::asking == 0 && frame::ActivePath(nullptr).empty() && frame::ActiveSize(nullptr) == 3, "Cancel leaves it as it was");
		/* Save, for a file with no name: the save box, and then it closes */
		RunCommand("file.close");
		BoxClick(shell::closeWin, 3);
		CHECK(fake::menuOpened == shell::saveWin, "Save for a file with no name opens the save box");
		strcpy(shell::saveName, "proj.Fresh");
		BoxClick(shell::saveWin, 0);
		CHECK(Slurp(root + "/proj/Fresh").compare(0, 3, "new") == 0, "saving there saves it");
		CHECK(frame::ActivePath(nullptr) != "proj.Fresh", "and then the tab closes");
		/* Return is Save, for a file with a name */
		frame::OpenFile("proj.h.defs");
		Focus();
		Type("!");
		RunCommand("file.close");
		CHECK(shell::AskText() == "File 'proj.h.defs' has been modified", "a named file is named in the question");
		int32_t b[64] = { shell::closeWin };
		b[6] = 13;
		frame::Event(8, b);
		CHECK(Slurp(root + "/proj/h/defs").find('!') != std::string::npos && frame::ActivePath(nullptr) != "proj.h.defs",
		      "Return saves it and closes the tab");
		/* Discard */
		Spit(root + "/proj/h/defs", defs);
		frame::OpenFile("proj.h.defs");
		Focus();
		Type("!");
		RunCommand("file.close");
		BoxClick(shell::closeWin, 0);
		CHECK(Slurp(root + "/proj/h/defs") == defs && frame::ActivePath(nullptr) != "proj.h.defs", "Discard closes it unsaved");
	}
	/* About this file */
	{
		frame::OpenFile("proj.h.defs");
		MenuClick();
		CHECK(Warn({ 0, 1 }) && fake::menuOpened == shell::fileInfoWin && shell::fileInfoWin != 0, "Misc > File opens About this file");
		wimp::MenuClose();
	}
}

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

/* The open folder as a project (src/project.cxx): what a Makefile says,
 * and its lines written back. */
void Project() {
	using namespace project;
	const std::string mk = "# A program\n\nCOMPONENT = hello\nOBJS      = hello util\nCFLAGS    =\n\n"
			       "include $(or $(SDK),$(RISCOS64_SDK))/Makefiles/CUtil\n\nrun: all\n\tOBJS = not this\n";
	Info i = Parse(mk);
	CHECK(i.kind == "CUtil" && i.Value("COMPONENT") == "hello" && i.Value("OBJS") == "hello util" && i.Has("CFLAGS") &&
		      i.Value("CFLAGS").empty() && !i.Has("LIBS"), "a Makefile's kind and variables are read as far as its include");
	CHECK(strcmp(KindWords(i.kind), "A command-line program") == 0, "the kind in words");
	CHECK(Apply(mk, i) == mk, "a Makefile nothing was changed in is written back byte for byte");
	i.vars["OBJS"] = "hello util more";
	i.vars["CFLAGS"] = "-DX=1";
	i.vars["LIBS"] = "-lz";
	i.vars["LINK_TYPE"] = "";
	const std::string made = Apply(mk, i);
	CHECK(made.find("OBJS      = hello util more\n") != std::string::npos && made.find("CFLAGS    = -DX=1\n") != std::string::npos,
	      "changed variables keep their lines and their spacing");
	CHECK(made.find("LIBS      = -lz\n\ninclude") != std::string::npos, "a new variable goes in before the include");
	CHECK(made.find("LINK_TYPE") == std::string::npos, "an empty variable the Makefile has not got is not added");
	CHECK(made.find("# A program\n") == 0 && made.find("run: all\n\tOBJS = not this\n") != std::string::npos,
	      "comments and the rules after the include are as they were");
	const Info again = Parse(made);
	CHECK(again.Value("LIBS") == "-lz" && again.Value("OBJS") == "hello util more", "what was written reads back");
	Info c = Parse("COMPONENT = App\nOBJS = a \\\n  b\nCFLAGS = -O1\nCFLAGS += -g\ninclude x/Makefiles/CApp\n");
	CHECK(c.kind == "CApp" && c.complex.count("OBJS") == 1 && c.complex.count("CFLAGS") == 1,
	      "a variable over several lines, or set twice, is not ours to rewrite");
	c.vars["OBJS"] = "z";
	CHECK(Apply("COMPONENT = App\nOBJS = a \\\n  b\ninclude x/Makefiles/CApp\n", c).find("OBJS = a \\\n  b\n") != std::string::npos,
	      "and it is left alone");
	CHECK(Parse("all:\n\tcc x\n").kind.empty(), "a Makefile of no SDK kind is not a project");
	i = Parse("COMPONENT = App\nLINK_TYPE = C++\ninclude $(SDK)/Makefiles/CApp\n");
	i.vars["LINK_TYPE"] = "";
	CHECK(Apply("COMPONENT = App\nLINK_TYPE = C++\ninclude $(SDK)/Makefiles/CApp\n", i) ==
		      "COMPONENT = App\nLINK_TYPE =\ninclude $(SDK)/Makefiles/CApp\n", "C++ turned off empties its line");

	std::string why;
	CHECK(ValidName("Hello2", true, &why) && !ValidName("", false, &why) && !ValidName("2go", false, &why) &&
		      !ValidName("my app", false, &why) && !ValidName("a.b", false, &why) && !ValidName("TenLetters", true, &why) &&
		      ValidName("TenLetters", false, &why), "a project's name");
	CHECK(Renamed("COMPONENT = Skeleton\n#include \"skeleton.h\"\n#ifndef SKELETON_H\n", "Clock") ==
		      "COMPONENT = Clock\n#include \"clock.h\"\n#ifndef CLOCK_H\n", "a skeleton's text renamed in its three cases");
	CHECK(Renamed("!Skeleton", "Clock") == "!Clock" && Renamed("SkeletonHdr", "Clock") == "ClockHdr", "and its files' names");
	/* a sprite file of two sprites, as mkres writes them */
	std::string sprites;
	auto word = [&](uint32_t w) { sprites.append(reinterpret_cast<const char *>(&w), 4); };
	word(2); word(16); word(16 + 2 * 48);
	for (const char *n : { "!skeleton", "sm!skeleton" }) {
		char name[12] = {};
		strcpy(name, n);
		word(48);
		sprites.append(name, 12);
		sprites.append(32, '\x55');
	}
	const std::string renamed = RenamedSprites(sprites, "Clock");
	CHECK(renamed.size() == sprites.size() && memcmp(renamed.data() + 16, "!clock\0\0\0\0\0\0", 12) == 0 &&
		      memcmp(renamed.data() + 12 + 48 + 4, "sm!clock\0\0\0\0", 12) == 0 && renamed[12 + 16] == '\x55',
	      "a sprite file's sprites renamed where they are, nothing else touched");
	CHECK(RenamedSprites("short", "Clock") == "short", "what is not a sprite file is left");
	Settings s;
	SettingsParse(s, "profile: debug\n");
	CHECK(s.profile == "debug" && SettingsText(s).find("profile: debug") != std::string::npos, "the profile is a choice");
}

void Logic() {
	Project();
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
	CHECK(CommandForKey(0x183) != nullptr && strcmp(CommandForKey(0x183)->id, "file.save") == 0, "F3 is Save (Edit)");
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

/* --- the parts, through the program ---------------------------------------------- */

/* git answered from parts/git/test/recorded: status is 01.out, a diff is
 * 02.out; what is run is kept by its verb. */
std::string recordedDir;
std::vector<std::string> gitRan;
bool gitStaged = false;
struct GitRun {
	std::string out;
};
bool GitAvailable(git_runner *) { return true; }
void *GitStart(git_runner *, const char *const *argv) {
	auto run = std::make_unique<GitRun>();
	std::string verb;
	for (int i = 1; argv[i] != nullptr && verb.empty(); i++)
		for (const char *v : { "status", "diff", "show", "add", "restore", "reset", "commit" })
			if (strcmp(argv[i], v) == 0)
				verb = v;
	gitRan.push_back(verb);
	if (verb == "status") {
		run->out = Slurp(recordedDir + "/01.out");
		const size_t at = run->out.find("1 .M N... 100644 100644 100644 fa2da6e");
		if (gitStaged && at != std::string::npos)
			run->out.replace(at, 4, "1 M.");
	} else if (verb == "diff")
		run->out = Slurp(recordedDir + "/02.out");
	else if (verb == "show")
		run->out = "line 1\nline 2\nline 3\nline 4\nline 5\nline 6\nline 7\nline 8\nline 9\n";
	else if (verb == "add")
		gitStaged = true;
	else if (verb == "commit") {
		run->out = "[main 1a2b3c4] a test\n 1 file changed, 3 insertions(+), 2 deletions(-)\n";
		gitStaged = false;
	}
	return run.release();
}
void GitWait(git_runner *, void *) {}
int GitFinish(git_runner *, void *handle, char **out, size_t *outLen, char **err) {
	GitRun *run = static_cast<GitRun *>(handle);
	*out = static_cast<char *>(malloc(run->out.size() + 1));
	memcpy(*out, run->out.data(), run->out.size());
	(*out)[run->out.size()] = 0;
	*outLen = run->out.size();
	*err = static_cast<char *>(calloc(1, 1));
	delete run;
	return 0;
}
git_runner recordedGit = { GitAvailable, GitStart, GitWait, GitFinish, nullptr };
bool GitDir(const char *posix) { return strcmp(posix, "/proj/.git") == 0; }

/* What the poll loop does when the poll word is not 0, until git has
 * nothing more to say. */
void Pump() {
	for (int i = 0; i < 200; i++) {
		const uint32_t bits = __atomic_exchange_n(&pollWord, 0u, __ATOMIC_ACQ_REL);
		if (bits == 0 && !git_busy())
			break;
		frame::Polled(bits != 0 ? bits : 4u);
	}
}

int32_t NewestWindow() {
	int32_t best = 0;
	for (const FakeWindow *w : fake::OpenWindows())
		if (wimp::BarTarget(w->handle) == 0)       /* not a pane's scroll bar, made after its pane */
			best = std::max(best, w->handle);
	return best;
}

/* A TaskWindow message from a child to us. */
void FromChild(int32_t child, uint32_t action, uint32_t id, const char *bytes) {
	static int32_t m[64];
	memset(m, 0, sizeof m);
	const size_t n = bytes != nullptr ? strlen(bytes) : 0;
	m[0] = static_cast<int32_t>((24 + n + 4) & ~3u);
	m[1] = child;
	m[2] = 900;
	m[4] = static_cast<int32_t>(action);
	m[5] = static_cast<int32_t>(action == 0x808C1 ? n : id);
	if (bytes != nullptr)
		memcpy(m + 6, bytes, n);
	frame::Message(17, m);
}

void Throwback(uint32_t action, int line, int severity, const char *text) {
	static int32_t m[64];
	memset(m, 0, sizeof m);
	m[0] = 256;
	m[1] = 0x7100;
	m[4] = static_cast<int32_t>(action);
	if (action == 0x42583) {
		m[5] = line;
		m[6] = severity;
		snprintf(reinterpret_cast<char *>(m + 7), 200, "%s", text);
	} else if (text != nullptr)
		snprintf(reinterpret_cast<char *>(m + 5), 200, "%s", text);
	frame::Message(17, m);
}

long LineNow() {
	return Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(Send(SCI_GETCURRENTPOS)));
}

void Focus() {
	if (frame::Active() != nullptr)
		fake::caretWindow = frame::Active()->WindowHandle();
}

void Parts(const std::string &apiIndex, const std::string &recorded) {
	const std::string root = fake::root;
	recordedDir = recorded;

	/* what !Studio's directory holds, and the folder as a repository */
	Spit(root + "/studio/APIIndex", Slurp(apiIndex));
	mkdir((root + "/proj/Sources").c_str(), 0777);
	mkdir((root + "/proj/Sources/c").c_str(), 0777);
	mkdir((root + "/proj/bas").c_str(), 0777);
	std::string lines;
	for (int i = 1; i <= 10; i++)
		lines += i == 2 ? "line two\n" : i == 6 ? "new a\n" : i == 7 ? "new b\n" : "line " + std::to_string(i) + "\n";
	Spit(root + "/proj/Sources/c/main", lines);
	git_use_runner(&recordedGit, false);
	git_find_with(GitDir);
	choicesFile = "scrap.Choices";

	const size_t commandsBefore = Commands().size();
	frame::StartParts();
	CHECK(Commands().size() > commandsBefore + 20, "the parts and the snippets add their commands");
	CHECK(CommandForKey(0x1A5) != nullptr && strcmp(CommandForKey(0x1A5)->id, "build.build") == 0, "Ctrl-F5 builds");
	CHECK(CommandForKey(0x1B5) != nullptr && strcmp(CommandForKey(0x1B5)->id, "build.run") == 0, "Shift-Ctrl-F5 runs");
	CHECK(CommandForKey(0x1A9) != nullptr && strcmp(CommandForKey(0x1A9)->id, "problem.next") == 0, "Ctrl-F9 is the next problem");
	CHECK(CommandForKey(0x194) != nullptr && strcmp(CommandForKey(0x194)->id, "find.folder") == 0, "Shift-F4 finds in the folder");
	bool shared = false;
	for (const Command &a : Commands())
		for (const Command &b : Commands())
			shared = shared || (&a < &b && a.editKey != 0 && a.editKey == b.editKey);
	CHECK(!shared, "no two commands share a key");

	/* --- BBC BASIC: tokenised on the disc, text in the editor --- */
	const std::string program = "REM a test\nPRINT \"Hello\"\nSYS \"OS_WriteC\",65\nEND\n";
	const BBCBasic::TokeniseResult tokens = BBCBasic::Tokenise(program, false);
	CHECK(tokens.ok && BBCBasic::IsTokenised(tokens.file), "the test's program tokenises");
	Spit(root + "/proj/Prog", tokens.file);
	fake::types[root + "/proj/Prog"] = 0xFFB;
	frame::OpenFile("proj.Prog");
	CHECK(frame::ActivePath(nullptr) == "proj.Prog" && Text() == program, "a tokenised BASIC file opens as its text");
	Send(SCI_COLOURISE, 0, -1);
	CHECK(Send(SCI_GETSTYLEAT, 0) == SCE_BBCBASIC_COMMENT, "REM is a comment to the BASIC lexer");
	CHECK(Send(SCI_GETSTYLEAT, static_cast<uptr_t>(program.find("PRINT"))) == SCE_BBCBASIC_KEYWORD, "PRINT is a keyword");
	CHECK(Send(SCI_GETSTYLEAT, static_cast<uptr_t>(program.find("\"Hello"))) == SCE_BBCBASIC_STRING, "and a string is a string");
	Theme lightTheme;
	CHECK(Send(SCI_STYLEGETFORE, SCE_BBCBASIC_KEYWORD) == (static_cast<long>((lightTheme.tok[T_KEYWORD].fg & 0xFF) << 16) |
			static_cast<long>(lightTheme.tok[T_KEYWORD].fg & 0xFF00) | static_cast<long>((lightTheme.tok[T_KEYWORD].fg >> 16) & 0xFF)),
	      "in the theme's keyword colour");
	Focus();
	Send(SCI_GOTOPOS, static_cast<uptr_t>(program.size()));
	Type("PRINT 2\n");
	CHECK(RunCommand("file.savenow"), "the BASIC file is saved");
	const std::string saved = Slurp(root + "/proj/Prog");
	CHECK(BBCBasic::IsTokenised(saved), "as a tokenised program");
	CHECK(BBCBasic::Detokenise(saved).text == program + "PRINT 2\n", "which lists as the text that was edited");
	CHECK(fake::types[root + "/proj/Prog"] == 0xFFB, "and is still typed BASIC");
	/* a call tip from the index: the registers as SYS takes them */
	Send(SCI_GOTOPOS, static_cast<uptr_t>(Send(SCI_GETLENGTH)));
	Type("SYS \"OS_Byte\",");
	CHECK(Send(SCI_CALLTIPACTIVE) != 0, "SYS \"OS_Byte\", shows the SWI's registers");
	Key(27);
	Send(SCI_CALLTIPCANCEL);
	Type("0\nPRI");
	CHECK(Send(SCI_AUTOCACTIVE) != 0, "PRI offers BASIC's keywords from the index");
	Send(SCI_AUTOCCANCEL);
	Type("NT 3\n");
	CHECK(RunCommand("file.savenow"), "saved again");

	/* a program that will not tokenise back to the same bytes: said */
	{
		std::string crunched = BBCBasic::TokeniseLine("IF a% THEN PRINT 1", false);
		crunched.erase(std::remove(crunched.begin(), crunched.end(), ' '), crunched.end());
		std::string file;
		file += '\r';
		file += '\0';
		file += '\n';
		file += static_cast<char>(crunched.size() + 4);
		file += crunched;
		file += "\r\xFF";
		const BBCBasic::DetokeniseResult r = BBCBasic::Detokenise(file);
		if (r.ok && r.changedOnSave > 0) {
			Spit(root + "/proj/Crunched", file);
			fake::types[root + "/proj/Crunched"] = 0xFFB;
			frame::OpenFile("proj.Crunched");
			CHECK(frame::StatusText().find("tokenised differently") != std::string::npos,
			      "a crunched program's warning is shown before it is saved");
			RunCommand("file.close");
		} else
			CHECK(r.ok, "the crunched program lists");
	}

	/* BASIC kept as text stays text */
	Spit(root + "/proj/bas/Text", "PRINT 1\n");
	frame::OpenFile("proj.bas.Text");
	Send(SCI_COLOURISE, 0, -1);
	CHECK(Send(SCI_GETSTYLEAT, 0) == SCE_BBCBASIC_KEYWORD, "a BASIC program kept as text is coloured as BASIC");
	Focus();
	Send(SCI_GOTOPOS, static_cast<uptr_t>(Send(SCI_GETLENGTH)));
	Type("END");
	Send(SCI_AUTOCCANCEL);
	Type("\n");
	CHECK(RunCommand("file.savenow") && Slurp(root + "/proj/bas/Text") == "PRINT 1\nEND\n", "and is saved as text");

	/* --- Obey --- */
	Spit(root + "/proj/Run", "| a comment\nSet Test$Dir <Obey$Dir>\n");
	fake::types[root + "/proj/Run"] = 0xFEB;
	frame::OpenFile("proj.Run");
	Send(SCI_COLOURISE, 0, -1);
	CHECK(Send(SCI_GETSTYLEAT, 0) == SCE_OBEY_COMMENT, "an Obey file's comment is a comment");
	CHECK(Send(SCI_GETSTYLEAT, 12) == SCE_OBEY_KEYWORD, "and Set is a keyword");

	/* --- the API index in C --- */
	frame::OpenFile("proj.h.defs");
	Focus();
	Send(SCI_GOTOPOS, static_cast<uptr_t>(Send(SCI_GETLENGTH)));
	Type("OS_Wri");
	CHECK(Send(SCI_AUTOCACTIVE) != 0, "OS_Wri lists SWIs from the index");
	Send(SCI_AUTOCCANCEL);
	Type("teC;\nprintf(");
	CHECK(Send(SCI_CALLTIPACTIVE) != 0, "printf( shows its prototype");
	Send(SCI_CALLTIPCANCEL);
	Send(SCI_UNDO);
	while (Send(SCI_CANUNDO))
		Send(SCI_UNDO);
	Send(SCI_SETSAVEPOINT);
	{
		studio_completion probe = {};
		(void)probe;
	}

	/* --- the Designer: a Templates file in a Design tab --- */
	{
		tf_file_t *file = tf_new();
		dm_t *m = dm_new(file);
		uint32_t action = 0, sprite = 0;
		CHECK(dm_window_new(m, "main") == DM_OK, "a window for the test's Templates file");
		CHECK(dm_add_icon(m, DM_KIND_ACTION, 32, -32, &action) == DM_OK, "with an action button");
		CHECK(dm_add_icon(m, DM_KIND_SPRITE, 32, -160, &sprite) == DM_OK, "and a sprite");
		if (!dm_icon_sprite_only(m, sprite))
			(void)dm_icon_set_flags(m, sprite, TF_IF_TEXT | TF_IF_INDIRECTED, 0);
		uint8_t *bytes = nullptr;
		size_t size = 0;
		CHECK(tf_write(file, &bytes, &size) == TF_OK && size > 0, "written as a Templates file");
		Spit(root + "/proj/Windows", std::string(reinterpret_cast<const char *>(bytes), size));
		fake::types[root + "/proj/Windows"] = 0xFEC;
		free(bytes);
		dm_free(m);
		tf_free(file);

		const size_t windowsBefore = fake::OpenWindows().size();
		frame::OpenFile("proj.Windows");
		dm_t *dm = studio_design_model();
		CHECK(dm != nullptr, "a Templates file opens in a Design tab, not as text");
		CHECK(frame::Active() == nullptr, "which is not an editor");
		if (getenv("STUDIO_TEST_REPORT"))
			for (const FakeWindow *w : fake::OpenWindows())
				printf("  window %d parent %d\n", w->handle, w->parent);
		(void)windowsBefore;
		CHECK(fake::Window(NewestWindow()) != nullptr && fake::Window(NewestWindow())->parent != frame::Handle() &&
			      fake::Window(NewestWindow())->parent > 0, "with the window being edited made by the Wimp, inside the tab");
		RedrawAll();
		if (dm != nullptr) {
			tf_window_t *w = dm_window(dm);
			CHECK(w != nullptr && w->nicons == 2, "its window has the two icons");
			CHECK(dm_icon_sprite_only(dm, sprite), "the second is only a sprite");
			char spriteName[64];
			tf_icon_text(&w->icons[sprite], spriteName, sizeof spriteName);
			/* the properties, by the model: a name for the button */
			dm_select(dm, action, DM_SELECT_ONLY);
			studio_design_set(0, "go");
			char name[DM_NAME_MAX + 1] = "";
			CHECK(dm_icon_name(dm, action, name) && strcmp(name, "go") == 0, "the Name property names the icon (its N command)");
			studio_design_set(1, "Go");
			char text[64];
			tf_icon_text(&dm_window(dm)->icons[action], text, sizeof text);
			CHECK(strcmp(text, "Go") == 0, "the Text property sets its text");
			studio_design_set(3, "40 -120 300 -40");
			CHECK(dm_window(dm)->icons[action].box[2] == 300, "and the Box property its place");
			CHECK(dm_modified(dm), "the tab is modified");
			/* naming the sprite-only icon: the offer, taken */
			dm_select(dm, sprite, DM_SELECT_ONLY);
			fake::reportErrors = 0;
			studio_design_set(0, "logo");
			CHECK(fake::reportErrors == 1 && fake::lastReport.find("only a sprite") != std::string::npos,
			      "naming a sprite-only icon offers to convert it");
			const tf_icon_t &ic = dm_window(dm)->icons[sprite];
			CHECK((ic.flags & (TF_IF_TEXT | TF_IF_SPRITE | TF_IF_INDIRECTED)) == (TF_IF_TEXT | TF_IF_SPRITE | TF_IF_INDIRECTED),
			      "it becomes an indirected text and sprite icon");
			tf_icon_text(&ic, text, sizeof text);
			CHECK(text[0] == 0, "with no text");
			char got[64] = "";
			CHECK(ic.valid != nullptr && tf_valid_get(ic.valid, 'S', got, sizeof got) && strcmp(got, spriteName) == 0,
			      "an S command naming the sprite it had");
			CHECK(dm_icon_name(dm, sprite, name) && strcmp(name, "logo") == 0, "and the name, in its N command");
			CHECK(RunCommand("file.savenow") && !dm_modified(dm), "the Design tab saves");
			tf_file_t *back = nullptr;
			const std::string written = Slurp(root + "/proj/Windows");
			CHECK(tf_read(reinterpret_cast<const uint8_t *>(written.data()), written.size(), &back) == TF_OK && back != nullptr,
			      "the saved file reads back");
			if (back != nullptr) {
				CHECK(dx_named(back) == 2, "with both names in it");
				CHECK(back->nentries == 1 && back->entries[0].win != nullptr &&
					      (back->entries[0].win->icons[sprite].flags & TF_IF_TEXT) != 0,
				      "and the sprite icon as it was converted");
				tf_free(back);
			}
			/* undo goes through the model too */
			studio_design_set(1, "Stop");
			CHECK(dm_modified(dm) && dm_undo(dm) == DM_OK && !dm_modified(dm), "a property set can be undone");
			/* the frame's own Undo and Redo reach a Design tab (the tab
			 * kind's command hook), as its toolbar's buttons do */
			dm_select(dm, action, DM_SELECT_ONLY);
			studio_design_set(1, "Halt");
			frame::Do("edit.undo");
			CHECK(!dm_modified(dm), "the frame's Undo undoes in a Design tab");
			frame::Do("edit.redo");
			tf_icon_text(&dm_window(dm)->icons[action], text, sizeof text);
			CHECK(strcmp(text, "Halt") == 0 && dm_modified(dm), "and its Redo redoes");
			frame::Do("edit.undo");
			CHECK(strcmp(dm_icon_kind(&dm_window(dm)->icons[action]), "Action") == 0, "the browser calls the button an Action");
			/* a window deleted without a question comes back with Undo */
			const uint32_t entries = dm_file(dm)->nentries;
			fake::reportErrors = 0;
			CHECK(dm_window_delete(dm) == DM_OK && dm_file(dm)->nentries == entries - 1, "a window is deleted");
			frame::Do("edit.undo");
			CHECK(dm_file(dm)->nentries == entries && dm_window(dm) != nullptr && fake::reportErrors == 0,
			      "and Undo brings it back, the window edited again");
		}
	}

	/* --- git: the folder's status and changes, from recorded output --- */
	frame::OpenFolder("proj");
	Pump();
	CHECK(std::count(gitRan.begin(), gitRan.end(), "status") >= 1 && std::count(gitRan.begin(), gitRan.end(), "diff") >= 1,
	      "opening a folder asks git for its status and its changes");
	CHECK(strcmp(studio_file_state_of("proj.Sources.c.main"), "M") == 0, "a modified file is marked M in the sidebar");
	CHECK(studio_marks_on("git", "proj.Sources.c.main", STUDIO_MARK_CHANGED) == 1, "its changed line is marked");
	CHECK(studio_marks_on("git", "proj.Sources.c.main", STUDIO_MARK_ADDED) == 2, "and its two new lines");
	CHECK(studio_marks_on("git", "proj.Sources.c.main", STUDIO_MARK_REMOVED) == 1, "and where a line went");
	frame::OpenFile("proj.Sources.c.main");
	CHECK((Send(SCI_MARKERGET, 1) & (1 << (10 + STUDIO_MARK_CHANGED - 1))) != 0, "the changed line has its mark in the margin");
	CHECK((Send(SCI_MARKERGET, 5) & (1 << (10 + STUDIO_MARK_ADDED - 1))) != 0, "and a new line has its");
	CHECK((Send(SCI_MARKERGET, 0) & (0x3F << 10)) == 0, "and a line that is the same has none");
	RunCommand("panel.git");
	const int32_t gitWin = NewestWindow();
	RedrawAll();
	{
		const FakeWindow *gw = fake::Window(gitWin);
		CHECK(gw != nullptr && gw->open, "the Git panel opens");
		/* a click on the first file's box stages it */
		memset(block, 0, sizeof block);
		block[0] = gw->x0 - gw->sx + 30;
		block[1] = gw->y1 - gw->sy - 132 - 20;
		block[2] = 4;
		block[3] = gitWin;
		block[4] = -1;
		frame::Event(6, block);
		Pump();
		CHECK(std::count(gitRan.begin(), gitRan.end(), "add") == 1, "a click on a file's box stages it");
		/* the commit box */
		gitRan.clear();
		RunCommand("git.commit");
		Pump();
		CHECK(std::count(gitRan.begin(), gitRan.end(), "commit") == 0, "no message, no commit");
		strcpy(studio_git_message(), "a test");
		memset(block, 0, sizeof block);
		block[0] = gitWin;
		block[6] = 13;
		frame::Event(8, block);
		Pump();
		CHECK(std::count(gitRan.begin(), gitRan.end(), "commit") == 1, "Return in the message line commits what is staged");
		CHECK(studio_git_message()[0] == 0 && frame::StatusText().find("1a2b3c4") != std::string::npos,
		      "and the commit is said, the line emptied");
	}
	/* the diff tab */
	frame::OpenFile("proj.Sources.c.main");
	RunCommand("git.diff");
	Pump();
	CHECK(frame::Active() == nullptr && frame::ActivePath(nullptr) == "diff:proj.Sources.c.main", "the diff with the last commit is a tab");
	CHECK(std::count(gitRan.begin(), gitRan.end(), "show") == 1, "whose old side is asked of git");
	{
		const long before = fake::fontPaints;
		RedrawAll();
		CHECK(fake::fontPaints > before + 10, "and both sides are painted");
	}
	RunCommand("file.close");

	/* --- a build that throws back an error --- */
	frame::OpenFile("proj.c.main");
	Focus();
	Send(SCI_GOTOPOS, 0);
	fake::startedTasks.clear();
	Spit(fake::root + "/proj/Makefile", "all:\n\t@echo made\n");            /* a project's own: Build is make in its folder */
	buildplan::Invalidate();
	CHECK(RunCommand("build.build"), "Build runs");
	term_build_t *build = studio_term_build();
	term_session_t *bs = term_build_session(build);
	CHECK(fake::startedTasks.size() == 1 && fake::startedTasks[0].find("make -C /proj") != std::string::npos,
	      "a task window is started with make in the folder, by its POSIX name (the board: make knows no other)");
	CHECK(bs != nullptr && term_build_running(build), "and the build is running");
	if (bs != nullptr) {
		const uint32_t id = term_session_id(bs);
		FromChild(0x7001, 0x808C2, id, nullptr);                       /* Ego */
		FromChild(0x7001, 0x808C1, 0, "gcc -c c.main\n");
		FromChild(0x7001, 0x808C1, 0, "c.main:4:12: error: 'counter' undeclared [-Werror]\n");
		FromChild(0x7001, 0x808C1, 0, "c.main:9:1: warning: unused variable 'x' [-Wunused-variable]\n");
		/* and the same error by throwback, with one of its own */
		Throwback(0x42580, 0, 0, nullptr);
		Throwback(0x42582, 0, 0, "proj.c.main");
		Throwback(0x42583, 4, 1, "'counter' undeclared [-Werror]");
		Throwback(0x42582, 0, 0, "proj.h.defs");
		Throwback(0x42583, 1, 0, "macro redefined");
		Throwback(0x42584, 0, 0, nullptr);
		FromChild(0x7001, 0x808C3, id, nullptr);                       /* Morio */
		CHECK(!term_build_running(build), "the build ends when its task does");
		CHECK(frame::StatusText().find("Build failed: 1 error") != std::string::npos, "and its result is in the status bar");
		problems_t *p = studio_term_problems();
		if (getenv("STUDIO_TEST_REPORT"))
			for (unsigned i = 0; i < problems_count(p); i++)
				printf("  problem %u: %s %u:%u sev %d from %u '%s' [%s]\n", i, problems_at(p, i)->file, problems_at(p, i)->line,
				       problems_at(p, i)->column, problems_at(p, i)->severity, problems_at(p, i)->from, problems_at(p, i)->text,
				       problems_at(p, i)->name);
		CHECK(problems_count_of(p, PROBLEM_ERROR) >= 1 && problems_count_of(p, PROBLEM_WARNING) >= 2, "its errors and warnings are problems");
		CHECK(problems_files(p) == 2, "from GCC's lines and from throwback, in two files");
		CHECK(problems_count(p) == 3, "the error both said is listed once");
		CHECK(studio_marks_on("problems", "proj.c.main", STUDIO_MARK_ERROR) >= 1, "the error is marked on its file");
		CHECK(studio_marks_on("problems", "proj.h.defs", STUDIO_MARK_WARNING) == 1, "and throwback's warning on its");
		CHECK((Send(SCI_MARKERGET, 3) & (1 << (10 + STUDIO_MARK_ERROR - 1))) != 0, "the error's line has its mark in the margin");
		const long at = Send(SCI_GETLINEINDENTPOSITION, 3);
		CHECK((Send(SCI_INDICATORALLONFOR, static_cast<uptr_t>(at)) & (1 << 9)) != 0, "and is underlined in the text");
		const long before = fake::fontPaints;
		RedrawAll();
		CHECK(fake::fontPaints > before, "the Problems panel paints its list");
		/* next and previous problem */
		Focus();
		Send(SCI_GOTOPOS, 0);
		RunCommand("problem.next");
		CHECK(frame::ActivePath(nullptr) == "proj.c.main" && LineNow() == 3, "next problem goes to the error's line");
		CHECK(Send(SCI_GETCOLUMN, static_cast<uptr_t>(Send(SCI_GETCURRENTPOS))) == 11, "and its column");
		RunCommand("problem.next");
		CHECK(frame::ActivePath(nullptr) == "proj.c.main" && LineNow() == 8, "then to the warning");
		RunCommand("problem.next");
		CHECK(frame::ActivePath(nullptr) == "proj.h.defs" && LineNow() == 0, "then into the next file, opening it");
		RunCommand("problem.previous");
		CHECK(frame::ActivePath(nullptr) == "proj.c.main" && LineNow() == 8, "and previous goes back");
		/* the build's output is kept on its screen */
		char line[200] = "";
		term_screen_t *sc = term_session_screen(bs);
		bool seen = false;
		for (uint64_t s = term_screen_first(sc); s < term_screen_end(sc); s++) {
			term_screen_text(sc, s, line, sizeof line);
			seen = seen || strstr(line, "gcc -c c.main") != nullptr;
		}
		CHECK(seen, "the build's output is on the Build panel's screen");
		/* a click on a problem in the panel */
		RunCommand("panel.problems");
		{
			const int32_t pw = NewestWindow();
			const FakeWindow *w = fake::Window(pw);
			frame::OpenFile("proj.h.defs");
			memset(block, 0, sizeof block);
			block[0] = w->x0 - w->sx + 100;
			block[1] = w->y1 - w->sy - 44 - 10;             /* the row under the first file's heading */
			block[2] = 4;
			block[3] = pw;
			block[4] = -1;
			frame::Event(6, block);
			CHECK(frame::ActivePath(nullptr) == "proj.c.main" && LineNow() == 3, "a click on a problem in the panel opens its place");
		}
		RunCommand("problem.clear");
		CHECK(studio_marks_on("problems", "proj.c.main", STUDIO_MARK_ERROR) == 0, "clearing the problems clears their marks");
	}

	/* --- terminals: several, typed into --- */
	fake::startedTasks.clear();
	fake::messages.clear();
	RunCommand("term.new");
	RunCommand("term.new");
	term_manager_t *tm = studio_term_manager();
	CHECK(fake::startedTasks.size() == 2 && term_session_count(tm) == 3, "two terminals beside the build's session");
	{
		term_session_t *ts = term_session_at(tm, term_session_count(tm) - 1);
		const int32_t termWin = fake::caretWindow;
		CHECK(fake::Window(termWin) != nullptr && fake::Window(termWin)->open && termWin != frame::Handle(),
		      "the Terminal panel is open and has the caret");
		FromChild(0x7002, 0x808C2, term_session_id(ts), nullptr);
		FromChild(0x7002, 0x808C1, 0, "*");
		fake::messages.clear();
		Type("cat Makefile\n");
		bool sent = false;
		for (const FakeMessage &m : fake::messages)
			if (m.block[4] == 0x808C0 && m.to == 0x7002 &&
			    std::string(reinterpret_cast<const char *>(m.block.data() + 6), static_cast<size_t>(m.block[5])).find("cat Makefile") == 0)
				sent = true;
		CHECK(sent, "a line typed in the terminal is sent to its task at Return");
		FromChild(0x7002, 0x808C1, 0, "cat Makefile\r\n\x1B[31mall:\x1B[0m\r\n");
		const long before = fake::fontPaints;
		RedrawAll();
		CHECK(fake::fontPaints > before, "and what the task prints is painted");
		RunCommand("term.close");
		CHECK(term_session_count(tm) == 2, "a terminal can be closed");
	}

	/* --- find in folder, on its worker --- */
	strcpy(studio_find_query(), "counter");
	studio_find_start();
	Pump();
	CHECK(studio_find_count() == 121, "find in folder finds every line with the word");
	studio_find_go(1);
	CHECK(frame::ActivePath(nullptr) == "proj.c.main" && LineNow() == 3, "and a match opens its place");
	strcpy(studio_find_query(), "COUNTER = 42");
	studio_find_start();
	Pump();
	CHECK(studio_find_count() == 1, "without regard to case unless asked");
	RunCommand("find.folder");
	RedrawAll();

	/* --- Message_DataOpen --- */
	{
		static int32_t m[64];
		memset(m, 0, sizeof m);
		m[0] = 64; m[1] = 0x6001; m[2] = 55; m[4] = 5; m[10] = 0xFEB;
		strcpy(reinterpret_cast<char *>(m + 11), "proj.Run");
		fake::messages.clear();
		CHECK(!frame::Message(17, m), "a double click on an Obey file runs it, as RISC OS always has (default opentypes)");
		m[10] = 0xFFF;
		strcpy(reinterpret_cast<char *>(m + 11), "proj.h.defs");
		fake::messages.clear();
		CHECK(frame::Message(17, m), "a double click on a Text file is ours while we are loaded");
		CHECK(fake::messages.size() == 1 && fake::messages[0].block[4] == 4 && fake::messages[0].to == 0x6001 &&
			      fake::messages[0].block[3] == 55, "acknowledged with DataLoadAck");
		CHECK(frame::ActivePath(nullptr) == "proj.h.defs", "and the file is opened");
		memset(m, 0, sizeof m);
		m[0] = 64; m[1] = 0x6001; m[2] = 56; m[4] = 5; m[10] = 0xFF9;
		strcpy(reinterpret_cast<char *>(m + 11), "proj.Sprites");
		CHECK(!frame::Message(17, m), "a sprite file is left for whoever wants it");
		memset(m, 0, sizeof m);
		m[0] = 64; m[1] = 0x6001; m[2] = 57; m[4] = 5; m[10] = 0xFEC;
		strcpy(reinterpret_cast<char *>(m + 11), "proj.Windows");
		CHECK(frame::Message(17, m) && frame::Active() == nullptr, "a Templates file opens in its Design tab");
	}

	/* --- the save box --- */
	frame::OpenFile("proj.h.defs");
	RunCommand("file.save");
	CHECK(shell::saveWin != 0 && strcmp(shell::saveName, "proj.h.defs") == 0, "the save box has the file's name");
	{
		static int32_t m[64];
		memset(block, 0, sizeof block);
		block[2] = 0x40;
		block[3] = shell::saveWin;
		block[4] = 2;                                   /* the file's icon */
		frame::Event(6, block);
		fake::messages.clear();
		memset(block, 0, sizeof block);
		frame::Event(7, block);
		CHECK(fake::messages.size() == 1 && fake::messages[0].kind == 18 && fake::messages[0].block[4] == 1 &&
			      fake::messages[0].block[10] == 0xFFF &&
			      strcmp(reinterpret_cast<const char *>(fake::messages[0].block.data() + 11), "defs") == 0,
		      "dragging its icon sends DataSave with the leaf name and the type");
		memset(m, 0, sizeof m);
		m[0] = 64; m[1] = 0x6002; m[2] = 70; m[3] = fake::messages[0].block[2]; m[4] = 2; m[9] = 0;
		strcpy(reinterpret_cast<char *>(m + 11), "proj.Copy");
		fake::messages.clear();
		CHECK(frame::Message(17, m), "the DataSaveAck is ours");
		CHECK(Slurp(root + "/proj/Copy") == "#define LIMIT 10\n", "the file is saved where it was dropped");
		CHECK(fake::messages.size() == 1 && fake::messages[0].block[4] == 3 && fake::messages[0].block[3] == 70, "and DataLoad sent");
		CHECK(frame::ActivePath(nullptr) == "proj.Copy", "the tab has its new name");
		/* a whole name typed, and Return */
		RunCommand("file.save");
		strcpy(shell::saveName, "proj.Typed");
		memset(block, 0, sizeof block);
		block[0] = shell::saveWin;
		block[6] = 13;
		frame::Event(8, block);
		CHECK(Slurp(root + "/proj/Typed") == "#define LIMIT 10\n", "a whole name typed in the save box saves there");
	}

	/* --- snippets --- */
	frame::OpenFile("proj.h.defs");
	Focus();
	{
		const Command *swi = nullptr, *poll = nullptr;
		for (const Command &c : Commands()) {
			if (strcmp(c.name, "Snippet: SWI call (C)") == 0)
				swi = &c;
			if (strcmp(c.name, "Snippet: Wimp poll loop (C)") == 0)
				poll = &c;
		}
		CHECK(swi != nullptr && poll != nullptr, "the SWI call and Wimp poll loop snippets are commands");
		if (swi != nullptr && poll != nullptr) {
			Send(SCI_GOTOPOS, static_cast<uptr_t>(Send(SCI_GETLENGTH)));
			swi->run();
			CHECK(Text().find("_kernel_oserror *e = _swix(, _INR(0, 1)") != std::string::npos, "the SWI call is put in");
			CHECK(Text()[static_cast<size_t>(Send(SCI_GETCURRENTPOS))] == ',', "with the caret where the SWI's name goes");
			Send(SCI_GOTOPOS, static_cast<uptr_t>(Send(SCI_GETLENGTH)));
			poll->run();
			CHECK(Text().find("_swix(Wimp_Poll,") != std::string::npos && Text().find("Message_Quit") != std::string::npos,
			      "and the Wimp poll loop");
			while (Send(SCI_CANUNDO))
				Send(SCI_UNDO);
			Send(SCI_SETSAVEPOINT);
		}
	}

	/* --- the open tabs, kept and opened again --- */
	frame::OpenFile("proj.c.main");
	Send(SCI_GOTOLINE, 40);
	const long kept = Send(SCI_GETCURRENTPOS);
	shell::SessionSave();
	const std::string session = Slurp(root + "/scrap/Session");
	CHECK(session.find(" proj.c.main\n") != std::string::npos && session.find("front: proj.c.main") != std::string::npos,
	      "the open tabs are written beside the choices");
	RunCommand("file.close");
	CHECK(frame::ActivePath(nullptr) != "proj.c.main", "a tab closed");
	shell::SessionRestore();
	CHECK(frame::ActivePath(nullptr) == "proj.c.main" && Send(SCI_GETCURRENTPOS) == kept, "is open again at its place after a restart");

	/* --- Choices changed --- */
	{
		static int32_t m[8];
		Settings other = settings;
		other.tabWidth = 7;
		Spit(root + "/scrap/Choices", SettingsText(other));
		memset(m, 0, sizeof m);
		m[0] = 20; m[1] = 0x6003; m[4] = M_STUDIO_CHOICES;
		CHECK(frame::Message(17, m) && settings.tabWidth == 7 && Send(SCI_GETTABWIDTH) == 7,
		      "Message_StudioChoicesChanged has the choices read again");
		settings.tabWidth = 4;
		frame::ApplySettings();
	}

	/* --- quitting: the children are told --- */
	FromChild(0x7003, 0x808C2, term_session_id(term_session_at(tm, 1)), nullptr);
	fake::messages.clear();
	frame::Quit();
	{
		int morite = 0;
		for (const FakeMessage &m : fake::messages)
			morite += m.block[4] == 0x808C4;
		CHECK(morite >= 1, "quitting tells the terminals' tasks to die");
	}
	/* leave an editor in front, with nothing unsaved */
	(void)RunCommand("file.saveall");
	frame::OpenFile("proj.c.main");
	Focus();
}

void Program(const std::string &themes, const std::string &apiIndex, const std::string &recorded) {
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
		/* a scroll bar of ours and scroll requests: an editor (the folder
		 * list, always there now, scrolls itself) */
		if (w->parent == fw->handle && wimp::OwnScroll(w->handle) && (w->flags & (1u << 8)))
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
	CHECK(fake::menuOpened == shell::saveWin && strcmp(shell::saveName, "proj.c.main") == 0, "F3 opens the save box with the file's name");
	{
		int32_t ret[64] = { shell::saveWin };
		ret[6] = 13;
		frame::Event(8, ret);
	}
	if (Slurp(fake::root + "/proj/c/main").compare(0, 9, "// saved\n") != 0)
		printf("  file starts [%s], text starts [%s], status?\n", Slurp(fake::root + "/proj/c/main").substr(0, 20).c_str(), Text().substr(0, 20).c_str());
	CHECK(Slurp(fake::root + "/proj/c/main").compare(0, 9, "// saved\n") == 0, "and Return saves the file");
	Spit(fake::root + "/proj/c/main", source);

	/* the folder list is there with no folder open, and the toolbar's
	 * buttons are found where they are drawn */
	{
		int tx = 0, ty = 0;
		CHECK(fake::Window(frame::WindowNamed("side")) != nullptr && fake::Window(frame::WindowNamed("side"))->open,
		      "the folder list is shown whether or not a folder is open");
		CHECK(frame::PlaceOf("file.savenow", 0, &tx, &ty) && frame::PlaceOf("view.split", 0, &tx, &ty),
		      "the toolbar has Save and Split");
		int32_t click[8] = { tx, ty, 4, frame::Handle(), -1, 0, 0, 0 };
		frame::Event(6, click);
		int two = 0;
		for (const FakeWindow *w : fake::OpenWindows())
			if (w->parent == frame::Handle() && wimp::OwnScroll(w->handle) && (w->flags & (1u << 8)))
				two++;
		CHECK(two == 2, "a click on the toolbar's Split button splits");
		frame::Event(6, click);
	}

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
	CHECK(studio_theme_colour("background") == 0x1F1F1F, "the Dark theme is read from its file");
	CHECK(studio_theme_colour("scrollbar") == 0x4F4F4F && studio_theme_colour("input") == 0x2A2A2A,
	      "with the colours only it gives: a slider's, a field's");
	CHECK(Send(SCI_STYLEGETBACK, STYLE_DEFAULT) == 0x1F1F1F, "and is on the editor");
	RedrawAll();
	frame::Do("theme.Nothing");
	CHECK(studio_theme_colour("background") == 0xFFFFFF, "a theme that is not there leaves the built-in one");
	frame::Do("theme.");
	CHECK(studio_theme_colour("sidebar") == 0xF0F2F4, "following the desktop: Light");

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

	if (!apiIndex.empty())
		Parts(apiIndex, recorded);

	/* closing */
	Conventions();
	{
		bool discarded = false;
		fake::reportErrors = 0;
		CHECK(frame::MayQuit([&] { discarded = true; }) && shell::asking == 0, "nothing unsaved: quit without asking");
		frame::NewFile();
		Type("q");
		CHECK(!frame::MayQuit([&] { discarded = true; }) && shell::asking == shell::quitWin && shell::asking != 0 &&
			      shell::AskText() == "1 file modified" && fake::reportErrors == 0,
		      "something unsaved: \"1 file modified\" in the box with Discard and Cancel, not an error box");
		BoxClick(shell::quitWin, 2);
		CHECK(!discarded && shell::asking == 0, "Cancel: nothing is discarded");
		CHECK(!frame::MayQuit([&] { discarded = true; }), "asked again");
		BoxClick(shell::quitWin, 0);
		CHECK(discarded, "Discard: the program may quit");
		/* the close icon with one tab modified: the document's own box */
		memset(block, 0, sizeof block);
		block[0] = frame::Handle();
		frame::Event(3, block);
		CHECK(fake::Window(frame::Handle())->open && shell::asking == shell::closeWin &&
			      shell::AskText() == "This file has been modified",
		      "the close icon with a tab modified asks (Discard, Cancel, Save) and the window stays");
		BoxClick(shell::closeWin, 0);
		CHECK(!fake::Window(frame::Handle())->open, "Discard closes the window");
		frame::Show();
	}
	{
		/* a project: the Makefile is one of the SDK's; the profile; the
		 * brackets' colours and the enclosing block (14.10) */
		std::string deep = "/* a ( in a comment */\nstatic int deep(int a)\n{\n\tint v[4] = { (a), 2 };\n";
		for (int i = 0; i < 80; i++)
			deep += "\tv[0] += a;\n";
		deep += "\treturn v[0];\n}\n";
		mkdir((fake::root + "/sdkproj").c_str(), 0777);
		mkdir((fake::root + "/sdkproj/c").c_str(), 0777);
		Spit(fake::root + "/sdkproj/c/deep", deep);
		Spit(fake::root + "/sdkproj/Makefile", "COMPONENT = deep\nOBJS      = deep\n\ninclude $(SDK)/Makefiles/CUtil\n");
		frame::OpenFolder("sdkproj");
		settings.profile = "release";
		CHECK(project::IsProject(), "a folder whose Makefile includes CUtil is a project");
		CHECK(project::Command("sdkproj", nullptr) == "make -C /sdkproj PROFILE=release" &&
			      project::Command("sdkproj", "clean") == "make -C /sdkproj PROFILE=release clean",
		      "Build's command names the profile");
		{
			/* what is open decides what Build and Run do: a BASIC program is never built */
			using namespace buildplan;
			Plan b = For("sdkproj.c.deep", 0xFFF, "C", "sdkproj");
			CHECK(b.kind == K_PROJECT && b.build && b.run && b.clean && b.check && b.root == "sdkproj" && b.runKind == R_PROGRAM,
			      "a C file under a Makefile is part of the project: make in its folder, Run runs the program");
			b = For("sdkproj.prog", 0xFFB, "BBC BASIC", "sdkproj");
			CHECK(b.kind == K_BASIC && !b.build && b.run && !b.clean && !b.check && b.runKind == R_BASIC && !b.buildWhy.empty(),
			      "a BASIC program in a project folder is not built, not checked, and is run as it is");
			b = For("sdkproj.go", 0xFEB, "Obey", "sdkproj");
			CHECK(b.kind == K_OBEY && !b.build && b.run && !b.check && b.runKind == R_OBEY, "an Obey file is run, not built");
			b = For("", -1, "", "sdkproj");
			CHECK(b.kind == K_PROJECT && b.build, "the folder alone, with a Makefile, is a project");
			Spit(fake::root + "/lonely/c/lone", "int main(void) { return 0; }\n");
			b = For("lonely.c.lone", 0xFFF, "C", "");
			CHECK(b.kind == K_CFILE && b.build && b.buildKind == B_LONE && b.check && b.loneOut == "lonely.lone",
			      "a lone C file with no Makefile is compiled alone, beside its c folder");
			b = For("lonely.ReadMe", 0xFFF, "Text", "");
			CHECK(b.kind == K_OTHER && !b.build && !b.run && !b.check && !b.buildWhy.empty(), "a text file with no Makefile has nothing to build");
			mkdir((fake::root + "/basonly").c_str(), 0777);
			Spit(fake::root + "/basonly/Prog", "x");
			b = For("", -1, "", "basonly");
			CHECK(b.kind == K_FOLDER && !b.build && !b.check && b.checkWhy.find("No C sources") != std::string::npos,
			      "a folder with no C sources says so when asked to check it");
		}
		frame::StatusChanged();
		CHECK(frame::Describe().find("Release") != std::string::npos, "the profile is in the status bar");
		CHECK(RunCommand("profile.debug") || (frame::Do("profile.debug"), true), "the profile's command");
		CHECK(settings.profile == "debug" && frame::Describe().find("Debug") != std::string::npos &&
			      project::Command("sdkproj", nullptr) == "make -C /sdkproj PROFILE=debug",
		      "Debug: the status bar and the command follow");
		frame::Do("profile.release");
		frame::OpenFolder("proj");
		frame::Status("");                              /* the profile's own message has the word in it */
		CHECK(!project::IsProject() && project::Command("proj", nullptr) == "make -C /proj" &&
			      frame::Describe().find("Release") == std::string::npos,
		      "a folder with a Makefile of its own is not a project: plain make, no profile shown");
		/* a part's item at the left of the status bar (git's branch) */
		studio_status_item("test", "main", nullptr);
		CHECK(frame::Describe().find("main    ") != std::string::npos, "a part's status item is shown");
		studio_status_item("test", "", nullptr);
		CHECK(frame::Describe().find("main    ") == std::string::npos, "and goes when its text is empty");
		frame::OpenFile("sdkproj.c.deep");
		View *v = frame::Active();
		v->Send(SCI_COLOURISE, 0, -1);
		v->Send(SCI_GOTOPOS, 0);
		frame::StatusChanged();
		const long comment = static_cast<long>(deep.find('(')), open0 = static_cast<long>(deep.find('(', static_cast<size_t>(comment) + 1)),
			   brace = static_cast<long>(deep.find('{')), inner = static_cast<long>(deep.find("{ (a)")),
			   innermost = inner + 2;
		auto colour = [&](long at) {
			for (int k = 0; k < 3; k++)
				if (v->Send(SCI_INDICATORVALUEAT, static_cast<uptr_t>(10 + k), at) != 0)
					return k;
			return -1;
		};
		CHECK(colour(comment) == -1, "a bracket in a comment has no colour");
		CHECK(colour(open0) == 0 && colour(brace) == 0 && colour(inner) == 1 && colour(innermost) == 2 && colour(innermost + 2) == 2,
		      "brackets are coloured by how deep they are, a closing one as its opening one");
		CHECK(colour(open0 + 1) == -1, "and nothing else is");
		frame::Do("view.brackets");
		CHECK(colour(open0) == -1 && !settings.bracketColours, "Display > Bracket colours turns them off");
		frame::Do("view.brackets");
		frame::StatusChanged();
		CHECK(colour(open0) == 0, "and on again");
		CHECK(frame::Describe().find("block: \n") != std::string::npos, "at the top of the text there is no enclosing block");
		v->Send(SCI_SETFIRSTVISIBLELINE, 40);
		frame::StatusChanged();
		CHECK(frame::Describe().find("block: static int deep(int a) @2\n") != std::string::npos,
		      "scrolled into a function, its first line ends the path (a brace alone is the line before's)");
		frame::Do("view.context");
		frame::StatusChanged();
		CHECK(frame::Describe().find("block: \n") != std::string::npos, "Display > Enclosing block turns it off");
		frame::Do("view.context");
	}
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
	Program(argv[1], argc > 2 ? argv[2] : "", argc > 3 ? argv[3] : "");
	printf("headless: %d checks, %d failed\n", checks, failures);
	return failures == 0 ? 0 : 1;
}
