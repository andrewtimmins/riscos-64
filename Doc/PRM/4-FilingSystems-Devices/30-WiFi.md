# Wi-Fi

**New in RiscOS-64.** RISC OS 5.30 has no Wi-Fi driver.

| | |
|---|---|
| Module | WiFi (interface `wl0`) |
| Chunk | &81CC0 (errors &81CC0-&81CDF) |
| Chips | Broadcom/Cypress FullMAC over SDIO: Pi 3B/3B+ on-board (Arasan SDHCI) and the Pinebook Pro's AP6256 (BCM43456, DW-MMC) (`c/sdio`, `c/sdiodw`, `c/bcdc`, `c/chip`) |
| Supplicant | the chip's own where its firmware has one (`sup_wpa`); otherwise the **general host supplicant**, `Sources/Networking/Supplicant/` |
| Source | `Sources/Networking/WiFi/` (`c/module`, `c/join`, `c/scan`, `c/networks`, `c/known`, `c/ap`, `c/apauth`, `c/dci`, `c/watch`) |
| Interface doc (lead) | `Doc/Interface/Networking` (checked against the code) |

## Overview

- **Bring-up.** The HAL says where the controller is
  (`HAL_StorageControllerInfo` 1 on a Pi, 2 on an RK3399, flagged as an
  SDIO device).
  - On the Pi, power comes through the firmware GPIO expander, WL_ON
    only. BT_ON belongs to the Bluetooth module.
  - The chip comes up during module initialisation, before Bluetooth,
    in Linux's order. `wl0` exists from boot.
- **Firmware.** The firmware, NVRAM and regulatory blob are the
  module's own ResourceFS files (`Resources.WiFi`).
- **Data path.** `wl0` is a DCI 4 interface. `&81CC0`-`&81CC7` are the
  DCI 4 driver SWIs at the offsets the Internet module uses, and
  `wl0`'s `dib_swibase` is `&81CC0`.
- **Joining.** The worker ("WiFi") runs the join policy. It picks the
  first remembered auto-join network in range, in kept order:
  - when the desktop starts;
  - again after the link drops;
  - and gives up after 10 s, as wpa_supplicant does.

  Signal, channel and rate are refreshed on link events and every
  5 s while joined.
- **Interrupts.** The SDIO card interrupt masks the line and wakes the
  worker, which reads frames and events with the bus held.

### The general supplicant

`Sources/Networking/Supplicant/` is a **chip-independent** library,
written from IEEE 802.11-2020 and 802.1X-2020. It contains no Broadcom
code. Its parts:

| File | Function |
|---|---|
| `c/supplicant` | The 4-way and group-key handshakes: EAPOL-Key, PTK derivation (PRF-384 or KDF-SHA256-384), MIC (HMAC-SHA1-128 or AES-128-CMAC), AES key wrap, GTK and IGTK KDEs |
| `c/sae` | WPA3 SAE: hunting-and-pecking and hash-to-element, commit and confirm |
| `c/eap`, `c/eaptls`, `c/mschapv2` | WPA2/3-Enterprise: EAP-TLS, PEAP/MSCHAPv2 |
| `c/p256`, `c/wpacrypto` | Elliptic-curve and WPA cryptography |

