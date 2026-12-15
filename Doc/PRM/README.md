# RiscOS-64 Programmer's Reference Manuals

The Programmer's Reference Manuals (PRMs) for RiscOS-64, the 64-bit AArch64 rewrite of
RISC OS in C. They are written for application and module developers, native and
legacy, and describe what the code in this tree does: each behaviour cites the source
file it was read from. Where something is unchanged from RISC OS 5.30, the manuals say
so and point to the RISC OS 5.30 PRM rather than describing it again.

RiscOS-64 is an independent project and is not associated with RISC OS Open Ltd. The
SWI, service and error numbers RiscOS-64 has allocated itself are registered in
`Doc/Plans/Allocations`.

## Volumes

Each volume has one line here; a volume's authors edit only their own line.

- [Volume 1: The kernel](1-Kernel/README.md): the native ABI, the module format, tasks, threads, futexes and scheduling, multicore and the RISC OS lock, the pre-emptive desktop, signals, memory, system information and the boot, every kernel SWI, and users, keys and the protections.
- [Volume 2: Translation](2-Translation/README.md): how 26-bit and 32-bit programs and modules run through the translator.
- [Volume 3: The desktop](3-Desktop/README.md): the Window Manager and the desktop modules.
- [Volume 4: Filing systems and devices](4-FilingSystems-Devices/README.md): the VFS core (OS_VFS) and block layer, FileSwitch on the file vectors, POSIX files (OS_Path, OS_Descriptor), ADFS with format G, FatFS/exFAT, NTFS, ExtFS, UFS, RAMFS and RAM discs, software RAID, writing filing systems and block drivers, ProcFS, PipeFS, ArchiveFS, MTPFS, PrintJob:, CloudFS/SFTPFS/WebDAV, the HAL interface, SMP-safe driver modules, USB, sound (SoundStream, drivers, microphones, volume, Linux audio), video and displays, camera, GPIO, power, Wi-Fi and Bluetooth.
- [Volume 5: Networking](5-Networking/README.md): the Internet module (IPv4/IPv6, firewall, NAT, sockets as descriptors), DHCP, the Resolver and mDNS, AcornSSL on mbedTLS, ShareFS/NFS/SMB servers and clients, VNCServer, SSHServer, WireGuard, NetPrinters, and notes on writing network modules and DCI 4 drivers.
- [Volume 6: POSIX, Linux and Windows](6-POSIX-Linux-Windows/README.md): the POSIX environment, the SDK, porting Linux software, and running Linux and Windows programs.

## Conventions

- `&1F` is hexadecimal. "R1 (X1)" is RISC OS's R1, passed by native code in X1; every
  register is 64 bits wide.
- "Source:" and backquoted paths are relative to the tree's root. Sources use the RISC OS
  layout: `Sources/Kernel/c/swi` is the C file `swi`.
- Each chapter follows the classic PRM shape: Introduction, Overview, Technical details,
  Service calls, SWI calls, * Commands, Application or Programmer notes, Related.
- Every entry is marked as unchanged from RISC OS 5.30, changed from it, or new in
  RiscOS-64.
- Diagrams are Mermaid, which GitHub renders.
