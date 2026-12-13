# Writes a small HEVC byte stream (VPS, SPS, PPS, an IDR and a P slice
# with weighted prediction and WPP entry points) for the rpivid host test:
#   python3 mkstream.py OUT [scale|ten HEADER]
import sys
class W:
    def __init__(s): s.b=[]
    def u(s,n,v):
        for i in range(n-1,-1,-1): s.b.append((v>>i)&1)
    def ue(s,v):
        v+=1; n=v.bit_length(); s.u(n-1,0); s.u(n,v)
    def se(s,v): s.ue(2*v-1 if v>0 else -2*v)
    def trail(s):
        s.u(1,1)
        while len(s.b)%8: s.u(1,0)
    def align(s):
        s.u(1,1)
        while len(s.b)%8: s.u(1,0)
    def bytes(s):
        out=bytearray()
        for i in range(0,len(s.b),8):
            v=0
            for k in s.b[i:i+8]: v=v*2+k
            out.append(v)
        return bytes(out)
def ep(rbsp):
    out=bytearray(); z=0
    for c in rbsp:
        if z>=2 and c<=3: out.append(3); z=0
        out.append(c); z = z+1 if c==0 else 0
    return bytes(out)
def nal(t,payload,tid=1):
    return b'\0\0\0\1'+bytes([t<<1,tid])+ep(payload)
# Mode: none (the original stream, unchanged), "scale" (scaling lists in
# the SPS and in PPS 0; the P slice uses PPS 1, which has none) or "ten"
# (the same with 10-bit samples, Main 10).  For the modes a C header of
# the stream and what a model of H.265 7.3.4/7.4.5 and of both engines'
# layouts (Doc.Plans.Pi5GPU 7.1) says the lists come to.
mode = sys.argv[2] if len(sys.argv) > 2 else ''
scale = mode in ('scale', 'ten')
depth = 10 if mode == 'ten' else 8
def ptl(w):
    w.u(2,0); w.u(1,0); w.u(5,2 if depth==10 else 1); w.u(32,0x20000000 if depth==10 else 0x60000000)
    w.u(1,1); w.u(1,0); w.u(1,0); w.u(1,1); w.u(43,0); w.u(1,0); w.u(8,93)

# --- the scaling list model -------------------------------------------------
def diag(n):                      # 6.5.3, as (x, y) by coefficient
    out=[]; x=y=0
    while len(out)<n*n:
        while y>=0:
            if x<n and y<n: out.append((x,y))
            y-=1; x+=1
        y=x; x=0
    return out
INTRA=[16,16,16,16,16,16,16,16,16,16,17,16,17,16,17,18,17,18,18,17,18,21,19,20,21,20,19,21,24,22,22,24,
       24,22,22,24,25,25,27,30,27,25,25,29,31,35,35,31,29,36,41,44,41,36,47,54,54,47,65,70,65,88,88,115]
INTER=[16,16,16,16,16,16,16,16,16,16,17,17,17,17,17,18,18,18,18,18,18,20,20,20,20,20,20,20,24,24,24,24,
       24,24,24,24,25,25,25,25,25,25,25,28,28,28,28,28,28,33,33,33,33,33,41,41,41,41,54,54,54,71,71,91]
def raster(size, coefs):          # coefficients by i into raster order
    n=4 if size==0 else 8; r=[0]*(n*n)
    for i,(x,y) in enumerate(diag(n)): r[y*n+x]=coefs[i]
    return r
def default(size, m):
    return ([16]*16 if size==0 else raster(1, INTRA if m<3 else INTER)), 16
def matrices(size): return [0,3] if size==3 else list(range(6))
# A plan: {(size, m): ('copy', delta) | ('explicit', dc, coefs-by-i)}.
def coefs(seed, n):
    return [1 + (seed*37 + i*29 + (i*i*7)) % 200 for i in range(n)]
def encode(w, plan):
    lists={}
    for size in range(4):
        for m in matrices(size):
            k=plan.get((size,m),('copy',0))
            n=16 if size==0 else 64
            if k[0]=='copy':
                w.u(1,0); w.ue(k[1])
                if k[1]==0: lists[(size,m)]=default(size,m)
                else: lists[(size,m)]=lists[(size, m-k[1]*(3 if size==3 else 1))]
            else:
                dc,c=k[1],k[2]
                w.u(1,1); nxt=8
                if size>1: w.se(dc-8); nxt=dc
                for v in c:
                    d=(v-nxt)%256
                    if d>127: d-=256
                    w.se(d); nxt=v
                lists[(size,m)]=(raster(size,c), dc if size>1 else 16)
    return lists
SPS_PLAN={(0,0):('explicit',0,coefs(1,16)), (0,1):('copy',1), (0,3):('explicit',0,coefs(2,16)),
          (0,4):('copy',1), (1,1):('explicit',0,coefs(3,64)), (1,2):('copy',1),
          (1,4):('explicit',0,coefs(4,64)), (1,5):('copy',5), (2,0):('explicit',20,coefs(5,64)),
          (2,1):('copy',1), (2,3):('explicit',7,coefs(6,64)), (3,0):('explicit',30,coefs(7,64)),
          (3,3):('copy',1)}
PPS_PLAN={(1,3):('explicit',0,coefs(8,64)), (3,3):('explicit',9,coefs(9,64)), (2,5):('copy',2)}

