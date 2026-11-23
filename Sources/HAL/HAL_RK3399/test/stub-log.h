/* The HAL's log, for the host tests: lines are kept, not sent. */
#ifndef log_h
#define log_h
void hlog(const char *format, ...) __attribute__((format(__printf__, 1, 2)));
#endif
