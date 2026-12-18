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
# Load programs for the boards (not part of any image):
#   gmake    work/ggmlload,e1f: llama.cpp's thread pool on OS_Thread and
#            OS_Futex without the model (ggmlload.c says how to run it)

SDK   := ../../../Lib/CLib/work/sdk
CC    := aarch64-elf-gcc -B$(SDK)/ -specs=riscos64.specs -std=gnu17
STRIP := aarch64-elf-strip

all: work/ggmlload,e1f

work/ggmlload: ggmlload.c
	@mkdir -p work
	$(CC) -O2 -Wall -Wextra -Werror -o $@ $<

work/ggmlload,e1f: work/ggmlload
	$(STRIP) -o $@ $<

clean:
	rm -rf work

.PHONY: all clean
