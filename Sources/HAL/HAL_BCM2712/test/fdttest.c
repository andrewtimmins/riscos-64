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

/* fdttest: HAL_BCM2712's c.fdt run over a real Pi 5 device tree, as the
 * firmware ships it (Tools.pi5.firmware), checking every value the HAL takes
 * from it against Linux's bcm2712.dtsi and bcm2712-rpi-5-b.dts (the numbers
 * here are those sources', not the reader's).  The firmware fills /memory
 * in at boot; the shipped tree has its placeholder, &28000000 bytes.
 *
 *   fdttest <tree.dtb> <uart10's SPI>     (121 on C1, 120 on D0) */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bcm2712.h"

uintptr_t soc_peri;
uint64_t  soc_peri_phys;
uint64_t  soc_peri_size;

static unsigned checks, failed;

#define CHECK(what, cond)                                                     \
  do {                                                                        \
    checks++;                                                                 \
    if (!(cond)) {                                                            \
      failed++;                                                               \
      printf("FAIL: %s\n", what);                                             \
    }                                                                         \
  } while (0)

int main(int argc, char **argv)
{
  static uint8_t tree[0x200000] __attribute__((aligned(8)));
  board_t        b;
  FILE          *f;
  size_t         n;
  unsigned       spi;

  if (argc != 3)
    return 2;
  spi = (unsigned)atoi(argv[2]);
  f = fopen(argv[1], "rb");
  if (f == NULL) {
    perror(argv[1]);
    return 2;
  }
  n = fread(tree, 1, sizeof tree, f);
  fclose(f);
  (void)n;

  memset(&b, 0, sizeof b);
  b.uart = BCM2712_DEBUG_UART;
  CHECK("the tree is read", fdt_read((uint64_t)(uintptr_t)tree, &b));
  CHECK("model", strcmp(b.model, "Raspberry Pi 5") == 0);
  CHECK("compatible", strcmp(b.compatible, "raspberrypi,5-model-b") == 0);
  CHECK("four CPUs", b.cpus == 4);
  CHECK("MPIDRs &000 &100 &200 &300", b.cpu_mpidr[0] == 0 && b.cpu_mpidr[1] == 0x100 &&
                                      b.cpu_mpidr[2] == 0x200 && b.cpu_mpidr[3] == 0x300);
  CHECK("PSCI by SMC", !b.psci_hvc);
  CHECK("GIC-400 is a GICv2", b.gic_version == 2);
  CHECK("GICD &10_7FFF9000 through soc's ranges", b.gicd == 0x107FFF9000ull);
  CHECK("GICC &10_7FFFA000", b.gicr_or_gicc == 0x107FFFA000ull);
  CHECK("physical timer INTID 30 (PPI 14)", b.ppi_cntp == 30);
  CHECK("virtual timer INTID 27 (PPI 11)", b.ppi_cntv == 27);
  CHECK("uart10 found at &10_7D001000", b.uart_in_tree);
  CHECK("uart10's interrupt", b.uart_intid == 32u + spi);
  CHECK("RP1's six PL011s are not CPU addresses", b.pl011s == 1);
  CHECK("RP1 is described", b.rp1_seen);
  CHECK("pcie1 max-link-speed is 2 (c.pcie's target)", b.pcie_gen[1] == 2);
  CHECK("pcie2 max-link-speed is 2", b.pcie_gen[2] == 2);
  CHECK("memory: the placeholder bank", b.banks == 1 && b.bank[0].start == 0 &&
                                        b.bank[0].end == 0x28000000ull);
  CHECK("reserved-memory atf@0, 512 KB", b.reserved >= 1 && b.reserve[0].start == 0 &&
                                          b.reserve[0].end == 0x80000ull);
  CHECK("the CMA pool (reusable) is not reserved", b.reserved == 1);
  CHECK("bootargs read", strstr(b.bootargs, "coherent_pool") != NULL);

  printf("fdttest %s: %u checks, %u failed (uart10 SPI %u, %u PL011, GICD &%llX)\n",
         strrchr(argv[1], '/') ? strrchr(argv[1], '/') + 1 : argv[1], checks, failed, spi,
         b.pl011s, (unsigned long long)b.gicd);
  return failed != 0;
}
