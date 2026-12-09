/* fakeos.cxx: see fakeos.h. */

#include "fakeos.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

extern "C" {
#include "swis.h"
}

namespace fake {
std::string root = ".";
std::map<std::string, int> types;
int32_t caretWindow = 0;
long fontPaints = 0, fontScans = 0, plots = 0, forcedRedraws = 0, reportErrors = 0, updates = 0;
bool shiftHeld = false, ctrlHeld = false;
int pointerButtons = 0;
std::vector<FakeMessage> messages;
std::vector<std::string> startedTasks;
std::string lastReport;
std::map<int32_t, std::vector<uint32_t>> iconFlags;
long menuOpened = 0, menusOpened = 0;

static std::map<int32_t, FakeWindow> windows;
static int32_t nextHandle = 0x100;
static int32_t nextRef = 1;

FakeWindow *Window(int32_t handle) {
	auto it = windows.find(handle);
	return it == windows.end() || it->second.deleted ? nullptr : &it->second;
}

std::vector<FakeWindow *> OpenWindows() {
	std::vector<FakeWindow *> out;
	for (auto &w : windows)
		if (w.second.open && !w.second.deleted)
			out.push_back(&w.second);
	return out;
}

std::string HostPath(const std::string &name) {
	std::string p = name;
	if (p.find(':') != std::string::npos || p.find('<') != std::string::npos)
		return std::string();
	for (char &c : p)
		c = c == '.' ? '/' : c == '/' ? '.' : c;
	return root + "/" + p;
}
}

using namespace fake;

static long fontBack = 0, fontFore = 0;
static _kernel_oserror lastError, notFound = { 0xD6, "Not found" }, badWindow = { 0x288, "Illegal window handle" },
		       unknown = { 0x1E6, "SWI not known to the test" };

_kernel_oserror *_kernel_last_oserror(void) {
	return &lastError;
}

static _kernel_oserror *Fail(_kernel_oserror *e) {
	lastError = *e;
	return &lastError;
}

static _kernel_oserror *Redraw(int32_t *b, long *r, bool update) {
	FakeWindow *w = Window(b[0]);
	if (w == nullptr)
		return Fail(&badWindow);
	int32_t clip[4] = { w->x0, w->y0, w->x1, w->y1 };
	if (update) {
		const int32_t ox = w->x0 - w->sx, oy = w->y1 - w->sy;
		clip[0] = std::max(clip[0], ox + b[1]);
		clip[1] = std::max(clip[1], oy + b[2]);
		clip[2] = std::min(clip[2], ox + b[3]);
		clip[3] = std::min(clip[3], oy + b[4]);
		updates++;
	}
	b[1] = w->x0; b[2] = w->y0; b[3] = w->x1; b[4] = w->y1;
	b[5] = w->sx; b[6] = w->sy;
	for (int i = 0; i < 4; i++)
		b[7 + i] = clip[i];
	r[0] = w->open && clip[2] > clip[0] && clip[3] > clip[1];
	return nullptr;
}

