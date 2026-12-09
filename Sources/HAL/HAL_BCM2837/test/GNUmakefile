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
# Host tests of the HAL's platform logic.  gmake test (or just gmake) here.

CC     ?= cc
WORK   := work
HDRS   := board mailbox bcm2837 log

all test: $(WORK)/platform
	./$(WORK)/platform

$(WORK)/inc:
	@mkdir -p $(WORK)/inc
	@for h in $(HDRS); do ln -sf "$$(cd .. && pwd)/h/$$h" $(WORK)/inc/$$h.h; done
	@ln -sf "$$(cd ../../../Kernel && pwd)/h/halapi" $(WORK)/inc/halapi.h

$(WORK)/platform: platform.c ../c/board ../h/board | $(WORK)/inc
	$(CC) -std=gnu11 -Wall -Wextra -I$(WORK)/inc -o $@ platform.c -x c ../c/board -x none

clean:
	rm -f $(WORK)/platform $(WORK)/inc/*

.PHONY: all test clean
