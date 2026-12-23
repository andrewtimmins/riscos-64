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
# The kernel's host tests: the parts of the kernel that are logic alone,
# with no kernel calls, built with the host's compiler and run here
# (gmake hosttest in the kernel).  test/ is the self-test module, which
# runs on the machine.
#
#   crashtest   c.crashwalk: the crash report's backtrace and its lines
#   heaptest    c.heap and c.slab as the system heap: classes, churn, timings
#   nametest    c.namecache: the VFS core's name cache, and a model of a disc
#   ticktest    c.tick: the idle tick against a model of the timer and switches
#   daspacetest c.daspace: where dynamic areas go, the 24/11 boot replayed,
#               and the 25/11 one with native areas above 4 GB
#   hibtest     c.hiblz: the hibernation image's page compressor
#   lz4test     c.lz4: compressed memory's compressor, round trips of pages
#   hyptest     c.hypdecode and c.stage2: the hypervisor's syndrome decoding and its tables
#   lsesstest   h.loginrule: where a task's login session comes from, who sets it
#   seektest    h.sourceseek: a sized source's seek (a PRIME descriptor), Linux's dma-buf rules
#   fsfeedtest  c.fsfeed: the queue of changes made outside FileSwitch (OS_VFS 89)
#   irqtest     c.irq: the silent-interrupt check, owners, OS_Interrupts
#   tickerlocktest h.tickerlock: the locks a ticker's routine holds, their order
#               against a module's own lock, every interleaving of the 14/12 hang
#   quiettest   h.quietwatch: the other CPUs said while CPU 0 is quiet (the 18/12 hang)
#   safetest    h.safelead: when the watchdog puts the discs back before the hardware's reset
#   tickerduetest h.tickerdue: when a ticker comes due, a re-arm from its routine
#   blockstreamtest h.blockstream: the block cache's sequential readers of a device,
#               one as before, eight interleaved each with its own read-ahead
#   parttest    c.parttable, h.parttypes, c.formatdone: a table and a format on the
#               drive when done (a power cut at once keeps them), each format's type
#   pagekeeptest c.pagekeep: closed files kept for the next open, the list and
#               every invalidation case against a model of the VFS core
#   bctest      c.blockcache on POSIX threads (bcstub/), every byte checked; not in
#               all (a minute or more): gmake work/bctest work/bctest-tsan, how to
#               run them at the top of bctest.c

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
KH      := $(abspath ../h)

TESTS   := crashtest heaptest nametest daspacetest hibtest lz4test ticktest hyptest lsesstest parttest seektest fsfeedtest tickerlocktest irqtest quiettest safetest tickerduetest pagekeeptest blockstreamtest

all: $(addprefix work/,$(TESTS))
	@for t in $(TESTS); do ./work/$$t || exit 1; done

work/inc:
	@mkdir -p work/inc
	@ln -sf $(KH)/crashwalk work/inc/crashwalk.h
	@ln -sf $(KH)/heap work/inc/heap.h
	@ln -sf $(KH)/slab work/inc/slab.h
	@ln -sf $(KH)/oserror work/inc/oserror.h
	@ln -sf $(KH)/namecache work/inc/namecache.h
	@ln -sf $(KH)/daspace work/inc/daspace.h
	@ln -sf $(KH)/dynamicarea work/inc/dynamicarea.h
	@ln -sf $(KH)/memmap work/inc/memmap.h
	@ln -sf $(KH)/hiblz work/inc/hiblz.h
	@ln -sf $(KH)/lz4 work/inc/lz4.h
	@ln -sf $(KH)/hypdecode work/inc/hypdecode.h
	@ln -sf $(KH)/stage2 work/inc/stage2.h
	@ln -sf $(abspath ../../Arch/AArch64/h/hyp) work/inc/hyp.h
	@ln -sf $(KH)/loginrule work/inc/loginrule.h
	@ln -sf $(KH)/tickerlock work/inc/tickerlock.h
	@ln -sf $(KH)/quietwatch work/inc/quietwatch.h

work/crashtest: crashtest.c ../c/crashwalk ../h/crashwalk | work/inc
	$(CC) $(CFLAGS) -o $@ crashtest.c -x c ../c/crashwalk -x none

