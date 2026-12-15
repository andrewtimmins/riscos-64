# 10. Phones, casting and remote desktop

## Introduction

Four modules, all **New** (RISC OS 5.30 has none of them), each RiscOS-64's own code
written from the published protocol, SMP-safe:

| Module | SWI chunk | What it does | Source |
|---|---|---|---|
| PhoneLink | &83100 | An Android phone linked over the network with the free KDE Connect app: notifications, clipboard, files and links, SMS, media control, battery, the phone as a touchpad | `Sources/Networking/PhoneLink` (`Doc/Plans/PhoneLink`) |
| ADB | &83140 | An Android Debug Bridge host, by USB or TCP, for `!Mirror` (the phone's screen in a window) and anything else | `Sources/HWSupport/ADB` (`Doc/Plans/PhoneLink` 7) |
| Cast | &83080 | A Miracast (Wi-Fi Display) source: this computer's screen and sound on a TV, a dongle or a Windows PC, mirrored or as a display of its own | `Sources/Networking/Cast` (`Doc/Plans/Casting`, `Doc/Interface/Casting`) |
| RDPServer | &83300 | People sign in from other computers by the Remote Desktop Protocol, each to a desktop of their own on a seat | `Sources/Networking/RDPServer` (`Doc/Plans/RDPServer`) |

The SWI entries for PhoneLink, Cast and ADB are generated from their OSLib-style
definitions in `Sources/Lib/OSLib-upstream/riscos64/swi` by `Doc/PRM/Tools/swi2md.py`;
RDPServer's are from the head of each handler in its `c/module`.

The machine's name on every network is `*MachineName` (the DNSSD module): Inet$HostName,
which DNS-SD (`<name>.local`), Bluetooth, PhoneLink, Wi-Fi Direct, SMB, NFS, ShareFS,
printing, casting, RDP, SSH and VNC all use. Changing it issues
Service_MachineNameChanged (&81C4E, R2 the name).

## PhoneLink

The KDE Connect protocol from its published description (`c/kdc`); no KDE Connect code.
Two workers: the network (`c/net`) and the payloads (`c/files`). `!PhoneLink` (the
paired phone on the icon bar) and Configure's Phone page are its front ends.

### SWI calls

#### PhoneLink_Devices (SWI &83100)

*Reads a device's record: the connected ones first, then the paired ones not connected.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | 0 the first, then the value returned |
| On entry | R1 | Ref .Data | a phonelink_dev_t (200 bytes: id 40, name 64, type 16, state, battery (0 to 100, -1 unknown), key 12, address 48, plugins_in, plugins_out, notes) |
| On entry | R2 | Int | its size, at least 200 |
| On exit | R0 | Int | the next index, or -1 if there is none (the record is not written) |

#### PhoneLinkPair_Request (SWI &83101)

*Asks a device to pair (the link must be started).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 0 |
| On entry | R1 | pointer to String | the device's id |

#### PhoneLinkPair_Accept (SWI &83101)

*Accepts a device's request to pair (the link must be started).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 1 |
| On entry | R1 | pointer to String | the device's id |

#### PhoneLinkPair_Reject (SWI &83101)

*Rejects a device's request to pair (the link must be started).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 2 |
| On entry | R1 | pointer to String | the device's id |

#### PhoneLinkPair_Unpair (SWI &83101)

*Unpairs a device (forgotten here even if it is not connected) (the link must be started).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 3 |
| On entry | R1 | pointer to String | the device's id |

#### PhoneLinkSend_Ping (SWI &83102)

*Sends a ping.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 0 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | the message, or 0 |

#### PhoneLinkSend_Ring (SWI &83102)

*Makes the phone ring.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 1 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |

#### PhoneLinkSend_Clipboard (SWI &83102)

*Sends the clipboard text.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 2 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | the text |

#### PhoneLinkSend_URL (SWI &83102)

*Shares a URL.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 3 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | the URL |

#### PhoneLinkSend_Text (SWI &83102)

*Shares text.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 4 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | the text |

#### PhoneLinkSend_File (SWI &83102)

*Offers a file, sent in the background (only if the Share plugin is on).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 5 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | the file's RISC OS name |

#### PhoneLinkSend_NoteAction (SWI &83102)

*Runs an action of a notification.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 6 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | its id |
| On entry | R3 | pointer to String | the action |

#### PhoneLinkSend_NoteReply (SWI &83102)

*Replies to a notification.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 7 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | the notification's reply id |
| On entry | R3 | pointer to String | the message |

#### PhoneLinkSend_NoteDismiss (SWI &83102)

*Dismisses a notification (and closes the desktop's).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 8 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | its id |

#### PhoneLinkSend_Media (SWI &83102)

*Controls the phone's media player.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 9 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | the player |
| On entry | R3 | pointer to String | Play, Pause, PlayPause, Next, Previous or Stop |

#### PhoneLinkSend_SMS (SWI &83102)

*Sends a text message.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 10 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | the number |
| On entry | R3 | pointer to String | the text |

#### PhoneLinkSend_Discover (SWI &83102)

*Broadcasts this computer's identity now (needs no device).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 11 |
| On entry | R2 | pointer to String | 0, or an address to ask |

#### PhoneLinkSend_Disconnect (SWI &83102)

*Closes the link (the phone stays paired).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 12 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |

#### PhoneLinkSend_SMSRefresh (SWI &83102)

*Asks the phone for its conversations again (only if the SMS plugin is on).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 13 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |

#### PhoneLinkSend_SMSThread (SWI &83102)

*Asks the phone for a conversation's messages (only if the SMS plugin is on).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 14 |
| On entry | R1 | pointer to String | the device's id, or 0 for the first connected |
| On entry | R2 | pointer to String | the conversation's number, in decimal |

#### PhoneLinkConfig_Read (SWI &83103)

*Reads the settings.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 0 |
| On entry | R1 | Ref .Data | a phonelink_config_t (328 bytes: name 64, plugins, flags, downloads 256) to fill in |

#### PhoneLinkConfig_Write (SWI &83103)

*Sets the settings, which are kept.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 1 |
| On entry | R1 | pointer to Data | a phonelink_config_t: name (the name the phone sees; empty is the machine's), plugins (KC_ bits), flags (bit 0 the link runs, bit 1 the phone shows on the icon bar while paired, bit 2 its notifications go to the desktop's), downloads (where received files go, a RISC OS name) |

#### PhoneLinkConfig_Reread (SWI &83103)

*Reads the files again (the Phone page saved them) and tells the connected phones the commands.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 2 |

#### PhoneLinkConfig_NextCommand (SWI &83103)

*Takes the next command a phone asked to run.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 3 |
| On entry | R1 | Ref .Data | where to put the command (a * command) |
| On entry | R2 | Int | the buffer's size |
| On exit | R0 | Bool | whether there was one |

#### PhoneLinkConfig_NotificationIs (SWI &83103)

*Says what one of this module's own desktop notifications is about.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 4 |
| On entry | R1 | Int | its Notify id |
| On entry | R2 | Ref .Data | where to put the file name or URL |
| On entry | R3 | Int | the buffer's size |
| On exit | R0 | Int | 1 a received file's name, 2 a URL, 0 not this module's |

#### PhoneLinkConfig_SetCommands (SWI &83103)

*Sets the commands a phone may run (kept, and the phones told).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 5 |
| On entry | R1 | Int | how many (cut to the most there is room for) |
| On entry | R2 | pointer to Data | that many phonelink_command_t (272 bytes each: key 16, name 64, command 192, a * command run as the person logged in) |

#### PhoneLink_Notes (SWI &83104)

*Reads a notification's record, newest first.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | 0 the newest, then the value returned |
| On entry | R1 | Ref .Data | a phonelink_note_t (768 bytes: device 40, id 128, app 48, title 128, text 256, reply_id 64, three actions of 32, time, notify_id) |
| On entry | R2 | Int | its size, at least 768 |
| On exit | R0 | Int | the next index, or -1 if there is none |

#### PhoneLink_Changes (SWI &83105)

*Reads and clears what has changed.*

| | Register | Type | Meaning |
|---|---|---|---|
| On exit | R0 | Bits | bit 0 devices, 1 notifications, 2 the phone sent its clipboard, 3 settings, 4 a phone asks to pair (show its key), 5 the media player, 6 messages, 7 a file transfer |
| On exit | R1 | Ref .Bits | the address of the poll word, set when anything changes |

#### PhoneLink_Clipboard (SWI &83106)

*Reads the phone's latest clipboard text.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | Ref .Data | where to put it (zero-ended), or 0 |
| On entry | R2 | Int | the buffer's size |
| On exit | R0 | Int | its length (0 if none) |
| On exit | R1 | Int | a number that changes each time the phone sends one |

#### PhoneLink_Media (SWI &83107)

*Reads the phone's media player.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | Ref .Data | a phonelink_media_t (332 bytes: device 40, player 64, title 128, artist 96, playing) |
| On entry | R2 | Int | its size, at least 332 |
| On exit | R0 | Bool | whether a player is known |

#### PhoneLink_SMS (SWI &83108)

*Reads a text message's record.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | 0 the first, then the value returned |
| On entry | R1 | Ref .Data | a phonelink_sms_t (356 bytes: device 40, address 48, body 256, time, sent, thread) |
| On entry | R2 | Int | its size, at least 356 |
| On entry | R3 | Int | 0: the phone's conversations, the latest message of each, newest first; 1: every message held, oldest first |
| On exit | R0 | Int | the next index, or -1 if there is none |

#### PhoneLinkTransfers_Read (SWI &83109)

*Reads a file transfer's record, newest first.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 0 |
| On entry | R1 | Int | 0 the newest, then the value returned |
| On entry | R2 | Ref .Data | a phonelink_transfer_t (544 bytes: id, flags, size, done, device 40, name 128, path 256, reason 96), or 0 |
| On entry | R3 | Int | its size, at least 544 for it to be written |
| On exit | R1 | Int | the next index, or -1 if there is none |

#### PhoneLinkTransfers_Cancel (SWI &83109)

*Cancels a transfer that has not finished.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 1 |
| On entry | R1 | Int | its id |

#### PhoneLinkTransfers_Forget (SWI &83109)

*Forgets the finished transfers.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 2 |


### * Commands

| Command | Syntax | Effect |
|---|---|---|
| `*PhoneLink` | `*PhoneLink [On \| Off]` | Turns the phone link on or off, or says which |
| `*PhoneInfo` | `*PhoneInfo` | The phones linked, whether each is paired, its battery and the files sent and received |
| `*PhonePair` | `*PhonePair <phone> \| Accept [<phone>] \| Reject [<phone>] \| Unpair [<phone>]` | Asks a phone to pair (check both show the same key), accepts or refuses one that asks, or unpairs one. A phone is named by the start of its name or id |
| `*PhoneSend` | `*PhoneSend Ping \| Ring \| Clipboard <text> \| URL <url> \| Text <text> \| File <file> \| SMS <number> <text> \| Media Play\|Pause\|Next\|Previous \| Messages \| Discover [<address>] \| Disconnect` | Sends the first paired phone a ping, a ring, clipboard text, a link or a file, an SMS through it, media control, or asks the network for phones |
| `*Desktop_PhoneLink` | `*Desktop_PhoneLink` | Starts `!PhoneLink` (the desktop does this) |

## ADB

The host's RSA key (2048 bits) is the machine's, made once in
`<Boot$ChoicesRW>.ADB.Key`, owner only; the phone asks whether to allow it.

### SWI calls

#### ADB_Devices (SWI &83140)

*Steps through the devices, filling an adb_device_info_t (number, state, usb, where (48), model (64), error (96)).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | 0 for the first |
| On entry | R1 | Ref .Data | the block |
| On exit | R0 | Int | the next index, or -1 after the last |

#### ADB_Connect (SWI &83141)

*Connects to a device: a device's number, or an address (host or host:port; an address alone finds the port), or 0 for the phone used last.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Ref .Data | a number, or a string |
| On exit | R0 | Int | the device's number |

#### ADB_Open (SWI &83142)

*Opens a stream to a service on a device (shell:..., sync:...).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | its number |
| On entry | R1 | pointer to String | the service |
| On exit | R0 | Int | the stream's handle |

#### ADB_Read (SWI &83143)

*Reads from a stream, waiting up to a time.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | its handle |
| On entry | R1 | Ref .Data | where to put the data |
| On entry | R2 | Int | its size |
| On entry | R3 | Int | centiseconds to wait for some |
| On exit | R0 | Int | how many bytes, 0 if none came, or negative at the end |

#### ADB_Write (SWI &83144)

*Writes to a stream.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | its handle |
| On entry | R1 | pointer to Data | the data |
| On entry | R2 | Int | its size |

#### ADB_Close (SWI &83145)

*Closes a stream.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | its handle |

#### ADB_Disconnect (SWI &83146)

*Disconnects a device.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | its number |

#### ADB_Push (SWI &83147)

*Copies a file from the machine to the device.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | its number |
| On entry | R1 | pointer to String | the file here |
| On entry | R2 | pointer to String | where to put it on the device |
| On entry | R3 | Bits | its mode there |

#### ADB_Pair (SWI &83148)

*Pairs with a phone by its pairing code, or finds its pairing port.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | pointer to String | the phone's address (host or host:port) |
| On entry | R1 | pointer to String | the pairing code |
| On entry | R2 | Bits | ADB_PAIR_PASSWORD, ADB_PAIR_FIND |
| On entry | R3 | Int | as the code reads it for those flags |
| On entry | R4 | Ref .Data | a buffer for what was found, or 0 |


### * Commands

| Command | Syntax | Effect |
|---|---|---|
| `*ADBDevices` | `*ADBDevices` | The phones with USB debugging on, plugged in or connected, and whether each has allowed this computer |
| `*ADBConnect` | `*ADBConnect <address>[:<port>]` | Connects to a phone that takes ADB over the network (wireless debugging, `adb tcpip 5555`, or an emulator); with no port the phone's is found |
| `*ADBPair` | `*ADBPair <address>:<port> <code>` | Pairs for wireless debugging (Android 11 and later) with the six-digit code the phone shows |
| `*ADBShell` | `*ADBShell <device> <command>` | Runs a command in the phone's shell; the device is its number in `*ADBDevices` |

## Cast

A worker finds receivers and runs a cast (`c/session`), woken by a ticker each half
second; the extend mode claims GraphicsV for a display of its own (`c/capture`). The
interface, with the session's states and the PIN flow, is `Doc/Interface/Casting`.

### SWI calls

#### CastControl_Read (SWI &83080)

*Reads the casting settings.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 0 |
| On exit | R1 | Bits | bit 0 casting is on (looks for receivers, may connect), bit 1 the machine's sound goes to the receiver, bit 2 receivers connected to are kept, bit 3 a cast extends the desktop (else mirrors) |
| On exit | R2 | Int | 0 auto, 1 sharp (the most pixels the board can encode), 2 smooth (fewer pixels, more frames) |

#### CastControl_Write (SWI &83080)

*Sets the casting settings (turning casting off ends a cast); they are kept.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 1 |
| On entry | R1 | Bits | as CastControl_Read's |
| On entry | R2 | Int | 0 to 2 (anything else is 0) |
| On exit | R1 | Bits | the flags now |
| On exit | R2 | Int | the quality now |

#### Cast_Receivers (SWI &83081)

*Reads a receiver's record, and the index of the next.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | the receiver to read: 0 the first, then the value returned |
| On entry | R1 | Ref .Data | a cast_receiver_t (164 bytes: id 40, name 64, type 4, signal 4, flags 4, address 48; as much as R2 allows is written) |
| On entry | R2 | Int | the record's size |
| On exit | R0 | Int | the next index, or -1 if there is none from index on (the record is not written) |
| On exit | R2 | Int | the whole record's size |

#### Cast_Connect (SWI &83082)

*Casts to a receiver (it returns at once; Cast_Status says how it went).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | pointer to String | its id, name or address; an address not seen is tried as a new receiver |
| On entry | R1 | Int | bit 0: extend the desktop (else mirror); a negative number leaves the setting as it is |

#### Cast_Disconnect (SWI &83083)

*Ends the cast, or the connection being made.*

No registers are used.

#### Cast_Status (SWI &83084)

*Reads the cast's state.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | Ref .Data | a cast_status_t (328 bytes: state, width, height, fps, bitrate, frames, dropped, audio, extend, display, encode_us, cpu, receiver 64, id 40, encoder 32, profile 16, message 128), or 0 to read only the count |
| On entry | R2 | Int | its size (as much as fits is written) |
| On exit | R0 | Int | a count that changes whenever anything shown does |
| On exit | R2 | Int | the whole record's size |

#### Cast_PIN (SWI &83085)

*Gives the PIN a receiver asked for (state 4).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | pointer to String | the PIN |

#### Cast_Scan (SWI &83086)

*Looks for receivers again (it returns at once).*

No registers are used.

#### Cast_Modes (SWI &83087)

*Reads one of the display modes the receiver offers.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | the mode: 0 the first, then the value returned |
| On exit | R0 | Int | the next index, or -1 if there is none after this (or index is past the end) |
| On exit | R1 | Int | pixels |
| On exit | R2 | Int | pixels |
| On exit | R3 | Int | frames a second |

#### Cast_SetMode (SWI &83088)

*Chooses the mode to cast in (kept).*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | pixels |
| On entry | R1 | Int | pixels |
| On entry | R2 | Int | frames a second |
| On entry | R3 | Bits | bit 0: extend the desktop (else mirror) |

#### Cast_Forget (SWI &83089)

*Forgets a remembered receiver.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | pointer to String | its id, name or address |


### * Commands

`*Cast [Status | Scan | Connect <receiver> [Extend] | Disconnect | On | Off | Test]`:
Scan looks for receivers, Status lists them and says what a cast is doing, Connect casts
to one (mirroring, or as a display of its own with Extend), Disconnect stops, On and
Off turn casting on and off, Test runs the self-tests. Configure's Casting page does the
same.

## RDPServer

The module owns the port, the policy, the certificate and each connection's seat; the
protocol is a process's, RDPSession (FreeRDP's server, carried in the module's
ResourceFS), one per connection, run as nobody (65534). Sign-in is NLA: the client's
NTLMv2 answer goes to Users_CheckNTLM; the session is put on a seat (OS_Seat, volume 1
chapter 11) with Users_AttachSession (chapter 14). Administrators and members of the
group `remote` may sign in; root never. The certificate is `<UnixFS$/etc>.rdp.cert` and
`.key`, made the first time the server starts (P-256, ten years, the machine's name).
Configure's RDP server page writes its settings as `*RDPServer` commands run at boot
(`<Boot$ChoicesRW>.Boot.PreDesk.RDPSetup`).

### SWI calls

| SWI | Number | For | Entry | Exit |
|---|---|---|---|---|
| RDPServer_Status | &83300 | front ends | | R0 flags (bit 0 listening, 1 a certificate), R1 port, R2 connections, R3 sign-ins since the start, R4 the fingerprint or 0, R5 the last refusal or 0, R6 access (bit 0 administrators only), R7 hours a disconnected session is kept |
| RDPServer_Sessions | &83301 | front ends | R0 0 first, R1 block, R2 size | R0 next or -1. Block (100 bytes): +0 connection (0 disconnected), +4 login session, +8 seat, +12 state (1 remote, 3 disconnected), +16 when attached or left (cs), and more |
| RDPServer_Check | &83302 | RDPSession | R0 connection, R1 its key, R2 user name (UTF-8), R3 domain, R4 the server's challenge (8 bytes), R5 the client's NTLMv2 response, R6 its length, R7 16-byte buffer for the session base key | R0 0 |
| RDPServer_Attach | &83303 | RDPSession | R0, R1, R2 the client's width, R3 its height | R0 seat, R1 login session, R2 what happened (as Users_AttachSession's R1), R3, R4 the size given |
| RDPServer_Frame | &83304 | RDPSession | R0, R1, R2 buffer, R3 size, R4 the frames count it last had | R0 frames count now, R1 width, R2 height, R3 1 if filled. 32 bits a pixel, red in the low byte, top row first |
| RDPServer_Input | &83305 | RDPSession | R0, R1, R2 kind, R3, R4 (OS_Seat 2's) | |
| RDPServer_Detach | &83306 | RDPSession | R0, R1, R2 bit 0 sign out as well | |
| RDPServer_Log | &83307 | RDPSession | R0, R1, R2 a line | |
| RDPServer_State | &83308 | RDPSession | R0, R1 | R0 -1 carry on, or why to end: 4, 6, 7 as Service_UserSessionSeat's; 8 `*RDPServer Kill`; 9 Kill SignOut; 10 the server stopped |

### * Commands

`*RDPServer [Start [<port>] | Stop | Status | Allow <address>[/<bits>] | Allow None |
Access Remote|Admins | EndDisconnected <hours> | Certificate [New] | Kill <connection>
[SignOut]]`. Off until `*RDPServer Start`. Allow keeps a list of addresses that may
connect (Allow None: any); EndDisconnected signs out a session left disconnected that
long (0 never); Certificate shows the certificate's fingerprint, New makes another.

## Related

Volume 1 chapter 14 (sessions and seats), `Doc/Interface/Seats`, [Remote access](06-Remote-Access.md).
