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

/* pcietest: c.brcmpcie, c.pcieenum and c.mip on the build machine, against
 * a model of a BCM2712 root complex (Doc.Plans.Pi5PCIe 8).
 *
 * The model is the register behaviour the bring-up relies on [BRCM]: the
 * bridge reset's set/clear/status, rescal's start and status, MDIO's done
 * bit, PCIE_STATUS's link bits following PERST# and the device, the root
 * port's Link Status, and configuration space through EXT_CFG_INDEX with
 * either layout.  Behind the root port: RP1 (vendor &1DE4; BARs 0, 1, 2
 * of 16 KB, 4 MB, 64 KB, as rp1.dtsi's ranges imply), or an NVMe SSD (a
 * 64-bit BAR 0 of 16 KB), or nothing.  The model also fails the test if a
 * register is read while the bridge is held [RONE]. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "pcie.h"

static unsigned checks, failed;

#define CHECK(what, cond)                                                       \
  do {                                                                          \
    checks++;                                                                   \
    if (!(cond)) {                                                              \
      failed++;                                                                 \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, what);                     \
    }                                                                           \
  } while (0)

/* --- the model ------------------------------------------------------------ */

enum { DEV_NONE, DEV_RP1, DEV_NVME };

typedef struct {
  uint32_t rc[0xA000 / 4];
  uint32_t reset_status;
  uint32_t rescal_start;
  bool     rescal_ran;
  unsigned held_reads;              /* reads of the block while held: must stay 0 */
  unsigned mdio_n;
  uint16_t mdio_reg[16], mdio_data[16];
  uint64_t now_us, perst_at;
  bool     perst_released;
  /* the device */
  unsigned dev;
  unsigned dev_gen;                 /* fastest the device trains */
  bool     gen3_drops;              /* the link falls within 50 ms at Gen 3 */
  bool     old_layout;              /* answers only in the older layout */
  unsigned crs_ms;                  /* Retry Status for this long after PERST# */
  uint32_t cfg[1024];
  uint64_t bar_size[6];
  bool     bar64[6];
  unsigned power_calls;
  bool     verbose;
  unsigned bit;                     /* this root complex's bridge reset bit */
} model_t;

#define REG(m, off) ((m)->rc[(off) / 4u])

static bool bridge_held(model_t *m)
{
  return (m->reset_status & (1u << m->bit)) != 0;
}

static unsigned trained_gen(model_t *m)
{
  unsigned want = REG(m, 0xAC + 0x30) & 0xF, cap = REG(m, 0x4DC) & 0xF;

  if (want == 0 || (cap != 0 && cap < want))
    want = cap;
  return want < m->dev_gen ? want : m->dev_gen;
}

static bool link_up(model_t *m)
{
  if (m->dev == DEV_NONE || !m->perst_released || bridge_held(m))
    return false;
  if (m->now_us - m->perst_at < 20000)
    return false;                                    /* 20 ms to train */
  if (m->gen3_drops && trained_gen(m) >= 3 && m->now_us - m->perst_at > 120000)
    return false;
  return true;
}

static void device_reset(model_t *m)
{
  memset(m->cfg, 0, sizeof m->cfg);
  if (m->dev == DEV_RP1) {
    m->cfg[0] = 0x00011DE4u;
    m->cfg[2] = 0x02000000u;                         /* class &020000, revision 0 */
    m->bar_size[0] = 0x4000; m->bar_size[1] = 0x400000; m->bar_size[2] = 0x10000;
  } else if (m->dev == DEV_NVME) {
    m->cfg[0] = 0xA80A144Du;
    m->cfg[2] = 0x01080200u;
    m->bar_size[0] = 0x4000; m->bar64[0] = true;
  }
}

static uint32_t dev_cfg_read(model_t *m, unsigned bus, unsigned devfn, unsigned where)
{
  if (bus != 1 || devfn != 0 || m->dev == DEV_NONE)
    return 0xFFFFFFFFu;
  if (m->now_us - m->perst_at < (uint64_t)m->crs_ms * 1000u)
    return where == 0 ? 0xFFFF0001u : 0xFFFFFFFFu;   /* CRS visible */
  return m->cfg[(where & 0xFFC) / 4];
}

