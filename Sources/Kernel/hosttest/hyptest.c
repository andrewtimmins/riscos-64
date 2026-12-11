/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* Host test of the hypervisor's pure parts: c.hypdecode (what ESR_EL2 says)
 * and c.stage2 (the translation tables a guest's stage 2 and the EL2 stub's
 * stage 1 are built from).  The tables are built in memory from the host's
 * allocator, with each page's "physical address" its own address. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hyp.h"
#include "hypdecode.h"
#include "stage2.h"

static unsigned checks, failures;

#define CHECK(c) do { checks++; if (!(c)) { failures++; \
  printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)

/* --- the syndrome -------------------------------------------------------- */

static uint64_t esr(unsigned ec, uint32_t iss)
{
  return ((uint64_t)ec << 26) | (1ull << 25) | iss;
}

/* A data abort's ISS: ISV, SAS (log2 size), SSE, SRT, SF, WnR, DFSC. */
static uint32_t dabt(unsigned isv, unsigned sas, unsigned sse, unsigned srt, unsigned sf,
                     unsigned wnr, unsigned dfsc)
{
  return (isv << 24) | (sas << 22) | (sse << 21) | (srt << 16) | (sf << 15) | (wnr << 6) | dfsc;
}

static void decode_tests(void)
{
  hyp_exit_info_t x;

  /* MMIO store of a word from W2 to IPA 0x09000000: HPFAR holds IPA[51:12] at bit 4. */
  hyp_decode(0, esr(0x24, dabt(1, 2, 0, 2, 0, 1, 0x05)), 0x09000000ull, 0x09000000ull >> 8, &x);
  CHECK(x.reason == HYP_EXIT_MMIO && x.size == 4 && x.is_write == 1 && x.reg == 2 &&
        x.reg64 == 0 && x.sign_extend == 0 && x.ipa == 0x09000000ull);

  /* A load of a signed byte into X7 at a page offset: the IPA's low bits come from FAR. */
  hyp_decode(0, esr(0x24, dabt(1, 0, 1, 7, 1, 0, 0x06)), 0xFFFF000012345123ull,
             0x12345000ull >> 8, &x);
  CHECK(x.reason == HYP_EXIT_MMIO && x.size == 1 && x.is_write == 0 && x.reg == 7 &&
        x.reg64 == 1 && x.sign_extend == 1 && x.ipa == 0x12345123ull);

  /* 8 bytes, 2 bytes. */
  hyp_decode(0, esr(0x24, dabt(1, 3, 0, 30, 1, 1, 0x04)), 0x1000, 0x1000 >> 8, &x);
  CHECK(x.reason == HYP_EXIT_MMIO && x.size == 8 && x.reg == 30);
  hyp_decode(0, esr(0x24, dabt(1, 1, 0, 31, 0, 0, 0x07)), 0x2002, 0x2000 >> 8, &x);
  CHECK(x.reason == HYP_EXIT_MMIO && x.size == 2 && x.reg == 31 && x.ipa == 0x2002);

  /* No syndrome (LDP, DC ZVA): not emulable, fails. */
  hyp_decode(0, esr(0x24, dabt(0, 0, 0, 0, 0, 0, 0x05)), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_FAIL && x.cause == HYP_FAIL_DATA_ABORT);

  /* A permission fault (level 3) and an access flag fault are not MMIO. */
  hyp_decode(0, esr(0x24, dabt(1, 3, 0, 0, 1, 1, 0x0F)), 0x40100000, 0x40100000 >> 8, &x);
  CHECK(x.reason == HYP_EXIT_FAIL && x.cause == HYP_FAIL_DATA_PERM && x.ipa == 0x40100000);
  hyp_decode(0, esr(0x24, dabt(1, 3, 0, 0, 1, 0, 0x0B)), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_FAIL && x.cause == HYP_FAIL_DATA_PERM);

  /* A fault on the guest's own stage 1 walk (S1PTW, bit 7). */
  hyp_decode(0, esr(0x24, dabt(1, 3, 0, 0, 1, 0, 0x05) | (1u << 7)), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_FAIL && x.cause == HYP_FAIL_WALK);

  /* Instruction abort from the guest: the guest ended. */
  hyp_decode(0, esr(0x20, 0x05), 0x20000000, 0x20000000ull >> 8, &x);
  CHECK(x.reason == HYP_EXIT_FAIL && x.cause == HYP_FAIL_INSN_ABORT && x.ipa == 0x20000000);

  /* HVC and SMC, and their immediates. */
  hyp_decode(0, esr(0x16, 5), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_HVC && x.imm == 5);
  hyp_decode(0, esr(0x17, 0xFFFF), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_SMC && x.imm == 0xFFFF);

  /* WFI and WFE. */
  hyp_decode(0, esr(0x01, 0x1), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_WFI && x.wfe == 1);
  hyp_decode(0, esr(0x01, 0x0), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_WFI && x.wfe == 0);

  /* MRS X8, CNTP_CTL_EL0: op0 3, op1 3, CRn 14, CRm 2, op2 1, read, Rt 8. */
  hyp_decode(0, esr(0x18, (3u << 20) | (1u << 17) | (3u << 14) | (14u << 10) | (8u << 5) |
                          (2u << 1) | 1u), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_SYSREG && x.is_write == 0 && x.reg == 8 &&
        x.sysreg == ((3u << 14) | (3u << 11) | (14u << 7) | (2u << 3) | 1u));
  /* MSR of it from X3: a write. */
  hyp_decode(0, esr(0x18, (3u << 20) | (1u << 17) | (3u << 14) | (14u << 10) | (3u << 5) |
                          (2u << 1) | 0u), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_SYSREG && x.is_write == 1 && x.reg == 3);

  /* Physical interrupts, SError, and what is not expected. */
  hyp_decode(1, 0, 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_IRQ);
  hyp_decode(2, 0, 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_IRQ);
  hyp_decode(3, 0, 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_FAIL && x.cause == HYP_FAIL_SERROR);
  hyp_decode(0, esr(0x07, 0), 0, 0, &x);               /* FP trap: not enabled */
  CHECK(x.reason == HYP_EXIT_FAIL && x.cause == HYP_FAIL_UNKNOWN);
  hyp_decode(0, esr(0x0E, 0), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_FAIL && x.cause == HYP_FAIL_STATE);
  hyp_decode(0, esr(0x00, 0), 0, 0, &x);
  CHECK(x.reason == HYP_EXIT_FAIL && x.cause == HYP_FAIL_UNDEF);
}

