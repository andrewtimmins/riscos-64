#ifndef kmessages_h
#define kmessages_h
#include <stdint.h>
typedef struct { int32_t errnum; char errmess[252]; } os_error_t;
static inline const os_error_t *kernel_error(int32_t number, const char *token_default, ...)
{
  static os_error_t e;
  (void)token_default;
  e.errnum = number;
  return &e;
}
#endif
