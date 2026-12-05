# Bluetooth

**New in RiscOS-64.** RISC OS 5.30 has no Bluetooth stack.

| | |
|---|---|
| Module | Bluetooth |
| Chunk | &81DC0. It moved from &81D00 on 17/11/2026, because 5.30 allocates &81D00 to ProbeSWI. |
| Transport | UART H4 (`c/h4`, `c/uart`, `c/uartdw`), controller power and pins from `HAL_Bluetooth` (142). Broadcom patch RAM (`c/bcm`). |
| Profiles | Classic HID keyboards and mice (`c/hid`, `c/hidparse`, `c/keyboard`, `c/mouse`). LE HID over GATT, HOGP (`c/le`, `c/gatt`, `c/hog`, `c/smp`). A2DP source with SBC (`c/a2dp`, `c/avdtp`, `c/sbc`). AVRCP (`c/avrcp`). Game pads through `Joystick_Device`. |
| Pairing and storage | `c/pair`, `c/crypto`, `c/store`, `c/storeline`, `c/storeset`. Bonds are kept in the Pairs file; LE bonds on lines starting "LE". Per-person or machine-wide. |
| Source | `Sources/HWSupport/Bluetooth/` |
| Interface doc (lead) | `Doc/Interface/Bluetooth` (checked against `c/module`) |

## Overview

The module has two workers, "Bluetooth" (protocol) and "BTAudio"
(A2DP, at real-time level 7), plus a ticker. Front ends do not poll.
The desktop's !Bluetooth sleeps on `Bluetooth_Watch`'s poll word and
reads the SWIs when the word is set. The power state is kept in
`Choices:Bluetooth.Power`.

Audio: a connected A2DP sink becomes a SoundDMA controller and the
default output. See [Sound](20-Sound.md).

## SWI calls

SMP-safe and program-callable. Any SWI that may change what a front
end shows wakes the worker, which updates the watchers.

| SWI | No. | Entry | Exit |
|---|---|---|---|
| Bluetooth_State | &81DC0 | | R0 0 off, 1 starting, 2 ready, 3 failed; R1 pointer to the 6 address bytes |
| Bluetooth_Scan | &81DC1 | R0 0 start (R1 seconds, default 10); or R0 1 read (R1 buffer, R2 size) | R0 count, R3 1 while scanning |
| Bluetooth_Devices | &81DC2 | R1 buffer, R2 size | R0 count (bonded devices) |
| Bluetooth_Pair | &81DC3 | R0 pointer to address | Returns once pairing has started |
| Bluetooth_Forget | &81DC4 | R0 pointer to address | Disconnects and forgets |
| Bluetooth_Confirm | &81DC5 | R0 1 yes, 0 no (numeric comparison), 3 cancel | |
| Bluetooth_Pending | &81DC6 | | R0 0 nothing, 1 numeric comparison (R1 the six digits), 2 a PIN, or 3 a passkey to type (R1); R2 address; R3 pairing state (0 none, 1 running, 2 done, 3 failed); R4 message |
| Bluetooth_SelfTest | &81DC7 | | R0 passed, R1 failed (`*SelfTest`, `Sources/Kernel/c/testbluetooth`) |
| Bluetooth_Power | &81DC8 | R0 0 off, 1 on, -1 read; +&100 not kept (used by WiFi around WL_ON cycling) | R0 1 if on |
| Bluetooth_Watch | &81DC9 | R0 0, R1 Wimp task handle (R0 1 to stop) | R0 address of a poll word (0 if four tasks already watch) |

**Scan and Devices entries** are 64 bytes each:

| Offset | Size | Field |
|---|---|---|
| +0 | 6 | address |
| +6 | 3 | class of device |
| +9 | 1 | flags: bit 0 paired, bit 1 connected and in use, bit 2 has name, bit 3 LE, bits 4-5 keyboard or mouse reports seen, bit 6 ready but none seen yet |
| +10 | 1 | RSSI (int8) |
| +11 | 1 | link state: 0 not connected, 1 connecting, 2 pairing or encrypting, 3 setting up service, 4 in use, 5 last pairing failed, 6 bonded here but lost on the device |
| +12 | 1 | Devices only: bit 0 is the logged-in person's own |
| +16 | 48 | name, zero-terminated |

## * Commands (all New)

| Command | Meaning |
|---|---|
| `*BTInfo` | Controller state |
| `*BTScan` | Inquiry and LE scan |
| `*BTPair <address>` | Pair (over LE if only the LE scan heard the device) |
| `*BTDevices` | Bonded devices |
| `*BTForget <address>` | Forget a device |
| `*BTConfirm` | Answer a numeric comparison |
| `*BTReset` | Reset the controller |
| `*BTTrace` | Protocol trace |
| `*Desktop_Bluetooth` | Start !Bluetooth |

Syntax messages are tokens in the module's Messages file (cmhg
`SBT*`).

## Service calls

Handled: `Service_ResourceFSStarting`, `Service_StartWimp`,
`Service_StartedWimp`, `Service_WimpCloseDown`, `Service_Reset` and
&810C2. No new service calls are issued.

## Related

[Sound](20-Sound.md) (A2DP), [Wi-Fi](30-WiFi.md),
[USB](12-USB.md) (input merging uses the same KeyV model).
