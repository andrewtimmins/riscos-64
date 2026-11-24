#define _GNU_SOURCE
#include <locale.h>
#include <langinfo.h>
#include <limits.h>
#include <wchar.h>
#include "locale_impl.h"

static const char c_time[] =
	"Sun\0" "Mon\0" "Tue\0" "Wed\0" "Thu\0" "Fri\0" "Sat\0"
	"Sunday\0" "Monday\0" "Tuesday\0" "Wednesday\0"
	"Thursday\0" "Friday\0" "Saturday\0"
	"Jan\0" "Feb\0" "Mar\0" "Apr\0" "May\0" "Jun\0"
	"Jul\0" "Aug\0" "Sep\0" "Oct\0" "Nov\0" "Dec\0"
	"January\0"   "February\0" "March\0"    "April\0"
	"May\0"       "June\0"     "July\0"     "August\0"
	"September\0" "October\0"  "November\0" "December\0"
	"AM\0" "PM\0"
	"%a %b %e %T %Y\0"
	"%m/%d/%y\0"
	"%H:%M:%S\0"
	"%I:%M:%S %p\0"
	"\0"
	"\0"
	"%m/%d/%y\0"
	"0123456789\0"
	"%a %b %e %T %Y\0"
	"%H:%M:%S";

static const char c_messages[] = "^[yY]\0" "^[nN]\0" "yes\0" "no";
static const char c_numeric[] = ".\0" "";

/* RiscOS-64 (riscos64/OVERLAYS): glibc's further items (langinfo.h), for
 * libstdc++'s gnu locale model (Doc.Plans.LinuxBinaries 2.6).  musl's
 * LC_TIME is the C locale's (a translation catalogue changes only the
 * narrow strings), so the wide ones are the C locale's, in glibc's order
 * from _NL_WABDAY_1; and the C locale's monetary numbers are CHAR_MAX
 * ("not available"), as glibc gives and POSIX's localeconv specifies,
 * where musl gave "" (0, which libstdc++ takes as a real value). */
static const wchar_t *const c_wtime[] = {
	L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat",
	L"Sunday", L"Monday", L"Tuesday", L"Wednesday",
	L"Thursday", L"Friday", L"Saturday",
	L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun",
	L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec",
	L"January", L"February", L"March", L"April",
	L"May", L"June", L"July", L"August",
	L"September", L"October", L"November", L"December",
	L"AM", L"PM",
	L"%a %b %e %T %Y", L"%m/%d/%y", L"%H:%M:%S", L"%I:%M:%S %p",
	L"", L"", L"", L"", L"",
};
static const char c_monetary_none[] = { CHAR_MAX, 0 };

char *__nl_langinfo_l(nl_item item, locale_t loc)
{
	int cat = item >> 16;
	int idx = item & 65535;
	const char *str;

	if (item == CODESET) return loc->cat[LC_CTYPE] ? "UTF-8" : "ASCII";

	/* _NL_LOCALE_NAME extension */
	if (idx == 65535 && cat < LC_ALL)
		return loc->cat[cat] ? (char *)loc->cat[cat]->name : "C";
	
	switch (item) {
	case _NL_NUMERIC_DECIMAL_POINT_WC:
		return (char *)(unsigned long)L'.';
	case _NL_NUMERIC_THOUSANDS_SEP_WC:
	case _NL_MONETARY_DECIMAL_POINT_WC:
	case _NL_MONETARY_THOUSANDS_SEP_WC:
		return 0;
	case _NL_TIME_ERA_NUM_ENTRIES:
		return 0;
	}
	if (item >= _NL_WABDAY_1 && item <= _NL_WERA_T_FMT)
		return (char *)c_wtime[item - _NL_WABDAY_1];
	if ((item >= __INT_FRAC_DIGITS && item <= __N_SIGN_POSN)
	 || (item >= __INT_P_CS_PRECEDES && item <= __INT_N_SIGN_POSN))
		return (char *)c_monetary_none;

	switch (cat) {
	case LC_NUMERIC:
		if (idx > 1) return "";
		str = c_numeric;
		break;
	case LC_TIME:
		if (idx > 0x31) return "";
		str = c_time;
		break;
	case LC_MONETARY:
		if (idx > 0) return "";
		str = "";
		break;
	case LC_MESSAGES:
		if (idx > 3) return "";
		str = c_messages;
		break;
	default:
		return "";
	}

	for (; idx; idx--, str++) for (; *str; str++);
	if (cat != LC_NUMERIC && *str) str = LCTRANS(str, cat, loc);
	return (char *)str;
}

char *__nl_langinfo(nl_item item)
{
	return __nl_langinfo_l(item, CURRENT_LOCALE);
}

weak_alias(__nl_langinfo, nl_langinfo);
weak_alias(__nl_langinfo_l, nl_langinfo_l);
