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
# Tools.sdkdist: the RiscOS-64 SDK's distributions (ReadMe).
#
#   gmake dist          both: the Linux cross SDK and the board's RiscOS64SDK
#   gmake linux         the Linux one only
#   gmake board         the board's only (needs the native gcc, binutils
#                       and make packages: cd Sources/Ports && ./mkpkg gcc binutils make)
#   gmake resources     the applications' sprites and the examples'
#                       Templates (mkres), after changing mkres
#   gmake clean

TREE := ../..

.PHONY: dist linux board prerequisites resources clean
dist: prerequisites
	./mkdist linux board

linux board: prerequisites
	./mkdist $@

prerequisites:
	$(MAKE) -C $(TREE)/Tools
	$(MAKE) -C $(TREE)/Sources/Lib/CLib sdk cxx ports
	$(MAKE) -C $(TREE)/Sources/Lib/KernelLib
	$(MAKE) -C $(TREE)/Sources/Lib/RISC_OSLib

resources:
	python3 -I mkres $(TREE)

clean:
	rm -rf work
