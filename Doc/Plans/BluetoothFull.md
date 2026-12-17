Bluetooth, the full stack: codecs, OBEX, PAN, MIDI, USB, LE Audio, Mesh
=======================================================================

Status: plan 15/12/2026 (branch tbtfull), written and committed before any
code.  Andy, 15/12/2026: "a solid Bluetooth stack: OBEX, PAN, LE Audio and
Auracast, Mesh, MIDI over BLE, and codecs SBC-XQ, AAC, aptX, aptX HD, LDAC,
LC3".

Licence rule: RISC OS 8 is Apache 2.0 and carries no GPL or LGPL code.
Everything here is written from the Bluetooth SIG specifications.  Linux,
BlueZ, PipeWire, ffmpeg, libfreeaptx and fdk-aac may be read to understand
behaviour, never copied or translated.  Permissively licensed libraries are
vendored with their licence files, each file's header checked (section 3).


1. What there is (main 7525600cf)
---------------------------------

Sources/HWSupport/Bluetooth, ~20,800 lines, ours: HCI over UART (c.h4,
c.uart for the Pi's PL011 and the Pi 5 HAL UART, c.uartdw for the RK3399),
Broadcom bring-up (c.bcm), L2CAP basic mode, SDP client and server,
RFCOMM, SPP (BTSerial1: to 4:), HID and HOGP, GATT client, SMP (legacy and
LE Secure Connections), A2DP source over AVDTP with our SBC encoder,
AVRCP target, HFP both roles over SCO with CVSD and mSBC.  Audio goes to
SoundDMA as a sound controller device and from there through SoundStream
(pulseaudio-via-soundstream).  The desktop surface is !Bluetooth (icon bar,
devices window) and !BTSetup (Configure's Bluetooth page).

What it does not have, and what this plan needs of it:

  - L2CAP: basic mode only.  No Enhanced Retransmission Mode (ERTM) or
    Streaming Mode (Core 5.4 Vol 3 Part A 5.4, 8), no LE credit-based
    connection-oriented channels (Part A 10.1, LE_CREDIT_BASED_CONNECTION).
    GOEP 2.0 (OBEX over L2CAP) needs ERTM; LE Audio's OTS and Mesh's
    proxy do not, but EATT does (not needed here).
  - GATT: client only, one request at a time.  BLE-MIDI as a client
    (board connects to a MIDI keyboard) works on it; the board as a
    BLE-MIDI peripheral, LE Audio's PACS/ASCS/BASS and Mesh's proxy
    service all need a GATT server (an attribute database, Read, Write,
    notifications, CCCDs).
  - HCI transport: UART (H4) only.  No USB (Core Vol 4 Part B).
  - One controller: the built-in.  A second (USB) controller is a
    replacement chosen at start, not a second radio, in phase 1.


2. The controllers: what the radios can do
------------------------------------------

LE Audio (unicast and Auracast) rides on isochronous channels, Core 5.2:
Connected Isochronous Streams (CIS) and Broadcast Isochronous Streams
(BIS).  A controller that has them reports HCI version 11 (5.2) or later
and sets LE feature bits 28 to 31 (Vol 6 Part B 4.6: Connected
Isochronous Stream Central 28, Peripheral 29, Isochronous Broadcaster 30,
Synchronized Receiver 31; host support bit 32 is the host's).  Those bits
are reserved in a 5.0 controller.

| Board | Chip | Measured | LE Audio |
| --- | --- | --- | --- |
| Pi 5 | BCM4345C0 (CYW43455) | *BTInfo 15/12/2026 22:2x: "HCI 9 revision &017E, LMP 9 subversion &6119, manufacturer 305" = Core 5.0 | no: HCI 9; LE features read in full by *BTInfo from this branch (section 5.0) |
| Pi 3B+ | BCM4345C0 | not measured this session (Raspberry Pi's specification: 4.2) | no |
| Pi 3B | BCM43430A1 | not measured this session (Raspberry Pi's specification: 4.1, HCI 7) | no |
| Pinebook Pro | BCM4345C5 (AP6256) | not measured (board off; vendor sheet: 5.0) | no |

So none of the built-in radios can do LE Audio or Auracast; nothing the
host can do changes that, since isochronous scheduling is the link
layer's.  The BCM4345C0's patch files do not change the HCI version (the
Pi 5 above has its patch loaded).  LE Audio here means a USB Bluetooth
5.2+ adapter, which means a USB HCI transport (section 5.7) first.

USB adapters that report isochronous channels (to be confirmed on our own
*BTInfo, which prints the feature bits for whatever controller is in use;
a dongle sold as "5.3" often has a 5.0/5.1 chip such as Realtek's
RTL8761B, which has no ISO):

  - Nordic nRF52840 Dongle (PCA10059) running Zephyr's hci_usb sample with
    the Zephyr controller's ISO options: Apache 2.0 firmware we can build
    and ship, no vendor firmware download, CIS and BIS both.  The first
    choice for development.
  - Intel AX210 / AX211 / BE200 (Bluetooth 5.3, its Bluetooth half is a
    USB device on the M.2 card's USB pins; an M.2 to USB adapter or a
    board with M.2 E-key USB): LE Audio works with it on Linux.  Needs
    Intel's firmware download (ibt-*.sfi/.ddc, redistributable under
    Intel's licence in linux-firmware, not GPL) and Intel's vendor boot
    sequence.
  - Realtek RTL8852BU / RTL8852CU based combo adapters (BT 5.3): need
    rtl_bt firmware (Realtek's redistributable licence) and Realtek's
    vendor download.

Phase 1's USB transport supports controllers that need no firmware
download (nRF52840/Zephyr, CSR8510 and other plain 4.x/5.0 dongles for
testing the transport); vendor downloads (Intel, Realtek) are phase 2 and
in Decisions (8.4) for the firmware licences.


3. Libraries and their licences
-------------------------------

Checked file by file on 15/12/2026 (head of every .c and .h):

| Library | Source | Licence | Files | Use |
| --- | --- | --- | --- | --- |
| liblc3 | github.com/google/liblc3 f9c127fd (23/10/2026) | Apache 2.0, "Copyright 2022 Google LLC" (one file 2026) on all 32 | src/*.c, src/*.h, include/lc3.h, LICENSE | LC3 encode/decode (LE Audio, Auracast; HFP 1.9 LC3-SWB later) |
| libldac (encoder) | android.googlesource.com/platform/external/libldac eeee1a3f (10/01/2025) | Apache 2.0, "Copyright (C) 2003 - 2017 Sony Corporation" on all 32 | src/*, inc/ldacBT.h, abr/ (adaptive bit rate), LICENSE, NOTICE | LDAC A2DP source |
| SBC, mSBC, CVSD | ours (c.sbc) | Apache 2.0 | | A2DP, HFP |

libldac's NOTICE says "Taking the certification process is required to
use LDAC in your products" (Sony's LDAC certification): decision 8.3.

Not used, licence: libfreeaptx (LGPL), fdk-aac (Fraunhofer's own licence,
not open source compatible with Apache distribution, and the AAC patent
pool), ffmpeg's aptX/AAC (LGPL/GPL), BlueZ/PipeWire (GPL/LGPL/MIT mix,
read-only here), Zephyr's host stack (Apache 2.0, could be read and used,
but our stack is our own; Zephyr is only the dongle's firmware).


4. Configuration surface
------------------------

Every feature appears on !BTSetup (Configure's Bluetooth page, its own
window: Sources/HWSupport/Bluetooth Desktop.setup) or !Bluetooth's devices
window, with the * commands as well, never * commands alone
(config-apps-for-new-features).  The window grows sections in the existing
style (native-apps-match-configure-look: the same mkres widgets):

  - Audio: "Codec" Automatic / LDAC / SBC high quality (XQ) / SBC; "LDAC
    quality" Adaptive / 990 / 660 / 330 kbit/s.  Choices:Bluetooth.Audio.
  - Services: "Receive files" on/off and the folder they go to (OBEX);
    "Network" Off / Join a phone's or computer's network (PANU) / Share
    this computer's network (NAP).  Choices:Bluetooth.Services.
  - MIDI: the paired BLE-MIDI devices and which MIDI port each is.
  - Controller: Built-in / USB adapter (when one is plugged in), with the
    controller's version and whether it can do LE Audio.
  - !Bluetooth's devices window: a device's menu gains "Send file..."
    (OBEX push), "Browse files" (OBEX FTP, opens a Filer window on
    BTObex::<device>) and "Connect to network" (PAN).  A file dropped on
    a device row is pushed.


5. Phase 1: one commit each, host tests, a Configure surface, the board
-------------------------------------------------------------------------

Order is by what a person gets per hour and by dependency.

5.0 Controller feature readout (prerequisite for 2 and 5.7)

  *BTInfo prints all eight LE feature bytes and decodes the isochronous
  bits (28-32) and LE 2M/Coded PHY, Data Length Extension, extended
  advertising (bits 5, 1, 11, 12); BTInfo's version line names the Core
  version from the HCI version (6 = 4.0 ... 9 = 5.0, 11 = 5.2, 13 = 5.4).
  Proven on the Pi 5 by TryBoot.

5.1 SBC-XQ

  Spec: A2DP 1.3.2 4.3 (SBC, every parameter a sink may advertise; the
  bitpool range is the sink's; 4.3.2 recommends 53 for joint stereo at
  44.1 kHz as "high quality" but does not cap it).  "SBC-XQ" is no codec
  of its own: SBC in dual channel at a high bitpool so each channel gets
  its own allocation, about 450-550 kbit/s, which sinks that advertise
  dual channel and a maximum bitpool of 47 or more accept.
  - Negotiation per sink: with Audio = Automatic or SBC XQ and the sink
    advertising dual channel and max bitpool >= 38, choose dual channel,
    16 blocks, 8 subbands, loudness, bitpool min(sink max, 47 at 44.1
    kHz, 44 at 48 kHz): a dual-channel frame is 4 + 8 + 4 x bitpool
    bytes (A2DP 12.9), 200 bytes at 47, 551 kbit/s at 44.1 kHz; else the
    existing joint-stereo high-quality choice.  Per-sink memory: a sink
    that drops audio at XQ is marked in its store entry and not offered
    XQ again (*BTAudio <addr> SBC resets it).
  - Host tests: the choice for a set of capability bytes (every mode and
    bitpool 2-53, dual channel missing, a low maximum bitpool, mono only),
    frame lengths per A2DP 12.9, encode then our decoder: SNR above a
    bound per channel with different left and right test tones (proves
    the dual channel path keeps channels apart).
  - Hardware: A2DP to a sink; the log line names the mode and bitpool.
    Needs a sink: Andy's headphones.

5.2 LDAC

  Spec: LDAC is Sony's, not the SIG's: vendor-specific codec (AVDTP media
  codec type &FF, A2DP 1.3.2 4.7: vendor ID 4 bytes LE, codec ID 2 bytes
  LE, then the vendor's information).  Sony's vendor ID &0000012D, LDAC
  codec ID &00AA; its information bytes are sampling frequencies (bit 5
  44.1, 4 48, 3 88.2, 2 96, 1 176.4, 0 192) and channel modes (bit 2
  mono, 1 dual, 0 stereo); layout from libldac's ldacBT.h and the AOSP
  A2DP vendor codec definitions read for behaviour.  Media packet payload
  header: one byte with the frame count (as SBC's).
  - libldac vendored as Sources/Lib/libldac (upstream/ unchanged plus our
    GNUmakefile; LICENSE and NOTICE kept), built into KernelLib's module
    world as a static library linked into Bluetooth.  Its malloc/free go
    to the module's heap (KernelLib has them).
  - AVDTP grows a second SEP (SEID 2, LDAC) beside SBC (SEID 1); as
    initiator we prefer LDAC when the sink has it and Audio is Automatic
    or LDAC; as acceptor we take what the sink sets on either SEP.
  - The encoder runs in the audio worker with SoundDMA's 16-bit stereo at
    the stream's rate (44.1 or 48 kHz; 96 kHz needs SoundStream at 96,
    later); quality mode from Configure; Adaptive uses libldac's ABR with
    the ACL buffer backlog as its input.
  - Host tests: encode a test signal at each quality, check the frame
    sync byte (&AA), frame lengths per quality, packets per MTU, and the
    capability and configuration bytes we send and accept.  There is no
    Apache LDAC decoder, so audio is judged by ear.
  - Hardware: needs an LDAC sink (Sony WH-1000XM3/4/5, WF-1000XM4/5).

5.3 LC3 (the library, for the stack)

  Spec: LC3 1.0 (SIG, 2020); liblc3 is conformant (its conformance/
  directory against the SIG's test vectors).
  - Vendored as Sources/Lib/liblc3 (upstream/ unchanged, GNUmakefile,
    LICENSE), built for the module world and linked into Bluetooth; a
    thin h.lc3codec for the stack (frame duration 7.5/10 ms, 8 to 48 kHz,
    octets per frame).  No user of it until LE Audio (phase 2) and LC3-SWB
    for HFP 1.9 (phase 2, needs the eSCO transparent path that mSBC uses).
  - Host tests: encode then decode a tone at 48 kHz / 10 ms / 120 octets,
    SNR above the bound; the same with the module's build flags.
  - Configure: shows "LC3 (LE Audio): available, needs an LE Audio
    adapter" in the Controller section; nothing to choose until phase 2.
  - Hardware: nothing to prove (no ISO radio); the library's speed on the
    Pi 5 is measured by *BTInfo's codec self-timing.

5.4 MIDI over Bluetooth Low Energy

  Spec: "Specification for MIDI over Bluetooth Low Energy (BLE-MIDI)" 1.0
  (MIDI Manufacturers Association / AMEI, 2015): service
  03B80E5A-EDE8-4B33-A751-6CE34EC4C700, characteristic
  7772E5DB-3868-4112-A1A9-F2669D106BF3 (read, write without response,
  notify); packet: header byte (bit 7 set, bits 5-0 timestamp high),
  then timestamp-low byte (bit 7 set) before each status, running status,
  SysEx across packets.
  - Phase 1 is the central role: the board connects to a BLE-MIDI
    keyboard/controller (the common case: Korg microKEY Air, Roland A-01,
    CME WIDI, Yamaha MD-BT01).  GATT client: discover the service by its
    128-bit UUID, enable notifications, parse; write without response to
    send.  The peripheral role (the board as a MIDI device to an iPad)
    needs a GATT server: phase 2.
  - RISC OS side: a MIDI module of ours on the MIDI module's SWI chunk
    &404C0 and its numbering (MIDI_SoundEnable 0 ... MIDI_IgnoreTiming 31;
    TxByte 9 and TxCommand 10 checked against MIDIPlay's s.MPlayCode,
    Maestro's !RunImage uses 0, 2, 3, 10, 15, 17-21, 30), ports 0-3 (port
    in bits 28-29 of the command word as the multi-port MIDI modules
    have it: to be checked against the MIDI module manual before the
    module ships; decision 8.6), RxCommand/RxByte from a receive buffer,
    Service_MIDI as the PRM gives it.  Bluetooth gives the module each
    BLE-MIDI device as a port.
  - Host tests: packet parse and build against the spec's examples
    (running status, timestamps wrapping, SysEx split over packets,
    real-time bytes in the middle of a message).
  - Configure: the MIDI section lists BLE-MIDI devices and their ports;
    pairing is the devices window's as for any LE device.
  - Hardware: needs a BLE-MIDI device.  Without one, proven by a phone
    app acting as a BLE-MIDI peripheral (nRF Connect can advertise a
    custom GATT server with the MIDI service).

5.5 OBEX: Object Push and File Transfer

  Specs: IrDA OBEX 1.5 (as adopted, with the SIG's GOEP 2.1.1 for
  Bluetooth), OPP 1.2.1, FTP 1.3, SDP records per each.  Over RFCOMM
  (GOEP 1.1 behaviour, which every phone still answers) in phase 1; over
  L2CAP with ERTM (GOEP 2.0, PSM in the SDP record attribute &0200) when
  L2CAP ERTM is built (phase 2 unless time allows).
  - OBEX core (c.obex): packets (opcode, length, headers: the four
    encodings, Name in UTF-16BE, Type, Length, Body/End-of-Body, Target,
    Who, Connection ID), Connect with max packet length, Put (single and
    multi-packet), Get, SetPath, Abort, Disconnect; SRM (single response
    mode) only over L2CAP.
  - OPP server: an RFCOMM channel and SDP record (&1105, formats
    supported: any), files received go to Configure's folder (default
    the logged-in user's Downloads folder), with a notification (Notify_Post) and the file typed from
    its name (MimeMap).  Accepting: from paired devices only, asked by a
    notification the first time per device.
  - OPP client: *BTSend <device> <file>, and the devices window's Send
    file / drag to a device row.
  - FTP client: a filing system BTObex: (on the VFS as BTSerial is a
    filing system) listing the phone's folders (folder-listing XML, the
    x-obex/folder-listing type), reading and writing files, so the Filer
    browses the phone.  FTP server: the board's shared folder to the
    phone (read only unless Configure says otherwise).
  - Host tests: packet build/parse against the OBEX spec's examples; a
    loopback client to server over a fake RFCOMM; folder-listing parse.
  - Hardware: needs a phone.  Andy: an Android phone sending a photo with
    Share > Bluetooth, and Files > Bluetooth browsing (Android has no FTP
    server by default; a PC or a phone app does).

5.6 PAN: BNEP, PANU and NAP

  Specs: BNEP 1.0, PAN 1.0 (PANU, NAP, GN roles; SDP records &1115
  PANU, &1116 NAP, &1117 GN).
  - BNEP (c.bnep): L2CAP PSM &000F, MTU 1691 (BNEP 1.0 2.1), packet types
    General Ethernet, Compressed (both, source/destination), Control
    (Setup Connection Request/Response with the role UUIDs, filters
    answered "unsupported" or kept as given), extension headers.
  - The network interface: a DCI 4 driver inside Bluetooth as the WiFi
    module's c.dci is (Sources/Networking/DCI h.dci, Service_DCIDriverStatus),
    unit name "bt0", one interface per PAN connection, MAC = the board's
    Bluetooth address.  The Internet module sees it as any Ethernet
    driver; DHCP runs on it as on ej0.  Only the driver side: nothing in
    Sources/Networking/Internet changes (tsfsfast and tnetmodern own it).
  - PANU first: the board joins a phone's Bluetooth tethering (Android
    "Bluetooth tethering", iPhone "Personal Hotspot").
  - NAP (the board shares its network): the BNEP side and the SDP record
    are ours, but forwarding between bt0 and ej0/wl0 is the Internet
    module's (IP forwarding and NAT or a bridge): decision 8.5; phase 1
    builds GN (a network of the board and its peers, with the board
    answering DHCP from the DHCP module's server if it has one) only if
    the Internet side exists without edits.
  - Host tests: BNEP packet encode/decode (each type, extension headers),
    setup control exchange, the DCI frame conversion.
  - Configure: the Network section above, plus the Network page shows
    bt0 like any interface (it lists DCI interfaces already).
  - Hardware: needs a phone with tethering.

5.7 USB HCI transport

  Spec: Core 5.4 Vol 4 Part B (USB transport): class &E0, subclass &01,
  protocol &01; commands on the control endpoint (bmRequestType &20, class
  request to the interface, bRequest 0), events on the interrupt IN
  endpoint, ACL on bulk IN/OUT, SCO on the isochronous endpoints of
  interface 1 (alternate settings by voice channels; phase 2 for SCO).
  - c.usbhci: a client of USB's interface (h.usbclient,
    Service_USB_ClientInterface &80, version 3: open_pipe_intr for events,
    bulk transfers kept queued for ACL in).  It feeds whole packets to
    c.hci as c.h4 does, typed by endpoint; c.hci's send goes to the
    transport in use (UART H4 or USB) through one switch.
  - Bring-up: generic (Reset, Read Local Version, Read BD_ADDR, buffer
    sizes, LE set-up) with no Broadcom patch; the built-in UART chip is
    kept powered down while the USB controller is in use.
  - Which controller: Configure's Controller choice (Built-in / USB
    adapter when one is present); default Built-in.  Pairings are kept
    per controller address (the link keys are bound to the address).
  - Host tests: the endpoint-to-packet framing (events split over
    interrupt transfers, ACL over bulk), the selection logic.
  - Hardware: needs a USB Bluetooth adapter on the Pi 5.  A CSR8510 or
    Realtek dongle proves the transport (Realtek ones need firmware only
    for full features; plain HCI works for inquiry and LE scanning on
    most); an nRF52840 dongle with Zephyr proves ISO is reported.


6. Phase 2 (planned, not built in this branch)
----------------------------------------------

6.1 GATT server and L2CAP: a GATT server (attribute database, the core
    services GAP &1800 and GATT &1801, CCCDs, notifications, Service
    Changed); L2CAP ERTM and Streaming Mode; LE credit-based channels.
    Prerequisite for 6.2-6.4 and for OBEX over L2CAP and BLE-MIDI
    peripheral.

6.2 LE Audio unicast (needs 5.7 and an ISO-capable adapter): Core 5.2+
    HCI ISO commands (LE Set CIG Parameters, LE Create CIS, LE Setup ISO
    Data Path, ISO data packets, H4/USB type 5); BAP 1.0.1 (unicast
    client), ASCS 1.0, PACS 1.0, CAP 1.0, TMAP 1.0 (Call and Media
    terminals), VCP 1.0 (volume), MCP/MCS 1.0 (media control), CSIP 1.0
    (earbud sets), LC3 from 5.3.  Audio into SoundStream as A2DP is.
    Configure: Audio "LE Audio" when the headset and adapter both have
    it, preferred over A2DP.

6.3 Auracast (needs 5.7 and ISO): BAP broadcast source (LE Extended and
    Periodic Advertising, BIG creation), PBP 1.0 (Public Broadcast
    Profile), Broadcast Audio Scan Service (BASS 1.0) as assistant, BIS
    receive (broadcast sink) as the second half.  Configure: "Share
    audio" on/off, broadcast name, code (encryption).

6.4 Mesh: Mesh Protocol 1.1 and Mesh Model 1.1: bearers (advertising
    and GATT proxy), network and transport layers (AES-CCM, our
    c.crypto has AES-CMAC and the P-256 path from SMP), provisioning as
    provisioner (PB-ADV and PB-GATT), configuration client, Generic
    OnOff/Level and Light Lightness clients, key storage in Choices.
    Configure: a Mesh section listing provisioned nodes, add node, and a
    small control panel (on/off, level).  Works on the built-in 4.1+
    radios (advertising bearer needs no 5.x).

6.5 Codecs blocked on decisions: AAC, aptX, aptX HD (section 8).

6.6 USB adapters with vendor firmware (Intel, Realtek) and USB SCO.

6.7 HFP 1.9 LC3-SWB (super wideband) on eSCO transparent.

6.8 Bluetooth SIG qualification (decision 8.1).


7. Testing: what can be proven where
------------------------------------

  - Host (gmake test in Sources/HWSupport/Bluetooth/test): every codec and
    protocol encoder/decoder against spec examples and round trips.
  - Pi 5 (the board Andy uses; few reboots, TryBoot only with the
    coordinator's go): bring-up, *BTInfo (features), SDP records visible
    from a phone, the module's state for each new piece.
  - Andy, with devices: an LDAC/SBC-XQ sink, a phone (OBEX, PAN), a
    BLE-MIDI device, a USB Bluetooth adapter.  Each commit's message says
    which of these it still needs.


8. Decisions for Andy
---------------------

8.1 Bluetooth SIG qualification and listing.  Shipping a product that
    uses the Bluetooth trademarks or claims Bluetooth support requires SIG
    membership (Adopter level has no annual fee) and a Declaration ID per
    product, which carries a fee (the SIG's current fee list must be
    read; it is not quoted here).  A host stack is qualified as a
    Host Subsystem component; RISC OS Developments would list it, and
    each board vendor references it with their controller's listing
    (the Pi's CYW43455 and the AP6256 are already qualified as
    controllers).  Decide: qualify the host stack (cost, test effort with
    PTS, the SIG's Profile Tuning Suite, Windows-only) or ship as
    "Bluetooth-compatible" without the trademark.  Nothing is built
    against this until decided.

8.2 AAC.  Encoder: there is no Apache-compatible AAC encoder of quality
    (fdk-aac is under Fraunhofer's own licence with patent terms;
    ffmpeg's is LGPL).  We would write one from ISO/IEC 14496-3 (a large
    piece of work, months) and AAC needs a patent licence from Via
    Licensing Alliance (the AAC pool) for an encoder in a product,
    per-unit fees.  AAC matters most for Apple AirPods (which fall back to
    SBC).  Recommendation: not now; SBC-XQ and LDAC cover quality.  Not
    implemented until decided.

8.3 aptX and aptX HD.  Qualcomm's: the codec's patents (some expired,
    aptX "classic" core is from the 1990s, but aptX HD's are live) and
    Qualcomm's licensing for the trademark and the codec in a product;
    the only open encoder is libfreeaptx (LGPL, excluded).  A clean
    encoder from a description would still need Qualcomm's licence to
    ship as "aptX".  Recommendation: ask Qualcomm; do not build without a
    licence.  Not implemented until decided.
    LDAC: libldac is Apache 2.0 from AOSP, but Sony's NOTICE says LDAC
    needs Sony's certification in a product.  Built in phase 1 (it is
    code we may use); shipping it to customers needs Sony's certification
    or the codec switched off by default: decide which.

8.4 USB adapter firmware: Intel's and Realtek's Bluetooth firmware are
    redistributable binaries under their own licences (not GPL) in
    linux-firmware; carrying them in the ROM or !Boot is a licence
    question for Andy (as the BCM .hcd patches already are).

8.5 PAN NAP needs the Internet module to forward between interfaces (IP
    forwarding and NAT, or a bridge).  That is tnetmodern's area.  Decide
    whether NAP waits for it or whether a small bridge in the Bluetooth
    driver (bt0 bridged onto ej0 at Ethernet level) is acceptable.

8.6 MIDI module: RISC OS has never had a MIDI module in this tree; ours
    would take the MIDI module's chunk &404C0 and numbering so Maestro,
    MIDIPlay and other MIDI software work.  The multi-port convention is
    to be checked against the MIDI module's manual (not in the tree:
    Andy, do you have the MIDI module's documentation?).  Until then the
    Bluetooth side exposes BLE-MIDI through Bluetooth's own SWI and the
    MIDI module uses port 0 for the first device.

8.7 LE Audio hardware: buy an nRF52840 Dongle and an
    LE Audio headset (Samsung Galaxy Buds2 Pro/3, Sony WF-1000XM5 after
    its LE Audio update, Pixel Buds Pro 2) to build phase 2 against.

8.8 Andy's answers (17/12/2026, through the coordinator)

  8.1  Ship as "Bluetooth-compatible": no SIG qualification and no
       Bluetooth logo or word mark claims in the UI or documents.
  8.2  AAC: not now.
  8.3  aptX and aptX HD: build, both enabled by default; Andy is asking
       Qualcomm for permission.  Andy's later rulings (17/12/2026):
         - only the numeric tables (QMF coefficients, quantiser and
           dither tables) are taken, from FFmpeg 6.1.6's libavcodec
           (ports-cache src/ffmpeg-6.1.6), numbers only: no code,
           structure, names, comments or algorithms; the tables' file
           records where each came from, and Doc/Licences notes it;
         - the method by a two-party clean room: one agent read the LGPL
           code and wrote a behavioural specification (Doc/Plans/aptX-Spec
           and aptX-Tables, branch taptx-spec, a943841c7); a separate
           agent that has never read that code implements the encoder from
           the specification alone (branch taptx, from tbtfull).  The
           tbtfull agent, having seen where that code is, writes no aptX
           code; it left the registration point h.a2dpcodec;
         - validation: our output decoded on the host by a reference
           decoder used as a test tool only (never vendored), compared
           with the source audio by SNR; no aptX sink is available yet.
       LDAC: on by default (it already was: Automatic prefers it when the
       sink offers it); Andy talks to Sony.
  8.4  Intel and Realtek redistributable firmware in !Boot with their
       licence files: vendor firmware loading and SCO over USB to be
       added.
  8.5  Settled: NAP uses the Internet module's existing NAT (built so).
  8.6  The MIDI module's chunk &404C0 and numbering.  The original MIDI
       module's source is not in the reference tree (only its clients:
       MIDIPlay, Maestro, Player, MakeIns).  Its numbering is taken from
       OSLib's MIDI.swi (Sources/Lib/OSLib-upstream, an interface
       description already in the tree), and the multi-port convention
       from the clients: MakeIns (MakeInsSrc line 1738) sends
       MIDI_TxCommand with the port in bits 28-29 of R0, as
       Bluetooth_MIDI already packs it.
  8.7  Andy buys an nRF52840 Dongle and an LE Audio headset later: phase
       2 (6.2, 6.3) stays planned so it can be tested when they come.

9. aptX: what public sources allow

  What is needed for a sink to play our stream is the exact bitstream:
  the QMF filter coefficients of the two-stage four-band split, each
  band's ADPCM quantiser tables (the step and inverse-quantisation
  tables), the predictor's adaptation constants, the dither and the
  parity/sync scheme that aptX hides in the code words.  A sink decodes
  only that exact bitstream; an "aptX-like" coder is useless.

  Public, non-LGPL sources considered (from what is known of them; no web
  search was made from the build machine, so this list should be checked
  by a person before it is relied on):
    - The A2DP vendor codec element (vendor ID &004F, codec ID &0001 for
      aptX; &00D7/&0024 for aptX HD) and its capability byte (sampling
      frequencies, channel mode): public in the A2DP specification's
      vendor-specific codec format and in AOSP's Bluetooth stack (Apache
      2.0), which carries only the A2DP framing, not an encoder (AOSP
      loads Qualcomm's proprietary libaptX).
    - The original apt-X100 patents (Audio Processing Technology, late
      1980s) describe sub-band ADPCM in outline; as far as is known they
      do not publish the coefficient and quantiser tables a compatible
      stream needs.  Which patents, and whether any does carry tables, is
      to be checked by reading them (not done here).
    - Published descriptions of the scheme (4-band QMF, backward-adaptive
      ADPCM, 4:1) give its shape, not its tables.
  The only places the tables are published are libfreeaptx and ffmpeg's
  aptx.c, both LGPL, which the licence rule excludes (8.3).

  (Settled 17/12/2026 by Andy's rulings in 8.8, 8.3: the tables as
  numbers from FFmpeg 6.1.6 and the method through a two-party clean
  room; the paragraphs below record the position before those rulings.)

  So a compatible aptX encoder cannot be written from public, permitted
  sources: there is a concrete blocker, not a lack of effort.  The ways
  forward: Qualcomm licenses the codec (its encoder library or its
  specification with the tables) as part of the talk Andy is having, or
  the tables are obtained under a licence that allows Apache 2.0 use.
  Until then aptX is not built; the A2DP side (a vendor SEP, the
  capability exchange, a codec slot in Configure) is small and is added
  the day an encoder exists.  No real aptX sink is available to test
  with either (Andy has none).

10. After Andy's answers: what is built and what is next (17/12/2026)

  Built: the MIDI module (8.6) on chunk &404C0; LDAC on by default (8.3,
  already so); NAP on the existing NAT (8.5).
  Not built yet, in this order:
    a. Wording (8.1): the icon bar and devices artwork draw the Bluetooth
       rune (Desktop/mkres rune()), which is the SIG's logo.  Replacing
       it is a visible design change: a design for Andy first (memory:
       design before display work), then the sprites.  Text says
       "Bluetooth" only as the name of the technology, never "certified"
       or "qualified" (checked: no such claim in Messages, CmdHelp or
       Doc.Interface.Bluetooth).
    b. SCO over USB (8.4): the adapter's second interface, alternate
       setting by voice channels (Core Vol 4 Part B 2.1.1), isochronous
       IN and OUT.  USB's client interface has isochronous IN only
       (open_pipe_isoc, version 2); OUT needs a version 4 call added to
       the USB module (usbd_setup_isoc_xfer exists inside it).  Then
       c.sco's packets go to the adapter as they go to the UART now.
    c. Vendor firmware (8.4): Realtek (the "Realtech" patch file and its
       config file, sent with vendor command &FC20 in 252-byte pieces,
       chosen by the ROM version &FC6D gives) and Intel (the TLV version
       and the secure-boot download), files in !Boot.Resources.Bluetooth
       with their licence files.  Each needs its adapter on the desk:
       none is here, so these are written when one is (the behaviour is
       read from Linux's btrtl/btintel, which may be read but not copied).
    d. aptX (8.8, 8.3): being written on branch taptx by the clean room's
       implementer, plugging into h.a2dpcodec.

11. Status at the end of tbtfull's first run (17/12/2026)

  Built and host-tested, one commit each: SBC XQ; LDAC (on by default);
  LC3; BLE-MIDI as four ports, and the MIDI module on chunk &404C0; OBEX
  Object Push both ways; PAN (PANU, and NAP on the existing NAT); HCI over
  USB, SCO over USB (USB client interface version 4), Realtek patch
  loading with linux-firmware's files in !Boot.Resources.Bluetooth.
  Proven on the Pi 5 by TryBoot (kernel fb5d2d2a, before SCO over USB and
  the firmware loader): every new * command answers, *BTInfo's new lines,
  bt0 exists, !BTSetup opens (it ran off a 1080-line screen: fixed).
  Not proven with devices: everything that needs a peer (a BLE-MIDI
  instrument, a phone for OBEX and tethering, an LDAC or SBC XQ sink, a
  USB adapter).
  Not built: Intel's firmware download (secure boot; reading the version
  and naming the file are built), Realtek's second file format
  ('RTBTCore', the RTL8852 family), aptX and aptX HD (on branch taptx, by
  the clean room's implementer, through h.a2dpcodec; tbtfull leaves
  c.a2dp and h.a2dpcodec as they are so that merge stays simple), LE Audio and the rest of phase 2.
  The Bluetooth rune artwork stays (Andy, 17/12/2026).

12. aptX and aptX HD on branch taptx (17/12/2026)

  The clean room's implementer (an agent that read no aptX
  implementation) wrote c.aptx (the encoders), c.aptxtables (the numbers
  of Doc/Plans/aptX-Tables.txt, with their provenance) and c.aptxa2dp
  (the A2DP vendor codec entries) from Doc/Plans/aptX-Spec.md at
  a943841c7 alone, and wired h.a2dpcodec into c.avdtp, c.a2dp,
  c.audiopref (Bluetooth_Audio 4 and 5, *BTAudio aptX and aptXHD), *BTInfo
  and Configure's Codec row.  test.aptxtest reproduces every vector of
  the spec's section 14 bit for bit (the first 32 periods and both CRC-32s
  of silence, sine and noise in both variants, and the state trace);
  test.tests checks the capability exchange both ways and the framing.
  Automatic is LDAC, then aptX HD, then aptX, then SBC XQ, then SBC (8.8:
  Automatic keeps preferring LDAC).  Not proven with a sink: none is
  here; the packet framing of spec 13.3 is to be confirmed on the first
  real one.
