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
/* riscos64h264.h: put before every file of OpenH264's by the GNUmakefile
 * (-include).  KernelLib's headers are C11; these make them read as C++
 * too. */

#ifndef RISCOS64H264_H
#define RISCOS64H264_H

#ifdef __cplusplus
#define restrict  __restrict
#define _Noreturn __attribute__((noreturn))
#endif

#endif
