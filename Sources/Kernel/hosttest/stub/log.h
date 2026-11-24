/* Host stand-in for h.log: the arguments are used, nothing is said. */
#ifndef log_h
#define log_h
static inline void klog(const char *format, ...) { (void)format; }
#endif
