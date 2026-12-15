/* Stand-in for h.exception (irqtest.c). */
#ifndef exception_h
#define exception_h
#include <stdint.h>
typedef struct { uint64_t x[31], elr, spsr; } exception_frame_t;
#endif
