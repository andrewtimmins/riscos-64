"""gdisc: ADFS G discs on the host (Doc.Interface.Discs), for card images.

Three things, each the way something on RISC OS does it:

  format     the disc record, boot block, map and root directory, with the
             parameters 5.30's formatter chooses for an SD card of that
             size (Utilities.HForm bas.!RunImage: the SDFS branch of
             PROCProbeDriveDetails for the shape, FNdoalloc for the
             allocation unit, idlen and zones, PROCNewStructure for the
             map), with a G root ("Andy") in place of the big one.
  add_tree   a directory of the host's put on the disc, names and file
             types as Tools.pi.mkimage.list says: ",xxx" on the end of a
             name is the file type, and a "." in a host name is RISC OS's
             "/".
  check      the map and every directory, as 5.30's *CheckMap does for an
             F+ disc (FileSys.FileCore s.Commands, CheckMap_Code: both
             copies of the map, then every object's space taken back
             until only the map, the boot block and the root are left),
             and what G adds: every directory's sequence numbers, CRC,
             order and names, every link node's CRC and count, every
             extended attribute object.  Only when asked, it mends what
             Doc.Interface.Discs, "The checker", lists (Checker.repair).

Python 3's standard library only.  Images are read and written in place
with seek, so a disc of many gigabytes is a sparse file of a few
megabytes.
"""
import os
import random
import struct
import time

SECTOR = 512
LOG2_SECTOR = 9
ZONE0_BITS = 60 * 8            # zone 0 also carries the disc record
ZONE_BITS = SECTOR * 8
BOOT_ADD = 0xC00 // SECTOR     # the boot block, in sectors
BOOT_SIZE = 0x200
DIR_SIZE = 2048                # a G directory's least size (c.gdir, LEAST)
DIR_MOST = 1024 * 1024         # and its most (c.gdir, shape_ok)
MAX_LINK_BITS = 21             # FileCore after 3.74 (HForm, MaxLinkBits%)
MIN_LINK_BITS = 10
MAX_FREE_LINK_BITS = 15
END_DEFECT = 1 << 29
END_DEFECT_BIG = 1 << 30
G_VERSION = 2                  # disc record +44: 1 is F+, 2 is G
ROOT_NODE = 52                 # disc record +52: the root's link node, or 0

KIND_FILE, KIND_DIR, KIND_SYMLINK, KIND_LINKED, KIND_FIFO, KIND_SOCKET = 0, 1, 2, 3, 4, 5
ATTR_R, ATTR_W, ATTR_L, ATTR_D, ATTR_PR, ATTR_PW = 1, 2, 4, 8, 16, 32
FLAG_XATTR = 1                 # entry +62 bit 0: it has extended attributes
FLAG_BTIME = 2                 # bit 1: a creation time's record after the name (and address)
BTIME_RECORD = 12              # int64 ns since 1970, CRC-32C over b"Brth" + those 8 bytes
XATTR_HEAD = 16                # "XAtt", CRC, size, count
XATTR_MOST = 128 * 1024        # an attribute object's most
XATTR_NAME_MOST = 255
XATTR_VALUE_MOST = 65536
NS_1900_TO_1970 = 25567 * 8640000          # in centiseconds

CRC_NIBBLE = [
    0x00000000, 0x105EC76F, 0x20BD8EDE, 0x30E349B1,
    0x417B1DBC, 0x5125DAD3, 0x61C69362, 0x7198540D,
    0x82F63B78, 0x92A8FC17, 0xA24BB5A6, 0xB21572C9,
    0xC38D26C4, 0xD3D3E1AB, 0xE330A81A, 0xF36E6F75,
]


class Fail(Exception):
    pass


def crc32c(data):
    crc = 0xFFFFFFFF
    for b in data:
        crc ^= b
        crc = (crc >> 4) ^ CRC_NIBBLE[crc & 0xF]
        crc = (crc >> 4) ^ CRC_NIBBLE[crc & 0xF]
    return (~crc) & 0xFFFFFFFF


def boot_sum(block):
    """The boot block's check byte: an eight-bit add with carry, backwards,
    leaving out the byte itself (HForm FNsum)."""
    total = carry = 0
    for i in range(len(block) - 2, -1, -1):
        total += block[i] + carry
        carry = 1 if total >= 0x100 else 0
        total &= 0xFF
    return total


def zone_check(zone):
    """A zone's check byte (FileCore NewCheck; Doc.EMaps gives it in C)."""
    s = [0, 0, 0, 0]
    at = len(zone) - 4
    while at > 0:
        s[0] += zone[at + 0] + (s[3] >> 8); s[3] &= 0xFF
        s[1] += zone[at + 1] + (s[0] >> 8); s[0] &= 0xFF
        s[2] += zone[at + 2] + (s[1] >> 8); s[1] &= 0xFF
        s[3] += zone[at + 3] + (s[2] >> 8); s[2] &= 0xFF
        at -= 4
    s[0] += (s[3] >> 8)
    s[1] += zone[1] + (s[0] >> 8)
    s[2] += zone[2] + (s[1] >> 8)
    s[3] += zone[3] + (s[2] >> 8)
    return (s[0] ^ s[1] ^ s[2] ^ s[3]) & 0xFF


def get_bits(z, at, count):
    v = 0
    for i in range(count):
        if (z[(at + i) >> 3] >> ((at + i) & 7)) & 1:
            v |= 1 << i
    return v


def put_bits(z, at, value, count):
    for i in range(count):
        b = at + i
        if (value >> i) & 1:
            z[b >> 3] |= 1 << (b & 7)
        else:
            z[b >> 3] &= ~(1 << (b & 7)) & 0xFF


def set_bit(z, at):
    z[at >> 3] |= 1 << (at & 7)


# ---------------------------------------------------------------------------
# The parameters 5.30 chooses (Utilities.HForm)
# ---------------------------------------------------------------------------