# c.heap and c.slab with stand-ins for the kernel calls (stub/): -iquote,
# so their own "string.h" and the like are found before the kernel's.
work/heaptest: heaptest.c ../c/heap ../c/slab ../h/heap ../h/slab $(wildcard stub/*.h) | work/inc
	$(CC) -std=c11 -D_POSIX_C_SOURCE=200809L -O2 -g -Wall -Wextra -Werror -iquote stub -iquote work/inc -o $@ \
	  heaptest.c -x c ../c/heap ../c/slab -x none
work/nametest: nametest.c ../c/namecache ../h/namecache stub/spinlock.h | work/inc
	$(CC) $(CFLAGS) -Istub -o $@ nametest.c -x c ../c/namecache -x none

work/daspacetest: daspacetest.c ../c/daspace ../h/daspace ../h/dynamicarea ../h/memmap | work/inc
	$(CC) $(CFLAGS) -o $@ daspacetest.c -x c ../c/daspace -x none

work/hibtest: hibtest.c ../c/hiblz ../h/hiblz | work/inc
	$(CC) $(CFLAGS) -O2 -o $@ hibtest.c -x c ../c/hiblz -x none

work/lz4test: lz4test.c ../c/lz4 ../h/lz4 | work/inc
	@ln -sf $(KH)/lz4 work/inc/lz4.h
	$(CC) $(CFLAGS) -O2 -o $@ lz4test.c -x c ../c/lz4 -x none

# c.tick with stand-ins for the kernel calls (ticks/), and the real h.tick.
work/ticktest: ticktest.c ../c/tick ../h/tick $(wildcard ticks/*.h) | work/inc
	@ln -sf $(KH)/tick work/inc/tick.h
	$(CC) $(CFLAGS) -iquote ticks -o $@ ticktest.c -x c ../c/tick -x none

work/hyptest: hyptest.c ../c/hypdecode ../c/stage2 ../h/hypdecode ../h/stage2 ../../Arch/AArch64/h/hyp | work/inc
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L -o $@ hyptest.c -x c ../c/hypdecode ../c/stage2 -x none

work/seektest: seektest.c ../h/sourceseek | work/inc
	@ln -sf $(KH)/sourceseek work/inc/sourceseek.h
	$(CC) $(CFLAGS) -o $@ seektest.c

work/lsesstest: lsesstest.c ../h/loginrule | work/inc
	@ln -sf $(KH)/loginrule work/inc/loginrule.h
	$(CC) $(CFLAGS) -o $@ lsesstest.c

# c.parttable (its "string.h" the stub's), KernelLib h.vfs and h.parttypes
# (a CLib kernel.h from stub/), c.formatdone.
KLH := $(abspath ../../Lib/KernelLib/h)
work/parttest: parttest.c ../c/parttable ../h/parttable ../c/formatdone ../h/formatdone $(KLH)/parttypes $(KLH)/vfs | work/inc
	@ln -sf $(KH)/parttable work/inc/parttable.h
	@ln -sf $(KH)/formatdone work/inc/formatdone.h
	@ln -sf $(KLH)/parttypes work/inc/parttypes.h
	@ln -sf $(KLH)/vfs work/inc/vfs.h
	$(CC) $(CFLAGS) -iquote stub -o $@ parttest.c -x c ../c/parttable ../c/formatdone -x none

# c.fsfeed with the stand-in spinlock and KernelLib h.vfs (a CLib kernel.h
# from stub/).
work/fsfeedtest: fsfeedtest.c ../c/fsfeed ../h/fsfeed $(KLH)/vfs | work/inc
	@ln -sf $(KH)/fsfeed work/inc/fsfeed.h
	@ln -sf $(KLH)/vfs work/inc/vfs.h
	$(CC) $(CFLAGS) -iquote stub -o $@ fsfeedtest.c -x c ../c/fsfeed -x none

clean:
	rm -rf work

# c.blockcache unchanged, with stand-ins for the kernel calls (bcstub/) and
# the real headers for the rest (work/bcinc); BCHOST_NO_ASM on c.blockcache
# only (bcstub/thread.h).  The -tsan one under setarch -R.
BCH     := area block blockcache clock kmessages log memmap mutex oserror output pagecache blockstream \
           pages reclaim spinlock waitq
BCSRC   := bctest.c bcstub/bchost.c ../c/blockcache ../h/blockcache $(wildcard bcstub/*.h)
BCFLAGS := -std=c11 -g -Wall -Wextra -iquote bcstub -iquote work/bcinc
BCASM   := -DBCHOST_NO_ASM -Wno-unused-variable

work/bcinc:
	@mkdir -p work/bcinc
	@for h in $(BCH); do ln -sf $(KH)/$$h work/bcinc/$$h.h; done
	@ln -sf $(KLH)/vfs work/bcinc/vfs.h

work/bctest: $(BCSRC) | work/bcinc
	$(CC) $(BCFLAGS) -O2 $(BCASM) -c -o work/blockcache.o -x c ../c/blockcache
	$(CC) $(BCFLAGS) -O2 -pthread -o $@ bctest.c bcstub/bchost.c work/blockcache.o

work/bctest-tsan: $(BCSRC) | work/bcinc
	$(CC) $(BCFLAGS) -O1 -fsanitize=thread $(BCASM) -c -o work/blockcache-tsan.o -x c ../c/blockcache
	$(CC) $(BCFLAGS) -O1 -fsanitize=thread -pthread -o $@ bctest.c bcstub/bchost.c \
	  work/blockcache-tsan.o

# c.irq with stand-ins for the kernel calls (irqs/), and the real h.irq.
work/irqtest: irqtest.c ../c/irq ../h/irq $(wildcard irqs/*.h) | work/inc
	@ln -sf $(KH)/irq work/inc/irq.h
	$(CC) $(CFLAGS) -iquote irqs -o $@ irqtest.c -x c ../c/irq -x none

work/tickerlocktest: tickerlocktest.c ../h/tickerlock | work/inc
	@ln -sf $(KH)/tickerlock work/inc/tickerlock.h
	$(CC) $(CFLAGS) -o $@ tickerlocktest.c

work/quiettest: quiettest.c ../h/quietwatch | work/inc
	@ln -sf $(KH)/quietwatch work/inc/quietwatch.h
	$(CC) $(CFLAGS) -o $@ quiettest.c

work/safetest: safetest.c ../h/safelead | work/inc
	@ln -sf $(KH)/safelead work/inc/safelead.h
	$(CC) $(CFLAGS) -o $@ safetest.c

work/tickerduetest: tickerduetest.c ../h/tickerdue | work/inc
	@ln -sf $(KH)/tickerdue work/inc/tickerdue.h
	$(CC) $(CFLAGS) -o $@ tickerduetest.c

work/pagekeeptest: pagekeeptest.c ../c/pagekeep ../h/pagekeep | work/inc
	@ln -sf $(KH)/pagekeep work/inc/pagekeep.h
	$(CC) $(CFLAGS) -o $@ pagekeeptest.c -x c ../c/pagekeep -x none

work/blockstreamtest: blockstreamtest.c ../h/blockstream | work/inc
	@ln -sf $(KH)/blockstream work/inc/blockstream.h
	$(CC) $(CFLAGS) -o $@ blockstreamtest.c
