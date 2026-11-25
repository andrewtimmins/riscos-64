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

/* sys/auxv.h for mbedTLS in modules: getauxval(AT_HWCAP) gives the
 * kernel's HWCAP bits (OS_SIMD 3, through KernelLib h.simd), so that
 * mbedTLS's detection of the Cryptography Extension is real: the Pi 3's
 * BCM2837 (Cortex-A53) has none, the RK3399's A53s and A72s have it.
 * Seen by aesce.c through its Linux branch (built -D__linux__) and by
 * sha256.c and sha512.c (built -include sys/auxv.h). */

#ifndef riscos64_sys_auxv_h
#define riscos64_sys_auxv_h

#include <stdint.h>

#include "simd.h"

#define AT_HWCAP     16
#define AT_HWCAP2    26
#define HWCAP_ASIMD  (1 << 1)
#define HWCAP_AES    (1 << 3)
#define HWCAP_PMULL  (1 << 4)
#define HWCAP_SHA2   (1 << 6)
#define HWCAP_SHA512 (1 << 21)

static inline unsigned long getauxval(unsigned long type)
{
  return type == AT_HWCAP ? (unsigned long)_kernel_simd_features() : 0;
}

#endif
