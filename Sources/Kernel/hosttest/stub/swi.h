/* Host stand-in for h.swi: only what c.heap's OS_Heap needs. */
#ifndef swi_h
#define swi_h
#include <stdbool.h>
#include <stdint.h>
typedef struct { uint64_t spsr, elr; } exception_frame_t;
typedef struct { exception_frame_t *frame; uint64_t *r; } swi_t;
#endif
