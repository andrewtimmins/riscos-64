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

/* tracetest: c.rkbtrace on the host: RKBoot's step word and log lines,
 * kept across an unfinished run, and the HAL's report of them, which
 * clears both (h.rkbtrace). */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "rk3399.h"
#include "rkbtrace.h"

uintptr_t rk_peripherals;
extern uintptr_t rkbtrace_at;

static int  failures;
static char logged[8192];

#define CHECK(c)                                                                \
  do {                                                                          \
    if (!(c)) {                                                                 \
      printf("tracetest: FAILED line %d: %s\n", __LINE__, #c);                 \
      failures++;                                                               \
    }                                                                           \
  } while (0)

void hlog(const char *format, ...)
{
  va_list ap;
  size_t  n = strlen(logged);
  va_start(ap, format);
  vsnprintf(logged + n, sizeof logged - n, format, ap);
  va_end(ap);
  n = strlen(logged);
  if (n + 1 < sizeof logged)
    logged[n] = '\n', logged[n + 1] = 0;
}

static uint32_t os_reg1(void) { return rk_read(RK_PMUGRF + RK_PMUGRF_OS_REG1); }

int main(void)
{
  static uint8_t trace_mem[RKBTRACE_SIZE];
  /* The peripherals' 128 MB (only PMUGRF's page is touched), and DRAM's
   * trace area, both as host memory. */
  rk_peripherals = (uintptr_t)calloc(1, 0x08000000u);
  rkbtrace_at = (uintptr_t)trace_mem;
  memset(trace_mem, 0xA5, sizeof trace_mem);     /* what DRAM held */

  /* Nothing written before RKBoot turns it on (the HAL's freshvideo). */
  rkbtrace_step(RKB_STEP_VOP_RESET);
  CHECK(os_reg1() == 0);

  /* An RKBoot that stops in the VOP's reset. */
  rkbtrace_begin(false);
  rkbtrace_step(RKB_STEP_START);
  rkbtrace_line("[    0.400000] RKBoot: RKBoot 0.01: started");
  rkbtrace_step(RKB_STEP_VOP_RESET);
  rkbtrace_line("[    0.500000] RKBoot: panel: VOP little reset");
  CHECK(os_reg1() == 0x524B4224u);

  /* The next RKBoot, from the FIT, keeps the lines (it goes to U-Boot). */
  rkbtrace_begin((os_reg1() & RKBTRACE_MASK) == RKBTRACE_WORD);
  rkbtrace_line("[    0.400000] RKBoot: the last RKBoot stopped at step &24");
  rkbtrace_step(RKB_STEP_TO_UBOOT);
  rkbtrace_done();
  CHECK(os_reg1() == 0);

  /* The HAL's entry: the lines into its log, then gone. */
  rkbtrace_report();
  CHECK(strstr(logged, "RKBoot's own log") != NULL && strstr(logged, "2 runs") != NULL);
  CHECK(strstr(logged, "  | [    0.500000] RKBoot: panel: VOP little reset") != NULL);
  CHECK(strstr(logged, "stopped at step &24") != NULL);
  logged[0] = 0;
  rkbtrace_report();
  CHECK(logged[0] == 0);                          /* nothing the second time */

  /* A word left with no lines (DRAM lost them): the step alone. */
  rk_write(RK_PMUGRF + RK_PMUGRF_OS_REG1, 0x524B4224u);
  rkbtrace_report();
  CHECK(strstr(logged, "last step &24, the VOP's reset") != NULL && os_reg1() == 0);
  CHECK(strcmp(rkbtrace_step_name(0x47), "started (RKBoot 0.01, which wrote no steps)") == 0);
  /* Run 2 (22/12 20:14) stopped at &12; each power write now has its own. */
  CHECK(strcmp(rkbtrace_step_name(0x12), "the GPIO rails on, the RK808 being read (I2C0)") == 0);
  CHECK(strcmp(rkbtrace_step_name(0x53), "the RK808's DCDC_EN read (I2C0's first transfer)") == 0);
  CHECK(strcmp(rkbtrace_step_name(0x5A), "LDO8's ON_VSEL (&49) read and set") == 0);
  CHECK(strcmp(rkbtrace_step_name(0x65), "LDO8's SLP_VSEL (&4A) read and set") == 0);
  for (unsigned st = 0x50; st <= 0x66; st++)
    CHECK(strcmp(rkbtrace_step_name(st), "a step this HAL does not know") != 0);

  /* A full trace stops at its end, never past it. */
  rkbtrace_begin(false);
  for (int i = 0; i < 2000; i++)
    rkbtrace_line("[    1.000000] RKBoot: a line of the log, long enough to fill the trace");
  CHECK(((uint32_t *)trace_mem)[1] <= RKBTRACE_SIZE - 16u);

  printf("tracetest: the step word, the lines kept across an unfinished run, the HAL's report "
         "and clearing: %s\n", failures == 0 ? "all passed" : "FAILED");
  return failures == 0 ? 0 : 1;
}
