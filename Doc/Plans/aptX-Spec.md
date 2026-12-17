# aptX and aptX HD encoder: behavioural specification

Written 17/12/2026 for RISC OS 8 (BluetoothFull 8.8 and 9). This is the
specification half of a two-party clean room: section 15 says who wrote
it and what was read. The numeric tables are in the companion file
`Doc/Plans/aptX-Tables.txt`; this document refers to them by table
number and never repeats them in full.

An encoder that follows this document exactly produces, for the same
input, the same bytes as the reference encoders named in section 15.
Every rule below matters for that: where a rounding, a saturation or an
order of operations is stated, a different choice gives a different
stream, and an aptX sink decodes only the exact stream.


## 1. Scope

* Encoder only, for the two variants:
  * **aptX**: 4 sub-bands, 16-bit code word per channel per period of 4
    input frames (4:1 against 16-bit PCM);
  * **aptX HD**: the same structure with finer quantisers, 24-bit code
    word per channel per period (4:1 against 24-bit PCM).
* Stereo only. Both variants code exactly two channels, and the
  synchronisation scheme (section 10) works across the pair.
* The decoder is not specified, except where the encoder must know what
  the sink checks (section 10).
* The arithmetic does not depend on the sampling rate. The reference
  encoders accept 8, 16, 24, 32, 44.1 and 48 kHz; A2DP sinks use 44.1 and
  48 kHz (section 13).


## 2. Notation and arithmetic rules

All quantities are integers. Every product and sum below is exact: an
implementation needs signed 64-bit intermediates for the products marked
"wide" (they reach about 2^56), and signed 32-bit storage for every
state value.

Operations used throughout:

* **Rounded scaling** R_s(x), for s ≥ 1: the integer nearest to
  x / 2^s; when x / 2^s lies exactly half way between two integers, the
  even one. This holds for negative x as well (R_1(−1) = 0,
  R_1(−3) = −2, R_1(3) = 2, R_1(1) = 0).
* **Floor scaling** ⌊x / 2^s⌋: the largest integer not above x / 2^s
  (for negative x this rounds towards minus infinity, as an arithmetic
  right shift does).
* **32-bit wrap** W(x): the integer congruent to x modulo 2^32 that lies
  in −2^31 to 2^31 − 1. Where it is applied to a value that already fits
  it changes nothing; it is stated where the reference reduces a wider
  result to 32 bits, so that a bit-exact encoder agrees even on
  pathological input.
* **24-bit saturation** Sat(x) = the value W(x) limited to the range
  −2^23 to 2^23 − 1 (values below are replaced by −2^23, values above by
  2^23 − 1).
* **Clamp**(x, lo, hi): x limited to the range lo to hi.
* sgn(x): −1, 0 or +1 according to the sign of x.
* sgn⁺(x): −1 if x < 0, otherwise +1 (zero counts as positive).
* Bits of a signed value mean bits of its two's-complement form: "bit 0
  of −1" is 1, "the low 3 bits of −2" are 110.
* ⊕ is exclusive-or of single bits.
* "x mod 2^k" is always the non-negative remainder.


## 3. Input and grouping

### 3.1 Sample format

The encoder works on signed 24-bit samples, range −2^23 to 2^23 − 1,
for both variants.

* From 16-bit PCM p (range −32768 to 32767), the 24-bit sample is
  256 × p. This is the normal input for aptX.
* From 24-bit PCM the sample is used as it is. This is the normal input
  for aptX HD; aptX also accepts it (the low 8 bits then influence the
  result).
* RISC OS's A2DP path feeds 16-bit PCM to every codec
  (`h.a2dpcodec`), so both variants receive 256 × p there.

### 3.2 Periods

Input frames (one left and one right sample) are taken four at a time.
One such group is a **period**. In a period, each channel's samples are
x_0, x_1, x_2, x_3 in time order (x_0 earliest). Each period produces one
code word per channel.

If the input ends part way through a period, the reference encoders
complete the period with zero samples. A streaming encoder instead keeps
the 1 to 3 leftover frames and uses them first in the next call.

### 3.3 Channels

Channel 0 is left, channel 1 is right. Each channel has its own state
(section 4) and is coded independently, except for the synchronisation
step (section 10), which looks at both.


## 4. Encoder state

### 4.1 Per channel

* **QMF histories**: six sequences of the last 16 values seen, all
  values 24-bit: two for the outer split, two for the inner split of the
  lower half, two for the inner split of the upper half (section 5).
* **Code history word** V: 32 bits (section 6).
* **Dither values** D_0 to D_3 (32-bit signed, one per band) and the
  **dither parity bit** π, all recomputed every period (section 6).

### 4.2 Per channel and band

For each of the four bands b = 0 to 3:

* **Step size** Q: non-negative, below 2^23 (section 8).
* **Factor-select level** F: 0 to F_max of the band (section 8).
* **Predicted sample** P: 24-bit (section 9).
* **Zero-section prediction** Z: 24-bit; the part of P that comes from
  past reconstructed differences (section 9).
