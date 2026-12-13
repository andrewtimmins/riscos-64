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

/* ahcitest: c.ahci against a simulated AHCI HBA with drives on two of its
 * ports.  Physical addresses are the host's pointers.  A command is done
 * when the driver has looked at PxCI (or PxSACT) a few times after
 * issuing it, so several are in at once when several threads issue them. */

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ahci.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define SECTORS 8192u

typedef struct {
  uint8_t  disc[SECTORS * 512];
  bool     present, atapi, ncq, smart, trim, rotating;
  uint64_t trimmed_from, trimmed_count;
  unsigned flushes, reads, writes, queued, max_in, in, smart_reads, tests;
  bool     fail_next, ignore;
  int      countdown[32];
  bool     pending[32];
} drive_t;

typedef struct {
  uint32_t reg[0x1100 / 4];
  drive_t  d[2];                         /* ports 0 and 2 */
  uint64_t clock;
  pthread_mutex_t mx;
} sim_t;

static sim_t *sim;

static drive_t *drive_of(unsigned port) { return port == 0 ? &sim->d[0] : port == 2 ? &sim->d[1] : NULL; }
static uint32_t *preg(unsigned port, unsigned r) { return &sim->reg[(AHCI_PORT(port) + r) / 4]; }
static void *ptr(uint64_t phys) { return (void *)(uintptr_t)phys; }

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static void put_string(uint16_t *w, const char *s, unsigned words)
{
  char b[64];
  memset(b, ' ', sizeof b);
  memcpy(b, s, strlen(s));
  for (unsigned i = 0; i < words; i++)
    w[i] = (uint16_t)((uint8_t)b[2 * i] << 8 | (uint8_t)b[2 * i + 1]);
}

/* Copies the PRDs' memory to or from buf. */
static void prd_copy(const uint8_t *tab, unsigned nprd, uint8_t *buf, uint32_t bytes, bool to_mem)
{
  uint32_t at = 0;
  for (unsigned i = 0; i < nprd && at < bytes; i++) {
    const uint8_t *e = tab + 0x80 + 16 * i;
    uint64_t       a = le32(e) | (uint64_t)le32(e + 4) << 32;
    uint32_t       n = (le32(e + 12) & 0x3FFFFFu) + 1u;
    if (n > bytes - at)
      n = bytes - at;
    if (to_mem)
      memcpy(ptr(a), buf + at, n);
    else
      memcpy(buf + at, ptr(a), n);
    at += n;
  }
}