class Shape:
    """What HForm works out for a disc of `sectors` 512-byte sectors on
    SDFS, which is what a card partition is."""

    def __init__(self, sectors, ref=None):
        """With ref (a Shape of a larger disc), this disc takes ref's id
        length, allocation unit and spare bits, so that it can later be
        grown to ref's size in place (FileSys.ADFS c.gcheck ggrow_run):
        only the zones count and the map's place change then.  The disc
        may come out a few sectors short of `sectors`, to a size those
        parameters can make."""
        if ref is not None:
            while True:
                self._geometry(sectors)
                self.log2_alloc = ref.log2_alloc
                shift = LOG2_SECTOR - self.log2_alloc
                self.map_bits = sectors << shift if shift > 0 else sectors >> -shift
                self.spare_bits = ref.spare_bits
                self.link_bits = ref.link_bits
                self.calc_zones()
                self.calc_ids()
                if self.odd_bits == 0 or self.odd_bits > self.link_bits:
                    break
                sectors -= 1
            self.sectors = sectors
            self.log2_share = ref.log2_share
            self.best = (ref.link_bits, ref.spare_bits, self.zones)
            self.new_structure()
            self.log2_share = ref.log2_share
            return
        self._geometry(sectors)
        self.sectors = sectors
        self.link_bits = MIN_LINK_BITS
        self.log2_share = 0
        # "Pick a nice LFAU": from 2^7, at least a sector, until FNdoalloc
        # finds one that works.
        log = max(7, LOG2_SECTOR)
        self.log2_alloc = log
        while not self.doalloc(self.log2_alloc):
            pass
        self.new_structure()

    def _geometry(self, sectors):
        self.sectors = sectors
        # PROCProbeDriveDetails, WHEN fsnumber_SDFS: the shape that wastes
        # fewest sectors, 63 to 16 sectors a track and 255 to 16 heads.
        best = None
        for secs in range(63, 15, -1):
            for heads in range(255, 15, -1):
                wasted = sectors % (secs * heads)
                if best is None or wasted < best[0]:
                    best = (wasted, secs, heads)
        _, self.secs, self.heads = best
        self.cyls = sectors // (self.secs * self.heads)
        self.park_cyl = self.cyls - 1
        size = sectors << LOG2_SECTOR
        self.disc_size = size & 0xFFFFFFFF
        self.disc_size2 = size >> 32
        self.big_disc = (self.disc_size & 0xE0000000) != 0 or self.disc_size2 != 0

    # FNMinMapObj
    def min_map_obj(self):
        m = 1 << (LOG2_SECTOR - self.log2_alloc) if LOG2_SECTOR > self.log2_alloc else 1
        t = m
        while t < self.link_bits + 1:
            t += m
        return t

    def granularity(self):
        return 1 << max(LOG2_SECTOR, self.log2_alloc)

    def share_size(self):              # PROCShareSize
        minimum = self.min_map_obj() << self.log2_alloc
        self.log2_share = 0
        while self.log2_share < 16 and 255 * (SECTOR << self.log2_share) < minimum:
            self.log2_share += 1

    def round_up_share(self, secs):
        share = 1 << self.log2_share
        return secs if self.log2_share == 0 else (secs + share - 1) // share * share

    def calc_zones(self):              # PROCCalcZones
        self.used_bits = SECTOR * 8 - self.spare_bits
        self.whole_zones, self.odd_bits = divmod(self.map_bits + ZONE0_BITS, self.used_bits)
        self.zones = self.whole_zones + (1 if self.odd_bits else 0)
        self.share_size()
        self.map_zone = self.zones // 2
        alloc = 1 << self.log2_alloc
        if self.map_zone == 0:
            self.map_add = 0
        elif alloc > SECTOR:
            self.map_add = (self.used_bits * self.map_zone - ZONE0_BITS) * (alloc // SECTOR)
        else:
            self.map_add = (self.used_bits * self.map_zone - ZONE0_BITS) // (SECTOR // alloc)

    def calc_ids(self):                # PROCCalcIds
        self.ids_per_zone = self.used_bits // (self.link_bits + 1)
        self.ids = self.ids_per_zone * self.whole_zones + self.odd_bits // (self.link_bits + 1)

    def rounded(self, n):
        alloc = 1 << self.log2_alloc
        n = max(n, alloc * self.min_map_obj())
        g = self.granularity()
        return n if n % g == 0 else n + g - n % g

    def crucial(self):
        if self.link_bits <= 15:
            c = self.round_up_share(self.zones * 2) * SECTOR + DIR_SIZE
            if self.map_zone == 0:
                c = BOOT_ADD * SECTOR + BOOT_SIZE
            return self.rounded(c), None, None
        c1 = self.rounded(self.round_up_share(self.zones * 2) * SECTOR)
        c2 = self.rounded(DIR_SIZE)
        return c1 + c2, c1, c2

    def doalloc(self, log):            # FNdoalloc(FALSE, log)
        self.log2_alloc = log
        shift = LOG2_SECTOR - log
        self.map_bits = self.sectors << shift if shift > 0 else self.sectors >> -shift
        best_zones = best_cyl = 1 << 30
        for spare in range(4 * 8, ZONE_BITS - ZONE0_BITS - 8 * 8 + 1):
            self.spare_bits = spare
            self.calc_zones()
            self.link_bits = MIN_LINK_BITS - 1
            while True:
                self.link_bits += 1
                self.calc_ids()
                if self.ids <= 2 ** self.link_bits and self.link_bits >= LOG2_SECTOR + 3:
                    break
            if 0 < spare - 32 <= self.link_bits:
                continue
            if 0 < self.odd_bits <= self.link_bits:
                continue
            if self.link_bits > MAX_LINK_BITS:
                self.log2_alloc += 1
                return False
            if self.zones > best_zones:
                break
            if self.link_bits <= 15 and self.zones > 127:
                self.log2_alloc += 1
                return False
            crucial, _, _ = self.crucial()
            if crucial > (ZONE_BITS - spare) << self.log2_alloc:
                self.log2_alloc += 1
                return False
            cyl_off = self.map_add % (self.secs * self.heads)
            if cyl_off < best_cyl:     # no defects on an SD card
                best_cyl = cyl_off
                self.best = (self.link_bits, spare, self.zones)
                best_zones = self.zones
            if best_cyl == 0:
                break
        if best_zones == 1 << 30:
            raise Fail("no allocation unit works for a disc of %d sectors" % self.sectors)
        return True

    def new_structure(self):           # PROCNewStructure, the parameters
        self.link_bits, self.spare_bits, _ = self.best
        self.free_link_bits = min(self.link_bits, MAX_FREE_LINK_BITS)
        self.calc_zones()
        self.calc_ids()
        self.crucial_all, self.crucial1, self.crucial2 = self.crucial()
        if self.map_zone == 0:
            raise Fail("a disc of one zone is too small for this tool")
        if self.link_bits <= 15:
            self.root = 0x200 + self.round_up_share(self.zones * 2) // (1 << self.log2_share) + 1
        else:
            self.root = ((self.map_zone * self.ids_per_zone) << 8) + 1
        self.alloc = 1 << self.log2_alloc


# ---------------------------------------------------------------------------
# The map, held as fragments
# ---------------------------------------------------------------------------

def grow_limit(sectors, limit=None):
    """The largest disc, in sectors, that has the allocation unit a disc of
    `sectors` has (up to limit): a disc made with Shape(sectors,
    Shape(grow_limit(sectors))) can grow in place that far, at the cost of
    an id length that may be a bit or two longer than it needs (a minimum
    object of (idlen+1) allocation units).  Found by doubling and halving;
    the map's one zone for object 2 is what bounds it."""
    log2 = Shape(sectors).log2_alloc
    cap = limit or (1 << 33)            # 4 TB
    lo = sectors
    hi = lo * 2
    while hi <= cap and Shape(hi).log2_alloc == log2:
        lo, hi = hi, hi * 2
    hi = min(hi, cap + 1)
    while hi - lo > 2048 * 64:          # to 64 MiB
        mid = (lo + hi) // 2
        if Shape(mid).log2_alloc == log2:
            lo = mid
        else:
            hi = mid
    return lo


class Disc:
    """A G disc in an image file, from byte `base` of it."""

    def __init__(self, f, base=0):
        self.f = f
        self.base = base

    # -- the image -----------------------------------------------------------
    def read(self, at, n):
        self.f.seek(self.base + at)
        data = self.f.read(n)
        return data + bytes(n - len(data))

    def write(self, at, data):
        self.f.seek(self.base + at)
        self.f.write(data)

    # -- geometry ------------------------------------------------------------
    def setup(self, idlen, log2bpmb, zones, spare, root, map_add_bytes, sector=SECTOR):
        self.sector = sector
        self.id_len = idlen
        self.free_bits = min(idlen, MAX_FREE_LINK_BITS)
        self.log2_bpmb = log2bpmb
        self.bpmb = 1 << log2bpmb
        self.nzones = zones
        self.spare = spare
        self.root = root
        self.map_start = map_add_bytes
        self.ids_per_zone = (sector * 8 - spare) // (idlen + 1)
        self.unit = (idlen + 1) * self.bpmb      # c.alloc, adfs_object_size

    def first_bit(self, z):
        return 512 if z == 0 else 32

    def last_bit(self):
        return self.sector * 8 + 32 - 1 - self.spare

    def bit_disc(self, z, within):
        flat = z * self.sector * 8 + within
        return (flat - z * self.spare - 512) << self.log2_bpmb

    def object_size(self, n):
        n = max(n, 1)
        return (n + self.unit - 1) // self.unit * self.unit

    def home(self, fid):
        if fid == 2:                   # FileCore's IndDiscAddToZone: the map zone
            return self.nzones // 2
        z = fid // self.ids_per_zone if self.ids_per_zone else 0
        return z if z < self.nzones else 0


def zone_fragments(d, z, raw):
    """Every fragment of zone z, as FileCore walks one: free ones told by
    the free chain (s.FileCore33, FreeRdLenLinkBits).  (at, bits, id or
    None for free), and a list of what is wrong."""
    out, bad = [], []
    link = get_bits(raw, 8, d.free_bits)
    next_free = 8 + link if link else 0
    at = d.first_bit(z)
    last = d.last_bit()
    while at + d.id_len <= last:
        end = at + d.id_len
        while end <= last and not (raw[end >> 3] >> (end & 7)) & 1:
            end += 1
        if end > last:
            break
        if at == next_free:
            link = get_bits(raw, at, d.free_bits)
            if link and at + link <= at:
                bad.append("zone %d's free chain goes backwards at bit %d" % (z, at))
            next_free = at + link if link else 0
            out.append((at, end - at + 1, None))
        else:
            out.append((at, end - at + 1, get_bits(raw, at, d.id_len)))
        at = end + 1
    if next_free:
        bad.append("zone %d's free chain leads to bit %d, which starts no fragment" %
                   (z, next_free))
    return out, bad


class Writer(Disc):
    """A new disc, formatted and filled on the host."""

    def format(self, sectors, name, boot_option=2, grow_to=None):
        """A new disc of sectors sectors.  grow_to: a size in sectors the
        disc is to be able to grow to in place (grow_limit gives the
        largest the format allows for the allocation unit this disc would
        have): its id length, allocation unit and spare bits are used."""
        if grow_to is not None and grow_to > sectors:
            s = self.shape = Shape(sectors, Shape(grow_to))
            sectors = s.sectors
        else:
            s = self.shape = Shape(sectors)
        self.setup(s.link_bits, s.log2_alloc, s.zones, s.spare_bits, s.root,
                   s.map_add * SECTOR)
        self.sectors = sectors
        # The disc record (PROCInitDiscRec and PROCNewStructure).
        r = bytearray(60)
        r[0] = LOG2_SECTOR
        r[1] = s.secs
        r[2] = s.heads
        r[3] = 0                                   # density: a hard disc
        r[4] = s.link_bits
        r[5] = s.log2_alloc
        r[6] = 0                                   # skew
        r[7] = boot_option
        r[8] = 1                                   # LowSector%: IDE% on SDFS
        r[9] = s.zones & 0xFF
        struct.pack_into("<H", r, 10, s.spare_bits)
        struct.pack_into("<I", r, 12, s.root)
        struct.pack_into("<I", r, 16, s.disc_size)
        struct.pack_into("<H", r, 20, random.randrange(0x10000))   # RND(&10000)-1
        r[22:32] = name.encode("latin-1")[:10].ljust(10, b" ")
        struct.pack_into("<I", r, 36, s.disc_size2)
        r[40] = s.log2_share
        r[41] = 1 if s.big_disc else 0
        r[42] = s.zones >> 8
        struct.pack_into("<I", r, 44, G_VERSION)
        struct.pack_into("<I", r, 48, DIR_SIZE)
        self.record = bytes(r)
        self.zones = self.initial_zones()
        self.used_ids = set()
        self.cursor = 0
        self.write_boot_block()
        # The root, a G directory, in its own fragment or in object 2.
        self.dirs = {}
        root = GDir("$", self.root)
        self.dirs[self.root] = root
        self.root_dir = root
        return s

    def initial_zones(self):
        """PROCNewStructure's map, without defects: per zone a list of
        [at, bits, id] with None for free, within the zone."""
        s = self.shape
        disc_end = self.disc_to_map(self.sectors)
        zones = []
        for z in range(s.zones):
            start = z * ZONE_BITS
            end = start + ZONE_BITS
            used_end = min(end - s.spare_bits + 32, disc_end)
            bit = start + 32
            frags = []
            if z == 0:
                bit += ZONE0_BITS
                length = max((BOOT_ADD * SECTOR + BOOT_SIZE) // s.alloc, s.min_map_obj())
                frags.append([bit - start, length, 2])
                bit += length
            elif z == s.map_zone:
                if s.link_bits <= 15:
                    frags.append([bit - start, s.crucial_all // s.alloc, 2])
                    bit += s.crucial_all // s.alloc
                else:
                    frags.append([bit - start, s.crucial1 // s.alloc, 2])
                    bit += s.crucial1 // s.alloc
                    frags.append([bit - start, s.crucial2 // s.alloc, s.root >> 8])
                    bit += s.crucial2 // s.alloc
            if used_end - bit > s.link_bits:
                frags.append([bit - start, used_end - bit, None])
                bit = used_end
            elif used_end > bit:                   # too short to be free
                frags[-1][1] += used_end - bit
                bit = used_end
            if end > bit:
                frags.append([bit - start, end - bit, 1])   # spare bits, or off the end
            zones.append(frags)
        return zones

    def disc_to_map(self, sector):    # FNDiscToMap: a sector to a flat map bit
        s = self.shape
        if s.alloc > SECTOR:
            bit = sector // (s.alloc // SECTOR) + ZONE0_BITS
        else:
            bit = sector * (SECTOR // s.alloc) + ZONE0_BITS
        return bit + (bit // s.used_bits) * s.spare_bits + 4 * 8

    def write_boot_block(self):        # PROCWriteDefectList, PROCInitHardDesc
        s = self.shape
        b = bytearray(BOOT_SIZE)
        struct.pack_into("<I", b, 0, END_DEFECT)           # no defects; check 0
        if s.big_disc:
            struct.pack_into("<I", b, 4, END_DEFECT_BIG)
        rec = BOOT_SIZE - 64
        struct.pack_into("<I", b, rec - 0x14, 0xFFFFFFFF)  # end-of-defect-space
        struct.pack_into("<I", b, rec - 0x10, 0)
        struct.pack_into("<I", b, rec - 0x0C, 0)
        park = s.secs * s.heads * s.park_cyl if s.big_disc else \
            SECTOR * s.secs * s.heads * s.park_cyl
        struct.pack_into("<I", b, rec - 4, park & 0xFFFFFFFF)
        b[rec:rec + 60] = self.record
        b[BOOT_SIZE - 1] = boot_sum(b)
        self.write(BOOT_ADD * SECTOR, bytes(b))

    # -- allocation ----------------------------------------------------------
    def spare_id(self, z):
        lo = max(z * self.ids_per_zone, 3)
        for fid in range(lo, (z + 1) * self.ids_per_zone):
            if fid not in self.used_ids and fid != (self.root >> 8):
                self.used_ids.add(fid)
                return fid
        return None

    def alloc(self, nbytes):
        """Space for an object of nbytes, as the driver would round it, in
        one fragment where there is room, else in fragments through the
        zones that follow, in order.  Its disc address out."""
        bits = self.object_size(nbytes) // self.bpmb
        least = self.id_len + 1
        for n in range(self.nzones):
            z = (self.cursor + n) % self.nzones
            for frag in self.zones[z]:
                if frag[2] is None and frag[1] >= bits:
                    fid = self.spare_id(z)
                    if fid is None:
                        break
                    self.take(z, frag, bits, fid)
                    self.cursor = z
                    return fid << 8
        # Through several zones, starting where there is free space and
        # going round past the last zone to the first: the driver joins an
        # object's fragments from its home zone on, round to the zone before
        # it (ADFS c.newmap, last_fragment and the object walk), so an
        # object may take the zones before its home too.
        def usable(frag, want):
            return frag[1] if frag[1] <= want or frag[1] - want < least else want

        for start in range(self.nzones):
            z = (self.cursor + start) % self.nzones
            if not any(f[2] is None for f in self.zones[z]):
                continue
            fid = self.spare_id(z)
            if fid is None:
                continue
            free = sum(f[1] for zz in range(self.nzones) for f in self.zones[zz]
                       if f[2] is None and f[1] >= least)
            if free < bits:
                raise Fail("the disc is full: %d bytes wanted, %d free"
                           % (bits * self.bpmb, free * self.bpmb))
            want = bits
            zz = z
            for _ in range(self.nzones):
                for frag in list(self.zones[zz]):
                    if frag[2] is None and want > 0:
                        piece = usable(frag, want)
                        if piece < least:
                            # The last few bits wanted are fewer than a
                            # fragment can be: take a fragment of the least
                            # size (or the whole of one that would leave
                            # less than that), as the driver rounds up.
                            if frag[1] < least:
                                continue
                            piece = frag[1] if frag[1] - least < least else least
                        self.take(zz, frag, piece, fid)
                        want -= piece
                if want <= 0:
                    break
                zz = (zz + 1) % self.nzones
            if want > 0:
                raise Fail("the disc is full")
            self.cursor = zz
            return fid << 8
        raise Fail("the disc is full")

    def take(self, z, frag, bits, fid):
        least = self.id_len + 1
        frags = self.zones[z]
        i = frags.index(frag)
        if frag[1] - bits >= least:
            frags.insert(i + 1, [frag[0] + bits, frag[1] - bits, None])
            frag[1] = bits
        frag[2] = fid

    def object_runs(self, address):
        """(disc byte offset, bytes) of each fragment of an object, in order."""
        fid = (address >> 8) & 0x1FFFFF
        runs = []
        h = self.home(fid)
        for n in range(self.nzones):
            z = (h + n) % self.nzones
            for at, bits, i in self.zones[z]:
                if i == fid:
                    runs.append((self.bit_disc(z, at), bits * self.bpmb))
        return runs

    def object_write(self, address, data, offset=0):
        sector = address & 0xFF
        skip = 0 if sector == 0 else (sector - 1) * SECTOR
        pos = offset + skip
        data = memoryview(data)      # pieces without copies (a file may be 4 GB)
        for where, n in self.object_runs(address):
            if pos >= n:
                pos -= n
                continue
            piece = min(n - pos, len(data))
            self.write(where + pos, data[:piece])
            data = data[piece:]
            pos = 0
            if not data:
                return
        if data:
            raise Fail("an object is shorter than what is written to it")

    # -- the tree ------------------------------------------------------------
    def add_file(self, parent, name, data, ftype, mtime_ns, attributes=ATTR_R | ATTR_W | ATTR_PR,
                 mode=0o100644, kind=KIND_FILE):
        address = self.alloc(len(data))
        if data:
            self.object_write(address, data)
        parent.add(name, GEntry(len(data), address, ftype, kind, mode, attributes,
                                mtime_ns))
        return address

    def add_file_chunks(self, parent, name, size, chunks, ftype, mtime_ns,
                        attributes=ATTR_R | ATTR_W | ATTR_PR, mode=0o100644, kind=KIND_FILE):
        """add_file for a file given as pieces (an iterable of bytes, size
        in all), so that a big one is never whole in memory."""
        address = self.alloc(size)
        done = 0
        for piece in chunks:
            if done + len(piece) > size:
                raise Fail("%s: more than its %d bytes" % (name, size))
            self.object_write(address, piece, done)
            done += len(piece)
        if done != size:
            raise Fail("%s: %d bytes of %d" % (name, done, size))
        parent.add(name, GEntry(size, address, ftype, kind, mode, attributes, mtime_ns))
        return address

    def add_xattrs(self, entry, attrs):
        """Extended attributes for an entry already made (GEntry): an
        attribute object of their own, its address after the name."""
        block = xattr_encode(attrs)
        entry.xattr = self.alloc(len(block))
        self.object_write(entry.xattr, block)

    def add_dir(self, parent, name, mtime_ns, size=DIR_SIZE,
                attributes=ATTR_R | ATTR_W | ATTR_PR | ATTR_D, mode=0o040755):
        """A directory of size bytes, as big as what will be put in it
        makes it (GDir.size_for): the driver grows one in place and never
        moves it (c.gdir, write_whole), so it is given its whole size
        here, and its entry in the parent says that size."""
        size = max(size, DIR_SIZE)
        if size > DIR_MOST:
            raise Fail("directory %s would be %d bytes; the driver reads none over %d"
                       % (name, size, DIR_MOST))
        address = self.alloc(size)
        d = GDir(name, address, parent.address)
        d.room = self.object_size(size)
        self.dirs[address] = d
        parent.add(name, GEntry(size, address, 0, KIND_DIR, mode, attributes | ATTR_D,
                                mtime_ns))
        return d

    def add_tree(self, parent, path, meta=None):
        """A host directory, everything in it, as Tools.pi.mkimage.list
        names things.  meta(host path, os.stat, is directory, file type)
        gives (attributes, mode) where the default will not do."""
        leaves = sorted(os.listdir(path))
        for leaf in leaves:
            full = os.path.join(path, leaf)
            st = os.lstat(full)
            name, ftype = riscos_name(leaf)
            if os.path.isdir(full):
                extra = {}
                if meta is not None:
                    extra["attributes"], extra["mode"] = meta(full, st, True, None)
                kids = [riscos_name(x)[0] for x in os.listdir(full)]
                d = self.add_dir(parent, name, st.st_mtime_ns,
                                 GDir.size_for(name, kids), **extra)
                self.add_tree(d, full, meta)
            elif os.path.isfile(full):
                extra = {}
                if meta is not None:
                    extra["attributes"], extra["mode"] = meta(full, st, False, ftype)
                elif ftype == 0xE1F:
                    # A program: typed &E1F is what x means (Kernel c.ospath,
                    # chmod types a file with an x bit &E1F), and G keeps a
                    # mode, so give it 0755 or nobody but root may run it.
                    extra["mode"] = 0o100755
                with open(full, "rb") as h:
                    self.add_file(parent, name, h.read(), ftype, st.st_mtime_ns, **extra)

    def finish(self):
        """Every directory written, then the map, both copies."""
        for d in self.dirs.values():
            block = d.encode()
            if d.address != self.root and len(block) > d.room:
                raise Fail("directory %s is %d bytes, more than the %d it was given"
                           % (d.name, len(block), d.room))
            self.object_write(d.address, block)
        self.write_map()

    def write_map(self):
        raw_all = bytearray()
        for z, frags in enumerate(self.zones):
            raw = bytearray(SECTOR)
            raw[0:4] = struct.pack("<I", 1 << (15 + 8))       # !ZoneStart=1<<(15+FreeLink%*8)
            prev = 8
            for at, bits, fid in frags:
                if at + bits - 1 >= ZONE_BITS + 32:
                    raise Fail("a fragment runs past its zone")
                if fid is None:
                    put_bits(raw, prev, at - prev, self.free_bits)
                    prev = at
                else:
                    put_bits(raw, at, fid, self.id_len)
                if at + bits - 1 < ZONE_BITS:
                    set_bit(raw, at + bits - 1)
            put_bits(raw, prev, 0, self.free_bits)
            if z == 0:
                raw[4:64] = self.record
                raw[3] = 0xFF
            else:
                raw[3] = 0
            raw[0] = zone_check(raw)
            raw_all += raw
        self.write(self.map_start, bytes(raw_all))
        self.write(self.map_start + self.nzones * SECTOR, bytes(raw_all))


# The extensions FatFS gives a type to when a name has no ",xxx" (FatFS
# c.name, known[]), so that a name means on a G disc what it meant on FAT.
FAT_KNOWN = {
    "txt": 0xFFF, "text": 0xFFF,
    "htm": 0xFAF, "html": 0xFAF,
    "bmp": 0x69C, "gif": 0x695, "jpg": 0xC85, "jpeg": 0xC85,
    "png": 0xB60, "pdf": 0xADF, "zip": 0xA91,
    "wav": 0xFB1, "css": 0xF79, "xml": 0xF80,
}


def riscos_name(leaf):
    """A host name as RISC OS's, as FatFS shows a FAT name (FatFS c.name,
    fat_type_of): ",xxx" is the file type; without one, an extension
    FatFS knows gives it, else it is Data, &FFD; and "." is "/"."""
    if len(leaf) > 4 and leaf[-4] == "," and all(c in "0123456789abcdefABCDEF"
                                                  for c in leaf[-3:]):
        return leaf[:-4].replace(".", "/"), int(leaf[-3:], 16)
    name = leaf.replace(".", "/")
    ftype = 0xFFD
    if "/" in name:
        ftype = FAT_KNOWN.get(name.rsplit("/", 1)[1].lower(), 0xFFD)
    return name, ftype


class GEntry:
    def __init__(self, length, address, ftype, kind, mode, attributes, mtime_ns, links=1):
        self.length = length
        self.address = address
        self.ftype = ftype
        self.kind = kind
        self.mode = mode
        self.attributes = attributes
        self.mtime = mtime_ns
        self.links = links
        self.uid = 0                   # owner and group (mkg --owner)
        self.gid = 0
        self.xattr = 0                 # an attribute object's disc address, or 0

    def encode(self, name_at, name_length):
        e = bytearray(64)
        struct.pack_into("<QII", e, 0, self.length, self.address,
                         (self.ftype & 0xFFF) | (self.kind << 12))
        struct.pack_into("<HHIII", e, 16, self.mode & 0xFFFF, self.attributes, self.uid, self.gid,
                         self.links)
        struct.pack_into("<qqq", e, 32, self.mtime, self.mtime, self.mtime)
        struct.pack_into("<IHH", e, 56, name_at, name_length,
                         FLAG_XATTR if self.xattr else 0)
        return bytes(e)


# A name's bytes on the disc: UTF-8 (Doc.Interface.Discs), except that
# the division sign is the one byte &F7, the RISC OS character POSIX's ":"
# is (Kernel h.ospath, path_swap_char; CardImage decision 9): the kernel
# passes RISC OS's byte straight through, so a host-made disc must hold the
# same byte.  Tools.pi.mkimage stages a ":" as the division sign.
COLON_STAND_IN = "\u00f7"


def name_encode(name):
    return b"\xf7".join(part.encode("utf-8") for part in name.split(COLON_STAND_IN))


def name_decode(raw, errors="replace"):
    return COLON_STAND_IN.join(part.decode("utf-8", errors) for part in raw.split(b"\xf7"))


def name_key(name):
    """ADFS's order: without regard to case, A to Z only (c.name)."""
    return bytes(c + 32 if 65 <= c <= 90 else c for c in name_encode(name))


def xattr_encode(attrs):
    """An extended attribute object (Doc.Interface.Discs, "Extended
    attributes") holding attrs, {name bytes: value bytes}."""
    body = bytearray()
    for name in sorted(attrs):
        value = attrs[name]
        if not 1 <= len(name) <= XATTR_NAME_MOST or len(value) > XATTR_VALUE_MOST:
            raise Fail("an extended attribute %r of %d bytes" % (name, len(value)))
        rec = struct.pack("<IHH", len(value), len(name), 0) + name + value
        body += rec + bytes(-len(rec) & 3)
    size = XATTR_HEAD + len(body)
    if size > XATTR_MOST:
        raise Fail("extended attributes of %d bytes, more than %d" % (size, XATTR_MOST))
    b = bytearray(b"XAtt" + bytes(4) + struct.pack("<II", size, len(attrs))) + body
    struct.pack_into("<I", b, 4, crc32c(bytes(b)))
    return bytes(b)


def xattr_decode(b):
    """{name: value} from an attribute object, every rule checked."""
    if len(b) < XATTR_HEAD or b[0:4] != b"XAtt":
        raise Fail("not an attribute object")
    size, count = struct.unpack_from("<II", b, 8)
    if size != len(b) or size > XATTR_MOST:
        raise Fail("an attribute object says it is %d bytes" % size)
    z = bytearray(b)
    struct.pack_into("<I", z, 4, 0)
    if crc32c(bytes(z)) != struct.unpack_from("<I", b, 4)[0]:
        raise Fail("its CRC does not match what is in it")
    out, at, last = {}, XATTR_HEAD, None
    for _ in range(count):
        if at + 8 > size:
            raise Fail("a record runs past its end")
        vlen, nlen, zero = struct.unpack_from("<IHH", b, at)
        end = at + 8 + nlen + vlen
        if zero or not 1 <= nlen <= XATTR_NAME_MOST or vlen > XATTR_VALUE_MOST or end > size:
            raise Fail("a record at +%d is not one" % at)
        name = bytes(b[at + 8:at + 8 + nlen])
        if last is not None and name <= last:
            raise Fail("%r is out of order, or there twice" % name)
        last = name
        out[name] = bytes(b[at + 8 + nlen:end])
        at = end + (-(end - at) & 3)
    if at != size:
        raise Fail("%d bytes after the last record" % (size - at))
    return out


class GDir:
    def __init__(self, name, address, parent=None):
        self.name = name
        self.address = address
        self.parent = parent if parent is not None else address
        self.entries = {}

    @staticmethod
    def size_for(name, names):
        """The size the driver gives a G directory called name holding
        names (c.gdir, write_whole): header, entries and heap, the tail,
        to eight bytes, and never under LEAST."""
        at = (32 + len(name_encode(name)) + 7) & ~7
        heap = sum(len(name_encode(n)) for n in names)
        return max(DIR_SIZE, (at + 64 * len(names) + heap + 8 + 7) & ~7)

    def add(self, name, entry):
        if name_key(name) in {name_key(n) for n in self.entries}:
            raise Fail("%s is in %s twice" % (name, self.name))
        self.entries[name] = entry

    def encode(self):
        name_bytes = name_encode(self.name)
        entries_at = (32 + len(name_bytes) + 7) & ~7
        names = sorted(self.entries, key=name_key)
        heap = bytearray()
        table = bytearray()
        for n in names:
            nb = name_encode(n)
            table += self.entries[n].encode(len(heap), len(nb))
            heap += nb
            if self.entries[n].xattr:
                heap += struct.pack("<I", self.entries[n].xattr)
        heap_at = entries_at + len(table)
        size = max(DIR_SIZE, (heap_at + len(heap) + 8 + 7) & ~7)
        b = bytearray(size)
        b[0] = 1
        struct.pack_into("<H", b, 2, entries_at)
        b[4:8] = b"Andy"
        struct.pack_into("<IIII", b, 8, size, len(names), len(heap), self.parent)
        struct.pack_into("<H", b, 28, len(name_bytes))
        b[32:32 + len(name_bytes)] = name_bytes
        b[entries_at:heap_at] = table
        b[heap_at:heap_at + len(heap)] = heap
        b[size - 8:size - 4] = b"Timm"
        b[size - 4] = 1
        struct.pack_into("<I", b, 24, crc32c(bytes(b)))
        return bytes(b)


# ---------------------------------------------------------------------------
# Checking
# ---------------------------------------------------------------------------

class Checker(Disc):
    """The map and every directory, checked; and, when asked, mended.

    What it mends (Andy's ruling 17/11/2026; Doc.Interface.Discs, "The
    checker"), each the way that loses least:

      - an entry leading to an object the map does not have (freed, or
        never written): the entry is taken out of its directory;
      - an extended attribute object the map does not have: the entry's
        flag is cleared, so the object has no attributes;
      - a link node whose count is not the number of names leading to
        it: the count is made that number;
      - objects in the map that nothing leads to (lost fragments), and
        free chains that are wrong: every zone's free chain is written
        again from what the tree uses, so that what nothing leads to is
        free and the chain links every free fragment in order.

    A directory or a link node it cannot read stops the second half of
    that: what is under it cannot be told from what is lost, so nothing
    is freed and no count is lowered, and it says so."""

    def __init__(self, f, base=0, size=None):
        super().__init__(f, base)
        self.errors = []
        self.notes = []
        self.size = size
        self.unsure = []               # why lost objects cannot be told apart
        self.drop = {}                 # directory address -> entry indices to take out
        self.strip = {}                # directory address -> entry indices to clear XAttr in
        self.node_count = {}           # node address -> the count to write
        self.node_strip = set()        # nodes whose attribute object is gone
        self.chains_bad = False
        self.salvage = []              # directories written half way, mendable
        self.repairing = False         # set before check_tree when a repair follows

    def bad(self, what):
        self.errors.append(what)

    def load(self):
        boot = self.read(BOOT_ADD * SECTOR, BOOT_SIZE)
        rec = None
        if any(boot) and boot_sum(boot) == boot[-1]:
            rec = boot[BOOT_SIZE - 64:BOOT_SIZE - 4]
        else:
            # One zone and no boot block: zone 0 is at the front, its
            # record says how long a sector (so the zone) is.
            rec = self.read(4, 60)
            z0 = self.read(0, 1 << rec[0]) if 8 <= rec[0] <= 12 else b"\1"
            if zone_check(z0) != z0[0]:
                raise Fail("neither a boot block nor a zone 0 at the front: not a new-map "
                           "ADFS disc")
        self.record = rec
        if not 8 <= rec[0] <= 12:
            raise Fail("sectors of 2^%d bytes" % rec[0])
        sector = 1 << rec[0]
        zones = rec[9] | rec[42] << 8
        spare = struct.unpack_from("<H", rec, 10)[0]
        root = struct.unpack_from("<I", rec, 12)[0]
        size = struct.unpack_from("<I", rec, 16)[0] | struct.unpack_from("<I", rec, 36)[0] << 32
        self.version = struct.unpack_from("<I", rec, 44)[0]
        self.disc_size = size
        self.disc_name = rec[22:32].decode("latin-1").rstrip(" \x00\r")
        map_zone = zones // 2
        first = map_zone * sector * 8 + (512 if map_zone == 0 else 32)
        map_start = (first - map_zone * spare - 512) << rec[5]
        self.setup(rec[4], rec[5], zones, spare, root, map_start, sector)
        return self

    def check_map(self, repair=False):
        """Both copies, each zone's check byte, the cross-check, the free
        chains, and every fragment, as FileCore reads a map before using
        it (BeforeReadFsMap) and *CheckMap offers to mend one copy."""
        n = self.nzones
        one = self.read(self.map_start, n * self.sector)
        two = self.read(self.map_start + n * self.sector, n * self.sector)

        def good(copy):
            cross = 0
            for z in range(n):
                raw = copy[z * self.sector:(z + 1) * self.sector]
                if zone_check(raw) != raw[0]:
                    return False
                cross ^= raw[3]
            return cross == 0xFF

        g1, g2 = good(one), good(two)
        if not g1 and not g2:
            self.bad("both copies of the map are broken")
            return False
        if g1 != g2 or one != two:
            which = "second" if g1 else "first"
            if g1 and g2:
                self.bad("the two copies of the map are each whole but differ")
                self.chains_bad = True     # written again from the first, below
            else:
                self.bad("the %s copy of the map is broken (*CheckMap: \"One copy of the map "
                         "is broken\")" % which)
                if repair:
                    good_copy = one if g1 else two
                    at = self.map_start + (n * self.sector if not g2 else 0)
                    self.write(at, good_copy)
                    self.notes.append("the %s copy of the map was overwritten with the good "
                                      "one" % which)
        mp = one if g1 else two
        self.map = mp
        self.fragments = {}            # id -> [(zone, at, bits)]
        self.zone_frags = []           # zone -> [(at, bits, id or None)]
        self.free_bits_total = 0
        for z in range(n):
            raw = mp[z * self.sector:(z + 1) * self.sector]
            frags, bad = zone_fragments(self, z, raw)
            self.zone_frags.append(frags)
            for b in bad:
                self.bad(b)
                self.chains_bad = True
            for at, bits, fid in frags:
                if fid is None:
                    self.free_bits_total += bits
                    continue
                self.fragments.setdefault(fid, []).append((z, at, bits))
        return True

    def runs(self, address):
        fid = (address >> 8) & 0x1FFFFF
        out = []
        h = self.home(fid)
        frs = self.fragments.get(fid, [])
        order = sorted(frs, key=lambda f: ((f[0] - h) % self.nzones, f[1]))
        for z, at, bits in order:
            out.append((self.bit_disc(z, at), bits * self.bpmb))
        return out

    def object_read(self, address, length, offset=0):
        sector = address & 0xFF
        pos = offset + (0 if sector == 0 else (sector - 1) * self.sector)
        out = bytearray()
        for where, n in self.runs(address):
            if pos >= n:
                pos -= n
                continue
            piece = min(n - pos, length - len(out))
            out += self.read(where + pos, piece)
            pos = 0
            if len(out) >= length:
                break
        return bytes(out)

    def object_write(self, address, data):
        sector = address & 0xFF
        pos = 0 if sector == 0 else (sector - 1) * self.sector
        data = memoryview(data)
        for where, n in self.runs(address):
            if pos >= n:
                pos -= n
                continue
            piece = min(n - pos, len(data))
            self.write(where + pos, data[:piece])
            data = data[piece:]
            pos = 0
            if not data:
                return
        if data:
            raise Fail("an object is shorter than what is written to it")

    def object_bytes(self, address):
        fid = (address >> 8) & 0x1FFFFF
        return sum(bits for _, _, bits in self.fragments.get(fid, [])) * self.bpmb

    def in_map(self, address):
        return ((address >> 8) & 0x1FFFFF) in self.fragments

    def claim(self, address, length, what):
        """The space an object uses, taken back (CheckMap_Code: every
        object's fragments are returned).  Shared objects (a sector
        offset) are checked not to overlap one another."""
        fid = (address >> 8) & 0x1FFFFF
        sector = address & 0xFF
        if fid not in self.fragments:
            self.bad("%s leads to object &%X, which the map does not have" % (what, fid))
            return False
        start = 0 if sector == 0 else (sector - 1) * self.sector
        end = start + max(length, 1)
        if end > self.object_bytes(address):
            self.bad("%s is %d bytes but its object has %d" %
                     (what, length, self.object_bytes(address) - start))
        for (s2, e2, w2) in self.claimed.get(fid, []):
            if sector == 0 or (s2 < end and start < e2):
                self.bad("%s and %s share object &%X" % (what, w2, fid))
        self.claimed.setdefault(fid, []).append((start, end, what))
        return True

    def check_tree(self):
        self.claimed = {}
        self.nodes = {}                # node address -> [names, links, what]
        self.counts = {"directories": 0, "files": 0, "symbolic links": 0, "FIFOs": 0, "sockets": 0, "link names": 0,
                       "link nodes": 0, "bytes": 0, "attribute objects": 0,
                       "extended attributes": 0}
        seen = set()
        self.walk(self.root, self.root, "$", seen)
        # The root's own owner, group and mode, in a link node the map's
        # disc record leads to (Doc.Interface.Discs, "The root").
        self.root_node = struct.unpack_from("<I", self.map, 4 + ROOT_NODE)[0] \
            if self.version == G_VERSION else 0
        if self.root_node:
            self.check_root_node(self.root_node)
        for node, (names, links, what) in sorted(self.nodes.items()):
            if links is not None and names != links:
                self.bad("link node &%X (%s) says %d names lead to it and %d do" %
                         (node, what, links, names))
                if names > links or not self.unsure:
                    self.node_count[node] = names
        # What is left in the map must be the map, the boot block and the
        # root (CheckMap_Code, "Map inconsistent with directory tree").
        root_id = (self.root >> 8) & 0x1FFFFF
        self.lost = []
        for fid in sorted(self.fragments):
            if fid in (1, 2, root_id) or fid in self.claimed:
                continue
            self.lost.append(fid)
            self.bad("object &%X is in the map and no directory leads to it "
                     "(*CheckMap: \"Map inconsistent with directory tree\")" % fid)

    def walk(self, address, parent, path, seen):
        if address in seen:
            self.bad("%s is reached twice: the tree has a loop" % path)
            self.unsure.append("%s is reached twice" % path)
            return
        seen.add(address)
        head = self.object_read(address, 32)
        if head[4:8] != b"Andy":
            self.bad("%s is not a G directory" % path)
            self.unsure.append("%s cannot be read" % path)
            return
        size = struct.unpack_from("<I", head, 8)[0]
        if size < 40 or size > DIR_MOST:
            self.bad("%s says it is %d bytes long" % (path, size))
            self.unsure.append("%s cannot be read" % path)
            return
        if address != self.root:
            self.claim(address, size, path)
        b = self.object_read(address, size)
        self.counts["directories"] += 1
        if len(b) != size:
            self.bad("%s is longer than its object" % path)
            self.unsure.append("%s cannot be read" % path)
            return
        if b[0] != b[size - 4] or b[size - 8:size - 4] != b"Timm":
            self.bad("%s was written half way: its two sequence numbers or its tail "
                     "disagree" % path)
            # Salvage (Doc.Bugs.ADFSG G5, 28/11/2026; c.gcheck the same): a
            # repair takes the header as the truth, gives the tail its
            # sequence number, makes the CRC again and walks the directory
            # as it then reads; left as it was if it does not hold together.
            if not getattr(self, "repairing", False) or b[size - 8:size - 4] != b"Timm":
                self.unsure.append("%s cannot be read" % path)
                return
            b = bytearray(b)
            b[size - 4] = b[0]
            struct.pack_into("<I", b, 24, 0)
            struct.pack_into("<I", b, 24, crc32c(bytes(b)))
            b = bytes(b)
            self.salvage.append(address)
            self.notes.append("%s: its tail is given the header's sequence number and what "
                              "it holds is checked as it then reads" % path)
        z = bytearray(b)
        struct.pack_into("<I", z, 24, 0)
        crc_good = crc32c(bytes(z)) == struct.unpack_from("<I", b, 24)[0]
        if not crc_good:
            self.bad("%s's CRC does not match what is in it" % path)
            self.unsure.append("%s's CRC fails" % path)
        entries_at = struct.unpack_from("<H", b, 2)[0]
        count, names_size, parent_at = struct.unpack_from("<III", b, 12)
        name_length = struct.unpack_from("<H", b, 28)[0]
        if entries_at != (32 + name_length + 7) & ~7:
            self.bad("%s's header size is %d, not %d" % (path, entries_at,
                                                          (32 + name_length + 7) & ~7))
        heap_at = entries_at + count * 64
        if heap_at + names_size + 8 > size:
            self.bad("%s's entries and names run past its end" % path)
            if self.salvage and self.salvage[-1] == address:
                self.salvage.pop()
            self.unsure.append("%s cannot be read" % path)
            return
        if parent_at != parent:
            self.bad("%s says its parent is &%X and it is in &%X" % (path, parent_at, parent))
        last = None
        heap_used = 0
        for i in range(count):
            raw = b[entries_at + i * 64:entries_at + i * 64 + 64]
            length, addr, tw = struct.unpack_from("<QII", raw, 0)
            mode, atts, uid, gid, links = struct.unpack_from("<HHIII", raw, 16)
            name_at, nlen, flags = struct.unpack_from("<IHH", raw, 56)
            kind = (tw >> 12) & 0xF
            run = nlen + (4 if flags & FLAG_XATTR else 0)
            if flags & FLAG_BTIME and name_at + run <= names_size:
                rec = b[heap_at + name_at + run:heap_at + name_at + run + BTIME_RECORD]
                if (name_at + run + BTIME_RECORD <= names_size and
                        crc32c(b"Brth" + rec[0:8]) == struct.unpack_from("<I", rec, 8)[0]):
                    run += BTIME_RECORD
                else:
                    self.bad("an entry of %s says it keeps when it was made and its record "
                             "is not there" % path)
            if name_at + run > names_size or nlen == 0:
                self.bad("an entry of %s has its name outside the heap" % path)
                self.unsure.append("an entry of %s cannot be read" % path)
                continue
            heap_used += run
            name = name_decode(b[heap_at + name_at:heap_at + name_at + nlen])
            where = path + "." + name
            key = name_key(name)
            if last is not None and key <= last:
                self.bad("%s is out of order, or there twice, in %s" % (name, path))
            last = key
            if tw >> 16:
                self.bad("%s has reserved type bits set" % where)
            if flags & ~(FLAG_XATTR | FLAG_BTIME):
                self.bad("%s has reserved flag bits set" % where)
            if kind == KIND_LINKED:
                if length or (tw & 0xFFF) or mode or atts or uid or gid or links or flags:
                    self.bad("%s is a name of a linked file with fields of its own" % where)
                self.counts["link names"] += 1
                if not self.in_map(addr):
                    self.bad("%s leads to link node &%X, which the map does not have" %
                             (where, (addr >> 8) & 0x1FFFFF))
                    self.drop.setdefault(address, set()).add(i)
                    continue
                self.node(addr, where)
                continue
            if links != 1:
                self.bad("%s has links %d outside a link node" % (where, links))
            if flags & FLAG_XATTR:
                at = heap_at + name_at + nlen
                xaddr = struct.unpack_from("<I", b, at)[0]
                if not self.xattrs(xaddr, where):
                    self.strip.setdefault(address, set()).add(i)
            if kind == KIND_DIR:
                if not atts & ATTR_D:
                    self.bad("%s is a directory without the directory attribute" % where)
                if not self.in_map(addr):
                    self.bad("%s leads to object &%X, which the map does not have" %
                             (where, (addr >> 8) & 0x1FFFFF))
                    self.drop.setdefault(address, set()).add(i)
                    continue
                self.walk(addr, address, where, seen)
            elif kind in (KIND_FILE, KIND_SYMLINK, KIND_FIFO, KIND_SOCKET):
                if atts & ATTR_D:
                    self.bad("%s has the directory attribute and is not one" % where)
                if kind == KIND_FIFO and length:
                    self.bad("%s is a FIFO of length %d" % (where, length))
                if kind == KIND_SOCKET and length:
                    self.bad("%s is a socket of length %d" % (where, length))
                self.counts[{KIND_FILE: "files", KIND_SYMLINK: "symbolic links",
                             KIND_FIFO: "FIFOs", KIND_SOCKET: "sockets"}[kind]] += 1
                self.counts["bytes"] += length
                if not self.claim(addr, length, where):
                    self.drop.setdefault(address, set()).add(i)
            else:
                self.bad("%s is of kind %d, which G does not have" % (where, kind))
        if heap_used != names_size:
            self.bad("%s's name heap holds %d bytes and its entries use %d" %
                     (path, names_size, heap_used))

    def xattrs(self, addr, where):
        """An extended attribute object (Doc.Interface.Discs, "Extended
        attributes"): claimed, and every record proved.  False if the map
        does not have it, which a repair mends by clearing the flag."""
        if not self.in_map(addr):
            self.bad("%s's extended attributes are in object &%X, which the map does not "
                     "have" % (where, (addr >> 8) & 0x1FFFFF))
            return False
        head = self.object_read(addr, XATTR_HEAD)
        size = struct.unpack_from("<I", head, 8)[0]
        if head[0:4] != b"XAtt" or size < XATTR_HEAD or size > XATTR_MOST:
            self.bad("%s's extended attributes (&%X) are not an attribute object" %
                     (where, addr))
            self.claim(addr, XATTR_HEAD, "the extended attributes of " + where)
            return True
        self.claim(addr, size, "the extended attributes of " + where)
        self.counts["attribute objects"] += 1
        try:
            recs = xattr_decode(self.object_read(addr, size))
        except Fail as e:
            self.bad("%s's extended attributes: %s" % (where, e))
            return True
        self.counts["extended attributes"] += len(recs)
        return True

    def check_root_node(self, addr):
        raw = self.object_read(addr, 80)
        z = bytearray(raw)
        struct.pack_into("<I", z, 4, 0)
        if raw[0:4] != b"Node" or crc32c(bytes(z)) != struct.unpack_from("<I", raw, 4)[0]:
            self.bad("the disc record leads to &%X for the root's node, which is not a "
                     "link node, or one whose CRC fails" % addr)
        else:
            kind = (struct.unpack_from("<I", raw, 16 + 12)[0] >> 12) & 0xF
            if kind != KIND_DIR:
                self.bad("the root's node &%X is of kind %d" % (addr, kind))
            self.counts["link nodes"] += 1
        if not self.claim(addr, 80, "the root's node"):
            self.unsure.append("the root's node has gone")

    def node(self, addr, where):
        if addr in self.nodes:
            self.nodes[addr][0] += 1
            return
        raw = self.object_read(addr, 80)
        z = bytearray(raw)
        struct.pack_into("<I", z, 4, 0)
        if raw[0:4] != b"Node" or crc32c(bytes(z)) != struct.unpack_from("<I", raw, 4)[0]:
            self.bad("%s leads to &%X, which is not a link node, or one whose CRC fails" %
                     (where, addr))
            self.unsure.append("the link node of %s cannot be read" % where)
            self.claim(addr, 80, "the link node of " + where)
            self.nodes[addr] = [1, None, where]
            return
        self.counts["link nodes"] += 1
        self.claim(addr, 80, "the link node of " + where)
        e = raw[16:80]
        length, data, tw = struct.unpack_from("<QII", e, 0)
        links = struct.unpack_from("<I", e, 28)[0]
        flags = struct.unpack_from("<H", e, 62)[0]
        kind = (tw >> 12) & 0xF
        if kind not in (KIND_FILE, KIND_SYMLINK, KIND_FIFO):
            self.bad("the link node of %s is of kind %d" % (where, kind))
        self.counts["files"] += 1
        self.counts["bytes"] += length
        if not self.claim(data, length, "the file " + where + " leads to"):
            self.unsure.append("the file %s leads to has gone" % where)
        if flags & FLAG_XATTR:
            if not self.xattrs(struct.unpack_from("<I", raw, 8)[0], where):
                self.node_strip.add(addr)
        elif any(raw[8:16]):
            self.bad("the link node of %s has reserved bytes set" % where)
        self.nodes[addr] = [1, links, where]

    # -- mending ---------------------------------------------------------------
    def repair(self):
        """What check_tree found that can be mended, mended, in the order
        that loses least if it stops half way: entries first (a name taken
        out leaves at worst a lost object, which the map pass frees),
        counts next, the map last.  The disc must be checked again after:
        checkg does."""
        for address in self.salvage:
            size = struct.unpack_from("<I", self.object_read(address, 32), 8)[0]
            b = bytearray(self.object_read(address, size))
            if len(b) == size and b[size - 8:size - 4] == b"Timm":
                b[size - 4] = b[0]
                struct.pack_into("<I", b, 24, 0)
                struct.pack_into("<I", b, 24, crc32c(bytes(b)))
                self.object_write(address, bytes(b))
                self.notes.append("directory &%X, written half way, is written whole again"
                                  % address)
        for address in sorted(set(self.drop) | set(self.strip)):
            self.rewrite_dir(address, self.drop.get(address, set()),
                             self.strip.get(address, set()))
        for node in sorted(set(self.node_count) | self.node_strip):
            raw = bytearray(self.object_read(node, 80))
            if node in self.node_count:
                was = struct.unpack_from("<I", raw, 16 + 28)[0]
                struct.pack_into("<I", raw, 16 + 28, self.node_count[node])
                self.notes.append("link node &%X: links %d made %d, the names that lead to "
                                  "it" % (node, was, self.node_count[node]))
            if node in self.node_strip:
                flags = struct.unpack_from("<H", raw, 16 + 62)[0] & ~FLAG_XATTR
                struct.pack_into("<H", raw, 16 + 62, flags)
                raw[8:12] = bytes(4)
                self.notes.append("link node &%X: its extended attributes had gone; the flag "
                                  "is cleared" % node)
            struct.pack_into("<I", raw, 4, 0)
            struct.pack_into("<I", raw, 4, crc32c(bytes(raw)))
            self.object_write(node, bytes(raw))
        if self.lost or self.chains_bad:
            self.rewrite_map()

    def rewrite_dir(self, address, drop, strip):
        b = bytearray(self.object_read(address, struct.unpack_from(
            "<I", self.object_read(address, 32), 8)[0]))
        size = len(b)
        entries_at = struct.unpack_from("<H", b, 2)[0]
        count, names_size = struct.unpack_from("<II", b, 12)
        heap_at = entries_at + count * 64
        table, heap = bytearray(), bytearray()
        kept = 0
        name_length = struct.unpack_from("<H", b, 28)[0]
        path = name_decode(b[32:32 + name_length])
        for i in range(count):
            raw = bytearray(b[entries_at + i * 64:entries_at + i * 64 + 64])
            name_at, nlen, flags = struct.unpack_from("<IHH", raw, 56)
            name = bytes(b[heap_at + name_at:heap_at + name_at + nlen])
            extra = bytes(b[heap_at + name_at + nlen:heap_at + name_at + nlen + 4]) \
                if flags & FLAG_XATTR else b""
            if i in drop:
                self.notes.append("%s: the entry %s, which led to an object that had gone, "
                                  "is taken out" % (path, name_decode(name)))
                continue
            if flags & FLAG_BTIME:
                at = heap_at + name_at + nlen + (4 if flags & FLAG_XATTR else 0)
                rec = bytes(b[at:at + BTIME_RECORD])
                if (at + BTIME_RECORD <= heap_at + names_size and
                        crc32c(b"Brth" + rec[0:8]) == struct.unpack_from("<I", rec, 8)[0]):
                    btime = rec
                else:
                    btime = b""
                    flags &= ~FLAG_BTIME
            else:
                btime = b""
            if i in strip:
                flags &= ~FLAG_XATTR
                extra = b""
                self.notes.append("%s: %s's extended attributes had gone; the flag is "
                                  "cleared" % (path, name_decode(name)))
            struct.pack_into("<IHH", raw, 56, len(heap), nlen, flags)
            table += raw
            heap += name + extra + btime
            kept += 1
        out = bytearray(size)
        out[0:entries_at] = b[0:entries_at]
        out[entries_at:entries_at + len(table)] = table
        out[entries_at + len(table):entries_at + len(table) + len(heap)] = heap
        seq = (b[0] + 1) & 0xFF
        out[0] = seq
        struct.pack_into("<II", out, 12, kept, len(heap))
        out[size - 8:size - 4] = b"Timm"
        out[size - 4] = seq
        struct.pack_into("<I", out, 24, 0)
        struct.pack_into("<I", out, 24, crc32c(bytes(out)))
        self.object_write(address, bytes(out))

    def rewrite_map(self):
        """Every zone's fragments written again with what the tree uses
        kept and the rest free, adjacent free fragments joined, and the
        free chain linking them in order (FileCore's: the zone's link at
        bit 8, then each free fragment's first bits, each a distance on
        to the next, 0 at the last).  Both copies, with each zone's check
        byte; the cross-check bytes are left as they are."""
        root_id = (self.root >> 8) & 0x1FFFFF
        if self.unsure:
            keep = None                # everything the map has now stays
            if self.lost:
                self.notes.append("lost objects are left as they are: " + self.unsure[0] +
                                  (" (and %d more)" % (len(self.unsure) - 1)
                                   if len(self.unsure) > 1 else ""))
        else:
            keep = set(self.claimed) | {1, 2, root_id}
        out = bytearray()
        freed = 0
        for z in range(self.nzones):
            raw = bytearray(self.map[z * self.sector:(z + 1) * self.sector])
            frags = []
            for at, bits, fid in self.zone_frags[z]:
                if fid is not None and keep is not None and fid not in keep:
                    freed += bits
                    fid = None
                if fid is None and frags and frags[-1][2] is None:
                    frags[-1][1] += bits
                else:
                    frags.append([at, bits, fid])
            if frags:
                first = frags[0][0]
                end = frags[-1][0] + frags[-1][1]
                limit = self.sector * 8
                for bit in range(first, min(end, limit)):
                    raw[bit >> 3] &= ~(1 << (bit & 7)) & 0xFF
                prev = 8
                for at, bits, fid in frags:
                    if fid is None:
                        put_bits(raw, prev, at - prev, self.free_bits)
                        prev = at
                    else:
                        put_bits(raw, at, fid, self.id_len)
                    if at + bits - 1 < limit:
                        set_bit(raw, at + bits - 1)
                put_bits(raw, prev, 0, self.free_bits)
            raw[0] = zone_check(raw)
            out += raw
        self.write(self.map_start, bytes(out))
        self.write(self.map_start + self.nzones * self.sector, bytes(out))
        if freed:
            self.notes.append("%d lost objects freed, %d bytes" %
                              (len(self.lost), freed * self.bpmb))
        self.notes.append("every zone's free chain written again, both copies of the map")


def disc_listing(c, xattrs=False):
    """Every object on a checked disc: {RISC OS path below $: None for a
    directory, else (file type, bytes)}, following link nodes.  With
    xattrs, a directory is ("dir", attributes) and a file (file type,
    bytes, attributes), attributes {name: value}."""
    out = {}

    def attrs_of(address):
        head = c.object_read(address, XATTR_HEAD)
        return xattr_decode(c.object_read(address, struct.unpack_from("<I", head, 8)[0]))

    def walk(address, prefix):
        head = c.object_read(address, 32)
        size = struct.unpack_from("<I", head, 8)[0]
        b = c.object_read(address, size)
        entries_at = struct.unpack_from("<H", b, 2)[0]
        count = struct.unpack_from("<I", b, 12)[0]
        heap_at = entries_at + count * 64
        for i in range(count):
            raw = b[entries_at + i * 64:entries_at + i * 64 + 64]
            length, addr, tw = struct.unpack_from("<QII", raw, 0)
            at, nlen, flags = struct.unpack_from("<IHH", raw, 56)
            name = name_decode(b[heap_at + at:heap_at + at + nlen], "strict")
            path = prefix + name
            kind = (tw >> 12) & 0xF
            attrs = {}
            if flags & FLAG_XATTR:
                attrs = attrs_of(struct.unpack_from("<I", b, heap_at + at + nlen)[0])
            if kind == KIND_LINKED:
                whole = c.object_read(addr, 80)
                node = whole[16:]
                length, addr, tw = struct.unpack_from("<QII", node, 0)
                kind = (tw >> 12) & 0xF
                if struct.unpack_from("<H", node, 62)[0] & FLAG_XATTR:
                    attrs = attrs_of(struct.unpack_from("<I", whole, 8)[0])
            if kind == KIND_DIR:
                out[path] = ("dir", attrs) if xattrs else None
                walk(addr, path + ".")
            elif xattrs:
                out[path] = (tw & 0xFFF, c.object_read(addr, length), attrs)
            else:
                out[path] = (tw & 0xFFF, c.object_read(addr, length))

    walk(c.root, "")
    return out


def host_listing(top):
    """The same for a host directory, named as add_tree names things."""
    out = {}

    def walk(path, prefix):
        for leaf in sorted(os.listdir(path)):
            full = os.path.join(path, leaf)
            name, ftype = riscos_name(leaf)
            if os.path.isdir(full):
                out[prefix + name] = None
                walk(full, prefix + name + ".")
            elif os.path.isfile(full):
                with open(full, "rb") as h:
                    out[prefix + name] = (ftype, h.read())

    walk(top, "")
    return out


def partition(f, number):
    """Where MBR partition `number` (1 to 4) of a card image starts and
    how many sectors it has, and its type."""
    f.seek(0)
    mbr = f.read(512)
    if mbr[510:512] != b"\x55\xAA":
        raise Fail("no MBR")
    e = mbr[446 + 16 * (number - 1):446 + 16 * number]
    ptype = e[4]
    start, count = struct.unpack_from("<II", e, 8)
    if ptype == 0 or count == 0:
        raise Fail("partition %d is empty" % number)
    return start * SECTOR, count, ptype
