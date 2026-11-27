/* RiscOS-64: mislot.h's offsets are mi_heap's and tid's (glue.c). */
#include <stddef.h>
#include "pthread_impl.h"
#include "mislot.h"

_Static_assert(offsetof(struct pthread, mi_heap) == RISCOS_MI_SLOT_OFS,
               "mislot.h: RISCOS_MI_SLOT_OFS is not offsetof(struct pthread, mi_heap)");
_Static_assert((long)offsetof(struct pthread, tid) - (long)sizeof(struct pthread) - TP_OFFSET == RISCOS_MI_TID_TP_OFS,
               "mislot.h: RISCOS_MI_TID_TP_OFS is not tid's offset from the thread pointer");