* **Previous reconstructed sample** y′: 24-bit.
* **Sign memories** s₁ (sign from the last period) and s₂ (sign from
  the period before that), each −1 or +1.
* **Pole weights** a₁ (applied to the most recent reconstructed sample)
  and a₂ (applied to the one before it), signed, below 2^23 in size.
* **Zero weights** b_0 to b_(M−1), signed, where M is the band's
  predictor order (Table 4: 24, 12, 6, 12 for bands 0 to 3 in both
  variants).
* **Difference history** h_0 to h_M: the reconstructed differences of
  the current period (h_0) and of the M periods before it (h_i is from
  i periods ago).
* Scratch for the current period: the band's **code** c, its
  **alternative code** c′ and its **error measure** ε (section 7).

### 4.3 Shared by the two channels

* **Sync counter** k: 0 to 7 (section 10).

### 4.4 Initial state and reset

Every value above is zero at the start, except the sign memories, which
are s₁ = s₂ = +1 in every band of both channels. Note that this makes
the step size Q zero in the first period, which is intended (see the
trace in section 14.4). Resetting the encoder (for example when an A2DP
stream is reconfigured or restarted) returns all of it to this state;
the sink resynchronises from the parity pattern (section 10).


## 5. QMF analysis tree

Each channel's four samples of a period are split into one sample in
each of four sub-bands by two stages of two-band splits. All six splits
use the same operation, the **half-band split**, described first.

### 5.1 The half-band split

A split owns two 16-value histories, A and B, and a pair of coefficient
sets C0 and C1 of 16 values each (Table 1 for the outer stage, Table 2
for the inner stage; C1 is C0 in reverse order). It takes two
consecutive input values, e (earlier) and l (later), and gives one low
output and one high output:

1. Append l to history A and e to history B; each history then holds
   its 16 most recent values. Number each history's positions 0 (oldest)
   to 15 (newest). Initially the histories are all zero.
2. α = Sat(R_23(the sum over i = 0 to 15 of C0[i] × A[i])) (wide sum).
3. β = Sat(R_23(the sum over i = 0 to 15 of C1[i] × B[i])) (wide sum).
4. The low output is Sat(α + β) and the high output is Sat(α − β).

So the later sample of the pair always goes through C0 and the earlier
through C1.

### 5.2 The tree

1. **Outer stage** (one split, with the Table 1 coefficients and one
   pair of histories, shared by both uses below):
   * split (e = x_0, l = x_1), giving low L_0 and high U_0;
   * then split (e = x_2, l = x_3), giving low L_1 and high U_1.
2. **Inner stage** (two separate splits, each with its own pair of
   histories, both with the Table 2 coefficients):
   * the lower inner split takes (e = L_0, l = L_1): its low output is
     band 0's sample u_0, its high output band 1's sample u_1;
   * the upper inner split takes (e = U_0, l = U_1): its low output is
     band 2's sample u_2, its high output band 3's sample u_3.

Band 0 holds the lowest frequencies. The band numbers are also the order
of the code fields in the output word (section 12).


## 6. Dither

At the start of each channel's period, before that channel is quantised,
the channel's dither is derived from its own codes of the **previous**
period (the final codes, after any synchronisation change of section 10;
all zero before the first period). Let c_0, c_1, c_2 be those codes for
bands 0, 1, 2.

1. v = (c_0 mod 4) + 4 × (bit 1 of c_1) + 8 × (bit 0 of c_2). This is a
   4-bit value.
2. Update the code history word: V becomes W(256 × v + 16 × V). (V
   moves up by 4 bits, the oldest 4 bits leave, and v enters at bits 8
   to 11; bits 0 to 7 stay zero.)
3. m = 5184443 × ⌊V / 2^7⌋, with V taken as signed (wide product).
4. δ = W(4 × m + ⌊m / 2^22⌋).
5. The band dither values are D_b = W(δ × 2^(23 − 5b)), that is δ
   scaled by 2^23, 2^18, 2^13 and 2^8 for bands 0 to 3 and reduced to 32
   bits.
6. The dither parity bit π is bit 25 of δ.

The constant 5184443 is in Table 13.


## 7. Quantiser (choosing a band's code)

This is done for each band b of the channel, with that band's tables
(Tables 5 to 8 for aptX bands 0 to 3, Tables 9 to 12 for aptX HD),
which have N rows numbered 0 to N − 1 (N = 65, 9, 3, 5 for aptX;
257, 33, 9, 17 for aptX HD). The columns used here are the decision
thresholds I and the quantiser dither weights K. Q and P are the band's
current step size and predicted sample (from the previous period), and
D is the band's dither value from section 6.

1. **Difference.** e = Sat(u_b − P). The difference is negative when
   e < 0. Its magnitude is A = the smaller of |e| and 2^23 − 1.
