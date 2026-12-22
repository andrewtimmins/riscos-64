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

/* bustest: c.bus against a simulated root port and devices behind it. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bus.h"

static int failures;

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* A function's configuration space, with BAR masks: a write of all ones
 * to a BAR reads back its mask. */
typedef struct {
  bool     present;
  uint8_t  space[4096];
  uint32_t bar_mask[6];
  bool     sizing[6];
} sim_fn_t;

static sim_fn_t root, dev[8];
static int      refused_reads;      /* reads of something the host must refuse */

static sim_fn_t *find(unsigned bus, unsigned devfn)
{
  if (bus == 0 && devfn == 0)
    return &root;
  if (bus == 1 && (devfn >> 3) == 0)
    return &dev[devfn & 7u];
  return NULL;
}

static bool sim_read(void *ctx, unsigned bus, unsigned devfn, unsigned where, unsigned size,
                     uint32_t *v)
{
  sim_fn_t *f = find(bus, devfn);
  uint32_t  w;

  (void)ctx;
  if (bus == 1 && (devfn >> 3) != 0) {
    refused_reads++;
    return false;
  }
  if (f == NULL || !f->present) {
    *v = size == 4 ? 0xFFFFFFFFu : size == 2 ? 0xFFFFu : 0xFFu;
    return true;
  }
  memcpy(&w, f->space + (where & ~3u), 4);
  for (int i = 0; i < 6; i++)
    if ((where & ~3u) == 0x10u + 4u * (unsigned)i && f->sizing[i])
      w = f->bar_mask[i];
  w >>= 8u * (where & 3u);
  *v = size == 4 ? w : size == 2 ? (w & 0xFFFFu) : (w & 0xFFu);
  return true;
}

static bool sim_write(void *ctx, unsigned bus, unsigned devfn, unsigned where, unsigned size,
                      uint32_t v)
{
  sim_fn_t *f = find(bus, devfn);

  (void)ctx;
  if (f == NULL || !f->present)
    return true;
  for (int i = 0; i < ((f->space[0x0E] & 0x7Fu) == 0 ? 6 : 2); i++)
    if (where == 0x10u + 4u * (unsigned)i && size == 4) {
      f->sizing[i] = v == 0xFFFFFFFFu;
      if (f->sizing[i])
        return true;
      v &= f->bar_mask[i] | (f->bar_mask[i] == 0 ? 0 : 0xFu);
    }
  memcpy(f->space + where, &v, size);
  return true;
}

static void put16(sim_fn_t *f, unsigned at, uint16_t v) { memcpy(f->space + at, &v, 2); }
static void put32(sim_fn_t *f, unsigned at, uint32_t v) { memcpy(f->space + at, &v, 4); }
static uint32_t get32(sim_fn_t *f, unsigned at) { uint32_t v; memcpy(&v, f->space + at, 4); return v; }

static void setup(void)
{
  memset(&root, 0, sizeof root);
  memset(dev, 0, sizeof dev);
  root.present = true;
  put16(&root, 0, 0x1D87);
  put16(&root, 2, 0x0100);
  put32(&root, 8, 0x06040000u);
  root.space[0x0E] = 1;
  /* An NVMe controller: BAR0 64-bit, 16 KB, non-prefetchable; INTA. */
  dev[0].present = true;
  put16(&dev[0], 0, 0x144D);
  put16(&dev[0], 2, 0xA808);
  put32(&dev[0], 8, 0x01080200u | 0x01);
  put32(&dev[0], 0x2C, 0xA801144Du);
  dev[0].space[0x3D] = 1;
  dev[0].bar_mask[0] = 0xFFFFC004u;      /* 16 KB, 64-bit memory */
  dev[0].bar_mask[1] = 0xFFFFFFFFu;
  put32(&dev[0], 0x10, 0x4u);
}

