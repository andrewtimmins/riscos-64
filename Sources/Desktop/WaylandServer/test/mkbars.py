#!/usr/bin/env python3
"""mkbars.py: H.264 Annex B test clips with exactly known samples (tvhvs,
Doc.Plans.VideoDisplay 13).  Every picture's macroblocks are I_PCM (raw
samples), or P_Skip, so the decoder's output is the samples written here,
whatever the decoder: a colour-bar card with its matrix (BT.601 or BT.709,
limited or full range) signalled in the SPS's VUI, and a panning bar for
tearing.  Baseline profile, CAVLC, one slice a picture, an access unit
delimiter before each picture (as wl-vdec splits a stream).

  mkbars.py bars <out.h264> <w> <h> <601|709> <limited|full> <frames>
  mkbars.py pan  <out.h264> <w> <h> <frames>

The IDR picture is mid grey in a few bits a macroblock and the picture
itself comes in the P pictures after it, 1,100 I_PCM macroblocks each,
because the VideoCore takes no access unit over 512 KB.  Played with
wl-vdec (test/clients): bars 1280 720 709 limited 50 is a card whose 75%
bars must read 191 on the screen in BT.709 and BT.601 alike.
"""
import sys

class Bits:
    def __init__(self):
        self.b = bytearray(); self.cur = 0; self.n = 0
    def u(self, n, v):
        for i in range(n - 1, -1, -1):
            self.cur = (self.cur << 1) | ((v >> i) & 1); self.n += 1
            if self.n == 8:
                self.b.append(self.cur); self.cur = 0; self.n = 0
    def ue(self, v):
        v += 1; k = v.bit_length()
        self.u(k - 1, 0); self.u(k, v)
    def se(self, v):
        self.ue(2 * v - 1 if v > 0 else -2 * v)
    def aligned(self):
        return self.n == 0
    def bytes_(self, data):
        assert self.n == 0
        self.b += data
    def trailing(self):
        self.u(1, 1)
        while self.n != 0:
            self.u(1, 0)
        return bytes(self.b)

def nal(ref_idc, typ, rbsp):
    out = bytearray(b'\x00\x00\x00\x01'); out.append((ref_idc << 5) | typ)
    zeros = 0
    for c in rbsp:
        if zeros >= 2 and c <= 3:
            out.append(3); zeros = 0
        out.append(c)
        zeros = zeros + 1 if c == 0 else 0
    return bytes(out)

def sps(w, h, matrix, full):
    b = Bits()
    mbw, mbh = (w + 15) // 16, (h + 15) // 16
    b.u(8, 66); b.u(1, 1); b.u(1, 1); b.u(4, 0); b.u(2, 0); b.u(8, 40)
    b.ue(0)                      # sps id
    b.ue(0)                      # log2_max_frame_num_minus4: 16 frame numbers
    b.ue(2)                      # pic_order_cnt_type 2: output order = decode order
    b.ue(1)                      # max_num_ref_frames
    b.u(1, 0)                    # gaps
    b.ue(mbw - 1); b.ue(mbh - 1)
    b.u(1, 1)                    # frame_mbs_only
    b.u(1, 1)                    # direct_8x8_inference
    crop_r, crop_b = (mbw * 16 - w) // 2, (mbh * 16 - h) // 2
    if crop_r or crop_b:
        b.u(1, 1); b.ue(0); b.ue(crop_r); b.ue(0); b.ue(crop_b)
    else:
        b.u(1, 0)
    b.u(1, 1)                    # vui
    b.u(1, 0); b.u(1, 0)         # aspect, overscan
    b.u(1, 1); b.u(3, 5); b.u(1, 1 if full else 0); b.u(1, 1)
    if matrix == 709:
        b.u(8, 1); b.u(8, 1); b.u(8, 1)
    else:
        b.u(8, 6); b.u(8, 6); b.u(8, 6)
    b.u(1, 0)                    # chroma loc
    b.u(1, 1); b.u(32, 1); b.u(32, 50); b.u(1, 1)   # 25 frames a second
    b.u(1, 0); b.u(1, 0)         # hrd
    b.u(1, 0)                    # pic_struct
    b.u(1, 1); b.u(1, 1); b.ue(0); b.ue(0); b.ue(16); b.ue(16); b.ue(0); b.ue(1)
    return nal(3, 7, b.trailing())

