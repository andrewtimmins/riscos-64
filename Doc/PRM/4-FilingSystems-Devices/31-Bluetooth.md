# Bluetooth

**New in RiscOS-64.** RISC OS 5.30 has no Bluetooth stack.

| | |
|---|---|
| Module | Bluetooth |
| Chunk | &81DC0. It moved from &81D00 on 17/11/2026, because 5.30 allocates &81D00 to ProbeSWI. |
| Transport | UART H4 (`c/h4`, `c/uart`, `c/uartdw`), controller power and pins from `HAL_Bluetooth` (142). Broadcom patch RAM (`c/bcm`). |
| Profiles | Classic HID keyboards and mice (`c/hid`, `c/hidparse`, `c/keyboard`, `c/mouse`). LE HID over GATT, HOGP (`c/le`, `c/gatt`, `c/hog`, `c/smp`). A2DP source with SBC (`c/a2dp`, `c/avdtp`, `c/sbc`). AVRCP (`c/avrcp`). Hands-free and headset, both roles, with wideband speech (`c/hfp`, `c/voice`, SCO). Serial Port Profile on RFCOMM (`c/rfcomm`, `c/spp`). Game pads through `Joystick_Device`. |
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
| Bluetooth_RFCOMM | &81DCA | R0 reason: 0 Open (R1 pointer to the address, R2 channel, 0 by SDP); 1 Listen (R1 channel, 0 the first free of 2 to 10); 2 Write (R1 handle, R2 buffer, R3 bytes); 3 Read (R1 handle, R2 buffer, R3 size); 4 Close (R1 handle, or channel OR &10000 to stop listening); 5 Status (R1 handle); 6 Accept (R1 channel) | 0 R0 handle; 1 R0 channel; 2 R3 bytes taken; 3 R3 bytes read; 5 R0 state (0 closed, 1 opening, 2 open, 3 closing), R1 bytes waiting, R2 room to send, R3 the remote's signals, R4 pointer to the address; 6 R0 handle, 0 none yet |
| Bluetooth_Serial | &81DCB | R0 reason, R1 port (1 to 4, `BTSerial1:` to `BTSerial4:`): 0 read binding (R2 6 bytes for the address); 1 bind (R2 pointer to the address, 0 unbind; R3 channel, 0 by SDP); 2 the port OS_SerialOp drives (R1 0 to 4, -1 read); 3 OS_SerialOp on a port (R2 upwards as OS_SerialOp's R0 upwards) | 0 R0 state (0 closed, 1 opening, 2 open), R3 channel or -1 unbound; 2 R1 the port; 3 R2 upwards as OS_SerialOp returns them, R0 its C flag |
| Bluetooth_Voice | &81DCC | R0 reason: 0 state; 1 answer; 2 hang up or decline; 3 dial (R1 pointer to the number); 4 redial; 5 DTMF (R1 the character); 6 mute (R1 1 on); 7 audio link (R1 1 on); 8 volume (R1, R2); 9 choose the device (R1 0 headset, 1 phone; R2 pointer to an address or 0; R3 bit 0 keep); 10 wideband (R1 0 off, 1 on, -1 read); 11 read the chosen (R1 0 headset, 1 phone; R2 6 bytes) | 0 R0 the call (0 none, 1 incoming, 2 dialling, 3 alerting, 4 active, 5 held), R1 flags (bit 0 phone connected, 1 headset, 2 audio link up, 3 wideband, 4 muted, 6 voice not available), R2 pointer to the number, R3 pointer to the phone's 5 indicators and 32-byte operator name, R4 pointer to why voice is not available; 10 R1 wideband; 11 R0 1 if one is chosen |
| Bluetooth_Roles | &81DCD | R0 pointer to a device's address | R0 what it offers (bit 0 headset, 1 headset audio gateway, 2 phone, 4 serial port, 5 A2DP sink), R1 0, R2 what it is used for now (bit 0 the chosen headset, 1 the chosen phone), R3 its serial port, 0 none |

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
| `*BTSerial [<port> [<address> [<channel>] \| Off]]` | Binds `BTSerial1:` to `BTSerial4:` to a paired device and its RFCOMM channel (0 or none: found by SDP), or unbinds it; with no arguments lists the ports |
| `*BTVoice` | Hands-free state: the phone and headset connected for voice, the call, the phone's indicators, the codec and the audio link's counts |
| `*BTAnswer` | Answers the call ringing on the phone connected for calls |
| `*BTHangUp` | Ends or declines the call |
| `*BTDial <number>` | Calls a number on the phone connected for calls |

**Serial ports.** The BTSerial filing system (number 166) gives `BTSerial1:` to
`BTSerial4:` as streams; SerialV is claimed when `Choices:Bluetooth.SerialOp` names a
port, so OS_SerialOp drives it (`h/spp`). Design: `Doc/Plans/BluetoothVoice`.

Syntax and help are tokens in `Resources/UK/CmdHelp` (cmhg `SBT*`, `HBT*`).

## Service calls

Handled: `Service_ResourceFSStarting`, `Service_StartWimp`,
`Service_StartedWimp`, `Service_WimpCloseDown`, `Service_Reset` and
&810C2. No new service calls are issued.

## Related

[Sound](20-Sound.md) (A2DP), [Wi-Fi](30-WiFi.md),
[USB](12-USB.md) (input merging uses the same KeyV model).
