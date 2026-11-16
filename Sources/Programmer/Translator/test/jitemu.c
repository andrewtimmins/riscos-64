/* Host-side differential test: c.arm (the interpreter) against c.jitgen's
 * code run in a small AArch64 emulator of the instructions it emits. */
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "arm.h"
#include "jitgen.h"

static uint32_t code[1 << 16];
static jit_slot_t slots[4096]; static unsigned ns;
static uint8_t *mem;               /* guest memory, 1 MB at guest 0 */
#define MEMSZ 0x60000u
static uint8_t pages[1u << 28];    /* the code map */
static jit_slot_t *slot(void *ctx, uint32_t pc) { (void)ctx; slots[ns].pc = pc; slots[ns].host = 0xDEAD0000; return &slots[ns++]; }

/* ---- AArch64 emulator ---- */
static uint64_t X[32]; static uint32_t NZCV; static uint64_t SP;
static uint64_t rd_(unsigned r, int sp) { return r == 31 ? (sp ? SP : 0) : X[r]; }
static void wr(unsigned r, uint64_t v, int sf, int sp) { if (!sf) v &= 0xFFFFFFFFu; if (r == 31) { if (sp) SP = v; } else X[r] = v; }
static uint64_t sh(uint64_t v, unsigned t, unsigned a, int sf) {
  unsigned bits = sf ? 64 : 32; uint64_t m = sf ? ~0ull : 0xFFFFFFFFull; v &= m; if (!a) return v;
  switch (t) { case 0: return (v << a) & m; case 1: return v >> a;
  case 2: return sf ? (uint64_t)((int64_t)v >> a) : (uint64_t)(uint32_t)((int32_t)v >> a) ;
  default: return ((v >> a) | (v << (bits - a))) & m; } }
static uint64_t addc(uint64_t a, uint64_t b, unsigned c, int sf, int setf) {
  uint64_t m = sf ? ~0ull : 0xFFFFFFFFull; a &= m; b &= m;
  unsigned __int128 us = (unsigned __int128)a + b + c; uint64_t r = (uint64_t)us & m;
  if (setf) { int n = sf ? (int)(r >> 63) : (int)(r >> 31); int z = r == 0;
    int cc = sf ? (us >> 64) != 0 : (us >> 32) != 0;
    __int128 ss = sf ? (__int128)(int64_t)a + (int64_t)b + c : (__int128)(int32_t)a + (int32_t)b + c;
    int v = sf ? ss != (int64_t)r : ss != (int32_t)r;
    NZCV = (uint32_t)n << 31 | (uint32_t)z << 30 | (uint32_t)cc << 29 | (uint32_t)v << 28; }
  return r; }
static int cond(unsigned c) { int n = NZCV >> 31, z = NZCV >> 30 & 1, cc = NZCV >> 29 & 1, v = NZCV >> 28 & 1, r;
  switch (c >> 1) { case 0: r = z; break; case 1: r = cc; break; case 2: r = n; break; case 3: r = v; break;
  case 4: r = cc && !z; break; case 5: r = n == v; break; case 6: r = !z && n == v; break; default: r = 1; }
  if ((c & 1) && c != 15) r = !r; return r; }
static uint64_t decode_bm(unsigned n, unsigned immr, unsigned imms, int sf) {
  unsigned len = 31 - __builtin_clz((n << 6) | (~imms & 0x3F)); unsigned size = 1u << len;
  unsigned s = imms & (size - 1), r = immr & (size - 1); uint64_t e = (s + 1 == 64) ? ~0ull : ((1ull << (s + 1)) - 1);
  if (r) e = ((e >> r) | (e << (size - r))) & (size == 64 ? ~0ull : ((1ull << size) - 1));
  uint64_t v = 0; for (unsigned k = 0; k < 64; k += size) v |= e << k; return sf ? v : v & 0xFFFFFFFFu; }
static uint64_t bfm(uint64_t dst, uint64_t src, unsigned immr, unsigned imms, int sf, int kind) {
  /* kind 0 SBFM, 1 BFM, 2 UBFM; per the ARM pseudocode */
  unsigned dsize = sf ? 64 : 32; uint64_t m = sf ? ~0ull : 0xFFFFFFFFull;
  uint64_t wmask = decode_bm(sf, immr, imms, sf), tmask;
  { unsigned d = (imms - immr) & 63; unsigned len = 31 - __builtin_clz((sf << 6) | (~imms & 0x3F)); unsigned esize = 1u << len; d &= esize - 1;
    uint64_t e = (d + 1 == 64) ? ~0ull : ((1ull << (d + 1)) - 1); tmask = 0; for (unsigned k = 0; k < 64; k += esize) tmask |= e << k; tmask &= m; }
  src &= m; uint64_t bot, top, rot = immr ? ((src >> immr) | (src << (dsize - immr))) & m : src;
  bot = ((kind == 1 ? dst : 0) & ~wmask) | (rot & wmask);
  top = kind == 0 ? ((src >> imms) & 1 ? m : 0) : (kind == 1 ? dst : 0);
  return ((top & ~tmask) | (bot & tmask)) & m; }
