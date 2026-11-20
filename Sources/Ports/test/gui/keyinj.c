/* keyinj: type text as key transitions (EventV event 11, internal key
 * numbers) so it reaches the window with the caret as real keys do: a
 * Wayland surface takes key numbers, not the keyboard buffer (*Key). */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "kernel.h"
#include "swis.h"
static void ev(int down, int key)
{
	struct timespec t = { 0, 30 * 1000 * 1000 };
	_swix(OS_GenerateEvent, _INR(0, 2), 11, down, key);
	nanosleep(&t, NULL);
}
static void tap(int key, int shift)
{
	if (shift) ev(1, 0x4C);
	ev(1, key); ev(0, key);
	if (shift) ev(0, 0x4C);
}
int main(int argc, char **argv)
{
	static const char *row = "abcdefghijklmnopqrstuvwxyz";
	static const int let[26] = { 0x3C,0x52,0x50,0x3E,0x29,0x3F,0x40,0x41,0x2E,0x42,0x43,0x44,0x54,
		0x53,0x2F,0x30,0x27,0x2A,0x3D,0x2B,0x2D,0x51,0x28,0x4F,0x2C,0x4E };
	for (int a = 1; a < argc; a++) {
		for (const char *p = argv[a]; *p; p++) {
			char c = *p; const char *q;
			if (c >= 'A' && c <= 'Z') { tap(let[c - 'A'], 1); continue; }
			if ((q = strchr(row, c)) && c) { tap(let[q - row], 0); continue; }
			if (c >= '1' && c <= '9') { tap(0x11 + (c - '1'), 0); continue; }
			switch (c) {
			case '0': tap(0x1A, 0); break;
			case ' ': tap(0x5F, 0); break;
			case '-': tap(0x1B, 0); break;
			case '.': tap(0x56, 0); break;
			case '/': tap(0x57, 0); break;
			case ';': tap(0x45, 0); break;
			case '|': tap(0x4D, 1); break;   /* 102nd key, shifted, on gb */
			case '\n': case '~': tap(0x47, 0); break;
			default: break;
			}
		}
		if (a < argc - 1) tap(0x5F, 0);
	}
	return 0;
}