/* The command in slot s of a port, done. */
static void execute(unsigned port, unsigned s)
{
  drive_t       *d = drive_of(port);
  uint64_t       clb = *preg(port, AHCI_PxCLB) | (uint64_t)*preg(port, AHCI_PxCLBU) << 32;
  uint64_t       fb = *preg(port, AHCI_PxFB) | (uint64_t)*preg(port, AHCI_PxFBU) << 32;
  const uint8_t *hdr = (const uint8_t *)ptr(clb) + 32 * s;
  const uint8_t *tab = ptr(le32(hdr + 8) | (uint64_t)le32(hdr + 12) << 32);
  unsigned       nprd = le32(hdr) >> 16;
  uint8_t        cmd = tab[2], feat = tab[3];
  uint64_t       lba = tab[4] | tab[5] << 8 | (uint64_t)tab[6] << 16 | (uint64_t)tab[8] << 24 |
                       (uint64_t)tab[9] << 32 | (uint64_t)tab[10] << 40;
  uint32_t       count = tab[12] | tab[13] << 8;
  bool           error = false;
  uint8_t       *d2h = (uint8_t *)ptr(fb) + 0x40;

  memset(d2h, 0, 20);
  d2h[0] = 0x34;
  if (d->fail_next) {
    d->fail_next = false;
    error = true;
  } else if (cmd == ATA_IDENTIFY) {
    uint16_t id[256];
    memset(id, 0, sizeof id);
    put_string(id + 27, "SIM SATA SSD", 20);
    put_string(id + 10, "SN0001", 10);
    put_string(id + 23, "FW1", 4);
    id[83] = (1u << 10) | (1u << 13);
    id[100] = (uint16_t)SECTORS;
    id[60] = (uint16_t)SECTORS;
    id[75] = 31;
    id[76] = d->ncq ? 1u << 8 : 0u;
    id[82] = (d->smart ? 1u : 0u) | (1u << 5);
    id[84] = d->smart ? 1u << 1 : 0u;
    id[85] = (d->smart ? 1u : 0u) | (1u << 5);
    id[106] = 0x4000u | (1u << 13) | 3u;     /* eight 512-byte sectors to a 4 KB one */
    id[169] = d->trim ? 1u : 0u;
    id[217] = d->rotating ? 7200u : 1u;
    prd_copy(tab, nprd, (uint8_t *)id, 512, true);
  } else if (cmd == ATA_READ_DMA_EXT || cmd == ATA_READ_FPDMA || cmd == ATA_WRITE_DMA_EXT ||
             cmd == ATA_WRITE_FPDMA) {
    bool q = cmd == ATA_READ_FPDMA || cmd == ATA_WRITE_FPDMA;
    if (q) {
      count = feat | tab[11] << 8;
      d->queued++;
      if ((tab[12] >> 3) != s)
        error = true;                        /* the tag must be the slot */
    }
    if (count == 0)
      count = 65536;
    if (lba + count > SECTORS)
      error = true;
    else if (cmd == ATA_READ_DMA_EXT || cmd == ATA_READ_FPDMA) {
      prd_copy(tab, nprd, d->disc + lba * 512, count * 512, true);
      d->reads++;
    } else {
      prd_copy(tab, nprd, d->disc + lba * 512, count * 512, false);
      d->writes++;
    }
  } else if (cmd == ATA_FLUSH_EXT)
    d->flushes++;
  else if (cmd == ATA_DSM && feat == 1) {
    uint8_t r[512];
    prd_copy(tab, nprd, r, 512, false);
    for (unsigned i = 0; i < 64; i++) {
      uint64_t e = 0;
      for (unsigned b = 0; b < 8; b++)
        e |= (uint64_t)r[8 * i + b] << (8 * b);
      if ((e >> 48) == 0)
        continue;
      if (d->trimmed_count == 0)
        d->trimmed_from = e & 0xFFFFFFFFFFFFull;
      d->trimmed_count += e >> 48;
    }
  } else if (cmd == ATA_SMART && tab[5] == 0x4F && tab[6] == 0xC2) {
    uint8_t page[512];
    memset(page, 0, sizeof page);
    if (feat == ATA_SMART_READ_DATA) {
      uint8_t *a = page + 2;
      a[0] = 9;    a[3] = 100; a[5] = 0x10; a[6] = 0x27;      /* 10000 hours */
      a += 12; a[0] = 12;   a[3] = 100; a[5] = 42;             /* 42 power cycles */
      a += 12; a[0] = 194;  a[3] = 64;  a[5] = 36;             /* 36 C */
      a += 12; a[0] = 5;    a[3] = 5;   a[5] = 3;              /* 3 reallocated: value 5 */
      page[363] = 0xF3;                                        /* a test running, 30% to do */
      d->smart_reads++;
      prd_copy(tab, nprd, page, 512, true);
    } else if (feat == ATA_SMART_READ_THRESH) {
      uint8_t *t = page + 2;
      t[0] = 9; t[1] = 0;
      t += 12; t[0] = 12; t[1] = 0;
      t += 12; t[0] = 194; t[1] = 0;
      t += 12; t[0] = 5; t[1] = 10;                            /* 5 <= 10: failing */
      prd_copy(tab, nprd, page, 512, true);
    } else if (feat == ATA_SMART_READ_LOG && tab[4] == 6) {
      /* Two entries: an extended test that failed at LBA 1234, then a
       * short one that passed (the newest, index 2). */
      uint8_t *e = page + 2;
      e[0] = 2; e[1] = 0x70; e[2] = 0x10; e[3] = 0x27; e[5] = 0xD2; e[6] = 0x04;
      e += 24; e[0] = 1; e[1] = 0x00; e[2] = 0x20; e[3] = 0x27;
      page[508] = 2;
      prd_copy(tab, nprd, page, 512, true);
    } else if (feat == ATA_SMART_STATUS) {
      d2h[5] = 0xF4;
      d2h[6] = 0x2C;
    } else if (feat == ATA_SMART_EXECUTE)
      d->tests++;
    else
      error = true;
  } else
    error = true;
  if (error) {
    *preg(port, AHCI_PxIS) |= AHCI_IS_TFES;
    *preg(port, AHCI_PxTFD) = 0x51 | (0x04u << 8);   /* ERR, ABRT */
    return;                                          /* PxCI stays set, as a real HBA leaves it */
  }
  *preg(port, AHCI_PxCI) &= ~(1u << s);
  *preg(port, AHCI_PxSACT) &= ~(1u << s);
  *preg(port, AHCI_PxIS) |= 1u;
}