/* --- the tables ---------------------------------------------------------- */

static unsigned pages_out, pages_ever, fail_after;

static void *t_alloc(void *ctx, uint64_t *pa)
{
  void *p;

  (void)ctx;
  if (fail_after != 0 && pages_ever >= fail_after)
    return NULL;
  p = aligned_alloc(4096, 4096);
  memset(p, 0, 4096);
  pages_out++;
  pages_ever++;
  *pa = (uint64_t)(uintptr_t)p;
  return p;
}

static void *t_table(void *ctx, uint64_t pa)
{
  (void)ctx;
  return (void *)(uintptr_t)pa;
}

static void t_release(void *ctx, uint64_t pa)
{
  (void)ctx;
  free((void *)(uintptr_t)pa);
  pages_out--;
}

static const s2_ops_t ops = { NULL, t_alloc, t_table, t_release };

static void stage2_tests(void)
{
  s2_t     s;
  uint64_t pa;
  unsigned fl;

  pages_out = pages_ever = fail_after = 0;
  CHECK(!s2_init(&s, &ops, 30, false));
  CHECK(!s2_init(&s, &ops, 40, false));
  CHECK(s2_init(&s, &ops, 36, false) && s.tables == 1 && pages_out == 1);

  /* A page and a block, and where the walk finds them. */
  CHECK(s2_map(&s, 0x40001000, 0x80002000, 0x1000, S2_R | S2_W) == 0);
  CHECK(s2_translate(&s, 0x40001234, &pa, &fl) && pa == 0x80002234 && fl == (S2_R | S2_W));
  CHECK(!s2_translate(&s, 0x40002000, &pa, &fl));
  CHECK(!s2_translate(&s, 0x40000000, &pa, &fl));
  CHECK(s2_map(&s, 0x80000000, 0x100000000ull, 0x200000, S2_R | S2_W | S2_X) == 0);
  CHECK(s2_leaves(&s) == 2);
  CHECK(s2_translate(&s, 0x801FFFFF, &pa, &fl) && pa == 0x1001FFFFFull && fl == (S2_R | S2_W | S2_X));
  CHECK(!s2_translate(&s, 0x80200000, &pa, &fl));

  /* Attributes: read only, device, no execute. */
  CHECK(s2_map(&s, 0x10000000, 0x9000000, 0x1000, S2_R | S2_DEVICE) == 0);
  CHECK(s2_translate(&s, 0x10000000, &pa, &fl) && fl == (S2_R | S2_DEVICE));
  CHECK(s2_map(&s, 0x10001000, 0x9001000, 0x1000, S2_R) == 0);
  CHECK(s2_translate(&s, 0x10001000, &pa, &fl) && fl == S2_R);

  /* The leaf's bits as the hardware reads them: normal write-back is MemAttr
   * 1111, device 0001; S2AP is bits 7:6; XN bit 54; AF bit 10. */
  {
    uint64_t *t2 = (uint64_t *)(uintptr_t)(s.root[(0x80000000ull >> 30) & 63] & 0xFFFFFFFFF000ull);
    uint64_t  d = t2[(0x80000000ull >> 21) & 511];

    CHECK((d & 3) == 1 && ((d >> 2) & 0xF) == 0xF && ((d >> 6) & 3) == 3 && (d >> 10 & 1) == 1 &&
          ((d >> 54) & 1) == 0 && ((d >> 8) & 3) == 3);
  }

  /* Overlap is refused, and out of range, and misaligned. */
  CHECK(s2_map(&s, 0x40001000, 0x1000, 0x1000, S2_R) == -2);
  CHECK(s2_map(&s, 0x80000000, 0x1000, 0x1000, S2_R) == -2);      /* inside a block */
  CHECK(s2_map(&s, 0x40001001, 0x1000, 0x1000, S2_R) == -1);
  CHECK(s2_map(&s, 1ull << 36, 0x1000, 0x1000, S2_R) == -1);
  CHECK(s2_map(&s, 0x50000000, 0x1000, 0, S2_R) == -1);

  /* Unmapping part of a block splits it into pages; the rest still maps. */
  CHECK(s2_unmap(&s, 0x80001000, 0x1000) == 0);
  CHECK(!s2_translate(&s, 0x80001000, &pa, &fl));
  CHECK(s2_translate(&s, 0x80000FFF, &pa, &fl) && pa == 0x100000FFFull && fl == (S2_R | S2_W | S2_X));
  CHECK(s2_translate(&s, 0x80002000, &pa, &fl) && pa == 0x100002000ull);
  CHECK(s2_translate(&s, 0x801FFFFF, &pa, &fl) && pa == 0x1001FFFFFull);
  CHECK(s2_leaves(&s) == 3 + 511);                  /* the 0x40001000 page, the two attribute pages, the split block */

  /* Unmapping what is not mapped is not an error. */
  CHECK(s2_unmap(&s, 0x20000000, 0x10000000) == 0);
  CHECK(s2_unmap(&s, 0x40001000, 0x1000) == 0);
  CHECK(!s2_translate(&s, 0x40001000, &pa, &fl));
  CHECK(s2_unmap(&s, 0x80000001, 0x1000) == -1);

  /* A mapping over the same range once it is clear. */
  CHECK(s2_map(&s, 0x40001000, 0x7000, 0x2000, S2_R | S2_X) == 0);
  CHECK(s2_translate(&s, 0x40002000, &pa, &fl) && pa == 0x8000 && fl == (S2_R | S2_X));

  /* A 1 MB range at an unaligned physical address uses pages only; an aligned
   * 4 MB one uses two blocks. */
  {
    uint64_t before = s2_leaves(&s);

    CHECK(s2_map(&s, 0x100000000ull, 0x3000, 0x100000, S2_R) == 0);
    CHECK(s2_leaves(&s) == before + 256);
    CHECK(s2_map(&s, 0x200000000ull, 0x200000000ull, 0x400000, S2_R) == 0);
    CHECK(s2_leaves(&s) == before + 258);
  }

  /* The tables are all given back. */
  s2_destroy(&s);
  CHECK(pages_out == 0);

  /* A map that runs out of pages: -3, and still destroys cleanly. */
  pages_ever = 0;
  fail_after = 4;                                   /* the root and three tables */
  CHECK(s2_init(&s, &ops, 39, false));
  CHECK(s2_map(&s, 0x1000, 0x1000, 0x1000, S2_R) == 0);        /* root, L2, L3: 3 pages */
  CHECK(s2_map(&s, 0x40000000, 0x1000, 0x1000, S2_R) == -3);   /* another L2 and L3: only one more */
  s2_destroy(&s);
  CHECK(pages_out == 0);
  fail_after = 0;

  /* VTCR and VTTBR. */
  CHECK(s2_vtcr(36) == (28ull | (1ull << 6) | (1ull << 8) | (1ull << 10) | (3ull << 12) |
                        (2ull << 16) | (1ull << 31)));
  CHECK(s2_init(&s, &ops, 36, false));
  CHECK(s2_vttbr(&s, 5) == (s.root_pa | (5ull << 48)));
  s2_destroy(&s);

  /* The EL2 stub's stage 1: identity, attribute 0, AP[1] set, no XN for code. */
  CHECK(s2_init(&s, &ops, 39, true));
  CHECK(s2_map(&s, 0x40000000, 0x40000000, 0x400000, S2_R | S2_W | S2_X) == 0);
  CHECK(s2_translate(&s, 0x40123456, &pa, &fl) && pa == 0x40123456 && fl == (S2_R | S2_W | S2_X));
  {
    uint64_t *t2 = (uint64_t *)(uintptr_t)(s.root[(0x40000000ull >> 30) & 511] & 0xFFFFFFFFF000ull);
    uint64_t  d = t2[(0x40000000ull >> 21) & 511];

    CHECK((d & 3) == 1 && ((d >> 2) & 7) == 0 && ((d >> 7) & 1) == 0 && ((d >> 54) & 1) == 0);
  }
  s2_destroy(&s);
  CHECK(pages_out == 0);
}

