# Other network services: MimeMap, NetTime, NetPrinters

## MimeMap (5.30, SMP-safe port)

- Chunk &50B00. `MimeMap_Translate`, `*MimeMap` and `*ReadMimeMap`
  are 5.30's (0.19), with the same lookups in the same order.
- The mapping file is `<Inet$MimeMappings>`, normally
  `InetDBase:MimeMap`.
- **Changed:**
  - The module is SMP-safe. The list is reference-counted, and a
    lookup holds a spin lock for only a few instructions.
  - Registers are 64-bit. The formats in R0 and R2, and R1 for
    `MMM_TYPE_RISCOS`, are 32-bit values. Pointer registers are full
    width.

Source: `Sources/Networking/MimeMap/c/mime`.

## NetTime (5.30 port, not SMP-safe)

- Chunk &54AC0. `NetTime_Status` and `NetTime_States` are 5.30's, as
  are `*NetTime_Kick`, `*NetTime_Status` and `*NetTime_PollInterval`.
- NTP time is set from servers given by DHCP or the configuration.
- **The module is not marked SMP-safe**, so the kernel calls it under
  the RISC OS lock.
- **Changed:**
  - `NetTime_States` returns R0-R3 one by one, instead of writing a
    block over the caller's registers.
  - The event handler is an EventV vector handler.
  - The WordV claim for OS_Word 15 is never called, because this
    kernel does not pass OS_Word through WordV.

Source: `Sources/Networking/NetTime/c/module`, `c/ntp`.

## NetPrinters (New)

Printers on the network, and printers this machine shares.

- **Chunk** &830C0. Errors use &4B5; the module has no error block of
  its own yet.
- **Discovery** is by DNS-SD ([mDNS](03-Resolver-mDNS.md)).
- **Back ends** for PrintSpool: IPP, raw Socket (port 9100) and LPR.
- **Sharing.** Shared printers are offered over IPP, with the AirPrint
  subtype.

| SWI | No. | Entry | Exit |
|---|---|---|---|
| NetPrinters_Found | &830C0 | R0 index, R1 buffer, R2 size | buffer holds "instance\0uri\0make and model\0"; R0 next index or -1 |
| NetPrinters_Share | &830C1 | R0 0: R1 printer name. R0 1: R1 name, R2 0 off / 1 on. R0 2: R1 buffer, R2 size | for 0: R0 0/1 (shared). For 2: the shared names, comma-separated, and R3 the length. |
| NetPrinters_SelfTest | &830C2 | | |

```
*NetPrinters [Status | Discover | Found | Info <uri> | Caps <uri> | Validate <uri> [<type>]
              | Print <uri> <file> [-Type <mime>] [-Raster] [-Hold] [-TwoStep] | Jobs <uri> [Completed]
              | Cancel <uri> <id> | Raw <host>[:<port>] <file> | LPR <host> <queue> <file>
              | Share <printer> On|Off | Shares | Log | SelfTest]
```

Source: `Sources/Networking/NetPrinters/c/module`. The service it
handles is `Service_PrintSpoolStarting` (&81C51). Printing itself
(PrintSpool, PDriver) is documented with printing.
