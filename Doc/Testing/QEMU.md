# Testing in QEMU

QEMU (`-M raspi3b`, version 11.1) is a fast, parallel test machine for
software that does not depend on the Raspberry Pi's hardware. The real
boards stay the final proof (Andy, 09/12/2026). Use `Tools/qemu/rq`.

## Is it QEMU? (the platform)

QEMU's raspi3b reports board revision &A02082, which is exactly a real Pi 3B
v1.2, so the revision code says nothing. The HAL decides once, at boot,
from the mailbox (`HAL_BCM2837 c.board`, `board_emulated`):

1. firmware revision 346337 (QEMU's literal; real VideoCores report their
   build time), and
2. the board-model and board-serial tags answered with a length and no value
   (QEMU leaves a pattern in the buffer untouched; the real firmware writes).

The boot log says `board: QEMU raspi3b (emulated)`. The kernel passes it on in
`HAL_BoardInfo` flags (`HAL_BOARD_EMULATED`), and modules ask with
`board_emulated()` (KernelLib `platform.h`). Everything QEMU needs that a real
Pi does not (the SDHOST FIFO drain, the 32-bit DMA writes, measuring the USB
frame rate) happens only when that is true; hardware QEMU lacks (Wi-Fi,
Bluetooth, LAN9514, V3D, thermal and clock control) is skipped with one line.
The real path never takes a QEMU branch. Host test:
`gmake -C Sources/HAL/HAL_BCM2837/test`.

## Valid in QEMU

* the kernel, scheduler, threads, signals, VFS, FileSwitch, RAMFS, the
  module system, the CLib and POSIX tests (`Sources/Lib/CLib/test/posix`);
* the Wimp, Filer, Font Manager, apps, Studio, Configure pages (what is drawn,
  how it behaves: `rq shot`, then read the pixels);
* the SD card at the file-system level, USB enumeration of QEMU's own devices
  (`usb-kbd`, `usb-mouse`, `usb-net` as CDC Ethernet), TCP/IP through the
  user-mode network and the RemoteDebug listener.

## NOT valid in QEMU (board only)

* anything about drivers' timing or electrical behaviour: SD, USB, DMA, the
  mailbox's real answers, interrupts under load;
* Wi-Fi, Bluetooth, the wired LAN of a real Pi (LAN9514, LAN7515), V3D and the
  GPU, the HDMI/HVS path and real monitor modes, the GPIO expander,
  thermal, clock and power control, the watchdog (QEMU resets at once when it
  is armed, so it is never armed there), the 3B+/3B differences;
* performance and anything with a clock (QEMU's generic timer runs at
  62.5 MHz, a Pi's at 19.2 MHz);
* the Pinebook Pro (different machine altogether).

QEMU proves a 3B's code paths are not entered; it does not prove them.

## Using rq

```
rq build                       # base disc from Images/BCM2837/work (gmake first)
rq start 1 --wait              # boot instance 1, wait for RemoteDebug and the desktop
rq start 1 --wait --selftest   # the same with the kernel's boot-time self-tests
rq rd 1 cmd 'Echo hello'       # Tools/pi/rd against its forwarded port
rq shot 1 /tmp/shot.png        # the screen as PNG, by the monitor's screendump (about 1 s)
rq shot 1 /tmp/shot.png --rd   # the same through rd shot (about 40 s)
rq log 1                       # the serial log
rq click 1 133 727             # Select on pixel 133,727 (the Apps icon), by the USB mouse
rq point 1 400 300             # only put the pointer there
rq start 1 --wait --tablet     # with a usb-tablet as well, for a VNC client
rq stop 1 ; rq reset 1
```

### Clicking

QEMU's `usb-mouse` is relative: the monitor's `mouse_move` moves it by so
many pixels, so a script parks it against two edges first and moves from
there. Park it at the **bottom** left (`rq point` and `rq click` do), never
the top left: the top left corner is the desktop's hot corner (Desktop.Wimp
c.motion, Modern style), which opens the window overview, and the next click
then only puts the overview away. A script that parked there before each
click (`mouse_move -3000 -3000`) lost every click while the pointer moved as
it should (18/12/2026): it looked as if QEMU's clicks did not work.

`rq start --wait` returns when the desktop is drawn, but the boot sequence
goes on for a minute or two after (the Filer has held the Wimp for 2 s at a
time). A click then is not lost, only acted on late: allow 10 s before
deciding it did nothing.

