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

/* c.irq's silent-interrupt check on the host (15/12/2026): the real c.irq
 * against a model interrupt controller (irqs/).  Checked:
 *   - a claimed device whose driver reports IRQ_SILENT_AFTER transfers
 *     with no interrupt is logged once, in the words the brief gave;
 *   - one that has interrupted, or is not claimed, never is;
 *   - names: the kernel's, a claim's title, a driver's, and what
 *     OS_Interrupts 1 and irq_device_info give;
 *   - OS_Interrupts 0 refuses a program, and bad numbers and reasons. */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu.h"
#include "irq.h"
#include "swihandlers.h"

static cpu_t the_cpu;
static int   pending = -1;
static char  lines[16][200];
static int   nlines;
static int   failures;

cpu_t *cpu_self(void) { return &the_cpu; }
int  hal_irq_max(void) { return 64; }
int  hal_irq_source(void) { int d = pending; pending = -1; return d; }
void hal_irq_enable(int device) { (void)device; }
void hal_irq_disable(int device) { (void)device; }
void hal_irq_clear(int device) { (void)device; }

void klog(const char *format, ...)
{
  va_list a;

  va_start(a, format);
  if (nlines < 16)
    vsnprintf(lines[nlines++], sizeof lines[0], format, a);
  va_end(a);
}

static int handled(int device, void *arg) { (void)device; (void)arg; return 0; }

static void check(int ok, const char *what)
{
  if (!ok) {
    printf("irqtest: FAILED: %s\n", what);
    failures++;
  }
}

static int logged(const char *text)
{
  int n = 0;
  for (int i = 0; i < nlines; i++)
    if (strcmp(lines[i], text) == 0)
      n++;
  return n;
}

int main(void)
{
  exception_frame_t frame = { 0 };
  uint64_t          r[10], transfers;
  unsigned          flags;
  const char       *owner, *driver;
  char              buffer[64];
  swi_t             s = { &frame, r };

  irq_start();
  nlines = 0;

  /* 5: claimed, never interrupts. */
  irq_claim(5, handled, NULL);
  check(irq_device_work(5, 10, "EtherGEM") == 0, "no interrupts answered");
  check(nlines == 0, "nothing said under the threshold");
  (void)irq_device_work(5, IRQ_SILENT_AFTER, NULL);
  check(logged("EtherGEM: interrupt 5 never came after 42 transfers: polling") == 1,
        "the silent line, once, with the driver's name and the total");
  (void)irq_device_work(5, 100, "Other");
  check(nlines == 1, "said only once");
  (void)irq_device_info(5, &transfers, &flags, &owner, &driver);
  check(transfers == 142, "the transfers kept");
  check((flags & IRQ_INFO_CLAIMED) && (flags & IRQ_INFO_SILENT), "claimed and silent flags");
  check(driver != NULL && strcmp(driver, "EtherGEM") == 0, "the first driver name kept");

  /* 6: claimed, and interrupts once: never said. */
  irq_claim(6, handled, NULL);
  irq_name(6, "Kernel: tick (HAL timer)");
  pending = 6;
  irq_dispatch(&frame);
  check(irq_device_work(6, 1000, "Tick") == 1, "one interrupt answered");
  (void)irq_device_info(6, &transfers, &flags, &owner, &driver);
  check(!(flags & IRQ_INFO_SILENT) && owner != NULL && strcmp(owner, "Kernel: tick (HAL timer)") == 0,
        "an interrupting device is not silent; the kernel's name");

  /* 7: not claimed: never said. */
  (void)irq_device_work(7, 1000, "Unclaimed");
  check(nlines == 1, "an unclaimed device is not said");

  /* 8: a legacy claim's title; no driver name: the title is said. */
  irq_set_handler(8, handled, NULL);
  irq_claim_title(8, "USBDriver");
  (void)irq_device_work(8, 40, NULL);
  check(logged("USBDriver: interrupt 8 never came after 40 transfers: polling") == 1,
        "the claim's title when the driver gives no name");

  /* OS_Interrupts. */
  memset(r, 0, sizeof r);
  r[0] = 0; r[1] = 5; r[2] = 1;
  check(swi_interrupts(&s) != NULL, "Work refused to a program (EL0)");
  frame.spsr = 5;
  r[0] = 0; r[1] = 5; r[2] = 1; r[3] = 0;
  check(swi_interrupts(&s) == NULL && r[0] == 0, "Work from a module");
  r[0] = 0; r[1] = 9999;
  check(swi_interrupts(&s) != NULL, "Work refuses a bad device");
  r[0] = 1; r[1] = 8; r[2] = (uint64_t)(uintptr_t)buffer; r[3] = sizeof buffer;
  check(swi_interrupts(&s) == NULL && r[0] == 0 && r[1] == 40 && (r[2] & 7u) == 7u && r[3] == 64,
        "Read: interrupts, transfers, flags, devices");
  check(strcmp(buffer, "USBDriver") == 0 && buffer[strlen(buffer) + 1] == 0,
        "Read: the owner, then an empty driver name");
  r[0] = 1; r[1] = 5; r[2] = (uint64_t)(uintptr_t)buffer; r[3] = 4;
  check(swi_interrupts(&s) == NULL && buffer[3] == 0, "Read: a short buffer ends with a zero");
  r[0] = 2;
  check(swi_interrupts(&s) != NULL, "a bad reason");

  for (int i = 0; i < nlines; i++)
    printf("irqtest: logged: %s\n", lines[i]);
  if (failures != 0)
    return 1;
  printf("irqtest: silent interrupts: all checks passed\n");
  return 0;
}