int main(void)
{
  static pci_bus_t b;
  pci_host_t h = { sim_read, sim_write, NULL, 0xFA000000u, 0x1E00000u, 0xFBE00000u, 0x100000u, 82, 0, 0, false };
  uint32_t v;

  /* 1. Root port and one NVMe drive. */
  setup();
  CHECK(pci_scan(&b, &h) == 2);
  CHECK(b.fn[0].vendor == 0x1D87 && b.fn[0].header == 1);
  CHECK(b.fn[1].vendor == 0x144D && b.fn[1].device == 0xA808);
  CHECK(b.fn[1].class_code == 0x010802u && b.fn[1].revision == 1);
  CHECK(b.fn[1].subvendor == 0x144D && b.fn[1].subdevice == 0xA801);
  CHECK(b.fn[1].bar[0].size == 16384 && (b.fn[1].bar[0].flags & PCI_BAR_64) != 0);
  CHECK(b.fn[1].bar[0].address == 0xFA000000u);
  CHECK((get32(&dev[0], 0x10) & ~0xFu) == 0xFA000000u && get32(&dev[0], 0x14) == 0);
  CHECK((dev[0].space[4] & 2u) != 0);                 /* memory decoding on */
  CHECK((dev[0].space[4] & 4u) == 0);                 /* bus mastering left to the driver */
  CHECK(b.fn[1].interrupt_pin == 1 && b.fn[1].parent == 1);
  CHECK(root.space[0x19] == 1 && root.space[0x1A] == 1);
  CHECK(get32(&root, 0x20) == 0xFBD0FA00u);           /* window &FA000000-&FBDFFFFF */
  CHECK((root.space[4] & 6u) == 6u);
  CHECK(refused_reads == 0);
  CHECK(pci_find_class(&b, 0, 0x010802u, 0xFFFFFFu) == 2);
  CHECK(pci_find_class(&b, 2, 0x010802u, 0xFFFFFFu) == 0);
  CHECK(pci_find_id(&b, 0, 0x144D, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu) == 2);
  CHECK(pci_find_location(&b, 1, 0) == 2);
  CHECK(pci_config_read(&b, 2, 0, 4, &v) && v == 0xA808144Du);
  CHECK(pci_config_read(&b, 0, (1u << 16) | (0u << 8) | 0x0A, 2, &v) && v == 0x0108);
  CHECK(!pci_config_read(&b, 2, 1, 2, &v));            /* misaligned */
  CHECK(!pci_config_read(&b, 3, 0, 4, &v));            /* no such handle */
  CHECK(strcmp(pci_class_name(0x010802u), "NVMe controller") == 0);

  /* 2. Two 32-bit BARs and a prefetchable one: aligned by size. */
  setup();
  dev[0].bar_mask[0] = 0xFFFFF000u;      /* 4 KB */
  dev[0].bar_mask[1] = 0xFFF00008u;      /* 1 MB prefetchable */
  put32(&dev[0], 0x10, 0);
  put32(&dev[0], 0x14, 8);
  CHECK(pci_scan(&b, &h) == 2);
  CHECK(b.fn[1].bar[0].address == 0xFA000000u && b.fn[1].bar[0].size == 4096);
  CHECK(b.fn[1].bar[1].address == 0xFA100000u && b.fn[1].bar[1].size == 0x100000u);
  CHECK((b.fn[1].bar[1].flags & PCI_BAR_PREFETCH) != 0);

  /* 3. A BAR larger than the window is not placed; decoding stays off. */
  setup();
  dev[0].bar_mask[0] = 0xF0000000u;      /* 256 MB */
  put32(&dev[0], 0x10, 0);
  CHECK(pci_scan(&b, &h) == 2);
  CHECK(b.fn[1].bar[0].address == 0 && b.fn[1].bar[0].size == 0x10000000u);
  CHECK((dev[0].space[4] & 2u) == 0);

  /* 4. Nothing in the slot. */
  setup();
  dev[0].present = false;
  CHECK(pci_scan(&b, &h) == 1);
  CHECK(strstr(b.report, "nothing on bus 1") != NULL);

  /* 5. A multi-function device: all eight functions looked at. */
  setup();
  dev[0].space[0x0E] = 0x80;
  dev[3] = dev[0];
  dev[3].space[0x0E] = 0;
  CHECK(pci_scan(&b, &h) == 3);
  CHECK(b.fn[2].devfn == 3);
  CHECK(refused_reads == 0);

  /* 6. The Pi 5's pcie1 (Doc.Plans.Pi5PCIe 4.4): window PCI &8000_0000
   * at CPU &1B_8000_0000, BARs largest first.  BAR 0 4 KB, BAR 1 1 MB
   * prefetchable, BAR 2 64 KB: BAR 1 first, then BAR 2, then BAR 0. */
  {
    pci_host_t pi5 = { sim_read, sim_write, NULL, 0x80000000u, 0x80000000u, 0, 0, 251,
                       0x1B80000000ull, 0x1000000000ull, true };
    setup();
    dev[0].bar_mask[0] = 0xFFFFF000u;
    dev[0].bar_mask[1] = 0xFFF00008u;
    dev[0].bar_mask[2] = 0xFFFF0000u;
    put32(&dev[0], 0x10, 0);
    put32(&dev[0], 0x14, 8);
    put32(&dev[0], 0x18, 0);
    CHECK(pci_scan(&b, &pi5) == 2);
    CHECK(b.fn[1].bar[1].address == 0x80000000u && (b.fn[1].bar[1].flags & PCI_BAR_PLACED));
    CHECK(b.fn[1].bar[2].address == 0x80100000u && (b.fn[1].bar[2].flags & PCI_BAR_PLACED));
    CHECK(b.fn[1].bar[0].address == 0x80110000u && (b.fn[1].bar[0].flags & PCI_BAR_PLACED));
    CHECK(get32(&dev[0], 0x14) == (0x80000000u | 8u));
    CHECK(pci_cpu_address(&pi5, b.fn[1].bar[1].address) == 0x1B80000000ull);
    CHECK(pci_cpu_address(&h, 0xFA000000u) == 0xFA000000u);   /* the Pinebook: the same */
    CHECK((dev[0].space[4] & 2u) != 0);
  }

  /* 7. Placed is a flag, not a non-zero address. */
  setup();
  CHECK(pci_scan(&b, &h) == 2);
  CHECK((b.fn[1].bar[0].flags & PCI_BAR_PLACED) != 0);
  dev[0].bar_mask[0] = 0xF0000000u;
  dev[0].bar_mask[1] = 0;
  put32(&dev[0], 0x10, 0);
  CHECK(pci_scan(&b, &h) == 2 && (b.fn[1].bar[0].flags & PCI_BAR_PLACED) == 0);

  /* 8. A slot power cycle (pci_restore, 22/12/2026): the device comes back
   * with its configuration space at reset values and the root port's
   * bus numbers and window gone; each is put back where the scan placed
   * it, decoding on, bus mastering still the driver's.  A different
   * device, or none, is refused. */
  {
    pci_host_t pi5 = { sim_read, sim_write, NULL, 0x80000000u, 0x80000000u, 0, 0, 251,
                       0x1B80000000ull, 0x1000000000ull, true };
    uint32_t   bar0, bar1, window;
    setup();
    CHECK(pci_scan(&b, &pi5) == 2);
    dev[0].space[4] |= 4u;                       /* the driver turned mastering on */
    bar0 = get32(&dev[0], 0x10);
    bar1 = get32(&dev[0], 0x14);
    window = get32(&root, 0x20);
    put32(&dev[0], 0x10, 0x4u);                  /* power-on values */
    put32(&dev[0], 0x14, 0);
    put16(&dev[0], 4, 0);
    put32(&root, 0x18, 0);
    put32(&root, 0x20, 0);
    put16(&root, 4, 0);
    CHECK(pci_restore(&b) == NULL);
    CHECK(get32(&dev[0], 0x10) == bar0 && get32(&dev[0], 0x14) == bar1);
    CHECK((dev[0].space[4] & 2u) != 0 && (dev[0].space[4] & 4u) == 0);
    CHECK(root.space[0x19] == 1 && root.space[0x1A] == 1 && get32(&root, 0x20) == window);
    CHECK((root.space[4] & 6u) == 6u);
    put16(&dev[0], 2, 0x1234);
    CHECK(pci_restore(&b) != NULL && strstr(pci_restore(&b), "different") != NULL);
    dev[0].present = false;
    CHECK(pci_restore(&b) != NULL && strstr(pci_restore(&b), "nothing") != NULL);
  }

  if (failures == 0)
    printf("bustest: all passed\n");
  return failures == 0 ? 0 : 1;
}
