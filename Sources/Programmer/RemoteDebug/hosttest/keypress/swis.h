/* The host test's stand-in for swis.h: every SWI goes to the test's _swix,
 * which writes down what a keyboard would have done (hosttest c.keypresstest). */
#ifndef swis_h
#define swis_h
#define OS_Clock          1
#define OS_CallAVector    2
#define OS_Byte           3
#define _INR(a, b)        0
#define _IN(a)            0
#define _OUTR(a, b)       0
_kernel_oserror *_swix(int swi, unsigned mask, ...);
#endif
