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
# CPUPerf's host test: the governor, and HAL_RK3399's PLL arithmetic.

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
HAL     := ../../../HAL/HAL_RK3399

all: work/govtest
	./work/govtest

work/inc:
	@mkdir -p work/inc
	@ln -sf $(abspath ../h/governor) work/inc/governor.h
	@ln -sf $(abspath ../h/settings) work/inc/settings.h
	@ln -sf $(abspath $(HAL)/h/pllcalc) work/inc/pllcalc.h

work/govtest: govtest.c ../c/governor ../h/governor ../c/settings ../h/settings $(HAL)/c/pllcalc $(HAL)/h/pllcalc | work/inc
	$(CC) $(CFLAGS) -o $@ govtest.c -x c ../c/governor ../c/settings $(HAL)/c/pllcalc -x none

clean:
	rm -rf work
