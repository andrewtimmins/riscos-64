/* The host test's simd.h: no FP/SIMD claim, so c.jpeg takes its plain C
 * paths (KernelLib h.simd). */
#ifndef __simd_h
#define __simd_h
int  _kernel_simd_begin(void);
void _kernel_simd_end(void);
#endif
