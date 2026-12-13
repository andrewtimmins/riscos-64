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
/* math.h: what OpenH264's rate control and pre-processing use, done by
 * the compiler (the module runs inside an OS_SIMD claim, so the FP
 * registers are there); log and log10 in riscos64/cxxrt.c. */

#ifndef RISCOS64_MATH_H
#define RISCOS64_MATH_H

#ifdef __cplusplus
extern "C" {
#endif

static inline double sqrt(double x)  { return __builtin_sqrt(x); }
static inline float  sqrtf(float x)  { return __builtin_sqrtf(x); }
static inline double fabs(double x)  { return __builtin_fabs(x); }
static inline float  fabsf(float x)  { return __builtin_fabsf(x); }
static inline double floor(double x) { return __builtin_floor(x); }
static inline double ceil(double x)  { return __builtin_ceil(x); }
static inline double round(double x) { return __builtin_round(x); }
double log(double x);
double log10(double x);

#ifdef __cplusplus
}
#endif

#endif
