/* rk3399.h for sduhstest: the registers go to its model (sduhstest.c). */
#ifndef rk3399_h
#define rk3399_h
#include <stdint.h>
#define RK_PMUGRF 0xFF320000u
uint32_t rk_read(uint32_t physical);
void     rk_write(uint32_t physical, uint32_t value);
#endif