static void dev_cfg_write(model_t *m, unsigned bus, unsigned devfn, unsigned where, uint32_t v)
{
  unsigned i = (where & 0xFFC) / 4;

  if (bus != 1 || devfn != 0 || m->dev == DEV_NONE)
    return;
  if (i >= 4 && i < 10) {
    unsigned b = i - 4;
    if (m->bar_size[b] != 0)
      v = (v & ~(uint32_t)(m->bar_size[b] - 1u)) | (m->bar64[b] ? 4u : 0u);
    else if (b > 0 && m->bar64[b - 1])
      ;                                              /* the upper half: all bits */
    else
      v = 0;
  }
  if (i == 1)
    v = (m->cfg[1] & 0xFFFF0000u & ~(v & 0xFFFF0000u)) | (v & 0xFFFFu);  /* status W1C */
  m->cfg[i] = v;
}

static uint32_t m_rd(void *ctx, unsigned block, uint32_t off)
{
  model_t *m = ctx;
  uint32_t index;

  if (block == PCIE_BLK_RESET)
    return off == BRCM_RST_BANK1 + BRCM_RST_STATUS ? m->reset_status : 0;
  if (block == PCIE_BLK_RESCAL)
    return off == 0 ? m->rescal_start : off == 8 ? (m->rescal_start & 1u) : 0;
  if (bridge_held(m)) {
    m->held_reads++;
    return 0xDEADDEADu;
  }
  if (off == BRCM_PCIE_STATUS)
    return BRCM_STATUS_RC | (link_up(m) ? BRCM_STATUS_DL_ACTIVE | BRCM_STATUS_PHYLINKUP : 0);
  if (off == BRCM_CAP + 0x10) {
    uint32_t ls = link_up(m) ? (trained_gen(m) | 1u << 4) : 0;
    return (REG(m, off) & 0xFFFFu) | ls << 16;
  }
  index = REG(m, BRCM_EXT_CFG_INDEX);
  if (off >= BRCM_EXT_CFG_DATA && off < BRCM_EXT_CFG_DATA + 0x1000u)
    return m->old_layout ? 0xFFFFFFFFu :
           dev_cfg_read(m, index >> 20, (index >> 12) & 0xFF, off - BRCM_EXT_CFG_DATA);
  if (off == BRCM_EXT_CFG_INDEX + 4u)
    return !m->old_layout ? 0xFFFFFFFFu :
           dev_cfg_read(m, index >> 20, (index >> 12) & 0xFF, index & 0xFFC);
  return REG(m, off);
}

static void m_wr(void *ctx, unsigned block, uint32_t off, uint32_t v)
{
  model_t *m = ctx;
  uint32_t index;

  if (block == PCIE_BLK_RESET) {
    if (off == BRCM_RST_BANK1 + BRCM_RST_SET)
      m->reset_status |= v;
    else if (off == BRCM_RST_BANK1 + BRCM_RST_CLEAR)
      m->reset_status &= ~v;
    return;
  }
  if (block == PCIE_BLK_RESCAL) {
    if (off == 0) {
      if (v & 1u)
        m->rescal_ran = true;
      m->rescal_start = v;
    }
    return;
  }
  if (bridge_held(m)) {
    m->held_reads++;                                 /* a write counts too */
    return;
  }
  if (off == 0x1104u && (v & 0x80000000u)) {          /* MDIO write: done at once */
    if (m->mdio_n < 16) {
      m->mdio_reg[m->mdio_n] = (uint16_t)REG(m, 0x1100);
      m->mdio_data[m->mdio_n] = (uint16_t)v;
      m->mdio_n++;
    }
    v &= ~0x80000000u;
  }
  if (off == 0x4064u) {                               /* PCIE_CTRL: PERSTB */
    bool rel = (v & 4u) != 0;
    if (rel && !m->perst_released) {
      m->perst_at = m->now_us;
      device_reset(m);
    }
    m->perst_released = rel;
  }
  index = REG(m, BRCM_EXT_CFG_INDEX);
  if (off >= BRCM_EXT_CFG_DATA && off < BRCM_EXT_CFG_DATA + 0x1000u) {
    if (!m->old_layout)
      dev_cfg_write(m, index >> 20, (index >> 12) & 0xFF, off - BRCM_EXT_CFG_DATA, v);
    return;
  }
  if (off == BRCM_EXT_CFG_INDEX + 4u) {
    if (m->old_layout)
      dev_cfg_write(m, index >> 20, (index >> 12) & 0xFF, index & 0xFFC, v);
    return;
  }
  if (off == 0x416Cu)
    v &= ~(1u << 12);                                /* a C1: QoS timing fix reads 0 */
  REG(m, off) = v;
}

