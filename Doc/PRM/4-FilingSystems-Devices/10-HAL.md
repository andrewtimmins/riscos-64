# The HAL interface

**Changed from RISC OS 5.30.** The HAL interface belongs to
RiscOS-64. It keeps RISC OS 5's entry numbers and names so that 5.30's
HALs can be used as a guide, but it is not binary-compatible with them.
Compatibility for software is at the SWI and module level, not at the
HAL.

## Introduction

The HAL is the board-specific image that runs before the kernel and
gives it the hardware. Two HALs are in the tree:

| HAL | Boards | Source |
|---|---|---|
| HAL_BCM2837 | Raspberry Pi 3B and 3B+ (one image, chosen at run time) | `Sources/HAL/HAL_BCM2837/` |
| HAL_RK3399 | Pinebook Pro | `Sources/HAL/HAL_RK3399/` |

The interface between the kernel and a HAL is one header that both
include: `Sources/Kernel/h/halapi`.

## Overview

- **Calling convention.** Every entry, in both directions, is a C
  function using the AAPCS64 convention. Entries are found through a
  table of 32-bit offsets, each measured from the start of its table,
  so both images can run wherever they are loaded. Every entry up to
  the count must exist. An entry the HAL does not implement says so
  when it is called.
- **OS image header** (`os_header_t`, magic `"OSIm"`). It sits at
  `OS_IMAGE_OFFSET` = `&40000` (256 KB) from the start of the HAL.
  5.30 uses 64 KB; the space grew as the Pi HAL took over HDMI, the HVS
  planes, HDMI audio, Wi-Fi and Bluetooth.
- **OS entries called by the HAL.** These are as in RISC OS 5, with
  64-bit arguments:
  - `OSEntry_InitARM` (0)
  - `OSEntry_AddRAM` (1)
  - `OSEntry_Start` (2)
  - `OSEntry_MapInIO` (3)
- **HAL descriptor** (`hal_descriptor_t`). It is RISC OS 5's, plus two
  RiscOS-64 fields, `rodata` and `rw`. These let the kernel map each
  part of the HAL with its own permissions.

### HAL entries

Numbers 0 to 121 are RISC OS 5's (`RISCOS5HALEntries`). The kernel
uses this subset:

| Group | Entries (number) |
|---|---|
| Init, interrupts | Init 0, IRQEnable 1, IRQDisable 2, IRQClear 3, IRQSource 4, IRQMax 107 |
| Timers, counter | Timers 12 to TimerReadCountdown 18, CounterRate 19 to CounterDelay 22, TimerIRQClear 113 |
| Non-volatile memory (CMOS) | NVMemoryType 23 to NVMemoryWrite 30 |
| Video (5.30 names) | VideoFlybackDevice 38, VideoSetBlank 44, VideoSetDAG 47 |
| I2C | IICBuses 40, IICType 41, IICTransfer 42, IICMonitorTransfer 43 |
| SMP | CPUCount 56, CPUNumber 57, SMPStartup 58 |
| UARTs | UARTPorts 65 to UARTRate 73, UARTFIFOClear 76, UARTInterruptID 79, UARTDevice 83, UARTDefault 84, DebugRX 85, DebugTX 86 |
| Misc | PlatformName 97, Reset 106, USBControllerInfo 108, Watchdog 121 |

Entries **122 onwards belong to RiscOS-64** (`KnownHALEntries` = 147):

| No. | Entry | Purpose |
|---|---|---|
| 122 | HAL_IPISend | Interrupt another CPU |
| 123 | HAL_IPIDevice | The IPI's interrupt device |
| 124 | HAL_VideoInfo | The display the firmware set up |
| 125 | HAL_StorageControllerInfo | Where the SD/eMMC controller is, and which kind (SDHCI, SDHOST, DW-MMC) |
| 126 | HAL_VideoSetMode | Ask the firmware or display hardware for a mode |
| 127 | HAL_VideoPointer | The hardware pointer |
| 128 | HAL_VideoEDID | The monitor's EDID |
| 129 | HAL_GPIO | GPIO pins (reasons as 5.30's GPIO HAL device, by port) |
| 130 | HAL_VideoWritePaletteEntries | RISC OS 5's entry of that name, at a new number |
| 131 | HAL_VideoHVS | The VideoCore's scaler, written directly |
| 132 | HAL_VideoCoreProperty | A VideoCore firmware property, for a driver module (for example VCHIQ_INIT) |
| 133 | HAL_V3DInfo | Where the V3D is |
| 134 | HAL_HDMIAudio | Sound on HDMI through the encoder's MAI (see [Sound](20-Sound.md)) |
| 135 | HAL_Random | Hardware random numbers (keys `/dev/random`) |
| 136 | HAL_LastWords | Where the kernel may keep its last words over a restart |
| 137 | HAL_BMU | Battery, charger, lid and power key (see [Power](25-Power.md)) |
| 138 | HAL_Audio | The board's audio path (I2S and codec on RK3399) |
| 139 | HAL_Backlight | Panel backlight; HDMI off and on for sleep on the Pi |
| 140 | HAL_PowerOff | Switch the machine off |
| 141 | HAL_BoardInfo | What the board is, for the boot log and the Hardware window |
| 142 | HAL_Bluetooth | The Bluetooth controller's UART and power |
| 143 | HAL_CPUPerf | CPU operating points and temperatures |
| 144 | HAL_Graphics2D | A 2D blitter beside the display (RK3399 RGA) |
| 145 | HAL_GPU | The 3D GPU, for its driver module |
| 146 | HAL_StorageControl | An SD controller's card rails, clock and sample phase (UHS-I) |

Each entry's arguments are defined beside it in `Sources/Kernel/h/halapi`
as a typedef (for example `hal_bmu_fn` or `hal_cpuperf_fn`).

### How modules reach the HAL

Driver modules call HAL entries through `OS_Hardware 0`, as in 5.30:
R8 = 0 and R9 = the entry number. They find HAL devices through
`OS_Hardware 4` (the device list) and `Service_Hardware`. Examples are
in `Sources/HWSupport/USB/c/consumer` (HAL_Backlight) and
`Sources/HWSupport/CPUPerf/c/module` (HAL_CPUPerf).

## Programmer notes

- Application software never calls the HAL. Use the driver module's
  SWIs.
- A new board needs a HAL implementing at least the entries the kernel
  uses (above). Anything it does not implement must still have an
  entry, which reports that it is not implemented.
- The Pi HAL owns the firmware mailbox, HDMI and the HVS (it sends the
  firmware `NOTIFY_DISPLAY_DONE`). Modules ask the HAL rather than
  touching the mailbox: VCHIQ, for example, uses HAL_VideoCoreProperty.

## Related

[Driver modules](11-Driver-Modules.md). The kernel volume covers SMP
startup, IPIs and timers.
