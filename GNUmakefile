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
# The top of the tree: the same as ./build (BUILDING.md), for those who
# type gmake.  Each board's own makefile is in Images/<board>.
#
#   gmake doctor | toolchain | reference | ports
#   gmake pi3 | pinebook | pi5          a board's ROM and its card's !Boot and Apps
#   gmake image-pi | image-pinebook     a card image
#   gmake all

.PHONY: help doctor toolchain reference ports pi3 pinebook pi5 image-pi image-pinebook all

help:
	@./build help

doctor toolchain reference ports pi3 pinebook pi5 all:
	@./build $@

image-pi image-pinebook:
	@./build image $(patsubst image-%,%,$@)
