/* Stand-in for h.log: each line kept for irqtest.c to read. */
#ifndef log_h
#define log_h
void klog(const char *format, ...) __attribute__((format(printf, 1, 2)));
#endif
