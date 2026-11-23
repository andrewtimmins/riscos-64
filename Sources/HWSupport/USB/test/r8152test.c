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

/* The host test of c.r8152: the RTL8152/RTL8153 bring-up against a fake
 * chip left as U-Boot's driver leaves a real one (out-of-band, receive
 * gated, receive filter cleared, aggregation off, the PHY powered down),
 * checking that it ends with receive and transmit on, the gate open and
 * the filter set; the byte enables of every write; the OCP window and
 * the PHY's registers through it; the MAC address; the time limits
 * against a fake clock (a dead chip, a reset that never ends); the link
 * from PLA_PHYSTATUS and the interrupt report; and the receive and
 * transmit framing with crafted buffers, several frames to a transfer. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "r8152.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* --- the fake chip ---------------------------------------------------------- */

typedef struct {
  uint32_t      pla[0x10000 / 4], usb[0x10000 / 4];
  uint16_t      ocp[0x10000 / 2];
  uint16_t      sram[0x10000];
  unsigned      ocp_base;
  bool          cr_reset_pending;
  bool          cr_reset_stuck;          /* PLA_CR's reset bit never clears */
  bool          dead;
  unsigned long clock;
  unsigned      requests, bad_byte_en;
  unsigned      base_writes;
} chip_t;

static chip_t chip;

static uint32_t *word(chip_t *c, unsigned block, unsigned addr)
{
  return block == RTL_BLOCK_PLA ? &c->pla[(addr & 0xFFFFu) / 4] : &c->usb[(addr & 0xFFFFu) / 4];
}

static bool in_window(unsigned block, unsigned addr)
{
  return block == RTL_BLOCK_PLA && addr >= 0xB000u && addr < 0xC000u;
}

static uint16_t *ocp_reg(chip_t *c, unsigned addr)
{
  return &c->ocp[((c->ocp_base & 0xF000u) | (addr & 0x0FFFu)) / 2];
}

static bool fake_read(void *ctx, unsigned block, unsigned addr, uint32_t *value)
{
  chip_t *c = ctx;

  c->clock += 0;
  c->requests++;
  if (c->dead || (addr & 3u) != 0)
    return false;
  if (in_window(block, addr)) {
    uint16_t half[2];
    for (unsigned h = 0; h < 2; h++) {
      unsigned full = ((c->ocp_base & 0xF000u) | (addr & 0x0FFFu)) + h * 2;
      /* The SRAM's data port reads the SRAM at the address set. */
      half[h] = full == OCP_SRAM_DATA ? c->sram[c->ocp[OCP_SRAM_ADDR / 2]] : *ocp_reg(c, addr + h * 2);
    }
    *value = (uint32_t)half[1] << 16 | half[0];
    return true;
  }
  /* PLA_CR's reset finishes by the first read after it, clearing RE and TE. */
  if (block == RTL_BLOCK_PLA && addr == (PLA_CR & ~3u) && c->cr_reset_pending &&
      !c->cr_reset_stuck) {
    c->pla[PLA_CR / 4] &= ~((uint32_t)0xFFu << 24);
    c->cr_reset_pending = false;
  }
  *value = *word(c, block, addr);
  return true;
}

static void window_write(chip_t *c, unsigned addr, unsigned en, uint32_t value)
{
  for (unsigned half = 0; half < 2; half++) {
    unsigned bits = (en >> (half * 2)) & 3u;
    unsigned full = ((c->ocp_base & 0xF000u) | (addr & 0x0FFFu)) + half * 2;
    uint16_t v = (uint16_t)(value >> (half * 16));
    if (bits == 0)
      continue;
    if (bits != 3)
      c->bad_byte_en++;                   /* the PHY's registers are half-words */
    if (full == OCP_SRAM_DATA)
      c->sram[c->ocp[OCP_SRAM_ADDR / 2]] = v;
    else if (full == OCP_BASE_MII + RTL_MII_BMCR * 2)
      c->ocp[full / 2] = (uint16_t)(v & ~RTL_BMCR_RESET);   /* the reset is done at once */
    else
      c->ocp[full / 2] = v;
  }
}