static void m_wr16(void *ctx, unsigned block, uint32_t off, uint16_t v)
{
  model_t *m = ctx;
  uint32_t w;

  if (block != PCIE_BLK_RC)
    return;
  if (off >= BRCM_EXT_CFG_DATA && off < BRCM_EXT_CFG_DATA + 0x1000u) {
    uint32_t index = REG(m, BRCM_EXT_CFG_INDEX), at = off - BRCM_EXT_CFG_DATA;
    w = dev_cfg_read(m, index >> 20, (index >> 12) & 0xFF, at & ~3u);
    w = (off & 2) ? (w & 0xFFFFu) | (uint32_t)v << 16 : (w & 0xFFFF0000u) | v;
    dev_cfg_write(m, index >> 20, (index >> 12) & 0xFF, at & ~3u, w);
    return;
  }
  w = REG(m, off & ~3u);
  w = (off & 2) ? (w & 0xFFFFu) | (uint32_t)v << 16 : (w & 0xFFFF0000u) | v;
  REG(m, off & ~3u) = w;
}

static void m_delay(void *ctx, unsigned us)
{
  ((model_t *)ctx)->now_us += us;
}

static void m_say(void *ctx, const char *line)
{
  if (((model_t *)ctx)->verbose)
    printf("  %s\n", line);
}

static bool m_power(void *ctx, bool on)
{
  (void)on;
  ((model_t *)ctx)->power_calls++;
  return true;
}

static void model_init(model_t *m, unsigned bit, unsigned dev, unsigned dev_gen)
{
  memset(m, 0, sizeof *m);
  m->bit = bit;
  m->dev = dev;
  m->dev_gen = dev_gen;
  m->reset_status = 1u << 11 | 1u << 12;             /* both bridges held, as at power-on */
  REG(m, BRCM_CAP + 0x1C) = 0x00010000u;             /* RTCAP: CRS software visibility */
  REG(m, 0x4DC) = 0x3u;                              /* the port can do Gen 3 */
  REG(m, 0x416C) = 0;                                /* AXI_INTF_CTRL: no QoS timing fix (C1) */
}

/* The descriptors, as c.pcie's (facts from the firmware's trees). */
static const pcie_desc_t pcie1 = {
  "pcie1", 0x1000110000ull, 11, 1, 2, false, true, false, { 3, 3, 3, 3 },
  { { 0x1B80000000ull, 0x80000000ull, 0x80000000ull },
    { 0x1800000000ull, 0x400000000ull, 0x380000000ull } },
  2, { { 0x0ull, 0x1000000000ull, 0x1000000000ull },
       { 0x1000131000ull, 0xFFFFFFF000ull, 0x1000u } },
  219, 1, true
};

static const pcie_desc_t pcie2 = {
  "pcie2", 0x1000120000ull, 12, 4, 2, true, false, true, { 8, 8, 8, 9, 10, 10, 11, 11 },
  { { 0x1F00000000ull, 0x0ull, 0xFFFFFFFCull },
    { 0x1C00000000ull, 0x400000000ull, 0x300000000ull } },
  3, { { 0x0ull, 0x1000000000ull, 0x1000000000ull },
       { 0x1000130000ull, 0xFFFFFFF000ull, 0x1000u },
       { 0x1F00000000ull, 0x0ull, 0x400000u } },
  229, 0, false
};

