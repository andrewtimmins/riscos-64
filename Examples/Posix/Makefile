# wc: a POSIX program, unchanged (Doc.SDK.11-Porting).
# Nothing in c/wc knows it is on RiscOS-64: the C library gives it
# getopt, stdio and POSIX file names.

COMPONENT := wc
CFLAGS    += -std=c99 -D_POSIX_C_SOURCE=200809L

include $(or $(SDK),$(RISCOS64_SDK))/Makefiles/CUtil
