/* exceptions.c: the six veneers OSLib writes by hand, for AArch64.
 *
 * OSLib 7.00's Source/Core/oslib has them as ARM assembler
 * (OSReadVarValSize.gas, XOSReadVarValSize.gas, OSChangeDynamicAreaNoFail.gas,
 * XOSChangeDynamicAreaNoFail.gas, OSHeapResizeNoFail.gas,
 * XOSHeapResizeNoFail.gas) because DefMod cannot say what they do: three
 * SWIs that report a result through an error.  This is the same logic
 * written for RiscOS-64 in C, with the SWI issued as RiscOS-64's ABI says
 * (SVC #0, number in X10, R0 to R9 in X0 to X9, V in NZCV meaning X0 is an
 * error block).
 *
 *   os_read_var_val_size       OS_ReadVarVal with R2 bit 31 set returns the
 *                              variable's size with V set on RISC OS 3 and
 *                              later; the error is ignored.
 *   os_change_dynamic_area_no_fail
 *                              Error_ChDynamNotAllMoved (&1C1) means the
 *                              area moved by less than asked: R1 is how much.
 *   osheap_resize_no_fail      Error_HeapExcessiveShrink (&187) likewise: R3
 *                              is how much, negated.
 *
 * Part of OSLib's source and under its licence (GNU General Public Licence
 * version 1 or later, with the linking exception in the oslib headers: see
 * Doc.Licences.OldLibraries).
 */

#include "oslib/os.h"
#include "oslib/osheap.h"

#define XOS_READ_VAR_VAL          0x20023u
#define XOS_CHANGE_DYNAMIC_AREA   0x2002Au
#define XOS_HEAP                  0x2001Du
#define OS_GENERATE_ERROR         0x2Bu

#define ERROR_CHDYNAM_NOT_ALL_MOVED  0x1C1u
#define ERROR_HEAP_EXCESSIVE_SHRINK  0x187u

/* Issues a SWI; returns NZCV (V is bit 28). */
static unsigned long swi (unsigned long number, long r[10])
{
   register long x0 __asm__ ("x0") = r [0];
   register long x1 __asm__ ("x1") = r [1];
   register long x2 __asm__ ("x2") = r [2];
   register long x3 __asm__ ("x3") = r [3];
   register long x4 __asm__ ("x4") = r [4];
   register long x5 __asm__ ("x5") = r [5];
   register long x6 __asm__ ("x6") = r [6];
   register long x7 __asm__ ("x7") = r [7];
   register long x8 __asm__ ("x8") = r [8];
   register long x9 __asm__ ("x9") = r [9];
   register unsigned long x10 __asm__ ("x10") = number;
   unsigned long flags;

   __asm__ volatile ("svc #0\n\tmrs %[flags], nzcv"
         : "+r" (x0), "+r" (x1), "+r" (x2), "+r" (x3), "+r" (x4),
           "+r" (x5), "+r" (x6), "+r" (x7), "+r" (x8), "+r" (x9),
           [flags] "=&r" (flags)
         : "r" (x10)
         : "memory", "cc");
   r [0] = x0; r [1] = x1; r [2] = x2; r [3] = x3; r [4] = x4;
   r [5] = x5; r [6] = x6; r [7] = x7; r [8] = x8; r [9] = x9;
   return flags;
}

#define V_SET(f) (((f) & 0x10000000ul) != 0)

static void raise (os_error const *error)
{
   long r [10] = {0};

   r [0] = (long) error;
   swi (OS_GENERATE_ERROR, r);
}

os_error *xos_read_var_val_size (char const *var, int context,
      os_var_type var_type, int *used, int *context_out,
      os_var_type *var_type_out)
{
   long r [10] = {0};

   r [0] = (long) var;
   r [1] = 0;
   r [2] = (long) 0x80000000ul;
   r [3] = (unsigned) context;
   r [4] = (unsigned) var_type;
   (void) swi (XOS_READ_VAR_VAL, r);
   /* The error, if any, is the size being too big for no buffer: ignored. */
   if (used != NULL) *used = (int) r [2];
   if (context_out != NULL) *context_out = (int) r [3];
   if (var_type_out != NULL) *var_type_out = (os_var_type) r [4];
   return NULL;
}

int os_read_var_val_size (char const *var, int context,
      os_var_type var_type, int *used, os_var_type *var_type_out)
{
   int context_out = 0;

   (void) xos_read_var_val_size (var, context, var_type, used, &context_out,
         var_type_out);
   return context_out;
}

os_error *xos_change_dynamic_area_no_fail (os_dynamic_area_no area_type,
      int change, int *change_out)
{
   long r [10] = {0};
   unsigned long f;

   r [0] = (unsigned) area_type;
   r [1] = (unsigned) change;
   f = swi (XOS_CHANGE_DYNAMIC_AREA, r);
   if (V_SET (f) && *(unsigned *) r [0] != ERROR_CHDYNAM_NOT_ALL_MOVED)
      return (os_error *) r [0];
   if (change_out != NULL) *change_out = (int) r [1];
   return NULL;
}

int os_change_dynamic_area_no_fail (os_dynamic_area_no area_type, int change)
{
   int change_out = 0;
   os_error *error = xos_change_dynamic_area_no_fail (area_type, change,
         &change_out);

   if (error != NULL) raise (error);
   return change_out;
}

os_error *xosheap_resize_no_fail (byte *heap, int size_increase,
      int *size_increase_out)
{
   long r [10] = {0};
   unsigned long f;
   int actual;

   r [0] = 5;
   r [1] = (long) heap;
   r [3] = (unsigned) size_increase;
   f = swi (XOS_HEAP, r);
   actual = (int) r [3];
   if (V_SET (f))
   {
      if (*(unsigned *) r [0] != ERROR_HEAP_EXCESSIVE_SHRINK)
         return (os_error *) r [0];
      actual = -actual;
   }
   if (size_increase_out != NULL) *size_increase_out = actual;
   return NULL;
}

int osheap_resize_no_fail (byte *heap, int size_increase)
{
   int out = 0;
   os_error *error = xosheap_resize_no_fail (heap, size_increase, &out);

   if (error != NULL) raise (error);
   return out;
}
