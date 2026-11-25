/* RiscOS-64: Arm's optimized-routines stpcpy (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's stpcpy, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */
#define BUILD_STPCPY 1
#define __stpcpy_aarch64 __stpcpy
#include "or/strcpy.S"

/* musl names it __stpcpy, with stpcpy a weak alias (src/string/stpcpy.c). */
        .weak   stpcpy
        .set    stpcpy, __stpcpy
        .hidden __stpcpy             /* as musl's (src/include/string.h) */