static pcie_io_t io_for(model_t *m)
{
  return (pcie_io_t){ m_rd, m_wr, m_wr16, m_delay, m_say, m_power, m };
}

/* c.pcieenum's operations over the model and c.brcmpcie. */
typedef struct { pcie_rc_t *rc; pcie_io_t *io; } enum_ctx_t;

static bool e_rd(void *ctx, unsigned bus, unsigned devfn, unsigned where, uint32_t *v)
{
  enum_ctx_t *e = ctx;
  return brcm_cfg_read(e->rc, e->io, bus, devfn, where, 4, v);
}

static bool e_wr(void *ctx, unsigned bus, unsigned devfn, unsigned where, uint32_t v)
{
  enum_ctx_t *e = ctx;
  return brcm_cfg_write(e->rc, e->io, bus, devfn, where, 4, v);
}

/* --- the tests --------------------------------------------------------------- */

static void test_arithmetic(void)
{
  CHECK("ibar 4 KB is &1C", brcm_ibar_size_code(0x1000) == 0x1C);
  CHECK("ibar 32 KB is &1F", brcm_ibar_size_code(0x8000) == 0x1F);
  CHECK("ibar 64 KB is 1", brcm_ibar_size_code(0x10000) == 1);
  CHECK("ibar 4 MB is 7", brcm_ibar_size_code(0x400000) == 7);
  CHECK("ibar 64 GB is 21", brcm_ibar_size_code(0x1000000000ull) == 21);
  CHECK("ibar 128 GB is off", brcm_ibar_size_code(0x2000000000ull) == 0);
  CHECK("ibar 3 KB is off", brcm_ibar_size_code(0xC00) == 0);
  /* pcie2's 32-bit window: CPU &1F_0000_0000, 4 GB less 4. */
  CHECK("base/limit low 12 bits", brcm_win_base_limit(0x1F00000000ull, 0xFFFFFFFCull, 0) ==
                                  0xFFF00000u);
  CHECK("base hi", brcm_win_base_hi(0x1F00000000ull, 0xABCDEF00u) == 0xABCDEF1Fu);
  CHECK("limit hi", brcm_win_limit_hi(0x1F00000000ull, 0xFFFFFFFCull, 0) == 0x1Fu);
  /* pcie1's: CPU &1B_8000_0000, 2 GB: base MB &1B800, limit &1BFFF. */
  CHECK("pcie1 base/limit", brcm_win_base_limit(0x1B80000000ull, 0x80000000ull, 0) ==
                            (0x800u << 4 | 0xFFFu << 20));
  CHECK("pcie1 base hi", brcm_win_base_hi(0x1B80000000ull, 0) == 0x1Bu);
  CHECK("GICD_ICFGR for INTID 160", gic_icfgr_offset(160) == 0xC28 &&
                                    gic_icfgr_edge_bit(160) == 2u);
  CHECK("GICD_ICFGR for INTID 287", gic_icfgr_offset(287) == 0xC44 &&
                                    gic_icfgr_edge_bit(287) == 2u << 30);
}

