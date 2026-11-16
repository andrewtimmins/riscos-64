---
name: riscos-64-is-64-bit-only
description: "From 26/09/2026 RiscOS-64 is a rewrite of RISC OS in C for AArch64 only: SMP + preemptive threads at the core, today's single-threaded RISC OS as a compatibility layer, vanilla GNU tools, own tools in-tree, Pi 3 first, 26/32-bit emulation later"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-09-26T16:53:33.983Z
---

Andy's decisions, 26 Sep 2026:

1. "we're going to write the OS again, in C with minimal ASM where C wont work; and we're supporting 64bit systems only." AArch64 only. There is no AArch32 build and no ARMv4/StrongARM support.
2. **Source-compatible** (his pick over a redesign): keep RISC OS's architecture and APIs, meaning modules, SWI numbers and meanings, vectors, services and Wimp messages. Pointer-holding structures widen to LP64. Existing C software needs a 64-bit clean-up and a recompile.
3. "we need to use vanilla GNU tools and anything we need to build like CMHG we have to do ourselves and provide with the OS code." That means GCC, binutils and GNU make only (aarch64-elf-gcc 16.2 from Homebrew). Any RISC OS-specific tool (the CMHG replacement, ELF-to-module, ROM linker, header generators) is written by us and ships in the tree. There is no Norcroft, DDE, CMunge/GCCSDK or amu.
4. "we will have to write some kind of 26bit/32bit emulation layer at some point like rosetta on macos." Old 26-bit and 32-bit binaries will run later through emulation or translation, not native AArch32. The ABI and SWI layer must leave room for it. Confirmed 27 Sep 2026, after I suggested running AArch32 at EL0 natively on Pi 3/4/5: "we just go with engine b for everything. older pi's will die out; 64bit cpus are here to stay and are main stream." So there is one translator (interpret/JIT) on every machine, and it is for applications only; 32-bit modules get ported. See [[sdk-is-stock-gnu-plus-tree]].

The first target is the Raspberry Pi 3 (BCM2837, Cortex-A53), brought up in QEMU's raspi3b machine (qemu 11.1 installed) and then on hardware.

5. Andy, 26 Sep 2026: "we dont care about our old work; you can scrap it all and we can start the new OS port clean", then "remove all of the old ports please". The old 32-bit ports (Sources/FileSys: FileCore 4.00, RAMFS, ResourceFS; ROM/; Doc/Storage; Doc/Upstream) were removed the same day. They are still in git history. Their 31 files of uncommitted changes are in `git stash` as "Old FileCore/RAMFS uncommitted changes, set aside when the old ports were removed (26/09/2026)". ../Build and ../ROM (the 32-bit OS-BUILD environment) are outside the repo and were left alone.

6. Andy, 26 Sep 2026: "riscos is single core, single threaded - i dont want us to have that problem... 64bit riscos needs to address the short comings of a 1980s operating system that hasn't really changed. we will need to add in backwards compatability with riscos as it is now, single core, single thread - but we need to make sure we're good for the future." So the kernel is designed multicore (SMP) and preemptively multithreaded from the start. Today's single-core, single-threaded RISC OS behaviour becomes a compatibility layer on that core, not the core itself. This refines decision 2: source compatibility is delivered by the compatibility layer.
7. Approved the same day ("ok this sounds good"):
   - The design: an SMP, preemptive core with a compatibility domain. Legacy code (any module, SWI, vector claimant or callback not marked SMP-safe) runs under one global lock, as Linux's BKL and FreeBSD's Giant did. New code declares itself SMP-safe with a module flag. SWIs carry a safety level: PRIMARY, UNSAFE, PER-RESOURCE or SAFE, borrowed from ROOL's Kernel/Docs/SMP.
   - Explicit requirement: "able to host a modern browser" (Firefox, Chrome). That means protected processes with spawn and IPC, a virtual memory API (reserve, commit, protect, shared memory), JIT memory, signal-style fault delivery, threads with TLS and futexes, ELF executables and shared libraries with a dynamic loader, a large private address range above 4 GB per process, a POSIX C library (musl likely), and poll/epoll-style sockets.

This replaces the earlier 32-bit-first rule. The 32-bit sources in ../RiscOS and 32-bit RISC OS on OS-BUILD are now the behavioural reference only.

**Why:** Andy wants a clean 64-bit OS that is self-hosting in its tooling, stays faithful to RISC OS, and keeps old software reachable later.

**How to apply:**
- Keep assembler to what C cannot do.
- Write our own tools in portable C99, not Python or Perl. They need only a host C compiler and GNU make.
- Document every ABI choice with the future 32-bit thunking layer in mind: 32-bit struct layouts must stay mechanically translatable.
- Still [[verify-against-original-source]]. FileCore, RAMFS and ResourceFS follow the h.ro64 rules and should carry over; see [[filecore-port-decisions]].
