#!/usr/bin/env python3
"""profsym: name the functions in a *Profile Report -Raw listing
(Sources.Kernel c.profile; Doc.Kernel.Architecture, "Profiling").

  rd HOST cmd "Profile Report -Raw" > prof.txt
  profsym.py prof.txt [--top N] [--tree DIR] [--program NAME=ELF ...]

Each place is an image and an offset into it: "kernel" and "HAL" are
Sources.Kernel work/kernel.elf and Sources.HAL.HAL_BCM2837 work/hal.elf, a
module is the work/<name>.elf beside the module whose title (header +&10)
is the image's name, all linked at 0, so the offset is the ELF's address;
"program" is a task's own code at EL0, named only if --program gives its
ELF (by the task's name in the listing).  addr2line names each, and the
samples are added up by function: on every CPU, on each CPU, and in each
task.  Idle samples are counted apart, as the listing gives them.
"""
import argparse
import collections
import glob
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.realpath(__file__))
ADDR2LINE = os.environ.get("ADDR2LINE", "/opt/aarch64-elf/bin/aarch64-elf-addr2line")


def module_elfs(tree):
    """Every module's title to its ELF, from the modlink output beside it."""
    found = {}
    for elf in glob.glob(os.path.join(tree, "Sources", "**", "work", "*.elf"), recursive=True):
        flat = elf[:-4]
        if not os.path.isfile(flat):
            continue
        try:
            with open(flat, "rb") as f:
                data = f.read()
            at = struct.unpack_from("<I", data, 0x10)[0]
            end = data.index(b"\0", at)
            title = data[at:end].decode("latin-1")
        except (OSError, struct.error, ValueError):
            continue
        if title and title.isprintable():
            found.setdefault(title, elf)
    return found


def resolve(elf, offsets):
    """offset -> function name, through one addr2line for the ELF."""
    offsets = sorted(offsets)
    out = subprocess.run([ADDR2LINE, "-f", "-e", elf] + ["%x" % o for o in offsets],
                         capture_output=True, text=True, check=False).stdout.splitlines()
    names = {}
    for i, o in enumerate(offsets):
        fn = out[2 * i] if 2 * i < len(out) else "??"
        names[o] = fn if fn != "??" else "+&%x" % o
    return names


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("listing")
    ap.add_argument("--top", type=int, default=30)
    ap.add_argument("--task-top", type=int, default=10,
                    help="functions listed for each task (tdeskperf: 30 to see a task's own costs)")
    ap.add_argument("--tree", default=os.path.normpath(os.path.join(HERE, "..", "..")))
    ap.add_argument("--program", action="append", default=[],
                    help="NAME=ELF: the ELF of the task called NAME")
    a = ap.parse_args()

    names, cpus, idle, samples = {}, {}, {}, []
    rate = seconds = None
    for line in open(a.listing, encoding="latin-1"):
        f = line.split()
        if not f:
            continue
        if f[0] == "#" and len(f) >= 4 and f[1] == "profile":
            rate, seconds = int(f[2]), int(f[3]) / 1000.0
        elif f[0] == "N" and len(f) >= 2:
            names[f[1]] = " ".join(f[2:])
        elif f[0] == "C" and len(f) == 4:
            cpus[int(f[1])] = (int(f[2]), int(f[3]))
        elif f[0] == "I" and len(f) == 3:
            idle[int(f[1])] = int(f[2])
        elif f[0] == "S" and len(f) == 6:
            samples.append((int(f[1]), f[2], f[3], int(f[4], 16), int(f[5])))
        elif f[0] == "L" and len(f) == 3:
            print("CPU %s: %s places did not fit the report's table" % (f[1], f[2]))
    if rate is None:
        sys.exit("profsym: %s is not a *Profile Report -Raw listing" % a.listing)

    elfs = module_elfs(a.tree)
    elfs["kernel"] = os.path.join(a.tree, "Sources", "Kernel", "work", "kernel.elf")
    elfs["HAL"] = os.path.join(a.tree, "Sources", "HAL", "HAL_BCM2837", "work", "hal.elf")
    programs = dict(p.split("=", 1) for p in a.program)

    wanted = collections.defaultdict(set)
    for cpu, key, image, off, n in samples:
        if image == "program":
            elf = programs.get(names.get(key, ""))
            if elf:
                wanted[("program", elf)].add(off)
        elif image in elfs and os.path.isfile(elfs[image]):
            wanted[(image, elfs[image])].add(off)
    named = {}
    for (image, elf), offs in wanted.items():
        for off, fn in resolve(elf, offs).items():
            named[(image, elf, off)] = fn

    def function(key, image, off):
        if image == "program":
            elf = programs.get(names.get(key, ""))
            fn = named.get(("program", elf, off)) if elf else None
            return "%s:%s" % (names.get(key, "program"), fn or "&%x" % off)
        elf = elfs.get(image)
        fn = named.get((image, elf, off))
        return "%s:%s" % (image, fn or "+&%x" % off)

    total = collections.Counter()
    by_cpu = collections.defaultdict(collections.Counter)
    by_task = collections.defaultdict(collections.Counter)
    for cpu, key, image, off, n in samples:
        fn = function(key, image, off)
        total[fn] += n
        by_cpu[cpu][fn] += n
        by_task[key][fn] += n
    busy = sum(total.values())

    def pct(n, whole):
        return 100.0 * n / whole if whole else 0.0

    print("Profile: %d samples a second on each CPU for %.3f s" % (rate, seconds))
    for cpu in sorted(cpus):
        count, lost = cpus[cpu]
        print("  CPU %d: %d samples, %.1f%% idle, %d lost" %
              (cpu, count, pct(idle.get(cpu, 0), count), lost))
    print("\nBusiest functions, all CPUs (%d busy samples):" % busy)
    for fn, n in total.most_common(a.top):
        print("%8d %5.1f%%  %s" % (n, pct(n, busy), fn))
    for cpu in sorted(by_cpu):
        c = by_cpu[cpu]
        s = sum(c.values())
        print("\nCPU %d (%d busy samples):" % (cpu, s))
        for fn, n in c.most_common(10):
            print("%8d %5.1f%%  %s" % (n, pct(n, s), fn))
    for key in sorted(by_task, key=lambda k: -sum(by_task[k].values())):
        c = by_task[key]
        s = sum(c.values())
        k = int(key, 16)
        who = ("kernel thread %d" % (k & 0x7FFFFFFF)) if k & 0x80000000 and k != 0xFFFFFFFF \
            else "task %d" % k
        # A task's time is its samples on every CPU together: its threads
        # move between CPUs, so one CPU's share of them (the raw listing's
        # S lines are per CPU) is only part of it (twlgpu, 20/11/2026).
        split = " ".join("CPU%d %d" % (cpu, sum(n for c2, k2, _i, _o, n in samples
                                                if c2 == cpu and k2 == key))
                         for cpu in sorted(cpus))
        print("\n%s, %s (%d busy samples = %.0f ms of CPU, %.1f%% of all; %s):" %
              (who, names.get(key, "?"), s, 1000.0 * s / rate, pct(s, busy), split))
        for fn, n in c.most_common(a.task_top):
            print("%8d %5.1f%%  %s" % (n, pct(n, s), fn))


if __name__ == "__main__":
    main()