static void test_mip(void)
{
  mip_t m0 = { NULL, 0x1000130000ull, 128, 0, 64, 0xFFFFFFF000ull, 0 };
  mip_t m1 = { NULL, 0x1000131000ull, 247, 8, 8, 0xFFFFFFF000ull, 0 };
  int a, b, c, d;

  mip_init(&m0);                                     /* unmapped: nothing */
  a = mip_alloc(&m0, 1);
  b = mip_alloc(&m0, 4);
  c = mip_alloc(&m0, 2);
  d = mip_alloc(&m0, 3);
  CHECK("MIP0: 1 at 0", a == 0);
  CHECK("MIP0: 4 aligned at 4", b == 4);
  CHECK("MIP0: 2 aligned at 2", c == 2);
  CHECK("MIP0: 3 refused (not a power of two)", d == -1);
  CHECK("MIP0 vector 0: SPI 128, INTID 160, data 0", mip_spi(&m0, 0) == 128 &&
        mip_data(&m0, 0) == 0 && mip_vector_of(&m0, 160) == 0);
  CHECK("MIP0 vector 63: INTID 223", mip_vector_of(&m0, 223) == 63 &&
        mip_vector_of(&m0, 224) == -1 && mip_vector_of(&m0, 159) == -1);
  mip_free(&m0, 4, 4);
  CHECK("MIP0: freed 4 given again", mip_alloc(&m0, 4) == 4);
  CHECK("MIP0: 64 refused while any used", mip_alloc(&m0, 64) == -1);

  CHECK("MIP1 vector 0: SPI 255, INTID 287, data 8", mip_spi(&m1, 0) == 255 &&
        mip_data(&m1, 0) == 8 && mip_vector_of(&m1, 287) == 0);
  CHECK("MIP1 vector 7: SPI 262 (msi-ranges' last)", mip_spi(&m1, 7) == 262 &&
        mip_vector_of(&m1, 294) == 7 && mip_vector_of(&m1, 295) == -1);
  CHECK("MIP1: all 8", mip_alloc(&m1, 8) == 0);
  CHECK("MIP1: then none", mip_alloc(&m1, 1) == -1);
  mip_free(&m1, 0, 8);
  CHECK("MIP1: 16 refused (only 8)", mip_alloc(&m1, 16) == -1);

  {
    uint32_t regs[0x80 / 4];
    mip_t    m = m0;
    memset(regs, 0x55, sizeof regs);
    m.regs = regs;
    mip_init(&m);
    CHECK("MIP init: host unmasked, VPU masked, all edges",
          regs[0x40 / 4] == 0 && regs[0x50 / 4] == 0 && regs[0x60 / 4] == 0xFFFFFFFFu &&
          regs[0x70 / 4] == 0xFFFFFFFFu && regs[0x20 / 4] == 0xFFFFFFFFu &&
          regs[0x30 / 4] == 0xFFFFFFFFu);
  }
}

