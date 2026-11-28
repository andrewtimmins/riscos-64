/* Internationalised domain names for getaddrinfo's glibc flags AI_IDN and
 * AI_CANONIDN (Debian programs on the glibc front door pass them: VLC's
 * every lookup carries AI_IDN, and musl answered EAI_BADFLAGS, "Invalid
 * flags", so FreetuxTV's radio channels could not be reached; txfix
 * 28/11/2026).  Written from RFC 3490 (ToASCII, ToUnicode: the "xn--"
 * prefix, labels of at most 63 octets) and RFC 3492 (Punycode, its
 * parameters and its encoder and decoder as the RFC describes them);
 * nothing of glibc's or libidn2's code.
 *
 * Names are UTF-8 (CLib's only multibyte locale).  An ASCII label is
 * left as it is (DNS compares ASCII without case).  A label with other
 * characters has its ASCII letters lowered and is Punycode-encoded with
 * the prefix.  Not done: UTS 46's mapping of non-ASCII characters (case
 * folding, NFC): a name already in its lower-case, composed form, as
 * names in links and playlists are, converts as libidn2 would. */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define hidden __attribute__((__visibility__("hidden")))

enum { BASE = 36, TMIN = 1, TMAX = 26, SKEW = 38, DAMP = 700, INITIAL_BIAS = 72,
       INITIAL_N = 128, LABEL_MAX = 63, CPS_MAX = 64 };

static uint32_t adapt(uint32_t delta, uint32_t points, int first)
{
	uint32_t k = 0;
	delta = first ? delta / DAMP : delta / 2;
	delta += delta / points;
	while (delta > ((BASE - TMIN) * TMAX) / 2) {
		delta /= BASE - TMIN;
		k += BASE;
	}
	return k + (BASE - TMIN + 1) * delta / (delta + SKEW);
}

static char digit(uint32_t d)
{
	return (char)(d < 26 ? 'a' + d : '0' + (d - 26));
}

static int value(char c)
{
	if (c >= 'a' && c <= 'z') return c - 'a';
	if (c >= 'A' && c <= 'Z') return c - 'A';
	if (c >= '0' && c <= '9') return c - '0' + 26;
	return -1;
}

/* RFC 3492 6.3: code points to Punycode in out (no prefix); its length,
 * or -1 if it would not fit. */
static int encode(const uint32_t *cp, size_t n, char *out, size_t size)
{
	uint32_t m, q, delta = 0, bias = INITIAL_BIAS, code = INITIAL_N;
	size_t o = 0, h, b;

	for (size_t i = 0; i < n; i++)
		if (cp[i] < 0x80) {
			if (o >= size) return -1;
			out[o++] = (char)cp[i];
		}
	h = b = o;
	if (b > 0) {
		if (o >= size) return -1;
		out[o++] = '-';
	}
	while (h < n) {
		m = 0xFFFFFFFFu;
		for (size_t i = 0; i < n; i++)
			if (cp[i] >= code && cp[i] < m) m = cp[i];
		if ((uint64_t)(m - code) * (h + 1) > 0xFFFFFFFFu - delta) return -1;
		delta += (m - code) * (uint32_t)(h + 1);
		code = m;
		for (size_t i = 0; i < n; i++) {
			if (cp[i] < code && ++delta == 0) return -1;
			if (cp[i] != code) continue;
			q = delta;
			for (uint32_t k = BASE;; k += BASE) {
				uint32_t t = k <= bias ? TMIN : k >= bias + TMAX ? TMAX : k - bias;
				if (q < t) break;
				if (o >= size) return -1;
				out[o++] = digit(t + (q - t) % (BASE - t));
				q = (q - t) / (BASE - t);
			}
			if (o >= size) return -1;
			out[o++] = digit(q);
			bias = adapt(delta, (uint32_t)(h + 1), h == b);
			delta = 0;
			h++;
		}
		delta++;
		code++;
	}
	return (int)o;
}

/* RFC 3492 6.2: Punycode (no prefix) to code points; their number, or -1
 * if it is not valid Punycode. */
static int decode(const char *in, size_t len, uint32_t *cp, size_t max)
{
	uint32_t code = INITIAL_N, i = 0, bias = INITIAL_BIAS;
	size_t n = 0, b = 0, j;

	for (j = 0; j < len; j++)
		if (in[j] == '-') b = j;
	for (j = 0; j < b; j++) {
		if ((unsigned char)in[j] >= 0x80 || n >= max) return -1;
		cp[n++] = (unsigned char)in[j];
	}
	for (j = b > 0 ? b + 1 : 0; j < len;) {
		uint32_t old = i, w = 1;
		for (uint32_t k = BASE;; k += BASE) {
			int d;
			uint32_t t;
			if (j >= len || (d = value(in[j++])) < 0) return -1;
			if ((uint32_t)d > (0xFFFFFFFFu - i) / w) return -1;
			i += (uint32_t)d * w;
			t = k <= bias ? TMIN : k >= bias + TMAX ? TMAX : k - bias;
			if ((uint32_t)d < t) break;
			if (w > 0xFFFFFFFFu / (BASE - t)) return -1;
			w *= BASE - t;
		}
		bias = adapt(i - old, (uint32_t)(n + 1), old == 0);
		if (i / (n + 1) > 0x10FFFFu - code) return -1;
		code += i / (uint32_t)(n + 1);
		i %= (uint32_t)(n + 1);
		if (n >= max || code > 0x10FFFFu || (code >= 0xD800 && code <= 0xDFFF)) return -1;
		memmove(cp + i + 1, cp + i, (n - i) * sizeof *cp);
		cp[i++] = code;
		n++;
	}
	return (int)n;
}

