#include "check.h"
#include "block.gen.c"
uint32_t asm_host_swi(uint32_t n) { (void)n; return 0; }
static void clear(void) { memset(ASM_P(d_buf), 0, 128); }
static void fill(void) { unsigned i; for (i = 0; i < 32; i++) st32(d_buf + 4 * i, 100 + i); }
#define W(off) ld32(d_buf + 32 + (off))
int main(void)
{
  asm_setup();
  r0 = 1; r1 = 2; r2 = 3; r3 = 4;
  clear(); r10 = d_buf + 32; f_stmia(); CHECK("ia0", W(0), 1); CHECK("ia3", W(12), 4); CHECK("ia4", W(16), 0); CHECK("ia-4", W(-4), 0); CHECK("r10", r10, d_buf + 32);
  clear(); r10 = d_buf + 32; f_stmib(); CHECK("ib0", W(0), 0); CHECK("ib1", W(4), 1); CHECK("ib4", W(16), 4);
  clear(); r10 = d_buf + 32; f_stmda(); CHECK("da0", W(0), 4); CHECK("da-12", W(-12), 1); CHECK("da4", W(4), 0);
  clear(); r10 = d_buf + 32; f_stmdb(); CHECK("db-16", W(-16), 1); CHECK("db-4", W(-4), 4); CHECK("db0", W(0), 0); CHECK("dbwb", r10, d_buf + 16);
  fill(); r10 = d_buf + 32; f_ldmia(); CHECK("ldmia r0", r0, 108); CHECK("r2", r2, 110); CHECK("wb", r10, d_buf + 44);
  fill(); r10 = d_buf + 32; f_ldmib(); CHECK("ldmib r0", r0, 109); CHECK("r2", r2, 110); CHECK("r4", r4, 111); CHECK("nowb", r10, d_buf + 32);
  fill(); r10 = d_buf + 32; f_ldmda(); CHECK("ldmda r0", r0, 106); CHECK("r1", r1, 107); CHECK("r2", r2, 108); CHECK("wb", r10, d_buf + 20);
  fill(); r10 = d_buf + 32; f_ldmdb(); CHECK("ldmdb r5", r5, 105); CHECK("r6", r6, 106); CHECK("r7", r7, 107);
  fill(); r10 = d_buf + 32; f_baseinlist(); CHECK("base r1", r1, 108); CHECK("base r10", r10, 109);
  sp = ASM_DATA(asm_stack, sizeof asm_stack); lr = 0x1234;
  f_pushpop(); CHECK("pop r4", r4, 44); CHECK("pop r5", r5, 55); CHECK("lr", lr, 0x1234); CHECK("sp", sp, ASM_DATA(asm_stack, sizeof asm_stack));
  r0 = 7; r1 = 8; r2 = 9; lr = 0x4321;
  f_stmfd_ldmfd(); CHECK("fd r0", r0, 7); CHECK("fd r2", r2, 9); CHECK("fd lr", lr, 0x4321);
  DONE();
}