static void *gaddr(uint64_t host) { return (void *)(uintptr_t)host; }
/* run from p until a branch leaves the code buffer region given; returns the target */
static uint32_t *emu_p;
static uint64_t run(uint32_t *p, uint32_t *lo, uint32_t *hi) {
  for (long steps = 0; steps < 200000000L; steps++) {
    emu_p = p;
    if (p < lo || p >= hi) return (uint64_t)(uintptr_t)p;
    uint32_t i = *p; uint64_t here = (uint64_t)(uintptr_t)p; p++;
    unsigned rd = i & 31, rn = (i >> 5) & 31, rm = (i >> 16) & 31; int sf = i >> 31;
    if ((i & 0x1F200000u) == 0x0B000000u) { /* add/sub shifted */
      int sub = i >> 30 & 1, s = i >> 29 & 1; uint64_t b = sh(rd_(rm,0), i >> 22 & 3, i >> 10 & 63, sf);
      uint64_t r = sub ? addc(rd_(rn,0), ~b, 1, sf, s) : addc(rd_(rn,0), b, 0, sf, s); wr(rd, r, sf, 0); continue; }
    if ((i & 0x1F200000u) == 0x0B200000u) { /* add extended uxtw */
      uint64_t b = (uint32_t)rd_(rm,0) << (i >> 10 & 7); wr(rd, rd_(rn,1) + b, sf, 1); continue; }
    if ((i & 0x1F000000u) == 0x11000000u) { /* add/sub imm */
      int sub = i >> 30 & 1, s = i >> 29 & 1; uint64_t b = (uint64_t)(i >> 10 & 0xFFF) << ((i >> 22 & 1) * 12);
      uint64_t r = sub ? addc(rd_(rn,1), ~b, 1, sf, s) : addc(rd_(rn,1), b, 0, sf, s); wr(rd, r, sf, !s); continue; }
    if ((i & 0x1FE00000u) == 0x1A000000u) { /* adc/sbc */
      int sub = i >> 30 & 1, s = i >> 29 & 1; uint64_t b = rd_(rm,0); if (sub) b = ~b;
      wr(rd, addc(rd_(rn,0), b, NZCV >> 29 & 1, sf, s), sf, 0); continue; }
    if ((i & 0x1F000000u) == 0x0A000000u) { /* logical shifted */
      unsigned opc = i >> 29 & 3; uint64_t b = sh(rd_(rm,0), i >> 22 & 3, i >> 10 & 63, sf); if (i >> 21 & 1) b = ~b;
      uint64_t a = rd_(rn,0), r = opc == 1 ? a | b : opc == 2 ? a ^ b : a & b; if (!sf) r &= 0xFFFFFFFFu;
      if (opc == 3) NZCV = (uint32_t)((sf ? r >> 63 : r >> 31) & 1) << 31 | (uint32_t)(r == 0) << 30;
      wr(rd, r, sf, 0); continue; }
    if ((i & 0x1F800000u) == 0x12000000u) { /* logical imm */
      unsigned opc = i >> 29 & 3; uint64_t b = decode_bm(i >> 22 & 1, i >> 16 & 63, i >> 10 & 63, sf);
      uint64_t a = rd_(rn,0), r = opc == 1 ? a | b : opc == 2 ? a ^ b : a & b;
      if (opc == 3) NZCV = (uint32_t)((sf ? r >> 63 : r >> 31) & 1) << 31 | (uint32_t)(r == 0) << 30;
      wr(rd, r, sf, opc != 3); continue; }
    if ((i & 0x1F800000u) == 0x12800000u) { /* mov wide */
      unsigned opc = i >> 29 & 3, hw = i >> 21 & 3; uint64_t imm = (uint64_t)(i >> 5 & 0xFFFF) << (16 * hw);
      uint64_t r = opc == 0 ? ~imm : opc == 2 ? imm : (rd_(rd,0) & ~(0xFFFFull << (16 * hw))) | imm; wr(rd, r, sf, 0); continue; }
    if ((i & 0x1F800000u) == 0x13000000u) { /* bitfield */
      unsigned opc = i >> 29 & 3; wr(rd, bfm(rd_(rd,0), rd_(rn,0), i >> 16 & 63, i >> 10 & 63, sf, opc), sf, 0); continue; }
    if ((i & 0x7FA00000u) == 0x13800000u) { /* extr W */
      uint64_t v = ((uint64_t)(uint32_t)rd_(rn,0) << 32 | (uint32_t)rd_(rm,0)) >> (i >> 10 & 31); wr(rd, v, 0, 0); continue; }
    if ((i & 0xFFE0F000u) == 0x9AC02000u) { unsigned a = rd_(rm,0) & 63, op = i >> 10 & 3; uint64_t v = rd_(rn,0);
      wr(rd, op == 0 ? v << a : op == 1 ? v >> a : (uint64_t)((int64_t)v >> a), 1, 0); continue; }
    if ((i & 0xFFE0FC00u) == 0x1AC02C00u) { unsigned a = rd_(rm,0) & 31; uint32_t v = (uint32_t)rd_(rn,0); wr(rd, a ? (v >> a | v << (32 - a)) : v, 0, 0); continue; }
    if ((i & 0xFFFFFC00u) == 0x5AC01000u) { uint32_t v = (uint32_t)rd_(rn,0); wr(rd, v ? __builtin_clz(v) : 32, 0, 0); continue; }
    if ((i & 0xFFFFFC00u) == 0x5AC00000u) { uint32_t v = (uint32_t)rd_(rn,0), r = 0; for (int k = 0; k < 32; k++) if (v >> k & 1) r |= 1u << (31 - k); wr(rd, r, 0, 0); continue; }
    if ((i & 0xFFFFFC00u) == 0x5AC00800u) { wr(rd, __builtin_bswap32((uint32_t)rd_(rn,0)), 0, 0); continue; }
    if ((i & 0xFFFFFC00u) == 0x5AC00400u) { uint32_t m = (uint32_t)rd_(rn,0); wr(rd, (m & 0xFF00FF00u) >> 8 | (m & 0x00FF00FFu) << 8, 0, 0); continue; }
    if ((i & 0xFFE00000u) == 0x1B000000u) { unsigned ra = i >> 10 & 31; uint32_t p2 = (uint32_t)rd_(rn,0) * (uint32_t)rd_(rm,0);
      wr(rd, (i >> 15 & 1) ? (uint32_t)rd_(ra,0) - p2 : (uint32_t)rd_(ra,0) + p2, 0, 0); continue; }
    if ((i & 0xFFE08000u) == 0x9BA00000u) { unsigned ra = i >> 10 & 31; wr(rd, rd_(ra,0) + (uint64_t)(uint32_t)rd_(rn,0) * (uint32_t)rd_(rm,0), 1, 0); continue; }
    if ((i & 0xFFE08000u) == 0x9B200000u) { unsigned ra = i >> 10 & 31; wr(rd, rd_(ra,0) + (uint64_t)((int64_t)(int32_t)rd_(rn,0) * (int32_t)rd_(rm,0)), 1, 0); continue; }
    if ((i & 0xFFFFFFE0u) == 0xD53B4200u) { wr(rd, NZCV, 1, 0); continue; }
    if ((i & 0xFFFFFFE0u) == 0xD51B4200u) { NZCV = (uint32_t)rd_(rd,0) & 0xF0000000u; continue; }
    if ((i & 0x3B200C00u) == 0x38200800u) { /* ld/st register offset */
      unsigned size = i >> 30, opc = i >> 22 & 3; uint64_t off = (uint32_t)rd_(rm,0); if (i >> 12 & 1) off <<= size;
      uint8_t *a = gaddr(rd_(rn,1) + off); uint64_t v;
      if (opc == 0) { v = rd_(rd,0); memcpy(a, &v, 1u << size); }
      else { v = 0; memcpy(&v, a, 1u << size); if (opc == 3) v = size == 0 ? (uint32_t)(int8_t)v : (uint32_t)(int16_t)v; wr(rd, v, 0, 0); }
      continue; }
    if ((i & 0x3B000000u) == 0x39000000u) { /* ld/st unsigned imm */
      unsigned size = i >> 30, opc = i >> 22 & 3; uint8_t *a = gaddr(rd_(rn,1) + ((uint64_t)(i >> 10 & 0xFFF) << size)); uint64_t v = 0;
      if (opc == 0) { v = rd_(rd,0); memcpy(a, &v, 1u << size); } else { memcpy(&v, a, 1u << size); wr(rd, v, 1, 0); } continue; }
    if ((i & 0x7E400000u) == 0x28000000u || (i & 0x7E400000u) == 0x28400000u) { /* ldp/stp */
      int x = sf, l = i >> 22 & 1, idx = i >> 23 & 3; unsigned rt2 = i >> 10 & 31; int64_t off = ((int32_t)(i << 10) >> 25) * (x ? 8 : 4);
      uint64_t base = rd_(rn,1), a = idx == 1 ? base : base + off; unsigned sz = x ? 8 : 4;
      if (l) { uint64_t v1 = 0, v2 = 0; memcpy(&v1, gaddr(a), sz); memcpy(&v2, gaddr(a + sz), sz); wr(rd, v1, x, 0); wr(rt2, v2, x, 0); }
      else { uint64_t v1 = rd_(rd,0), v2 = rd_(rt2,0); memcpy(gaddr(a), &v1, sz); memcpy(gaddr(a + sz), &v2, sz); }
      if (idx != 2) wr(rn, base + off, 1, 1); continue; }
    if ((i & 0x7C000000u) == 0x14000000u) { int64_t o = (int32_t)(i << 6) >> 6; if (i >> 31) X[30] = here + 4; p = (uint32_t *)(uintptr_t)(here + 4 * o); continue; }
    if ((i & 0xFF000010u) == 0x54000000u) { if (cond(i & 15)) p = (uint32_t *)(uintptr_t)(here + 4 * (int64_t)((int32_t)(i << 8) >> 13)); continue; }
    if ((i & 0x7E000000u) == 0x34000000u) { uint64_t v = sf ? rd_(rd,0) : (uint32_t)rd_(rd,0); int nz = i >> 24 & 1;
      if ((v != 0) == nz) p = (uint32_t *)(uintptr_t)(here + 4 * (int64_t)((int32_t)(i << 8) >> 13)); continue; }
    if ((i & 0x7E000000u) == 0x36000000u) { unsigned b = (i >> 31) << 5 | (i >> 19 & 31); int nz = i >> 24 & 1;
      if (((rd_(rd,0) >> b) & 1) == (uint64_t)nz) p = (uint32_t *)(uintptr_t)(here + 4 * (int64_t)((int32_t)(i << 13) >> 18)); continue; }
    if ((i & 0xFFFFFC1Fu) == 0xD61F0000u) { p = (uint32_t *)(uintptr_t)rd_(rn,0); continue; }
    if ((i & 0x9F000000u) == 0x90000000u) { int64_t imm = ((int64_t)((int32_t)(i << 8) >> 13) << 2 | (i >> 29 & 3)); wr(rd, (here & ~0xFFFull) + (imm << 12), 1, 0); continue; }
    fprintf(stderr, "emu: unknown %08X\n", i); exit(2);
  }
  fprintf(stderr, "emu: runaway\n"); exit(2);
}

