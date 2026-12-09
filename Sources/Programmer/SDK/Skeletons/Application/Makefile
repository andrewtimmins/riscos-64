# Skeleton: a desktop application (Docs.03-Makefiles, Docs.04-Desktop).
#
#   make                 build !Skeleton.!RunImage
#   make PROFILE=debug   build it for debugging
#   make clean           remove what the build made
#
# OBJS names the objects, each from the source of the same name in c
# (c++ for C++, with LINK_TYPE = C++); LIBS the libraries, CFLAGS the
# compiler's options and LDFLAGS the linker's.  The application's other
# files (!Run, !Boot, !Sprites, Templates, Messages) are kept in
# !Skeleton and the build does not touch them.

COMPONENT = Skeleton
OBJS      = skeleton
LIBS      =
CFLAGS    =
LDFLAGS   =

include $(or $(SDK),$(RISCOS64_SDK))/Makefiles/CApp
