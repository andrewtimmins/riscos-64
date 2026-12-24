/* rkio.h for sduhstest: the I2C and the PLLs go to its model. */
#ifndef rkio_h
#define rkio_h
#include <stdbool.h>
#include <stdint.h>
#include "halapi.h"
#include "rk3399.h"
#define RK_GRF 0xFF770000u
int      rk_iic_reg_read(unsigned bus, unsigned addr, unsigned reg, uint8_t *value);
int      rk_iic_reg_write(unsigned bus, unsigned addr, unsigned reg, uint8_t value);
uint32_t rk_cru_pll_hz(uint32_t base);
#endif
