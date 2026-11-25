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

/* mbedtls_riscos64.h: what a module using mbedTLS calls once (riscos64/
 * platform.c). */

#ifndef MBEDTLS_RISCOS64_H
#define MBEDTLS_RISCOS64_H

#include <stdbool.h>
#include <stddef.h>

/* The mutexes set up and PSA crypto started: call before anything else of
 * mbedTLS's, from the module's initialisation.  false if PSA could not
 * start (no random source). */
bool mbedtls_riscos64_init(void);
/* Before the module goes. */
void mbedtls_riscos64_final(void);
/* Bytes from the HAL's generator (HAL_Random): false if it has none. */
bool mbedtls_riscos64_random(unsigned char *out, size_t length);

#endif
