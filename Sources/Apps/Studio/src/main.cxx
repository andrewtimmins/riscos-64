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

/* main.cxx: !Studio, the task: Wimp_Initialise, the icon on the icon
 * bar, the poll loop and the messages (Doc.Plans.DevTools 10.7).
 *
 *   !Studio [-folder <directory>] [-choices <file>] [-speed <report file>]
 *           [-keylog <file>] [-script <file>] [<file> ...]
 *
 * -script works the program from a file of clicks and keys (script.cxx),
 * for checking it on a real screen.
 *
 * -choices names a file to keep the choices in instead of Choices:Studio
 * (tests); -speed runs the speed test (speed.cxx), its files beside the
 * report, and quits; -keylog records keystroke-to-paint times.
 *
 * The task is pre-emptive (a native task: Doc.Plans.DevTools 10.4); the
 * document belongs to this thread, the one that polls.  Scintilla's
 * timers are one OS_Thread (Sources.Lib.Scintilla riscos64), which sets
 * bit 0 of the poll word; bit 1 is a part's worker thread with something
 * to hand over (studio_wake). */

#include "studio.h"
#include "wimp.h"
#include "project.h"

extern "C" {
#include "appspace.h"
}

int32_t taskHandle = 0;
volatile uint32_t pollWord = 0;
bool quitNow = false;
std::string studioDir;
int32_t barIconHandle = -1;

namespace {

constexpr int M_QUIT = 0, M_DATASAVE = 1, M_DATALOAD = 3, M_DATALOADACK = 4, M_PREQUIT = 8,
	      M_MODECHANGE = 0x400C1;

bool barMenu = false;

std::string Var(const char *name) {
	char buffer[512];
	long n = 0;
	if (_swix(OS_ReadVarVal, _INR(0, 4) | _OUT(2), name, buffer, static_cast<long>(sizeof buffer - 1), 0L, 3L, &n) != nullptr)
		return std::string();
	return std::string(buffer, static_cast<size_t>(std::max<long>(n, 0)));
}

/* The Program info window from our Templates (mkapp makes it as 5.30
 * Edit's is). */
int32_t LoadInfo() {
	const std::string file = studioDir + ".Templates";
	if (_swix(Wimp_OpenTemplate, _IN(1), file.c_str()) != nullptr)
		return 0;
	long windowBytes = 0, indirectBytes = 0, position = 0, handle = 0;
	char wanted[12] = "ProgInfo";
	if (_swix(Wimp_LoadTemplate, _INR(1, 6) | _OUT(1) | _OUT(2) | _OUT(6), 0L, 0L, 0L, -1L, wanted, 0L, &windowBytes,
		  &indirectBytes, &position) == nullptr && windowBytes > 0) {
		char *window = static_cast<char *>(appspace_malloc(static_cast<size_t>(windowBytes)));
		char *work = static_cast<char *>(appspace_malloc(static_cast<size_t>(indirectBytes) + 4));
		if (window != nullptr && work != nullptr) {
			strcpy(wanted, "ProgInfo");
			if (_swix(Wimp_LoadTemplate, _INR(1, 6), window, work, work + indirectBytes, -1L, wanted, 0L) == nullptr)
				(void)_swix(Wimp_CreateWindow, _IN(1) | _OUT(0), window, &handle);
		}
	}
	(void)_swix(Wimp_CloseTemplate, 0);
	return static_cast<int32_t>(handle);
}

void BarIcon() {
	struct { int32_t window, x0, y0, x1, y1; uint32_t flags; char name[12]; } icon = {
		-1, 0, 0, 68, 68, 0x301Au, "!studio" };        /* a sprite, centred, clicks */
	long handle = -1;
	if (_swix(Wimp_CreateIcon, _INR(0, 1) | _OUT(0), 0L, &icon, &handle) == nullptr)
		barIconHandle = static_cast<int32_t>(handle);
}

/* The icon's menu (Doc.Plans.DevTools 12.1): Info first, Quit last (SG
 * p44), Choices... between as Draw's has it, and Create > as Edit's has
 * it for a program with more than one kind of document (SG p21).  Select
 * on the icon makes a new document, Menu opens this, Adjust does
 * nothing. */
wimp::MenuTree barTree;

void BarMenu(int x) {
	wimp::MenuItem info, choices, text, templates, create, quit;
	info.text = "Info";
	info.box = true;
	info.command = "box.info";
	choices.text = "Choices...";
	choices.command = "app.choices";
	text.text = "Text file";
	text.command = "file.new";
	templates.text = "Templates file";
	templates.command = "file.newtemplates";
	create.text = "Create";
	create.sub = { text, templates };
	quit.text = "Quit";
	quit.command = "app.quit";
	barTree.title = "Studio";
	barTree.items = { info, choices, create, quit };
	barMenu = true;
	wimp::MenuOpen(barTree, x, -1);
}

void BarChoice(const int32_t *path) {
	const wimp::MenuItem *m = wimp::MenuFind(barTree, path);
	if (m == nullptr || m->command.empty() || m->box)
		return;
	if (m->command == "file.newtemplates")
		frame::Show();
	frame::Do(m->command.c_str());
}

/* Message_PreQuit (PRM 3-246): with work unsaved the message is
 * acknowledged, which stops the quit, and the person is asked; if they
 * discard it we quit, and a desktop shutdown is started again by giving
 * the task that sent the message Ctrl-Shift-F12. */
void PreQuit(int32_t *b) {
	const int32_t sender = b[1];
	const bool onlyUs = b[0] >= 24 && (b[5] & 1) != 0;
	const bool may = frame::MayQuit([sender, onlyUs] {
		quitNow = true;
		if (!onlyUs) {
			int32_t key[8] = {};
			(void)_swix(Wimp_GetCaretPosition, _IN(1), key);
			key[6] = 0x1FC;
			(void)_swix(Wimp_SendMessage, _INR(0, 2), 8L, key, static_cast<long>(sender));
		}
	});
	if (!may) {
		b[3] = b[2];
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 19L, b, static_cast<long>(b[1]));
	}
}

