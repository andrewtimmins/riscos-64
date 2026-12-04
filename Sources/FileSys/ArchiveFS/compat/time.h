/* time.h: KernelLib's, with the calendar libarchive uses (c.compat). */
#ifndef ARCHIVEFS_TIME_H
#define ARCHIVEFS_TIME_H
#include_next <time.h>
struct tm {
  int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
  long tm_gmtoff;
  const char *tm_zone;
};
time_t     mktime(struct tm *tm);
time_t     timegm(struct tm *tm);
struct tm *gmtime_r(const time_t *t, struct tm *out);
struct tm *localtime_r(const time_t *t, struct tm *out);
struct tm *gmtime(const time_t *t);
struct tm *localtime(const time_t *t);
#endif
