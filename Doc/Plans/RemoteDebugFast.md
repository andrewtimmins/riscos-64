# RemoteDebug fast transfers (10/12/2026)

Andy: "we need to review this rd tool and create a faster protocol!"  Transfers ran at
about 1 MB/s (`rd shot`: 8294456 bytes in 8.5 s, 953 KB/s); a Pinebook install over Wi-Fi took
about an hour.

## Findings: the old path, read in the code (Sources/Programmer/RemoteDebug c/net, Tools/pi/rd)

The wire protocol was not the problem. PUT and GET were already raw bytes over TCP with no
escaping, no hex or base64, one header line, no per-chunk acknowledgement and a CRC-32 at the
end. The host (Python) sent the file with one `sendall` and had TCP_NODELAY. The costs were in
the module and in one request per file:

1. Disc and network took turns. One worker did both: it received up to 16 KB (CHUNK, a
   recv into `inbuf`, then a memcpy), gathered 256 KB, and wrote it with OS_GBPB while the socket
   was not read. A card's 256 KB write is tens of milliseconds, in which the 64 KB window
   filled and the sender stopped. A GET read 256 KB and then sent it 16 KB at a time through
   `out`, with another memcpy and a stop while it read.
2. The worker gave up after BURST (2 cs) and waited for the next wake, and the 16 KB
   socket-sized steps meant many Socket_Recv/Socket_Send SWIs per megabyte.
3. CRC-32 was one table lookup a byte (about 8 cycles a byte), done on the network worker.
4. The module's sockets did not set TCP_NODELAY: a reply or a final short segment waited for
   the host's delayed ACK (tens of ms) once per file. That is invisible on one big file and
   ruinous for 2000 small ones.
5. Per file: a connection or a round trip, a 256 KB malloc, four or five SWIs, and a console
   note. rdtree ran one `rd` process (a new TCP connection, a new Python) for every file.
6. `shot` sent the 8 MB sprite uncompressed. A desktop is flat colour and repeated rows.
7. Not causes: encoding, escaping (ZMODEM is only the serial path), per-chunk OS_File or open
   (one open a file), host Python overhead (50 MB is 50 crc32 calls), socket buffers (the
   Internet module's receive ring has been 64 KB, the most a window can say without window
   scaling, since 06/12).

## Design

Same port, same line protocol; every old request is unchanged, so an old rd works with the new
module and the new rd falls back (it sends `HELLO 2`; an old module answers `ERR &4B0 Unknown
request`).

Module (c/net, c/lz4, c/zmodem):
- A second worker, "RemoteDebugDisc", does the file side. Each connection has two 1 MB buffers.
  PUT: the network worker receives straight into one (Socket_Recv into the buffer, no copy)
  while the disc worker writes the other and takes its CRC. GET: the disc worker reads ahead
  into one while the network worker sends the other straight from the buffer. Files up to
  256 KB, and a machine where the worker will not start, are done by the network worker alone.
- Hardware CRC-32 (the CRC32X/CRC32B instructions; table fallback if ID_AA64ISAR0_EL1 says
  none): the same zlib polynomial, so rd's CRCs are unchanged.
- TCP_NODELAY on accepted sockets.
- New requests: `HELLO`, `MKDIR`, `LIST <dir>` (kind, length, load, exec, attributes, type, name),
  `GETR <path> <offset>` (resume), `SHOTZ` (the screenshot as LZ4 block frames, compressed
  on the disc worker), `PUT` takes `load= exec= attr=` after the length, and `STAT` adds load,
  exec and attributes after the three values an old rd reads.
- Unchanged: the allow-list, the refusal of program starts (that is in rd's `cmd`, and the
  module still runs commands as before), and the temporary-name-then-rename of a PUT over an
  existing file (type, attributes and owner kept). A new file is written at its own name, as
  before. A connection that goes mid-PUT has its half-written replacement deleted.

rd:
- Big reads, 4 MB socket buffers, CRC while streaming, receive straight into the file.
- `putdir` / `getdir`: a whole tree in one connection, requests pipelined (a sender thread
  writes while the main thread reads the answers; the module takes one request, answers it,
  and only then reads the next, so nothing is lost and nothing deadlocks). Types ride on the
  names as `,xxx` (and `,load-exec` for untyped files), as rdtree and rdpull already did; an
  ELF or executable `#!` file is `&E1F`; `.` and `/` swap; non-default attributes go in
  `.rdattrs`. This is used instead of a tar stream because it needs no unpacker on the board
  and keeps every file's own checksum and error. rdtree now calls it.
- put and get retry on a dropped connection (RD_RETRIES, default 3); get resumes from its
  `.part` when the remote file's length, load and exec are unchanged. A put restarts, since a
  half put leaves nothing (temporary name).
- `RD_OLD=1` forces the old requests (for timing and testing).

Not done: parallel connections (one pipelined stream already fills the link; the module has
one network worker), a resumable put.

## Tests
- `gmake -C Sources/Programmer/RemoteDebug hosttest`: the LZ4 compressor against a decoder.
- `python3 Tools/pi/test_rd.py`: rd against a fake old and new RemoteDebug (round trips, retry
  and resume, name and type mapping, attributes, old and new on the wire).
- On the machine (QEMU for correctness, a board for speed): see Results.

## Results

Measured 10/12/2026 on the Pinebook Pro (172.16.10.141), host rd on Wi-Fi, old module then the
new one loaded from $.Scratch with *RMKill/*RMLoad (the installed module and the board's boot
are untouched; a reboot returns to the old one). Same files both times (a 50 MB random file, a
tree of 2000 files of 100 B to 20 KB in 41 directories, 11.2 MB, and the 1920 by 1080 screen).

| | before (old rd, old module) | after (new rd, new module) |
|---|---|---|
| put 50 MB | 84.8 s, 604 KB/s | 49.2 s, 1041 KB/s |
| get 50 MB | 52.0 s, 984 KB/s | 57.9 s, 885 KB/s |
| shot (1920x1080, 8.29 MB) | 8.9 s, 910 KB/s | 5.1 s (4.0 MB on the wire, 2.1 times smaller) |
| tree of 2000 files, put | about 410 s (rdtree: one rd process a file, 0.2 s each, measured on 50 files) | 57.4 s |
| tree of 2000 files, get | one rd process a file (rdpull) | 5.8 s |

**These do not show the protocol's ceiling.** The link was the limit: the host and the board
were both on Wi-Fi (2.4 GHz, -77 dBm; ping 2 to 50 ms, 40% loss in one run), which carries about
1 MB/s whatever is sent over it. The Pinebook's wired dock was not connected and the Pi was away,
so no wired number could be taken. The module-side changes (disc worker overlap, no copies,
hardware CRC) matter where the link is faster than the disc or the CPU, which Wi-Fi never is;
they are in and verified correct on the board, not yet measured fast. What the Wi-Fi numbers do
show: the 2000-file tree is 7 times faster (one connection, no process and handshake a file,
TCP_NODELAY) and a screenshot is about 1.7 times faster; each small file still costs about
25 ms on the board (200 empty files: 5.1 s), which is the filing system's create and the lossy
link, not the protocol.

Best next step for Wi-Fi installs, where 1 MB/s is the ceiling: compress what goes over it. Most
of an install is ELF and text, which deflate to a third. That needs an inflate in the module and
a compressed PUT (frames as SHOTZ's, deflate on the host with zlib); it is not built.
LZ4 does the screen (2.1 times) but a screen is busy; the Python decoder is too slow for
general get.