/* The driver has looked: commands whose countdown has run out finish. */
static void tick(unsigned port)
{
  drive_t *d = drive_of(port);
  if (d == NULL || d->ignore)
    return;
  for (unsigned s = 0; s < 32; s++)
    if (d->pending[s] && --d->countdown[s] <= 0) {
      d->pending[s] = false;
      d->in--;
      execute(port, s);
    }
}

static uint32_t rd32(void *ctx, unsigned off)
{
  uint32_t v;
  (void)ctx;
  pthread_mutex_lock(&sim->mx);
  sim->clock += 1000;
  if (off >= 0x100 && ((off - 0x100) % 0x80 == AHCI_PxCI || (off - 0x100) % 0x80 == AHCI_PxSACT ||
                       (off - 0x100) % 0x80 == AHCI_PxIS))
    tick((off - 0x100) / 0x80);
  v = sim->reg[off / 4];
  pthread_mutex_unlock(&sim->mx);
  return v;
}

static void wr32(void *ctx, unsigned off, uint32_t v)
{
  (void)ctx;
  pthread_mutex_lock(&sim->mx);
  if (off == AHCI_GHC) {
    sim->reg[off / 4] = v & ~AHCI_GHC_HR;    /* the reset is done at once */
  } else if (off >= 0x100) {
    unsigned port = (off - 0x100) / 0x80, r = (off - 0x100) % 0x80;
    drive_t *d = drive_of(port);
    uint32_t *p = preg(port, r);
    switch (r) {
      case AHCI_PxIS:
      case AHCI_PxSERR:
        *p &= ~v;
        break;
      case AHCI_PxCMD:
        *p = v;
        *p = (*p & ~(AHCI_CMD_CR | AHCI_CMD_FR)) | ((v & AHCI_CMD_ST) ? AHCI_CMD_CR : 0u) |
             ((v & AHCI_CMD_FRE) ? AHCI_CMD_FR : 0u);
        if ((v & AHCI_CMD_ST) == 0) {
          *preg(port, AHCI_PxCI) = 0;
          *preg(port, AHCI_PxSACT) = 0;
          if (d != NULL)
            for (unsigned s = 0; s < 32; s++)
              if (d->pending[s]) {
                d->pending[s] = false;
                d->in--;
              }
        }
        break;
      case AHCI_PxSCTL:
        *p = v;
        if ((v & 0xFu) == 0 && d != NULL) {   /* the COMRESET over: the drive back */
          d->ignore = false;
          *preg(port, AHCI_PxTFD) = 0x50;
        }
        break;
      case AHCI_PxSACT:
        *p |= v;
        break;
      case AHCI_PxCI:
        *p |= v;
        if (d != NULL)
          for (unsigned s = 0; s < 32; s++)
            if (v & (1u << s)) {
              d->pending[s] = true;
              d->countdown[s] = 3;
              if (++d->in > d->max_in)
                d->max_in = d->in;
            }
        break;
      default:
        *p = v;
    }
  } else
    sim->reg[off / 4] = v;
  pthread_mutex_unlock(&sim->mx);
}

