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
# compare.py: two raw I420 files of width x height pictures, picture by
# picture.  Prints how many pictures differ, how many samples, the largest
# difference and the worst PSNR; fails if any picture's PSNR is below
# MIN_DB or more than MAX_PART of its samples differ.  Bit-exact streams
# pass with "0 pictures differ"; OpenH264's known rounding differences
# from FFmpeg (a few samples off by 1 or 2 in a B picture, VDecSoft's
# test notes) pass and are reported.
#
#   compare.py ours.i420 reference.i420 width height
import math, sys

MIN_DB = 50.0
MAX_PART = 0.001

ours, ref = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read()
w, h = int(sys.argv[3]), int(sys.argv[4])
size = w * h + 2 * ((w + 1) // 2) * ((h + 1) // 2)
if len(ours) != len(ref) or len(ours) % size:
    sys.exit('compare: %d bytes against %d (%d a picture)' % (len(ours), len(ref), size))
bad = samples = worst_diff = 0
worst_db = 99.0
fail = False
for at in range(0, len(ours), size):
    a, b = ours[at:at + size], ref[at:at + size]
    if a == b:
        continue
    bad += 1
    diffs = [abs(x - y) for x, y in zip(a, b) if x != y]
    samples += len(diffs)
    worst_diff = max(worst_diff, max(diffs))
    db = 10 * math.log10(255 * 255 * size / sum(d * d for d in diffs))
    worst_db = min(worst_db, db)
    if db < MIN_DB or len(diffs) > MAX_PART * size:
        fail = True
print('compare: %d of %d pictures differ, %d samples, by %d at most, worst %.1f dB'
      % (bad, len(ours) // size, samples, worst_diff, worst_db))
sys.exit(1 if fail else 0)
