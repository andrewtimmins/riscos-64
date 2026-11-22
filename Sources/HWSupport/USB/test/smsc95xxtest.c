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

/* The host test of c.smsc95xx: the LAN9514's bring-up against a fake
 * chip (registers, self-clearing resets, the MII and its PHY, an EEPROM
 * or none), the time limits against a fake clock (a reset that never
 * finishes, a dead transport, a slow one), the link and the medium, and
 * the TX and RX framing with crafted buffers.  Nobody here has a Pi 3B,
 * so this is the most of the driver that can be run. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "smsc95xx.h"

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
  uint32_t      reg[0x200 / 4];
  uint16_t      phy[32];
  uint8_t       eeprom[16];
  bool          has_eeprom;
  int           lrst_reads, phyrst_reads, bmcr_reads;  /* reads until a reset clears; -1 never */
  bool          mii_stuck;
  bool          dead;                    /* every request fails */
  int           fail_after;              /* requests that work before all fail; -1 never */
  unsigned long clock;                   /* centiseconds */
  unsigned      cost_cs;                 /* each request's time */
  unsigned      writes[256], nwrites;    /* the registers written, in order */
  unsigned      requests;
} chip_t;

static bool request_ok(chip_t *c)
{
  c->clock += c->cost_cs;
  c->requests++;
  if (c->dead)
    return false;
  if (c->fail_after >= 0 && (int)c->requests > c->fail_after)
    return false;
  return true;
}

static bool fake_read(void *ctx, unsigned reg, uint32_t *v)
{
  chip_t *c = ctx;

  if (!request_ok(c))
    return false;
  if (reg == SMSC_HW_CFG && (c->reg[reg / 4] & SMSC_HW_CFG_LRST) != 0 && c->lrst_reads >= 0 &&
      c->lrst_reads-- == 0)
    c->reg[reg / 4] &= ~SMSC_HW_CFG_LRST;
  if (reg == SMSC_PM_CTRL && (c->reg[reg / 4] & SMSC_PM_CTRL_PHY_RST) != 0 &&
      c->phyrst_reads >= 0 && c->phyrst_reads-- == 0)
    c->reg[reg / 4] &= ~SMSC_PM_CTRL_PHY_RST;
  *v = c->reg[reg / 4];
  return true;
}

