# USB

**Changed from RISC OS 5.30.** There is one USB module, with its host
controller drivers and class drivers built in. There is no DeviceFS.
5.30's `Service_USB` notifications are kept. Programs and other
modules reach devices through new SWIs and a client interface.

| | |
|---|---|
| Module | USB (title "USB") |
| SWI chunk | `&55200`, the third-party EtherUSB chunk, so SWI names carry the `EtherUSB_` prefix |
| Source | `Sources/HWSupport/USB/` (`c/usb` module and DWC, `c/ehci`, `c/ohci`, `c/xhci`, `c/hcd`, `c/hub`, `c/usbdi`, `c/client`, `c/program`, `c/input`, `c/inputmerge`, `c/keyboard`, `c/mouse`, `c/hidtouch`, `c/consumer`, `c/storage`, `c/uaudiodrv`, `c/ether`, `c/smsc95xx`, `c/lan78xx`, `c/lan9514`, `c/r8152`, `c/cdce`, `c/cdcncm`, `c/rndis`, `c/mobile`, `c/mbim`, `c/qmi`) |

## Overview

### Host controllers

| Controller | Board |
|---|---|
| Synopsys DWC OTG (`c/usb`, `c/hcd`) | Pi 3: a single root port, with the on-board hub, four sockets and LAN behind it |
| EHCI and OHCI (`c/ehci`, `c/ohci`) | RK3399 USB 2 |
| xHCI (`c/xhci`) | RK3399 USB 3 |

The HAL says where each controller is (`HAL_USBControllerInfo`). The
Pi needs USB power switched on through the firmware mailbox in
`HAL_Init`.

### Built-in class drivers

| Class | Driver | Result |
|---|---|---|
| Hub | `c/hub` | |
| HID keyboard | `c/keyboard`, `c/keymap` | KeyV |
| HID mouse and touchpad | `c/mouse`, `c/hidtouch` | pointer, touchpad gestures |
| HID consumer keys | `c/consumer`, `c/hidcons` | volume, mute and brightness, with `Notify_OSD` |
| Mass storage | `c/storage` | block devices `USB0`, `USB0/n` |
| Audio Class 1/2 | `c/uaudiodrv` | sound output controller and SoundStream input (see [Sound](20-Sound.md)) |
| Ethernet | `c/smsc95xx`, `c/lan78xx`, `c/lan9514`, `c/r8152` (RTL8152/8153), `c/cdce`, `c/cdcncm`, `c/rndis` | DCI 4 interfaces (`ej0` and so on) for the Internet module |
| Mobile broadband | `c/mobile`, `c/mbim`, `c/qmi` | MBIM or QMI modems, tethered phones |

Game pads are left to the Joystick module. Phones are taken by MTPFS
through the client interface ([Other filing systems](07-Other-Filing-Systems.md)).

### Many input devices at once

Every keyboard and pointing device can be in use together: a laptop's
own keyboard and touchpad, a USB mouse, a presenter's remote. Each
device is a **source**. The merger (`c/inputmerge`) turns each
source's held keys, including mouse buttons `&70`-`&72`, into KeyV
events for the machine as a whole:

- A key goes down when the **first** source presses it.
- A key goes up when the **last** source releases it.

So two keyboards' Shift keys, or a mouse's Menu and the touchpad's,
count as one key. There is no single-device driver anywhere in the
module.

## Service calls

| Service | Number | Status | Notes |
|---|---|---|---|
| Service_USB 0 Attach, 1 Connected, 3 Starting, 4 Dying, 5 Dead | &D2 | **5.30** | 5.30's `USBServiceCall` block |
| Service_USB 2 Detach | &D2 | **Changed** | Unused in 5.30. Issued here, with the same block, as a device goes, because there is no DeviceFS to send `Service_DeviceDead`. |
| Service_USB &80 ClientInterface | &D2 | **New** | Claimed by USB. Returns R2 = the client table and R3 = its version (`h/usbclient`). A module registers a class driver (`usbd_driver_t`) and is offered every interface that USB's own drivers have not taken. |

When USB is going it detaches every client's interfaces, then issues
Dying. After Dying the table must not be used. When USB starts it
issues Starting, which is the time to ask for the table again. Users
of the client interface: DisplayLink, MTPFS, Camera.

## SWI calls

The first eight SWIs are the DCI 4 driver SWIs (**5.30** DCI 4
specification), used by the Internet module for USB Ethernet
interfaces:

| SWI | Number |
|---|---|
| EtherUSB_DCIVersion | &55200 |
| EtherUSB_Inquire | &55201 |
| EtherUSB_GetNetworkMTU | &55202 |
| EtherUSB_SetNetworkMTU | &55203 |
| EtherUSB_Transmit | &55204 |
| EtherUSB_Filter | &55205 |
| EtherUSB_Stats | &55206 |
| EtherUSB_MulticastRequest | &55207 |

The rest are **New**. All are SMP-safe and callable by programs.

### USB_PointerInfo (&55208)