static void test_pcie2_rp1(void)
{
  static model_t m;
  pcie_rc_t      rc = { .d = &pcie2 };
  pcie_io_t      io;
  pcie_enum_t    e;
  const char    *why;
  uint32_t       id, v = 0;
  static const uint16_t want_reg[8] = { 0x1F, 0x16, 0x17, 0x18, 0x19, 0x1B, 0x1C, 0x1E };
  static const uint16_t want_dat[8] = { 0x1600, 0x50B9, 0xBDA1, 0x0094, 0x97B4, 0x5030,
                                        0x5030, 0x0007 };
  bool           phy_ok = true;

  model_init(&m, 12, DEV_RP1, 2);
  io = io_for(&m);
  why = brcm_bring_up(&rc, &io, true, 2);
  CHECK("pcie2: up", why == NULL && rc.state == PCIE_STATE_UP);
  CHECK("pcie2: never touched while held", m.held_reads == 0);
  CHECK("pcie2: rescal run and its start cleared", m.rescal_ran && (m.rescal_start & 1u) == 0);
  CHECK("pcie2: its bridge out of reset, pcie1's still held",
        (m.reset_status & (1u << 12)) == 0 && (m.reset_status & (1u << 11)) != 0);
  CHECK("pcie2: Gen 2 x1 (the model's width)", rc.gen == 2 && rc.width == 1);
  CHECK("pcie2: eight MDIO writes", m.mdio_n == 8);
  for (unsigned i = 0; i < 8 && i < m.mdio_n; i++)
    if (m.mdio_reg[i] != want_reg[i] || m.mdio_data[i] != want_dat[i])
      phy_ok = false;
  CHECK("pcie2: the PHY table in order", phy_ok);
  CHECK("pcie2: no power call (pcie1 only)", m.power_calls == 0);
  CHECK("pcie2: MISC_CTRL", (REG(&m, 0x4008) & 0x303480u) == 0x203480u);
  CHECK("pcie2: inbound 1: PCI &10_0000_0000, 64 GB, to CPU 0",
        REG(&m, 0x402C) == 21u && REG(&m, 0x4030) == 0x10u && REG(&m, 0x40AC) == 1u &&
        REG(&m, 0x40B0) == 0);
  CHECK("pcie2: inbound 2: the MIP page", REG(&m, 0x4034) == (0xFFFFF000u | 0x1Cu) &&
        REG(&m, 0x4038) == 0xFFu && REG(&m, 0x40B4) == (0x00130000u | 1u) &&
        REG(&m, 0x40B8) == 0x10u);
  CHECK("pcie2: inbound 3: 4 MB at PCI 0 to &1F_0000_0000", REG(&m, 0x403C) == 7u &&
        REG(&m, 0x4040) == 0 && REG(&m, 0x40BC) == 1u && REG(&m, 0x40C0) == 0x1Fu);
  CHECK("pcie2: outbound 0", REG(&m, 0x400C) == 0 && REG(&m, 0x4010) == 0 &&
        REG(&m, 0x4070) == 0xFFF00000u && REG(&m, 0x4080) == 0x1Fu && REG(&m, 0x4084) == 0x1Fu);
  CHECK("pcie2: outbound 1 (prefetchable)", REG(&m, 0x4014) == 0 && REG(&m, 0x4018) == 4u &&
        REG(&m, 0x4074) == 0xFFF00000u && REG(&m, 0x4088) == 0x1Cu &&
        REG(&m, 0x408C) == 0x1Eu);
  CHECK("pcie2: ASPM L1 only (aspm-no-l0s), Gen 2 cap",
        (REG(&m, 0x4DC) & 0xC0Fu) == (0x800u | 2u));
  CHECK("pcie2: bridge class", (REG(&m, 0x43C) & 0xFFFFFFu) == 0x060400u);
  CHECK("pcie2: VDM QoS &BBAA9888", REG(&m, 0x4168) == 0xBBAA9888u &&
        REG(&m, 0x4164) == 0xBBAA9888u && (REG(&m, 0x40A0) & 0x20u) != 0 &&
        (REG(&m, 0xA20) & 0x70000u) == 0x70000u);
  CHECK("pcie2: AXI: fixes on, request FIFO QoS off, 15 outstanding (a C1: no timing fix)",
        (REG(&m, 0x416C) & 0x38BFu) == (0x2800u | 15u));
  CHECK("pcie2: PM clock period &12", (REG(&m, 0x184C) & 0xFFu) == 0x12u);
  CHECK("pcie2: CLKREQ default (L1SS enable)", (REG(&m, 0x4304) & 0x312u) == 0 &&
        (REG(&m, 0x4304) & 0x200000u) != 0 && (REG(&m, 0x4304) & 0x08000000u) == 0);
  CHECK("pcie2: CRS software visibility on", (REG(&m, 0xAC + 0x1C) & 0x10u) != 0);
  CHECK("pcie2: little-endian inbound", (REG(&m, 0x188) & 0xCu) == 0);

  id = brcm_device_wait(&rc, &io, 1000);
  CHECK("pcie2: RP1 answers, Linux's layout", id == 0x00011DE4u && !rc.old_layout);

  CHECK("cfg: bus 0 device 1 refused", !brcm_cfg_read(&rc, &io, 0, 8, 0, 4, &v) &&
        v == 0xFFFFFFFFu);
  CHECK("cfg: bus 1 device 1 refused", !brcm_cfg_read(&rc, &io, 1, 8, 0, 4, &v));
  CHECK("cfg: misaligned refused", !brcm_cfg_read(&rc, &io, 1, 0, 2, 4, &v));
  CHECK("cfg: bus 1 half-word", brcm_cfg_read(&rc, &io, 1, 0, 2, 2, &v) && v == 0x0001u);
  CHECK("cfg: bus 1 byte", brcm_cfg_read(&rc, &io, 1, 0, 1, 1, &v) && v == 0x1Du);

  {
    enum_ctx_t     ec = { &rc, &io };
    pcie_cfg_ops_t ops = { e_rd, e_wr, &ec };
    bool           ok = pcie_enum_place(&ops, pcie2.out[0].pci, pcie2.out[0].size, &e);

    CHECK("enum: RP1 placed", ok);
    CHECK("enum: BAR 1 (4 MB) at PCI 0, as rp1.dtsi's ranges", e.bar[1].placed &&
          e.bar[1].pci == 0 && m.cfg[5] == 0);
    CHECK("enum: BAR 2 (64 KB, RP1's SRAM) at &40_0000", e.bar[2].pci == 0x400000u &&
          m.cfg[6] == 0x400000u);
    CHECK("enum: BAR 0 (16 KB) at &41_0000", e.bar[0].pci == 0x410000u &&
          m.cfg[4] == 0x410000u);
    CHECK("enum: device decode and master", (m.cfg[1] & 6u) == 6u);
    CHECK("enum: root port buses 0, 1, 1", (REG(&m, 0x18) & 0xFFFFFFu) == 0x010100u);
    CHECK("enum: root port memory window &0-&4F_FFFF",
          REG(&m, 0x20) == 0x00400000u && REG(&m, 0x24) == 0x0000FFF0u);
    CHECK("enum: root port decode and master", (REG(&m, 0x04) & 6u) == 6u);
  }

  /* A byte write of Command must not write Status's one-to-clear bits. */
  m.cfg[1] |= 0xF9000000u;
  CHECK("cfg: byte write of Command", brcm_cfg_write(&rc, &io, 1, 0, 4, 1, 0x06));
  CHECK("cfg: Status untouched by it", (m.cfg[1] & 0xFFFF0000u) == 0xF9000000u &&
        (m.cfg[1] & 0xFFu) == 0x06u);

  brcm_power_down(&rc, &io);
  CHECK("power down: PERST# held, bridge held", (REG(&m, 0x4064) & 4u) == 0 &&
        (m.reset_status & (1u << 12)) != 0 && m.held_reads == 0);
  CHECK("power down: no link reported", !brcm_link_up(&rc, &io) && m.held_reads == 0);
  CHECK("power down: config refused", !brcm_cfg_read(&rc, &io, 0, 0, 0, 4, &v) &&
        m.held_reads == 0);
}

