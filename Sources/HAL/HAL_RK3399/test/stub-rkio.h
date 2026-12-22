/* rkio.h for wdtest: the registers go to its model of WDT0 and the CRU. */
#ifndef rkio_h
#define rkio_h
#include <stdint.h>
#define RK_CRU             0xFF760000u
#define RK_CRU_SOFTRST(n)  (0x400u + 4u * (n))
#define RK_SPI_FIRST       32u
uint32_t rk_read(uint32_t physical);
void     rk_write(uint32_t physical, uint32_t value);
#endif
