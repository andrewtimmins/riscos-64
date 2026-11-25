/* RiscOS-64: Arm's optimized-routines strcpy (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's strcpy, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */

#define __strcpy_aarch64 strcpy
#include "or/strcpy.S"