2. **Row search.** k is the largest row number from 0 to N − 2 for which
   Q × I[k] ≤ 2^24 × ⌊A / 16⌋ (wide products). Because I[0] is negative
   and Q is never negative, row 0 always qualifies. The thresholds rise
   strictly, so any correct search gives the same row; row N − 1 is never
   a candidate. (When Q is zero, as in the very first period, every row
   qualifies and k = N − 2.)
3. **Dither offset.** g = Sat(R_7(⌊D² / 2^32⌋)) − 2^23, which lies from
   −2^23 to −1; then t = R_23(g × K[k]) (wide product).
4. **Interval centre and width.** μ = (I[k] + I[k+1]) / 2, rounded
   towards zero (the sum is never negative, so this is the floor).
   w = I[k+1] − I[k], negated when the difference is negative.
5. **Dithered level.** r = Sat(R_32(D × w + 2^32 × Sat(μ + t))) (wide).
6. **Signed error.** E = 2^20 × A − r × Q (wide; may be negative).
7. **Error measure.** ε = |R_23(E)|. This is kept for section 10.
8. **Magnitude choice.** If E < 0 the chosen magnitude row is k − 1 and
   the alternative is k; otherwise the chosen row is k and the
   alternative is k − 1. Either may be −1.
9. **Code.** For a chosen magnitude row n, the code is n itself when the
   difference is not negative, and −1 − n (the bitwise complement of n)
   when it is negative. Apply this to both rows: the result is the code c
   and the alternative code c′. They always differ by exactly 1, so their
   bit 0 differs.

A code therefore carries the sign in its top bit and the magnitude row
in the rest, in complement form: c ≥ 0 means "positive, row c"; c < 0
means "negative, row −1 − c". A chosen row of −1 with a non-negative
difference yields c = −1, which is read later as "negative, row 0"; this
is intended and must not be special-cased.


## 8. Inverse quantiser and step size adaptation

This runs for each band after the synchronisation step of section 10,
using the band's final code c (the code actually sent). The columns used
are the thresholds I, the inverse quantiser dither weights H and the
factor-select increments T of the band's table; G is Table 3 and F_max
is the band's limit from Table 4 (&11FF, &14FF, &16FF, &15FF for bands
0 to 3, both variants).

1. **Row.** j = (c if c ≥ 0, otherwise −1 − c) + 1. It lies from 1 to
   N − 1.
2. **Base level.** q₀ = ⌊I[j] / 2⌋ (I[j] is positive for these rows),
   negated when c < 0.
3. **Dithered level.** q = Sat(R_32(2^32 × q₀ + D × H[j])) (wide), with
   the same band dither value D as in section 7.
4. **Reconstructed difference.** d = W(⌊Q × q / 2^19⌋) (wide product),
   using the step size Q from before this period's update (the same Q the
   quantiser used).
5. **Factor-select update.** F becomes
   Clamp(R_15(32620 × F + 2^15 × T[j]), 0, F_max).
6. **Step size update.** From the new F: the mantissa index is
   ⌊(F mod 256) / 8⌋ (bits 3 to 7 of F), the exponent is
   e_F = ⌊(F_max − F) / 256⌋, and the new step size is
   Q = ⌊2048 × G[mantissa index] / 2^(e_F)⌋.

The constant 32620 is in Table 13.


## 9. Predictor

This runs for each band immediately after section 8, with the band's
new reconstructed difference d. It updates the prediction P used by the
quantiser in the next period. Z, P, s₁ and s₂ at the start are the
values left from the previous period.

### 9.1 Pole weight adaptation

1. **Sign of the partial signal.** σ = sgn(d + Z), with the old Z.
2. **Sign agreements.** p₁ = σ × s₁ and p₂ = σ × s₂ (each −1, 0 or +1).
   Then shift the memories: s₂ takes the old s₁, and s₁ becomes sgn⁺(σ)
   (so a zero sign is remembered as +1).
3. **Cross term.** γ₀ = Clamp(R_1(−p₁ × a₁), −2^20, 2^20), using the
   old a₁. Then γ = 256 × ⌊γ₀ / 16⌋ (γ₀ is rounded down to a multiple of
   16 and scaled by 16).
4. **Lag-2 weight.** a₂ becomes
   Clamp(R_8(254 × a₂ + 2^23 × p₂ + γ), −3 × 2^20, 3 × 2^20).
5. **Lag-1 weight.** With λ = 15 × 2^18 − a₂ (using the new a₂, so λ is
   always positive), a₁ becomes Clamp(R_8(255 × a₁ + 3 × 2^22 × p₁),
   −λ, λ).

### 9.2 Pole part of the prediction

6. **Reconstructed sample.** y = Sat(d + P), with the old P.
7. **Pole part.** φ = Sat(⌊(a₂ × y′ + a₁ × y) / 2^22⌋) (wide), using the
   new weights, the previous reconstructed sample y′ and this period's y.
   Then y′ becomes y.

### 9.3 Zero part of the prediction

8. **History.** Shift the difference history by one period and put d in
   as h_0, so that h_i is the reconstructed difference from i periods
   ago, for i = 0 to M (older values fall off; initially all zero).