static _kernel_oserror *Swi(int swi, long *r) {
	switch (swi) {
	case OS_ReadModeVariable:
		r[2] = r[1] == 4 || r[1] == 5 ? 1 : r[1] == 11 ? 1919 : r[1] == 12 ? 1079 : 0;
		return nullptr;
	case OS_Byte:
		if (r[0] == 121)
			r[1] = ((r[1] ^ 0x80) == 0 && shiftHeld) || ((r[1] ^ 0x80) == 1 && ctrlHeld) ? 0xFF : 0;
		else if (r[0] == 71)
			r[1] = 111;
		return nullptr;
	case OS_ReadVarVal:
		return Fail(&notFound);
	case OS_Plot:
	case OS_WriteN:
		plots++;
		return nullptr;
	case OS_File: {
		const std::string path = HostPath(reinterpret_cast<const char *>(r[1]));
		struct stat st;
		if (r[0] == 5 || r[0] == 17) {
			if (path.empty() || stat(path.c_str(), &st) != 0) {
				r[0] = 0;
				return nullptr;
			}
			r[0] = S_ISDIR(st.st_mode) ? 2 : 1;
			const auto t = types.find(path);
			r[2] = static_cast<long>(0xFFF00000u | (static_cast<uint32_t>(t == types.end() ? 0xFFF : t->second) << 8));
			r[3] = 0;
			r[4] = st.st_size;
			r[5] = 3;
			return nullptr;
		}
		if (r[0] == 255 || r[0] == 16) {
			FILE *f = path.empty() ? nullptr : fopen(path.c_str(), "rb");
			if (f == nullptr)
				return Fail(&notFound);
			char *to = reinterpret_cast<char *>(r[2]);
			size_t n;
			while ((n = fread(to, 1, 65536, f)) > 0)
				to += n;
			fclose(f);
			return nullptr;
		}
		if (r[0] == 10) {
			FILE *f = path.empty() ? nullptr : fopen(path.c_str(), "wb");
			if (f == nullptr)
				return Fail(&notFound);
			fwrite(reinterpret_cast<const char *>(r[4]), 1, static_cast<size_t>(r[5] - r[4]), f);
			fclose(f);
			types[path] = static_cast<int>(r[2] & 0xFFF);
			return nullptr;
		}
		if (r[0] == 18) {
			types[path] = static_cast<int>(r[2] & 0xFFF);
			return nullptr;
		}
		if (r[0] == 8) {
			if (!path.empty())
				(void)mkdir(path.c_str(), 0777);
			return nullptr;
		}
		if (r[0] == 19)
			return Fail(&notFound);
		if (r[0] == 6) {
			if (!path.empty())
				unlink(path.c_str());
			return nullptr;
		}
		if (r[0] == 8) {
			if (!path.empty())
				mkdir(path.c_str(), 0777);
			return nullptr;
		}
		return Fail(&unknown);
	}
	case OS_GBPB: {
		if (r[0] != 10)
			return Fail(&unknown);
		const std::string path = HostPath(reinterpret_cast<const char *>(r[1]));
		std::vector<std::string> names;
		DIR *d = path.empty() ? nullptr : opendir(path.c_str());
		if (d == nullptr)
			return Fail(&notFound);
		while (struct dirent *e = readdir(d))
			if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
				names.push_back(e->d_name);
		closedir(d);
		std::sort(names.begin(), names.end());
		char *out = reinterpret_cast<char *>(r[2]);
		long at = r[4], count = 0;
		size_t used = 0;
		while (at < static_cast<long>(names.size()) && count < r[3]) {
			std::string leaf = names[static_cast<size_t>(at)];
			struct stat st;
			stat((path + "/" + leaf).c_str(), &st);
			for (char &c : leaf)
				c = c == '.' ? '/' : c;
			const size_t need = (20 + leaf.size() + 1 + 3) & ~static_cast<size_t>(3);
			if (used + need > static_cast<size_t>(r[5]))
				break;
			uint32_t w[5] = { 0xFFFFFF00u, 0, static_cast<uint32_t>(st.st_size), 3, S_ISDIR(st.st_mode) ? 2u : 1u };
			memcpy(out + used, w, 20);
			memset(out + used + 20, 0, need - 20);
			memcpy(out + used + 20, leaf.data(), leaf.size());
			used += need;
			count++;
			at++;
		}
		r[3] = count;
		r[4] = at >= static_cast<long>(names.size()) ? -1 : at;
		return nullptr;
	}
	case ColourTrans_SetGCOL:
	case Font_CurrentRGB:
		/* nobody else paints here: the colours are as they were set */
		r[1] = fontBack;
		r[2] = fontFore;
		return nullptr;
	case ColourTrans_SetFontColours:
		fontBack = r[1];
		fontFore = r[2];
		return nullptr;
	case Font_FindFont: {
		static long next = 1;
		const char *name = reinterpret_cast<const char *>(r[1]);
		if (strncmp(name, "JetBrainsMono", 13) != 0 && strncmp(name, "Corpus", 6) != 0)
			return Fail(&notFound);
		r[0] = next++;
		return nullptr;
	}
	case Font_LoseFont:
		return nullptr;
	case Font_ScanString: {
		/* every character 8 pixels wide at 2 OS units a pixel */
		const unsigned char *s = reinterpret_cast<const unsigned char *>(r[1]);
		long chars = 0;
		for (long i = 0; i < r[7]; i++)
			if ((s[i] & 0xC0) != 0x80)
				chars++;
		r[3] = chars * 8 * 2 * 400;
		fontScans++;
		return nullptr;
	}
	case Font_ReadFontMetrics: {
		int32_t *misc = reinterpret_cast<int32_t *>(r[4]);
		if (misc != nullptr) {
			misc[10] = -4000;
			misc[11] = 16000;
		}
		r[4] = 48;
		return nullptr;
	}
	case Font_ReadInfo:
		r[1] = 0; r[2] = -8; r[3] = 16; r[4] = 32;
		return nullptr;
	case Font_Paint:
		fontPaints++;
		return nullptr;
	case Wimp_Initialise:
		r[0] = 600;
		r[1] = 0x4001;
		return nullptr;
	case Wimp_CloseDown:
	case Wimp_CloseTemplate:
		return nullptr;
	case Wimp_CreateIcon: {
		/* a window's icons are numbered from 0; their flags are kept */
		const int32_t *def = reinterpret_cast<const int32_t *>(r[1]);
		std::vector<uint32_t> &of = fake::iconFlags[def[0]];
		of.push_back(static_cast<uint32_t>(def[5]));
		r[0] = static_cast<long>(of.size()) - 1;
		return nullptr;
	}
	case Wimp_SetIconState: {
		const int32_t *b = reinterpret_cast<const int32_t *>(r[1]);
		std::vector<uint32_t> &of = fake::iconFlags[b[0]];
		if (b[1] >= 0 && static_cast<size_t>(b[1]) < of.size())
			of[static_cast<size_t>(b[1])] = (of[static_cast<size_t>(b[1])] & ~static_cast<uint32_t>(b[3])) ^ static_cast<uint32_t>(b[2]);
		return nullptr;
	}
	case Wimp_GetIconState: {
		int32_t *b = reinterpret_cast<int32_t *>(r[1]);
		const std::vector<uint32_t> &of = fake::iconFlags[b[0]];
		b[6] = b[1] >= 0 && static_cast<size_t>(b[1]) < of.size() ? static_cast<int32_t>(of[static_cast<size_t>(b[1])]) : 0;
		return nullptr;
	}
	case Wimp_CreateMenu:
	case Wimp_CreateSubMenu:
		/* what was opened: a menu block, a window, or -1 to close */
		fake::menuOpened = r[1];
		fake::menusOpened += r[1] != -1 ? 1 : 0;
		return nullptr;
	case Wimp_GetCaretPosition:
		reinterpret_cast<int32_t *>(r[1])[0] = fake::caretWindow;
		return nullptr;
	case OS_ConvertStandardDateAndTime:
	case OS_FSControl:
		return Fail(&notFound);
	case Wimp_DeleteIcon:
	case Wimp_ResizeIcon:
	case Wimp_SetColour:
	case Wimp_PlotIcon:
	case Wimp_ProcessKey:
	case Wimp_DragBox:
	case Wimp_TransferBlock:
		return nullptr;
	case Wimp_OpenTemplate:
		return Fail(&notFound);
	case Wimp_CreateWindow: {
		const int32_t *def = reinterpret_cast<const int32_t *>(r[1]);
		FakeWindow w;
		w.handle = nextHandle++;
		w.x0 = def[0]; w.y0 = def[1]; w.x1 = def[2]; w.y1 = def[3];
		w.flags = static_cast<uint32_t>(def[7]);
		memcpy(w.extent, def + 10, sizeof w.extent);
		windows[w.handle] = w;
		r[0] = w.handle;
		return nullptr;
	}
	case Wimp_DeleteWindow: {
		FakeWindow *w = Window(reinterpret_cast<const int32_t *>(r[1])[0]);
		if (w == nullptr)
			return Fail(&badWindow);
		w->deleted = true;
		return nullptr;
	}
	case Wimp_OpenWindow: {
		const int32_t *b = reinterpret_cast<const int32_t *>(r[1]);
		FakeWindow *w = Window(b[0]);
		if (w == nullptr)
			return Fail(&badWindow);
		w->x0 = b[1]; w->y0 = b[2]; w->x1 = b[3]; w->y1 = b[4];
		/* the scroll offsets kept inside the extent, as the Wimp does */
		const int32_t maxY = 0, minY = w->extent[1] + (w->y1 - w->y0);
		w->sx = std::max(b[5], 0);
		w->sy = std::clamp(b[6], std::min(minY, maxY), maxY);
		if (static_cast<uint32_t>(r[2]) == 0x4B534154u) {
			w->parent = static_cast<int32_t>(r[3]);
			r[2] = 0;
		}
		w->open = true;
		return nullptr;
	}
	case Wimp_CloseWindow: {
		FakeWindow *w = Window(reinterpret_cast<const int32_t *>(r[1])[0]);
		if (w == nullptr)
			return Fail(&badWindow);
		w->open = false;
		if (caretWindow == w->handle)
			caretWindow = 0;
		return nullptr;
	}
	case Wimp_GetWindowState: {
		int32_t *b = reinterpret_cast<int32_t *>(r[1]);
		FakeWindow *w = Window(b[0]);
		if (w == nullptr)
			return Fail(&badWindow);
		b[1] = w->x0; b[2] = w->y0; b[3] = w->x1; b[4] = w->y1; b[5] = w->sx; b[6] = w->sy; b[7] = -1;
		b[8] = static_cast<int32_t>((w->flags & ~(1u << 16)) | (w->open ? 1u << 16 : 0));
		return nullptr;
	}
	case Wimp_GetWindowInfo: {
		/* the header only (bit 0 of the pointer), as wimp.cxx asks */
		int32_t *b = reinterpret_cast<int32_t *>(r[1] & ~3L);
		FakeWindow *w = Window(b[0]);
		if (w == nullptr)
			return Fail(&badWindow);
		b[1] = w->x0; b[2] = w->y0; b[3] = w->x1; b[4] = w->y1; b[5] = w->sx; b[6] = w->sy; b[7] = -1;
		b[8] = static_cast<int32_t>((w->flags & ~(1u << 16)) | (w->open ? 1u << 16 : 0));
		memcpy(b + 11, w->extent, sizeof w->extent);
		return nullptr;
	}
	case Wimp_GetWindowOutline: {
		int32_t *b = reinterpret_cast<int32_t *>(r[1]);
		FakeWindow *w = Window(b[0]);
		if (w == nullptr)
			return Fail(&badWindow);
		b[1] = w->x0; b[2] = w->y0; b[4] = w->y1 + ((w->flags & (1u << 26)) ? 44 : 0);
		b[3] = w->x1 + ((w->flags & (1u << 28)) ? 44 : 0);   /* a scroll bar */
		return nullptr;
	}
	case Wimp_SetExtent: {
		FakeWindow *w = Window(static_cast<int32_t>(r[0]));
		if (w == nullptr)
			return Fail(&badWindow);
		memcpy(w->extent, reinterpret_cast<const int32_t *>(r[1]), sizeof w->extent);
		return nullptr;
	}
	case Wimp_RedrawWindow:
		return Redraw(reinterpret_cast<int32_t *>(r[1]), r, false);
	case Wimp_UpdateWindow:
		return Redraw(reinterpret_cast<int32_t *>(r[1]), r, true);
	case Wimp_GetRectangle:
		r[0] = 0;
		return nullptr;
	case Wimp_ForceRedraw:
		forcedRedraws++;
		return nullptr;
	case Wimp_SetCaretPosition:
		caretWindow = static_cast<int32_t>(r[0]);
		return nullptr;
	case Wimp_GetPointerInfo: {
		int32_t *b = reinterpret_cast<int32_t *>(r[1]);
		b[0] = b[1] = 0;
		b[2] = pointerButtons;
		b[3] = b[4] = -1;
		return nullptr;
	}
	case Wimp_TextOp:
		if ((r[0] & 0xFF) == 1)
			r[0] = 16 * static_cast<long>(strlen(reinterpret_cast<const char *>(r[1])));
		else if ((r[0] & 0xFF) == 4)
			snprintf(reinterpret_cast<char *>(r[2]), static_cast<size_t>(r[3]), "%.*s", static_cast<int>(r[4] / 16),
				 reinterpret_cast<const char *>(r[1]));
		return nullptr;
	case Wimp_ReadPalette: {
		long *pal = reinterpret_cast<long *>(r[1]);
		for (int i = 0; i < 8; i++)
			pal[i] = static_cast<long>(static_cast<uint32_t>(0xFF - i * 0x24) * 0x01010100u);
		return nullptr;
	}
	case Wimp_SpriteOp:
		return strncmp(reinterpret_cast<const char *>(r[2]), "small_", 6) == 0 ? nullptr : Fail(&notFound);
	case Wimp_ReportError:
		reportErrors++;
		lastReport = reinterpret_cast<const _kernel_oserror *>(r[0])->errmess;
		r[1] = 1;
		return nullptr;
	case Wimp_SendMessage: {
		int32_t *b = reinterpret_cast<int32_t *>(r[1]);
		b[1] = 0x4001;
		b[2] = nextRef++;
		FakeMessage m;
		m.kind = static_cast<int>(r[0]);
		m.to = static_cast<int32_t>(r[2]);
		m.block.assign(b, b + std::clamp(b[0] / 4, 5, 64));
		messages.push_back(m);
		return nullptr;
	}
	case Wimp_ReadSysInfo:
		r[0] = r[0] == 64 ? 1 : 0;                     /* the Modern look, light */
		return nullptr;
	case Wimp_StartTask:
		startedTasks.push_back(reinterpret_cast<const char *>(r[0]));
		return nullptr;
	default:
		fprintf(stderr, "fakeos: SWI &%X is not known to the test\n", static_cast<unsigned>(swi));
		return Fail(&unknown);
	}
}

_kernel_oserror *_swix(int swi, unsigned int mask, ...) {
	long r[10] = {};
	va_list args;
	va_start(args, mask);
	for (int i = 0; i < 10; i++)
		if (mask & (1u << i))
			r[i] = va_arg(args, long);
	_kernel_oserror *e = Swi(swi, r);
	for (int i = 0; i < 10; i++)
		if (mask & (1u << (31 - i))) {
			long *out = va_arg(args, long *);
			if (e == nullptr && out != nullptr)
				*out = r[i];
		}
	va_end(args);
	return e;
}
