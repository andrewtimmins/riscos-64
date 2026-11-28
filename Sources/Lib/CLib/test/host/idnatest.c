/* idnatest: riscos64/syscalls/src/riscos/net_idna.c, getaddrinfo's AI_IDN
 * and AI_CANONIDN conversions, on the host: RFC 3492 7.1's samples and
 * names with their well-known ASCII forms, each converted to ASCII and
 * back. */
#include <stdio.h>
#include <string.h>
#include "../../riscos64/syscalls/src/riscos/net_idna.c"

static int failed;

static void both(const char *unicode, const char *ascii)
{
	char a[256], u[256];
	if (__idna_to_ascii(unicode, a, sizeof a) != 0 || strcmp(a, ascii) != 0) {
		printf("FAIL to ASCII: \"%s\" gave \"%s\", wanted \"%s\"\n", unicode, a, ascii);
		failed++;
	}
	__idna_to_unicode(ascii, u, sizeof u);
	if (strcmp(u, unicode) != 0) {
		printf("FAIL to Unicode: \"%s\" gave \"%s\", wanted \"%s\"\n", ascii, u, unicode);
		failed++;
	}
}

int main(void)
{
	char a[256], u[256];

	/* ASCII names pass unchanged both ways. */
	both("radio.astronomy.fm", "radio.astronomy.fm");
	both("example.com", "example.com");
	/* Names with their usual ASCII forms. */
	both("b\xC3\xBC" "cher.example", "xn--bcher-kva.example");
	both("m\xC3\xBC" "nchen.de", "xn--mnchen-3ya.de");
	both("\xE4\xBE\x8B\xE3\x81\x88.jp", "xn--r8jz45g.jp");
	/* RFC 3492 7.1 (A) Arabic (Egyptian) and (B) Chinese (simplified). */
	both("\xD9\x84\xD9\x8A\xD9\x87\xD9\x85\xD8\xA7\xD8\xA8\xD8\xAA\xD9\x83\xD9\x84"
	     "\xD9\x85\xD9\x88\xD8\xB4\xD8\xB9\xD8\xB1\xD8\xA8\xD9\x8A\xD8\x9F",
	     "xn--egbpdaj6bu4bxfgehfvwxn");
	both("\xE4\xBB\x96\xE4\xBB\xAC\xE4\xB8\xBA\xE4\xBB\x80\xE4\xB9\x88\xE4\xB8\x8D"
	     "\xE8\xAF\xB4\xE4\xB8\xAD\xE6\x96\x87",
	     "xn--ihqwcrb4cv8a8dqg056pqjye");
	/* ASCII letters in a converted label are lowered first. */
	if (__idna_to_ascii("B\xC3\x9C" "CHER.example", a, sizeof a) == 0)
		printf("note: upper-case non-ASCII is not folded: %s\n", a);
	if (__idna_to_ascii("B\xC3\xBC" "cher.example", a, sizeof a) != 0 || strcmp(a, "xn--bcher-kva.example") != 0) {
		printf("FAIL lowering: gave \"%s\"\n", a);
		failed++;
	}
	/* Not UTF-8, and a label too long: refused. */
	if (__idna_to_ascii("b\xFC" "cher.example", a, sizeof a) == 0) {
		printf("FAIL: a Latin-1 byte was taken\n");
		failed++;
	}
	{
		char longname[200];
		memset(longname, 0, sizeof longname);
		/* 40 different CJK characters: far over 63 octets encoded. */
		for (int i = 0; i < 40; i++) {
			unsigned c = 0x4E00u + (unsigned)i * 97u;
			char ch[4] = { (char)(0xE0 | c >> 12), (char)(0x80 | (c >> 6 & 0x3F)), (char)(0x80 | (c & 0x3F)), 0 };
			strcat(longname, ch);
		}
		if (__idna_to_ascii(longname, a, sizeof a) == 0) {
			printf("FAIL: a label over 63 octets was made: %s\n", a);
			failed++;
		}
	}
	/* Bad Punycode is left as it was. */
	__idna_to_unicode("xn--!!!.example", u, sizeof u);
	if (strcmp(u, "xn--!!!.example") != 0) {
		printf("FAIL: bad Punycode changed: %s\n", u);
		failed++;
	}
	printf("idnatest: %s\n", failed ? "FAILED" : "all passed");
	return failed != 0;
}
