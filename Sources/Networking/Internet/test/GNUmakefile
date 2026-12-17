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
# Host tests of the Internet module:
#
#   sendtest   the interfaces' send queues (c.if): no driver's Transmit
#              with the stack's lock held, order, the queue's limit, a
#              sender stopped in a Transmit, no sender at all.
#
#   tcptest    modern TCP (c.tcp, Doc.Plans.NetworkStack) over a simulated
#              path: RFC 7323's options, PAWS, autotuning, loss recovery,
#              the RTO and congestion control, delayed ACKs, PMTU, ECN.
#
#   socktest   the socket handles (c.socket, c.tcp): a closed TCP socket
#              gives its handle back at once and finishes (TIME_WAIT)
#              without one; soall's reaping; Accept's EMFILE; under ASan.
#
#   gmake          build and run them (KernelLib's generated headers and
#                  the module's InetHdr.h must be there: gmake in
#                  ../../../Lib/KernelLib and in .. first)
#   gmake clean

CC      := cc
CFLAGS  := -std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-unused-function -pthread -Iwork/inc
KLIB    := $(abspath ../../../Lib/KernelLib)

all: work/sendtest work/socktest work/ip6test work/proxytest work/tcptest
	./work/sendtest
	./work/socktest
	./work/ip6test
	./work/proxytest
	./work/tcptest

work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/inet" work/inc/inet.h
	@ln -sf "$$(cd .. && pwd)/h/proxy" work/inc/proxy.h
	@ln -sf "$$(cd .. && pwd)/h/wol" work/inc/wol.h
	@ln -sf "$$(cd ../../DCI && pwd)/h/dci" work/inc/dci.h
	@ln -sf "$(KLIB)/h/kernel" work/inc/kernel.h
	@ln -sf "$(KLIB)/h/swis" work/inc/swis.h
	@ln -sf "$(KLIB)/h/inetstat" work/inc/inetstat.h
	@ln -sf "$(KLIB)/work/inc/swinums.h" work/inc/swinums.h
	@ln -sf "$(KLIB)/work/inc/swinums_os.h" work/inc/swinums_os.h
	@ln -sf "$$(cd .. && pwd)/work/o/InetHdr.h" work/inc/InetHdr.h

work/sendtest: sendtest.c ../c/if ../h/inet | work/inc
	$(CC) $(CFLAGS) -o $@ sendtest.c

work/socktest: socktest.c ../c/socket ../c/tcp ../c/udp ../c/cksum ../c/ip6 ../c/firewall v6stubs.h ../h/inet | work/inc
	$(CC) $(CFLAGS) -fsanitize=address,undefined -o $@ socktest.c

work/ip6test: ip6test.c ../c/socket ../c/tcp ../c/udp ../c/cksum ../c/ip6 ../c/firewall v6stubs.h ../h/inet | work/inc
	$(CC) $(CFLAGS) -fsanitize=address,undefined -o $@ ip6test.c
work/tcptest: tcptest.c ../c/socket ../c/tcp ../c/udp ../c/cksum ../c/ip6 ../c/firewall v6stubs.h ../h/inet | work/inc
	$(CC) $(CFLAGS) -fsanitize=address,undefined -o $@ tcptest.c

work/proxytest: proxytest.c ../h/proxy ../h/wol | work/inc
	$(CC) $(CFLAGS) -fsanitize=address,undefined -o $@ proxytest.c

clean:
	rm -rf work
