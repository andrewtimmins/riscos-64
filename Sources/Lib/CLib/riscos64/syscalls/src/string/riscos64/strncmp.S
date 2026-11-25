/* RiscOS-64: Arm's optimized-routines strncmp (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's strncmp, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */

#define __strncmp_aarch64 strncmp
#include "or/strncmp.S"
