/* RiscOS-64 (riscos64/OVERLAYS): locale_t carries glibc's fields (internal/libc.h). */
#include "locale_impl.h"
#include <stdint.h>

static const uint32_t empty_mo[] = { 0x950412de, 0, -1, -1, -1 };

const struct __locale_map __c_dot_utf8 = {
	.map = empty_mo,
	.map_size = sizeof empty_mo,
	.name = "C.UTF-8"
};

/* RiscOS-64: with glibc's fields (internal/libc.h). */
const struct __locale_struct __c_locale = { LOCALE_GLIBC_INIT };
const struct __locale_struct __c_dot_utf8_locale = {
	.cat[LC_CTYPE] = &__c_dot_utf8,
	LOCALE_GLIBC_INIT
};
