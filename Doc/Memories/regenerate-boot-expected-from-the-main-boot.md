---
name: regenerate-boot-expected-from-the-main-boot
description: "Make boot.expected from the main boot's log only, and never by plain copy: a copy destroys the wildcards and bakes volatile addresses in"
metadata:
  type: feedback
---

Two separate traps, both of which cost hours.

## 1. The wrong log (02/10/2026)

I ran a whole `gmake test`, then `python3 test/mkexpected
work/boot.untimed test/boot.expected` from Images/BCM2837.  The result was
2024 lines instead of 4060, and the next run failed at line 411.

Every pattern test in the suite (escape, devices, fatfs, exfat, the four
ADFS ones, the thirteen fault tests) boots the machine through
`test/boot`, and each overwrites `work/boot.untimed`.  After a full suite
the file is the *last* short session, not the main boot.

I then did it a second time, an hour later, with the note already
written, and clobbered it again.  Knowing the trap is not enough; the
command has to refuse:

    if [ "$(wc -l < work/boot.untimed)" -gt 3000 ]; then ... fi

The main boot is about 4440 lines; a fault test's is about 2020.

## 2. The wildcards (04/10/2026)

`test/boot.expected` is **not** a copy of a boot log.  About a thousand of
its lines are shell patterns, because that many lines carry something that
changes between runs: physical addresses, times, switch counts, how many
KB a task paged in, the *Threads and *CPUs rows.  Regenerating it by
copying a log turns every one of those into a literal, and the suite then
fails on the next run with what looks like a real regression.  I did this
twice in one day and lost about 190 patterns the first time.

**How to apply.**  Merge, do not copy, and the merge is now a script in
the tree: `python3 test/mergeexpected test/boot.expected
work/test-prompt/boot.untimed new` from Images/BCM2837, then diff the
result before installing it.  It walks the two together, keeps the old
line wherever its pattern still matches (`fnmatch`), and for a changed
line keeps the old pattern's wildcards token by token where the shape is
the same, so a line whose page count moved does not become literal
addresses.  It refuses to write unless every line matches.

On 05/10/2026 it turned a FirmwareFB-to-BCMVideo, ShellCLI-removed,
kernel-moved-to-0x18000 rebuild into 97 changed lines out of 4444, with
all 1158 patterns kept; `test/mkexpected` on the same log would have
destroyed about 1000 of them.

To rebuild the pattern set honestly, **boot twice and diff the two logs**:
every line that differs between two runs of the same image must be a
pattern, and the pattern is their common prefix plus `*` (escaping a
literal `*` as `[*]`).  That is a measurement rather than a guess.  Lines
that vary only occasionally (a load address, a supervisor row) still need
doing by hand afterwards; `Kernel: memory: &...` lines should always have
all three addresses wildcarded.

Only regenerate when the suite actually stopped at "boot.expected: line N
differs", and check the log for FAILED and for "checks, n failed" with n
not 0 first.

## 3. Which file is the log (04/10/2026)

`test/boot` puts its log beside **the image it was given**:
`dir=$(dirname "$image")`.  The main boot runs
`work/test-prompt/kernel8.img`, so its log is
**`work/test-prompt/boot.untimed`**, not `work/boot.untimed`.  I diffed
the latter and read a log from some older fault test, which said the
image had 31 modules and OS_Terminal had 6 reasons, and spent a while
believing the build was stale.

## 4. Faster than one run per line

A suite run takes minutes to reach the first difference and then stops,
so fixing them one at a time is a run each.  Boot once by hand:

    TIMEOUT=600 QEMU=qemu-system-aarch64 \
      QEMUARGS="-M raspi3b -display none -device usb-kbd -device usb-mouse" \
      sh test/boot work/test-prompt/kernel8.img test/boot.expected test/boot.input

then walk the two files together in Python with `fnmatch.fnmatchcase`
and fix **every** mismatch in one pass, asserting the two have the same
number of lines and that nothing mismatches afterwards.

Related: [[run-every-test-after-shared-changes]] and
[[check-the-screen-not-the-code]].
