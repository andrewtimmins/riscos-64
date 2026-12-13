#!/usr/bin/env python3
#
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
#
# psnr.py: decoded pictures against the source, both raw I420 of width x
# height: the number of pictures must match, and the mean luma PSNR be
# at least MIN dB and no picture's below MIN - 6.
#
#   psnr.py decoded.i420 source.i420 width height MIN
import math, sys

dec, src = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read()
w, h, least = int(sys.argv[3]), int(sys.argv[4]), float(sys.argv[5])
size = w * h * 3 // 2
if len(dec) != len(src):
    sys.exit('psnr: %d pictures decoded of %d' % (len(dec) // size, len(src) // size))
dbs = []
for at in range(0, len(src), size):
    a, b = dec[at:at + w * h], src[at:at + w * h]
    se = sum((x - y) * (x - y) for x, y in zip(a, b))
    dbs.append(99.0 if se == 0 else 10 * math.log10(255 * 255 * w * h / se))
mean = sum(dbs) / len(dbs)
print('psnr: %d pictures, luma %.1f dB mean, %.1f worst' % (len(dbs), mean, min(dbs)))
sys.exit(0 if mean >= least and min(dbs) >= least - 6 else 1)
