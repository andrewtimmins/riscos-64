/* RiscOS-64: Arm's optimized-routines strlen (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's strlen, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */

#define __strlen_aarch64 strlen
#include "or/strlen.S"
