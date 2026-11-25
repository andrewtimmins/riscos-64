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

/* threading_alt.h: mbedTLS's mutex (MBEDTLS_THREADING_ALT) as KernelLib's
 * mtx_t; riscos64/platform.c gives mbedtls_threading_set_alt the calls. */

#ifndef RISCOS64_THREADING_ALT_H
#define RISCOS64_THREADING_ALT_H

#include "threads.h"

typedef struct {
  mtx_t m;
  char  is_valid;
} mbedtls_threading_mutex_t;

#endif
