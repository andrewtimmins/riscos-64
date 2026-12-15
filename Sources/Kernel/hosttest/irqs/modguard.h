#ifndef modguard_h
#define modguard_h
#include "exception.h"
static inline void modguard_tick(exception_frame_t *frame) { (void)frame; }
#endif
