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

/* speed.cxx: the speed timers (Doc.Plans.DevTools 7 and 10.4: the Pi
 * gate).  Run() makes three files beside its report (C of 10,000 and of
 * 50,000 lines, and 10 MB of C, which is over the large-file size and so
 * is opened without colouring), and for each times, in the real window:
 *
 *   open        reading the file, giving it to Scintilla, the first paint
 *   page        Page Down and the repaint, fifty times (ms a redraw)
 *   line        scrolling one line (the Wimp moves the screen; one line
 *               is painted), fifty times
 *   repaint     the whole view painted again, ten times
 *   key         a character typed and painted (keystroke to paint), fifty
 *               times: the editor alone, and with the minimap and the
 *               status bar brought up to date as a real key does
 *
 * with the Font Manager's and the VDU's share of each (PlatRISCOS's
 * counters).  Log() keeps a running record of real keystrokes instead. */

#include "studio.h"
#include "wimp.h"

#include <cstdarg>

using namespace Scintilla::Internal;

namespace frame {
void Settle();
}

namespace {

std::string logFile, report;
uint64_t keyCount = 0, keySum = 0, keyMax = 0;

std::string MakeC(size_t lines, size_t bytes) {
	static const char *const body[] = {
		"static int32_t fn_%u(const uint8_t *data, size_t length, uint32_t seed)\n",
		"{\n",
		"\tuint32_t hash = seed ^ 0x%08Xu;   /* line %u of the test file */\n",
		"\tfor (size_t i = 0; i < length; i++) {\n",
		"\t\thash = (hash << 5) + hash + data[i];\n",
		"\t\tif ((hash & 0xFF) == 0x%02X && i + %u < length)\n",
		"\t\t\thash ^= (uint32_t)data[i + %u] << 16;\n",
		"\t}\n",
		"\tprintf(\"fn_%u: %%08X after %%zu bytes\\n\", hash, length);\n",
		"\treturn (int32_t)(hash %% %u);\n",
		"}\n",
		"\n",
	};
	std::string out = "#include <stdint.h>\n#include <stdio.h>\n\n";
	size_t n = 3;
	unsigned k = 0;
	char line[160];
	while (lines ? n < lines : out.size() < bytes) {
		const char *f = body[n % 12];
		snprintf(line, sizeof line, f, k, k * 2654435761u, k % 250 + 1, k % 7 + 1);
		if (n % 12 == 2)
			snprintf(line, sizeof line, f, k * 2654435761u, static_cast<unsigned>(n));
		if (n % 12 == 5)
			snprintf(line, sizeof line, f, k & 0xFF, k % 7 + 1);
		out += line;
		n++;
		if (n % 12 == 0)
			k++;
	}
	return out;
}

double Ms(uint64_t ns) { return static_cast<double>(ns) / 1e6; }

void Line(const char *format, ...) {
	char buffer[400];
	va_list args;
	va_start(args, format);
	vsnprintf(buffer, sizeof buffer, format, args);
	va_end(args);
	report += buffer;
	report += "\n";
}

/* Fifty (or n) goes of something, each timed: the mean and the worst, and
 * what the Font Manager and the VDU were asked for in each. */
void Times(const char *name, int n, const std::function<void(int)> &go) {
	uint64_t sum = 0, worst = 0;
	RiscOS::ResetCounters();
	for (int i = 0; i < n; i++) {
		const uint64_t t0 = RiscOS::NowNs();
		go(i);
		const uint64_t t = RiscOS::NowNs() - t0;
		sum += t;
		worst = std::max(worst, t);
	}
	const RiscOS::Counters &c = RiscOS::Count();
	Line("  %-22s mean %7.2f ms  worst %7.2f ms   each: Font_Paint %5.1f calls %6.2f ms, Font_ScanString %5.1f calls "
	     "%6.2f ms, plots %6.1f %6.2f ms",
	     name, Ms(sum) / n, Ms(worst), static_cast<double>(c.paintCalls) / n, Ms(c.paintNs) / n,
	     static_cast<double>(c.scanCalls) / n, Ms(c.scanNs) / n, static_cast<double>(c.plotCalls) / n, Ms(c.plotNs) / n);
}

std::string testDir = "<Wimp$ScrapDir>";

void One(const char *what, size_t lines, size_t bytes, const char *leaf) {
	const std::string path = testDir + "." + leaf;
	const std::string text = MakeC(lines, bytes);
	if (!FileWrite(path, text, 0xFFF)) {
		Line("%s: the test file %s could not be written", what, path.c_str());
		return;
	}
	const uint64_t t0 = RiscOS::NowNs();
	frame::OpenFile(path);
	View *v = frame::Active();
	if (v == nullptr) {
		Line("%s: not opened", what);
		return;
	}
	frame::Settle();
	v->PaintAllNow();
	const uint64_t open = RiscOS::NowNs() - t0;
	const long count = static_cast<long>(v->Send(SCI_GETLINECOUNT));
	Line("%s: %ld lines, %zu bytes, %ld lines on the screen", what, count, text.size(),
	     static_cast<long>(v->Send(SCI_LINESONSCREEN)));
	Line("  %-22s %7.2f ms", "open and first paint", Ms(open));
	Times("page down and paint", 50, [&](int) {
		v->Send(SCI_PAGEDOWN);
		v->Flush();
	});
	Times("one line down", 50, [&](int) {
		v->Send(SCI_LINESCROLL, 0, 1);
		v->Flush();
	});
	Times("whole view repaint", 10, [&](int) { v->PaintAllNow(); });
	v->Send(SCI_GOTOLINE, static_cast<uptr_t>(count / 2));
	v->Send(SCI_LINEEND);
	frame::Settle();
	Times("key, editor alone", 50, [&](int i) {
		v->Key('a' + i % 26);
		v->Flush();
	});
	Times("key, whole window", 50, [&](int i) {
		v->Key('a' + i % 26);
		frame::Settle();
	});
	v->Send(SCI_GOTOLINE, static_cast<uptr_t>(count - 1));
	const uint64_t t1 = RiscOS::NowNs();
	frame::Settle();
	v->PaintAllNow();
	Line("  %-22s %7.2f ms", "jump to the last line", Ms(RiscOS::NowNs() - t1));
	while (v->Send(SCI_CANUNDO))
		v->Send(SCI_UNDO);
	v->Send(SCI_SETSAVEPOINT);
	frame::Do("file.close");
	(void)_swix(OS_File, _INR(0, 1), 6L, path.c_str());
}

}

