# GPIO

**Changed from RISC OS 5.30.** The module keeps 5.30's GPIO module
(0.64, Tank Stage Lighting) SWI chunk (&58F80), names, numbers and
register contracts. The register work moved into the HAL (`HAL_GPIO`,
entry 129). Source: `Sources/HWSupport/GPIO/ReadMe`, `c/`; HAL side
`Sources/HAL/HAL_BCM2837/c/gpio`.

## Overview

- The Pi's 40-pin header. Pins 0-45 may be used.
- GPIO 2 and 3 are the protected I2C pair until `GPIO_EnableI2C 0`, as
  in RISC OS 5.
- The user pin is the 3B+'s activity LED, GPIO 29.

## SWI calls

**Provided, 5.30 contracts:**

- `GPIO_ReadData`, `WriteData`, `ReadOE`, `WriteOE`
- `ExpAsGPIO`, `ExpAsUART`, `ExpAsMMC`
- `ReadMode`, `WriteMode`
- `ReadLevel0/1`, `WriteLevel0/1`
- `ReadRising`, `WriteRising`, `ReadFalling`, `WriteFalling`
- `ReadExp32`, `WriteExp32`, `ReadExpOE32`, `WriteExpOE32`
- `ReadEvent`, `WriteEvent`, `ReadAsync`, `WriteAsync`
- `FlashOn`, `FlashOff`
- `Info`, `I2CInfo`
- `LoadConfig`, `ReadConfig`
- `EnableI2C`, `GetBoard`

**Reserved (they return registers unchanged):**

- `AuxAsGPIO`, `CameraAsGPIO`, the `*AsSafe` calls, `AuxAsUSB`,
  `AuxAsMMC`, `AuxAsMM`
- the `Cam32` and `CamOE32` calls
- `Read`/`WriteDebounceEnable`, `Read`/`WriteIRQ1/2`
- `Reserved1`-`5`
- the `Aux32` and `AuxOE32` calls
- `SRAMRead`, `SRAMWrite`

These are also reserved, or do nothing, on a Pi in 5.30.

**Changed:**

| Call | Behaviour |
|---|---|
| `GPIO_Address` | Gives -1: the HAL owns the registers |
| `GPIO_WriteData` | R0 is 0 on success, not a register address |
| `GPIO_GetBoard` | R0 is 0 (5.30's board numbers stop at the Pi 2). R1 is the HAL's platform name. |
| `GPIO_RescanI2C` and pins with bit 31 (I2C expander) | MCP23017 expanders are not supported. `I2CInfo` gives -1, -1. |

These fix bugs in the original:

- `ExpAsGPIO` follows the documented R0 (bit 1 outputs, bit 0
  pull-downs).
- `WriteEvent` clears only the given pin's event.
- `ReadConfig` sets the extended bits when they are enabled.

## * Commands

| Command | Status |
|---|---|
| `*GPIOMachine` | **5.30** |
| `*GPIOTest <pin> [0\|1]` | **New**: works a pin through the SWIs and prints each step |
| `*GPIOMap` | not provided |

## Related

[The HAL interface](10-HAL.md).
