# Skeleton: a relocatable module (Docs.03-Makefiles, Docs.10-Modules).
#
#   make                 build the module Skeleton
#   make PROFILE=debug   build it for debugging
#   make clean           remove what the build made
#
# OBJS names the objects, each from the source of the same name in c.
# The module's header, its * commands and its SWIs are described in
# cmhg.SkeletonHdr, and its version in VersionNum.

COMPONENT = Skeleton
OBJS      = skeleton
CFLAGS    =

include $(or $(SDK),$(RISCOS64_SDK))/Makefiles/CModule
