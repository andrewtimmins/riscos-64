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

/* The host test of c.bmu: Portable's BMU SWIs against a fake HAL_BMU. */

#include <stdio.h>
#include <string.h>

#include "bmu.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

static bool     has_bmu = true, gauge = true, power_off_works = false;
static intptr_t keys;
static unsigned power_offs;

static intptr_t fake_hal(uintptr_t reason, uintptr_t a2, uintptr_t a3)
{
  switch (reason) {
  case 0:
    if (!has_bmu)
      return 0;
    ((uint32_t *)a2)[0] = 1;            /* PortableBMUDF_System */
    ((uint32_t *)a2)[1] = 0x1EF;
    ((uint32_t *)a2)[2] = 10000;
    return 1;
  case 1: {
    bmu_var_t *v = (bmu_var_t *)a3;
    for (uintptr_t i = 0; i < a2; i++) {
      v[i].result = PortableBMUR_Success;
      switch (v[i].var) {
      case PortableBMUV_BatteryPercentRemaining:
        if (gauge)
          v[i].value = 73;
        else
          v[i].result = PortableBMUR_Unknown;
        break;
      case PortableBMUV_Voltage:
        v[i].value = 3912;
        break;
      case 99:
        v[i].result = PortableBMUR_Unsupported;
        break;
      case 98:
        v[i].result = PortableBMUR_Busy;
        break;
      default:
        v[i].value = 0;
      }
    }
    return 1;
  }
  case 2:
    power_offs++;
    return power_off_works ? 1 : 0;
  case 3:
    return keys;
  }
  return -1;
}

int main(void)
{
  int32_t  index, value;
  uint32_t flags, mask;

  has_bmu = false;
  check(!bmu_init(fake_hal), "no BMU in the HAL: none");
  index = -1;
  check(bmu_enumerate(&index, 0, &flags, &mask) == BMU_BAD_BMU, "enumerating none is an error");
  has_bmu = true;
  check(bmu_init(fake_hal), "the HAL's BMU found");

  index = -1;
  check(bmu_enumerate(&index, 0, &flags, &mask) == BMU_OK && index == 0 && flags == 1 &&
        mask == 0x1EF, "enumeration starts at BMU 0, the system's");
  check(bmu_enumerate(&index, 0, &flags, &mask) == BMU_OK && index == 1, "then BMU 1");
  check(bmu_enumerate(&index, 0, &flags, &mask) == BMU_OK && index == -1, "then the end");
  index = 5;
  check(bmu_enumerate(&index, 0, &flags, &mask) == BMU_BAD_BMU, "an index past the end");
  index = -1;
  check(bmu_enumerate(&index, 1, &flags, &mask) == BMU_BAD_FLAGS, "reserved flags refused");

  check(bmu_read_var(PortableBMUV_BatteryPercentRemaining, &value) == BMU_OK && value == 73,
        "percent remaining from BMU 0");
  check(bmu_read_var((1u << 24) | PortableBMUV_Voltage, &value) == BMU_OK && value == 3912,
        "the voltage from BMU 1, the same battery");
  check(bmu_read_var((2u << 24) | PortableBMUV_Voltage, &value) == BMU_BAD_BMU, "BMU 2 is not there");
  gauge = false;
  check(bmu_read_var(PortableBMUV_BatteryPercentRemaining, &value) == BMU_OK && value == -1,
        "a value not known reads -1");
  check(bmu_read_var(99, &value) == BMU_BAD_VAR, "an unsupported variable is Bad BMU variable");
  check(bmu_read_var(98, &value) == BMU_BUSY, "busy is BMU is busy");

  check(bmu_command(2) == BMU_BAD_CMD, "only RemovePower is a command");
  check(bmu_command(PortableBMUC_RemovePower) == BMU_FAULT && power_offs == 1,
        "RemovePower asks the HAL, a fault if it could not");

  keys = 1;                             /* held through start-up */
  check(!bmu_power_key_pressed(), "a key held at start is not a press");
  check(!bmu_power_key_pressed(), "nor while it stays held");
  keys = 0;
  check(!bmu_power_key_pressed(), "released");
  keys = 1;
  check(bmu_power_key_pressed(), "pressed: once");
  check(!bmu_power_key_pressed(), "not again while held");
  keys = -1;
  check(!bmu_power_key_pressed(), "unknown keys are no press");

  printf("bmutest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