def pps():
    b = Bits()
    b.ue(0); b.ue(0); b.u(1, 0); b.u(1, 0); b.ue(0); b.ue(0); b.ue(0); b.u(1, 0); b.u(2, 0)
    b.se(0); b.se(0); b.se(0); b.u(1, 1); b.u(1, 0); b.u(1, 0)
    return nal(3, 8, b.trailing())

def aud(t):
    b = Bits(); b.u(3, t)
    return nal(0, 9, b.trailing())

def mb_pcm(b, Y, U, V, mx, my, w):
    while not b.aligned():
        b.u(1, 0)
    data = bytearray()
    for y in range(16):
        r = (my * 16 + y) * w + mx * 16
        data += Y[r:r + 16]
    cw = w // 2
    for P in (U, V):
        for y in range(8):
            r = (my * 8 + y) * cw + mx * 8
            data += P[r:r + 8]
    b.bytes_(bytes(max(1, c) for c in data))   # pcm samples of 0: avoided

def idr_grey(w, h):
    """An IDR picture of mid grey (128, 128, 128) in a few bits a
    macroblock: each Intra 16x16 DC predicted with nothing coded, from 128
    at the first and its neighbours after (8.3.3, 8.3.4).  The VideoCore
    takes an access unit of 512 KB at most (VideoDecode c.vcengine), so
    the picture itself comes in the P pictures after (paint)."""
    b = Bits()
    mbw, mbh = (w + 15) // 16, (h + 15) // 16
    b.ue(0); b.ue(7); b.ue(0); b.u(4, 0); b.ue(0)
    b.u(1, 0); b.u(1, 0)         # dec_ref_pic_marking
    b.se(0); b.ue(1)             # qp delta, deblocking off
    for my in range(mbh):
        for mx in range(mbw):
            b.ue(3)              # I_16x16_2_0_0: DC, no chroma or luma AC
            b.ue(0)              # intra_chroma_pred_mode DC
            b.se(0)              # mb_qp_delta
            b.u(1, 1)            # Intra16x16DCLevel coeff_token: no coefficients (nC 0)
    return nal(3, 5, b.trailing())

PAINT = 1100                     # I_PCM macroblocks a picture: under 512 KB

def pslice(frame_num, Y, U, V, w, h, changed):
    """A P picture: the macroblocks in changed as I_PCM, the rest skipped."""
    b = Bits()
    mbw, mbh = (w + 15) // 16, (h + 15) // 16
    b.ue(0); b.ue(5); b.ue(0); b.u(4, frame_num & 15)
    b.u(1, 0)                    # num_ref_idx_active_override
    b.u(1, 0)                    # ref_pic_list_modification_flag_l0
    b.u(1, 0)                    # adaptive_ref_pic_marking_mode_flag
    b.se(0); b.ue(1)
    skip = 0
    for my in range(mbh):
        for mx in range(mbw):
            if (mx, my) in changed:
                b.ue(skip); skip = 0
                b.ue(30)         # I_PCM in a P slice (5 + 25)
                mb_pcm(b, Y, U, V, mx, my, mbw * 16)
            else:
                skip += 1
    if skip:
        b.ue(skip)
    return nal(2, 1, b.trailing())

def rgb2ycc(r, g, bl, matrix, full):
    kr, kb = (0.2126, 0.0722) if matrix == 709 else (0.299, 0.114)
    kg = 1 - kr - kb
    R, G, B = r / 255, g / 255, bl / 255
    y = kr * R + kg * G + kb * B
    cb = (B - y) / (2 * (1 - kb)); cr = (R - y) / (2 * (1 - kr))
    if full:
        return (round(y * 255), round(128 + cb * 255), round(128 + cr * 255))
    return (round(16 + 219 * y), round(128 + 224 * cb), round(128 + 224 * cr))

