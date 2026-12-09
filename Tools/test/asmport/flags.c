#include "check.h"
#include "flags.gen.c"
uint32_t asm_host_swi(uint32_t n) { (void)n; return 0; }

static uint32_t nzcv(uint32_t res, int c, int v) { return (res >> 31) | ((res == 0) << 1) | (c << 2) | (v << 3); }

static const uint32_t vals[] = { 0, 1, 2, 5, 0x7fffffff, 0x80000000, 0xffffffff, 0x12345678, 0x80000001, 0xfffffffe, 0x40000000 };
#define NV (sizeof vals / sizeof *vals)

static void run(void (*f)(void), uint32_t a, uint32_t b, uint32_t cin)
{
  r0 = a; r1 = b; r4 = cin; r5 = 7; f();
}

static uint32_t add(uint32_t a, uint32_t b, uint32_t c, int *co, int *vo)
{
  uint64_t s = (uint64_t)a + b + c;
  uint32_t r = (uint32_t)s;
  *co = (int)(s >> 32);
  *vo = (int)((~(a ^ b) & (a ^ r)) >> 31);
  return r;
}

int main(void)
{
  unsigned i, j, c;
  asm_setup();
  for (i = 0; i < NV; i++) for (j = 0; j < NV; j++) for (c = 0; c < 2; c++) {
    uint32_t a = vals[i], b = vals[j], r;
    int co, vo;
    r = add(a, b, 0, &co, &vo); run(f_adds, a, b, c); CHECK("adds r", r2, r); CHECK("adds f", r3, nzcv(r, co, vo));
    r = add(a, ~b, 1, &co, &vo); run(f_subs, a, b, c); CHECK("subs r", r2, r); CHECK("subs f", r3, nzcv(r, co, vo));
    r = add(b, ~a, 1, &co, &vo); run(f_rsbs, a, b, c); CHECK("rsbs r", r2, r); CHECK("rsbs f", r3, nzcv(r, co, vo));
    r = add(a, b, c, &co, &vo); run(f_adcs, a, b, c); CHECK("adcs r", r2, r); CHECK("adcs f", r3, nzcv(r, co, vo));
    r = add(a, ~b, c, &co, &vo); run(f_sbcs, a, b, c); CHECK("sbcs r", r2, r); CHECK("sbcs f", r3, nzcv(r, co, vo));
    r = add(b, ~a, c, &co, &vo); run(f_rscs, a, b, c); CHECK("rscs r", r2, r); CHECK("rscs f", r3, nzcv(r, co, vo));
    r = add(a, ~b, 1, &co, &vo); run(f_cmp, a, b, c); CHECK("cmp f", r3, nzcv(r, co, vo));
    r = add(a, b, 0, &co, &vo); run(f_cmn, a, b, c); CHECK("cmn f", r3, nzcv(r, co, vo));
    r = a & b; run(f_tst, a, b, c); CHECK("tst f", r3, nzcv(r, 1, 0));
    r = a ^ b; run(f_teq, a, b, c); CHECK("teq f", r3, nzcv(r, 1, 0));
    run(f_tstimm, a, b, c);
    CHECK("tstimm", r2, nzcv(a & 0xFF000000u, 1, 0) | (nzcv(a ^ 0x100u, 0, 0) << 4));
    /* shifts by register: amount in the low byte of b (use b & 63 to hit 0, 1..31, 32, >32) */
    {
      uint32_t n = b & 63, res;
      int cc;
      run(f_shifts, a, n, c);
      res = n < 32 ? a << n : 0; cc = n == 0 ? 0 : n <= 32 ? (n == 32 ? a & 1 : (a >> (32 - n)) & 1) : 0;
      CHECK("lsl r", r5, res);
      /* with n = 0 C is the old C (unknown here): compare N and Z only */
      CHECK("lsl f", n == 0 ? r6 & 3 : r6, n == 0 ? nzcv(res, 0, 0) & 3 : nzcv(res, cc, 0));
      res = n < 32 ? a >> n : 0; cc = n == 0 ? 0 : n <= 32 ? (n == 32 ? a >> 31 : (a >> (n - 1)) & 1) : 0;
      CHECK("lsr r", r7, res);
      CHECK("lsr f", n == 0 ? r8 & 3 : r8, n == 0 ? nzcv(res, 0, 0) & 3 : nzcv(res, cc, 0));
      res = (uint32_t)((int32_t)a >> (n < 32 ? n : 31)); cc = n == 0 ? 0 : n < 32 ? (a >> (n - 1)) & 1 : (a >> 31);
      CHECK("asr r", r9, res);
      CHECK("asr f", n == 0 ? r10 & 3 : r10, n == 0 ? nzcv(res, 0, 0) & 3 : nzcv(res, cc, 0));
      res = n & 31 ? (a >> (n & 31)) | (a << (32 - (n & 31))) : a; cc = n == 0 ? 0 : (a >> ((n - 1) & 31)) & 1;
      CHECK("ror r", r2, res);
      CHECK("ror f", n == 0 ? r3 & 3 : r3, n == 0 ? nzcv(res, 0, 0) & 3 : nzcv(res, cc, 0));
    }
  }
  DONE();
}
