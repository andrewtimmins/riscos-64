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
# libxml2 2.15.4 (upstream/, as released) for native programs, on the SDK
# (Sources.Lib.CLib, port.mk), with zlib from the SDK.  riscos64/config.h and
# riscos64/libxml/xmlversion.h are what upstream's configure made for this
# target (12/11/2026: --build=x86_64-pc-linux-gnu --host=aarch64-elf
# --disable-shared --without-python --without-http --with-zlib
# --without-icu --without-readline --without-history --without-modules, CC
# the SDK's compiler): threads (musl's pthreads), iconv (musl's), zlib;
# no HTTP, no modules.  The library is the sources its Makefile names for
# that configuration.
#
#   gmake          work/libxml2.a, and upstream's own test programs
#                  (Makefile.am check-local): runtest, testchar,
#                  testdict, testparser, testrecurse
#   gmake install  libxml2.a and include/libxml2/libxml/ into the SDK
#
# On the board the tests run in a directory holding upstream's test/ and
# result/, which go as one archive: work/test/xmldata.tar (portrun's TAR:).

PORT         := xml2
PORT_SOURCES := $(addprefix upstream/,buf.c c14n.c catalog.c chvalid.c debugXML.c dict.c \
                encoding.c entities.c error.c globals.c hash.c HTMLparser.c HTMLtree.c \
                list.c parser.c parserInternals.c pattern.c relaxng.c SAX2.c threads.c \
                tree.c uri.c valid.c xinclude.c xlink.c xmlIO.c xmlmemory.c xmlreader.c \
                xmlregexp.c xmlsave.c xmlschemas.c xmlschemastypes.c xmlstring.c \
                xmlwriter.c xpath.c xpointer.c)
PORT_CFLAGS  := -DHAVE_CONFIG_H -Iriscos64 -Iupstream -Iupstream/include -Wall -Wno-format-extra-args -Wno-array-bounds \
                -Wno-unused-parameter
PORT_TESTS   := xml_runtest xml_testchar xml_testdict xml_testparser xml_testrecurse
TEST_xml_runtest     := upstream/runtest.c
TEST_xml_testchar    := upstream/testchar.c
TEST_xml_testdict    := upstream/testdict.c
TEST_xml_testparser  := upstream/testparser.c
TEST_xml_testrecurse := upstream/testrecurse.c
$(foreach t,$(PORT_TESTS),$(eval TESTLIBS_$(t) := -lz))

include ../CLib/port.mk

tests: $(TESTOUT)/xmldata.tar
$(TESTOUT)/xmldata.tar: GNUmakefile
	@mkdir -p $(TESTOUT)
	tar -C upstream --format=ustar -cf $@ test result

install: install-headers
install-headers: lib
	rm -rf $(SDKDIR)/include/libxml2
	mkdir -p $(SDKDIR)/include/libxml2/libxml
	cp upstream/include/libxml/*.h riscos64/libxml/xmlversion.h $(SDKDIR)/include/libxml2/libxml/
