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
#
# OpenSSL 4.1.0 (upstream/, as released) for native programs, on the SDK
# (Sources.Lib.CLib).  Built as upstream builds itself: its Configure, out
# of the tree in work/build, for the target riscos64/50-riscos64.conf adds
# (linux-aarch64's, AArch64 assembler included, with the SDK's compiler and
# specs; static, no dlopen, no async, which needs ucontext); then its own
# Makefile.  Configure only writes files; nothing it makes is run on the
# host.  Entropy is getrandom, the kernel's /dev/urandom (Kernel c.random).
#
#   gmake          work/build: libcrypto.a, libssl.a, apps/openssl and the
#                  test programs below (upstream's, from its test/)
#   gmake install  both libraries and include/openssl into the SDK, with
#                  the configuration headers Configure made
#
# On the board the tests run under Sources.Lib.CLib test.c.portexec, from
# the directory the recipes' data is in.

SDKROOT := $(abspath ../CLib)
SDK     := $(SDKROOT)/work/sdk
SDKDIR  := $(SDK)/riscos64
BUILD   := work/build
TESTS   := evp_test bntest aesgcmtest rsa_test ecdsatest sha_test x509_internal_test \
           verify_extra_test
OPTIONS := no-shared no-dso no-async no-afalgeng no-docs no-module \
           --prefix=/riscos64 --openssldir=/riscos64/ssl

export SDK

.PHONY: all lib install clean
all: lib

$(BUILD)/configdata.pm: riscos64/50-riscos64.conf GNUmakefile $(SDKDIR)/lib/libc.a
	rm -rf $(BUILD)
	mkdir -p $(BUILD)
	cd $(BUILD) && perl ../../upstream/Configure --config=../../riscos64/50-riscos64.conf \
	  riscos64 $(OPTIONS)

lib: $(BUILD)/configdata.pm
	$(MAKE) -C $(BUILD) build_libs apps/openssl $(addprefix test/,$(TESTS))

install: lib
	cp $(BUILD)/libcrypto.a $(BUILD)/libssl.a $(SDKDIR)/lib/
	rm -rf $(SDKDIR)/include/openssl
	mkdir -p $(SDKDIR)/include/openssl
	cp upstream/include/openssl/*.h $(BUILD)/include/openssl/*.h $(SDKDIR)/include/openssl/

clean:
	rm -rf work