The cmhg table names it `EtherUSB_PointerInfo`.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | 0 |
| | X1 | buffer |
| | X2 | size in bytes (a multiple of 112) |
| On exit | X0 | number of devices (records written: as many as fit) |
| | X1 | flags: `HAVE_TOUCHPAD` 1, `HAVE_MOUSE` 2, `HAVE_KEYBOARD` 4 |

Each 112-byte record (`usbptr_device_t`, `h/usbpointer`):

| Offset | Size | Field |
|---|---|---|
| +0 | 4 | kind (1 keyboard, 2 mouse, 3 touchpad) |
| +4 | 4 | USB address |
| +8 | 4 | vendor << 16 \| product |
| +12 | 4 | caps (touchpad: 1 clickpad, 2 multi-finger, 4 touchpad mode set) |
| +16 | 48 | product string |
| +64 | 16 | port path ("1.2") |
| +80 | 4 | state (0 active, 1 quiet while typing, 2 off because a mouse is present) |
| +84 | 4 | read interval in ms |
| +88 | 4 | interface |
| +92 | 16 | manufacturer string |

### USB_TouchpadSettings (&55209)

X0 is 0 to read or 1 to write. X1 points to a `usbptr_settings_t`,
whose first word is its size (at least 20 to write). The flags word
selects:

| Bit | Value | Meaning |
|---|---|---|
| 0 | `TAP` 1 | tap to click |
| 1 | `TAPDRAG` 2 | tap and drag |
| 2 | `TAP2_MENU` 4 | two-finger tap gives Menu |
| 3 | `TAP3_ADJUST` 8 | three-finger tap gives Adjust |
| 4 | `ZONES` &10 | click zones |
| 5 | `SCROLL` &20 | two-finger scrolling |
| 6 | `NATURAL` &40 | natural scrolling direction |
| 7 | `PALM` &80 | palm rejection |
| 8 | `OFF_MOUSE` &100 | touchpad off while a mouse is attached |
| 9 | `LEFT_HANDED` &200 | Select and Adjust swapped |
| 10 | `JITTER` &400 | dead band against jitter |
| 11 | `SMOOTH` &800 | smoothing |
| 12 | `EDGE` &1000 | ignore touches near the edges |
| 13 | `SETTLE` &2000 | settle time after landing |

The speed field takes 1-10. The rest of the block is defined in
`h/usbpointer`. `*Touchpad` sets the same values.

### USB_ControlRequest (&5520A)

5.30's DeviceFS "USB Control Request", as a SWI.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | 0 (flags) |
| | X1 | device name, as `Service_USB` gives it ("USB5") |
| | X2 | timeout in centiseconds (0: 5 s) |
| | X3 | bmRequestType \| bRequest << 8 \| wValue << 16 |
| | X4 | wIndex \| wLength << 16 (wLength at most 4096) |
| | X5 | data-stage buffer |
| | X6 | 0 |
| On exit | X0 | bytes moved in the data stage |

The client lock is held during the request, so the device cannot be
removed while it is in flight.

### USB_Hold (&5520B)

| | Register | Meaning |
|---|---|---|
| On entry | X0 | centiseconds to hold (at most 60000), or 0 to release |
| On exit | X0 | centiseconds left before the call |

Stops the module resetting low-speed root devices on its own, for
example while a program reflashes a keyboard controller. The hold
expires by itself.

### USB_Transfer (&5520C)

Bulk and interrupt transfers for programs (scanners).

| | Register | Meaning |
|---|---|---|
| On entry | X0 | flags: bit 0 releases every pipe and interface programs hold on the device (X2-X5 ignored) |
| | X1 | device name |
| | X2 | timeout in centiseconds (0: 5 s) |
| | X3 | endpoint address (bit 7 for IN) |
| | X4 | buffer |
| | X5 | length (at most 65536) |
| On exit | X0 | bytes moved |

The first transfer on an endpoint claims its interface for programs
and opens a pipe that stays open, so the data toggle carries over
between calls. The claim and pipe go when the device goes or on a
release. Some devices are left to programs altogether: for example
the Sinowealth ISP loader 0603:1020 (`usb_program_no_driver`).

### EtherUSB_Mobile (&5520D)

The mobile broadband control SWI behind `*MobileConnect`,
`*MobileInfo` and `*MobileDisconnect`. Its registers are in
`Sources/HWSupport/USB/c/mobile` and are not documented here.

## * Commands (New)

| Command | Meaning |
|---|---|
| `*USBInfo` | Host controller and every device, with configurations, interfaces and endpoints |
| `*EJInfo` | Each USB Ethernet adapter: link, traffic |
| `*USBReset` | Re-find every low-speed root device |
| `*Touchpad ...` | Show or set touchpad and pointer settings |
| `*MobileConnect [<APN>]`, `*MobileDisconnect`, `*MobileInfo` | Mobile broadband |

## Related

[Sound](20-Sound.md), [Video](22-Video.md) (DisplayLink),
[Camera](23-Camera.md), [Driver modules](11-Driver-Modules.md).
Volume 5 covers DCI 4 and the Internet module.
