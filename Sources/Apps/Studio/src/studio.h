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

/* studio.h: !Studio's parts as they know each other (Doc.Plans.DevTools
 * 9.1, 10).
 *
 *   theme     a theme file (10.5) read, and put on a Scintilla view
 *   lang      the languages: which lexer, its keywords, how its styles
 *             map onto the theme's token kinds; which one a file is
 *   settings  Choices:Studio.Choices
 *   files     loading, saving, listing a directory, file types
 *   frame     the window: tabs, the sidebar's tree, the panes (split
 *             views, each with its minimap), the find bar, the palette
 *             (commands, quick open, go to line), the status bar
 *   commands  every command by name, and the keys (RISC OS Edit's by
 *             default)
 *   clip      the Global Clipboard protocol
 *   speed     the speed timers (the Pi gate: 10.4)
 */

#ifndef STUDIO_H
#define STUDIO_H

#include "ScintillaRISCOS.h"
#include "ILexer.h"
#include "Lexilla.h"
#include "SciLexer.h"

#include <array>
#include <deque>

using View = Scintilla::Internal::ScintillaRISCOS;

/* --- theme ----------------------------------------------------------------------- */

enum Tok { T_DEFAULT, T_COMMENT, T_KEYWORD, T_TYPE, T_STRING, T_NUMBER, T_PREPROC, T_OPERATOR,
	   T_IDENT, T_SWI, T_LABEL, T_ERROR, T_COUNT };
extern const char *const tokNames[T_COUNT];

struct TokStyle {
	uint32_t fg = 0;
	bool bold = false, italic = false, set = false;
};

/* The editor's own colours, in the order of themeColourNames. */
enum Col { C_BACK, C_TEXT, C_SELECTION, C_CURRENTLINE, C_LINENUMBERS, C_MARGIN, C_CARET, C_GUIDE,
	   C_BRACE, C_FINDMARK, C_BOOKMARK, C_SIDEBAR, C_SIDEBARTEXT, C_SIDEBARSEL, C_TABBAR, C_TAB,
	   C_TABACTIVE, C_TABTEXT, C_TABACTIVETEXT, C_STATUS, C_STATUSTEXT, C_PANEL, C_PANELTEXT,
	   C_BORDER, C_ACCENT, C_TOOLBAR, C_SCROLLBAR, C_MINIMAP, C_INPUT, C_COUNT };
extern const char *const colNames[C_COUNT];

struct Theme {
	std::string name = "Light";
	bool dark = false;
	uint32_t col[C_COUNT];
	TokStyle tok[T_COUNT];
	std::map<std::string, std::array<TokStyle, T_COUNT>> lang;     /* per-language overrides */
	/* The colours a theme file may leave out, which then follow the ones
	 * it gives (ThemeDerive): toolbar (the panel's), scrollbar (a
	 * slider's: between the background and the text), minimap (the part
	 * of the minimap that is on the screen: the selection's) and input
	 * (a field to type in: the background's). */
	bool given[C_COUNT] = {};
	Theme();                                                       /* the built-in light theme */
};
void ThemeDerive(Theme &t);

/* A theme file's text into t (which starts as the built-in light one);
 * false, with the line number, if a line is not understood. */
bool ThemeParse(Theme &t, const std::string &text, int *badLine);
/* The WCAG 2 contrast ratio of two colours (1 to 21). */
double ContrastRatio(uint32_t a, uint32_t b);

/* --- languages ------------------------------------------------------------------- */

struct Language {
	const char *name;              /* as the status bar and theme files name it */
	const char *lexer;             /* Lexilla's name */
	const char *exts;              /* extensions and directory names, between spaces */
	const char *leaves;            /* whole leaf names, between spaces */
	int filetype;                  /* a RISC OS file type that means it, or -1 */
	const char *keywords[3];       /* word lists 0, 1 and 3 or 0, 1, 2: see lang.cxx */
	const char *styles;            /* "style=tok ..." where the lexer's own tags do not say */
	const char *lineComment;
	int keywordSet2;               /* which word list keywords[1] is (types) */
	void *(*makeLexer)() = nullptr;        /* a part's own ILexer5 (parts/tabkind.h) */
	char *(*toText)(const char *, size_t, size_t *) = nullptr;
	char *(*fromText)(const char *, size_t, size_t *) = nullptr;
};

extern std::deque<Language> languages;      /* parts may add theirs (parts/tabkind.h) */
const Language *LanguageFor(const std::string &path, int filetype);
const Language *LanguageNamed(const std::string &name);
/* A lexer style's token kind: from the language's table, else from the
 * lexer's own description of the style (SCI_TAGSOFSTYLE; "" if it gives
 * none). */
Tok TokOfStyle(const Language *lang, int style, const char *tags);
Tok TokOfTags(const char *tags);

/* --- settings -------------------------------------------------------------------- */

