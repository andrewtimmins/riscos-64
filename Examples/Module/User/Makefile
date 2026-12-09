# usecount: a program that calls the Counter module's SWIs.  It finds
# the module's h.counter through -I .. (the SDK's compiler looks in h
# for "counter.h").

COMPONENT := usecount
CFLAGS    += -I ..

include $(or $(SDK),$(RISCOS64_SDK))/Makefiles/CUtil
