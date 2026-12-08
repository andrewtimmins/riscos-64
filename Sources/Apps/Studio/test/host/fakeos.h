/* fakeos.h: the RISC OS that is not there (fakeos.cxx): enough of the
 * Wimp, the Font Manager, the VDU and FileSwitch behind _swix for the
 * whole of !Studio to run on this computer, so that test/headless can
 * drive it.  Files are under a root directory, a RISC OS name's '.' and
 * '/' exchanged as on any foreign disc.  Painting is counted, not done. */
#ifndef FAKEOS_H
#define FAKEOS_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct FakeWindow {
	int32_t handle = 0, parent = 0;
	int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0, sx = 0, sy = 0;
	uint32_t flags = 0;
	int32_t extent[4] = { 0, 0, 0, 0 };
	bool open = false, deleted = false;
};

struct FakeMessage {
	int kind;                       /* 17, 18, 19 */
	int32_t to;
	std::vector<int32_t> block;
};

namespace fake {
extern std::string root;                       /* where files are */
extern std::map<std::string, int> types;        /* file types by host path; Text if not here */
extern int32_t caretWindow;
extern long fontPaints, fontScans, plots, forcedRedraws, reportErrors, updates;
extern bool shiftHeld, ctrlHeld;
extern int pointerButtons;
extern std::vector<FakeMessage> messages;
extern std::vector<std::string> startedTasks;
extern std::string lastReport;
extern std::map<int32_t, std::vector<uint32_t>> iconFlags;   /* by window: each icon's flags */
extern long menuOpened, menusOpened;           /* Wimp_CreateMenu's and CreateSubMenu's R1, and how many */
FakeWindow *Window(int32_t handle);
std::vector<FakeWindow *> OpenWindows();
std::string HostPath(const std::string &riscosName);
}

#endif