struct Settings {
	std::string theme = "";          /* "" follows the desktop: Light or Dark */
	std::string font = "JetBrainsMono";
	int fontSize = 10;
	std::string keymap = "Edit";     /* Edit (RISC OS Edit's keys) or Modern */
	bool lineNumbers = true, minimap = true, sidebar = true, wrap = false, useTabs = false;
	bool toolbar = true;             /* Display > Toolbar */
	bool autoComplete = true, trimOnSave = false, finalNewline = true, whitespace = false;
	bool autoClose = true, highlightLine = true, folding = true;
	int tabWidth = 4, ruler = 0;
	int sidebarWidth = 440;
	std::string folder;              /* the folder last open */
	std::string recent;              /* the folders open lately, the latest first, "|" between */
	/* The file types a double click in the Filer opens here while
	 * !Studio is loaded (Message_DataOpen): hexadecimal, between spaces. */
	std::string openTypes = "FFF FEC";	/* BASIC and Obey run on a double-click, as RISC OS always has */
	bool restoreTabs = true;         /* open again what was open */
	std::string buildCommand;        /* "" for make -C <folder> */
	std::string runTarget = "run";
	std::string sdkDir;                    /* where the SDK was last seen: !SDKSetup is found there if it is not beside !Studio */
	std::string profile = "release"; /* what a project is built for: release or debug (make PROFILE=) */
	bool stickyScroll = true;        /* the line that opens the block the top line is in, kept in sight */
	bool bracketColours = true;      /* brackets in three colours by how deep they are */
};
extern Settings settings;
extern std::string choicesFile;         /* "" for Choices:Studio.Choices */
void SettingsParse(Settings &s, const std::string &text);
std::string SettingsText(const Settings &s);
void SettingsLoad();
void SettingsSave();
bool SettingsChanged();                 /* on the disc, since it was read */

/* --- files ----------------------------------------------------------------------- */

struct DirEntry {
	std::string name;
	bool dir = false;
	int type = 0xFFF;
	long size = 0;
};
bool FileRead(const std::string &path, std::string &data, int *filetype);
bool FileWrite(const std::string &path, const std::string &data, int filetype);
bool FileInfo(const std::string &path, int *objType, long *size, int *filetype);
std::vector<DirEntry> DirRead(const std::string &path);
std::string Leaf(const std::string &path);
std::string Parent(const std::string &path);
/* The sprite for a file type or directory in the Wimp's pool, and
 * whether it must be plotted at half size (no small_ sprite). */
std::string TypeSprite(const DirEntry &e, bool open, bool *half);

/* --- commands -------------------------------------------------------------------- */

struct Command {
	const char *id;
	const char *name;               /* as the palette shows it */
	void (*run)();
	int editKey, modernKey;         /* Wimp key codes, 0 for none */
};
std::vector<Command> &Commands();
const Command *CommandForKey(int code);
std::string KeyName(int code);
bool RunCommand(const char *id);

/* --- the frame ------------------------------------------------------------------- */

namespace frame {
void Start();                                  /* make the windows */
void OpenFile(const std::string &path);
void OpenFolder(const std::string &path);
void NewFile();
bool Event(int reason, int32_t *block);        /* true if it was one of ours */
bool Message(int reason, int32_t *block);     /* a user message: 17, 18 or 19 */
void Polled(uint32_t bits);                    /* the poll word's bits */
bool SaveAs(const std::string &path);          /* the active editor tab */
std::vector<std::pair<std::string, long>> OpenPaths(std::string *front);   /* and where the caret is */
const std::vector<std::string> &FolderFiles(); /* names from the folder */
std::string Folder();
std::string ActivePath(int *filetype);         /* the tab in front's file, "" for Untitled or a part's tab */
std::string ActiveLanguage();                  /* its language's name, "" if none */
std::string ActiveTitle();                     /* the tab's name */
long ActiveSize(bool *modified);               /* the document's length */
bool SelectionText(std::string &text);         /* false if nothing is selected in an editor tab */
void Idle();
bool WantsIdle();
bool Visible();
void Show();
/* True if nothing is unsaved.  If something is, the person is asked
 * (Discard, Cancel) and discard is run if they discard it. */
bool MayQuit(std::function<void()> discard);
void BarSelect();                              /* Select on the icon bar icon */
void ApplySettings();
View *Active();
int32_t Handle();
void Status(const std::string &text);          /* a message in the status bar */
std::string StatusText();
void Wakes();                                  /* run what studio_wake queued */
void Do(const char *what);                     /* the commands' bodies (commands.cxx) */
void StartParts();
void Quit();                                   /* tell the parts: children are ended */
void EachView(const std::function<void(View &)> &fn);
/* For the script: where things are on the screen, and what is showing. */
bool PlaceOf(const std::string &what, int index, int *x, int *y);
int32_t WindowNamed(const std::string &name);
std::string Describe();
bool WantsTick();                              /* a null every tenth of a second */
void FakePointer(int32_t window, int x, int y);   /* the script's: 0 for the real one again */
void OnTick(void (*fn)());                     /* called on each of those */
void NewTemplates();
void Focus();                                  /* the caret to the editor */
bool IsModified(const std::string &path);      /* open in a tab, with changes not saved */
void Reload(const std::string &path);          /* a tab's file has been written by us: read it again */
void StatusChanged();                          /* the status bar's items are to be worked out again */
std::vector<std::string> RecentFolders();      /* the folders open lately, the latest first */
}
bool studio_build_running();                   /* a build (make, portcheck) is going now */
bool studio_build_failed();                    /* the last build failed, or had errors */
extern int32_t barIconHandle;
extern int32_t infoWindow;                     /* the program information box */

