/* What riscos64/c/filenames and filetypes take from KernelLib's riscos.h
 * and kernel.h, for namestest.c: the SWI is the test's own. */
#ifndef NAMESTEST_RISCOS_H
#define NAMESTEST_RISCOS_H
#define RISCOS_FLAG_V (1ul << 28)
typedef struct { int errnum; char errmess[252]; } _kernel_oserror;
unsigned long riscos_swi(unsigned long number, long r[10]);
static inline void riscos_clear_regs(long r[10])
{
  for (int i = 0; i < 10; i++)
    r[i] = 0;
}
#endif
