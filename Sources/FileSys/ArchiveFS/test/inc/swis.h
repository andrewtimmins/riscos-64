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

/* swis.h for the host test: KernelLib's register masks, and the SWIs
 * ArchiveFS calls, done by host.c on a host file. */
#ifndef HOST_SWIS_H
#define HOST_SWIS_H
#include "kernel.h"
#define _FLAGS     0x10
#define _IN(i)     (1U << (i))
#define _INR(i,j)  (~0U << (i) ^ ~0U << ((j) + 1))
#define _OUT(i)    ((i) != _FLAGS? 1U << (31 - (i)): 1U << 21)
#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))
#define OS_GBPB              0x0C
#define OS_Args              0x09
#define OS_FSControl         0x29
#define OS_ServiceCall       0x30
#define OS_ReadMonotonicTime 0x42
#define OS_Worker            0x8D
_kernel_oserror *_swix(int swi, unsigned mask, ...);
#endif
