#include "check.h"
#include "mul.gen.c"
uint32_t asm_host_swi(uint32_t n) { (void)n; return 0; }
int main(void)
{
  static const uint32_t v[] = { 0, 1, 7, 0xffffffff, 0x80000000, 0x12345678, 0x7fffffff, 0xdeadbeef };
  unsigned i, j;
  asm_setup();
  for (i = 0; i < 8; i++) for (j = 0; j < 8; j++) {
    uint32_t a = v[i], b = v[j];
    uint64_t u = (uint64_t)a * b, s = (uint64_t)((int64_t)(int32_t)a * (int32_t)b), acc = 0x0000000100000002ull;
    r0 = a; r1 = b; r3 = 5; f_mul(); CHECK("mul", r2, a * b);
    r0 = a; r1 = b; r3 = 5; f_mla(); CHECK("mla", r2, a * b + 5);
    r0 = a; r1 = b; f_umull(); CHECK("umull lo", r2, (uint32_t)u); CHECK("umull hi", r3, (uint32_t)(u >> 32));
    r0 = a; r1 = b; f_smull(); CHECK("smull lo", r2, (uint32_t)s); CHECK("smull hi", r3, (uint32_t)(s >> 32));
    r0 = a; r1 = b; r2 = 2; r3 = 1; f_umlal(); CHECK("umlal lo", r2, (uint32_t)(u + acc)); CHECK("umlal hi", r3, (uint32_t)((u + acc) >> 32));
    r0 = a; r1 = b; r2 = 2; r3 = 1; f_smlal(); CHECK("smlal lo", r2, (uint32_t)(s + acc)); CHECK("smlal hi", r3, (uint32_t)((s + acc) >> 32));
    r0 = a; r1 = b; r3 = 0; r4 = 0; f_muls(); CHECK("muls n", r3, (a * b) >> 31 ? 1 : (a * b) == 0 ? 2 : 0); CHECK("muls pl", r4, (a * b) >> 31 ? 0 : 1);
  }
  DONE();
}
