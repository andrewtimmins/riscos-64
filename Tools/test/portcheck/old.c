/* An old RISC OS program, with hazards on known lines. */
#include <stdio.h>
#include "kernel.h"
#include "swis.h"

struct node { struct node *next; int value; };

static char *buffer;
static int  count;

int addr_of(char *p)
{
  int a = (int)p;                                   /* line 13: PC001 */
  unsigned b = (unsigned)&count;                    /* line 14: PC001 */
  int c = (int)count;                               /* fine */
  return a + (int)b + c;
}

void regs_block(void)
{
  _kernel_swi_regs r;
  int regs[10];
  r.r[1] = (int)buffer;                             /* line 23: PC001 */
  r.r[2] = &count;                                  /* line 24: PC003 */
  _kernel_swi(OS_File, (_kernel_swi_regs *)regs, &r);   /* line 25: PC003 */
}

void outs(void)
{
  int width, height;
  _swi(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1, 4, &width);   /* fine: &width after _OUT? flagged below */
  _swix(OS_Byte, _IN(0) | _OUT(1), 129, &height);   /* line 32: PC003 */
}

int sizes(void)
{
  if (sizeof(char *) == 4)                          /* line 37: PC002 */
    return 1;
  return (int)sizeof(long) * 4;
}

void kernel_calls(void)
{
  _kernel_osfile_block b;                           /* line 45: PC006 */
  _kernel_osfile(5, "x", &b);                       /* line 46: PC006 */
  _kernel_oscli("*Cat");                            /* fine */
  _swix(Wimp_NoSuchSWI, 0);                         /* line 48: PC005 */
}

void asm_here(void)
{
  __asm { MOV r0, r1 }                              /* line 53: PC004 */
}

__swi(0x40) int old_swi(int);                       /* line 56: PC004 */

int field(char *p)
{
  return *(int *)(p + 12);                          /* line 60: PC007 */
}

#define NODE_OFFSET 8                               /* line 63: PC007 */
#pragma pack(1)                                     /* line 64: PC008 */
/* (int)p in a comment is ignored */
const char *s = "(int)p in a string is ignored";