static bool fake_write(void *ctx, unsigned block, unsigned addr, unsigned byte_en, uint32_t value)
{
  chip_t   *c = ctx;
  unsigned  en = byte_en & 0x0Fu;
  uint32_t *w, mask = 0;

  c->requests++;
  if (c->dead || (addr & 3u) != 0)
    return false;
  /* The enables are given twice, in both nibbles. */
  if ((byte_en >> 4) != en || en == 0)
    c->bad_byte_en++;
  if (in_window(block, addr)) {
    window_write(c, addr, en, value);
    return true;
  }
  for (unsigned b = 0; b < 4; b++)
    if ((en & (1u << b)) != 0)
      mask |= 0xFFu << (b * 8);
  w = word(c, block, addr);
  *w = (*w & ~mask) | (value & mask);
  if (block == RTL_BLOCK_PLA && addr == (PLA_OCP_GPHY_BASE & ~3u) && (mask & 0xFFFFu) != 0) {
    c->ocp_base = *w & 0xFFFFu;           /* PLA_OCP_GPHY_BASE is the low half */
    c->base_writes++;
  }
  if (block == RTL_BLOCK_PLA && addr == (PLA_CR & ~3u) && (mask & 0xFF000000u) != 0 &&
      ((value >> 24) & CR_RST) != 0)
    c->cr_reset_pending = true;
  return true;
}

static unsigned long fake_now(void *ctx)
{
  return ((chip_t *)ctx)->clock;
}

static void fake_pause(void *ctx, unsigned cs)
{
  ((chip_t *)ctx)->clock += cs;
}

static unsigned lines;
static bool     verbose;

static void fake_say(void *ctx, const char *line)
{
  (void)ctx;
  lines++;
  if (verbose)
    printf("  say: %s\n", line);
}

static uint8_t  pla8(unsigned addr)  { return (uint8_t)(chip.pla[addr / 4] >> ((addr & 3u) * 8)); }
static uint16_t pla16(unsigned addr) { return (uint16_t)(chip.pla[addr / 4] >> ((addr & 2u) * 8)); }
static uint16_t usb16(unsigned addr) { return (uint16_t)(chip.usb[addr / 4] >> ((addr & 2u) * 8)); }
static uint16_t mii(unsigned reg)    { return chip.ocp[(OCP_BASE_MII + reg * 2) / 2]; }

static void set_pla8(unsigned addr, uint8_t v)
{
  unsigned s = (addr & 3u) * 8;
  chip.pla[addr / 4] = (chip.pla[addr / 4] & ~(0xFFu << s)) | (uint32_t)v << s;
}

static void set_pla16(unsigned addr, uint16_t v)
{
  unsigned s = (addr & 2u) * 8;
  chip.pla[addr / 4] = (chip.pla[addr / 4] & ~(0xFFFFu << s)) | (uint32_t)v << s;
}

static void set_usb16(unsigned addr, uint16_t v)
{
  unsigned s = (addr & 2u) * 8;
  chip.usb[addr / 4] = (chip.usb[addr / 4] & ~(0xFFFFu << s)) | (uint32_t)v << s;
}

static const uint8_t factory_mac[6] = { 0x00, 0xE0, 0x4C, 0x68, 0x01, 0x23 };