/* ---- the test ---- */
static unsigned undef, swi_calls;
static void h_swi(arm_cpu_t *c, uint32_t n) { (void)n; swi_calls++; c->stop = true; }
static void h_und(arm_cpu_t *c, uint32_t i, arm_why_t w) { (void)i; (void)w; undef++; c->stop = true; }
static void h_trap(arm_cpu_t *c, uint32_t i) { (void)i; c->stop = true; }
static void h_addr(arm_cpu_t *c, uint32_t a) { (void)a; c->stop = true; }
static const arm_hooks_t hooks = { h_swi, h_und, h_trap, h_addr, NULL };
static uint32_t rnd(void) { return (uint32_t)rand() << 17 ^ (uint32_t)rand() << 3 ^ (uint32_t)rand(); }

static uint8_t *mem_a, *mem_b;
#include <sys/mman.h>
static uint64_t limitword[16] = { 0 };
#define STUB_EXIT (code + 65000)
#define STUB_IND (code + 65100)
#define STUB_LOG (code + 65200)

static int random_main(int argc, char **argv)
{
  unsigned n = argc > 1 ? (unsigned)atoi(argv[1]) : 100000, tested = 0, bad = 0, skipped = 0;
  srand(argc > 2 ? atoi(argv[2]) : 1);
  mem_a = mmap(0, (1ull<<32)+65536, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE, -1, 0);
  mem_b = mmap(0, (1ull<<32)+65536, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE, -1, 0);
  arm_init();
  unsigned blen = argc > 3 ? (unsigned)atoi(argv[3]) : 1;
  bool r26 = argc > 4 && atoi(argv[4]) == 26;
  for (unsigned t = 0; t < n; t++) {
    uint32_t ws[8]; for (unsigned q = 0; q < blen; q++) {
    uint32_t i = rnd();
    unsigned cls = rnd() % 13;
    switch (cls) {
    case 0: i = (i & 0xF1FFFFFFu) | 0x00000000u; i &= ~0x10u; break;               /* dp reg imm-shift */
    case 1: i = (i & 0xF1FFFFFFu) | 0x02000000u; break;                            /* dp imm */
    case 2: i = (i & 0xF1FFFFFFu) | 0x04000000u; break;                            /* ls imm */
    case 3: i = (i & 0xF1FFFFEFu) | 0x06000000u; break;                            /* ls reg */
    case 4: i = (i & 0xF1FFFF0Fu) | 0x00000090u; i &= ~0x01000000u; break;         /* mul */
    case 5: i = (i & 0xF1FFFF9Fu) | 0x00000090u | ((rnd() % 3 + 1) << 5); break;  /* extra ls */
    case 6: i = (i & 0xF1FFFFFFu) | 0x08000000u; i &= ~0x00400000u; break;         /* ldm/stm */
    case 7: i = (i & 0xF1FFFFFFu) | 0x0A000000u; break;                            /* b/bl */
    case 8: i = (i & 0xF00F0F0Fu) | 0x012FFF10u | (rnd() % 2 ? 0x20 : 0); break;   /* bx/blx */
    case 9: i = (i & 0xF07FFF7Fu) | 0x06800070u; break;                           /* pack */
    case 10: i = (i & 0xF1FFFF7Fu) | 0x07A00050u | (rnd() % 2 ? 0x00400000u : 0); break; /* bfx */
    case 11: i = (i & 0xF1FFFF7Fu) | 0x10u; break;
    default: break;
    }
    if (i >> 28 == 15) i &= 0xEFFFFFFFu;
    ws[q] = i; }
    uint32_t i = ws[0]; unsigned cls = 2;
    /* state */
    arm_cpu_t a; arm_reset(&a, &hooks, NULL);
    bool memcls = cls == 2 || cls == 3 || cls == 5 || cls == 6;
    for (int k = 0; k < 15; k++) a.r[k] = memcls ? 0x10000u + (rnd() & 0x3FFFF) - (rnd() % 4 == 0 ? 0 : (rnd() & 3)) * 0 + (rnd() % 5 == 0 ? (rnd() & 3) : 0) : (rnd() % 3 == 0 ? rnd() % 40 : rnd());
    a.cpsr = (rnd() & 0xF0000000u) | ARM_MODE_USR;
    if (r26) { arm_set_26bit(&a, true); a.cpsr = (a.cpsr & ~0xFFu) | (rnd() % 4 == 0 ? ARM_MODE_SVC : ARM_MODE_USR) | (rnd() % 2 ? ARM_PSR_I : 0) | (rnd() % 2 ? ARM_PSR_F : 0); }
    if (t == 0) for (unsigned k = 0; k < MEMSZ; k += 4) { uint32_t v = rnd(); memcpy(mem_a + k, &v, 4); }
    else for (unsigned k = 0; k < 64; k++) { uint32_t v = rnd(), at = 0x10000u + (rnd() & 0x3FFFC); memcpy(mem_a + at, &v, 4); }
    memcpy(mem_b, mem_a, MEMSZ);
    uint32_t pc = 0x8000; memcpy(mem_a + pc, ws, 4*blen); memcpy(mem_b + pc, ws, 4*blen);
    uint32_t udf = 0xE7F000F0u; memcpy(mem_a + pc + 4*blen, &udf, 4); memcpy(mem_b + pc + 4*blen, &udf, 4);
    /* addresses must stay inside the 1 MB: skip instructions that would go outside */
    a.memory = (uintptr_t)mem_a; a.pc = pc;
    arm_cpu_t b = a; b.memory = (uintptr_t)mem_b;
    /* translate */
    jitgen_env_t env = { STUB_EXIT, STUB_IND, STUB_LOG, false, (t & 1) != 0, 64, slot, NULL, r26, offsetof(arm_cpu_t, cpsr), NULL };
    a64_t e = { code, code, code + 60000, 0, false }; jitgen_out_t out; ns = 0;
    uint32_t words[9]; memcpy(words, ws, 4*blen); words[blen] = udf;
    if (!jitgen_block(&env, &e, pc, words, blen + 1, &out)) { printf("gen failed %08X\n", i); bad++; continue; }
    if (out.n == 0) { skipped++; continue; }
    /* the interpreter, guarded against addresses outside the buffer by a dry check: run on copy */
    undef = 0; swi_calls = 0;
    /* emulate JIT first, catch out of range memory by checking addresses: we pre-check below */
    /* interpreter */
    {
      /* reject instructions whose memory access goes outside: compute crude bounds by running on a scratch
         copy with a fault-free mapping is hard; instead keep registers small for loads/stores */
    }
    /* JIT */
    memset(X, 0, sizeof X); X[21] = (uint64_t)(uintptr_t)limitword; limitword[8] = 1000;
    for (int k = 0; k < 15; k++) X[k + 1] = b.r[k];
    pages[0x8000 >> 4] = 1;
    X[19] = (uint64_t)(uintptr_t)&b;
    X[20] = (uint64_t)(uintptr_t)mem_b; X[22] = (uint64_t)(uintptr_t)pages; X[24] = 0;
    NZCV = b.cpsr & 0xF0000000u;
    uint64_t to = run(code, code, e.p);
    uint32_t jpc; unsigned reason;
    if (to == (uint64_t)(uintptr_t)STUB_IND) { jpc = (uint32_t)X[0]; reason = 2; }
    else if (to == (uint64_t)(uintptr_t)STUB_EXIT) { jpc = (uint32_t)X[26]; reason = (unsigned)X[25]; }
    else if (to == 0xDEAD0000u) { jpc = (uint32_t)X[17] ? ((jit_slot_t *)(uintptr_t)X[17])->pc : 0; reason = 1; }
    else { printf("%08X: left for %llx\n", i, (unsigned long long)to); bad++; continue; }
    for (uint64_t q = 0; q < X[24]; q++) arm_step(&a);
    if (a.stop) { skipped++; continue; }
    if (X[24] == 0) { skipped++; continue; }
    tested++;
    int diff = 0;
    for (int k = 0; k < 15; k++) if ((uint32_t)X[k + 1] != a.r[k]) diff = 1;
    if ((NZCV & 0xF0000000u) != (a.cpsr & 0xF0000000u)) diff = 1;
    if (jpc != a.pc) diff = 1;
    if (memcmp(mem_a, mem_b, MEMSZ) != 0) diff = 1;
    if (diff) {
      bad++;
      if (bad <= 30) {
        for (unsigned q = 0; q < blen; q++) printf("  w%u %08X %s\n", q, ws[q], arm_name(ws[q]));
        printf("DIFF %08X (%s): pc jit %X int %X flags jit %X int %X steps %llu\n", i, arm_name(i), jpc, a.pc, NZCV >> 28, a.cpsr >> 28, (unsigned long long)X[24]);
        for (int k = 0; k < 15; k++) printf("   R%d jit %08X int %08X (was %08X)\n", k, (uint32_t)X[k + 1], a.r[k], b.r[k]);
        for (unsigned k = 0; k < MEMSZ; k++) if (mem_a[k] != mem_b[k]) { printf("   mem %X jit %02X int %02X\n", k, mem_b[k], mem_a[k]); break; }
      }
    }
  }
  printf("tested %u, differed %u, not translated or handed back %u\n", tested, bad, skipped);
  return bad != 0;
}

