/* Host stand-in (Tools.adfs testgdriver): one thread, so a lock is a count. */
#ifndef __threads_h
#define __threads_h
typedef struct { int held; } mtx_t;
static inline int mtx_lock(mtx_t *m) { return m->held++; }
static inline int mtx_unlock(mtx_t *m) { return m->held--; }
#endif