namespace speed {

void Run(const std::string &file) {
	report.clear();
	if (!Parent(file).empty())
		testDir = Parent(file);                    /* the test's files go beside its report */
	wimp::State s {};
	(void)wimp::GetState(frame::Handle(), s);
	Line("!Studio speed test: window %d by %d OS units, font %s %d point, minimap %s, theme %s", s.x1 - s.x0,
	     s.y1 - s.y0, settings.font.c_str(), settings.fontSize, settings.minimap ? "on" : "off",
	     settings.theme.empty() ? "(desktop)" : settings.theme.c_str());
	RiscOS::timing = true;
	One("10,000 line C file", 10000, 0, "StudioT10k/c");
	One("50,000 line C file", 50000, 0, "StudioT50k/c");
	One("10 MB file (large-file mode: not coloured)", 0, 10u << 20, "StudioT10M/c");
	RiscOS::timing = false;
	Line("Gate (Doc.Plans.DevTools 10.4): typing, scrolling a 50,000 line file, opening a 10 MB file.");
	if (FileWrite(file, report, 0xFFF))
		frame::Status("Speed test: report written to " + file);
	else
		frame::Status("Speed test: the report could not be written to " + file);
}

void Log(const std::string &file) {
	logFile = file;
}

void Keystroke(uint64_t startNs) {
	if (logFile.empty())
		return;
	const uint64_t t = RiscOS::NowNs() - startNs;
	keyCount++;
	keySum += t;
	keyMax = std::max(keyMax, t);
	if (keyCount % 50 == 0) {
		char line[160];
		snprintf(line, sizeof line, "keys %llu: keystroke to paint mean %.2f ms, worst %.2f ms\n",
			 static_cast<unsigned long long>(keyCount), Ms(keySum) / static_cast<double>(keyCount), Ms(keyMax));
		report += line;
		(void)FileWrite(logFile, report, 0xFFF);
	}
}

}