A chip driver gives it a `supp_driver_t` with send, key-install,
random and log callbacks. The WiFi module is the only driver in the
tree (`c/join`). Its driver table has no SAE callback, with the comment
"no SAE through this firmware yet". So **WPA3-SAE is not wired up**
on these chips. WPA2-PSK and Enterprise use the host supplicant when
the firmware has none (the Pinebook's firmware build). Where the firmware
has its own supplicant (the Pi's build, by `c/join`'s account), it
handles WPA2-PSK itself.

### Hotspot

`WiFi_Hotspot` and `*WiFiHotspot` set up the chip as an access point
(`c/ap`). They then use other modules, each through its own command:

- the interface address 192.168.42.1;
- the DHCP module's server, giving 192.168.42.10-99;
- the Internet module's NAT (`*InetNAT`).

Turning the hotspot on or off is for administrators only.

## SWI calls

SMP-safe. Programs may call all of them. An **administrator** is root
(euid 0) or a member of group wheel (gid 10); refusals give &46D.

| SWI | No. | Entry | Exit |
|---|---|---|---|
| DCI 4: DCIVersion, Inquire, GetNetworkMTU, SetNetworkMTU, Transmit, Filter, Stats, MulticastRequest | &81CC0-&81CC7 | as the DCI 4 specification (**5.30** interface) | |
| WiFi_Status | &81CC8 | | R0 1 if chip up; R1 0 not joined, 1 joining, 2 joined, 3 join failed; R2 network name; R3 why the last join failed or was lost; R4 signal in dBm (signed); R5 channel; R6 rate in units of 100 kb/s. Never waits for the bus. |
| WiFi_Scan | &81CC9 | | R0 number found. Blocks for about 3 s. |
| WiFi_ScanEntry | &81CCA | R0 index, R1 buffer, R2 size | R2 entry size (`wifi_bss_t`), R0 -1 past the end |
| WiFi_Join | &81CCB | R0 name, R1 passphrase or 0, R2 flags (bit 0: R1 is a 32-byte PMK; bit 1: R0 names a remembered network) | Returns at once. WiFi_Status reports progress. &81CD3 if not remembered. |
| WiFi_Leave | &81CCC | | |
| WiFi_On | &81CCD | | as `*WiFiOn` (administrator while Wi-Fi is off) |
| WiFi_MakePMK | &81CCE | R0 name, R1 passphrase, R2 32-byte buffer | PBKDF2-HMAC-SHA1, 4096 rounds |
| WiFi_Watch | &81CCF | R0 0, R1 Wimp task handle (or R0 1 to stop) | R0 address of a poll word, set when WiFi_Status changes (0 if four tasks already watch) |
| WiFi_Networks | &81CD0 | R0 reason: 0 enumerate (R1 index, R2 44-byte buffer: name[36], uid, flags; out R1 next or -1); 1 remember (R1 name, R2 passphrase or PMK, R3 bit 0 auto, bit 1 PMK); 2 forget (adder or administrator); 3 move (R2 new place; administrator); 4 AutoJoin (R1 -1 read, 0/1 set: administrator); 5 set flags | Changes are written before return (&81CDB if not) |
| WiFi_Off | &81CD1 | | Leaves, link down, chip powered off (administrator) |
| WiFi_Hotspot | &81CD2 | R0 0 off; 1 on (R1 name, R2 passphrase or 0, R3 channel or 0); 2 status | for 2: R0 state, R1 clients, R2 name, R3 channel, R4 reason text, R5 capabilities |
| WiFi_P2P | &81CD3 | Wi-Fi Direct beside the joined network (`c/p2p`; `Doc/Plans/Casting` P.4). R0 reason: 0 on (R1 name, R2, R3 capabilities); 1 off; 2 find (R1 seconds); 3 stop; 4 read peer (R1 index, R2 buffer, R3 size); 5 find a peer by address (R1, R2 buffer, R3 size); 6 connect (R1 address, R2 method, R3 PIN, R4 group owner wanted); 7 disconnect; 8 status; 9 the Wi-Fi Display element (R1, R2 length); 10 listen (R1 seconds). Reasons other than 4, 5 and 8 are an administrator's | 4: R1 next index or -1 |

**Errors a program may test for:**

| Number | Meaning |
|---|---|
| &81CD0 | bad name |
| &81CD1 | bad passphrase |
| &81CD3 | not remembered |
| &81CDA | chip off or Wi-Fi off |
| &81CDB | the remembered networks could not be written |
| &81CDC | no firmware supplicant |
| &81CDD | 32 networks already remembered |
| &81CDE | buffer too small |
| &81CDF | unknown reason |

## * Commands (all New)

| Command | Meaning |
|---|---|
| `*WiFiOn [-v]` | Power the chip, load firmware, bring the chip up |
| `*WiFiInfo` | Chip, firmware, CLM, MAC, whether the firmware has a supplicant, the current network |
| `*WiFiScan [-v]` | Networks in range |
| `*WiFiJoin <name> [<passphrase>]` | Join (WPA2-PSK with a passphrase, open without); a network joined with a passphrase is remembered (WiFi_Networks 1, joined automatically), as !WiFi's panel remembers it |
| `*WiFiLeave` | Leave the network |
| `*WiFiHotspot [On <name> [<passphrase>\|- [<channel>]] \| Off \| Status]` | Access point |
| `*WiFiTest [-drop]` | Self-tests |
| `*WiFiP2P [On [<name>] \| Off \| Find [<s>] \| Listen [<s>] \| Stop \| Peers \| Connect <address> [PBC\|PIN [<pin>]] [GO] \| Disconnect \| Status]` | Wi-Fi Direct (P2P), beside the joined network; Cast uses it for Miracast |
| `*Desktop_WiFi` | Starts the Wi-Fi icon-bar helper (the desktop does this) |
| `*Desktop_WiFi` | The !WiFi icon bar helper |

## Service calls

Handled: `Service_ResourceFSStarting`, &9B (DCI driver status),
`Service_StartWimp`, `Service_StartedWimp`, `Service_WimpCloseDown`,
`Service_Reset`, &DA, &73. Issued: DCI 4's `Service_DCIDriverStatus`
for `wl0`.

## Related

Volume 5, [The Internet module](../5-Networking/01-Internet.md) and
[DHCP](../5-Networking/02-DHCP.md). See also [Bluetooth](31-Bluetooth.md),
which shares the chip on the Pi.
