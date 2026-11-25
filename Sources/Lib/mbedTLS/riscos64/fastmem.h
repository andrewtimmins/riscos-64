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

/* fastmem.h: forced into every mbedTLS file (GNUmakefile).  Privileged
 * code is built -ffreestanding -fno-builtin, so GCC calls memcpy for each
 * of mbedTLS's 4- and 8-byte unaligned loads and stores (its
 * mbedtls_get_unaligned_uint32 and the rest are memcpy of a constant
 * size, written to be inlined): a function call per word in AES's rounds
 * and GCM's GHASH, which made AES-GCM run at 1 to 3 MB/s on a Pi 3.
 * Through the builtins, a constant size is inlined and anything else
 * still calls KernelLib's. */

#ifndef RISCOS64_FASTMEM_H
#define RISCOS64_FASTMEM_H

#include <string.h>

#define memcpy(d, s, n) __builtin_memcpy((d), (s), (n))
#define memset(d, c, n) __builtin_memset((d), (c), (n))

#endif
