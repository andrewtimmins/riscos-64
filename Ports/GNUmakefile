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
# The ports (ReadMe; Doc.Plans.Packages 4.4).
#
#   gmake ports     every recipe built (where its input hash changed), the
#                   repository work/repo/edge made, checked, and @base
#                   installed into work/root and verified (mkrepo)
#   gmake publish   edge copied to 8.00, once the board has passed it, and
#                   sent to PUBLISH_TO (an rsync destination) if given
#   gmake test      test/rpktest: the archive writer and reader, no build
#   gmake clean     work/ (the builds, packages and repository; the
#                   downloads are in PORTS_CACHE, outside the tree)
WORK       := work
PUBLISH_TO ?=

.PHONY: all ports publish test clean

all: ports

ports:
	@$(MAKE) -s -C ../Sources/Lib/CLib sdk cxx
	./mkrepo -w $(WORK)

publish:
	@test -s $(WORK)/repo/edge/aarch64/Index || { echo "publish: gmake ports first"; exit 1; }
	rm -rf $(WORK)/repo/8.00
	cp -a $(WORK)/repo/edge $(WORK)/repo/8.00
	$(if $(PUBLISH_TO),rsync -a --delete $(WORK)/repo/8.00 $(PUBLISH_TO)/,@echo "publish: $(WORK)/repo/8.00 made; PUBLISH_TO= to send it")

test:
	python3 -I test/rpktest

clean:
	rm -rf $(WORK)
