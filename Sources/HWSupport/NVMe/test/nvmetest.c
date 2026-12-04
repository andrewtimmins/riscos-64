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
  bool     vwc, dsm, ignore_io, fatal, fail_next_write;
  unsigned flushes, dsm_ranges, reads, writes, max_prp_pages;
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
  unsigned n = (bytes + 4095u) / 4096u;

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
      buf[520] = sim->dsm ? 4 : 0;
      buf[525] = sim->vwc ? 1 : 0;
    } else {
      uint64_t nsze = SECTORS * 512u >> sim->lbads;
      memcpy(buf, &nsze, 8);
      buf[26] = 1;
      buf[128 + 4 + 2] = (uint8_t)sim->lbads;
    }
    complete(0, cid, 0, 0);
    return;
  case 0x09:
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
      unsigned k = bytes - done < 4096u ? bytes - done : 4096u;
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

static uint32_t sim_rd(void *ctx, unsigned off)
{
  (void)ctx;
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
    } else if ((v & NVME_CC_EN) == 0) {
      sim->reg[NVME_CSTS / 4] &= ~NVME_CSTS_RDY;
    }
    if ((v & (3u << 14)) == NVME_CC_SHN_NORMAL)
      sim->reg[NVME_CSTS / 4] |= NVME_CSTS_SHST_DONE;
  }
}

static uint64_t sim_now(void *ctx) { (void)ctx; return sim->now += 1000; }
static void sim_sleep(void *ctx, unsigned us) { (void)ctx; sim->now += (uint64_t)us * 1000u; }

static const nvme_platform_t plat = { sim_rd, sim_wr, sim_now, sim_sleep, NULL };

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

  /* 8. A command that never completes: a 30 s timeout, then refused. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat, &m) == NULL);
  sim->ignore_io = true;
  CHECK(nvme_read(&n, 0, 1, b) != NULL && n.timeouts == 1 && n.dead);
  CHECK(nvme_read(&n, 0, 1, b) != NULL);

  /* 9. A fatal controller status. */
  reset_sim(9, 5, 0);
  CHECK(nvme_start(&n, &plat, &m) == NULL);
  sim->ignore_io = true;
  sim->fatal = true;
  CHECK(nvme_read(&n, 0, 1, b) != NULL && n.dead && strstr(n.why, "CFS") != NULL);

  /* 10. Registers that do not answer. */
  reset_sim(9, 5, 0);
  sim->reg[0] = sim->reg[1] = 0xFFFFFFFFu;
  CHECK(nvme_start(&n, &plat, &m) != NULL);

  if (failures == 0)
    printf("nvmetest: all passed\n");
  return failures == 0 ? 0 : 1;
}
