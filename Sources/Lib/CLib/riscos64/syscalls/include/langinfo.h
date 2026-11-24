#ifndef _LANGINFO_H
#define _LANGINFO_H

#ifdef __cplusplus
extern "C" {
#endif

#include <features.h>
#include <nl_types.h>

#define __NEED_locale_t

#include <bits/alltypes.h>

#define ABDAY_1 0x20000
#define ABDAY_2 0x20001
#define ABDAY_3 0x20002
#define ABDAY_4 0x20003
#define ABDAY_5 0x20004
#define ABDAY_6 0x20005
#define ABDAY_7 0x20006

#define DAY_1 0x20007
#define DAY_2 0x20008
#define DAY_3 0x20009
#define DAY_4 0x2000A
#define DAY_5 0x2000B
#define DAY_6 0x2000C
#define DAY_7 0x2000D

#define ABMON_1 0x2000E
#define ABMON_2 0x2000F
#define ABMON_3 0x20010
#define ABMON_4 0x20011
#define ABMON_5 0x20012
#define ABMON_6 0x20013
#define ABMON_7 0x20014
#define ABMON_8 0x20015
#define ABMON_9 0x20016
#define ABMON_10 0x20017
#define ABMON_11 0x20018
#define ABMON_12 0x20019

#define MON_1 0x2001A
#define MON_2 0x2001B
#define MON_3 0x2001C
#define MON_4 0x2001D
#define MON_5 0x2001E
#define MON_6 0x2001F
#define MON_7 0x20020
#define MON_8 0x20021
#define MON_9 0x20022
#define MON_10 0x20023
#define MON_11 0x20024
#define MON_12 0x20025

#define AM_STR 0x20026
#define PM_STR 0x20027

#define D_T_FMT 0x20028
#define D_FMT 0x20029
#define T_FMT 0x2002A
#define T_FMT_AMPM 0x2002B

#define ERA 0x2002C
#define ERA_D_FMT 0x2002E
#define ALT_DIGITS 0x2002F
#define ERA_D_T_FMT 0x20030
#define ERA_T_FMT 0x20031

#define CODESET 14

#define CRNCYSTR 0x4000F

#define RADIXCHAR 0x10000
#define THOUSEP 0x10001
#define YESEXPR 0x50000
#define NOEXPR 0x50001

#define _NL_LOCALE_NAME(cat) (((cat)<<16) | 0xffff)

#if defined(_GNU_SOURCE)
#define NL_LOCALE_NAME(cat) _NL_LOCALE_NAME(cat)
#endif

#if defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
#define YESSTR 0x50002
#define NOSTR 0x50003
#endif

/* RiscOS-64 (riscos64/OVERLAYS): glibc's further items, with glibc's
 * numbers, which libstdc++'s gnu locale model asks for (Doc.Plans.
 * LinuxBinaries 2.6): the wide strings of LC_TIME (wchar_t *, returned as
 * char *), and the decimal point and thousands separator as one wchar_t
 * (the value itself, returned in place of the pointer). */
#ifdef _GNU_SOURCE
#define _NL_TIME_ERA_NUM_ENTRIES 0x20032
#define _NL_TIME_ERA_ENTRIES 0x20033
#define _NL_WABDAY_1 0x20034
#define _NL_WABDAY_2 0x20035
#define _NL_WABDAY_3 0x20036
#define _NL_WABDAY_4 0x20037
#define _NL_WABDAY_5 0x20038
#define _NL_WABDAY_6 0x20039
#define _NL_WABDAY_7 0x2003A
#define _NL_WDAY_1 0x2003B
#define _NL_WDAY_2 0x2003C
#define _NL_WDAY_3 0x2003D
#define _NL_WDAY_4 0x2003E
#define _NL_WDAY_5 0x2003F
#define _NL_WDAY_6 0x20040
#define _NL_WDAY_7 0x20041
#define _NL_WABMON_1 0x20042
#define _NL_WABMON_2 0x20043
#define _NL_WABMON_3 0x20044
#define _NL_WABMON_4 0x20045
#define _NL_WABMON_5 0x20046
#define _NL_WABMON_6 0x20047
#define _NL_WABMON_7 0x20048
#define _NL_WABMON_8 0x20049
#define _NL_WABMON_9 0x2004A
#define _NL_WABMON_10 0x2004B
#define _NL_WABMON_11 0x2004C
#define _NL_WABMON_12 0x2004D
#define _NL_WMON_1 0x2004E
#define _NL_WMON_2 0x2004F
#define _NL_WMON_3 0x20050
#define _NL_WMON_4 0x20051
#define _NL_WMON_5 0x20052
#define _NL_WMON_6 0x20053
#define _NL_WMON_7 0x20054
#define _NL_WMON_8 0x20055
#define _NL_WMON_9 0x20056
#define _NL_WMON_10 0x20057
#define _NL_WMON_11 0x20058
#define _NL_WMON_12 0x20059
#define _NL_WAM_STR 0x2005A
#define _NL_WPM_STR 0x2005B
#define _NL_WD_T_FMT 0x2005C
#define _NL_WD_FMT 0x2005D
#define _NL_WT_FMT 0x2005E
#define _NL_WT_FMT_AMPM 0x2005F
#define _NL_WERA_YEAR 0x20060
#define _NL_WERA_D_FMT 0x20061
#define _NL_WALT_DIGITS 0x20062
#define _NL_WERA_D_T_FMT 0x20063
#define _NL_WERA_T_FMT 0x20064
#define DECIMAL_POINT 0x10000
#define THOUSANDS_SEP 0x10001
#define GROUPING 0x10002
#define _NL_NUMERIC_DECIMAL_POINT_WC 0x10003
#define _NL_NUMERIC_THOUSANDS_SEP_WC 0x10004
#define _NL_MONETARY_DECIMAL_POINT_WC 0x4002B
#define _NL_MONETARY_THOUSANDS_SEP_WC 0x4002C
#define __INT_CURR_SYMBOL 0x40000
#define __CURRENCY_SYMBOL 0x40001
#define __MON_DECIMAL_POINT 0x40002
#define __MON_THOUSANDS_SEP 0x40003
#define __MON_GROUPING 0x40004
#define __POSITIVE_SIGN 0x40005
#define __NEGATIVE_SIGN 0x40006
#define __INT_FRAC_DIGITS 0x40007
#define __FRAC_DIGITS 0x40008
#define __P_CS_PRECEDES 0x40009
#define __P_SEP_BY_SPACE 0x4000A
#define __N_CS_PRECEDES 0x4000B
#define __N_SEP_BY_SPACE 0x4000C
#define __P_SIGN_POSN 0x4000D
#define __N_SIGN_POSN 0x4000E
#define __INT_P_CS_PRECEDES 0x40010
#define __INT_P_SEP_BY_SPACE 0x40011
#define __INT_N_CS_PRECEDES 0x40012
#define __INT_N_SEP_BY_SPACE 0x40013
#define __INT_P_SIGN_POSN 0x40014
#define __INT_N_SIGN_POSN 0x40015
char *__nl_langinfo_l(nl_item, locale_t);
#endif

char *nl_langinfo(nl_item);
char *nl_langinfo_l(nl_item, locale_t);

#ifdef __cplusplus
}
#endif

#endif