/* A chip of the version given as U-Boot's driver leaves it. */
static void fake_reset(unsigned tcr, uint8_t phystatus)
{
  memset(&chip, 0, sizeof chip);
  chip.ocp_base = 0x2000u;                /* whatever U-Boot left */
  set_pla16(PLA_TCR1, (uint16_t)(tcr | 0x0003u));         /* low bits are not the version */
  set_pla16(PLA_BOOT_CTRL, AUTOLOAD_DONE);
  set_pla16(PLA_TCR0, TCR0_TX_EMPTY);
  set_pla8(PLA_PHYSTATUS, phystatus);
  /* U-Boot's stop: out-of-band, gated, nothing accepted.  PLA_OOB_CTRL is
   * the top byte of PLA_PHY_PWR's word, whose link list ready and FIFO
   * empty bits the waits read. */
  set_pla8(PLA_OOB_CTRL, NOW_IS_OOB | TXFIFO_EMPTY | LINK_LIST_READY);
  set_pla16(PLA_MISC_1, RXDY_GATED_EN);
  chip.pla[PLA_RCR / 4] = 0;
  set_pla16(PLA_SFF_STS_7, MCU_BORW_EN);
  set_pla8(PLA_CR, 0);
  set_usb16(USB_USB_CTRL, RX_AGG_DISABLE | RX_ZERO_EN);
  set_usb16(USB_BURST_SIZE, 0x0040u);
  /* The factory address in the backup; something else in PLA_IDR. */
  chip.pla[PLA_BACKUP / 4] = (uint32_t)factory_mac[3] << 24 | (uint32_t)factory_mac[2] << 16 |
                             (uint32_t)factory_mac[1] << 8 | factory_mac[0];
  chip.pla[PLA_BACKUP / 4 + 1] = (uint32_t)factory_mac[5] << 8 | factory_mac[4];
  chip.pla[PLA_IDR / 4] = 0x44332202u;
  chip.pla[PLA_IDR / 4 + 1] = 0x6655u;
  /* The PHY: LAN on, powered down by BMCR. */
  chip.ocp[OCP_PHY_STATUS / 2] = PHY_STAT_LAN_ON;
  chip.ocp[(OCP_BASE_MII + RTL_MII_BMCR * 2) / 2] = RTL_BMCR_PDOWN;
  chip.ocp[(OCP_BASE_MII + RTL_MII_ANAR * 2) / 2] = 0x0001u;
  chip.ocp[OCP_POWER_CFG / 2] = EN_ALDPS;
  chip.sram[SRAM_GREEN_CFG] = 0x0100u;
  chip.ocp[OCP_SAW_CNT / 2] = 0x0100u;
}

static rtl_io_t make_io(void)
{
  rtl_io_t io;

  memset(&io, 0, sizeof io);
  io.ctx = &chip;
  io.read = fake_read;
  io.write = fake_write;
  io.now_cs = fake_now;
  io.pause_cs = fake_pause;
  io.say = fake_say;
  return io;
}

/* --- the bring-up ------------------------------------------------------------ */

