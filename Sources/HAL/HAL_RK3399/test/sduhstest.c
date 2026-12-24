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

/* sduhstest: c.sduhs on the host, against a model of the Pinebook Pro's SD
 * slot: the card's power pin (GPIO0_A1), vcc_sdio (the RK808's LDO4 over
 * I2C), the pads' voltage (GRF_IO_VSEL) and GRF_SOC_CON7, with GRF writes
 * masked by their upper half as the hardware's are.  Two threads are two
 * CPUs: the SD driver's bring-up asks for a power cycle (POWER) on one
 * while HAL_Reset runs SAFE and sduhs_reset_ready on the other, and the
 * slot is read at the moment the PSCI reset would come.  24/12/2026: two
 * restarts out of release 8 stopped in the BootROM until the power went;
 * with the 23/12 code a cycle still under way leaves the card unpowered at
 * that moment (-DSDUHS_OLD: c.sduhs as release 8 had it, which has no
 * sduhs_reset_ready). */

#define _DEFAULT_SOURCE
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "board.h"
#include "halapi.h"

board_t board;
extern hal_storage_control_fn HAL_StorageControl;
#ifdef SDUHS_OLD
static void sduhs_reset_ready(void) {}
#else
void sduhs_reset_ready(void);
#endif

static int failures, checks;
#define CHECK(c, what)                                                           \
  do {                                                                           \
    checks++;                                                                    \
    if (!(c)) {                                                                  \
      printf("sduhstest: FAILED line %d: %s (%s)\n", __LINE__, what, #c);        \
      failures++;                                                                \
    }                                                                            \
  } while (0)

#define GPIO0_DR      0xFF720000u
#define GPIO0_DDR     0xFF720004u
#define GPIO0_EXT     0xFF720050u
#define PMUGRF_GPIO0A 0xFF320000u
#define GRF_IO_VSEL   (0xFF770000u + 0xE640u)
#define GRF_SOC_CON7  (0xFF770000u + 0xE21Cu)
#define VMMC_BIT      (1u << 1)

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
  uint32_t addr[64], value[64];
  unsigned n;
  uint8_t  ldo4_vsel, ldo_en;
  unsigned cycles_started;
} m;

static uint32_t *reg(uint32_t a)
{
  for (unsigned i = 0; i < m.n; i++)
    if (m.addr[i] == a)
      return &m.value[i];
  m.addr[m.n] = a;
  m.value[m.n] = 0;
  return &m.value[m.n++];
}

static bool masked(uint32_t a)
{
  return (a >= 0xFF770000u && a < 0xFF780000u) || (a >= 0xFF760000u && a < 0xFF770000u) ||
         (a >= 0xFF320000u && a < 0xFF330000u);
}

uint32_t rk_read(uint32_t a)
{
  pthread_mutex_lock(&lock);
  uint32_t v = *reg(a);
  pthread_mutex_unlock(&lock);
  return v;
}

void rk_write(uint32_t a, uint32_t v)
{
  pthread_mutex_lock(&lock);
  uint32_t *r = reg(a);
  if (masked(a))
    *r = (*r & ~(v >> 16)) | (v & (v >> 16) & 0xFFFFu);
  else {
    if (a == GPIO0_DR && (*r & VMMC_BIT) != 0 && (v & VMMC_BIT) == 0)
      m.cycles_started++;
    *r = v;
  }
  pthread_mutex_unlock(&lock);
}

int rk_iic_reg_read(unsigned bus, unsigned addr, unsigned r, uint8_t *value)
{
  (void)bus, (void)addr;
  pthread_mutex_lock(&lock);
  *value = r == 0x41u ? m.ldo4_vsel : r == 0x24u ? m.ldo_en : 0;
  pthread_mutex_unlock(&lock);
  return HAL_IICStatus_Completed;
}

