/* swis.h for the host test (test/host): _swix and the SWIs c.server
 * calls, answered by fakewimp.c. */
#ifndef swis_h
#define swis_h
#include "kernel.h"
extern _kernel_oserror *_swix(int swi_no, unsigned int, ...);
#define _IN(i)     (1U << (i))
#define _INR(i,j)  (~0U << (i) ^ ~0U << ((j) + 1))
#define _OUT(i)    (1U << (31 - (i)))
#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))
#define OS_Byte              0x06
#define OS_File              0x08
#define OS_ReadModeVariable  0x35
#define Wimp_Initialise      0x400C0
#define Wimp_CreateWindow    0x400C1
#define Wimp_DeleteWindow    0x400C3
#define Wimp_OpenWindow      0x400C5
#define Wimp_CloseWindow     0x400C6
#define Wimp_Poll            0x400C7
#define Wimp_GetWindowState  0x400CB
#define Wimp_SetCaretPosition 0x400D2
#define Wimp_GetCaretPosition 0x400D3
#define Wimp_CreateMenu      0x400D4
#define Wimp_DragBox         0x400D0
#define Wimp_ForceRedraw     0x400D1
#define Wimp_SetExtent       0x400D7
#define Wimp_CloseDown       0x400DD
#define Wimp_GetWindowOutline 0x400E0
#define Wimp_SendMessage     0x400E7
#define Wimp_CreateSubMenu   0x400E8
#define Wimp_TransferBlock   0x400F1
#define Wimp_Extend          0x400FB
#define Wimp_ReadSysInfo     0x400F2
#define OS_ReadVarVal        0x23
/* c.iconbar's: answered with nothing (no launcher on the host). */
#define OS_CLI               0x05
#define OS_Process           0x81
#define Wimp_CreateIcon      0x400C2
#define Wimp_GetPointerInfo  0x400CF
#define Wimp_SpriteOp        0x400E9
#define Wimp_GetMenuState    0x400F4
#define Wimp_TextOp          0x400F9
#ifndef OS_FSControl
#define OS_FSControl         0x29
#endif
#define OS_Descriptor        0x87
#define DragASprite_Start    0x42400
#define DragASprite_Stop     0x42401
#endif
