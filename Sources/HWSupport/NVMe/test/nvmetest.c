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

/* nvmetest: c.nvme against a simulated NVMe controller.  Physical
 * addresses are the host's pointers; the controller acts on each
 * submission doorbell at once, as the specification lets it. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nvme.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define SECTORS 4096u

typedef struct {
  uint32_t reg[0x1100 / 4];
  uint64_t asq, acq, sq[2], cq[2];
  unsigned qsize[2], sq_head[2], cq_tail[2];
  bool     phase[2];
  bool     io_made;
  uint8_t  disc[SECTORS * 512];
  bool     trimmed[SECTORS];
  /* behaviour */
  unsigned lbads, mdts, dstrd;
  bool     vwc, dsm, ignore_io, fatal, fail_next_write, gone;
  unsigned drop_next;                  /* commands ignored, then answered again */
  unsigned lose_doorbell;              /* SQ doorbell writes lost on the link */
  bool     stuck_rdy;                  /* CC.EN cleared leaves RDY set (until a power cycle) */
  unsigned lines;                      /* log lines the driver said */
  unsigned flushes, dsm_ranges, reads, writes, max_prp_pages;
  /* Held I/O: commands kept, finished in reverse when let go. */
  bool     hold;
  const uint32_t *held[16];
  unsigned nheld;
  unsigned self_test_code;
  uint64_t now;
} sim_t;

static sim_t *sim;

static void *ptr(uint64_t phys) { return (void *)(uintptr_t)phys; }

static void complete(unsigned q, uint16_t cid, uint32_t status, uint32_t result)
{
  uint32_t *e = (uint32_t *)ptr(sim->cq[q]) + 4u * sim->cq_tail[q];
  e[0] = result;
  e[2] = (uint32_t)sim->sq_head[q] | (q << 16);
  e[3] = cid | ((sim->phase[q] ? 1u : 0u) << 16) | (status << 17);
  if (++sim->cq_tail[q] == sim->qsize[q]) {
    sim->cq_tail[q] = 0;
    sim->phase[q] = !sim->phase[q];
  }
}

/* Gathers the PRPs of a transfer into a flat list of page pointers. */
static unsigned prps(const uint32_t *c, unsigned bytes, uint8_t **pages)
{
  uint64_t p1 = c[6] | ((uint64_t)c[7] << 32), p2 = c[8] | ((uint64_t)c[9] << 32);
  unsigned n = (unsigned)(((p1 & 4095u) + bytes + 4095u) / 4096u);

  pages[0] = ptr(p1);
  if (n == 2)
    pages[1] = ptr(p2);
  else if (n > 2)
    for (unsigned i = 1; i < n; i++)
      pages[i] = ptr(((uint64_t *)ptr(p2))[i - 1u]);
  if (n > sim->max_prp_pages)
    sim->max_prp_pages = n;
  return n;
}