9. **Zero weight adaptation.** With ζ = 2^23 × sgn(d), each weight b_i,
   for i = 0 to M − 1, becomes b_i − R_8(b_i − sgn⁺(h_(i+1)) × ζ). Weight
   b_i is thus driven by the product of the current difference's sign and
   the sign of the difference i + 1 periods ago, with a leak of 1/256 per
   period. When d is zero each weight just decays.
10. **Zero part.** Z = Sat(⌊(the sum over i = 0 to M − 1 of b_i × h_i) / 2^22⌋) (wide sum),
    using the new weights. Note that weight b_i multiplies h_i (i periods
    ago, h_0 being the current d), while it was adapted from the sign of
    h_(i+1).
11. **Prediction.** P = Sat(φ + Z).

The constants 254, 255, 2^23, 3 × 2^22, 3 × 2^20, 15 × 2^18 and 2^20 are
repeated in Table 13.


## 10. Parity and synchronisation

The sink finds the start of the stream, and the boundary between the
left and right words, from a parity pattern that the encoder imposes.

### 10.1 Channel parity

For one channel, with its four band codes c_0 to c_3 and its dither
parity π of this period, the **channel parity** is
ρ = π ⊕ (bit 0 of c_0) ⊕ (bit 0 of c_1) ⊕ (bit 0 of c_2) ⊕ (bit 0 of c_3).

### 10.2 The rule

Over both channels, the combined parity ρ_left ⊕ ρ_right must be 1 in
every eighth period and 0 in all others. Precisely, with the sync
counter k:

1. After both channels have been quantised (section 7), compute the
   combined parity Φ from their codes.
2. The target is τ = 1 if k = 7, otherwise τ = 0. Then k becomes
   (k + 1) mod 8.
3. If Φ ≠ τ, exactly one code is replaced by its alternative: among the
   eight bands of the two channels, take the one with the smallest error
   measure ε, examining them in this order: right channel bands 1, 2, 0,
   3, then left channel bands 1, 2, 0, 3, and keeping the first one found
   when several share the smallest value. Its code c is replaced by its
   alternative c′. Because c′ differs from c in bit 0, Φ then equals τ.
4. Nothing else of the chosen band changes (its ε and the other bands
   are untouched); the replaced code is the one sent, the one the inverse
   quantiser and predictor use (sections 8 and 9), and the one the dither
   of the next period is derived from (section 6).

Since k starts at 0, the periods with combined parity 1 are periods 7,
15, 23 and so on, counting the first period as 0.

### 10.3 What the sink does

A sink recomputes each channel's dither from the codes it receives, so it
knows π. The word carries ρ in place of bit 0 of c_3 (section 12); the
sink recovers bit 0 of c_3 as π ⊕ ρ ⊕ (bit 0 of c_0) ⊕ (bit 0 of c_1) ⊕
(bit 0 of c_2). It then checks that the combined parity follows the
one-in-eight pattern; if it does not, it is misaligned and searches for
the alignment where it does. A sink that loses the pattern treats the
stream as out of step until it finds it again.


## 11. Order of work in one period

The results depend on this order.

1. For the left channel, then the right channel (the two are
   independent here):
   1. run the QMF tree on its four samples (section 5);
   2. derive its dither from its previous codes (section 6);
   3. quantise bands 0 to 3 (section 7), keeping c, c′ and ε for each.
2. Apply the synchronisation rule across both channels (section 10.2).
3. For the left channel, then the right channel:
   1. for bands 0 to 3, run the inverse quantiser and step size
      adaptation (section 8) and then the predictor (section 9) with the
      final code;
   2. compute the channel parity ρ from the final codes (section 10.1);
   3. form and emit the channel's code word (section 12).


## 12. Output words and stream

### 12.1 aptX word (16 bits per channel)

| Bits (15 is the most significant) | Content |
|---|---|
| 15 and 14 | bits 2 and 1 of c_3 |
| 13 | the channel parity ρ (in place of bit 0 of c_3) |
| 12 and 11 | bits 1 and 0 of c_2 |
| 10 to 7 | bits 3 to 0 of c_1 |
| 6 to 0 | bits 6 to 0 of c_0 |

Code widths B (Table 4): 7, 4, 2 and 3 bits for bands 0 to 3. Each code
fits its field: for N rows the codes range from −(N − 1) to N − 2, the
B-bit two's-complement range.

### 12.2 aptX HD word (24 bits per channel)

| Bits (23 is the most significant) | Content |
|---|---|
| 23 to 20 | bits 4 to 1 of c_3 |
| 19 | the channel parity ρ (in place of bit 0 of c_3) |
| 18 to 15 | bits 3 to 0 of c_2 |
| 14 to 9 | bits 5 to 0 of c_1 |
| 8 to 0 | bits 8 to 0 of c_0 |

Code widths B: 9, 6, 4 and 5 bits for bands 0 to 3.

### 12.3 Byte order and stream

Each word is written most significant byte first. Each period gives the
left word followed by the right word: 4 bytes for aptX, 6 bytes for
aptX HD. There is no header, length or padding in the coded stream
itself; it is simply the periods in order.

