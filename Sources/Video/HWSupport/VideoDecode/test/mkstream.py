# Writes a small HEVC byte stream (VPS, SPS, PPS, an IDR and a P slice
# with weighted prediction and WPP entry points) for the rpivid host test.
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
def ptl(w):
    w.u(2,0); w.u(1,0); w.u(5,1); w.u(32,0x60000000)
    w.u(1,1); w.u(1,0); w.u(1,0); w.u(1,1); w.u(43,0); w.u(1,0); w.u(8,93)
v=W(); v.u(4,0); v.u(1,1); v.u(1,1); v.u(6,0); v.u(3,0); v.u(1,1); v.u(16,0xffff); ptl(v)
v.u(1,1); v.ue(4); v.ue(2); v.ue(0); v.u(6,0); v.ue(0); v.u(1,0); v.u(1,0); v.trail()
s=W(); s.u(4,0); s.u(3,0); s.u(1,1); ptl(s); s.ue(0); s.ue(1); s.ue(352); s.ue(288); s.u(1,0)
s.ue(0); s.ue(0); s.ue(4); s.u(1,1); s.ue(4); s.ue(2); s.ue(0)
s.ue(0); s.ue(2); s.ue(0); s.ue(3); s.ue(1); s.ue(1); s.u(1,0); s.u(1,1); s.u(1,1); s.u(1,0)
s.ue(1); s.ue(1); s.ue(0); s.ue(0); s.u(1,1)       # one st RPS: -1 used
s.u(1,0); s.u(1,1); s.u(1,1); s.u(1,0); s.u(1,0); s.trail()
p=W(); p.ue(0); p.ue(0); p.u(1,0); p.u(1,0); p.u(3,0); p.u(1,1); p.u(1,1); p.ue(0); p.ue(0); p.se(0)
p.u(1,0); p.u(1,0); p.u(1,1); p.ue(1); p.se(0); p.se(0); p.u(1,1); p.u(1,1); p.u(1,0); p.u(1,0)
p.u(1,0); p.u(1,1); p.u(1,1); p.u(1,1); p.u(1,1); p.u(1,0); p.se(0); p.se(0); p.u(1,0); p.u(1,0)
p.ue(0); p.u(1,0); p.u(1,0); p.trail()
i=W(); i.u(1,1); i.u(1,0); i.ue(0); i.ue(2); i.u(1,1); i.u(1,1); i.se(3); i.se(-2); i.se(1)
i.u(1,1); i.u(1,0); i.se(1); i.se(-1); i.u(1,1); i.ue(2); i.ue(7); i.u(8,0x40); i.u(8,0x31); i.align()
ihdr=len(i.b)//8
P=W(); P.u(1,1); P.ue(0); P.ue(1); P.u(8,1); P.u(1,1); P.u(1,1); P.u(1,0); P.u(1,0); P.u(1,0)
P.u(1,1)                                   # cabac_init_flag
P.ue(6); P.se(-1); P.u(1,1); P.u(1,1); P.se(3); P.se(-5); P.se(2); P.se(4); P.se(-1); P.se(-3)
P.ue(2); P.se(-4); P.se(0); P.se(0); P.u(1,0); P.u(1,0); P.ue(0); P.align()
phdr=len(P.b)//8
data=bytes([0,0,0,0x11,0x22,0,0,1,0x33]+[0x55]*40)     # needs emulation prevention
out=nal(32,v.bytes())+nal(33,s.bytes())+nal(34,p.bytes())+nal(19,i.bytes()+data)+nal(1,P.bytes()+data)
open(sys.argv[1],'wb').write(out)
print(ihdr, phdr)