static void bringup(unsigned tcr, unsigned want_version, unsigned want_family, const char *name,
                    unsigned bus)
{
  rtl_io_t   io = make_io();
  rtl_chip_t c;
  rtl_link_t l;
  uint8_t    mac[6];
  const char *from = NULL;
  char       what[160];

  fake_reset(tcr, PHYSTATUS_LINK | PHYSTATUS_1000 | PHYSTATUS_FULL);
  lines = 0;
  rtl_begin(&io, 1000);
#define CHECK(cond, text) do { snprintf(what, sizeof what, "%s: %s", name, text); \
                               check(cond, what); } while (0)
  CHECK(rtl_identify(&io, &c), "the version reads");
  CHECK(c.version == want_version && c.family == want_family, "the version and family");
  CHECK(c.tcr == tcr, "the version's bits, without the low ones");
  CHECK(rtl_bringup(&io, &c, bus), "the bring-up succeeds");
  if (io.failed)
    printf("  (%s: %s)\n", name, io.why);
  CHECK(lines >= 3, "every step is said");
  CHECK(chip.bad_byte_en == 0, "every write's byte enables are right");
  CHECK((pla8(PLA_OOB_CTRL) & NOW_IS_OOB) == 0, "out of out-of-band (PLA_OOB_CTRL bit 7)");
  CHECK((pla16(PLA_SFF_STS_7) & MCU_BORW_EN) == 0, "MCU_BORW_EN clear");
  CHECK((pla8(PLA_CR) & (CR_RE | CR_TE | CR_RST)) == 0, "receive and transmit still off");
  CHECK((usb16(USB_USB_CTRL) & (RX_AGG_DISABLE | RX_ZERO_EN)) == 0, "receive aggregation on");
  CHECK(pla16(PLA_RMS) == RTL_RMS, "PLA_RMS");
  CHECK((pla16(PLA_TCR0) & TCR0_AUTO_FIFO) != 0, "PLA_TCR0 auto FIFO");
  CHECK((mii(RTL_MII_BMCR) & RTL_BMCR_PDOWN) == 0, "the PHY powered up");
  CHECK((mii(RTL_MII_BMCR) & (RTL_BMCR_ANENABLE | RTL_BMCR_ANRESTART)) ==
            (RTL_BMCR_ANENABLE | RTL_BMCR_ANRESTART), "autonegotiation started");
  CHECK((mii(RTL_MII_ANAR) & 0x0DE0u) == 0x0DE0u, "10/100 both duplexes and pause advertised");
  if (c.gmii)
    CHECK((mii(RTL_MII_CTRL1000) & (RTL_GBCR_1000_FD | RTL_GBCR_1000_HD)) ==
              (RTL_GBCR_1000_FD | RTL_GBCR_1000_HD), "1000 advertised");
  if (c.family != RTL_FAMILY_8152)
    CHECK((chip.ocp[OCP_POWER_CFG / 2] & EN_ALDPS) == 0, "ALDPS off");
  if (c.family == RTL_FAMILY_8153A) {
    CHECK(chip.sram[SRAM_IMPEDANCE] == 0x0B13u && chip.sram[SRAM_LPF_CFG] == 0xF70Fu,
          "the RTL8153A's SRAM settings");
    CHECK(pla8(PLA_MTPS) == MTPS_JUMBO, "PLA_MTPS");
  }
  if (c.family == RTL_FAMILY_8153B)
    CHECK((chip.sram[SRAM_GREEN_CFG] & R_TUNE_EN) != 0 && chip.sram[SRAM_IMPEDANCE] == 0,
          "the RTL8153B's own PHY settings, not the RTL8153A's");
  CHECK(chip.base_writes > 0 && chip.base_writes < 40, "the OCP window's base is cached");

  CHECK(rtl_read_mac(&io, &c, mac, &from), "the MAC address reads");
  if (c.version == RTL_VER_01)
    CHECK(mac[0] == 0x02 && mac[5] == 0x66, "version 1: from PLA_IDR");
  else
    CHECK(memcmp(mac, factory_mac, 6) == 0, "the factory's, from PLA_BACKUP");
  CHECK(rtl_set_mac(&io, mac), "the MAC address writes");
  CHECK(chip.pla[PLA_IDR / 4] == ((uint32_t)mac[3] << 24 | (uint32_t)mac[2] << 16 |
                                   (uint32_t)mac[1] << 8 | mac[0]) &&
            (chip.pla[PLA_IDR / 4 + 1] & 0xFFFFu) == ((uint32_t)mac[5] << 8 | mac[4]),
        "PLA_IDR holds it");
  CHECK(pla8(PLA_CRWECR) == CRWECR_NORMAL, "PLA_CRWECR back to normal");

  CHECK(rtl_link_read(&io, &l) && l.up && l.mbps == 1000 && l.full_duplex, "the link read");
  CHECK(rtl_enable(&io, &c, bus, 16384), "receive and transmit go on");
  CHECK((pla8(PLA_CR) & (CR_RE | CR_TE)) == (CR_RE | CR_TE), "PLA_CR RE and TE set");
  CHECK((pla16(PLA_MISC_1) & RXDY_GATED_EN) == 0, "the receive gate open");
  CHECK((chip.pla[PLA_RCR / 4] & RCR_ACPT_ALL) == (RCR_APM | RCR_AM | RCR_AB),
        "PLA_RCR: own, multicast, broadcast, not promiscuous");
  CHECK(chip.pla[PLA_MAR / 4] == 0xFFFFFFFFu && chip.pla[PLA_MAR / 4 + 1] == 0xFFFFFFFFu,
        "every multicast");
  CHECK((pla16(PLA_FMC) & FMC_FCR_MCU_EN) != 0, "the packet filter's MCU on");
  if (c.family == RTL_FAMILY_8153A)
    CHECK(usb16(USB_RX_EARLY_SIZE) == (16384u - 1554u) / 4u &&
              usb16(USB_RX_EARLY_TIMEOUT) == (bus == RTL_BUS_SUPER ? COALESCE_SUPER :
                                              COALESCE_HIGH) / 8u,
          "the RTL8153A's early size and timer");
  if (c.family == RTL_FAMILY_8153B)
    CHECK(usb16(USB_RX_EARLY_SIZE) == (16384u - 1554u) / 8u &&
              usb16(USB_RX_EARLY_TIMEOUT) == RX_EARLY_TIMEOUT_8153B / 8u,
          "the RTL8153B's early size and timer");

  CHECK(rtl_disable(&io, &c), "receive and transmit go off");
  CHECK((pla8(PLA_CR) & (CR_RE | CR_TE)) == 0 && (pla16(PLA_MISC_1) & RXDY_GATED_EN) != 0 &&
            (chip.pla[PLA_RCR / 4] & RCR_ACPT_ALL) == 0, "off: reset, gated, nothing accepted");
  CHECK(rtl_enable(&io, &c, bus, 16384) && (pla8(PLA_CR) & (CR_RE | CR_TE)) == (CR_RE | CR_TE),
        "and on again");
  CHECK(chip.bad_byte_en == 0, "every write's byte enables are right, to the end");