static uint64_t now_ns(void *ctx)
{
  (void)ctx;
  return __atomic_add_fetch(&sim->clock, 1000, __ATOMIC_RELAXED);
}

static void sleep_us(void *ctx, unsigned us)
{
  (void)ctx;
  __atomic_add_fetch(&sim->clock, (uint64_t)us * 1000u, __ATOMIC_RELAXED);
}

static pthread_mutex_t port_lock[AHCI_PORTS];
static void plock(void *ctx, unsigned n) { (void)ctx; pthread_mutex_lock(&port_lock[n]); }
static void punlock(void *ctx, unsigned n) { (void)ctx; pthread_mutex_unlock(&port_lock[n]); }

static const ahci_platform_t platform = { rd32, wr32, now_ns, sleep_us, NULL, plock, punlock };

static void sim_reset(bool ncq0)
{
  memset(sim->reg, 0, sizeof sim->reg);
  sim->reg[AHCI_CAP / 4] = AHCI_CAP_S64A | AHCI_CAP_SNCQ | (31u << 8) | 3u;  /* 32 slots, 4 ports */
  sim->reg[AHCI_PI / 4] = 0x7u;                    /* ports 0-2 */
  sim->reg[AHCI_VS / 4] = 0x00010301u;
  for (unsigned p = 0; p < 4; p++) {
    drive_t *d = drive_of(p);
    *preg(p, AHCI_PxSSTS) = d != NULL && d->present ? 0x133u : 0u;
    *preg(p, AHCI_PxTFD) = 0x50;
    *preg(p, AHCI_PxSIG) = d != NULL && d->atapi ? AHCI_SIG_ATAPI : AHCI_SIG_ATA;
  }
  sim->d[0].ncq = ncq0;
}

static ahci_t hba;
static uint8_t *pmem[AHCI_PORTS];

typedef struct { unsigned port, thread; } job_t;

static void *reader(void *arg)
{
  job_t   *j = arg;
  uint8_t *buf = aligned_alloc(4096, 65536);
  for (unsigned k = 0; k < 40; k++) {
    uint64_t   s = (j->thread * 40u + k) * 16u % (SECTORS - 128u);
    ahci_seg_t seg[2] = { { (uint64_t)(uintptr_t)buf, 4096 }, { (uint64_t)(uintptr_t)(buf + 4096), 4096 } };
    const char *e = ahci_read_segments(&hba, j->port, s, 16, seg, 2);
    if (e != NULL || memcmp(buf, sim->d[0].disc + s * 512, 8192) != 0) {
      printf("FAIL reader %u: %s\n", j->thread, e != NULL ? e : "wrong data");
      __atomic_add_fetch(&failures, 1, __ATOMIC_RELAXED);
      break;
    }
  }
  free(buf);
  return NULL;
}