/* ---- A whole program (jitemu prog FILE [nojit] [steps]) ----
 * The file is loaded at &8000 and entered as c.loader enters an
 * Absolute (26-bit, User mode, R13 &80000000, R14 a return address),
 * and run block by block in the JIT (translated, run by the emulator
 * above) and, independently, by the interpreter; their registers, flags
 * and PC are compared after every block, and their memory at the end or
 * at the first difference.  A SWI stops it (the host has no RISC OS), so
 * it covers a program up to its first SWI: a packed program's unpacker,
 * for one.  The memory as the interpreter left it is written to
 * prog.mem (the first 1 MB), for disassembling the unpacked code. */
#define P_WORDS (16u << 20)
#define P_HASH  (1u << 20)
#define P_SLOTS (1u << 20)
typedef struct { uint32_t pc, n, words, orig; uint32_t *host; uint16_t off[JITGEN_MAX + 1]; } pblock_t;
static pblock_t *phash;           /* P_HASH entries, pc 0 empty */
/* The code and the slots are static, as the stubs are: the code reaches
 * them all by ADRP (within 4 GB), as it does in a task's private range. */
static uint32_t pcode[P_WORDS], *pnext;
/* The stubs are at the code's start, as c.jit's are, within a B's reach
 * of every block; run() returns at them since they are below P_START. */