int rk_iic_reg_write(unsigned bus, unsigned addr, unsigned r, uint8_t value)
{
  (void)bus, (void)addr;
  pthread_mutex_lock(&lock);
  if (r == 0x41u)
    m.ldo4_vsel = value;
  else if (r == 0x24u)
    m.ldo_en = value;
  pthread_mutex_unlock(&lock);
  return HAL_IICStatus_Completed;
}

uint32_t rk_cru_pll_hz(uint32_t base)
{
  return base == 0x80u ? 594000000u : 800000000u;
}

/* A microsecond of the HAL's is 20 ns here: a 300 ms cycle takes 6 ms. */
void HAL_CounterDelay(unsigned us)
{
  usleep(us / 50u + 1u);
}

void hlog(const char *format, ...)
{
  va_list ap;
  va_start(ap, format);
  if (getenv("SDUHS_LOG") != NULL) {
    vprintf(format, ap);
    putchar('\n');
  }
  va_end(ap);
}

static bool card_powered(void)
{
  return (rk_read(GPIO0_DR) & VMMC_BIT) != 0 && (m.ldo_en & (1u << 3)) != 0;
}

/* The slot as U-Boot left it, then the driver's 1.8 V switch. */
static void start(void)
{
  memset(&m, 0, sizeof m);
  strcpy(board.compatible, "pine64,pinebook-pro");
  rk_write(PMUGRF_GPIO0A, 0x000C0000u);          /* GPIO0_A1 a GPIO */
  rk_write(GPIO0_DDR, VMMC_BIT);
  rk_write(GPIO0_DR, VMMC_BIT);
  rk_write(GRF_SOC_CON7, 0x18001800u);           /* force_jtag on, as at reset */
  m.ldo4_vsel = 12u;                              /* 3.0 V */
  m.ldo_en = 0x0Fu;
  m.cycles_started = 0;
}

static void *driver_cycle(void *arg)
{
  intptr_t *r = arg;
  *r = HAL_StorageControl(0, HAL_SDCTL_POWER, 0, NULL);
  return NULL;
}

/* One CPU's POWER under way (the card's power off) when another runs
 * HAL_Reset's first steps; the slot read where the PSCI reset would come.
 * Returns whether the card was powered then. */
static bool reset_during_cycle(bool low, intptr_t *driver_r, unsigned *cycles_after)
{
  pthread_t t;
  bool powered;

  start();
  if (low)
    CHECK(HAL_StorageControl(0, HAL_SDCTL_VOLTAGE, 1800, NULL) == 1, "1.8 V");
  pthread_create(&t, NULL, driver_cycle, driver_r);
  while (rk_read(GPIO0_DR) & VMMC_BIT)          /* the driver's cycle has the power off */
    usleep(100);
  (void)HAL_StorageControl(0, HAL_SDCTL_SAFE, 0, NULL);
  sduhs_reset_ready();
  powered = card_powered();                     /* the PSCI reset comes here */
  pthread_join(t, NULL);
  *cycles_after = m.cycles_started;
  return powered;
}

/* c.sduhs keeps its state (SAFE has run, the boot went to 1.8 V) as the
 * HAL does for the boot: each case in a process of its own. */
static void scenario_33(void)
{
  intptr_t r = 0;
  unsigned cycles;
  bool     powered = reset_during_cycle(false, &r, &cycles);

  /* A boot that stayed at 3.3 V (default or high speed): SAFE does no
   * cycle of its own, so a driver's cycle under way is the only one. */
  printf("sduhstest: 3.3 V boot, a driver's cycle under way: card %s at the reset\n",
         powered ? "powered" : "UNPOWERED");
  CHECK(powered, "3.3 V: the card powered at the reset");
}

