/* A stand-in for the SDK's swis.h (see kernel.h beside it).  The SWI
 * numbers are 5.30's (the PRM's), which the SDK's own header gives. */
#ifndef stub_swis_h
#define stub_swis_h
#include "kernel.h"
#define _IN(i)     (1U << (i))
#define _INR(i, j) (~0U << (i) ^ ~0U << ((j) + 1))
#define _OUT(i)    (1U << (31 - (i)))
extern _kernel_oserror *_swix(int swi_no, unsigned int, ...);
#define OS_File              0x08
#define OS_Plot              0x45
#define Font_FindFont        0x40081
#define Font_LoseFont        0x40082
#define Wimp_CreateWindow    0x400C1
#define Wimp_CreateIcon      0x400C2
#define Wimp_DeleteWindow    0x400C3
#define Wimp_DeleteIcon      0x400C4
#define Wimp_OpenWindow      0x400C5
#define Wimp_RedrawWindow    0x400C8
#define Wimp_GetRectangle    0x400CA
#define Wimp_GetWindowState  0x400CB
#define Wimp_GetPointerInfo  0x400CF
#define Wimp_ForceRedraw     0x400D1
#define Wimp_SetCaretPosition 0x400D2
#define Wimp_SetColour       0x400E6
#define Wimp_ResizeIcon      0x400FC
#endif
