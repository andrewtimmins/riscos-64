/* libcups.so.2 with no printers: what LibreOffice calls, each saying
   there is nothing (no CUPS server here). */
#include <stddef.h>
#define E __attribute__((visibility("default")))
typedef struct { char *name, *value; } cups_option_t;
E int cupsGetDests2(void *http, void **dests) { (void)http; if (dests) *dests = NULL; return 0; }
E void cupsFreeDests(int n, void *d) { (void)n; (void)d; }
E int cupsAddOption(const char *n, const char *v, int num, cups_option_t **o) { (void)n; (void)v; (void)o; return num; }
E void cupsFreeOptions(int n, cups_option_t *o) { (void)n; (void)o; }
E int cupsEncryption(void) { return 0; }
E const char *cupsGetPPD(const char *p) { (void)p; return NULL; }
E int cupsMarkOptions(void *ppd, int n, cups_option_t *o) { (void)ppd; (void)n; (void)o; return 0; }
E int cupsPrintFile(const char *p, const char *f, const char *t, int n, cups_option_t *o) { (void)p; (void)f; (void)t; (void)n; (void)o; return 0; }
E const char *cupsServer(void) { return "/nonexistent"; }
E void cupsSetPasswordCB(void *cb) { (void)cb; }
E void cupsSetUser(const char *u) { (void)u; }
E const char *cupsUser(void) { return "user"; }
E void httpClose(void *h) { (void)h; }
E void *httpConnectEncrypt(const char *h, int p, int e) { (void)h; (void)p; (void)e; return NULL; }
E int ippPort(void) { return 631; }
E void ppdClose(void *p) { (void)p; }
E void *ppdOpenFile(const char *f) { (void)f; return NULL; }
E void *pwgMediaForPWG(const char *n) { (void)n; return NULL; }