#define P_START 1024u
#define P_EXIT  (pcode + 100)
#define P_IND   (pcode + 200)
#define P_LOG   (pcode + 300)
#define P_SWI   (pcode + 400)
static jit_slot_t pslots[P_SLOTS];
static unsigned pns;
static uint64_t p_flushes, p_blocks, p_exits[5], p_interp_blocks, p_swi_pc, p_chained;
static jit_slot_t *pslot(void *ctx, uint32_t pc) { (void)ctx; if (pns >= P_SLOTS) return NULL; pslots[pns].pc = pc; pslots[pns].host = 0xDEAD0000; return &pslots[pns++]; }
static void pflush(void) { memset(phash, 0, P_HASH * sizeof *phash); memset(pages, 0, sizeof pages); pnext = pcode + P_START; pns = 0; p_flushes++; }
static pblock_t *plookup(uint32_t pc) { for (unsigned h = (pc >> 2) & (P_HASH - 1);; h = (h + 1) & (P_HASH - 1)) { if (phash[h].pc == 0) return NULL; if (phash[h].pc == pc) return &phash[h]; } }
/* "selective": invalidate as c.jit does (code_written + kill_block): kill
 * only the translated blocks overlapping [a, a+n), clear their granules,
 * then re-mark the granules of every block left on the same 4 KB page.
 * A killed entry becomes a tombstone (pc 1) so probing goes on past it.
 * Without it the harness throws everything away, which hides the board. */
static bool p_selective; static uint64_t p_kills; static bool p_noinline; static uint64_t p_swi_inline, p_swi_left;
static void pmark(const pblock_t *b, uint8_t v) { for (uint32_t a = b->pc; a < b->pc + 4 * b->n; a += 16) pages[a >> 4] = v; pages[(b->pc + 4 * b->n - 1) >> 4] = v; }
static uint32_t p_dbgpage = 0xFFFFFFFFu;
static void pcode_written(uint32_t a, uint32_t n) {
  if ((a >> 12) == p_dbgpage) printf("  code_written &%08X+%u: granule[%X]=%u before\n", a, n, a >> 4, pages[a >> 4]);
  for (unsigned k = 0; k < P_HASH; k++) { pblock_t *b = &phash[k];
    if (b->pc > 1 && b->n && b->pc < a + n && a < b->pc + 4 * b->n) {
      uint32_t page = b->pc >> 12; if (page == p_dbgpage) printf("    kill block &%08X n%u (orig %08X)\n", b->pc, b->n, b->orig); pmark(b, 0); b->pc = 1; p_kills++;
      for (unsigned q = 0; q < P_HASH; q++) if (phash[q].pc > 1 && phash[q].n && (phash[q].pc >> 12) == page) pmark(&phash[q], 1);
    } } }
static pblock_t *ptranslate(uint32_t pc, bool r26) {
  uint32_t words[JITGEN_MAX]; unsigned count = (0x1000u - (pc & 0xFFFu)) / 4; if (count > JITGEN_MAX) count = JITGEN_MAX;
  for (unsigned k = 0; k < count; k++) memcpy(&words[k], mem_b + pc + 4 * k, 4);
  if (pnext + 4096 > pcode + P_WORDS || pns + 256 > P_SLOTS) pflush();
  jitgen_env_t env = { P_EXIT, P_IND, P_LOG, false, true, 64, pslot, NULL, r26, offsetof(arm_cpu_t, cpsr), p_noinline ? NULL : P_SWI };
  a64_t e = { pnext, pnext, pnext + 4096, 0, false }; jitgen_out_t out; unsigned ns0 = pns;
  if (!jitgen_block(&env, &e, pc, words, count, &out)) { pns = ns0; out.n = 0; if (getenv("JITEMU_WHY")) printf("jitgen_block failed at &%08X (%08X %s): %s\n", pc, words[0], arm_name(words[0]), e.full ? "full" : "bad"); }
  else if (out.n == 0 && getenv("JITEMU_WHY")) printf("not translated at &%08X: %08X %s\n", pc, words[0], arm_name(words[0]));
  unsigned h = (pc >> 2) & (P_HASH - 1); unsigned used = 0; for (unsigned k = 0; k < P_HASH; k++) if (phash[k].pc > 1) used++;
  if (used > P_HASH / 2) pflush();
  for (h = (pc >> 2) & (P_HASH - 1); phash[h].pc > 1; h = (h + 1) & (P_HASH - 1)) ;
  phash[h].pc = pc; phash[h].n = out.n; phash[h].host = out.n ? pnext : NULL; phash[h].words = (uint32_t)(e.p - pnext); phash[h].orig = words[0]; if (out.n) memcpy(phash[h].off, out.off, sizeof phash[h].off);
  if (out.n && (pc >> 12) == p_dbgpage) printf("  translate &%08X n%u first %08X granule[%X] now %u\n", pc, out.n, words[0], pc >> 4, pages[pc >> 4]);
  if (out.n && getenv("JITEMU_BLOCKS")) { printf("block &%08X: %u instructions, %ld words, off:", pc, out.n, (long)(e.p - pnext)); for (unsigned k = 0; k <= out.n; k++) printf(" %u", out.off[k]); printf("\n"); }
  if (out.n && getenv("JITEMU_DUMPDIR")) { char fn[256]; snprintf(fn, sizeof fn, "%s/blk_%08X.bin", getenv("JITEMU_DUMPDIR"), pc); FILE *df = fopen(fn, "wb"); if (df) { fwrite(pnext, 4, (size_t)(e.p - pnext), df); fclose(df); } }
  if (out.n) { pnext = e.p; for (uint32_t a = pc; a < pc + 4 * out.n; a += 16) pages[a >> 4] = 1; pages[(pc + 4 * out.n - 1) >> 4] = 1; p_blocks++; }
  return &phash[h];
}
static bool p_stopped; static uint32_t p_stop_pc; static const char *p_why;
/* SWIs: with "swi" on the command line they return as if nothing
 * happened (V clear, registers kept; OS_GetEnv's three answers; OS_Exit
 * stops), the same on both sides, so that the run goes on through a
 * program's start-up for the comparison's sake; without it the first
 * SWI stops the run. */