static void test_pcie1_nvme(void)
{
  static model_t m;
  pcie_rc_t      rc = { .d = &pcie1 };
  pcie_io_t      io;
  pcie_enum_t    e;
  const char    *why;

  /* Gen 3 asked for, the SSD can: stays at Gen 3. */
  model_init(&m, 11, DEV_NVME, 3);
  io = io_for(&m);
  why = brcm_bring_up(&rc, &io, false, 3);
  CHECK("pcie1 Gen 3: up", why == NULL && rc.gen == 3);
  CHECK("pcie1: no rescal when told not to", !m.rescal_ran);
  CHECK("pcie1: the 3.3 V switched on", m.power_calls == 1);
  CHECK("pcie1: FIFO QoS &3333 in all eight", REG(&m, 0x4160) == 0x3333u &&
        REG(&m, 0x4144) == 0x3333u && (REG(&m, 0x40A0) & 0x20u) == 0);
  CHECK("pcie1: ASPM L1 and L0s", (REG(&m, 0x4DC) & 0xC00u) == 0xC00u);
  CHECK("pcie1: CLKREQ safe: refclk override, L1SS off",
        (REG(&m, 0x4304) & 0x310012u) == 0x110000u && (REG(&m, 0x4F8) & 0xF8u) == 0x10u);
  CHECK("pcie1: two inbound windows only", REG(&m, 0x403C) == 0);
  CHECK("pcie1: NVMe answers", brcm_device_wait(&rc, &io, 1000) == 0xA80A144Du);
  {
    enum_ctx_t     ec = { &rc, &io };
    pcie_cfg_ops_t ops = { e_rd, e_wr, &ec };
    bool           ok = pcie_enum_place(&ops, pcie1.out[0].pci, pcie1.out[0].size, &e);

    CHECK("enum: NVMe placed, 64-bit BAR 0 at the window start", ok && e.bar[0].is64 &&
          e.bar[0].pci == 0x80000000u && m.cfg[4] == (0x80000000u | 4u) && m.cfg[5] == 0);
    CHECK("enum: class &010802", e.class_code == 0x010802u);
    CHECK("enum: root port window 1 MB at &8000_0000",
          REG(&m, 0x20) == (0x8000u | 0x80000000u));
  }

  /* Gen 3 asked for, the SSD can only do Gen 2: Gen 2, no retrain. */
  model_init(&m, 11, DEV_NVME, 2);
  io = io_for(&m);
  rc = (pcie_rc_t){ .d = &pcie1 };
  why = brcm_bring_up(&rc, &io, false, 3);
  CHECK("Gen 3 asked, Gen 2 device: up at Gen 2", why == NULL && rc.gen == 2);

  /* Gen 3 trains, then the link falls (a poor cable): Gen 2. */
  model_init(&m, 11, DEV_NVME, 3);
  m.gen3_drops = true;
  io = io_for(&m);
  rc = (pcie_rc_t){ .d = &pcie1 };
  why = brcm_bring_up(&rc, &io, false, 3);
  CHECK("Gen 3 unstable: trained again at Gen 2", why == NULL && rc.gen == 2 &&
        (REG(&m, 0xAC + 0x30) & 0xFu) == 2u && (REG(&m, 0x4DC) & 0xFu) == 2u);

  /* Nothing on the connector. */
  model_init(&m, 11, DEV_NONE, 0);
  io = io_for(&m);
  rc = (pcie_rc_t){ .d = &pcie1 };
  why = brcm_bring_up(&rc, &io, false, 2);
  CHECK("nothing there: fails with a reason", why != NULL && rc.state == PCIE_STATE_FAILED &&
        strstr(rc.why, "no link") != NULL);
  CHECK("nothing there: left held, never read while held", (m.reset_status & (1u << 11)) &&
        m.held_reads == 0 && (REG(&m, 0x4064) & 4u) == 0);

  /* An SSD that asks for time (Retry Status for 300 ms), in the older layout. */
  model_init(&m, 11, DEV_NVME, 2);
  m.crs_ms = 300;
  m.old_layout = true;
  io = io_for(&m);
  rc = (pcie_rc_t){ .d = &pcie1 };
  why = brcm_bring_up(&rc, &io, false, 2);
  CHECK("slow SSD: up", why == NULL);
  CHECK("slow SSD: answers in the older layout after Retry Status",
        brcm_device_wait(&rc, &io, 1000) == 0xA80A144Du && rc.old_layout);
  CHECK("slow SSD: waited at least 300 ms from PERST#", m.now_us - m.perst_at >= 300000u);

  /* One that never answers. */
  model_init(&m, 11, DEV_NVME, 2);
  m.crs_ms = 5000;
  io = io_for(&m);
  rc = (pcie_rc_t){ .d = &pcie1 };
  (void)brcm_bring_up(&rc, &io, false, 2);
  CHECK("silent SSD: all ones after 1 s", brcm_device_wait(&rc, &io, 1000) == 0xFFFFFFFFu);
}

static void test_enum_fit(void)
{
  static model_t m;
  pcie_rc_t      rc = { .d = &pcie1 };
  pcie_io_t      io;
  pcie_enum_t    e;

  model_init(&m, 11, DEV_RP1, 2);
  io = io_for(&m);
  (void)brcm_bring_up(&rc, &io, false, 2);
  (void)brcm_device_wait(&rc, &io, 1000);
  {
    enum_ctx_t     ec = { &rc, &io };
    pcie_cfg_ops_t ops = { e_rd, e_wr, &ec };
    CHECK("enum: a 2 MB window will not hold RP1's 4 MB",
          !pcie_enum_place(&ops, 0x80000000u, 0x200000u, &e) && strstr(e.why, "BAR 1") != NULL);
  }
}

int main(int argc, char **argv)
{
  (void)argv;
  (void)argc;
  test_arithmetic();
  test_mip();
  test_pcie2_rp1();
  test_pcie1_nvme();
  test_enum_fit();
  printf("pcietest: %u checks, %u failed\n", checks, failed);
  return failed != 0;
}
