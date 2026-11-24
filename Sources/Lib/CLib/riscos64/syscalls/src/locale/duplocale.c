/* RiscOS-64 (riscos64/OVERLAYS): locale_t carries glibc's fields (internal/libc.h). */
#include <stdlib.h>
#include <string.h>
#include "locale_impl.h"
#include "libc.h"

#define malloc __libc_malloc
#define calloc undef
#define realloc undef
#define free undef

locale_t __duplocale(locale_t old)
{
	locale_t new = malloc(sizeof *new);
	if (!new) return 0;
	if (old == LC_GLOBAL_LOCALE) old = &libc.global_locale;
	/* RiscOS-64: glibc's fields, which the global locale's may lack
	 * (setlocale builds it from its categories alone). */
	*new = (struct __locale_struct){ LOCALE_GLIBC_INIT };
	memcpy(new->cat, old->cat, sizeof new->cat);
	return new;
}

weak_alias(__duplocale, duplocale);