static void scenario_18(void)
{
  intptr_t r = 0;
  unsigned cycles;
  bool     powered = reset_during_cycle(true, &r, &cycles);

  /* A 1.8 V boot (SDR50, SDR104): SAFE's cycle and the driver's. */
  printf("sduhstest: 1.8 V boot, a driver's cycle under way: card %s at the reset, "
         "pads %s, LDO4 code %u\n", powered ? "powered" : "UNPOWERED",
         (rk_read(GRF_IO_VSEL) & 4u) != 0 ? "1.8 V" : "3.3 V", (unsigned)(m.ldo4_vsel & 0x1Fu));
  CHECK(powered, "1.8 V: the card powered at the reset");
  CHECK((rk_read(GRF_IO_VSEL) & 4u) == 0 && (m.ldo4_vsel & 0x1Fu) == 12u,
        "1.8 V: pads and LDO4 back at 3.3 V signalling");
#ifndef SDUHS_OLD
  CHECK((rk_read(GRF_SOC_CON7) & (1u << 12)) != 0, "force_jtag as at reset");
  {
    unsigned before = m.cycles_started;
    CHECK(HAL_StorageControl(0, HAL_SDCTL_POWER, 0, NULL) == 0 && m.cycles_started == before &&
          card_powered(), "POWER after SAFE: refused, the card left powered");
    CHECK(HAL_StorageControl(0, HAL_SDCTL_VOLTAGE, 1800, NULL) == 0 &&
          (rk_read(GRF_IO_VSEL) & 4u) == 0, "1.8 V after SAFE: refused");
  }
  /* LDO4 and the power pin left off by something else: put back on. */
  m.ldo_en &= (uint8_t)~(1u << 3);
  rk_write(GPIO0_DR, 0);
  sduhs_reset_ready();
  CHECK(card_powered(), "reset_ready: vmmc and LDO4 put back on");
#endif
}

/* The order the board most likely met: SAFE's own cycle (a 1.8 V boot)
 * cuts the card's power, a transfer on another CPU fails for it, and the
 * driver's bring-up asks for a cycle of its own 200 ms later, while
 * SAFE's is still under way; HAL_Reset goes on to the reset. */
static void *driver_after_safe(void *arg)
{
  intptr_t *r = arg;
  while (rk_read(GPIO0_DR) & VMMC_BIT)
    usleep(100);
  HAL_CounterDelay(200000);              /* the transfer's timeout: 200 ms */
  *r = HAL_StorageControl(0, HAL_SDCTL_POWER, 0, NULL);
  return NULL;
}

static void scenario_safe_first(void)
{
  pthread_t t;
  intptr_t  r = 0;
  bool      powered;

  start();
  CHECK(HAL_StorageControl(0, HAL_SDCTL_VOLTAGE, 1800, NULL) == 1, "1.8 V");
  pthread_create(&t, NULL, driver_after_safe, &r);
  (void)HAL_StorageControl(0, HAL_SDCTL_SAFE, 0, NULL);
  sduhs_reset_ready();
  powered = card_powered();
  pthread_join(t, NULL);
  printf("sduhstest: 1.8 V boot, the driver's cycle asked during SAFE's: card %s at the "
         "reset, %u power cycles begun\n", powered ? "powered" : "UNPOWERED", m.cycles_started);
  CHECK(powered, "SAFE first: the card powered at the reset");
}

static void scenario_other(void)
{
#ifndef SDUHS_OLD
  start();
  strcpy(board.compatible, "radxa,rockpi4");
  rk_write(GPIO0_DR, 0);
  sduhs_reset_ready();
  CHECK((rk_read(GPIO0_DR) & VMMC_BIT) == 0, "not a Pinebook: left alone");
#endif
}

int main(void)
{
  void (*cases[])(void) = { scenario_33, scenario_18, scenario_safe_first, scenario_other };
  int bad = 0;

  for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    int   st = 0;
    pid_t p;

    fflush(stdout);
    p = fork();
    if (p == 0) {
      cases[i]();
      printf("sduhstest: case %u: %d checks, %d failed\n", i + 1, checks, failures);
      fflush(stdout);
      _exit(failures != 0);
    }
    if (p < 0 || waitpid(p, &st, 0) != p || !WIFEXITED(st) || WEXITSTATUS(st) != 0)
      bad++;
  }
  printf("sduhstest: %s\n", bad == 0 ? "all cases passed" : "FAILED");
  return bad != 0;
}
