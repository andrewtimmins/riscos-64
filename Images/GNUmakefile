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
# Every board from one list (Images.ReadMe; Doc.Plans.Portability 3):
#
#   gmake allboards   the card's shared parts (Tools.card.mkparts: !AppStore,
#                     !UnixGUI and AppsUnix, $.Developer), then for each
#                     board its ROM, its card's !Boot and Apps ("gmake boot")
#                     and its first partition's files ("gmake cardfiles"),
#                     then Tools.parity over all of them, which fails the
#                     build on any gap without a hardware reason in
#                     Parity.exceptions and writes work/parity.txt
#   gmake cards       allboards, then each board's whole card image (large:
#                     about 7 GB each; check df first)
#   gmake parity      the check and the report alone, on what is built
#
# PORTSWORK (FreeRDP and SANE for !Remote and !Scan) and PKGS (the ports'
# packages for mkparts) are passed on.  A part the ports' long build has
# not made is PENDING: it is in the report, and the build fails on it
# unless CARD_ALLOW_PENDING=1.

ROOT   := $(abspath ..)
BOARDS := BCM2837 RK3399 BCM2712
REPORT := $(ROOT)/Images/work/parity.txt

.PHONY: allboards cards parity parts $(BOARDS)

allboards: parts $(BOARDS)
	@$(MAKE) --no-print-directory parity

parts:
	PKGS=$(or $(PKGS),$(ROOT)/Sources/Ports/work/pkgs) bash $(ROOT)/Tools/card/mkparts

# One board at a time: each builds the shared components in its own
# order, and two at once would race in the same work folders.
BCM2837: parts
	$(MAKE) -C BCM2837 all boot cardfiles
RK3399: BCM2837
	$(MAKE) -C RK3399 all boot cardfiles
BCM2712: RK3399
	$(MAKE) -C BCM2712 all boot cardfiles

parity:
	@mkdir -p $(dir $(REPORT))
	python3 -I $(ROOT)/Tools/parity --root $(ROOT) --report $(REPORT) \
	  $(if $(CARD_ALLOW_PENDING),--allow-pending)

cards: allboards
	$(MAKE) -C BCM2837 image
	$(MAKE) -C RK3399 card
