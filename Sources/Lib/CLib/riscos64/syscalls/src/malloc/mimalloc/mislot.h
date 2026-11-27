/* RiscOS-64: where in musl's struct pthread mimalloc keeps the thread's
 * default heap (src/internal/pthread_impl.h, mi_heap; glue.c), and where
 * it finds the thread's id.  Numbers here, because mimalloc's sources
 * cannot include musl's internal headers; slot.c checks them against the
 * structure. */
#define RISCOS_MI_SLOT_OFS 200
/* The kernel's id of the thread (struct pthread's tid), as an offset
 * from the thread pointer (struct pthread ends at it on AArch64). */
#define RISCOS_MI_TID_TP_OFS (32 - 224)
