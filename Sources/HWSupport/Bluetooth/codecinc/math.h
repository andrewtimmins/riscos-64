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

/* math.h for the vendored codec libraries (libldac, liblc3; Doc.Plans.
 * BluetoothFull 3), which are built with SIMD_CFLAGS and called only
 * inside an OS_SIMD claim (KernelLib h.simd).  KernelLib has no libm:
 * every function they use is one AArch64 instruction (fsqrt, fabs,
 * fmaxnm, fminnm, frintm, frinta, frintz), or log10f of a constant, which the
 * compiler folds.  Built with -fno-math-errno so sqrt needs no call. */

#ifndef bt_codec_math_h
#define bt_codec_math_h

#define sqrt(x)    __builtin_sqrt(x)
#define sqrtf(x)   __builtin_sqrtf(x)
#define fabs(x)    __builtin_fabs(x)
#define fabsf(x)   __builtin_fabsf(x)
#define fmaxf(x, y) __builtin_fmaxf(x, y)
#define fminf(x, y) __builtin_fminf(x, y)
#define floorf(x)  __builtin_floorf(x)
#define roundf(x)  __builtin_roundf(x)
#define truncf(x)  __builtin_truncf(x)
#define log10f(x)  __builtin_log10f(x)

#endif