/* One UTF-8 character from s (at most len bytes): its code point and
 * length, or length 0 if the bytes are not UTF-8. */
static size_t utf8_get(const unsigned char *s, size_t len, uint32_t *c)
{
	size_t n;
	uint32_t v, min;
	if (s[0] < 0x80) { *c = s[0]; return 1; }
	if ((s[0] & 0xE0) == 0xC0) { n = 2; v = s[0] & 0x1F; min = 0x80; }
	else if ((s[0] & 0xF0) == 0xE0) { n = 3; v = s[0] & 0x0F; min = 0x800; }
	else if ((s[0] & 0xF8) == 0xF0) { n = 4; v = s[0] & 0x07; min = 0x10000; }
	else return 0;
	if (n > len) return 0;
	for (size_t i = 1; i < n; i++) {
		if ((s[i] & 0xC0) != 0x80) return 0;
		v = v << 6 | (s[i] & 0x3F);
	}
	if (v < min || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) return 0;
	*c = v;
	return n;
}

static size_t utf8_put(uint32_t c, char *o)
{
	if (c < 0x80) { o[0] = (char)c; return 1; }
	if (c < 0x800) { o[0] = (char)(0xC0 | c >> 6); o[1] = (char)(0x80 | (c & 0x3F)); return 2; }
	if (c < 0x10000) {
		o[0] = (char)(0xE0 | c >> 12); o[1] = (char)(0x80 | (c >> 6 & 0x3F));
		o[2] = (char)(0x80 | (c & 0x3F));
		return 3;
	}
	o[0] = (char)(0xF0 | c >> 18); o[1] = (char)(0x80 | (c >> 12 & 0x3F));
	o[2] = (char)(0x80 | (c >> 6 & 0x3F)); o[3] = (char)(0x80 | (c & 0x3F));
	return 4;
}

/* ToASCII for a whole name: 0 with the result in out, -1 if a label
 * cannot be converted (not UTF-8, too long). */
hidden int __idna_to_ascii(const char *name, char *out, size_t size)
{
	size_t o = 0;
	const char *p = name;

	for (;;) {
		const char *e = strchr(p, '.');
		size_t len = e ? (size_t)(e - p) : strlen(p), i;
		int ascii = 1;

		for (i = 0; i < len; i++)
			if ((unsigned char)p[i] >= 0x80) ascii = 0;
		if (ascii) {
			if (o + len + 1 > size) return -1;
			memcpy(out + o, p, len);
			o += len;
		} else {
			uint32_t cp[CPS_MAX];
			size_t n = 0;
			int k;
			for (i = 0; i < len;) {
				size_t l = utf8_get((const unsigned char *)p + i, len - i, &cp[n]);
				if (l == 0 || n == CPS_MAX - 1) return -1;
				if (cp[n] >= 'A' && cp[n] <= 'Z') cp[n] += 'a' - 'A';
				n++;
				i += l;
			}
			if (o + 4 + 1 > size) return -1;
			memcpy(out + o, "xn--", 4);
			k = encode(cp, n, out + o + 4, LABEL_MAX - 4 < size - o - 5 ? LABEL_MAX - 4 : size - o - 5);
			if (k < 0) return -1;
			o += 4 + (size_t)k;
		}
		if (!e) break;
		out[o++] = '.';
		p = e + 1;
	}
	out[o] = 0;
	return 0;
}

/* ToUnicode for a whole name: each "xn--" label decoded to UTF-8; a label
 * that is not valid Punycode is left as it was (RFC 3490 4.2). */
hidden void __idna_to_unicode(const char *name, char *out, size_t size)
{
	size_t o = 0;
	const char *p = name;

	if (size == 0) return;
	for (;;) {
		const char *e = strchr(p, '.');
		size_t len = e ? (size_t)(e - p) : strlen(p);
		uint32_t cp[CPS_MAX];
		int n = -1;

		if (len > 4 && (p[0] | 0x20) == 'x' && (p[1] | 0x20) == 'n' && p[2] == '-' && p[3] == '-')
			n = decode(p + 4, len - 4, cp, CPS_MAX);
		if (n > 0) {
			char u[CPS_MAX * 4];
			size_t ul = 0;
			for (int i = 0; i < n; i++) ul += utf8_put(cp[i], u + ul);
			if (o + ul + 1 > size) break;
			memcpy(out + o, u, ul);
			o += ul;
		} else {
			if (o + len + 1 > size) break;
			memcpy(out + o, p, len);
			o += len;
		}
		if (!e || o + 2 > size) break;
		out[o++] = '.';
		p = e + 1;
	}
	out[o] = 0;
}
