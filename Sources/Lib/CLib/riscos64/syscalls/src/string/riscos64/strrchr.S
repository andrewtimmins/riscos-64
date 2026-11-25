/* RiscOS-64: Arm's optimized-routines strrchr (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's strrchr, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */

#define __strrchr_aarch64 strrchr
#include "or/strrchr.S"