static void admin(const uint32_t *c)
{
  uint16_t cid = (uint16_t)(c[0] >> 16);
  uint8_t  op = (uint8_t)c[0];
  uint8_t *buf = ptr(c[6] | ((uint64_t)c[7] << 32));

  switch (op) {
  case 0x06:
    memset(buf, 0, 4096);
    if (c[10] == 1) {
      buf[0] = 0x4D; buf[1] = 0x14;
      memcpy(buf + 4, "S123                ", 20);
      memcpy(buf + 24, "Simulated SSD 970                       ", 40);
      memcpy(buf + 64, "1B2QEXM7", 8);
      buf[77] = (uint8_t)sim->mdts;
      buf[256] = 0x10;                 /* OACS: Device Self-test */
      buf[520] = sim->dsm ? 4 : 0;
      buf[525] = sim->vwc ? 1 : 0;
    } else {
      uint64_t nsze = SECTORS * 512u >> sim->lbads;
      memcpy(buf, &nsze, 8);
      buf[26] = 1;
      buf[24] = 0x10;                  /* NSFEAT: NPWG and the rest valid */
      buf[64] = (uint8_t)((4096u >> sim->lbads) - 1u);   /* NPWG: 4 KB, 0's based */
      buf[128 + 4 + 2] = (uint8_t)sim->lbads;
    }
    complete(0, cid, 0, 0);
    return;
  case 0x09:
    complete(0, cid, 0, 0);
    return;
  case 0x02: {                        /* Get Log Page */
    unsigned lid = c[10] & 0xFFu, bytes = ((c[10] >> 16) + 1u) * 4u;
    CHECK(c[1] == 0xFFFFFFFFu);
    memset(buf, 0, bytes);
    if (lid == 2) {
      buf[0] = 0;                      /* no critical warning */
      buf[1] = 0x36; buf[2] = 0x01;    /* 310 K */
      buf[3] = 100; buf[4] = 10; buf[5] = 3;
      buf[32] = 0x10;                  /* data units read: 16 */
      buf[48] = 0x20;                  /* written: 32 */
      buf[112] = 7;                    /* power cycles */
      buf[128] = 0xB4; buf[129] = 0x04;   /* 1204 hours */
      buf[144] = 2;                    /* unsafe shutdowns */
    } else if (lid == 6) {
      buf[0] = (uint8_t)sim->self_test_code;
      buf[1] = sim->self_test_code != 0 ? 40 : 0;
      for (unsigned i = 0; i < 20; i++)
        buf[4 + 28 * i] = 0x0F;        /* unused */
      buf[4] = 0x10;                   /* short, completed without error */
      buf[4 + 4] = 0xB0; buf[4 + 5] = 0x04;   /* at 1200 hours */
      buf[32] = 0x21;                  /* extended, aborted by a command */
    }
    complete(0, cid, 0, 0);
    return;
  }
  case 0x14:
    CHECK(c[1] == 0xFFFFFFFFu);
    sim->self_test_code = (c[10] & 0xFu) == 0xFu ? 0 : (c[10] & 0xFu);
    complete(0, cid, 0, 0);
    return;
  case 0x05:
    sim->cq[1] = c[6] | ((uint64_t)c[7] << 32);
    sim->qsize[1] = (c[10] >> 16) + 1u;
    sim->phase[1] = true;
    complete(0, cid, 0, 0);
    return;
  case 0x01:
    sim->sq[1] = c[6] | ((uint64_t)c[7] << 32);
    CHECK((c[10] >> 16) + 1u == sim->qsize[1] && (c[11] >> 16) == 1);
    sim->io_made = true;
    complete(0, cid, 0, 0);
    return;
  default:
    complete(0, cid, 1, 0);           /* invalid opcode */
  }
}

static void nvm(const uint32_t *c)
{
  uint16_t cid = (uint16_t)(c[0] >> 16);
  uint8_t  op = (uint8_t)c[0];
  uint64_t lba = c[10] | ((uint64_t)c[11] << 32);
  unsigned ss = 1u << sim->lbads, count = (c[12] & 0xFFFFu) + 1u, bytes = count * ss;
  uint8_t *pages[64];

  if (sim->ignore_io)
    return;
  if (sim->drop_next > 0) {
    sim->drop_next--;
    return;
  }
  if (sim->hold) {
    sim->held[sim->nheld++] = c;
    return;
  }
  switch (op) {
  case 0x02:
  case 0x01: {
    unsigned n = prps(c, bytes, pages), done = 0;
    CHECK(sim->mdts == 0 || bytes <= (4096u << sim->mdts));
    if (op == 0x01 && sim->fail_next_write) {
      sim->fail_next_write = false;
      complete(1, cid, 0x80, 0);       /* SCT 0, SC &80: LBA out of range */
      return;
    }
    for (unsigned i = 0; i < n; i++) {
      unsigned room = 4096u - (i == 0 ? (unsigned)((uintptr_t)pages[0] & 4095u) : 0u);
      unsigned k = bytes - done < room ? bytes - done : room;
      if (op == 0x02)
        memcpy(pages[i], sim->disc + lba * ss + done, k);
      else
        memcpy(sim->disc + lba * ss + done, pages[i], k);
      done += k;
    }
    op == 0x02 ? sim->reads++ : sim->writes++;
    complete(1, cid, 0, 0);
    return;
  }
  case 0x00:
    sim->flushes++;
    complete(1, cid, 0, 0);
    return;
  case 0x09: {
    const uint32_t *r = ptr(c[6] | ((uint64_t)c[7] << 32));
    CHECK((c[11] & 4u) != 0);
    for (unsigned i = 0; i <= (c[10] & 0xFFu); i++) {
      uint64_t s = r[4 * i + 2] | ((uint64_t)r[4 * i + 3] << 32);
      for (uint64_t k = 0; k < r[4 * i + 1] && s + k < SECTORS; k++)
        sim->trimmed[s + k] = true;
      sim->dsm_ranges++;
    }
    complete(1, cid, 0, 0);
    return;
  }
  default:
    complete(1, cid, 1, 0);
  }
}

