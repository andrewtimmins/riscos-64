// Copyright 2026 RISC OS Developments Ltd
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// ftjmp.s: setjmp and longjmp for FreeType's validators in NetPrinters (a
// module has none): the callee-saved registers x19 to x30 and sp (AAPCS64
// 6.1.1; the module is built general registers only, so no d8-d15).

        .text
        .global np_setjmp
        .type   np_setjmp, %function
np_setjmp:
        stp     x19, x20, [x0, #0]
        stp     x21, x22, [x0, #16]
        stp     x23, x24, [x0, #32]
        stp     x25, x26, [x0, #48]
        stp     x27, x28, [x0, #64]
        stp     x29, x30, [x0, #80]
        mov     x1, sp
        str     x1, [x0, #96]
        mov     x0, #0
        ret
        .size   np_setjmp, . - np_setjmp

        .global np_longjmp
        .type   np_longjmp, %function
np_longjmp:
        ldp     x19, x20, [x0, #0]
        ldp     x21, x22, [x0, #16]
        ldp     x23, x24, [x0, #32]
        ldp     x25, x26, [x0, #48]
        ldp     x27, x28, [x0, #64]
        ldp     x29, x30, [x0, #80]
        ldr     x2, [x0, #96]
        mov     sp, x2
        cmp     w1, #0
        csinc   w0, w1, wzr, ne
        ret
        .size   np_longjmp, . - np_longjmp
