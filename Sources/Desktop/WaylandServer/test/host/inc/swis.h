/* swis.h for the host test of c.ext: the masks are ignored by the test's
 * _swix, which knows each call's registers. */
#ifndef swis_h
#define swis_h
#define _IN(n)      0u
#define _INR(a, b)  0u
#define _OUT(n)     0u
#define _OUTR(a, b) 0u
#define OS_ReadVarVal 0x23
#define Wimp_Extend   0x400FB
#define OS_Descriptor 0x87
#endif
