/* RiscOS-64: Arm's optimized-routines strnlen (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's strnlen, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */

#define __strnlen_aarch64 strnlen
#include "or/strnlen.S"