For a person at a QEMU window or a VNC client, `-device usb-tablet` is
better than `usb-mouse`: QEMU gives it absolute positions, so the pointer is
where the host's is and never has to be pushed against an edge. The USB
driver takes any absolute pointer (X and Y absolute in its report
descriptor, no relative pointer) and the kernel puts it on the screen
(PointerV Report with "Frac" in R4, Kernel c.mousebuf). `rq start N
--tablet` gives the instance a tablet in place of the mouse; the monitor's
`mouse_move` does nothing to a tablet, so `rq point` and `rq click` then
drive it through the VNC port, exactly. QEMU's VNC server takes a client's
pointer as absolute only once the client has sent SetEncodings, as every
real client does.

The console is the mini UART, which is QEMU's second serial port: `-serial
null` goes first, then the console `-serial` (rq and `Images/BCM2837`'s
QEMUARGS both do it).

Boot self-tests: `rq start` passes `selftest=off` on QEMU's kernel command
line (cmdline.txt on a card). The kernel (`bootscreen_selftests_skipped`,
Kernel c.bootscreen) then skips the boot-time pass of `BOOT_TEST` calls in
c.start and says so in one log line; `*SelfTest` still runs every test from the
* prompt, and without the option (every board) nothing changes. `--selftest`
keeps them, for runs that check the boot log or `gmake test`.

Speed (09/12/2026, same kernel, back to back, host load about 15): boot to
RemoteDebug 254 s with the self-tests, 93 s without; to the desktop 271 s and
117 s; `rq shot` about 40 s by rd, 0.7 to 1 s by the monitor. Nothing else in
the boot is slow only in QEMU: the guest's time is the wall time, no
timeouts on missing hardware appear in the log, and what remains is the boot
itself (each PreDesk task about 4 s under load).

## Results

See the end of this file for the last recorded run.

### Last recorded run (09/12/2026, branch t3bqemu, QEMU 11.1.2, host 8 cores)

* `rq build` 18 s; `rq start 1` boots Images/BCM2837 (kernel8.img 42 MB): the
  HAL log says `board: QEMU raspi3b (emulated)`; the desktop is up and
  RemoteDebug answers on the forwarded port after about 104 s of guest time,
  which is about 5 minutes of wall time (the kernel's own boot self-tests
  are most of it; the desktop itself needs about 130 s of guest time).
* A fresh card starts the first-run setup; `rq start --wait` leaves it with
  Escape (default account). The Pi card's 1920 by 1080 mode is refused in
  QEMU (no EDID), so `rq build` writes a 1024 by 768 `Monitor` file.
* `rq rd 1 cmd`, `put`, `get` and `rq shot 1` all work (a screenshot takes
  about 40 s: 3 MB at 78 KB/s).
* CLib POSIX tests inside it (`Sources/Lib/CLib/test/posix`, each as
  `*WimpTask <prog> <output>`): t_stdio, t_malloc, t_math, t_printf,
  t_setjmp, t_dirent, t_pthread, t_time, t_realpath and t_statvfs match their
  expected output. t_posix differs in two checks (`getrlimit(RLIMIT_NOFILE)`
  is not 64 and `setrlimit` to 65 is not refused): the expected file predates
  the kernel's raised descriptor limit; not a QEMU matter, not checked on a
  board.
* The emulated path says one line for each of: V3D (twice: the driver and the
  VideoCore test), HDMI/HVS, Wi-Fi, Bluetooth, the SD card's 32-bit DMA,
  CPUPerf; the watchdog says it is not armed; no other failure or timeout
  appears in the serial log.

Not run: the boot test of Images/BCM2837 (`gmake test`), whose
`test/boot.expected` predates the current boot log (it still says the HAL's
console is the PL011) and has to be regenerated from the main boot before it
can be used again.

## QEMU virt (Images/Virt, Tools/qemu/rqv)

`rqv` boots Images/Virt's `work/Image` on `-M virt` (HAL_Virt: GICv3, PL011,
virtio-mmio devices, ramfb), beside `rq`'s raspi3b.  It is for the hypervisor
work (Doc.Plans.Hypervisor) and fast tests of everything that is not a board's
hardware: the desktop reaches the icon bar in a few seconds against `rq`'s
117.  `rqv start N --machine-opts gic-version=3,virtualization=on` gives the
guest EL2.  See Doc.Plans.Hypervisor 14 for what each virtio driver does.