static bool p_fake_swi; static uint64_t p_swis; uint32_t p_rma_next = 0x02800000u;
static void p_swi(arm_cpu_t *c, uint32_t n) {
  if (p_fake_swi && (n & 0xFFFFFu) != 0x11) { p_swis++; c->cpsr &= ~ARM_PSR_V;
    if (p_swis <= 400 && getenv("JITEMU_SWIS") && c->memory == (uintptr_t)mem_a) printf("SWI &%X at &%08X R0 &%X R1 &%X R2 &%X SP &%X\n", n, c->pc, c->r[0], c->r[1], c->r[2], c->r[13]);
    if ((n & 0xFFFFFu) == 0x10) { c->r[0] = 0x7FFF8; c->r[1] = 0x01FC0000u; c->r[2] = 0x300; }
    else if ((n & 0xFFFFFu) == 0x1E) { /* OS_Module: claim (6) and claim+init (7/13) return a buffer in R2 */
      extern uint32_t p_rma_next;
      if (c->r[0] == 6 || c->r[0] == 7 || c->r[0] == 13) { uint32_t sz = (c->r[3] + 15) & ~15u; c->r[2] = p_rma_next; p_rma_next += sz + 16; }
    } return; }
  p_swi_pc = c->pc; c->stop = true; p_stopped = true; p_why = (n & 0xFFFFFu) == 0x11 ? "OS_Exit" : "SWI"; p_stop_pc = n; }
/* The instructions the JIT hands to the interpreter, by first word, for the coverage report. */
static struct { uint32_t i, pc; uint64_t n; } p_uncov[64]; static unsigned p_nuncov;
static void p_uncovered(uint32_t i, uint32_t pc) {
  for (unsigned k = 0; k < p_nuncov; k++) if (p_uncov[k].i == i) { p_uncov[k].n++; return; }
  if (p_nuncov < 64) { p_uncov[p_nuncov].i = i; p_uncov[p_nuncov].pc = pc; p_uncov[p_nuncov++].n = 1; } }
static void p_und(arm_cpu_t *c, uint32_t i, arm_why_t w) { (void)i; (void)w; c->stop = true; p_stopped = true; p_why = "undefined"; p_stop_pc = c->pc; }
static void p_trap(arm_cpu_t *c, uint32_t i) { (void)i; c->stop = true; p_stopped = true; p_why = "trap"; p_stop_pc = c->pc; }
static void p_addr(arm_cpu_t *c, uint32_t a) { (void)a; c->stop = true; p_stopped = true; p_why = "address exception"; p_stop_pc = c->pc; }
static const arm_hooks_t phooks = { p_swi, p_und, p_trap, p_addr, NULL };
/* The JIT side's interpreter stores, as c.jit's watch: code translated
 * from what they write is thrown away. */
static bool p_flush_wanted;
static void p_watch(arm_cpu_t *c, uint32_t a, unsigned n) { (void)c; if (pages[a >> 4] || pages[(uint32_t)((uint64_t)a + n - 1) >> 4]) { if (p_selective) pcode_written(a, n); else p_flush_wanted = true; } }
/* JITEMU_WATCH=hexaddr: every interpreter-side store covering that address is printed with the storing pc. */
static uint32_t p_wa; static unsigned p_wn;
static void p_watch_a(arm_cpu_t *c, uint32_t a, unsigned n) { if (p_wa && a <= p_wa && p_wa < a + n && p_wn < 40) { uint32_t w; memcpy(&w, (void *)(c->memory + (c->pc & ~3u)), 4); printf("STORE covering &%08X: at pc &%08X %08X %s, %u bytes at &%08X, step %llu\n", p_wa, c->pc, w, arm_name(w), n, a, (unsigned long long)c->steps); p_wn++; } }
static void pregs(const char *tag, const arm_cpu_t *c) { printf("%s pc %08X cpsr %08X steps %llu:", tag, c->pc, c->cpsr, (unsigned long long)c->steps); for (int k = 0; k < 15; k++) printf(" %X", c->r[k]); printf("\n"); }
/* "strict": the task's memory as the board lays it out (ReadMe, "The
 * task's memory"; c.module, c.bridge bridge_init): page zero, the
 * application space &8000 to the limit, the shared 32-bit module area
 * and the translator's area (trap page first), and a stack page under
 * &80000000.  Anything else is a fault on the host too, caught here and
 * reported with the side, the guest address, the block and the
 * instruction, as the board's abort would be. */
#include <signal.h>
#include <setjmp.h>
#define APP_LIMIT 0x01FC0000u
#define MOD_BASE  0x02000000u
#define TR_AREA   0x03000000u
#define TR_TOP    0x03800000u
static sigjmp_buf p_jmp; static volatile uint64_t p_fault_addr; static volatile int p_fault_side;
static void p_segv(int sig, siginfo_t *si, void *uc) { (void)sig; (void)uc; uint64_t a = (uint64_t)(uintptr_t)si->si_addr;
  if (a >= (uint64_t)(uintptr_t)mem_a && a < (uint64_t)(uintptr_t)mem_a + (1ull << 32)) { p_fault_side = 1; p_fault_addr = a - (uint64_t)(uintptr_t)mem_a; }
  else if (a >= (uint64_t)(uintptr_t)mem_b && a < (uint64_t)(uintptr_t)mem_b + (1ull << 32)) { p_fault_side = 2; p_fault_addr = a - (uint64_t)(uintptr_t)mem_b; }
  else { p_fault_side = 3; p_fault_addr = a; }
  siglongjmp(p_jmp, 1); }
static void p_map(uint8_t *m, bool strict) {
  if (!strict) { mprotect(m, (1ull << 32) + 65536, PROT_READ | PROT_WRITE); return; }
  mprotect(m, 0x1000, PROT_READ | PROT_WRITE);
  mprotect(m + 0x8000, APP_LIMIT - 0x8000, PROT_READ | PROT_WRITE);
  mprotect(m + MOD_BASE, TR_TOP - MOD_BASE, PROT_READ | PROT_WRITE);
  mprotect(m + 0x7FF00000u, 0x00101000u, PROT_READ | PROT_WRITE); }
