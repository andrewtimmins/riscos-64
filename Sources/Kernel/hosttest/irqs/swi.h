#ifndef swi_h
#define swi_h
#include <stdint.h>
#include "exception.h"
typedef struct { exception_frame_t *frame; uint64_t *r; } swi_t;
#endif
