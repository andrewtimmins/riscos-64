# Driver modules: SMP-safe drivers, storage and buses

## Introduction

On RiscOS-64, every hardware driver is a module. None of them live in
the kernel. Each one is **SMP-safe**: its cmhg header says
`module-is-smp-safe`, which sets `ModuleFlag_SMPSafe` (bit 4 of the
module flags; `Tools/ReadMe`, `Doc/Interface/ABI`). The kernel then
calls its SWIs, commands and service handler **without the RISC OS
lock**, on any CPU, possibly on several CPUs at once.

This chapter gives the rules every driver follows, then the storage
and bus drivers: SDCard, NVMe, PCI and VCHIQ.

## Overview: how a driver is built

The pattern below is followed by every driver in
`Sources/HWSupport/`, `Sources/Video/HWSupport/` and
`Sources/Networking/`. The quoted rules come from the drivers'
header comments.

```mermaid
flowchart LR
  IRQ[Interrupt handler] -->|count, mask, OS_Worker 1| W[Module worker thread]
  TK[Ticker OS_CallEvery] -->|OS_Worker 1| W
  SWI[SWI on caller's thread] -->|module's own lock| ST[(Module state)]
  W -->|module's own lock| ST
  W -->|OS_Hardware 0 / HAL| HW[Hardware]
```

1. **Find the hardware through the HAL**: `OS_Hardware 0` or `4`, and
   `HAL_*ControllerInfo`. Map registers with `OS_Memory 13`.
2. **Keep interrupt handlers short.** The usual work is to count, mask
   the line, and wake the module's worker. For example, the Wi-Fi
   SDIO interrupt masks the line and wakes "WiFi"; the HDMIAudio DMA
   interrupt counts the period and wakes its worker.
3. **Do the real work on a worker** (`OS_Worker`, &8D). A worker is a
   kernel thread belonging to the module. It runs on any CPU, never
   holds the RISC OS lock, and **may wait**. Tickers must not wait.
   - `OS_Worker 0` starts a worker at programs' time-shared level.
   - `OS_Worker 3` starts one at the level given in R5, up to 33
     (`WORKER_LEVEL_MOST`, `Sources/Kernel/h/worker`), for deadline
     work. Every audio path uses level 7 (`AUDIO_LEVEL`). Reason 3 is
     implemented in `Sources/Kernel/c/worker` but is not yet in
     `Sources/Kernel/SWIs`.
4. **Use your own locks.** Spin locks for short critical sections;
   `OS_Futex` or KernelLib mutexes for waits. **Never wait for hardware
   while holding the RISC OS lock.** The BCMSound header explains that
   VCHIQ's doorbell needs that lock, and that many callers (ROM module
   initialisation, SoundDMA's callers) hold it.
5. **Never block the boot.** Bringing up a PCIe controller is done
   from a worker on request (`*PCIe On`), "never while the module
   starts" (`Sources/HWSupport/PCI/c/swis`).
6. **Log every step on serial** (`modlog_say`, `Sources/Lib/KernelLib/h/modlog`).
   Lines go to the screen only when they answer a `*` command.
7. **Uncached DMA memory** comes from `PCI_RAMAlloc` (physically
   contiguous, uncached, below 4 GB). Every DMA driver uses it, on the
   Pi as well.

## Storage drivers

These add **block devices** to the kernel's block layer (`OS_VFS 32`)
and know nothing about filing systems. See [The VFS core](01-VFS.md).

### SDCard

