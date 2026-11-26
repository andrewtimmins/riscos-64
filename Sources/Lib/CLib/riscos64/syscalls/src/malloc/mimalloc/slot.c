/* RiscOS-64: mislot.h's offset is mi_heap's (glue.c). */
#include <stddef.h>
#include "pthread_impl.h"
#include "mislot.h"

_Static_assert(offsetof(struct pthread, mi_heap) == RISCOS_MI_SLOT_OFS,
               "mislot.h: RISCOS_MI_SLOT_OFS is not offsetof(struct pthread, mi_heap)");
