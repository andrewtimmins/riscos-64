# Windows ARM64 test programs for WindowsSubsystem (Doc.Plans.
# WindowsSubsystem 6): hello.exe (console), winhello.exe (a window) and
# wintone.exe (sound through winmm, so through winepulse), wingpu.exe (the
# GPU a program's OpenGL and Direct3D 9 reach),
# built with llvm-mingw's aarch64-w64-mingw32 compiler (LLVM_MINGW, its
# directory; github.com/mstorsjo/llvm-mingw, an ucrt Ubuntu x86_64 release).
CC := $(LLVM_MINGW)/bin/aarch64-w64-mingw32-gcc

all: work/hello.exe work/winhello.exe work/wintone.exe work/wingpu.exe

# The host tests of the desktop side (Doc.Plans.WindowsSubsystem 8): file
# types (WindowsSubsystem c.types), Wine's registry file and the frame list
# (Configure c.winereg), shell links, icons to sprites, $.Apps.Windows from
# shortcuts and !AppStore's Windows catalogue (test_win.py).  DL: a
# directory holding the catalogue's downloads, for their checks too.
WS  := ../../../../Sources/WindowsSubsystem
CFG := ../../../../Sources/SystemRes/DesktopBoot/Configure
.PHONY: hosttest
hosttest: work/hosttest work/papertest
	work/hosttest
	work/papertest
	python3 -I test_win.py $(DL)

work/hosttest: c/hosttest $(WS)/c/types $(WS)/h/types $(CFG)/c/winereg $(CFG)/h/winereg
	@mkdir -p work/inc
	cp $(WS)/h/types work/inc/types.h
	cp $(CFG)/h/winereg work/inc/winereg.h
	cc -std=c11 -O1 -Wall -Wextra -Werror -Istub -Iwork/inc -o $@ \
	  -x c c/hosttest -x c $(WS)/c/types -x c $(CFG)/c/winereg

work/papertest: c/papertest ../Setup/c/winpaper ../Setup/h/winpaper
	@mkdir -p work/inc
	cp ../Setup/h/winpaper work/inc/winpaper.h
	cc -std=c11 -O1 -Wall -Wextra -Werror -D_GNU_SOURCE -Iwork/inc -o $@ -x c c/papertest -x c ../Setup/c/winpaper

work/hello.exe: hello.c
	@mkdir -p work
	$(CC) -O2 -s -o $@ $<

work/winhello.exe: winhello.c
	@mkdir -p work
	$(CC) -O2 -s -municode -mwindows -o $@ $<

work/wintone.exe: wintone.c
	@mkdir -p work
	$(CC) -O2 -s -o $@ $< -lwinmm

work/wingpu.exe: wingpu.c
	@mkdir -p work
	$(CC) -O2 -s -Wall -Wextra -Werror -o $@ $< -lopengl32 -ld3d9 -lgdi32

clean:
	rm -rf work
