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
/* setjmp.h for the SVG renderer built into a module: plutovg's FreeType
 * rasteriser leaves a band that overflows by longjmp (riscos/setjmp.s).
 * The buffer holds x19 to x30, sp and d8 to d15. */
#ifndef __svg_setjmp_h
#define __svg_setjmp_h

typedef unsigned long jmp_buf[22];

int  setjmp(jmp_buf env) __attribute__((returns_twice));
void longjmp(jmp_buf env, int value) __attribute__((noreturn));

#endif
