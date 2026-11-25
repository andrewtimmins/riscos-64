/* RiscOS-64: Arm's optimized-routines memcpy (or/, release v25.07; MIT OR
 * Apache-2.0 WITH LLVM-exception, or/LICENSE) as musl's memmove, in place
 * of musl's generic C (riscos64/OVERLAYS).  Unchanged: only its name. */
/* or/memcpy.S's memmove entry; its memcpy entry is memcpy.S's. */
#define __memcpy_aarch64 __riscos64_memmove_as_memcpy
#define __memmove_aarch64 memmove
#include "or/memcpy.S"
        .hidden __riscos64_memmove_as_memcpy