static bool fake_write(void *ctx, unsigned reg, uint32_t v)
{
  chip_t *c = ctx;

  if (!request_ok(c))
    return false;
  if (c->nwrites < 256)
    c->writes[c->nwrites++] = reg;
  if (reg == SMSC_MII_ADDR) {
    unsigned phy = v >> 11 & 31u, r = v >> 6 & 31u;
    c->reg[reg / 4] = v;
    if (c->mii_stuck)
      return true;                        /* BUSY stays set */
    if (phy == SMSC_PHY_INTERNAL) {
      if ((v & SMSC_MII_WRITE) != 0) {
        uint16_t d = (uint16_t)c->reg[SMSC_MII_DATA / 4];
        if (r == SMSC_MII_BMCR)
          d &= (uint16_t)~SMSC_BMCR_ANRESTART;
        c->phy[r] = d;
      } else {
        if (r == SMSC_MII_BMCR && (c->phy[r] & SMSC_BMCR_RESET) != 0 && c->bmcr_reads >= 0 &&
            c->bmcr_reads-- == 0)
          c->phy[r] &= (uint16_t)~SMSC_BMCR_RESET;
        c->reg[SMSC_MII_DATA / 4] = c->phy[r];
      }
    } else
      c->reg[SMSC_MII_DATA / 4] = 0xFFFF;
    c->reg[reg / 4] &= ~SMSC_MII_BUSY;
    return true;
  }
  if (reg == SMSC_E2P_CMD) {
    if (!c->has_eeprom)
      c->reg[reg / 4] = SMSC_E2P_CMD_TO;  /* the time-out bit, not busy */
    else {
      c->reg[SMSC_E2P_DATA / 4] = c->eeprom[(v & 0x1FFu) % sizeof c->eeprom];
      c->reg[reg / 4] = SMSC_E2P_CMD_DL;
    }
    return true;
  }
  if (reg == SMSC_INT_STS) {
    c->reg[reg / 4] &= ~v;                /* write one to clear */
    return true;
  }
  c->reg[reg / 4] = v;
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

static void chip_init(chip_t *c, smsc_io_t *io)
{
  memset(c, 0, sizeof *c);
  c->reg[SMSC_ID_REV / 4] = 0xEC000002u;
  c->reg[SMSC_LED_GPIO_CFG / 4] = 0x02220000u;
  c->reg[SMSC_MAC_CR / 4] = SMSC_MAC_CR_PRMS | SMSC_MAC_CR_HPFILT;
  c->lrst_reads = 2;
  c->phyrst_reads = 3;
  c->bmcr_reads = 2;
  c->fail_after = -1;
  c->phy[SMSC_MII_BMCR] = 0x3000;
  c->phy[SMSC_MII_BMSR] = 0x7809;
  c->phy[SMSC_MII_PHYID1] = 0x0007;
  c->phy[SMSC_MII_SCSI] = 0xE000;
  memset(io, 0, sizeof *io);
  io->ctx = c;
  io->read = fake_read;
  io->write = fake_write;
  io->now_cs = fake_now;
  io->pause_cs = fake_pause;
}

/* --- the bring-up ----------------------------------------------------------- */

static void test_bringup(bool high_speed)
{
  chip_t   c;
  smsc_io_t io;
  uint32_t id;
  bool     external = true;
  uint8_t  mac[6] = { 0xB8, 0x27, 0xEB, 0x12, 0x34, 0x56 }, back[6];

  chip_init(&c, &io);
  smsc_begin(&io, 1000);
  check(smsc_reset(&io, &id) && id == 0xEC00u, "the reset finishes and gives the chip's ID &EC00");
  check((c.reg[SMSC_HW_CFG / 4] & SMSC_HW_CFG_LRST) == 0, "LRST is clear after the reset");
  check((c.reg[SMSC_PM_CTRL / 4] & SMSC_PM_CTRL_PHY_RST) == 0, "PHY_RST is clear after it");
  check(!smsc_eeprom_mac(&io, back) && !io.failed,
        "no EEPROM (its time-out bit) is no address, and not a failure");
  check(smsc_set_mac(&io, mac), "the MAC address is set");
  check(c.reg[SMSC_ADDRL / 4] == 0x12EB27B8u && c.reg[SMSC_ADDRH / 4] == 0x5634u,
        "ADDRL holds bytes 0-3 and ADDRH bytes 4-5, low byte first");
  check(smsc_chip_mac(&io, back) && memcmp(back, mac, 6) == 0, "the chip gives the address back");
  c.nwrites = 0;
  check(smsc_start(&io, high_speed, &external) && !external, "the start works, internal PHY");
  check((c.reg[SMSC_HW_CFG / 4] & (SMSC_HW_CFG_BIR | SMSC_HW_CFG_MEF | SMSC_HW_CFG_BCE)) ==
            (SMSC_HW_CFG_BIR | SMSC_HW_CFG_MEF | SMSC_HW_CFG_BCE),
        "HW_CFG has BIR, MEF and BCE");
  check(c.reg[SMSC_BURST_CAP / 4] == (high_speed ? 24u : 192u),
        high_speed ? "burst cap 24 (of 512) at high speed" : "burst cap 192 (of 64) at full speed");
  check(c.reg[SMSC_BULK_IN_DLY / 4] == 0x800u, "bulk-in delay &800");
  check(c.reg[SMSC_TX_CFG / 4] == SMSC_TX_CFG_ON, "TX_CFG is on");
  check((c.reg[SMSC_MAC_CR / 4] & (SMSC_MAC_CR_TXEN | SMSC_MAC_CR_RXEN | SMSC_MAC_CR_MCPAS)) ==
            (SMSC_MAC_CR_TXEN | SMSC_MAC_CR_RXEN | SMSC_MAC_CR_MCPAS) &&
            (c.reg[SMSC_MAC_CR / 4] & (SMSC_MAC_CR_PRMS | SMSC_MAC_CR_HPFILT)) == 0,
        "MAC_CR: TX, RX and all multicast on; promiscuous and hash filter off");
  check(c.reg[SMSC_LED_GPIO_CFG / 4] == 0x01110000u, "the LEDs show speed, link and activity");
  {
    static const unsigned order[] = { SMSC_HW_CFG, SMSC_HW_CFG, SMSC_BURST_CAP, SMSC_BULK_IN_DLY,
                                      SMSC_INT_STS, SMSC_MAC_CR, SMSC_TX_CFG, SMSC_VLAN1,
                                      SMSC_MAC_CR, SMSC_LED_GPIO_CFG, SMSC_HASHH, SMSC_HASHL,
                                      SMSC_MAC_CR };
    bool same = c.nwrites == sizeof order / sizeof order[0];
    for (unsigned i = 0; same && i < c.nwrites; i++)
      same = c.writes[i] == order[i];
    check(same, "the start writes its registers in EtherUSB's order (TX before RX)");
  }
  check(smsc_phy_start(&io), "the PHY starts");
  check(c.phy[SMSC_MII_ANAR] == SMSC_ANAR_ALL, "ANAR advertises 10/100 full and half, pause");
  check((c.phy[SMSC_MII_SCSI] & 0xE000u) == 0, "Auto-MDIX is left on (register 27 bits 15:13)");
  check((c.phy[SMSC_MII_BMCR] & SMSC_BMCR_ANENABLE) != 0 &&
            (c.phy[SMSC_MII_BMCR] & SMSC_BMCR_RESET) == 0,
        "BMCR: autonegotiation on, the reset finished");
  check(!io.failed && c.clock < 100, "the whole bring-up is quick on a chip that answers");
}

static void test_limits(void)
{
  chip_t    c;
  smsc_io_t io;
  uint32_t  id, v;
  uint16_t  p;
  unsigned  before;

  /* A lite reset that never finishes: given up after a second. */
  chip_init(&c, &io);
  c.lrst_reads = -1;
  smsc_begin(&io, 1000);
  check(!smsc_reset(&io, &id) && io.failed, "a reset that never finishes fails");
  check(c.clock >= 100 && c.clock <= 105, "and is given up after a second, not later");
  check(strstr(io.why, "reset") != NULL, "and says it was the reset");
  before = c.requests;
  check(!smsc_write(&io, SMSC_MAC_CR, 0) && c.requests == before,
        "after a failure nothing more is asked of the chip");

  /* The PHY's reset that never finishes. */
  chip_init(&c, &io);
  c.phyrst_reads = -1;
  smsc_begin(&io, 1000);
  check(!smsc_reset(&io, &id) && strstr(io.why, "PHY") != NULL, "a PHY reset that never ends fails");

  /* A dead device: one request, then nothing. */
  chip_init(&c, &io);
  c.dead = true;
  smsc_begin(&io, 1000);
  check(!smsc_reset(&io, &id) && c.requests == 1, "a dead device costs one request");
  check(strstr(io.why, "&014") != NULL, "and the line names HW_CFG");

  /* A device that dies part-way through the start. */
  chip_init(&c, &io);
  smsc_begin(&io, 1000);
  {
    bool ext;
    check(smsc_reset(&io, &id), "the reset before a death works");
    c.fail_after = (int)c.requests + 5;
    check(!smsc_start(&io, true, &ext) && c.requests == (unsigned)c.fail_after + 1,
          "a device that dies in the start is left at the first failure");
  }

  /* A slow device: the deadline stops the job. */
  chip_init(&c, &io);
  c.cost_cs = 30;
  smsc_begin(&io, 100);
  for (int i = 0; i < 100 && smsc_read(&io, SMSC_ID_REV, &v); i++)
    ;
  check(io.failed && c.clock <= 130, "the job's deadline stops a slow device");

  /* An MII that stays busy: 10 cs. */
  chip_init(&c, &io);
  c.mii_stuck = true;
  c.reg[SMSC_MII_ADDR / 4] = SMSC_MII_BUSY;
  smsc_begin(&io, 1000);
  {
    unsigned long t = c.clock;
    check(!smsc_phy_read(&io, SMSC_MII_BMSR, &p) && c.clock - t <= 12,
          "an MII that stays busy is given up in 10 cs");
  }

  /* A PHY whose own reset never ends. */
  chip_init(&c, &io);
  c.bmcr_reads = -1;
  smsc_begin(&io, 1000);
  check(!smsc_phy_start(&io) && c.clock < 60, "a PHY reset that never ends is given up");
}

static void test_eeprom(void)
{
  chip_t    c;
  smsc_io_t io;
  uint8_t   mac[6];
  static const uint8_t want[6] = { 0x00, 0x80, 0x0F, 0x95, 0x14, 0x01 };

  chip_init(&c, &io);
  c.has_eeprom = true;
  c.eeprom[0] = 0xA5;
  memcpy(c.eeprom + 1, want, 6);
  smsc_begin(&io, 1000);
  check(smsc_eeprom_mac(&io, mac) && memcmp(mac, want, 6) == 0, "an EEPROM's address is read");
  c.eeprom[0] = 0xFF;
  check(!smsc_eeprom_mac(&io, mac) && !io.failed, "an EEPROM without &A5 is not used");
  check(!smsc_mac_valid((const uint8_t[6]){ 0 }), "all zeros is not an address");
  check(!smsc_mac_valid((const uint8_t[6]){ 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF }),
        "all ones is not an address");
  check(!smsc_mac_valid((const uint8_t[6]){ 0x01, 0, 0, 0, 0, 1 }), "a multicast is not either");
  check(smsc_mac_valid(want), "an ordinary one is");
}

/* --- the link and the medium ------------------------------------------------ */

static void test_link(void)
{
  chip_t      c;
  smsc_io_t   io;
  smsc_link_t l;

  chip_init(&c, &io);
  smsc_begin(&io, 100);
  check(smsc_link_read(&io, &l) && !l.up, "no link bit, no link");

  c.phy[SMSC_MII_BMSR] |= SMSC_BMSR_LINK;
  c.phy[SMSC_MII_ANAR] = SMSC_ANAR_ALL;
  c.phy[SMSC_MII_ANLPAR] = 0x45E1;        /* 10/100 both, pause, ack */
  check(smsc_link_read(&io, &l) && l.up && l.mbps == 100 && l.full_duplex && l.rx_pause &&
            l.tx_pause, "100 full with pause both ways");
  check(smsc_update_medium(&io, &l), "the medium is set");
  check((c.reg[SMSC_MAC_CR / 4] & SMSC_MAC_CR_FDPX) != 0, "MAC_CR full duplex");
  check(c.reg[SMSC_FLOW / 4] == (0xC8u << 16 | 0x2u), "FLOW: pause time &C8, pause obeyed");
  check(c.reg[SMSC_AFC_CFG / 4] == (0xF8u << 16 | 0x30u << 8 | 0x40u | 0x1u),
        "AFC_CFG: thresholds &F8 and &30, pause sent, 50 us");

  c.phy[SMSC_MII_ANLPAR] = 0x0021;        /* 10 half only */
  check(smsc_link_read(&io, &l) && l.mbps == 10 && !l.full_duplex && !l.rx_pause,
        "a 10 half partner gives 10 half");
  check(smsc_update_medium(&io, &l) && (c.reg[SMSC_MAC_CR / 4] & SMSC_MAC_CR_FDPX) == 0 &&
            (c.reg[SMSC_FLOW / 4] & 2u) != 0 && (c.reg[SMSC_AFC_CFG / 4] & 0xFFu) == 0xD1u,
        "half duplex: back pressure, 500 us");

  c.phy[SMSC_MII_ANLPAR] = SMSC_ANAR_TX_FD; /* asymmetric: neither side pauses */
  check(smsc_link_read(&io, &l) && l.full_duplex && !l.rx_pause && !l.tx_pause,
        "no pause from a partner that offers none");

  c.phy[SMSC_MII_ANLPAR] = 0;             /* parallel detection */
  c.phy[SMSC_MII_PSCS] = 6u << 2;
  check(smsc_link_read(&io, &l) && l.up && l.mbps == 100 && l.full_duplex,
        "a partner without autonegotiation: register 31's 100 full");
  c.phy[SMSC_MII_PSCS] = 0;
  check(smsc_link_read(&io, &l) && l.up && l.mbps == 0 && !l.full_duplex,
        "nothing known: up, half duplex, speed not known");

  c.dead = true;
  smsc_begin(&io, 100);
  check(!smsc_link_read(&io, &l) && !l.up, "a PHY that does not answer is no link");
}

/* --- frames ----------------------------------------------------------------- */

static uint32_t get32(const uint8_t *b)
{
  return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static void test_tx(void)
{
  uint8_t frame[1600], out[2000];
  size_t  n;

  for (unsigned i = 0; i < sizeof frame; i++)
    frame[i] = (uint8_t)(i + 1);
  memset(out, 0xEE, sizeof out);
  n = smsc_tx_put(out, sizeof out, frame, 60);
  check(n == 68, "a 60-byte frame takes 68 bytes");
  check(get32(out) == (0x3000u | 60u) && get32(out + 4) == 60u,
        "TX_CMD_A is first and last segment with the length, TX_CMD_B the length");
  check(memcmp(out + 8, frame, 60) == 0, "the frame follows the two words");

  memset(out, 0xEE, sizeof out);
  n = smsc_tx_put(out, sizeof out, frame, 61);
  check(n == 72 && out[69] == 0 && out[70] == 0 && out[71] == 0 && out[72] == 0xEE,
        "a 61-byte frame is padded with zeros to a word, and no further");
  n = smsc_tx_put(out, sizeof out, frame, 1514);
  check(n == 1524 && get32(out) == (0x3000u | 1514u), "the longest frame, 1514 bytes, fits");
  check(smsc_tx_put(out, sizeof out, frame, 1515) == 0, "a longer one is refused");
  check(smsc_tx_put(out, sizeof out, frame, 0) == 0, "an empty one is refused");
  check(smsc_tx_put(out, 67, frame, 60) == 0, "no room, nothing written");
  /* Two frames back to back, as the ring puts them. */
  n = smsc_tx_put(out, sizeof out, frame, 61);
  n += smsc_tx_put(out + n, sizeof out - n, frame, 100);
  check(n == 72 + 108 && get32(out + 72) == (0x3000u | 100u), "a second frame starts on a word");
}

static size_t put_rx(uint8_t *b, size_t at, uint32_t flags, size_t size, uint8_t fill)
{
  uint32_t s = flags | (uint32_t)size << 16;

  b[at] = (uint8_t)s; b[at + 1] = (uint8_t)(s >> 8);
  b[at + 2] = (uint8_t)(s >> 16); b[at + 3] = (uint8_t)(s >> 24);
  memset(b + at + 4, fill, size);
  return (at + 4 + size + 3) & ~(size_t)3;
}

static void test_rx(void)
{
  uint8_t   b[4096];
  size_t    at = 0, len;
  smsc_rx_t f;

  memset(b, 0, sizeof b);
  len = put_rx(b, 0, 0, 64, 0x11);        /* 60 and the FCS */
  check(len == 68, "a 64-byte frame and its status take 68 bytes");
  len = put_rx(b, len, 0, 65, 0x22);      /* padded to 72 */
  check(len == 140, "a 65-byte one after it ends padded at 140");
  len = put_rx(b, len, SMSC_RX_STS_ES, 64, 0x33);
  len = put_rx(b, len, SMSC_RX_STS_FF, 64, 0x44);
  len = put_rx(b, len, 0, 1518, 0x55);

  check(smsc_rx_next(b, len, &at, &f) == 1 && f.length == 60 && f.frame == b + 4 &&
            f.frame[0] == 0x11 && !f.error && !f.filtered,
        "the first frame, its FCS taken off");
  check(smsc_rx_next(b, len, &at, &f) == 1 && f.length == 61 && f.frame == b + 72 &&
            f.frame[60] == 0x22 && at == 140, "the second, after the padding");
  check(smsc_rx_next(b, len, &at, &f) == 1 && f.error, "the error summary bit is an error");
  check(smsc_rx_next(b, len, &at, &f) == 1 && f.filtered && !f.error,
        "the filter-fail bit is not for us, and not an error");
  check(smsc_rx_next(b, len, &at, &f) == 1 && f.length == 1514 && !f.error,
        "the longest frame, 1518 with its FCS");
  check(smsc_rx_next(b, len, &at, &f) == 0, "then the end");

  /* A length that runs past the end of the transfer. */
  at = 0;
  len = put_rx(b, 0, 0, 200, 0x66);
  check(smsc_rx_next(b, 100, &at, &f) == -1 && at == 100, "a frame cut short is thrown away");
  /* A length of zero. */
  at = 0;
  memset(b, 0, 8);
  check(smsc_rx_next(b, 8, &at, &f) == -1, "a length of zero ends the transfer");
  /* Too short and too long to be frames. */
  at = 0;
  len = put_rx(b, 0, 0, 10, 0x77);
  check(smsc_rx_next(b, len, &at, &f) == 1 && f.error, "a frame shorter than a header is an error");
  at = 0;
  len = put_rx(b, 0, 0, 2000, 0x77);
  check(smsc_rx_next(b, len, &at, &f) == 1 && f.error, "a frame longer than 1518 is an error");
  /* A tail of fewer than four bytes. */
  at = 0;
  check(smsc_rx_next(b, 3, &at, &f) == 0, "fewer than four bytes is the end");
  /* Empty. */
  at = 0;
  check(smsc_rx_next(b, 0, &at, &f) == 0, "an empty transfer has nothing");
}

int main(void)
{
  test_bringup(true);
  test_bringup(false);
  test_limits();
  test_eeprom();
  test_link();
  test_tx();
  test_rx();
  printf("smsc95xx: %u checks, %u failed\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
