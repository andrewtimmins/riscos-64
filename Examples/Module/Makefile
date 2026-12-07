# Counter: a relocatable module in C with two SWIs, a * command, a
# service handler and its own Messages in ResourceFS; User holds a
# program that calls it.  make builds both.

COMPONENT := Counter
OBJS      := counter
RESOURCES := Resources/UK/Messages Resources.Counter.Messages

include $(or $(SDK),$(RISCOS64_SDK))/Makefiles/CModule

all: user
.PHONY: user
user:
	$(MAKE) -C User

clean::
	$(MAKE) -C User clean
