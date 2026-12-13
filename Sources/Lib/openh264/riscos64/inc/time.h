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

/* time.h: KernelLib's, with C linkage for OpenH264's C++, and localtime
 * and strftime (riscos64/cxxrt.c), which KernelLib has no calendar for. */

#ifndef RISCOS64_TIME_H
#define RISCOS64_TIME_H
#ifdef __cplusplus
extern "C" {
#endif
#include_next <time.h>
struct tm;
struct tm *localtime(const time_t *t);
size_t strftime(char *s, size_t max, const char *format, const struct tm *tm);
#ifdef __cplusplus
}
#endif
#endif