def rkv(lists):                   # Linux rkvdec's 1,360 bytes (rkvdec-hevc-common.c facts)
    def tr(l,n): return [l[(i%n)*n + i//n] for i in range(n*n)]   # out[x*n+y] = in[y*n+x]
    out=[]
    for m in range(6): out+=tr(lists[(0,m)][0],4)
    for m in range(6): out+=tr(lists[(1,m)][0],8)
    for m in range(6): out+=tr(lists[(2,m)][0],8)
    out+=tr(lists[(3,0)][0],8)+[0]*128+tr(lists[(3,3)][0],8)+[0]*128
    for m in range(6): out+=lists[(0,m)][0]
    out+=[lists[(2,m)][1] for m in range(6)]+[lists[(3,0)][1],0,0,lists[(3,3)][1],0,0]+[0]*4
    assert len(out)==1360
    return out
def rpi(lists):                   # hevc_d's 4,064 bytes (populate_scaling_factors facts)
    def up(l,blk,dc):
        r=blk//8; o=[l[(y//r)*8 + x//r] for y in range(blk) for x in range(blk)]; o[0]=dc; return o
    out=[]
    for m in range(6): out+=lists[(0,m)][0]
    for m in range(6): out+=lists[(1,m)][0]
    for m in range(6): out+=up(lists[(2,m)][0],16,lists[(2,m)][1])
    for m in (0,3): out+=up(lists[(3,m)][0],32,lists[(3,m)][1])
    assert len(out)==4064
    return out

v=W(); v.u(4,0); v.u(1,1); v.u(1,1); v.u(6,0); v.u(3,0); v.u(1,1); v.u(16,0xffff); ptl(v)
v.u(1,1); v.ue(4); v.ue(2); v.ue(0); v.u(6,0); v.ue(0); v.u(1,0); v.u(1,0); v.trail()
s=W(); s.u(4,0); s.u(3,0); s.u(1,1); ptl(s); s.ue(0); s.ue(1); s.ue(352); s.ue(288); s.u(1,0)
s.ue(depth-8); s.ue(depth-8); s.ue(4); s.u(1,1); s.ue(4); s.ue(2); s.ue(0)
s.ue(0); s.ue(2); s.ue(0); s.ue(3); s.ue(1); s.ue(1)
if scale:
    s.u(1,1); s.u(1,1); sps_lists=encode(s,SPS_PLAN)
else:
    s.u(1,0)
s.u(1,1); s.u(1,1); s.u(1,0)
s.ue(1); s.ue(1); s.ue(0); s.ue(0); s.u(1,1)       # one st RPS: -1 used
s.u(1,0); s.u(1,1); s.u(1,1); s.u(1,0); s.u(1,0); s.trail()
def pps(pid, lists):
    p=W(); p.ue(pid); p.ue(0); p.u(1,0); p.u(1,0); p.u(3,0); p.u(1,1); p.u(1,1); p.ue(0); p.ue(0); p.se(0)
    p.u(1,0); p.u(1,0); p.u(1,1); p.ue(1); p.se(0); p.se(0); p.u(1,1); p.u(1,1); p.u(1,0); p.u(1,0)
    p.u(1,0); p.u(1,1); p.u(1,1); p.u(1,1); p.u(1,1); p.u(1,0); p.se(0); p.se(0)
    got=None
    if lists: p.u(1,1); got=encode(p,lists)
    else: p.u(1,0)
    p.u(1,0); p.ue(0); p.u(1,0); p.u(1,0); p.trail()
    return p, got
p,_=pps(0, None) if not scale else (None,None)
if scale:
    p,pps_lists=pps(0, PPS_PLAN); p1,_=pps(1, None)
i=W(); i.u(1,1); i.u(1,0); i.ue(0); i.ue(2); i.u(1,1); i.u(1,1); i.se(3); i.se(-2); i.se(1)
i.u(1,1); i.u(1,0); i.se(1); i.se(-1); i.u(1,1); i.ue(2); i.ue(7); i.u(8,0x40); i.u(8,0x31); i.align()
ihdr=len(i.b)//8
P=W(); P.u(1,1); P.ue(1 if scale else 0); P.ue(1); P.u(8,1); P.u(1,1); P.u(1,1); P.u(1,0); P.u(1,0); P.u(1,0)
P.u(1,1)                                   # cabac_init_flag
P.ue(6); P.se(-1); P.u(1,1); P.u(1,1); P.se(3); P.se(-5); P.se(2); P.se(4); P.se(-1); P.se(-3)
P.ue(2); P.se(-4); P.se(0); P.se(0); P.u(1,0); P.u(1,0); P.ue(0); P.align()
phdr=len(P.b)//8
data=bytes([0,0,0,0x11,0x22,0,0,1,0x33]+[0x55]*40)     # needs emulation prevention
out=nal(32,v.bytes())+nal(33,s.bytes())+nal(34,p.bytes())
if scale: out+=nal(34,p1.bytes())
out+=nal(19,i.bytes()+data)+nal(1,P.bytes()+data)
open(sys.argv[1],'wb').write(out)
print(ihdr, phdr)
if len(sys.argv) > 3:                     # the C header
    def arr(name, vals):
        return 'static const unsigned char %s[%d] = {%s};\n' % (name, len(vals), ','.join(str(x) for x in vals))
    def flat(lists):
        o=[]
        for size in range(4):
            for m in matrices(size): o+=lists[(size,m)][0]
        o+=[lists[(2,m)][1] for m in range(6)]+[lists[(3,m)][1] for m in (0,3)]
        return o                          # hevc_scaling_t's layout
    with open(sys.argv[3],'w') as h:
        h.write('/* mkstream.py %s: generated, do not edit. */\n' % mode)
        h.write(arr('%s_stream' % mode, list(out)))
        h.write(arr('%s_sps_lists' % mode, flat(sps_lists)))
        h.write(arr('%s_pps_lists' % mode, flat(pps_lists)))
        h.write(arr('%s_rkv' % mode, rkv(pps_lists)))
        h.write(arr('%s_rpi' % mode, rpi(pps_lists)))
        h.write(arr('%s_rpi_sps' % mode, rpi(sps_lists)))
