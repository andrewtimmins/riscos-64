/* RiscOS-64: where in musl's struct pthread mimalloc keeps the thread's
 * default heap (src/internal/pthread_impl.h, mi_heap; glue.c).  A number
 * here, because mimalloc's sources cannot include musl's internal
 * headers; slot.c checks it against the structure. */
#define RISCOS_MI_SLOT_OFS 200
