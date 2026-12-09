#include "check.h"
#include "mem.gen.c"
uint32_t asm_host_swi(uint32_t n) { (void)n; return 0; }
int main(void)
{
  asm_setup();
  f_load1();
  CHECK("r0", r0, 0x11223344); CHECK("r1", r1, 0x55667788); CHECK("r2", r2, 0x99AABBCC);
  CHECK("r3", r3, 0x99AABBCC); CHECK("r4", r4, 0x99AABBCC); CHECK("r5", r5, 0xDDEEFF00);
  CHECK("r6", r6, 12); CHECK("r7", r7, 0x44112233); CHECK("r10", r10, 0x99AABBCC);
  f_load2();
  CHECK("ldrb", r0, 0xFF); CHECK("ldrsb", r1, 0xFFFFFFFF); CHECK("ldrsb7f", r2, 0x7F); CHECK("ldrb reg", r3, 0x80);
  CHECK("ldrh", r5, 0x8001); CHECK("ldrsh", r6, 0xFFFF8001); CHECK("ldrsh2", r7, 0xFFFFFFFE); CHECK("ldrh2", r8, 0xFFFE);
  CHECK("post", r9, 1); CHECK("pre wb", r12, 1); CHECK("r11", r11, d_bytes);
  f_store1();
  CHECK("w0", ld32(d_out), 0xAABBCCDD);
  CHECK("b4", ld8(d_out + 4), 0xDD);
  CHECK("h6", ld16(d_out + 6), 0xCCDD);
  CHECK("w8", ld32(d_out + 8), 0xAABBCCDD);
  CHECK("w12", ld32(d_out + 12), 0xDDBBCCDD);
  CHECK("b15", ld8(d_out + 15), 0xAABBCCDD & 0xFF);
  CHECK("r1", r1, d_out);
  CHECK("r11", r11, d_out + 16);
  DONE();
}