def bars_rgb(x, y, w, h):
    """75% bars over the top two thirds; under them full-intensity primaries
    and secondaries; the bottom sixth a grey ramp on the left and one- and
    two-pixel black and white lines on the right (scaling quality)."""
    if y < h * 2 // 3:
        i = x * 7 // w
        c = [(191, 191, 191), (191, 191, 0), (0, 191, 191), (0, 191, 0), (191, 0, 191), (191, 0, 0), (0, 0, 191)][i]
        return c
    if y < h * 5 // 6:
        i = x * 8 // w
        return [(255, 255, 255), (255, 255, 0), (0, 255, 255), (0, 255, 0), (255, 0, 255), (255, 0, 0), (0, 0, 255), (0, 0, 0)][i]
    if x < w // 2:
        v = x * 255 // (w // 2 - 1)
        return (v, v, v)
    q = (x - w // 2)
    if q < w // 4:
        v = 255 if (x & 1) else 0          # one-pixel lines
    else:
        v = 255 if (y & 2) else 0          # two-pixel lines, across
    return (v, v, v)

def picture(w, h, f):
    W, H = (w + 15) // 16 * 16, (h + 15) // 16 * 16
    Y = bytearray(W * H); U = bytearray(W * H // 4); V = bytearray(W * H // 4)
    for y in range(H):
        for x in range(W):
            Y[y * W + x] = f(min(x, w - 1), min(y, h - 1))[0]
    for y in range(H // 2):
        for x in range(W // 2):
            s = [f(min(2 * x + dx, w - 1), min(2 * y + dy, h - 1)) for dx in (0, 1) for dy in (0, 1)]
            U[y * (W // 2) + x] = round(sum(c[1] for c in s) / 4)
            V[y * (W // 2) + x] = round(sum(c[2] for c in s) / 4)
    return Y, U, V

def main():
    kind, out = sys.argv[1], sys.argv[2]
    w, h = int(sys.argv[3]), int(sys.argv[4])
    data = bytearray()
    if kind == 'bars':
        matrix, full, frames = int(sys.argv[5]), sys.argv[6] == 'full', int(sys.argv[7])
        cache = {}
        def f(x, y):
            c = bars_rgb(x, y, w, h)
            if c not in cache:
                cache[c] = rgb2ycc(*c, matrix, full)
            return cache[c]
        Y, U, V = picture(w, h, f)
        data += aud(0) + sps(w, h, matrix, full) + pps() + idr_grey(w, h)
        mbs = [(mx, my) for my in range((h + 15) // 16) for mx in range((w + 15) // 16)]
        for n in range(1, frames):
            todo = set(mbs[(n - 1) * PAINT:n * PAINT])
            data += aud(1) + pslice(n, Y, U, V, w, h, todo)
    else:
        frames = int(sys.argv[5])
        grey, white = rgb2ycc(96, 96, 96, 709, False), rgb2ycc(235, 235, 235, 709, False)
        bar = 32
        def pic_at(n):
            x0 = (n * 16) % w
            W, H = (w + 15) // 16 * 16, (h + 15) // 16 * 16
            row = bytearray(white[0] if x0 <= x < x0 + bar else grey[0] for x in range(W))
            crow = [bytearray((white if x0 <= 2 * x < x0 + bar else grey)[k] for x in range(W // 2)) for k in (1, 2)]
            return bytes(row) * H, bytes(crow[0]) * (H // 2), bytes(crow[1]) * (H // 2)
        Y, U, V = pic_at(0)
        data += aud(0) + sps(w, h, 709, False) + pps() + idr_grey(w, h)
        mbh = (h + 15) // 16
        mbs = [(mx, my) for my in range(mbh) for mx in range((w + 15) // 16)]
        npaint = (len(mbs) + PAINT - 1) // PAINT
        for n in range(1, npaint + 1):
            data += aud(1) + pslice(n, Y, U, V, w, h, set(mbs[(n - 1) * PAINT:n * PAINT]))
        for n in range(1, frames):
            Y, U, V = pic_at(n)
            x_old, x_new = ((n - 1) * 16) % w, (n * 16) % w
            cols = {c // 16 for c in range(x_old, x_old + bar)} | {c // 16 for c in range(x_new, x_new + bar)}
            data += aud(1) + pslice(npaint + n, Y, U, V, w, h,
                                    {(c, r) for c in cols if c < (w + 15) // 16 for r in range(mbh)})
    open(out, 'wb').write(data)
    print(out, len(data), 'bytes')

main()
