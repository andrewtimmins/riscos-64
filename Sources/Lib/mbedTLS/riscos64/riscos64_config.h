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

/* riscos64_config.h: mbedTLS for RiscOS-64's modules (MBEDTLS_USER_CONFIG_FILE,
 * read after upstream's own include/mbedtls/mbedtls_config.h, whose
 * defaults stand unless changed here).
 *
 * A module runs at EL1 on KernelLib, with no files, no BSD sockets and no
 * floating point or SIMD registers (Doc.Interface.ABI, "FP and SIMD"):
 *
 *   - no FS_IO, NET_C, TIMING_C or PSA storage: the caller's module reads
 *     certificates through FileSwitch and moves bytes with the Internet
 *     module's SWIs (its own bio callbacks);
 *   - the ARMv8 Cryptography Extension (AESCE, the SHA-256 and SHA-512
 *     instructions) where the CPU has it, found at run time (riscos64/
 *     sys/auxv.h: the kernel's HWCAP bits; the Pi 3 has none, so the C
 *     versions run there); those files are built with CRYPTO_CFLAGS
 *     (GNUmakefile) and use the SIMD registers, so every call into
 *     mbedTLS is made inside a claim of them (KernelLib h.simd,
 *     _kernel_simd_begin and _end: AcornSSL claims for each SWI);
 *   - entropy from the HAL's hardware generator (riscos64/platform.c,
 *     mbedtls_hardware_poll), the time from the RTC and the monotonic
 *     clock, gmtime_r our own;
 *   - threading through KernelLib's mtx_t, as the module is SMP-safe. */

#ifndef RISCOS64_MBEDTLS_CONFIG_H
#define RISCOS64_MBEDTLS_CONFIG_H

#undef  MBEDTLS_FS_IO
#undef  MBEDTLS_NET_C
#undef  MBEDTLS_TIMING_C
#undef  MBEDTLS_PSA_ITS_FILE_C
#undef  MBEDTLS_PSA_CRYPTO_STORAGE_C
#undef  MBEDTLS_AESNI_C
#undef  MBEDTLS_PADLOCK_C
#undef  MBEDTLS_SHA256_USE_ARMV8_A_CRYPTO_ONLY
#undef  MBEDTLS_SHA512_USE_A64_CRYPTO_ONLY
#undef  MBEDTLS_DEBUG_C
#undef  MBEDTLS_SELF_TEST

#define MBEDTLS_NO_PLATFORM_ENTROPY
#define MBEDTLS_ENTROPY_HARDWARE_ALT
#define MBEDTLS_PLATFORM_GMTIME_R_ALT
#define MBEDTLS_PLATFORM_MS_TIME_ALT
#define MBEDTLS_THREADING_C
#define MBEDTLS_THREADING_ALT

/* The crypto instructions where present (found at run time). */
#define MBEDTLS_AESCE_C
#define MBEDTLS_SHA256_USE_ARMV8_A_CRYPTO_IF_PRESENT
#define MBEDTLS_SHA512_USE_A64_CRYPTO_IF_PRESENT
#ifdef RISCOS64_NO_CRYPTO                 /* GNUmakefile CRYPTO_ON=0 */
#undef  MBEDTLS_AESCE_C
#undef  MBEDTLS_SHA256_USE_ARMV8_A_CRYPTO_IF_PRESENT
#undef  MBEDTLS_SHA512_USE_A64_CRYPTO_IF_PRESENT
#endif

/* Certificates the module makes (the machine certificate): writing X.509
 * and PEM. */
#define MBEDTLS_X509_CRT_WRITE_C
#define MBEDTLS_X509_CREATE_C
#define MBEDTLS_PEM_WRITE_C
#define MBEDTLS_PK_WRITE_C

#endif
