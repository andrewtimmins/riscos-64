/* RiscOS-64: Arm's optimized-routines strchrnul (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's strchrnul, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */

#define __strchrnul_aarch64 __strchrnul
#include "or/strchrnul.S"

/* musl names it __strchrnul, with strchrnul a weak alias (src/string/strchrnul.c). */
        .weak   strchrnul
        .set    strchrnul, __strchrnul