#undef CHECK
}

static void limits(void)
{
  rtl_io_t   io = make_io();
  rtl_chip_t c;

  /* A dead chip: the first request fails, and so does everything after. */
  fake_reset(0x5C20u, 0);
  chip.dead = true;
  rtl_begin(&io, 1000);
  check(!rtl_identify(&io, &c) && io.failed, "a dead chip fails at once");
  check(!rtl_bringup(&io, &c, RTL_BUS_HIGH) && io.accesses == 1, "and is asked nothing more");
  check(strstr(io.why, "E610") != NULL || strstr(io.why, "E612") != NULL, "the why names TCR");

  /* PLA_CR's reset never finishes: the bring-up ends, within its limit. */
  io = make_io();
  fake_reset(0x5C20u, 0);
  chip.cr_reset_stuck = true;
  rtl_begin(&io, 1000);
  check(rtl_identify(&io, &c), "stuck reset: identified");
  check(!rtl_bringup(&io, &c, RTL_BUS_HIGH), "stuck reset: the bring-up fails");
  check(strstr(io.why, "PLA_CR") != NULL, "stuck reset: the why says PLA_CR");
  check(chip.clock < 1000, "stuck reset: within the job's limit");

  /* An unknown version is refused, not driven. */
  io = make_io();
  fake_reset(0x7420u, 0);                 /* an RTL8156B */
  rtl_begin(&io, 1000);
  check(rtl_identify(&io, &c) && c.version == RTL_VER_UNKNOWN, "an RTL8156 is not known");
  check(!rtl_bringup(&io, &c, RTL_BUS_HIGH), "and is not brought up");

  /* No autoload and the PHY never ready: said, and carried on with. */
  io = make_io();
  fake_reset(0x5C20u, 0);
  set_pla16(PLA_BOOT_CTRL, 0);
  chip.ocp[OCP_PHY_STATUS / 2] = 1;
  rtl_begin(&io, 2000);
  check(rtl_identify(&io, &c) && rtl_bringup(&io, &c, RTL_BUS_HIGH),
        "no autoload, PHY not ready: carried on");
  check(chip.clock >= 600, "having waited for both");
}

/* --- the link and the frames -------------------------------------------------- */

static void link(void)
{
  rtl_link_t l;
  const uint8_t up[2] = { 0x04, 0x00 }, vendor[2] = { 0x20, 0x10 };

  rtl_link_decode(PHYSTATUS_LINK | PHYSTATUS_1000 | PHYSTATUS_FULL, &l);
  check(l.up && l.mbps == 1000 && l.full_duplex, "&13: 1000 full");
  rtl_link_decode(PHYSTATUS_LINK | PHYSTATUS_100 | PHYSTATUS_FULL, &l);
  check(l.up && l.mbps == 100 && l.full_duplex, "&0B: 100 full");
  rtl_link_decode(PHYSTATUS_LINK | PHYSTATUS_10, &l);
  check(l.up && l.mbps == 10 && !l.full_duplex, "&06: 10 half");
  rtl_link_decode(0, &l);
  check(!l.up, "&00: down");
  check(rtl_intr_link(up, 2), "interrupt report with the link bit");
  check(!rtl_intr_link(vendor, 2), "\"20 10\" has no link bit");
  check(!rtl_intr_link(up, 1), "a report too short says nothing");
}

static void put32(uint8_t *b, uint32_t v)
{
  b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24);
}

static size_t add_frame(uint8_t *buf, size_t at, size_t length, uint8_t fill)
{
  memset(buf + at, 0, RTL_RX_DESC);
  put32(buf + at, (uint32_t)(length + RTL_FCS) | 0x00010000u);   /* a bit above the length */
  memset(buf + at + RTL_RX_DESC, fill, length);
  memset(buf + at + RTL_RX_DESC + length, 0xEE, RTL_FCS);
  at += RTL_RX_DESC + length + RTL_FCS;
  return (at + 7) & ~(size_t)7;
}

