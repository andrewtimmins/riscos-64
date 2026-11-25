/* RiscOS-64: Arm's optimized-routines memcpy (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's memcpy, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */
/* Its memmove entry is memmove.S's, not this one's. */
#define __memmove_aarch64 __riscos64_memcpy_as_memmove
#define __memcpy_aarch64 memcpy
#include "or/memcpy.S"
        .hidden __riscos64_memcpy_as_memmove