Bit rates: aptX 352.8 kbit/s at 44.1 kHz and 384 kbit/s at 48 kHz;
aptX HD 529.2 and 576 kbit/s.


## 13. A2DP signalling

### 13.1 Codec identity

Both are A2DP vendor-specific codecs (A2DP 1.3/1.4, section 4.7: Media
Codec Type &FF). The Codec Information Elements start with a 4-octet
Vendor ID and a 2-octet Vendor Specific Codec ID, both least significant
octet first:

| Codec | Vendor ID (company) | Codec ID | Octets as sent |
|---|---|---|---|
| aptX | &0000004F (APT Licensing Ltd.) | &0001 | 4F 00 00 00 01 00 |
| aptX HD | &000000D7 (Qualcomm Technologies International) | &0024 | D7 00 00 00 24 00 |

These are the numbers already reserved in `h.a2dpcodec` on tbtfull.

### 13.2 Capability and configuration octets

After the IDs:

* **aptX**: one octet. Bits 7 to 4 are sampling frequencies: bit 7
  16 kHz, bit 6 32 kHz, bit 5 44.1 kHz, bit 4 48 kHz. Bits 3 to 0 are the
  channel mode: bit 1 stereo, bit 0 mono (bits 3 and 2 unused, zero).
* **aptX HD**: the same octet, followed by 4 reserved octets, all zero.

