# Modern TCP in the Internet module

Andy, 15/12/2026: "let's modernise our network stack".  Sources.Networking.Internet
is our C port of the 32-bit Internet module (4.4BSD / FreeBSD 2.2 TCP).  It has
none of the TCP of the last 25 years: a 64 KB window, a 500 ms timer tick, a
200 ms delayed ACK, Reno with one retransmission per round trip, 536-byte
segments to anything off the local network.

On a LAN that does not show (the Pi 5 already runs at 100 MB/s each way), but
every round trip of delay does: measured 15/12 against this host through a
userspace-isolated delay (a network namespace with its own macvlan and netem),
the Pi 5 moves 1.6 MB/s down and 0.8 MB/s up at 40 ms, 0.6 and 0.3 at 100 ms,
0.25 and 0.1 at 100 ms with 1% loss; and a 200 MB download from a UK
server 8 ms away comes at 7.3 MB/s where this host gets 42 (64 KB a round trip).

## Rules

- RISC OS 8 is Apache 2.0: no GPL code.  Implemented from the RFCs; FreeBSD and
  OpenBSD read for behaviour; Linux only observed (as the peer), never copied.
- TCP, sockets and path MTU only.  IP fragmentation and reassembly and UDP are
  another branch's (tsfsfast); c.ip gets at most an additive hook.
- One commit per step, each with host tests in test/ and an interop check with
  this Linux host as the peer (tcpdump/tshark capture of the board's traffic).

## The steps, in order

1. **RFC 7323: window scaling, timestamps, PAWS; bigger buffers, autotuning.**
   A millisecond clock for TCP (OS_Clock, monotonic).  SYN options MSS, SACK
   permitted (accepted, used from step 2), timestamps, window scale; scale
   chosen for the largest ring.  PAWS on every segment; ts_recent kept as
   RFC 7323 5.3 says; round trips from TSecr.  Rings start at 64 KB and grow:
   the receive ring FreeBSD's way (tcp_autorcvbuf: data received in a round
   trip near the ring's size doubles it), the send ring when the peer's window
   and cwnd outgrow it; at most 4 MB each and 64 MB for all sockets together.
   SO_RCVBUF/SO_SNDBUF set by a program turn autotuning off for that ring.
   Tests: option layout and parsing, scaled windows both ways, PAWS drops an old
   segment, ring growth under a long-delay test network.

2. **RFC 2018 SACK, RFC 6675 recovery; RFC 6582 NewReno; RFC 3042 limited
   transmit.**  Receiver: up to four SACK blocks (three with timestamps), the
   newest first.  Sender: a scoreboard of SACKed ranges, IsLost, NextSeg and
   pipe from RFC 6675, one recovery per window (RecoveryPoint); the scoreboard
   cleared on a timeout (RFC 2018 8).  Peers without SACK get NewReno's partial
   ACK handling.  The first two duplicate ACKs each send a new segment.
   Tests: several losses in one window repaired in one round trip with SACK,
   NewReno repairing them one per round trip, limited transmit's segments.

3. **RFC 6298 RTO; RFC 5681 review; CUBIC (RFC 9438).**  srtt and rttvar in
   milliseconds; RTO = srtt + max(G, 4 rttvar), 1 s before a sample, at least
   200 ms (as Linux and FreeBSD), at most 60 s, doubled per backoff; 3 s once
   a SYN has been resent.  cwnd: IW10 (RFC 6928), ssthresh from FlightSize,
   slow start counting bytes acked (RFC 3465, L = 2), restart after idle.
   CUBIC the default, NewReno selectable (*InetTCP, TCP_CONGESTION).
   Tests: RTO from known samples, CUBIC's window against the RFC's formula,
   both algorithms halving/0.7-ing on loss.

4. **Delayed ACK.**  An ACK for every second full segment, otherwise within
   40 ms (a timer of its own, not the 200 ms fast timeout); at once for
   out-of-order data, a hole filled, a PSH-less window update.  Nagle and
   TCP_NODELAY checked against it.  Tests: ACK count per segment, the 40 ms
   bound, the write-write-read pattern with and without TCP_NODELAY.

5. **Path MTU discovery (RFC 1191, RFC 8201), RFC 4821 fallback; ECN (RFC 3168).**
   DF is already set on every datagram; ICMP fragmentation needed (v4) and
   Packet Too Big (v6) now lower the segment size of the connections to that
   destination (quoted sequence number checked, RFC 5927) and are remembered
   for ten minutes; the 536-byte clamp for non-local peers goes.  Black hole
   detection (RFC 4821's fallback, as FreeBSD's): after two timeouts at a big
   segment size, retry with 1200-byte segments (v4) or 1220 (v6, IPv6's
   minimum MTU less 60); back to the old size if the timeouts go on to the
   sixth regardless (not a black hole).
   ECN: answered when a peer's SYN asks for it (ECT(0) on our data, CWR/ECE
   handled, the window cut once a round trip on ECE); asking for it ourselves
   is off unless turned on (*InetTCP ecn on; "passive" is the default and
   "off" refuses it too).
   Tests: a too-big message lowering t_maxseg and resending, black hole
   fallback, the ECN handshake and reaction.

## Measured how

Each step: the host tests (gmake in test/), then on the Pi 5 against this host:
LAN both ways (*InetFetch -listen N bytes to a host sink; *InetFetch -crc from
a host HTTP source), the same at 40 and 100 ms and with 1% loss through the
delay namespace, a real download (thinkbroadband's 200MB.zip over HTTP;
*InetFetch has no HTTPS), and SSH, VNC, rd, DHCP and DNS still working.