static void frames(void)
{
  static uint8_t buf[16384], out[2048];
  static const size_t lengths[] = { 60, 1514, 98, 342 };
  size_t   at = 0, end = 0, n = 0, put;
  rtl_rx_t f;
  int      got;
  bool     ok = true;
  uint8_t  frame[1600];

  for (size_t i = 0; i < 4; i++)
    end = add_frame(buf, end, lengths[i], (uint8_t)(0x10 + i));
  while ((got = rtl_rx_next(buf, end, &at, &f)) > 0) {
    ok = ok && n < 4 && f.length == lengths[n] && f.frame[0] == 0x10 + n &&
         f.frame[f.length - 1] == 0x10 + n && ((size_t)(f.frame - buf) - RTL_RX_DESC) % 8 == 0;
    n++;
  }
  check(ok && n == 4 && got == 0, "four frames from one transfer, each 8-byte aligned");

  /* The transfer ends partway through a frame: the three whole ones, then -1. */
  at = 0; n = 0;
  while ((got = rtl_rx_next(buf, end - 100, &at, &f)) > 0)
    n++;
  check(n == 3 && got == -1, "a cut-off frame is thrown away");

  /* A length below 60 ends the transfer. */
  memset(buf, 0, sizeof buf);
  end = add_frame(buf, 0, 98, 0x21);
  put32(buf + end, 20);
  at = 0; n = 0;
  while ((got = rtl_rx_next(buf, end + RTL_RX_DESC + 20, &at, &f)) > 0)
    n++;
  check(n == 1 && got == -1, "a descriptor with a length below 60 ends it");
  at = 0;
  check(rtl_rx_next(buf, 10, &at, &f) == 0, "less than a descriptor is the end");

  /* Transmit. */
  for (size_t i = 0; i < sizeof frame; i++)
    frame[i] = (uint8_t)i;
  put = rtl_tx_put(out, sizeof out, frame, 1514);
  check(put == 1514 + RTL_TX_DESC, "transmit: descriptor and frame");
  check(out[0] == (1514 & 0xFF) && out[1] == (1514 >> 8) && out[2] == 0 && out[3] == 0xC0,
        "transmit: opts1 is the length with first and last segment");
  check(out[4] == 0 && out[5] == 0 && out[6] == 0 && out[7] == 0, "transmit: opts2 0");
  check(memcmp(out + RTL_TX_DESC, frame, 1514) == 0, "transmit: the frame follows");
  check(rtl_tx_put(out, sizeof out, frame, 0) == 0, "transmit: an empty frame is refused");
  check(rtl_tx_put(out, sizeof out, frame, RTL_TX_MAX + 1) == 0, "transmit: too long refused");
  check(rtl_tx_put(out, 100, frame, 200) == 0, "transmit: no room refused");
}

int main(int argc, char **argv)
{
  verbose = argc > 1 && strcmp(argv[1], "-v") == 0;
  bringup(0x5C20u, RTL_VER_05, RTL_FAMILY_8153A, "RTL8153 v5, high speed", RTL_BUS_HIGH);
  bringup(0x5C10u, RTL_VER_04, RTL_FAMILY_8153A, "RTL8153 v4, super speed", RTL_BUS_SUPER);
  bringup(0x5C00u, RTL_VER_03, RTL_FAMILY_8153A, "RTL8153 v3", RTL_BUS_HIGH);
  bringup(0x5C30u, RTL_VER_06, RTL_FAMILY_8153A, "RTL8153 v6", RTL_BUS_SUPER);
  bringup(0x6010u, RTL_VER_09, RTL_FAMILY_8153B, "RTL8153B v9", RTL_BUS_SUPER);
  bringup(0x6000u, RTL_VER_08, RTL_FAMILY_8153B, "RTL8153B v8", RTL_BUS_HIGH);
  bringup(0x4C10u, RTL_VER_02, RTL_FAMILY_8152, "RTL8152 v2", RTL_BUS_HIGH);
  bringup(0x4C00u, RTL_VER_01, RTL_FAMILY_8152, "RTL8152 v1", RTL_BUS_FULL);
  bringup(0x4800u, RTL_VER_07, RTL_FAMILY_8152, "RTL8152B v7", RTL_BUS_HIGH);
  limits();
  link();
  frames();
  printf("r8152test: %u checks, %u failed\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
