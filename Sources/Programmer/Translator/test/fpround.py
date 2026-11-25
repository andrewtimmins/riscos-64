# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""IEEE 754 binary32 and binary64 by exact arithmetic, for the expected
answers of the floating point self-tests (mkVFPTest, mkFPATest): every
value is a Fraction, every result rounded once from the exact answer in
the mode asked for, so nothing here depends on a floating point unit.

Modes: 'N' nearest (ties to even), 'P' towards plus infinity, 'M'
towards minus infinity, 'Z' towards zero (IEEE 754-2008 4.3; the FPSCR's
and the FPA's RMode 0 to 3 in that order)."""

from fractions import Fraction

FORMATS = {
    # name: (exponent bits, fraction bits)
    32: (8, 23),
    64: (11, 52),
}


def decode(bits, size):
    """The value of a bit pattern: a Fraction, or 'inf', '-inf', 'nan'."""
    eb, fb = FORMATS[size]
    sign = bits >> (size - 1) & 1
    e = bits >> fb & ((1 << eb) - 1)
    f = bits & ((1 << fb) - 1)
    bias = (1 << (eb - 1)) - 1
    if e == (1 << eb) - 1:
        if f:
            return 'nan'
        return '-inf' if sign else 'inf'
    if e == 0:
        v = Fraction(f, 1 << fb) * Fraction(2) ** (1 - bias)
    else:
        v = (1 + Fraction(f, 1 << fb)) * Fraction(2) ** (e - bias)
    return -v if sign else v


def encode(value, size, mode='N', negative_zero=False):
    """value (a Fraction) rounded to the format: (bits, inexact, overflow,
    underflow), underflow as ARM detects it, tiny before rounding and
    inexact (DDI 0406C A2.7.4)."""
    eb, fb = FORMATS[size]
    bias = (1 << (eb - 1)) - 1
    emin = 1 - bias
    sign = 1 if value < 0 or (value == 0 and negative_zero) else 0
    a = abs(Fraction(value))
    if a == 0:
        return sign << (size - 1), False, False, False
    # Exponent: 2^e <= a < 2^(e+1).
    e = a.numerator.bit_length() - a.denominator.bit_length()
    if Fraction(2) ** e > a:
        e -= 1
    if Fraction(2) ** (e + 1) <= a:
        e += 1
    tiny = e < emin
    q = max(e, emin) - fb                   # the weight of the last bit kept
    scaled = a / Fraction(2) ** q
    n = scaled.numerator // scaled.denominator
    rest = scaled - n
    inexact = rest != 0
    if inexact:
        if mode == 'N':
            up = rest > Fraction(1, 2) or (rest == Fraction(1, 2) and n & 1)
        elif mode == 'P':
            up = sign == 0
        elif mode == 'M':
            up = sign == 1
        else:
            up = False
        n += up
    # n * 2^q now: normalise.
    if n >= 1 << (fb + 1):
        n >>= 1
        q += 1
    emax = bias
    biased = q + fb + bias if n >= 1 << fb else 0
    if biased >= (1 << eb) - 1:
        # Overflow: infinity or the largest finite, by mode.
        to_inf = mode == 'N' or (mode == 'P' and sign == 0) or (mode == 'M' and sign == 1)
        if to_inf:
            bits = sign << (size - 1) | ((1 << eb) - 1) << fb
        else:
            bits = sign << (size - 1) | ((1 << eb) - 2) << fb | ((1 << fb) - 1)
        return bits, True, True, False
    frac = n & ((1 << fb) - 1)
    bits = sign << (size - 1) | biased << fb | frac
    del emax
    return bits, inexact, False, tiny and inexact


def f64(x):
    return encode(Fraction(x), 64)[0]


def f32(x):
    return encode(Fraction(x), 32)[0]