/* --- the shell's smaller pieces (shell.cxx) -------------------------------------- */
namespace shell {
void Start();                                  /* the snippets' commands */
bool Event(int reason, int32_t *block);        /* the save box */
bool Message(int reason, int32_t *block);      /* DataOpen, the save protocol, Choices changed */
/* The save box for the tab in front, by the pointer (F3; the menu's Save
 * and the toolbar's for a file with no name).  after is run once that
 * save has been done (a tab that was being closed). */
void SaveBox(std::function<void()> after = nullptr);
/* One of the boxes as the submenu of the menu item the pointer is on:
 * "box.save", "box.fileinfo", "box.info". */
void SubBox(const std::string &which, int x, int y);
/* "File 'x' has been modified": Discard, Cancel, Save (the default). */
void AskClose(const std::string &text, std::function<void()> save, std::function<void()> discard);
/* "2 files modified": Discard, Cancel. */
void AskDiscard(const std::string &text, std::function<void()> discard);
std::string AskText();                         /* what is being asked now, or "" */
void SessionSave();                            /* the open tabs, for the next start */
void SessionRestore();
extern int32_t saveWin, closeWin, quitWin, fileInfoWin;
extern int32_t asking;                         /* the box that is asking, or 0 */
extern bool testNoCaret;
extern int boxAtX, boxAtY;                     /* where the script has boxes open, if not 0, 0 */
extern char *saveName;                         /* the save box's writable icon, 256 long */
}
constexpr int M_STUDIO_CHOICES = 0x83201;
constexpr int M_STUDIO_HERE = 0x83202;      /* "is a Studio running?", with what to open (broadcast) */
constexpr int M_STUDIO_THERE = 0x83203;     /* "yes": the answer, to the sender */      /* Doc.Plans.Allocations */

/* --- toolbars (toolbar.cxx) ------------------------------------------------------ */

namespace toolbar {
struct Button {
	const char *sprite;            /* "save": tb_save and td_save in <Studio$Dir>.Tools */
	const char *command;           /* a command's id, or the owner's own word */
	const char *help;              /* its first sentence is the tip */
	bool gap;                      /* a new group starts here */
};
constexpr int H = 76, BTN = 60, GAP = 24, PAD = 12;
enum { NORMAL, ON, OFF };
int Width(const Button *b, int n);
bool Place(const Button *b, int n, int index, int *x0, int *x1);
/* The button at a place in the bar (from its top left, y down), or -1. */
int Hit(const Button *b, int n, int x, int y);
/* In a redraw loop: the bar's top left at ox, oy on the screen, which is
 * wx, wy in the window's work area. */
void Draw(const Button *b, int n, int ox, int oy, int width, const std::function<int(int)> &state, int wx = 0, int wy = 0);
void Rest(const std::string &help, int x, int y);
void TipClose();
bool Resting();
bool TipShowing();
std::string TipText();
bool Event(int reason, int32_t *block);
void Help(int32_t *block, const std::string &text);
}

/* --- the script (script.cxx): -script <file> ------------------------------------- */

namespace script {
void Start(const std::string &file);
bool Running();
void Tick();                                   /* on a null event */
/* A part's own verbs: true if the line was its. */
void Register(bool (*verb)(const std::vector<std::string> &words, std::string &report));
void Say(const std::string &line);             /* into the report */
}

/* --- the Welcome tab (welcome.cxx) ---------------------------------------------- */

namespace welcome {
void Start();
void Show();
bool Is(const void *kind);                     /* a studio_tabkind: is it the Welcome tab's? */
}

/* --- clipboard ------------------------------------------------------------------- */

namespace clip {
void Start(int32_t task);
bool Message(int reason, int32_t *block);      /* user messages: true if taken */
}

/* --- speed ----------------------------------------------------------------------- */

namespace speed {
/* The whole test (open 10,000 and 50,000 line C files and a 10 MB file,
 * page scrolling, typing), its report written to the file. */
void Run(const std::string &logFile);
/* Each keystroke and redraw logged while a log file is set. */
void Log(const std::string &logFile);
void Keystroke(uint64_t startNs);
}

extern int32_t taskHandle;
extern volatile uint32_t pollWord;
extern bool quitNow;
extern std::string studioDir;                  /* <Studio$Dir> */

#endif
