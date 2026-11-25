/* RiscOS-64: Arm's optimized-routines strchr (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's strchr, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */

#define __strchr_aarch64 strchr
#include "or/strchr.S"
