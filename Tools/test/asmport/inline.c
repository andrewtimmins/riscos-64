#include "check.h"
#include "inline.gen.c"
uint32_t asm_host_swi(uint32_t n) { (void)n; return 0; }
int main(void)
{
  asm_setup();
  r0 = 5; f_addsq(); CHECK("addsq", r0, 33);
  r0 = 0xF0F0; f_count(); CHECK("count", r0, 8);
  f_letter(); CHECK("letter", r0, 'a');
  f_shift(); CHECK("shift", r0, 16 + 5);       /* EOR R0,R0,#(8 AND 3) = 0 */
  CHECK("EQUD", ld32(d_table), 0x100); CHECK("EQUW", ld16(d_table + 4), 2); CHECK("EQUB", ld8(d_table + 6), 3);
  CHECK("EQUS", ld8(d_table + 7), 'a'); CHECK("EQUS2", ld8(d_table + 8), 'b'); CHECK("zero", ld8(d_table + 9), 0);
  DONE();
}
