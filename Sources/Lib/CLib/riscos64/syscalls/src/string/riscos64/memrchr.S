/* RiscOS-64: Arm's optimized-routines memrchr (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's memrchr, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */

#define __memrchr_aarch64 __memrchr
#include "or/memrchr.S"

/* musl names it __memrchr, with memrchr a weak alias (src/string/memrchr.c). */
        .weak   memrchr
        .set    memrchr, __memrchr
        .hidden __memrchr            /* as musl's (src/include/string.h) */