In a capability (Get Capabilities, or our SEP's advertisement) several
bits may be set: our source advertises 44.1 and 48 kHz, stereo, octet
&32. In a configuration (Set Configuration) exactly one frequency bit and
the stereo bit are set: &22 for 44.1 kHz or &12 for 48 kHz. This encoder
does not do mono, so a sink offering only mono is not configured for
aptX.

Lengths of the Media Codec capability (LOSC): aptX 9 octets (media type,
codec type, 4 + 2 ID octets, 1 octet); aptX HD 13 octets (the same plus
4 reserved).

### 13.3 Transport

* Each media packet carries whole periods (4 bytes each for aptX,
  6 for aptX HD), as many as fit the L2CAP MTU after any header.
* aptX HD packets start with the 12-byte RTP header, as SBC's do, with
  no further payload header. Classic aptX packets, as sent by common
  sources, carry the coded stream with no RTP header at all. This is from
  general knowledge of deployed sources, not from a document read for
  this specification: the implementer must confirm both against a real
  sink before relying on them (no aptX sink is on Andy's desk, per
  BluetoothFull 9).


## 14. Test vectors

All vectors are stereo and 44100 frames long (11025 periods), encoded
from the initial state. Each was produced three independent ways with
identical results (section 15.3).

### 14.1 Input signals

The 24-bit sample values given to the encoder (section 3.1) are, for
frame n = 0, 1, 2 and so on:

* **Silence**: every sample 0, both variants.
* **1 kHz sine**: with θ = 2π × 1000 × n / 44100,
  * aptX: left = 256 × round(16000 × sin θ), right =
    256 × round(8000 × cos θ);
  * aptX HD: left = round(4000000 × sin θ), right =
    round(2000000 × cos θ).
  "round" is to the nearest integer; no value in these 44100 frames lies
  within 0.0001 of a half, so double precision is ample and the tie rule
  does not matter.
* **White noise** from a 32-bit linear congruential generator: start
  with X = 1; for each new sample first set
  X = (1664525 × X + 1013904223) mod 2^32. Samples are taken in the order
  left of frame 0, right of frame 0, left of frame 1, and so on.
  * aptX: take ⌊X / 2^16⌋ as a signed 16-bit value (subtract 65536 if it
    is 32768 or more), then multiply by 256.
  * aptX HD: take ⌊X / 2^8⌋ as a signed 24-bit value (subtract 2^24 if it
    is 2^23 or more).

Check values, the first eight frames as (left, right):

* aptX sine: (0, 2048000), (581632, 2027264), (1151488, 1965312),
  (1697792, 1863680), (2210048, 1724416), (2677248, 1549824),
  (3090432, 1344256), (3440640, 1111040).
* aptX HD sine: (0, 2000000), (567977, 1979735), (1124444, 1919350),
  (1658125, 1820070), (2158203, 1683906), (2614545, 1513618),
  (3017903, 1312656), (3360104, 1085093).
* aptX noise: (3966976, 6195200), (−8317440, −4951296),
  (847872, 6199296), (−3779072, −7446016), (276480, −6052608),
  (4201728, 7086080), (−6867200, −2735872), (3943680, −321536).
* aptX HD noise: (3967065, 6195333), (−8317439, −4951238),
  (847981, 6199489), (−3778851, −7445921), (276710, −6052448),
  (4201872, 7086323), (−6867079, −2735800), (3943919, −321352).

### 14.2 First 32 periods

Each entry is "period: left word, right word", words in hexadecimal as
the 16-bit or 24-bit values of section 12 (the bytes in the stream are
these digits in the same order).

**Silence, aptX**

```
 0: 4BBF 4BBF    1: E000 E000    2: C07F C07F    3: F87F F87F
 4: 207F 207F    5: 1F80 1F80    6: 0000 0000    7: 007F 27FF
 8: 3800 27FF    9: 0780 07FF   10: 3FFF 2000   11: 0000 187F
12: 2780 387F   13: 2000 27FF   14: 187F 0780   15: 207F 0000
16: 187F 1F80   17: 007F 0780   18: 1F80 0000   19: 387F 2000
20: 387F 3800   21: 387F 3800   22: 2000 3800   23: 207F 1F80
24: 2000 2000   25: 007F 0780   26: 1800 0000   27: 1800 1800
28: 207F 2780   29: 207F 3F80   30: 0000 1800   31: 1800 3F80
```

**Silence, aptX HD**

```
 0: 73BEFF 73BEFF    1: F80000 F80000    2: F001FF F001FF    3: FF81FF FF81FF
 4: 0801FF 0801FF    5: 07FE00 07FE00    6: 087E00 087E00    7: 07FE00 0F8000
 8: 0F8000 080000    9: 0F8000 080000   10: 000000 07FE00   11: 080000 0F8000
12: 080000 080000   13: 080000 0F8000   14: 000000 07FE00   15: 080000 007E00
16: 000000 007E00   17: 000000 07FE00   18: 000000 07FE00   19: 000000 07FE00
20: 000000 078000   21: 000000 000000   22: 000000 007E00   23: 000000 080000
24: 000000 000000   25: 000000 007E00   26: 000000 000000   27: 000000 07FE00
28: 000000 078000   29: 000000 07FE00   30: 000000 078000   31: 000000 080000
```

**1 kHz sine, aptX**

```
 0: 4BBF 4BBF    1: E000 207F    2: D800 07FF    3: D800 4C5A
 4: 2C52 B427    5: 4C7F 9239    6: 13FA 4BC0    7: ACA1 943E
 8: 50C0 93C3    9: 8B3F 8CB6   10: 6C40 B3C8   11: 6C3F B5BF
12: B1BF 6EBC   13: 4F3F 979A   14: 903C 4FF4   15: 6822 D7DB
16: F787 2FD6   17: 106A C7DB   18: 37DC E068   19: 205D EFFB
20: EFE5 2791   21: 2FF5 381C   22: 280A F81D   23: 0796 2016
24: C01A 1809   25: F817 37F7   26: D80C 1FEB   27: D87A DFE7
28: 1FEF C86A   29: D86A C073   30: E06A EF82   31: 0071 E78D
```

**1 kHz sine, aptX HD**

```
 0: 73BEFF 73BEFF    1: F80000 0801FF    2: F78000 007FFF    3: FFFE00 7BC571
 4: 0BC14F AC4497    5: 6A41E8 9C26EB    6: F43DE6 633F01    7: 83CC8B ED40FB
 8: 7D1300 8DBD0B    9: A232FF 93C8E6   10: 724100 843B1C   11: 7BC4FF 8C5EFF
12: D522FF 116EF5   13: 3970FF DF7E6D   14: FF04F4 1801CF   15: 07FA99 FFFD67
16: FFFC29 FF8152   17: 0781A7 00036E   18: 087D6C F87DA1   19: 07836F F07BEE
20: 07F992 F00248   21: 0FFFD3 F80076   22: 0FFE28 0F8278   23: 087A60 F7FE5D
24: F80271 FFFE23   25: 00005F F7FFD9   26: 007E32 F7FFAE   27: FFFFEF F87F9B
28: 0F81C0 F87FA7   29: 07FFA6 F781CE   30: 07FFA9 F7800A   31: 0001C6 F87E35
```

**White noise, aptX**

```
 0: 4BBF 4BBF    1: 07FF 07FF    2: 4FF8 0FFF    3: 6C66 6C54
 4: 53CE 53BB    5: B23B A9AE    6: AC3D AC40    7: 53C1 733C
 8: 8C3E 8BFC    9: 53C4 55C2   10: 8E3A 8BBE   11: 53C5 53B6
12: 8A52 8C44   13: 6DEC 7285   14: 53EE 482F   15: 76BB 52C8
16: AE0A 6D18   17: 4904 4E95   18: B7A1 7625   19: 6D80 AF6D
20: 6E87 6EAA   21: 76D9 AE5D   22: 5697 509C   23: 2F9D 0D9F
24: 0DF0 C994   25: CD6C 8E79   26: F657 3197   27: EEEF E897
28: CEFA 166B   29: EFE2 F0E9   30: C815 171C   31: 776B 0E0D
```

**White noise, aptX HD**

```
 0: 73BEFF 73BEFF    1: 007FFF 007FFF    2: 63FFE3 03FFFF    3: 7BC399 7BC14A
 4: 7C3D30 7C3EF3    5: 84A6F2 829AB5    6: 93C0F6 83C102    7: 7C3F02 7436F2
 8: 8BC0FA 8BB9EE    9: 7C3D0C 7C5304   10: 8362EC 83BEFD   11: 4C3F0D 7C3AE9
12: A2274D B2410E   13: 4157B6 F5AA1B   14: 4D37BA 2AFCC6   15: 1664F2 2FB31D
16: C1DC26 07D665   17: 2A1813 296C58   18: A7F486 26DCA0   19: 11D605 C7F3B2
20: 586A1C 39E8AE   21: 36E76D B1E774   22: 3F6A5F 3F9074   23: 01FC74 195881
24: 08D7C6 E89654   25: D953B1 B9E7E4   26: F7E35A 10185D   27: F963BD DF8E60
28: E269E9 065DAA   29: E00189 F50DA3   30: C18858 17EE72   31: 4F71AC 01E23A
```

### 14.3 Whole-stream checks

CRC-32 as used by zip and PNG (reflected polynomial &EDB88320, initial
value &FFFFFFFF, final value inverted) over the output byte stream: the
first 1024 periods (4096 bytes for aptX, 6144 for aptX HD) and all 11025
periods (44100 and 66150 bytes).

| Vector | First 1024 periods | All 11025 periods |
|---|---|---|
| Silence, aptX | 8FA647AD | 48B35BD9 |
| Silence, aptX HD | BBAE5A9B | 1074F184 |
| 1 kHz sine, aptX | 9533D180 | F8B112F7 |
| 1 kHz sine, aptX HD | C9E0BF19 | CADA9A41 |
| White noise, aptX | EA7E3D88 | 038AE854 |
| White noise, aptX HD | E0E1D8DF | 75EF863D |

### 14.4 State trace for debugging (1 kHz sine, aptX)

Values after the whole period has been processed (sections 5 to 12).
Columns: band; u = QMF output (section 5); D = band dither (section 6,
hexadecimal 32-bit); c = final code; ε = error measure (section 7);
d = reconstructed difference (section 8); Q and F after the update;
P and Z after the predictor update; a₁ and a₂ after the update. For each
channel, V and π are those derived at the start of the period.

Period 0, left and right identical: V = &00000000, π = 0.

| Band | u | D | c | ε | d | Q | F | P | Z | a₁ | a₂ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0 | &00000000 | 63 | 0 | 0 | 130 | 522 | 0 | 0 | 0 | 0 |
| 1 | 0 | &00000000 | 7 | 0 | 0 | 16 | 521 | 0 | 0 | 0 | 0 |
| 2 | 0 | &00000000 | 1 | 0 | 0 | 1 | 136 | 0 | 0 | 0 | 0 |
| 3 | 0 | &00000000 | 3 | 0 | 0 | 4 | 262 | 0 | 0 | 0 | 0 |

Words: 4BBF 4BBF (combined parity 0, no substitution).

Period 1, left channel: V = &00000F00, π = 0.

| Band | u | D | c | ε | d | Q | F | P | Z | a₁ | a₂ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 0 | &E6800000 | 0 | 0 | 0 | 122 | 499 | 0 | 0 | 0 | 0 |
| 1 | 0 | &FF340000 | 0 | 0 | 1 | 15 | 505 | 0 | 0 | 49152 | 32768 |
| 2 | 0 | &9FF9A000 | 0 | 0 | 0 | 1 | 102 | 0 | 0 | 0 | 0 |
| 3 | 0 | &14FFCD00 | −1 | 0 | −1 | 3 | 253 | 0 | 0 | −49152 | −32768 |

Period 1, right channel: V = &00000F00, π = 0.

| Band | u | D | c | ε | d | Q | F | P | Z | a₁ | a₂ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | −1 | &E6800000 | −1 | 0 | −2 | 122 | 499 | 0 | 0 | −49152 | −32768 |
| 1 | −1 | &FF340000 | 0 | 0 | 1 | 15 | 505 | 0 | 0 | 49152 | 32768 |
| 2 | 2 | &9FF9A000 | 0 | 0 | 0 | 1 | 102 | 0 | 0 | 0 | 0 |
| 3 | 2 | &14FFCD00 | 0 | 0 | 0 | 3 | 253 | 0 | 0 | 0 | 0 |

Words: E000 207F.

Period 100, left channel: V = &DC884700, π = 1.

| Band | u | D | c | ε | d | Q | F | P | Z | a₁ | a₂ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1457108 | &4D800000 | 11 | 269 | 131817 | 547584 | 3603 | 2364652 | 1553892 | 2255640 | −985573 |
| 1 | 56 | &626C0000 | 0 | 1 | 36 | 224 | 1492 | 12 | 2 | 775413 | −172964 |
| 2 | 96 | &13136000 | −1 | 1 | −34 | 189 | 1939 | 7 | −3 | 1811105 | −449726 |
| 3 | −30 | &A8989B00 | −1 | 2 | −25 | 90 | 1413 | 2 | 1 | −334273 | 205105 |

Period 100, right channel: V = &0EB90F00, π = 1.

| Band | u | D | c | ε | d | Q | F | P | Z | a₁ | a₂ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1251584 | &A3800000 | 14 | 789 | 97148 | 347392 | 3433 | 619657 | 277941 | 2202559 | −910150 |
| 1 | −38 | &F51C0000 | −1 | 5 | −40 | 403 | 1706 | −4 | 0 | 439131 | 272504 |
| 2 | −30 | &4FA8E000 | −1 | 3 | −17 | 206 | 1973 | −34 | −21 | 981557 | 60364 |
| 3 | −20 | &5A7D4700 | −1 | 3 | −8 | 158 | 1620 | −17 | −13 | 185550 | 332309 |

Words: D80B DF8E.

Worked check of period 0 (any encoder should reproduce this by hand):
Q is 0, so every row qualifies and k = N − 2 (63, 7, 1, 3); D is 0, so
r = Sat(μ + t) with t = R_23(−2^23 × K[k]) and E = 2^20 × 0 − r × 0 = 0,
which is not negative, so the chosen rows are 63, 7, 1, 3 and the codes
equal them. Each channel's parity is 0 ⊕ 1 ⊕ 1 ⊕ 1 ⊕ 1 = 0; the combined
parity 0 matches τ = 0 (k was 0). The aptX word is then (bits 2 and 1 of
3 = 01) then ρ = 0, then 01, 0111, 0111111: binary 0100 1011 1011 1111 =
&4BBF. Band 0's inverse quantiser takes row j = 64 (T = 522), so
F = R_15(0 + 522 × 2^15) = 522; the mantissa index is
⌊(522 mod 256) / 8⌋ = 1 (G = 2093), the exponent ⌊(4607 − 522) / 256⌋ =
15, and Q = ⌊2048 × 2093 / 2^15⌋ = 130.


## 15. Clean-room record

### 15.1 Who wrote this

This specification and `aptX-Tables.txt` were written on 17/12/2026 by
an AI agent (Claude, acting as the specification writer) that read the
LGPL sources listed below. It wrote no encoder code and no pseudo-code.
The only programs it wrote were test harnesses on the build machine,
outside the tree, to run the reference encoders (one of them compiled
FFmpeg's unmodified aptX routines with stand-ins for FFmpeg's headers
and printed their state) and record their output and state for section
14; none of that is in the tree or in this branch.

The behaviour is described in our own words, notation and structure.
No comments, identifier names, function boundaries or code layout were
taken from the sources. The numeric tables were taken as numbers only,
by Andy's ruling (17/12/2026, given through the coordinator), with their
provenance stated at the top of `aptX-Tables.txt`.

### 15.2 Rule for the implementer

The implementer of the RISC OS aptX encoder works from this document and
`aptX-Tables.txt` only. The implementer must not read, search, copy or
translate FFmpeg's aptX files (aptx.c, aptx.h, aptxenc.c, aptxdec.c),
libfreeaptx or openaptx (source or disassembly), or any other aptX
implementation, and must not ask the specification writer for code.
Questions go back to the specification writer as questions about
behaviour, and the answers are added to this document. Testing against
the vectors of section 14 is allowed and expected; running a reference
binary on the build machine to produce further vectors is allowed only
for the specification writer.

### 15.3 Sources read

* FFmpeg 6.1.6 release tarball (`/projects/riscos-64/ports-cache/
  ffmpeg-6.1.6.tar.xz`), LGPL 2.1 or later: libavcodec/aptx.c,
  libavcodec/aptx.h, libavcodec/aptxenc.c, libavcodec/aptxdec.c, and,
  for the exact meaning of their arithmetic helpers, libavutil/common.h,
  libavutil/macros.h and libavcodec/mathops.h.
* libfreeaptx 0.1.1 (Ubuntu package libfreeaptx0 0.1.1-2build1),
  LGPL 2.1 or later: only the installed shared library was on this
  machine, no source. It was not read; it was run through its public
  entry points as an independent reference, and its output was identical
  to the FFmpeg 6.1.6 source and to the system libavcodec 6.1.1 (run
  through GStreamer's avenc_aptx and avenc_aptx_hd) for all six vectors
  over all 11025 periods.
* RISC OS tree, branch tbtfull: `Doc/Plans/BluetoothFull.md` (sections 8
  and 9) and `Sources/HWSupport/Bluetooth/work/inc/a2dpcodec.h` (the IDs
  reserved for aptX and aptX HD).
* The A2DP specification's vendor codec format (section 13): no copy of
  the A2DP specification was found on this machine. Section 13 is from
  general knowledge of A2DP 1.3/1.4 section 4.7 and of deployed stacks,
  and agrees with the IDs already reserved in `h.a2dpcodec`; the
  capability octet layout and the transport notes are to be confirmed by
  the implementer against the published A2DP specification and a real
  sink.
* Papers and patents on aptX (4-band QMF, backward-adaptive ADPCM): a
  search of this machine found none, so none was used or is cited. The
  description of the scheme's shape in section 1 is general knowledge;
  all detail comes from the sources above.