| | |
|---|---|
| Device | `SD0` (and partitions `SD0/n`) |
| Controllers | Arasan SDHCI (`c/sdhci`), Broadcom SDHOST with VideoCore DMA (`c/sdhost`, `c/bcmdma`; the Pi 3's card slot), DesignWare MMC (`c/dwmmc`, RK3399 SD and eMMC) |
| Speed | UHS-I SDR50 by default where the board can switch to 1.8 V (`HAL_StorageControl`). Falls back to high speed on any failure. Boot argument `sduhs=off\|dry\|sdr50\|...`. |
| Source | `Sources/HWSupport/SDCard/` (`c/sd`, `c/emmc`, `c/sdlock`) |

The HAL says which controller is fitted (`HAL_StorageControllerInfo`).
The Arasan SDHCI drops a register write made within 2 SDCLK of the
previous one, so the driver spaces its writes. The data port is
exempt.

**Commands** (**New**):

| Command | Meaning |
|---|---|
| `*SDInfo` | The card in the slot |
| `*SDSpeed [Test [<MB>]]` | Bus mode, voltage, clock, how UHS-I went |
| `*SDTest` | Write, read back and compare |
| `*EMMCImage` | RK3399: write a disc image to the eMMC from sector 0 (everything on it is lost) |

### NVMe

| | |
|---|---|
| Device | `NVMe0`, namespace 1, with flush and TRIM (block driver version 3) |
| Found by | `PCI_FindByClass &010802`, at start and on `Service_PCIBusReady` |
| Shutdown | `Service_ShutDown` performs a normal controller shutdown (CC.SHN), so the drive's cache reaches flash |
| Source | `Sources/HWSupport/NVMe/c/module`, `c/nvme` |

`*NVMeInfo` gives model, serial number, firmware, size, sector size,
capabilities, and commands sent, failed and timed out (**New**).

### PCI

The PCI bus SWIs are **5.30**'s (`doc.PCI_API`), chunk &50380:
`PCI_ReadID` to `PCI_LogicalAddress`. They work over one host bridge
(`c/bus`), which on the Pinebook Pro is the RK3399's PCIe controller
(`c/rk3399`).

| Command | Status |
|---|---|
| `*PCIDevices`, `*PCIInfo` | **5.30** |
| `*PCIe [On]` | **New**: brings up the slot on a worker. Configure's Board page keeps `*PCIe On` in `Choices:Boot.PreDesk.PCIe`. |
| Service_PCIBusReady | **New**: issued once the bus is up |

`PCI_RAMAlloc` and `PCI_RAMFree` are the DMA memory allocator for
every driver, including on the Pi, which has no PCI bus.

Source: `Sources/HWSupport/PCI/c/swis`, `c/memory`.

### VCHIQ (Pi)

The VideoCore message queues. The SWIs are **5.30**'s, chunk &59200
(`VCHIQ_Initialise` to `VCHIQ_BulkQueueReceive`). The core is Linux's
`vchiq_arm`, as in 5.30. One thing changed: the VideoCore is told
where the slots are through firmware property `VCHIQ_INIT` (&48010)
via `HAL_VideoCoreProperty`, because the HAL owns the mailbox. In 5.30
the HAL device wrote to mailbox channel 3 itself. The module cannot be
killed, as in 5.30.

`*VCHIQTest` (opens the "GCMD" service and sends "version") and
`*VCHIQLog` are **New**.

Source: `Sources/HWSupport/VCHIQ/c/module`.

## Other hardware modules

These are covered in their own chapters:

- [USB](12-USB.md)
- [Sound](20-Sound.md)
- [Video and displays](22-Video.md)
- [Camera](23-Camera.md)
- [GPIO](24-GPIO.md)
- [Power: CPUPerf and Portable](25-Power.md)
- [Wi-Fi](30-WiFi.md)
- [Bluetooth](31-Bluetooth.md)

The Joystick module (chunk &43F40, `Sources/HWSupport/Joystick/`)
keeps 5.30's `Joystick_Read`, `CalibrateTopRight`, `CalibrateBottomLeft`
and `Info`. It adds `Joystick_State` (&43F44), `Joystick_Device`
(&43F45) and `Joystick_Evdev` (&43F4E) for USB game controllers. Those
three are not documented further here.

## Related

[The HAL interface](10-HAL.md), [The VFS core](01-VFS.md).
