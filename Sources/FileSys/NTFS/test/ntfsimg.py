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

"""Small changes to an NTFS image made by mkntfs and ntfscp, for what
ntfs-3g's tools will not make on their own (ntfstest): a directory, a
compressed file, a reparse point.  Each is a change to one MFT record (or
an index entry), made with the record's fixups taken off and put back.
ntfs-3g's own ntfsls, ntfscat and ntfsinfo then read the result, so the
images the driver is tested against are ones another reader agrees with.
"""

import struct

class Image:
    def __init__(self, path):
        self.path = path
        self.f = open(path, 'r+b')
        boot = self.read(0, 512)
        assert boot[3:11] == b'NTFS    '
        bps = struct.unpack_from('<H', boot, 11)[0]
        spc = boot[13]
        self.cluster = bps * spc
        self.mft_lcn = struct.unpack_from('<Q', boot, 48)[0]
        c = struct.unpack_from('<b', boot, 64)[0]
        self.record = c * self.cluster if c > 0 else 1 << -c
        rec0 = self.fixed(self.read(self.mft_lcn * self.cluster, self.record))
        self.mft_runs = []
        for at, a in attrs(rec0):
            if a['type'] == 0x80 and a['nonres'] and a['name'] == '':
                self.mft_runs = runs(rec0, at)

    def read(self, off, n):
        self.f.seek(off)
        return self.f.read(n)

    def write(self, off, data):
        self.f.seek(off)
        self.f.write(data)

    def record_offset(self, n):
        byte = n * self.record
        for vcn, lcn, length in self.mft_runs:
            lo, hi = vcn * self.cluster, (vcn + length) * self.cluster
            if lo <= byte < hi:
                return lcn * self.cluster + byte - lo
        raise ValueError('record %d not mapped' % n)

    @staticmethod
    def fixed(block):
        b = bytearray(block)
        usa, count = struct.unpack_from('<HH', b, 4)
        for i in range(count - 1):
            end = (i + 1) * 512 - 2
            b[end:end + 2] = b[usa + 2 + 2 * i:usa + 4 + 2 * i]
        return b

    @staticmethod
    def unfixed(block):
        b = bytearray(block)
        usa, count = struct.unpack_from('<HH', b, 4)
        usn = (struct.unpack_from('<H', b, usa)[0] + 1) & 0xFFFF or 1
        struct.pack_into('<H', b, usa, usn)
        for i in range(count - 1):
            end = (i + 1) * 512 - 2
            b[usa + 2 + 2 * i:usa + 4 + 2 * i] = b[end:end + 2]
            struct.pack_into('<H', b, end, usn)
        return bytes(b)

    def get_record(self, n):
        return self.fixed(self.read(self.record_offset(n), self.record))

    def put_record(self, n, rec):
        self.write(self.record_offset(n), self.unfixed(rec))

    def close(self):
        self.f.close()


def attrs(rec):
    at = struct.unpack_from('<H', rec, 20)[0]
    while True:
        t, length = struct.unpack_from('<II', rec, at)
        if t == 0xFFFFFFFF or length == 0:
            return
        nl, no = rec[at + 9], struct.unpack_from('<H', rec, at + 10)[0]
        name = bytes(rec[at + no:at + no + 2 * nl]).decode('utf-16le')
        yield at, {'type': t, 'length': length, 'nonres': rec[at + 8], 'name': name}
        at += length


def runs(rec, at):
    out = []
    p = at + struct.unpack_from('<H', rec, at + 32)[0]
    vcn = struct.unpack_from('<Q', rec, at + 16)[0]
    lcn = 0
    while rec[p]:
        lb, cb = rec[p] & 15, rec[p] >> 4
        length = int.from_bytes(rec[p + 1:p + 1 + lb], 'little')
        delta = int.from_bytes(rec[p + 1 + lb:p + 1 + lb + cb], 'little', signed=True)
        p += 1 + lb + cb
        if cb:
            lcn += delta
            out.append((vcn, lcn, length))
        vcn += length
    return out