int main(void)
{
  ahci_memory_t m;
  const char   *e;
  uint8_t      *buf = malloc(1 << 20), *back = malloc(1 << 20);

  sim = calloc(1, sizeof *sim);
  pthread_mutex_init(&sim->mx, NULL);
  for (unsigned i = 0; i < AHCI_PORTS; i++)
    pthread_mutex_init(&port_lock[i], NULL);
  for (unsigned i = 0; i < sizeof sim->d[0].disc; i++)
    sim->d[0].disc[i] = (uint8_t)(i * 7 + i / 512);
  sim->d[0].present = sim->d[0].smart = sim->d[0].trim = true;
  sim->d[1].present = true;
  sim->d[1].rotating = true;
  sim_reset(true);

  /* The HBA, and which ports have what. */
  CHECK(ahci_start(&hba, &platform, true) == NULL);
  CHECK(hba.slots == 32 && hba.sncq && hba.s64a && hba.pi == 7u);
  for (unsigned p = 0; p < 3; p++) {
    pmem[p] = aligned_alloc(4096, AHCI_PORT_MEMORY);
    m = (ahci_memory_t){ pmem[p], (uint64_t)(uintptr_t)pmem[p] };
    e = ahci_port_start(&hba, p, &m);
    if (p == 1)
      CHECK(e != NULL && strcmp(e, "no drive") == 0);
    else
      CHECK(e == NULL);
  }
  CHECK(hba.nports == 2);
  {
    ahci_port_t *pt = &hba.port[0];
    CHECK(strcmp(pt->model, "SIM SATA SSD") == 0);
    CHECK(strcmp(pt->serial, "SN0001") == 0);
    CHECK(strcmp(pt->firmware, "FW1") == 0);
    CHECK(pt->sectors == SECTORS && pt->sector_size == 512 && pt->physical_sector == 4096);
    CHECK(pt->ncq && pt->slots == 32 && pt->lba48 && pt->trim && pt->smart && pt->self_test);
    CHECK(pt->rpm == 1 && pt->sata_gen == 3);
    CHECK(!hba.port[2].ncq && hba.port[2].slots == 1 && hba.port[2].rpm == 7200 && !hba.port[2].trim);
  }

  /* Reads and writes through the bounce buffer, NCQ (port 0) and not (2). */
  CHECK(ahci_read(&hba, 0, 10, 300, buf) == NULL);
  CHECK(memcmp(buf, sim->d[0].disc + 10 * 512, 300 * 512) == 0);
  for (unsigned i = 0; i < 300 * 512; i++)
    buf[i] = (uint8_t)(i ^ 0x5A);
  CHECK(ahci_write(&hba, 2, 100, 300, buf) == NULL);
  CHECK(memcmp(sim->d[1].disc + 100 * 512, buf, 300 * 512) == 0);
  CHECK(ahci_read(&hba, 2, 100, 300, back) == NULL && memcmp(back, buf, 300 * 512) == 0);
  CHECK(sim->d[0].queued > 0 && sim->d[1].queued == 0);
  CHECK(ahci_read(&hba, 0, SECTORS - 1, 2, buf) != NULL);           /* past the end */

  /* Segments straight from memory. */
  {
    uint8_t   *a = aligned_alloc(4096, 3 * 4096);
    ahci_seg_t seg[3] = { { (uint64_t)(uintptr_t)a + 2048, 2048 }, { (uint64_t)(uintptr_t)a + 4096, 4096 },
                          { (uint64_t)(uintptr_t)a + 8192, 1024 } };
    memset(a, 0xEE, 3 * 4096);
    CHECK(ahci_write_segments(&hba, 0, 500, 14, seg, 3) == NULL);
    CHECK(memcmp(sim->d[0].disc + 500 * 512, a + 2048, 7168) == 0);
    free(a);
  }

  /* Several commands in at once from several threads (NCQ). */
  {
    pthread_t t[8];
    job_t     j[8];
    for (unsigned i = 0; i < 8; i++) {
      j[i] = (job_t){ 0, i };
      pthread_create(&t[i], NULL, reader, &j[i]);
    }
    for (unsigned i = 0; i < 8; i++)
      pthread_join(t[i], NULL);
    printf("ahcitest: most commands in the drive at once: %u (driver %u)\n", sim->d[0].max_in,
           hba.port[0].most_in_flight);
    CHECK(sim->d[0].max_in > 1);
  }

  /* Flush, TRIM, and TRIM refused quietly where there is none. */
  CHECK(ahci_flush(&hba, 0) == NULL && sim->d[0].flushes == 1);
  CHECK(ahci_discard(&hba, 0, 1000, 70000) == NULL);
  CHECK(sim->d[0].trimmed_from == 1000 && sim->d[0].trimmed_count == 70000);
  CHECK(ahci_discard(&hba, 2, 0, 10) == NULL && sim->d[1].trimmed_count == 0);

  /* SMART. */
  {
    uint8_t      data[512], thr[512], log[512];
    ahci_smart_t sm;
    ahci_test_entry_t t[21];
    bool         failing = false;
    CHECK(ahci_smart_read(&hba, 0, ATA_SMART_READ_DATA, 0, data) == NULL);
    CHECK(ahci_smart_read(&hba, 0, ATA_SMART_READ_THRESH, 0, thr) == NULL);
    ahci_smart_parse(data, thr, &sm);
    CHECK(sm.power_on_hours == 10000 && sm.power_cycles == 42 && sm.temperature_c == 36);
    CHECK(sm.reallocated == 3 && sm.failing && sm.running && sm.percent_left == 30);
    ahci_smart_parse(data, NULL, &sm);
    CHECK(!sm.failing);
    CHECK(ahci_smart_status(&hba, 0, &failing) == NULL && failing);
    CHECK(ahci_smart_execute(&hba, 0, 1) == NULL && sim->d[0].tests == 1);
    CHECK(ahci_smart_read(&hba, 0, ATA_SMART_READ_LOG, 6, log) == NULL);
    CHECK(ahci_test_log_parse(log, t, 21) == 2);
    CHECK(t[0].test == 1 && t[0].status == 0 && t[0].hours == 0x2720);
    CHECK(t[1].test == 2 && t[1].status == 7 && t[1].failing_lba == 1234);
    CHECK(ahci_smart_read(&hba, 2, ATA_SMART_READ_DATA, 0, data) != NULL);   /* no SMART there */
  }

  /* A drive error: the command fails, the port starts again, the next works. */
  sim->d[0].fail_next = true;
  CHECK(ahci_read(&hba, 0, 0, 8, buf) != NULL);
  CHECK(hba.port[0].errors == 1);
  CHECK(ahci_read(&hba, 0, 0, 8, buf) == NULL && memcmp(buf, sim->d[0].disc, 4096) == 0);

  /* A drive that never answers: 30 s (of the simulated clock), a COMRESET,
   * then it answers again. */
  sim->d[1].ignore = true;
  *preg(2, AHCI_PxTFD) = 0xD0;                     /* busy, as a hung drive is */
  e = ahci_read(&hba, 2, 0, 8, buf);
  CHECK(e != NULL && strstr(e, "30 s") != NULL);
  CHECK(hba.port[2].timeouts == 1);
  CHECK(ahci_read(&hba, 2, 100, 1, buf) == NULL && memcmp(buf, sim->d[1].disc + 100 * 512, 512) == 0);

  /* An ATAPI device is named and left alone. */
  ahci_port_stop(&hba, 0);
  ahci_port_stop(&hba, 2);
  sim->d[0].atapi = true;
  sim_reset(false);
  CHECK(ahci_start(&hba, &platform, false) == NULL);
  m = (ahci_memory_t){ pmem[0], (uint64_t)(uintptr_t)pmem[0] };
  e = ahci_port_start(&hba, 0, &m);
  CHECK(e != NULL && strstr(e, "ATAPI") != NULL);

  /* ATA strings. */
  {
    uint16_t w[4];
    char     s[9];
    put_string(w, "  AB C", 4);
    ahci_ata_string(w, 4, s);
    CHECK(strcmp(s, "AB C") == 0);
  }

  printf("ahcitest: %s (%d failures)\n", failures == 0 ? "all passed" : "FAILED", failures);
  return failures != 0;
}