/* --- the GICv3 virtual interface's structures (h.hyp) -------------------- */

static void vgic_tests(void)
{
  uint64_t lr = 40u | HYP_LR_PENDING | HYP_LR_GROUP1 | HYP_LR_PRIO(0x40) | HYP_LR_EOI;

  CHECK(HYP_LR_STATE(lr) == 1 && HYP_LR_VINTID(lr) == 40 && ((lr >> 48) & 0xFF) == 0x40);
  CHECK((lr & HYP_LR_HW) == 0 && (lr & HYP_LR_EOI) == (1ull << 41));
  CHECK(HYP_LR_PRIO(0xFF) == (0xF8ull << 48));                /* the low three bits are not implemented */
  CHECK(HYP_LR_STATE(HYP_LR_ACTIVE) == 2 && HYP_LR_STATE(HYP_LR_ACTIVE | HYP_LR_PENDING) == 3);
  CHECK(HYP_LR_PINTID(27) == (27ull << 32) && HYP_LR_PINTID(0xFFFFF) == (0x1FFFull << 32));
  CHECK((HYP_ICH_HCR_EN & HYP_ICH_HCR_GUEST) == 0);          /* the two modes do not mix: En clear means traps */
  CHECK(offsetof(hyp_vcpu_t, ich_lr) == HV_ICH_LR && offsetof(hyp_vcpu_t, v) == HV_V);
  CHECK(sizeof(hyp_vcpu_t) == HV_SIZE && HYP_EXIT_VGIC == 9);
  CHECK(sizeof(((hyp_vcpu_t *)0)->ich_lr) / 8 == 16 && sizeof(((hyp_vcpu_t *)0)->ich_ap0r) / 8 == 4);
}

int main(void)
{
  vgic_tests();
  decode_tests();
  stage2_tests();
  printf("hyptest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
