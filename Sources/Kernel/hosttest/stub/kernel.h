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

/* CLib's kernel.h as far as KernelLib h.vfs needs it, for parttest. */

#ifndef __kernel_h
#define __kernel_h

typedef struct {
  long r[10];
} _kernel_swi_regs;

typedef struct _kernel_oserror {
  int  errnum;
  char errmess[252];
} _kernel_oserror;

#endif
