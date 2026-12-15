/* Host stand-in (Tools.adfs testgdriver): the SWIs ADFS calls, answered
 * by host.c. */
#ifndef __swis_h
#define __swis_h
#include "kernel.h"
#define _IN(i)     (1U << (i))
#define _INR(i,j)  (~0U << (i) ^ ~0U << ((j) + 1))
#define _OUT(i)    (1U << (31 - (i)))
#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))
enum { OS_WriteC = 0, OS_Write0 = 2, OS_NewLine = 3, OS_CLI = 5, OS_Word = 7, OS_Module = 0x1E, OS_ServiceCall = 0x30,
       OS_FSControl = 0x29, OS_VFS = 0x80, OS_Futex = 0x81,
       OS_ReadSysInfo = 0x58, OS_ReadMonotonicTime = 0x42, OS_Clock = 0x71, OS_Process = 0x81,
       OS_CallEvery = 0x3C, OS_RemoveTickerEvent = 0x3D, OS_Worker = 0x8D, OS_SetVarVal = 0x24 };   /* answered with nothing: root, time 0 */
_kernel_oserror *_swix(int swi, unsigned mask, ...);
#endif
