# Windows ARM64 test programs for WindowsSubsystem (Doc.Plans.
# WindowsSubsystem 6): hello.exe (console) and winhello.exe (a window),
# built with llvm-mingw's aarch64-w64-mingw32 compiler (LLVM_MINGW, its
# directory; github.com/mstorsjo/llvm-mingw, an ucrt Ubuntu x86_64 release).
CC := $(LLVM_MINGW)/bin/aarch64-w64-mingw32-gcc

all: work/hello.exe work/winhello.exe

work/hello.exe: hello.c
	@mkdir -p work
	$(CC) -O2 -s -o $@ $<

work/winhello.exe: winhello.c
	@mkdir -p work
	$(CC) -O2 -s -municode -mwindows -o $@ $<

clean:
	rm -rf work
