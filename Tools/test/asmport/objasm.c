#include "check.h"
#include "objasm.gen.c"
uint32_t asm_host_swi(uint32_t n) { (void)n; return 0; }
int main(void)
{
  int i;
  asm_setup();
  f_sizes();
  CHECK("size", r0, 20); CHECK("Count", r2, 4); CHECK("Flag", r3, 9); CHECK("Mask", r4, 0xF0 | 0x20);
  CHECK("addr", r5, d_words); CHECK("DCD words", r6, 3);
  CHECK("words", ld32(d_words + 8), 3); CHECK("bytes", ld8(d_bytes + 1), 'b'); CHECK("bytes2", ld8(d_bytes + 4), 0x41); CHECK("bytes3", ld8(d_bytes + 5), 'B');
  CHECK("half", ld16(d_half + 2), 0xCAFE); CHECK("here", ld32(d_here), d_words); CHECK("here+8", ld32(d_here + 4), d_words + 8);
  CHECK("ptr0", ld32(d_ptrs), ASM_FUNC(f_inc)); CHECK("msg", ld8(d_msg + 4), 'o'); CHECK("aligned", d_half % 4, 0);
  f_macros(); CHECK("macro1", r0, 7); CHECK("macro2", r1, 200); CHECK("var", r2, 3);
  f_conds(); CHECK("conds", r0, 12);
  f_loops(); CHECK("while", r0, 0 + 1 + 2 + 3); CHECK("local back", r1, 5); CHECK("local fwd", r2, 1);
  sp = ASM_DATA(asm_stack, sizeof asm_stack); lr = 0x777;
  r0 = 5; f_callall();    /* inc, dec, dbl, then inc again: ((5+1)-1)*2+1 */
  CHECK("callall", r0, 11); CHECK("sp kept", sp, ASM_DATA(asm_stack, sizeof asm_stack));
  for (i = 0; i < 6; i++) { r0 = (uint32_t)i; f_jumptab(); CHECK("jumptab", r0, i < 4 ? 10u + (unsigned)i : 0xFFFFFFFFu); }
  f_maps(); CHECK("fldA", r0, 0); CHECK("fldB", r1, 4); CHECK("fldC", r2, 12); CHECK("size", r3, 13);
  r0 = d_msg; f_strlen(); CHECK("strlen", r0, 5);
  DONE();
}