static pblock_t *p_block_at(const uint32_t *hp) { for (unsigned k = 0; k < P_HASH; k++) if (phash[k].pc && phash[k].host && hp >= phash[k].host && hp < phash[k].host + phash[k].words) return &phash[k]; return NULL; }
static int prog_main(int argc, char **argv)
{
  const char *file = argv[2]; bool nojit = false; uint64_t max = 200000000ull; bool r26 = true, strict = false;
  for (int k = 3; k < argc; k++) { if (!strcmp(argv[k], "nojit")) nojit = true; else if (!strcmp(argv[k], "swi")) p_fake_swi = true; else if (!strcmp(argv[k], "32")) r26 = false; else if (!strcmp(argv[k], "strict")) strict = true; else if (!strcmp(argv[k], "selective")) p_selective = true; else if (!strcmp(argv[k], "noinline")) p_noinline = true; else max = strtoull(argv[k], NULL, 0); }
  FILE *f = fopen(file, "rb"); if (!f) { perror(file); return 2; }
  mem_a = mmap(0, (1ull<<32)+65536, PROT_NONE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE, -1, 0);
  mem_b = mmap(0, (1ull<<32)+65536, PROT_NONE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE, -1, 0);
  p_map(mem_a, strict); p_map(mem_b, strict);
  { struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = p_segv; sa.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &sa, NULL); sigaction(SIGBUS, &sa, NULL); }
  phash = calloc(P_HASH, sizeof *phash); pnext = pcode + P_START;
  size_t len = fread(mem_a + 0x8000, 1, 0x10000000, f); fclose(f); memcpy(mem_b + 0x8000, mem_a + 0x8000, len);
  printf("%s: %zu bytes at &8000, %s\n", file, len, r26 ? "26-bit" : "32-bit");
  arm_init();
  arm_cpu_t a; arm_reset(&a, &phooks, NULL); a.memory = (uintptr_t)mem_a;
  a.cpsr = ARM_MODE_USR; if (r26) arm_set_26bit(&a, true);
  a.r[0] = 0x200; a.r[1] = 0x200; a.r[2] = 0x8000; a.r[4] = 0x8000; a.r[8] = 0x8000; a.r[12] = 0x80000000u; a.r[13] = 0x80000000u;
  /* R14 is the program-return trap in the trap page, the first page of
   * the translator's area (c.bridge bridge_init, h.translator). */
  for (uint32_t k = 0; k < 0x25; k++) { uint32_t imm = 0x7A00u + k, w = 0xE7F000F0u | (imm >> 4) << 8 | (imm & 15); memcpy(mem_a + TR_AREA + 4 * k, &w, 4); memcpy(mem_b + TR_AREA + 4 * k, &w, 4); }
  a.r[14] = r26 ? arm_r15(&a, TR_AREA + 4 * 0x22) : TR_AREA + 4 * 0x22; a.pc = 0x8000;
  printf("memory map: %s\n", strict ? "strict (page zero, &8000 to the limit, the module area, the translator's area, a stack page)" : "flat 4 GB");
  if (getenv("JITEMU_WATCH")) { p_wa = (uint32_t)strtoul(getenv("JITEMU_WATCH"), NULL, 16); a.store_watch = p_watch_a; p_dbgpage = p_wa >> 12; }
  arm_cpu_t b = a; b.memory = (uintptr_t)mem_b; b.store_watch = p_watch;
  while (!p_stopped && a.steps < max) {
    if (nojit) { if (sigsetjmp(p_jmp, 1)) { printf("FAULT (interpreter alone) at &%08X, guest address &%08llX\n", a.pc, (unsigned long long)p_fault_addr); pregs("  int", &a); return 1; } arm_step(&a); continue; }
    pblock_t *blk = plookup(b.pc); if (!blk) blk = ptranslate(b.pc, r26);
    if (blk->n) { uint32_t w; memcpy(&w, mem_b + blk->pc, 4); if (w != blk->orig) { printf("STALE block run at &%08X: translated from %08X, memory now %08X, step %llu (kills so far %llu)\n", blk->pc, blk->orig, w, (unsigned long long)b.steps, (unsigned long long)p_kills); if (getenv("JITEMU_STALE_STOP")) return 3; } }
    if (blk->n == 0) { p_interp_blocks++; { uint32_t w; memcpy(&w, mem_b + b.pc, 4); p_uncovered(w, b.pc); } arm_step(&b); if (b.stop) break; arm_step(&a); if (p_flush_wanted) { pflush(); p_flush_wanted = false; } }
    else {
      memset(X, 0, sizeof X); X[21] = (uint64_t)(uintptr_t)limitword; limitword[8] = 100000;
      for (int k = 0; k < 15; k++) X[k + 1] = b.r[k];
      X[19] = (uint64_t)(uintptr_t)&b; X[20] = (uint64_t)(uintptr_t)mem_b; X[22] = (uint64_t)(uintptr_t)pages; X[24] = 0;
      NZCV = b.cpsr & 0xF0000000u;
      if (sigsetjmp(p_jmp, 1)) {
        pblock_t *fb = p_block_at(emu_p); unsigned k = 0;
        if (fb) for (k = 0; k + 1 < fb->n && fb->off[k + 1] <= (unsigned)(emu_p - fb->host); k++) ;
        printf("FAULT on the %s side: guest address &%08llX", p_fault_side == 2 ? "JIT" : p_fault_side == 1 ? "interpreter (while the JIT ran?)" : "host", (unsigned long long)p_fault_addr);
        if (fb) { uint32_t w; memcpy(&w, mem_b + fb->pc + 4 * k, 4); printf(", block &%08X instruction %u at &%08X: %08X %s\n", fb->pc, k, fb->pc + 4 * k, w, arm_name(w)); } else printf(", not in a block\n");
        printf("  JIT regs:"); for (int q = 0; q < 15; q++) printf(" %X", (uint32_t)X[q + 1]); printf(" nzcv %X steps-in-run %llu\n", NZCV >> 28, (unsigned long long)X[24]);
        /* The interpreter up to the same instruction, then compared. */
        uint64_t target = b.steps + X[24] + k; int ifault = 0;
        if (sigsetjmp(p_jmp, 1)) { ifault = 1; printf("  the interpreter faults too: at &%08X reading/writing &%08llX\n", a.pc, (unsigned long long)p_fault_addr); }
        else while (a.steps < target && !a.stop) arm_step(&a);
        pregs("  int", &a);
        if (!ifault) { for (int q = 0; q < 15; q++) if ((uint32_t)X[q + 1] != a.r[q]) printf("  R%d differs: JIT &%X int &%X\n", q, (uint32_t)X[q + 1], a.r[q]); }
        FILE *o = fopen("prog.mem", "wb"); if (o) { fwrite(mem_a, 1, 0x100000, o); fclose(o); }
        return 1; }
      uint64_t to = run(blk->host, pcode + P_START, pcode + P_WORDS);
      while (to == (uint64_t)(uintptr_t)P_SWI) {
        /* the swi stub: state into b, the SWI as arm_step would, then back inline or out */
        uint32_t pc = (uint32_t)X[26], after = (pc + 4) & b.pc_mask, mode = b.cpsr & ARM_PSR_MODE; bool r26b = b.r26;
        for (int k = 0; k < 15; k++) b.r[k] = (uint32_t)X[k + 1];
        b.cpsr = (b.cpsr & 0x0FFFFFFFu) | (NZCV & 0xF0000000u); b.pc = pc; b.steps += X[24]; X[24] = 0;
        p_swi_inline++;
        b.next = after; phooks.swi(&b, (uint32_t)X[27] & 0xFFFFFFu); b.pc = b.next; b.steps++;
        if (b.stop || b.pc != after || (b.cpsr & ARM_PSR_MODE) != mode || b.r26 != r26b) { p_swi_left++; break; }
        for (int k = 0; k < 15; k++) X[k + 1] = b.r[k];
        NZCV = b.cpsr & 0xF0000000u;
        to = run((uint32_t *)(uintptr_t)X[30], pcode + P_START, pcode + P_WORDS);
      }
      uint32_t jpc; unsigned reason;
      if (to == (uint64_t)(uintptr_t)P_SWI) { jpc = b.pc; reason = 2; X[24] = 0; for (int k = 0; k < 15; k++) X[k + 1] = b.r[k]; NZCV = b.cpsr & 0xF0000000u; if (b.stop) break; }
      if (to == (uint64_t)(uintptr_t)P_IND) { jpc = (uint32_t)X[0]; reason = 2; }
      else if (to == (uint64_t)(uintptr_t)P_EXIT) { jpc = (uint32_t)X[26]; reason = (unsigned)X[25]; }
      else if (to == 0xDEAD0000u) { jit_slot_t *sl = (jit_slot_t *)(uintptr_t)X[17]; jpc = sl->pc; reason = 1;
        /* Link the slot to its target as the board does (c.jit link_slot),
         * so that the next run of this source block chains straight into
         * it in emitted code, the whole path the board runs: a bug in a
         * linked chain shows here rather than only on the board. */
        pblock_t *tb = plookup(jpc); if (!tb) tb = ptranslate(jpc, r26);
        if (tb->n) { sl->host = (uint64_t)(uintptr_t)tb->host; p_chained++; } }
      else { printf("block at &%08X left for %llx\n", blk->pc, (unsigned long long)to); return 2; }
      for (int k = 0; k < 15; k++) b.r[k] = (uint32_t)X[k + 1];
      b.cpsr = (b.cpsr & 0x0FFFFFFFu) | (NZCV & 0xF0000000u); b.pc = jpc; b.steps += X[24];
      if (reason < 5) p_exits[reason]++;
      if (reason == 3) { arm_step(&b); if (b.stop) break; }
      if (reason == 4) { if (p_wa && getenv("JITEMU_WATCH")) printf("JIT code-written exit from block &%08X: &%08X+%u at step %llu\n", blk->pc, (uint32_t)X[27], (unsigned)X[28], (unsigned long long)b.steps); if (p_selective) pcode_written((uint32_t)X[27], (uint32_t)X[28]); else pflush(); }
      if (p_flush_wanted) { pflush(); p_flush_wanted = false; }
      if (sigsetjmp(p_jmp, 1)) { printf("FAULT on the interpreter side at &%08X, guest address &%08llX (the JIT had run the same instructions without one)\n", a.pc, (unsigned long long)p_fault_addr); pregs("  int", &a); pregs("  JIT", &b); return 1; }
      while (a.steps < b.steps && !a.stop) arm_step(&a);
    }
    bool diff = a.pc != b.pc || (a.cpsr ^ b.cpsr) & 0xF00000FFu || a.steps != b.steps;
    for (int k = 0; k < 15; k++) if (a.r[k] != b.r[k]) diff = true;
    if (diff) { printf("DIFFERENCE after block at &%08X (%u instructions):\n", blk->pc, blk->n); pregs("  JIT", &b); pregs("  int", &a);
      for (uint32_t k = 0; k < 0x100000; k++) if (mem_a[k] != mem_b[k]) { printf("  mem &%X jit %02X int %02X\n", k, mem_b[k], mem_a[k]); break; }
      return 1; }
  }
  printf("stopped: %s%s at pc &%08X after %llu instructions\n", p_why ? p_why : "step limit", p_why && !strcmp(p_why, "SWI") ? "" : "", p_why ? p_stop_pc : a.pc, (unsigned long long)a.steps);
  if (p_why && !strcmp(p_why, "SWI")) printf("SWI &%X at &%08X\n", p_stop_pc, p_swi_pc);
  pregs("int", &a);
  if (!nojit) { pregs("JIT", &b); uint32_t nd = 0, first = 0; for (uint32_t k = 0; k < 0x100000; k++) { if (strict && k >= 0x1000 && k < 0x8000) continue; if (mem_a[k] != mem_b[k]) { if (!nd) first = k; nd++; } }
    printf("memory (first 1 MB): %u bytes differ%s", nd, nd ? " at &" : "\n"); if (nd) printf("%X\n", first);
    printf("JIT: swis in blocks %llu (left %llu); %llu blocks, %llu interpreted blocks, %llu flushes, %llu selective kills, %llu slots linked, exits slot %llu computed %llu interpreter %llu code %llu\n", (unsigned long long)p_swi_inline, (unsigned long long)p_swi_left, (unsigned long long)p_blocks, (unsigned long long)p_interp_blocks, (unsigned long long)p_flushes, (unsigned long long)p_kills, (unsigned long long)p_chained, (unsigned long long)p_exits[1], (unsigned long long)p_exits[2], (unsigned long long)p_exits[3], (unsigned long long)p_exits[4]); }
  if (p_fake_swi) printf("%llu SWIs faked\n", (unsigned long long)p_swis);
  if (!nojit) for (unsigned k = 0; k < p_nuncov; k++) printf("  interpreted %llu times: %08X %s (first at &%08X)\n", (unsigned long long)p_uncov[k].n, p_uncov[k].i, arm_name(p_uncov[k].i), p_uncov[k].pc);
  FILE *o = fopen("prog.mem", "wb"); if (o) { if (strict) { fwrite(mem_a, 1, 0x1000, o); fseek(o, 0x8000, SEEK_SET); fwrite(mem_a + 0x8000, 1, 0x100000 - 0x8000, o); } else fwrite(mem_a, 1, 0x100000, o); fclose(o); }
  return 0;
}

int main(int argc, char **argv)
{
  if (argc > 2 && strcmp(argv[1], "prog") == 0)
    return prog_main(argc, argv);
  return random_main(argc, argv);
}
