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
# SoundStream's host test: an input stream's rate conversion (c.resample).

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc

all: work/resampletest
	./work/resampletest

work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/resample" work/inc/resample.h

work/resampletest: resampletest.c ../c/resample ../h/resample | work/inc
	$(CC) $(CFLAGS) -o $@ resampletest.c -x c ../c/resample -x none -lm

clean:
	rm -rf work
