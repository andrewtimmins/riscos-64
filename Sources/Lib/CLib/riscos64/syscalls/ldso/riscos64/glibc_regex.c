/* glibc's front door: the GNU regex interface (re_compile_pattern,
 * re_search, re_match and kin, regex.h with _GNU_SOURCE), which SANE
 * (simple-scan), darktable's libraries and KDE import (Doc.Plans.
 * DebianApps-Compat 3).  The caller's struct re_pattern_buffer is glibc's
 * regex_t (64 bytes); musl's regex_t is smaller, so the compiled musl
 * regex lives in its own block, which the buffer's first word (glibc's
 * 'buffer') points at, and re_nsub is set where glibc keeps it (offset
 * 48, which is also musl's __nsub2).
 *
 * Syntax: re_syntax_options' RE_NO_BK_PARENS chooses POSIX extended
 * (otherwise basic, with musl's \+ \? \| extensions), RE_ICASE folds
 * case, and re_compile_pattern anchors at newlines as glibc's does.  A
 * match is musl's POSIX leftmost-longest one, where GNU's engine takes
 * the first alternative that matches; for the patterns these callers use
 * the two agree.  Written from glibc's manual and regex.h's layout;
 * nothing of glibc's code.  In libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <regex.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct glibc_re_buffer {
	regex_t *buffer;            /* glibc: struct re_dfa_t *; ours: musl's */
	size_t allocated;
	size_t used;
	unsigned long syntax;
	char *fastmap;
	unsigned char *translate;
	size_t re_nsub;
	unsigned can_be_null : 1;
	unsigned regs_allocated : 2;
	unsigned fastmap_accurate : 1;
	unsigned no_sub : 1;
	unsigned not_bol : 1;
	unsigned not_eol : 1;
	unsigned newline_anchor : 1;
};

struct glibc_re_registers {
	unsigned int num_regs;
	int *start;
	int *end;
};

_Static_assert(offsetof(struct glibc_re_buffer, re_nsub) == 48, "re_pattern_buffer layout");
_Static_assert(sizeof(struct glibc_re_buffer) == 64, "re_pattern_buffer layout");

/* glibc's regex.h bits (musl's header has none; a glibc host's does). */
#ifndef RE_NO_BK_PARENS
#define RE_NO_BK_PARENS (1ul << 13)
#define RE_ICASE        (1ul << 22)
#define RE_NO_SUB       (1ul << 25)
#endif
#ifndef REGS_UNALLOCATED
#define REGS_UNALLOCATED 0
#define REGS_REALLOCATE  1
#define REGS_FIXED       2
#define RE_NREGS 30
#endif

unsigned long re_syntax_options;

unsigned long re_set_syntax(unsigned long syntax)
{
	unsigned long old = re_syntax_options;
	re_syntax_options = syntax;
	return old;
}

static const char *compile(const char *pat, size_t len, struct glibc_re_buffer *b, unsigned long syntax)
{
	static const char *const msgs[] = {
		"Success", "No match", "Invalid regular expression", "Invalid collation character",
		"Invalid character class name", "Trailing backslash", "Invalid back reference",
		"Unmatched [, [^, [:, [., or [=", "Unmatched ( or \\(", "Unmatched \\{",
		"Invalid content of \\{\\}", "Invalid range end", "Memory exhausted",
		"Invalid preceding regular expression",
	};
	int flags = 0, e;
	char *p;
	if (b->buffer && b->allocated == sizeof(regex_t)) {
		regfree(b->buffer);
	} else {
		b->buffer = malloc(sizeof(regex_t));
		if (!b->buffer)
			return "Memory exhausted";
	}
	b->allocated = b->used = sizeof(regex_t);
	b->syntax = syntax;
	if (syntax & RE_NO_BK_PARENS) flags |= REG_EXTENDED;
	if (syntax & RE_ICASE) flags |= REG_ICASE;
	if (b->newline_anchor) flags |= REG_NEWLINE;
	p = malloc(len + 1);
	if (!p) {
		free(b->buffer);
		b->buffer = 0;
		b->allocated = 0;
		return "Memory exhausted";
	}
	memcpy(p, pat, len);
	p[len] = 0;
	e = regcomp(b->buffer, p, flags);
	free(p);
	if (e) {
		free(b->buffer);
		b->buffer = 0;
		b->allocated = b->used = 0;
		return (unsigned)e < sizeof msgs / sizeof *msgs ? msgs[e] : "Invalid regular expression";
	}
	b->re_nsub = b->buffer->re_nsub;
	b->fastmap_accurate = 0;
	b->can_be_null = 0;
	return 0;
}

const char *re_compile_pattern(const char *pat, size_t len, struct glibc_re_buffer *b)
{
	b->no_sub = !!(re_syntax_options & RE_NO_SUB);
	b->newline_anchor = 1;
	return compile(pat, len, b, re_syntax_options);
}

/* The fastmap is a hint glibc's engine uses; musl's needs none. */
int re_compile_fastmap(struct glibc_re_buffer *b)
{
	(void)b;
	return 0;
}

void re_set_registers(struct glibc_re_buffer *b, struct glibc_re_registers *regs,
                      unsigned int num, int *starts, int *ends)
{
	if (num) {
		b->regs_allocated = REGS_REALLOCATE;
		regs->num_regs = num;
		regs->start = starts;
		regs->end = ends;
	} else {
		b->regs_allocated = REGS_UNALLOCATED;
		regs->num_regs = 0;
		regs->start = regs->end = 0;
	}
}

/* The match of the compiled pattern in string[0, size) starting its
 * search at start: its offsets in m (musl's, relative to start), -1 for
 * none, -2 for an error. */