/* The held commands done, the last first. */
static void let_go(void)
{
  sim->hold = false;
  while (sim->nheld > 0)
    nvm(sim->held[--sim->nheld]);
}

static uint32_t sim_rd(void *ctx, unsigned off)
{
  (void)ctx;
  if (sim->gone)
    return 0xFFFFFFFFu;
  if (off == NVME_CSTS && sim->fatal)
    return sim->reg[off / 4] | NVME_CSTS_CFS;
  return sim->reg[off / 4];
}

static void sim_wr(void *ctx, unsigned off, uint32_t v)
{
  unsigned stride = 4u << sim->dstrd;

  (void)ctx;
  if (off >= NVME_DOORBELL) {
    unsigned idx = (off - NVME_DOORBELL) / stride;
    unsigned q = idx / 2u;
    if ((idx & 1u) == 0 && q == 1 && sim->lose_doorbell > 0) {
      sim->lose_doorbell--;
      return;
    }
    if ((idx & 1u) == 0) {
      uint64_t base = q == 0 ? sim->asq : sim->sq[1];
      while (sim->sq_head[q] != v) {
        const uint32_t *c = (const uint32_t *)ptr(base) + 16u * sim->sq_head[q];
        sim->sq_head[q] = (sim->sq_head[q] + 1u) % sim->qsize[q];
        q == 0 ? admin(c) : nvm(c);
      }
    }
    return;
  }
  sim->reg[off / 4] = v;
  if (off == NVME_CC) {
    if ((v & NVME_CC_EN) != 0 && (sim->reg[NVME_CSTS / 4] & NVME_CSTS_RDY) == 0) {
      sim->asq = sim->reg[NVME_ASQ / 4] | ((uint64_t)sim->reg[NVME_ASQ / 4 + 1] << 32);
      sim->acq = sim->reg[NVME_ACQ / 4] | ((uint64_t)sim->reg[NVME_ACQ / 4 + 1] << 32);
      sim->qsize[0] = (sim->reg[NVME_AQA / 4] & 0xFFFu) + 1u;
      sim->cq[0] = sim->acq;
      sim->phase[0] = true;
      sim->sq_head[0] = sim->cq_tail[0] = sim->sq_head[1] = sim->cq_tail[1] = 0;
      CHECK(((v >> 16) & 0xFu) == 6 && ((v >> 20) & 0xFu) == 4);
      sim->reg[NVME_CSTS / 4] |= NVME_CSTS_RDY;
    } else if ((v & NVME_CC_EN) == 0 && sim->stuck_rdy) {
      /* hung: RDY stays set */
    } else if ((v & NVME_CC_EN) == 0) {
      sim->reg[NVME_CSTS / 4] &= ~NVME_CSTS_RDY;
      sim->fatal = false;              /* a reset clears CSTS.CFS */
      sim->nheld = 0;
      sim->hold = false;
    }
    if ((v & (3u << 14)) == NVME_CC_SHN_NORMAL)
      sim->reg[NVME_CSTS / 4] |= NVME_CSTS_SHST_DONE;
  }
}

static uint64_t sim_now(void *ctx) { (void)ctx; return sim->now += 1000; }
static void sim_sleep(void *ctx, unsigned us) { (void)ctx; sim->now += (uint64_t)us * 1000u; }

static void sim_log(void *ctx, const char *line)
{
  (void)ctx;
  sim->lines++;
  if (getenv("NVMETEST_LOG") != NULL)
    printf("log: %s\n", line);
}

static void sim_link(void *ctx, char *to, size_t size)
{
  (void)ctx;
  snprintf(to, size, "link up, Gen 2 x1 (simulated)");
}

static const nvme_platform_t plat = { sim_rd, sim_wr, sim_now, sim_sleep, NULL, NULL, NULL,
                                      sim_log, sim_link, NULL };

