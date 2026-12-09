# Raspberry Pi 3 Model B (and the one image)

Status 09/12/2026: written blind. We have no Pi 3B; our board is a 3B+ v1.3.
The vendor's board is a 3B v1.2 (revision code &A02082). Everything on the 3B
path below is built from the datasheets, the Linux device trees and the
drivers' sources, is fail-safe (every step has a time limit and says
"NOTICE" rather than hanging) and has NOT been run on a 3B.

Andy's ruling (22/11/2026): one card image for the 3B and the 3B+; the
firmware and drivers are chosen at run time from the hardware, never at
build time. Wi-Fi, Bluetooth and the wired network must all WORK on a 3B.

## 1. Which machine is it

QEMU's `raspi3b` reports board revision &A02082, which is exactly a real
3B v1.2 (type &08). So the revision code can never say "QEMU". The HAL
(`HAL_BCM2837 c.board`, `board_emulated`) decides the platform once, in
`board_query`, before the UART starts, from the mailbox:

1. the firmware revision is 346337 (&548E1), a literal in QEMU's
   `hw/misc/bcm2835_property.c`; no VideoCore build has it (revision is the
   build time: 1709209607 on our 3B+);
2. GET_BOARD_MODEL (&10001) and GET_BOARD_SERIAL (&10004), asked with a
   pattern in the buffers, come back answered but untouched: QEMU sets the
   length and writes nothing; the real firmware writes the serial number and
   a model word.

Sign 1 decides; sign 2 corroborates, and a disagreement logs a "board
NOTICE:". A real board therefore never takes a QEMU branch. The result is
`HAL_BOARD_EMULATED` (flag 4 in `HAL_BoardInfo`), and modules ask through
`board_emulated()` (KernelLib `platform.h`). The boot log says
`board: QEMU raspi3b (emulated)` or `board: Raspberry Pi 3 Model B`.

## 2. What differs on a 3B (from the Linux device trees, bcm2710-rpi-3-b.dts)

| Thing | 3B (BCM43438, LAN9514) | 3B+ (BCM43455, LAN7515) | Where |
|---|---|---|---|
| Wi-Fi | BCM43430 A1 (chip id &A9A6 rev 1) on the EMMC, SDIO | BCM43455 (&4345) | WiFi `c.module fw_leaf`: `*43430` files in ResourceFS |
| Wi-Fi files | `cyfmac43430-sdio.bin`, `.clm_blob`, `brcmfmac43430-sdio.txt` | 43455 set | `Sources/Networking/WiFi/Firmware` |
| Bluetooth | BCM43430A1 on the PL011, GPIO 32/33 ALT3 only, NO RTS/CTS, 921600 baud, `BCM43430A1.hcd` (subversion &2209) | BCM4345C0 on GPIO 30-33, flow control, 3 Mbaud | Bluetooth `c.bcm`, `c.uart` |
| BT_ON | line 0 of the firmware GPIO expander (GPIO 128+0, mailbox tags &30041/&38041/&30043/&38043) | same | Bluetooth `c.bcm` |
| HDMI hotplug | expander line 4 HDMI_HPD_N (GPIO 128+4), read by mailbox, active low | GPIO 28 | HAL `c.hdmi hpd_connected` |
| Wired LAN | LAN9514 (0424:EC00) behind the 9514 hub, no EEPROM, MAC from mailbox tag &10003 | LAN7515 (0424:7800) | USB `c.lan9514`, `c.smsc95xx` |
| GPIO 29 | LAN_RUN_BOOT, not offered as a user pin | the activity LED | GPIO module `gpio_init` |
| Activity LED | expander line 2 (not driven by us) | GPIO 29 | none |
| ARM clock | 600 to 1200 MHz | 600 to 1400 MHz | HAL `HAL_CPUPerf`, from the firmware's min and max |

## 3. Failure modes guarded (09/12/2026)

* **CNTFRQ_EL0 = 0.** A firmware that does not set it stalls every timer
  (the vendor's symptom: "timers stalled, then watchdog reboot"). The HAL
  reads it first of all; if it is under 1 MHz or over 1 GHz the BCM2837's
  19.2 MHz is used in software (`Arch/AArch64/h/timer`, `timer_fallback_hz`),
  the kernel takes the same value from `HAL_TimerGranularity`, and both log
  `board NOTICE: CNTFRQ_EL0 reads ...`. The register is never written (EL3
  may exist; only the highest implemented level may write it). Limit: a
  program or module that reads CNTFRQ_EL0 itself (the CLib's clock code, the
  USB and SD drivers' waits) still sees 0; if a 3B shows the NOTICE, those
  readers are the next thing to fix.
* **GPIO user pin 29** is not offered on a 3B.
* **Wi-Fi chip EROM walk** is bounded (16384 words), so a BCM43430 that
  reads back as zeros fails the attach instead of looping.
* Each of Wi-Fi, Bluetooth and the LAN9514 fails alone, with a NOTICE; the
  others carry on.

## 4. Vendor test checklist (to run on the 3B, TryBoot first)

Serial console at 115200 on the mini UART (GPIO 14/15) for every step.

1. Boot: the serial log must say `board: Raspberry Pi 3 Model B` (not QEMU),
   `watchdog: armed at entry`, and a `generic timer: 19200000 Hz`. If a
   `board NOTICE: CNTFRQ_EL0 reads 0 Hz` line appears, record it and
   whether the boot continued.
2. Desktop reached, icon bar, Filer, keyboard and mouse on the 3B's USB
   ports (the LAN9514 hub gives them): `*USBInfo`.
3. `USB: lan9514: device N started` (its line names the chip and where the
   MAC came from); DHCP lease on the wired network; `*Ping` an address.
4. Wi-Fi: `WiFi:` lines show chip &A9A6 and the 43430 firmware loaded; scan,
   join a WPA2 network, DHCP, ping. Record the firmware version string.
5. Bluetooth: `Bluetooth:` lines show BCM43430A1, `BCM43430A1.hcd` loaded,
   921600 baud, no RTS/CTS; pair a keyboard or a speaker.
6. HDMI: monitor plugged in at boot, and unplugged then plugged (the
   expander line 4); desktop at the monitor's own mode.
7. `*Configure` Hardware window: name "Raspberry Pi 3 Model B", 1 GB,
   BCM2837; CPU clock 600 to 1200 MHz under load, no throttling NOTICE.
8. Soak: 30 minutes of desktop use and a large file copy, watchdog not
   firing; BOOTLOG.TXT collected.
9. Anything that fails: the `NOTICE:` text and the last 100 serial lines.

## 5. What QEMU proves for the 3B work

Only that the software starts, that nothing a 3B has is attempted in QEMU
(the emulated path skips it, with one line each), and that the real path is
not entered. It proves nothing about the 3B's Wi-Fi, Bluetooth, LAN9514,
expander, clocks or timing. See `Doc/Testing/QEMU.md`.
