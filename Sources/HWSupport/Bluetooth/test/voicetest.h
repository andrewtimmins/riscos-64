/* voicetest.h: what the voice tests share (voicetest.c, hfptest.c). */
#ifndef voicetest_h
#define voicetest_h
#include <stdio.h>
extern int failures, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, what); } } while (0)
void voice_tests(void);
#endif
