/* Host stand-in for h.kmessages: an error is its number and English. */
#ifndef kmessages_h
#define kmessages_h
#include <stdint.h>
#include <string.h>
#include "oserror.h"
static inline const os_error_t *kernel_error(int32_t number, const char *token_default, ...)
{
  static os_error_t e;
  const char *colon = strchr(token_default, ':');
  e.errnum = number;
  strncpy(e.errmess, colon != NULL ? colon + 1 : token_default, sizeof e.errmess - 1);
  return &e;
}
#endif
