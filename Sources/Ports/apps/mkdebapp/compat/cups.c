/* libcups.so.2 with no printers: what LibreOffice and Chromium call, each
   saying there is nothing (no CUPS server here). */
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

/* Chromium's (tgbm, 24/11/2026): it loads only if libcups.so.2 defines
   every name it links.  Each finds, makes or returns nothing (0, NULL);
   the last error is "service unavailable" (IPP 0x0502). */
E int cupsLastError(void) { return 0x0502; }
E const char *cupsLastErrorString(void) { return "No CUPS server"; }
E const char *ppdErrorString(int status) { (void)status; return "No CUPS server"; }
E int httpError(void *h) { (void)h; return 111; /* ECONNREFUSED */ }
E const char *cupsUserAgent(void) { return "CUPS/2.4"; }
E long cupsGetOption(void);
E long cupsGetOption(void) { return 0; }
E long cupsEnumDests(void);
E long cupsEnumDests(void) { return 0; }
E long cupsGetDest(void);
E long cupsGetDest(void) { return 0; }
E long ppdOpenFd(void);
E long ppdOpenFd(void) { return 0; }
E long ppdLastError(void);
E long ppdLastError(void) { return 0; }
E long ppdMarkDefaults(void);
E long ppdMarkDefaults(void) { return 0; }
E long ppdFindOption(void);
E long ppdFindOption(void) { return 0; }
E long ppdFindChoice(void);
E long ppdFindChoice(void) { return 0; }
E long httpBlocking(void);
E long httpBlocking(void) { return 0; }
E long ppdFindAttr(void);
E long ppdFindAttr(void) { return 0; }
E long ppdFindMarkedChoice(void);
E long ppdFindMarkedChoice(void) { return 0; }
E long cupsFreeDestInfo(void);
E long cupsFreeDestInfo(void) { return 0; }
E long ippFirstAttribute(void);
E long ippFirstAttribute(void) { return 0; }
E long ippGetGroupTag(void);
E long ippGetGroupTag(void) { return 0; }
E long ippNextAttribute(void);
E long ippNextAttribute(void) { return 0; }
E long ippGetCollection(void);
E long ippGetCollection(void) { return 0; }
E long ippGetCount(void);
E long ippGetCount(void) { return 0; }
E long ippDelete(void);
E long ippDelete(void) { return 0; }
E long ippFindAttribute(void);
E long ippFindAttribute(void) { return 0; }
E long ippGetInteger(void);
E long ippGetInteger(void) { return 0; }
E long ippGetRange(void);
E long ippGetRange(void) { return 0; }
E long ippNew(void);
E long ippNew(void) { return 0; }
E long ippAddInteger(void);
E long ippAddInteger(void) { return 0; }
E long ippAddRange(void);
E long ippAddRange(void) { return 0; }
E long ippAddCollection(void);
E long ippAddCollection(void) { return 0; }
E long ippDeleteAttribute(void);
E long ippDeleteAttribute(void) { return 0; }
E long ippAddCollections(void);
E long ippAddCollections(void) { return 0; }
E long ippGetString(void);
E long ippGetString(void) { return 0; }
E long ippGetResolution(void);
E long ippGetResolution(void) { return 0; }
E long ippNewRequest(void);
E long ippNewRequest(void) { return 0; }
E long ippSetVersion(void);
E long ippSetVersion(void) { return 0; }
E long ippAddString(void);
E long ippAddString(void) { return 0; }
E long ippAddStrings(void);
E long ippAddStrings(void) { return 0; }
E long cupsDoRequest(void);
E long cupsDoRequest(void) { return 0; }
E long ippGetStatusCode(void);
E long ippGetStatusCode(void) { return 0; }
E long ippGetName(void);
E long ippGetName(void) { return 0; }
E long ippValidateAttributes(void);
E long ippValidateAttributes(void) { return 0; }
E long cupsFindDestSupported(void);
E long cupsFindDestSupported(void) { return 0; }
E long cupsFindDestDefault(void);
E long cupsFindDestDefault(void) { return 0; }
E long cupsCheckDestSupported(void);
E long cupsCheckDestSupported(void) { return 0; }
E long cupsLocalizeDestValue(void);
E long cupsLocalizeDestValue(void) { return 0; }
E long cupsCopyDestInfo(void);
E long cupsCopyDestInfo(void) { return 0; }
E long ippCopyAttribute(void);
E long ippCopyAttribute(void) { return 0; }
E long ippAddBoolean(void);
E long ippAddBoolean(void) { return 0; }
E long cupsSendRequest(void);
E long cupsSendRequest(void) { return 0; }
E long cupsWriteRequestData(void);
E long cupsWriteRequestData(void) { return 0; }
E long cupsGetResponse(void);
E long cupsGetResponse(void) { return 0; }
E long cupsCancelJob2(void);
E long cupsCancelJob2(void) { return 0; }
E long cupsCopyDest(void);
E long cupsCopyDest(void) { return 0; }
E long cupsGetNamedDest(void);
E long cupsGetNamedDest(void) { return 0; }
E long cupsGetPPD2(void);
E long cupsGetPPD2(void) { return 0; }
E long cupsRemoveDest(void);
E long cupsRemoveDest(void) { return 0; }
