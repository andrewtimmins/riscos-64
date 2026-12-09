#include "check.h"
#include "rt26.gen.c"
uint32_t asm_host_swi(uint32_t n) { (void)n; return 0; }
int main(void)
{
  asm_setup();
  f_test26();
  CHECK("flags kept over BL", r1, 1);
  CHECK("C set by ORRS PC", r2, 1);
  CHECK("C clear by BICS PC", r3, 1);
  CHECK("Z kept by LDM ^", r4, 1);
  f_teqp();
  CHECK("teqp Z", r1, 2);
  CHECK("teqp C", r2, 1);
  DONE();
}