void Ack(int32_t *b, int action) {
	b[3] = b[2];
	b[4] = action;
	(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, static_cast<long>(b[1]));
}

void UserMessage(int reason, int32_t *b) {
	switch (b[4]) {
	case M_QUIT:
		quitNow = true;
		return;
	case M_PREQUIT:
		PreQuit(b);
		return;
	case M_DATALOAD:
		if (clip::Message(reason, b))
			return;
		/* a file or a directory dragged to the icon or to any of our
		 * windows that does not take it itself (a panel, a Design tab) */
		if (frame::Message(reason, b))
			return;
		frame::OpenFile(reinterpret_cast<const char *>(b + 11));
		Ack(b, M_DATALOADACK);
		return;
	case 0x400C0:                                  /* Message_MenuWarning */
		if (barMenu) {
			const wimp::MenuItem *m = wimp::MenuFind(barTree, b + 8);
			if (m != nullptr && m->box)
				shell::SubBox(m->command, b[6], b[7]);
			return;
		}
		break;
	case M_STUDIO_HERE: {
		/* another Studio was started: this one is the one, so it comes to the front and
		 * opens what the other was given (the RISC OS way for an application with one window) */
		const char *what = reinterpret_cast<const char *>(b + 5);
		int32_t answer[8] = { 20, 0, 0, b[2], M_STUDIO_THERE };
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, answer, static_cast<long>(b[1]));
		if (*what != 0)
			frame::OpenFile(what);
		frame::Show();
		return;
	}
	case 0x503:                                    /* the answer to the script's own help request */
		if (script::Running())
			script::Say(std::string("help: ") + reinterpret_cast<const char *>(b + 5));
		return;
	default:
		break;
	}
	if (clip::Message(reason, b))
		return;
	(void)frame::Message(reason, b);
}

}

