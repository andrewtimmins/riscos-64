/* Host stand-in for h.process: what c.blockcache uses (bctest.c). */
#ifndef process_h
#define process_h
#include "bchost.h"
void process_io_storage(bool write, uint64_t bytes);
#endif
