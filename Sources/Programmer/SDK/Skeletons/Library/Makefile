# Skeleton: a library (Docs.03-Makefiles).
#
#   make                 build libskeleton.a
#   make PROFILE=debug   build it for debugging
#   make export          copy it into the SDK's Lib and its headers into
#                        Include.Libraries.skeleton, where every project
#                        finds them: #include "skeleton.h", LIBS = -lskeleton
#   make clean           remove what the build made
#
# OBJS names the objects, each from the source of the same name in c;
# HEADERS the headers in h that other projects include.

COMPONENT = skeleton
OBJS      = skeleton
HEADERS   = skeleton
CFLAGS    =

include $(or $(SDK),$(RISCOS64_SDK))/Makefiles/CLibrary