/* The slot power-cycled (22/12/2026): the drive answers again, as a
 * controller at power on (CC 0, not ready, no I/O queues), unless
 * slot_fails; it must be called with no register read under way. */
static nvme_t  *slot_drive;
static unsigned slot_calls;
static bool     slot_fails, slot_was_held;

static const char *sim_slot_reset(void *ctx)
{
  (void)ctx;
  slot_calls++;
  slot_was_held = slot_drive != NULL && slot_drive->link_held && slot_drive->reg_readers == 0;
  if (slot_fails)
    return "no link (simulated)";
  sim->gone = false;
  sim->ignore_io = false;
  sim->stuck_rdy = false;
  sim->reg[NVME_CC / 4] = 0;
  sim->reg[NVME_CSTS / 4] = 0;
  sim->io_made = false;
  sim->nheld = 0;
  sim->hold = false;
  return NULL;
}

static const nvme_platform_t plat_slot = { sim_rd, sim_wr, sim_now, sim_sleep, NULL, NULL, NULL,
                                           sim_log, sim_link, sim_slot_reset };

static void reset_sim(unsigned lbads, unsigned mdts, unsigned dstrd)
{
  memset(sim, 0, sizeof *sim);
  sim->lbads = lbads;
  sim->mdts = mdts;
  sim->dstrd = dstrd;
  sim->vwc = true;
  sim->dsm = true;
  /* CAP: MQES 1023, TO 20 (10 s), DSTRD, CSS NVM, MPSMIN 0. */
  sim->reg[0] = 1023u | (20u << 24);
  sim->reg[1] = dstrd | (1u << 5);
  sim->reg[NVME_VS / 4] = 0x00010400u;
}

static void *memory(void)
{
  void *m = aligned_alloc(4096, NVME_MEMORY);
  return m;
}

