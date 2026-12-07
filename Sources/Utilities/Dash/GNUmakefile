# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# Dash: the Debian Almquist shell, POSIX's sh, as a CLib program (ReadMe).
# upstream/ is dash 0.5.13.6 as released, untouched; riscos64/config.h is
# what its configure wrote.  Upstream's own build makes six of its sources
# with programs and scripts of its own, run on the machine that builds it
# (src/Makefile.am): they are made here the same way, in $(GEN).  The
# shell is put in ResourceFS by this module with its own files, as
# Resources:$.Resources.Dash.sh, which is /bin/sh (ReadMe, "/bin/sh").

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
GEN      := $(WORK)/gen
SRC      := upstream/src

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

# As upstream's src/Makefile.am compiles it: its config.h included first,
# BSD and SHELL defined, -Wall.
DASH_CPPFLAGS := -include riscos64/config.h -DBSD=1 -DSHELL -I$(GEN) -I$(SRC)
DASH_CFLAGS   := $(SDK_FLAGS) -O2 -g -MMD -MP -Wall $(DASH_CPPFLAGS)

DASH_CFILES := alias.c arith_yacc.c arith_yylex.c cd.c error.c eval.c exec.c expand.c \
               histedit.c input.c jobs.c mail.c main.c memalloc.c miscbltin.c \
               mystring.c options.c parser.c redir.c show.c trap.c output.c \
               bltin/printf.c system.c bltin/test.c bltin/times.c var.c
DASH_GENERATED := builtins.c init.c nodes.c signames.c syntax.c
DASH_OBJS := $(patsubst %.c,$(OBJ)/dash/%.o,$(DASH_CFILES)) \
             $(patsubst %.c,$(OBJ)/gen/%.o,$(DASH_GENERATED))

HOSTCC   ?= gcc
HOST_CFLAGS := -g -O2 -Wall -DBSD=1 -DSHELL

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/Dash $(WORK)/shtest,e1f

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

# Upstream's generated sources (src/Makefile.am's rules, in $(GEN)).
$(GEN)/token.h $(GEN)/token_vars.h &: $(SRC)/mktokens
	@mkdir -p $(GEN)
	cd $(GEN) && TMPDIR=. sh ../../$(SRC)/mktokens

$(GEN)/builtins.def: $(SRC)/builtins.def.in riscos64/config.h $(SDK_LIBS)
	@mkdir -p $(GEN)
	$(CC) $(SDK_FLAGS) $(DASH_CPPFLAGS) -E -x c -o $@ $<

$(GEN)/builtins.c $(GEN)/builtins.h &: $(SRC)/mkbuiltins $(GEN)/builtins.def
	cd $(GEN) && sh ../../$(SRC)/mkbuiltins builtins.def

$(GEN)/mk%: $(SRC)/mk%.c $(GEN)/token.h
	$(HOSTCC) $(HOST_CFLAGS) -I$(GEN) -I$(SRC) -o $@ $<

$(GEN)/init.c: $(GEN)/mkinit $(addprefix $(SRC)/,$(DASH_CFILES))
	cd $(SRC) && ../../$(GEN)/mkinit $(DASH_CFILES) && mv init.c ../../$(GEN)/init.c

$(GEN)/nodes.c $(GEN)/nodes.h &: $(GEN)/mknodes $(SRC)/nodetypes $(SRC)/nodes.c.pat
	cd $(GEN) && ./mknodes ../../$(SRC)/nodetypes ../../$(SRC)/nodes.c.pat

$(GEN)/syntax.c $(GEN)/syntax.h &: $(GEN)/mksyntax
	cd $(GEN) && ./mksyntax

# signames.c is ours (riscos64/signames.c), not mksignames.c's output:
# mksignames.c is GNU Bash's, GPL-2.0-or-later (upstream COPYING), and the
# only part of dash not under its BSD licence (Tools.licence ReadMe).
$(GEN)/signames.c: riscos64/signames.c
	@mkdir -p $(GEN)
	cp $< $@

GEN_HEADERS := $(GEN)/token.h $(GEN)/token_vars.h $(GEN)/builtins.h $(GEN)/nodes.h $(GEN)/syntax.h

$(OBJ)/dash/%.o: $(SRC)/%.c $(GEN_HEADERS) riscos64/config.h $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CC) $(DASH_CFLAGS) $(FLAGS_$*) -c -o $@ $<

# expand.c defines GLOB_ALTDIRFUNC again for any C library but glibc's
# (expand.c:1476, after system.h:146 defined it for its own pattern
# matching), which the preprocessor warns of on every build that is not
# glibc's.  Only the preprocessor's warnings are left out, and only here.
FLAGS_expand := -Wp,-w

$(OBJ)/gen/%.o: $(GEN)/%.c $(GEN_HEADERS) riscos64/config.h $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CC) $(DASH_CFLAGS) -c -o $@ $<

$(WORK)/dash.elf: $(DASH_OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(DASH_OBJS)

$(WORK)/sh,e1f: $(WORK)/dash.elf
	$(CROSS)strip -o $@ $<

# shtest: /bin/sh from C (system, popen, posix_spawn, execve), run on the
# machine by hand; not in the ROM.
$(OBJ)/sdk/shtest.o: test/shtest.c $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -c -o $@ $<

$(WORK)/shtest,e1f: $(OBJ)/sdk/shtest.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $(WORK)/shtest.elf $(OBJ)/sdk/shtest.o
	$(CROSS)strip -o $@ $(WORK)/shtest.elf

# The module: *Sh, and the shell in ResourceFS.
$(OBJ)/DashHdr.s $(OBJ)/DashHdr.h &: cmhg/DashHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/DashHdr.s -d $(OBJ)/DashHdr.h cmhg/DashHdr

$(OBJ)/DashHdr.o: $(OBJ)/DashHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/DashHdr.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := Dash
RES_FILES :=
RES_EXTRA := $(WORK)/sh,e1f Resources.Dash.sh
include $(TOOLS)/mk/resources.mk

$(WORK)/Dash.elf: $(OBJ)/DashHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                  $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/DashHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/Dash: $(WORK)/Dash.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d $(OBJ)/dash/*.d $(OBJ)/dash/bltin/*.d $(OBJ)/gen/*.d)

clean:
	rm -rf $(WORK)