int main(int argc, char *argv[]) {
	static int32_t block[64 + 256];
	/* the desktop's; DataOpen; the parts': a task has gone and the
	 * TaskWindow protocol (parts/term), throwback and our position
	 * extension; Choices changed (Doc.Plans.Allocations) */
	static const int32_t messages[] = { 1, 2, 3, 4, 5, 6, 7, M_PREQUIT, 15, 16, 0x400C0, M_MODECHANGE, 0x400C3, 0x502, 0x503,
					    0x808C0, 0x808C1, 0x808C2, 0x808C3, 0x808C4, 0x808C5, 0x808C6, 0x808C7,
					    0x42580, 0x42581, 0x42582, 0x42583, 0x42584, 0x42585, 0x42586, 0x831C0,
					    M_STUDIO_CHOICES, M_STUDIO_HERE, M_STUDIO_THERE, 0 };
	std::string speedFile, scriptFile;
	bool newInstance = false;
	std::string folderGiven;
	std::vector<std::string> files;
	studioDir = Var("Studio$Dir");
	if (studioDir.empty())
		studioDir = "<Studio$Dir>";
	for (int i = 1; i + 1 < argc; i++)
		if (strcmp(argv[i], "-choices") == 0)
			choicesFile = argv[i + 1];
	SettingsLoad();
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-speed") == 0 && i + 1 < argc)
			speedFile = argv[++i];
		else if (strcmp(argv[i], "-keylog") == 0 && i + 1 < argc)
			speed::Log(argv[++i]);
		else if (strcmp(argv[i], "-choices") == 0 && i + 1 < argc)
			i++;
		else if (strcmp(argv[i], "-folder") == 0 && i + 1 < argc) {
			settings.folder = argv[++i];
			folderGiven = settings.folder;
		} else if (strcmp(argv[i], "-new") == 0)
			newInstance = true;
		else if (strcmp(argv[i], "-script") == 0 && i + 1 < argc)
			scriptFile = argv[++i];
		else if (strcmp(argv[i], "-sdk") == 0 && i + 1 < argc)
			project::sdkDirForTest = argv[++i];    /* an SDK that !SDKSetup has not named (one being tried) */
		else
			files.push_back(argv[i]);
	}
	long version = 0, handle = 0;
	_kernel_oserror *e = _swix(Wimp_Initialise, _INR(0, 3) | _OUTR(0, 1), 380L, static_cast<long>(wimp::TASK), "Studio",
				   messages, &version, &handle);
	if (e != nullptr) {
		fprintf(stderr, "Studio: %s\n", e->errmess);
		return 1;
	}
	taskHandle = static_cast<int32_t>(handle);
	/* one Studio at a time: ask the others; one that is there answers, comes to the front,
	 * opens what we were given, and we go (not for the tests: a script or a speed run) */
	if (scriptFile.empty() && speedFile.empty() && !newInstance) {
		static int32_t ask[64];
		const std::string what = !files.empty() ? files[0] : folderGiven;
		memset(ask, 0, sizeof ask);
		snprintf(reinterpret_cast<char *>(ask + 5), 220, "%s", what.c_str());
		ask[0] = static_cast<int32_t>(20 + 224);
		ask[4] = M_STUDIO_HERE;
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, ask, 0L);
		long start = 0;
		(void)_swix(OS_ReadMonotonicTime, _OUT(0), &start);
		bool other = false;
		for (long now = start; now - start < 60 && !other; (void)_swix(OS_ReadMonotonicTime, _OUT(0), &now)) {
			long reason = 0;
			static int32_t reply[64 + 256];
			if (_swix(Wimp_PollIdle, _INR(0, 3) | _OUT(0), 0L, reply, start + 60, 0L, &reason) != nullptr)
				break;
			if ((reason == 17 || reason == 18) && reply[4] == M_STUDIO_THERE)
				other = true;
			else if (reason == 17 && reply[4] == M_QUIT)
				break;
		}
		if (other) {
			(void)_swix(Wimp_CloseDown, _INR(0, 1), static_cast<long>(taskHandle), static_cast<long>(wimp::TASK));
			return 0;
		}
	}
	try {
		Scintilla::Internal::RiscOS::ReadMode();
		View::SetPollWord(&pollWord, 1);
		clip::Start(taskHandle);
		frame::Start();
		frame::StartParts();
		infoWindow = LoadInfo();
		BarIcon();
		for (const std::string &f : files)
			frame::OpenFile(f);
		if (files.empty() && speedFile.empty())
			shell::SessionRestore();
		if (!files.empty() || !speedFile.empty())
			frame::Show();
		if (!scriptFile.empty())
			script::Start(scriptFile);
		if (!speedFile.empty()) {
			speed::Run(speedFile);
			quitNow = true;
		}
		while (!quitNow) {
			long reason = 0;
			/* no nulls unless something wants them (a drag: all of
			 * them; the pointer resting over a toolbar, the script: one
			 * a tenth of a second); the poll word is looked at */
			const bool idle = frame::WantsIdle(), tick = !idle && frame::WantsTick();
			const long mask = (idle || tick ? 0 : 1) | (1 << 22);
			_kernel_oserror *pe;
			if (tick) {
				long now = 0;
				(void)_swix(OS_ReadMonotonicTime, _OUT(0), &now);
				pe = _swix(Wimp_PollIdle, _INR(0, 3) | _OUT(0), mask, block, now + 10, &pollWord, &reason);
			} else
				pe = _swix(Wimp_Poll, _INR(0, 1) | _IN(3) | _OUT(0), mask, block, &pollWord, &reason);
			if (pe != nullptr)
				break;
			switch (reason) {
			case 13: {
				frame::Polled(__atomic_exchange_n(&pollWord, 0u, __ATOMIC_ACQ_REL));
				break;
			}
			case 17:
			case 18:
				UserMessage(static_cast<int>(reason), block);
				break;
			case 19:
				if (!clip::Message(19, block))
					(void)frame::Message(19, block);
				break;
			case 6:
				if (block[3] == -2) {
					/* Select a new document, Menu the menu, Adjust
					 * nothing (Doc.Plans.DevTools 12.1) */
					if (block[2] & 2)
						BarMenu(block[0]);
					else if (block[2] & 4)
						frame::BarSelect();
					break;
				}
				barMenu = false;
				(void)frame::Event(6, block);
				break;
			case 9:
				if (barMenu) {
					BarChoice(block);
					break;
				}
				(void)frame::Event(9, block);
				break;
			default:
				(void)frame::Event(static_cast<int>(reason), block);
				break;
			}
		}
	} catch (const std::exception &x) {
		wimp::Report((std::string("Studio has stopped: ") + x.what()).c_str());
	} catch (...) {
		wimp::Report("Studio has stopped: an error it did not expect");
	}
	if (speedFile.empty()) {
		SettingsSave();
		shell::SessionSave();
	}
	frame::Quit();
	(void)_swix(Wimp_CloseDown, _INR(0, 1), static_cast<long>(taskHandle), static_cast<long>(wimp::TASK));
	return 0;
}