int main(void)
{
  static nvme_t n;
  nvme_memory_t m;
  uint8_t      *a = malloc(1 << 20), *b = malloc(1 << 20);

  sim = malloc(sizeof *sim);
  m.log = memory();
  m.phys = (uint64_t)(uintptr_t)m.log;

  /* 1. Start: identify, queues. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat, &m) == NULL);
  CHECK(sim->io_made);
  CHECK(strcmp(n.model, "Simulated SSD 970") == 0 && strcmp(n.serial, "S123") == 0);
  CHECK(strcmp(n.firmware, "1B2QEXM7") == 0 && n.vendor == 0x144D);
  CHECK(n.sector_size == 512 && n.sectors == SECTORS);
  CHECK(n.max_transfer == 128u * 1024u && n.dsm && n.vwc);
  CHECK(n.io_entries == NVME_IO_ENTRIES);

  /* 2. Writes and reads of 1, 8, 9, 256 and 1000 sectors (PRP1 only, PRP2,
   * a PRP list, a list across the bounce, several commands). */
  for (unsigned i = 0; i < (1u << 20); i++)
    a[i] = (uint8_t)(i * 7u + (i >> 9));
  {
    static const unsigned counts[] = { 1, 8, 9, 256, 1000 };
    for (unsigned k = 0; k < 5; k++) {
      memset(b, 0, 1 << 20);
      CHECK(nvme_write(&n, 100, counts[k], a) == NULL);
      CHECK(memcmp(sim->disc + 100 * 512, a, counts[k] * 512u) == 0);
      CHECK(nvme_read(&n, 100, counts[k], b) == NULL);
      CHECK(memcmp(a, b, counts[k] * 512u) == 0);
    }
  }
  CHECK(sim->max_prp_pages == 32);

  /* 3. Many commands: both queues' phase tags wrap round several times. */
  for (unsigned i = 0; i < 300; i++) {
    uint8_t s[512];
    memset(s, (int)i, sizeof s);
    CHECK(nvme_write(&n, i, 1, s) == NULL);
  }
  for (unsigned i = 0; i < 300; i++)
    CHECK(sim->disc[i * 512u + 17] == (uint8_t)i);
  CHECK(n.errors == 0);

  /* 4. Flush and TRIM. */
  CHECK(nvme_flush(&n) == NULL && sim->flushes == 1);
  CHECK(nvme_discard(&n, 10, 20) == NULL);
  CHECK(sim->trimmed[10] && sim->trimmed[29] && !sim->trimmed[30] && !sim->trimmed[9]);
  sim->vwc = false;
  n.vwc = false;
  CHECK(nvme_flush(&n) == NULL && sim->flushes == 1);

  /* 5. A failing write gives an error and the queue goes on. */
  sim->fail_next_write = true;
  CHECK(nvme_write(&n, 5, 1, a) != NULL && n.last_status == 0x80);
  CHECK(nvme_write(&n, 5, 1, a) == NULL);

  /* 6. Shutdown. */
  nvme_shutdown(&n);
  CHECK((sim->reg[NVME_CSTS / 4] & NVME_CSTS_SHST) == NVME_CSTS_SHST_DONE);

  /* 7. 4 KB sectors, MDTS of 16 KB, doorbell stride 16 bytes. */
  reset_sim(12, 2, 2);
  sim->dsm = false;
  CHECK(nvme_start(&n, &plat, &m) == NULL);
  CHECK(n.sector_size == 4096 && n.sectors == SECTORS / 8 && n.max_transfer == 16384);
  CHECK(nvme_write(&n, 3, 40, a) == NULL);
  CHECK(nvme_read(&n, 3, 40, b) == NULL && memcmp(a, b, 40 * 4096) == 0);
  CHECK(nvme_discard(&n, 0, 8) == NULL && sim->dsm_ranges == 0);

  /* 8. A command that never completes: a 30 s timeout, a controller
   * reset and the command put in again, twice; then given up (an error,
   * the drive still used); when the drive answers again it is used again;
   * three resets in a row with no completion drop it. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat, &m) == NULL);
  sim->ignore_io = true;
  CHECK(nvme_read(&n, 0, 1, b) != NULL && n.timeouts == 3 && n.resets == 3 && !n.dead);
  CHECK(n.in_flight == 0 && !n.slot[0].used && sim->lines > 0);
  sim->ignore_io = false;
  CHECK(nvme_write(&n, 7, 1, a) == NULL && memcmp(sim->disc + 7 * 512, a, 512) == 0);
  sim->ignore_io = true;
  CHECK(nvme_read(&n, 0, 1, b) != NULL && !n.dead);   /* the write's completion came between */
  CHECK(nvme_read(&n, 0, 1, b) != NULL && n.dead && n.resets == 7);
  CHECK(nvme_read(&n, 0, 1, b) != NULL);

  /* 8a. One lost command: one reset, put in again, it completes (the
   * caller sees nothing but the delay). */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat, &m) == NULL);
  CHECK(nvme_write(&n, 300, 1, a) == NULL);
  sim->drop_next = 1;
  memset(b, 0, 512);
  CHECK(nvme_read(&n, 300, 1, b) == NULL && memcmp(a, b, 512) == 0);
  CHECK(n.timeouts == 1 && n.resets == 1 && n.recovered == 1 && !n.dead && n.errors == 0);
  for (unsigned i = 0; i < 200; i++)    /* the queues wrap after the reset */
    CHECK(nvme_write(&n, i, 1, a + i) == NULL);
  CHECK(memcmp(sim->disc + 199 * 512, a + 199, 512) == 0);
  CHECK(nvme_get_log(&n, 2, 512, b) == NULL);

  /* 8b. Several in at once, one lost: all of them come back. */
  {
    nvme_seg_t  sg[4];
    int         k[4];
    const char *why;
    sim->drop_next = 0;
    for (unsigned i = 0; i < 4; i++) {
      sg[i].phys = (uint64_t)(uintptr_t)(b + 4096u * i);
      sg[i].bytes = 512;
    }
    sim->hold = true;
    for (unsigned i = 0; i < 4; i++)
      k[i] = nvme_io_submit(&n, 0x02, 300, 1, &sg[i], 1, &why);
    sim->hold = false;                  /* held ones are lost at the reset */
    for (unsigned i = 0; i < 4; i++)
      CHECK(k[i] >= 0 && nvme_io_wait(&n, k[i]) == NULL);
    CHECK(n.resets == 2 && n.in_flight == 0 && !n.dead);
    CHECK(memcmp(b + 4096u * 3, a, 512) == 0);
  }

  /* 8c. The link gone (every register &FFFFFFFF): dropped, and said why. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat, &m) == NULL);
  sim->ignore_io = true;
  sim->gone = true;
  CHECK(nvme_read(&n, 0, 1, b) != NULL && n.dead && strstr(n.why, "does not answer") != NULL);
  CHECK(n.timeouts == 0);                /* seen gone at once, not after 30 s */
  sim->gone = false;

  /* 8d. The link gone with a platform that can power-cycle the slot: the
   * slot is cycled with no register read under way, the controller made
   * again, the lost command put in again; the caller sees only a delay. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat_slot, &m) == NULL);
  slot_drive = &n;
  slot_calls = 0;
  slot_fails = false;
  CHECK(nvme_write(&n, 40, 1, a) == NULL);
  sim->ignore_io = true;
  sim->gone = true;
  memset(b, 0, 512);
  CHECK(nvme_read(&n, 40, 1, b) == NULL && memcmp(a, b, 512) == 0);
  CHECK(slot_calls == 1 && slot_was_held && !n.link_held);
  CHECK(n.slot_resets == 1 && n.slot_recovered == 1 && n.resets == 1 && !n.dead);
  CHECK(n.timeouts == 0 && n.errors == 0 && sim->io_made);
  CHECK(nvme_write(&n, 41, 1, a + 1) == NULL && memcmp(sim->disc + 41 * 512, a + 1, 512) == 0);

  /* 8e. Up to NVME_SLOT_PER_HOUR cycles in an hour, then more, further
   * apart (22/12/2026: the boot disc is never given up for being lost
   * too often); *NVMeReset (nvme_recover) works whatever the count. */
  for (unsigned i = 1; i < NVME_SLOT_PER_HOUR; i++) {
    sim->ignore_io = true;
    sim->gone = true;
    CHECK(nvme_read(&n, 40, 1, b) == NULL && !n.dead);
  }
  CHECK(n.slot_resets == NVME_SLOT_PER_HOUR && n.slot_in_hour == NVME_SLOT_PER_HOUR);
  sim->ignore_io = true;
  sim->gone = true;
  {
    uint64_t t = sim->now;
    memset(b, 0, 512);
    CHECK(nvme_read(&n, 40, 1, b) == NULL && !n.dead && memcmp(a, b, 512) == 0);
    CHECK(sim->now - t >= (uint64_t)NVME_SLOT_BACKOFF_S * 1000000000u);   /* waited first */
  }
  CHECK(n.slot_resets == NVME_SLOT_PER_HOUR + 1u);
  CHECK(nvme_recover(&n) == NULL && !n.dead && n.slot_resets == NVME_SLOT_PER_HOUR + 2u);
  memset(b, 0, 512);
  CHECK(nvme_read(&n, 40, 1, b) == NULL && memcmp(a, b, 512) == 0);
  /* An hour later the count starts again. */
  sim->now += 3601ull * 1000000000u;
  sim->ignore_io = true;
  sim->gone = true;
  CHECK(nvme_read(&n, 40, 1, b) == NULL && !n.dead && n.slot_in_hour == 1);

  /* 8f. Power cycles that do not bring it back: NVME_SLOT_TRIES tries a
   * round, NVME_RECOVER_ROUNDS rounds, then dropped, and said why; the
   * first command NVME_REVIVE_S later tries again and takes it back. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat_slot, &m) == NULL);
  CHECK(nvme_write(&n, 50, 1, a + 2) == NULL);
  slot_calls = 0;
  slot_fails = true;
  sim->ignore_io = true;
  sim->gone = true;
  CHECK(nvme_read(&n, 0, 1, b) != NULL && n.dead && strstr(n.why, "3 slot power cycles") != NULL);
  CHECK(slot_calls == NVME_SLOT_TRIES * NVME_RECOVER_ROUNDS && n.slot_recovered == 0 &&
        !n.link_held);
  CHECK(nvme_read(&n, 50, 1, b) != NULL && slot_calls == NVME_SLOT_TRIES * NVME_RECOVER_ROUNDS);
  slot_fails = false;
  sim->now += (uint64_t)NVME_REVIVE_S * 1000000000u;
  memset(b, 0, 512);
  CHECK(nvme_read(&n, 50, 1, b) == NULL && !n.dead && n.revivals == 1 &&
        memcmp(a + 2, b, 512) == 0);

  /* 8g. A lost doorbell write with the link up (22/12/2026): the command
   * is kicked at STALL_KICK_MS and completes, with no controller reset. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat_slot, &m) == NULL);
  CHECK(nvme_write(&n, 60, 1, a + 3) == NULL);
  sim->lose_doorbell = 1;
  memset(b, 0, 512);
  CHECK(nvme_read(&n, 60, 1, b) == NULL && memcmp(a + 3, b, 512) == 0);
  CHECK(n.kicks == 1 && n.kicks_recovered == 1 && n.resets == 0 && n.timeouts == 0);

  /* 8h. A lost completion, and a controller that will not stop when it
   * is reset (CSTS.RDY stays 1): the slot is power-cycled and the reset
   * done again; the command put in again completes. */
  slot_calls = 0;
  sim->drop_next = 1;
  sim->stuck_rdy = true;
  memset(b, 0, 512);
  CHECK(nvme_read(&n, 60, 1, b) == NULL && memcmp(a + 3, b, 512) == 0);
  CHECK(n.kicks == 3 && n.timeouts == 1 && n.reset_escalations == 1 && slot_calls == 1 &&
        !n.dead && n.recovered == 1);
  CHECK(nvme_write(&n, 61, 1, a + 4) == NULL && memcmp(sim->disc + 61 * 512, a + 4, 512) == 0);

  /* Still there but answering all ones after the cycle: the same. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat_slot, &m) == NULL);
  slot_fails = false;
  slot_calls = 0;
  CHECK(nvme_recover(&n) == NULL && slot_calls == 1 && n.resets == 1);   /* asked, drive fine */
  slot_fails = false;
  sim->gone = false;
  slot_drive = NULL;

  /* 9. A fatal controller status: reset, which clears it; the command
   * put in again completes. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat, &m) == NULL);
  sim->drop_next = 1;
  sim->fatal = true;
  CHECK(nvme_read(&n, 0, 1, b) == NULL && n.resets == 1 && !n.dead);

  /* 11. Straight from segments: a first piece that starts part way into
   * a page, a whole page, and a short last one (the block layer's). */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat, &m) == NULL);
  CHECK(n.self_test && n.physical_sector == 4096 && n.max_direct == 128u * 1024u);
  {
    uint8_t   *p1 = aligned_alloc(4096, 4096), *p2 = aligned_alloc(4096, 4096),
              *p3 = aligned_alloc(4096, 4096), *q = aligned_alloc(4096, 3 * 4096);
    nvme_seg_t seg[3] = { { (uint64_t)(uintptr_t)(p1 + 1024), 3072 },
                          { (uint64_t)(uintptr_t)p2, 4096 },
                          { (uint64_t)(uintptr_t)p3, 1536 } };
    nvme_seg_t one = { (uint64_t)(uintptr_t)q, 3072 + 4096 + 1536 };
    for (unsigned i = 0; i < 4096; i++) {
      p1[i] = (uint8_t)i; p2[i] = (uint8_t)(i * 3u); p3[i] = (uint8_t)(i * 5u);
    }
    CHECK(nvme_write_segments(&n, 200, 17, seg, 3) == NULL);
    CHECK(nvme_read_segments(&n, 200, 17, &one, 1) == NULL);
    CHECK(memcmp(q, p1 + 1024, 3072) == 0 && memcmp(q + 3072, p2, 4096) == 0 &&
          memcmp(q + 7168, p3, 1536) == 0);
    /* A middle piece that does not start on a page is refused. */
    seg[1].phys += 512;
    CHECK(nvme_write_segments(&n, 200, 17, seg, 3) != NULL);
    seg[1].phys -= 512;

    /* 12. Several commands in at once, finished in another order. */
    {
      int         k[4];
      const char *why;
      sim->hold = true;
      for (unsigned i = 0; i < 4; i++) {
        nvme_seg_t s1 = { (uint64_t)(uintptr_t)(q + 4096u * (i % 3u)), 512 };
        k[i] = nvme_io_submit(&n, 0x02, 200 + i, 1, &s1, 1, &why);
        CHECK(k[i] >= 0);
      }
      CHECK(n.in_flight == 4 && n.most_in_flight >= 4 && sim->nheld == 4);
      let_go();
      for (unsigned i = 0; i < 4; i++)
        CHECK(nvme_io_wait(&n, k[i]) == NULL);
      CHECK(n.in_flight == 0);
      for (unsigned i = 0; i < NVME_SLOTS; i++)
        CHECK(!n.slot[i].used);
    }
    free(p1); free(p2); free(p3); free(q);
  }

  /* 13. SMART / Health and the self-test log. */
  {
    uint8_t log[564];
    CHECK(nvme_get_log(&n, 2, 512, log) == NULL);
    CHECK((log[1] | (log[2] << 8)) == 310 && log[5] == 3 && log[128] == 0xB4);
    CHECK(nvme_self_test(&n, 1) == NULL && sim->self_test_code == 1);
    CHECK(nvme_get_log(&n, 6, 564, log) == NULL && log[0] == 1 && log[1] == 40);
    CHECK(log[4] == 0x10 && log[32] == 0x21 && log[4 + 28 * 2] == 0x0F);
    CHECK(nvme_self_test(&n, 15) == NULL && sim->self_test_code == 0);
    CHECK(nvme_get_log(&n, 6, 566, log) != NULL);    /* not a whole number of words */
  }

  /* 14. A call of 1 MB less a part page, in scattered pages: split into
   * commands of MDTS (128 KB) cut at pages, eight in at once (14/12/2026),
   * and with MDTS 16 KB and a first piece part way into a page. */
  for (unsigned pass = 0, mdts = 5; pass < 2; pass++, mdts = 2) {
    enum { PAGES = 256 };
    static nvme_seg_t seg[PAGES];
    uint8_t   *pages[PAGES], *whole = aligned_alloc(4096, PAGES * 4096);
    unsigned   first_off = mdts == 2 ? 1024u : 0u;
    uint32_t   bytes = 0;
    uint64_t   before;

    reset_sim(9, mdts, 0);
    CHECK(nvme_start(&n, &plat, &m) == NULL);
    for (unsigned i = 0; i < PAGES; i++) {
      pages[i] = aligned_alloc(4096, 4096);
      for (unsigned k = 0; k < 4096; k++)
        pages[i][k] = (uint8_t)(i * 31u + k * 7u + mdts);
    }
    for (unsigned i = 0; i < PAGES; i++) {
      seg[i].phys = (uint64_t)(uintptr_t)pages[(i * 97u) % PAGES] + (i == 0 ? first_off : 0u);
      seg[i].bytes = 4096u - (i == 0 ? first_off : 0u);
      bytes += seg[i].bytes;
    }
    before = sim->writes;
    CHECK(nvme_write_segments(&n, 64, bytes / 512u, seg, PAGES) == NULL);
    CHECK(sim->writes - before == (bytes + (4096u << mdts) - 1u) / (4096u << mdts) ||
          sim->writes - before == (bytes + (4096u << mdts) - 1u) / (4096u << mdts) + 1u);
    {
      nvme_seg_t one = { (uint64_t)(uintptr_t)whole, bytes };
      uint32_t   at = 0;
      CHECK(nvme_read_segments(&n, 64, bytes / 512u, &one, 1) == NULL);
      for (unsigned i = 0; i < PAGES; i++) {
        CHECK(memcmp(whole + at, (void *)(uintptr_t)seg[i].phys, seg[i].bytes) == 0);
        at += seg[i].bytes;
      }
    }
    CHECK(n.in_flight == 0 && n.errors == 0);
    for (unsigned i = 0; i < NVME_SLOTS; i++)
      CHECK(!n.slot[i].used);
    /* A failure part way: an error, and every command over. */
    sim->fail_next_write = true;
    CHECK(nvme_write_segments(&n, 64, bytes / 512u, seg, PAGES) != NULL);
    CHECK(n.in_flight == 0);
    for (unsigned i = 0; i < NVME_SLOTS; i++)
      CHECK(!n.slot[i].used);
    for (unsigned i = 0; i < PAGES; i++)
      free(pages[i]);
    free(whole);
  }

  /* 10. Registers that do not answer. */
  reset_sim(9, 5, 0);
  sim->reg[0] = sim->reg[1] = 0xFFFFFFFFu;
  CHECK(nvme_start(&n, &plat, &m) != NULL);

  if (failures == 0)
    printf("nvmetest: all passed\n");
  return failures == 0 ? 0 : 1;
}