static int exec_at(struct glibc_re_buffer *b, const char *string, int size, int start,
                   regmatch_t *m, size_t nm)
{
	char *s;
	int flags = 0, r;
	if (!b->buffer || start < 0 || start > size)
		return -2;
	s = malloc(size - start + 1);
	if (!s)
		return -2;
	memcpy(s, string + start, size - start);
	s[size - start] = 0;
	if (b->not_bol || (start > 0 && !(b->newline_anchor && string[start - 1] == '\n')))
		flags |= REG_NOTBOL;
	if (b->not_eol)
		flags |= REG_NOTEOL;
	r = regexec(b->buffer, s, nm, m, flags);
	free(s);
	return r == 0 ? 0 : r == REG_NOMATCH ? -1 : -2;
}

static int fill_regs(struct glibc_re_buffer *b, struct glibc_re_registers *regs,
                     const regmatch_t *m, size_t nm, int base)
{
	unsigned need = b->re_nsub + 1;
	if (!regs || b->no_sub)
		return 0;
	if (b->regs_allocated == REGS_UNALLOCATED) {
		unsigned n = need > RE_NREGS ? need : RE_NREGS;
		regs->start = malloc(n * sizeof(int));
		regs->end = malloc(n * sizeof(int));
		if (!regs->start || !regs->end)
			return -2;
		regs->num_regs = n;
		b->regs_allocated = REGS_REALLOCATE;
	} else if (b->regs_allocated == REGS_REALLOCATE && regs->num_regs < need) {
		int *s = realloc(regs->start, need * sizeof(int));
		int *e = s ? realloc(regs->end, need * sizeof(int)) : 0;
		if (!s || !e)
			return -2;
		regs->start = s;
		regs->end = e;
		regs->num_regs = need;
	}
	for (unsigned i = 0; i < regs->num_regs; i++) {
		if (i < nm && i < need && m[i].rm_so >= 0) {
			regs->start[i] = base + m[i].rm_so;
			regs->end[i] = base + m[i].rm_eo;
		} else {
			regs->start[i] = regs->end[i] = -1;
		}
	}
	return 0;
}

/* re_match: how many characters from start match, or -1. */
int re_match(struct glibc_re_buffer *b, const char *string, int size, int start,
             struct glibc_re_registers *regs)
{
	size_t nm = b->re_nsub + 1;
	regmatch_t *m = malloc(nm * sizeof *m);
	int r;
	if (!m)
		return -2;
	r = exec_at(b, string, size, start, m, nm);
	/* POSIX's leftmost match starts at 0 whenever any match does. */
	if (r == 0 && m[0].rm_so != 0)
		r = -1;
	if (r == 0)
		r = fill_regs(b, regs, m, nm, start) ? -2 : (int)m[0].rm_eo;
	free(m);
	return r;
}

/* re_search: the first position from start through start + range (range
 * may be negative: searched backwards) where a match begins, or -1. */
int re_search(struct glibc_re_buffer *b, const char *string, int size, int start, int range,
              struct glibc_re_registers *regs)
{
	size_t nm = b->re_nsub + 1;
	regmatch_t *m;
	int r, at;
	if (start < 0 || start > size)
		return -1;
	if (start + range < 0)
		range = -start;
	else if (start + range > size)
		range = size - start;
	if (range < 0) {
		for (at = start; at >= start + range; at--) {
			r = re_match(b, string, size, at, regs);
			if (r >= 0)
				return at;
			if (r == -2)
				return -2;
		}
		return -1;
	}
	m = malloc(nm * sizeof *m);
	if (!m)
		return -2;
	r = exec_at(b, string, size, start, m, nm);
	if (r == 0 && m[0].rm_so > range)
		r = -1;
	if (r == 0)
		r = fill_regs(b, regs, m, nm, start) ? -2 : start + (int)m[0].rm_so;
	free(m);
	return r;
}

/* The _2 forms: the two pieces as one string. */
static char *join(const char *s1, int n1, const char *s2, int n2)
{
	char *s = malloc((size_t)(n1 > 0 ? n1 : 0) + (n2 > 0 ? n2 : 0) + 1);
	if (!s)
		return 0;
	if (n1 > 0) memcpy(s, s1, n1);
	if (n2 > 0) memcpy(s + (n1 > 0 ? n1 : 0), s2, n2);
	return s;
}

int re_match_2(struct glibc_re_buffer *b, const char *s1, int n1, const char *s2, int n2,
               int start, struct glibc_re_registers *regs, int stop)
{
	char *s = join(s1, n1, s2, n2);
	int r;
	if (!s)
		return -2;
	r = re_match(b, s, stop < n1 + n2 ? stop : n1 + n2, start, regs);
	free(s);
	return r;
}

int re_search_2(struct glibc_re_buffer *b, const char *s1, int n1, const char *s2, int n2,
                int start, int range, struct glibc_re_registers *regs, int stop)
{
	char *s = join(s1, n1, s2, n2);
	int r;
	if (!s)
		return -2;
	r = re_search(b, s, stop < n1 + n2 ? stop : n1 + n2, start, range, regs);
	free(s);
	return r;
}

/* BSD's re_comp and re_exec: one pattern, kept here. */
static struct glibc_re_buffer re_comp_buf;

char *re_comp(const char *s)
{
	if (!s)
		return re_comp_buf.buffer ? 0 : (char *)"No previous regular expression";
	re_comp_buf.newline_anchor = 1;
	re_comp_buf.no_sub = 1;
	return (char *)compile(s, strlen(s), &re_comp_buf, re_syntax_options);
}

int re_exec(const char *s)
{
	int n = strlen(s);
	return re_search(&re_comp_buf, s, n, 0, n, 0) >= 0;
}
