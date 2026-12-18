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
# The thumbnails' host tests (Doc.Plans.Thumbnails 5): MD5 against RFC
# 1321's suite, the URI and Thumb::MTime, the PNG text reader, the
# resampler, and the GIF decoder against pictures PIL makes and reads;
# and a viewer's height as its contents change (h.viewsize).
#
#   gmake          build and run

WORK := work

.PHONY: all clean
all: $(WORK)/thumbtest $(WORK)/bintest $(WORK)/safebootest $(WORK)/viewsizetest
	python3 mkgifs $(WORK)
	$(WORK)/thumbtest $(WORK)
	$(WORK)/bintest
	$(WORK)/safebootest
	$(WORK)/viewsizetest

$(WORK)/inc/thumbname.h: ../h/thumbname
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/gif.h: ../h/gif
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/thumbtest: c/thumbtest ../c/thumbname ../c/gif $(WORK)/inc/thumbname.h $(WORK)/inc/gif.h
	gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -DTHUMBNAME_HOST -I$(WORK)/inc \
	    -o $@ -x c c/thumbtest -x c ../c/thumbname -x c ../c/gif

# The Bin's path logic and migration plan (h.binpath).
$(WORK)/bintest: c/bintest ../h/binpath
	@mkdir -p $(WORK)
	gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -o $@ -x c c/bintest

# Which lines of a !Boot the Filer runs on sight from elsewhere (h.safeboot).
$(WORK)/safebootest: c/safebootest ../h/safeboot
	@mkdir -p $(WORK)
	gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -o $@ -x c c/safebootest

# How tall a viewer is when its contents change (h.viewsize).
$(WORK)/viewsizetest: c/viewsizetest ../h/viewsize
	@mkdir -p $(WORK)
	gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -o $@ -x c c/viewsizetest

clean:
	rm -rf $(WORK)
