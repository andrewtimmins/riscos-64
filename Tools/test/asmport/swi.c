#include "check.h"
#define OS_WriteC  0x100
#define OS_WriteI  0x100
#define OS_Write0  0x2
#define Wimp_Poll  0x400C7
#include "swi.gen.c"
static char log_[256];
static int nlog, last_r0, last_r1;
uint32_t asm_host_swi(uint32_t n)
{
  if (n == OS_WriteC && r0 == '!') { r0 = 0x1234; return 1u << 28; }
  if (n == OS_WriteC) log_[nlog++] = (char)r0;
  else if (n >= 0x100 && n < 0x200) log_[nlog++] = (char)(n - 0x100);
  else if (n == OS_Write0) { const char *p = ASM_P(r0); while (*p) log_[nlog++] = *p++; }
  else if (n == Wimp_Poll) { last_r0 = (int)r0; last_r1 = (int)r1; r0 = 99; }
  return 0;
}
int main(void)
{
  asm_setup();
  f_swis();
  log_[nlog] = 0;
  CHECK("output", !strcmp(log_, "HHi there"), 1);
  CHECK("inline text left R0", r0, 99);       /* Wimp_Poll result */
  CHECK("poll r0", last_r0, 5); CHECK("poll r1", last_r1, 6);
  f_errors();
  CHECK("V set", r2, 1); CHECK("V clear", r3, 2);
  DONE();
}
