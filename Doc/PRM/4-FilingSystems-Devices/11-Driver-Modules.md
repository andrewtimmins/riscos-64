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
     StartAt in `Sources/Kernel/SWIs` (volume 1, chapter 11).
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
| `*SDTest <file in a Scratch directory> [<MB> [<passes>]]` | Writes a file (16 MB, 4 passes unless told), reads every write back from the card and the whole file through the filing system, and deletes it |
| `*EMMCImage <image file> Overwrite` | RK3399: writes a disc image to the eMMC from its first sector (everything on it is lost) |

### NVMe

| | |
|---|---|
| Device | `NVMe0`, namespace 1, with flush and TRIM (block driver version 3) |
| Found by | `PCI_FindByClass &010802`, at start and on `Service_PCIBusReady` |
| Shutdown | `Service_ShutDown` performs a normal controller shutdown (CC.SHN), so the drive's cache reaches flash |
| Source | `Sources/HWSupport/NVMe/c/module`, `c/nvme` |

`*NVMeInfo` gives model, serial number, firmware, size, sector size,
capabilities, and commands sent, failed and timed out (**New**).
`*NVMeFailWrites <n>` makes the next n writes fail without reaching the drive, as a
failing drive does, to test that the block layer reports the lost write and the file
operation fails (**New**).

### AHCI (SATA)

| | |
|---|---|
| Device | `SATA0` upwards, one per drive on an AHCI controller's ports |
| Found by | the PCI bus (`Service_PCIBusReady`) |
| Command | `*AHCIInfo`: each controller and the drives on its ports: model, serial number, firmware, size, command queuing, and the commands sent, failed and timed out |
| Source | `Sources/HWSupport/AHCI` |

### Virtio (virtual machines)

`Virtio` is the virtio transport (MMIO and PCI) for QEMU and other virtual machines;
`VirtioBlk` adds each virtio disc as a block device (`*VirtioBlkInfo`: transport, size,
requests made); `VirtioInput` gives keyboard and pointer input; `VirtioNet` is in
volume 5. All **New**.

### BlockDevices (RISC OS 10's interface)

`Sources/HWSupport/BlockDevices` (**New**) puts RISC OS 10's published BlockDevices
interface, SWI chunk &5A6C0, on this system's block layer, so drivers and filing systems
written for it work here (`Doc/Plans/BlockDevicesCompat`). Both ways:

- every block device the kernel has is a BlockDevices device: Enumerate,
  EnumerateChildren and Info list it; Read, Write and Verify go through the block layer
  and its cache; DeviceOp gives identity, SMART and self-tests (OS_VFS 51 and 66);
  MediaOp Flush and SectorOp TRIM are OS_VFS 43 and 60. Service_BlockDevices_DeviceAdded
  and _Removed are issued as devices come and go;
- a driver written for BlockDevices registers its drive with BlockDevice_Register and
  it becomes a block device of the kernel's.

SWIs (numbers in `h/blockdevices`): BlockDevice_Info, Read, Write, Verify, DeviceOp,
MediaOp, SecurityOp, SectorOp, DriverOp, then Register, Deregister, Rescan, Enumerate and
EnumerateChildren. `*BlockDevices` lists the devices with id, name, type, parent, size
and description.

### The start-up order (StartOrder)

One module per board family (`BCM2837Start`, `BCM2712Start`, `RK3399Start`,
`VirtStart`; `Sources/HWSupport/StartOrder`), each changing the order the board's own
firmware tries its start-up discs in, its own way (the Pi 5's bootloader EEPROM
BOOT_ORDER by its self-update, for example). `*StartOrder [<source>[,<source>...]
[-Apply]]` shows the order; with a list of sources (HAL_BootDevices' numbers) it says
what changing would do, and with `-Apply` makes the change (administrators only).
Configure's Board page ("Start-up order...") uses it, through OS_BootOrder. **New**.

### Encrypted discs (Crypt)

The Crypt module unlocks LUKS2 discs as block devices of their own: see
[Encryption and quotas](15-Encryption-and-Quotas.md).

### PCI

The PCI bus SWIs are **5.30**'s (`doc.PCI_API`), chunk &50380:
`PCI_ReadID` to `PCI_LogicalAddress`. They work over one host bridge
(`c/bus`), which on the Pinebook Pro is the RK3399's PCIe controller
(`c/rk3399`).

| Command | Status |
|---|---|
| `*PCIDevices`, `*PCIInfo` | **5.30** |
| `*PCIe [On\|Off]` | **New**: `On` brings up the slot (the Pinebook Pro's) on a worker and scans it; with no argument shows the link and the last steps taken. Configure's Board page keeps `*PCIe On` in `Choices:Boot.PreDesk.PCIe`. The link speed is `*Configure PCIeSpeed` (volume 1, chapter 9) |
| Service_PCIBusReady | **New**: issued once the bus is up |

`PCI_RAMAlloc` and `PCI_RAMFree` are the DMA memory allocator for
every driver, including on the Pi, which has no PCI bus.

`PCI_ResetSlot` (&50395) is **New** (22/12/2026): R0 flags (0), R3 a
function's handle on the connector, or 0. It power-cycles the slot
through the HAL (HAL_PCIe reason 7: PERST#, the slot's 3.3 V off for
500 ms, then the link trained again) and puts every function back at the
BARs the scan gave, so handles and mappings stay good; the driver turns
bus mastering on again. For a device that has gone (its registers read
all ones). It takes about a second; one at a time. Only the Raspberry
Pi 5's M.2 connector can do it; elsewhere it returns an error. &50393 and
&50394 are RISC OS One's `PCI_MSIClaim` and `PCI_MSIRelease`, left free;
they return "not supported".

`*NVMeReset` (the NVMe module, **New**) does the same on demand and
then resets the controller; the NVMe module does it by itself when a
drive stops answering (up to 3 tries, at most 12 times an hour).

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

The KBFlash module (chunk &82280, `Sources/Programmer/KBFlash`, **New**) updates the
firmware of a Pinebook Pro's keyboard controller (SH68F83) and touchpad. SWIs
KBFlash_State, Store, SetLayout, Update, Progress and Cancel
(`Sources/Lib/OSLib-upstream/riscos64/swi/KBFlash.swi`); `*KBFlash Info | Resume |
ISPInfo | Check <dir> | Backup <file> | ... | Step1 <dir> WRITE | Step2 ISO|ANSI <dir>
WRITE | FlashKB <hexfile> WRITE`, nothing written without the word WRITE; Configure's
Board page is the way in (`*Desktop_KBFlash` resumes an update there after a restart).

The Joystick module (chunk &43F40, `Sources/HWSupport/Joystick/`)
keeps 5.30's `Joystick_Read`, `CalibrateTopRight`, `CalibrateBottomLeft`
and `Info`. It adds `Joystick_State` (&43F44), `Joystick_Device`
(&43F45) and `Joystick_Evdev` (&43F4E) for USB game controllers. Those
three are not documented further here.

## Related

[The HAL interface](10-HAL.md), [The VFS core](01-VFS.md).
