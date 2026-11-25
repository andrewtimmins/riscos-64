/* RiscOS-64: Arm's optimized-routines memchr (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's memchr, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */

#define __memchr_aarch64 memchr
#include "or/memchr.S"
