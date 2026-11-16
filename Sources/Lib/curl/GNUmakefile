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
# curl 8.23.0 (upstream/, as released) for native programs, on the SDK
# (Sources.Lib.CLib), with TLS by OpenSSL and zlib, both from the SDK
# (Sources.Lib.openssl and Sources.Lib.zlib, installed first).  Built as
# upstream builds itself: its configure, out of the tree in work/build,
# for the host aarch64-elf with the SDK's compiler and specs (--build
# given, so that configure never tries to run what it makes), then its
# Makefile.  No CA bundle is built in: a program names one (--cacert,
# CURLOPT_CAINFO).
#
#   gmake          work/build: lib/.libs/libcurl.a and src/curl
#   gmake install  libcurl.a and include/curl into the SDK

SDK     := $(abspath ../CLib/work/sdk)
SDKDIR  := $(SDK)/riscos64
BUILD   := work/build
USE_SDK := -B$(SDK)/ -specs=riscos64.specs

.PHONY: all lib install clean
all: lib

$(BUILD)/Makefile: GNUmakefile $(SDKDIR)/lib/libssl.a $(SDKDIR)/lib/libz.a
	rm -rf $(BUILD)
	mkdir -p $(BUILD)
	cd $(BUILD) && ../../upstream/configure --build=x86_64-pc-linux-gnu --host=aarch64-elf \
	  --disable-shared --enable-static --with-openssl=$(SDKDIR) --with-zlib=$(SDKDIR) \
	  --without-libpsl --without-brotli --without-zstd --without-libidn2 --without-nghttp2 \
	  --without-libssh2 --disable-ldap --disable-ldaps --without-ca-bundle --without-ca-path \
	  --disable-docs CC=aarch64-elf-gcc CFLAGS="$(USE_SDK) -O2" >configure.log

lib: $(BUILD)/Makefile
	$(MAKE) -C $(BUILD)/lib
	$(MAKE) -C $(BUILD)/src

install: lib
	cp $(BUILD)/lib/.libs/libcurl.a $(SDKDIR)/lib/
	rm -rf $(SDKDIR)/include/curl
	mkdir -p $(SDKDIR)/include/curl
	cp upstream/include/curl/*.h $(SDKDIR)/include/curl/

clean:
	rm -rf work