def make_directory(img, n, index_block=4096):
    """Record n, made by ntfscp as an empty file, made a directory: its
    $DATA taken out, an empty $I30 $INDEX_ROOT put in, the directory flag
    set in the record and in its own $FILE_NAME."""
    rec = img.get_record(n)
    kept = []
    for at, a in attrs(rec):
        if a['type'] == 0x80:
            continue
        blob = bytearray(rec[at:at + a['length']])
        if a['type'] == 0x30:
            vo = struct.unpack_from('<H', blob, 20)[0]
            flags = struct.unpack_from('<I', blob, vo + 56)[0]
            struct.pack_into('<I', blob, vo + 56, flags | 0x10000000)
        kept.append(blob)
    instance = struct.unpack_from('<H', rec, 40)[0]
    name = '$I30'.encode('utf-16le')
    cpb = max(index_block // img.cluster, 1) if index_block >= img.cluster else index_block // 512
    value = struct.pack('<IIIB3x', 0x30, 1, index_block, cpb) + \
        struct.pack('<IIIB3x', 16, 32, 32, 0) + struct.pack('<QHHH2x', 0, 16, 0, 2)
    header = struct.pack('<IIBBHHHIHBx', 0x90, 0, 0, 4, 24, 0, instance, len(value), 32, 0)
    blob = bytearray(header + name + value)
    blob += b'\0' * (-len(blob) % 8)
    struct.pack_into('<I', blob, 4, len(blob))
    kept.append(blob)
    first = struct.unpack_from('<H', rec, 20)[0]
    body = b''.join(kept) + struct.pack('<II', 0xFFFFFFFF, 0)
    assert first + len(body) <= img.record
    rec[first:first + len(body)] = body
    rec[first + len(body):img.record - 0] = b'\0' * (img.record - first - len(body))
    struct.pack_into('<I', rec, 24, first + len(body))
    struct.pack_into('<H', rec, 40, instance + 1)
    struct.pack_into('<H', rec, 22, struct.unpack_from('<H', rec, 22)[0] | 2)
    img.put_record(n, rec)


def set_data_flags(img, n, flags):
    """The unnamed $DATA of record n given attribute flags (compressed)."""
    rec = img.get_record(n)
    for at, a in attrs(rec):
        if a['type'] == 0x80 and a['name'] == '':
            struct.pack_into('<H', rec, at + 12, flags)
    img.put_record(n, rec)


def set_file_attributes(img, n, add):
    """Bits added to record n's $STANDARD_INFORMATION file attributes."""
    rec = img.get_record(n)
    for at, a in attrs(rec):
        if a['type'] == 0x10:
            vo = struct.unpack_from('<H', rec, at + 20)[0]
            old = struct.unpack_from('<I', rec, at + vo + 32)[0]
            struct.pack_into('<I', rec, at + vo + 32, old | add)
    img.put_record(n, rec)


def encode_runs(runs):
    out = bytearray()
    last = 0
    for vcn, lcn, length in runs:
        lb = (length.bit_length() + 7) // 8 or 1
        delta = lcn - last
        cb = 1
        while not -(1 << (8 * cb - 1)) <= delta < (1 << (8 * cb - 1)):
            cb += 1
        out.append(cb << 4 | lb)
        out += length.to_bytes(lb, 'little') + delta.to_bytes(cb, 'little', signed=True)
        last = lcn
    out.append(0)
    return bytes(out)


def _replace_attrs(img, rec, blobs):
    """rec's attributes replaced by blobs, in order; False if they will not fit."""
    first = struct.unpack_from('<H', rec, 20)[0]
    body = b''.join(blobs) + struct.pack('<II', 0xFFFFFFFF, 0)
    if first + len(body) > img.record:
        return False
    rec[first:img.record] = body + b'\0' * (img.record - first - len(body))
    struct.pack_into('<I', rec, 24, first + len(body))
    return True


def fragment(img, n, step=7, split=3, chunk=1):
    """File n's unnamed $DATA, a single run, scattered: VCN i moved to
    cluster first + (i * step) % count (in chunks of `chunk` clusters), and
    its runs split into `split` extents, moved into the further record with
    most room, with the file's $ATTRIBUTE_LIST rewritten to name them.  The
    data is moved to match, so the file reads the same."""
    base = img.get_record(n)
    list_at = [at for at, a in attrs(base) if a['type'] == 0x20][0]
    list_resident = base[list_at + 8] == 0
    if list_resident:
        vo = struct.unpack_from('<H', base, list_at + 20)[0]
        vl = struct.unpack_from('<I', base, list_at + 16)[0]
        value = bytes(base[list_at + vo:list_at + vo + vl])
    else:
        (lv, list_lcn, list_count), = runs(base, list_at)
        vl = struct.unpack_from('<Q', base, list_at + 48)[0]
        value = img.read(list_lcn * img.cluster, vl)
    entries, p = [], 0
    while p < len(value):
        length = struct.unpack_from('<H', value, p + 4)[0]
        entries.append(bytearray(value[p:p + length]))
        p += length
    di = [k for k, e in enumerate(entries)
          if struct.unpack_from('<I', e, 0)[0] == 0x80 and e[6] == 0][0]
    data_entry = entries[di]
    src_n = struct.unpack_from('<Q', data_entry, 16)[0] & 0xFFFFFFFFFFFF
    instance = struct.unpack_from('<H', data_entry, 24)[0]
    recs = {n: base}
    for e in entries:
        r = struct.unpack_from('<Q', e, 16)[0] & 0xFFFFFFFFFFFF
        if r not in recs:
            recs[r] = img.get_record(r)
    blobs = {r: [bytes(rec[at:at + a['length']]) for at, a in attrs(rec)]
             for r, rec in recs.items()}
    old = None
    for b in blobs[src_n]:
        if struct.unpack_from('<I', b, 0)[0] == 0x80 and b[9] == 0 and \
                struct.unpack_from('<H', b, 14)[0] == instance:
            old = b
    blobs[src_n].remove(old)
    (vcn0, lcn0, count), = runs(old, 0)
    target = max((r for r in recs if r != n),
                 key=lambda r: img.record - struct.unpack_from('<I', recs[r], 24)[0])
    seq = struct.unpack_from('<H', recs[target], 16)[0]
    next_instance = struct.unpack_from('<H', recs[target], 40)[0]
    chunks = count // chunk
    perm = [(i * step) % chunks for i in range(chunks)]
    assert len(set(perm)) == chunks and count % chunk == 0
    all_runs = [(i * chunk, lcn0 + perm[i] * chunk, chunk) for i in range(chunks)]
    cut = [chunks * k // split for k in range(split + 1)]
    new_blobs, new_entries = [], []
    for k in range(split):
        lo, hi = cut[k], cut[k + 1]
        head = bytearray(old[:64])
        struct.pack_into('<QQ', head, 16, lo * chunk, hi * chunk - 1)
        struct.pack_into('<H', head, 32, 64)
        head[34] = 0
        if k > 0:
            struct.pack_into('<QQQ', head, 40, 0, 0, 0)
        struct.pack_into('<H', head, 14, next_instance)
        entry = bytearray(data_entry)
        struct.pack_into('<QQH', entry, 8, lo * chunk, target | seq << 48, next_instance)
        new_entries.append(entry)
        next_instance += 1
        blob = head + encode_runs(all_runs[lo:hi])
        blob += b'\0' * (-len(blob) % 8)
        struct.pack_into('<I', blob, 4, len(blob))
        new_blobs.append(bytes(blob))
    # Into the target, after its attributes of lower type.
    t = blobs[target]
    at = 0
    while at < len(t) and struct.unpack_from('<I', t[at], 0)[0] <= 0x80 and \
            not (struct.unpack_from('<I', t[at], 0)[0] == 0x80 and t[at][9] != 0):
        at += 1
    t[at:at] = new_blobs
    entries[di:di + 1] = new_entries
    value = b''.join(bytes(e) for e in entries)
    for r, rec in recs.items():
        assert _replace_attrs(img, rec, blobs[r]), 'record %d full' % r
    struct.pack_into('<H', recs[target], 40, next_instance)
    if list_resident:
        raise ValueError('resident list not done')
    assert len(value) <= list_count * img.cluster, 'list does not fit its clusters'
    # Everything checked: now change the disc.
    clusters = [img.read((lcn0 + i) * img.cluster, img.cluster) for i in range(count)]
    for i in range(chunks):
        for j in range(chunk):
            img.write((lcn0 + perm[i] * chunk + j) * img.cluster, clusters[i * chunk + j])
    img.write(list_lcn * img.cluster, value + bytes(list_count * img.cluster - len(value)))
    for at_, a in attrs(recs[n]):
        if a['type'] == 0x20:
            struct.pack_into('<QQ', recs[n], at_ + 48, len(value), len(value))
    for r, rec in recs.items():
        img.put_record(r, rec)
    return count
