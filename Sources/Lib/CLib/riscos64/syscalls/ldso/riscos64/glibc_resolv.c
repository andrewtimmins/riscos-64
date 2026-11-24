/* glibc's front door: the reentrant resolver (resolv.h's res_n* calls,
 * in libc since glibc 2.34), which Kerberos, Qt 6 Network and others use
 * to look up SRV and TXT records (Doc.Plans.DebianApps-Compat 3: 8 of the
 * sweep's applications).  The caller's struct __res_state is glibc's,
 * and musl's resolv.h lays it out identically; res_ninit fills it from
 * /etc/resolv.conf (musl's reader, so the same servers as getaddrinfo),
 * and res_nsend asks the servers the state names, so a caller that sets
 * its own (Qt's QDnsLookup with a name server) is honoured.  musl's
 * sender always uses port 53; a port in nsaddr_list is not used.
 * Written from resolv.h and the BIND/glibc manual pages; nothing of
 * glibc's code.  In libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <arpa/nameser.h>
#include <ctype.h>
#include <errno.h>
#include <netdb.h>
#include <resolv.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../../src/network/lookup.h"

_Static_assert(sizeof(struct __res_state) == 568, "res_state layout");
_Static_assert(offsetof(struct __res_state, nsaddr_list) == 20, "res_state layout");

int __res_ninit(res_state st)
{
	struct resolvconf rc;
	char search[256];
	memset(st, 0, sizeof *st);
	if (__get_resolv_conf(&rc, search, sizeof search) < 0)
		return -1;
	st->retrans = rc.timeout;
	st->retry = rc.attempts;
	st->options = RES_INIT | RES_RECURSE | RES_DEFNAMES | RES_DNSRCH;
	st->ndots = rc.ndots > 15 ? 15 : rc.ndots;
	for (unsigned i = 0; i < rc.nns && st->nscount < MAXNS; i++) {
		struct sockaddr_in *sin;
		if (rc.ns[i].family != AF_INET)
			continue;           /* nsaddr_list holds IPv4 only */
		sin = &st->nsaddr_list[st->nscount++];
		sin->sin_family = AF_INET;
		sin->sin_port = htons(53);
		memcpy(&sin->sin_addr, rc.ns[i].addr, 4);
	}
	/* The search list: the first domain is defdname, as glibc keeps it. */
	{
		char *p = search, *d = st->defdname;
		int n = 0;
		while (*p == ' ' || *p == '\t') p++;
		while (*p && n < MAXDNSRCH && d < st->defdname + sizeof st->defdname - 1) {
			st->dnsrch[n++] = d;
			while (*p && *p != ' ' && *p != '\t' && d < st->defdname + sizeof st->defdname - 1)
				*d++ = *p++;
			*d++ = 0;
			while (*p == ' ' || *p == '\t') p++;
		}
		st->dnsrch[n] = 0;
	}
	st->id = (unsigned short)(time(0) ^ (unsigned long)st);
	return 0;
}

void __res_nclose(res_state st)
{
	if (st)
		st->options &= ~RES_INIT;
}

int res_nmkquery(res_state st, int op, const char *dname, int class, int type,
                 const unsigned char *data, int datalen, const unsigned char *newrr,
                 unsigned char *buf, int buflen)
{
	(void)st;
	return res_mkquery(op, dname, class, type, data, datalen, newrr, buf, buflen);
}

/* The state's servers as musl's resolvconf; the system's if it has none. */
static int state_conf(res_state st, struct resolvconf *rc)
{
	if (!st || st->nscount <= 0)
		return __get_resolv_conf(rc, 0, 0);
	memset(rc, 0, sizeof *rc);
	for (int i = 0; i < st->nscount && i < MAXNS; i++) {
		rc->ns[i].family = AF_INET;
		memcpy(rc->ns[i].addr, &st->nsaddr_list[i].sin_addr, 4);
	}
	rc->nns = st->nscount < MAXNS ? st->nscount : MAXNS;
	rc->attempts = st->retry > 0 ? st->retry : 2;
	rc->timeout = st->retrans > 0 ? st->retrans : 5;
	rc->ndots = st->ndots;
	return 0;
}

int res_nsend(res_state st, const unsigned char *msg, int msglen, unsigned char *ans, int anslen)
{
	struct resolvconf rc;
	unsigned char small[512];
	unsigned char *dst = anslen < 512 ? small : ans;
	int dlen = anslen < 512 ? (int)sizeof small : anslen;
	if (state_conf(st, &rc) < 0)
		return -1;
	if (__res_msend_rc(1, &msg, &msglen, &dst, &dlen, dlen, &rc) < 0 || !dlen)
		return -1;
	if (dst == small)
		memcpy(ans, small, dlen < anslen ? dlen : anslen);
	return dlen;
}

/* res_query's checks on the answer, with the state's servers; the error
 * in h_errno and the state's res_h_errno. */
int res_nquery(res_state st, const char *name, int class, int type, unsigned char *dest, int len)
{
	unsigned char q[280];
	int err = 0;
	int ql = res_mkquery(0, name, class, type, 0, 0, 0, q, sizeof q);
	int r = ql < 0 ? ql : res_nsend(st, q, ql, dest, len);
	if (ql < 0)
		err = NO_RECOVERY;
	else if (r < 12)
		err = TRY_AGAIN;
	else if ((dest[3] & 15) == 3)
		err = HOST_NOT_FOUND;
	else if ((dest[3] & 15) == 0 && !dest[6] && !dest[7])
		err = NO_DATA;
	if (err) {
		h_errno = err;
		if (st) st->res_h_errno = err;
		return -1;
	}
	return r;
}

int res_nquerydomain(res_state st, const char *name, const char *domain, int class, int type,
                     unsigned char *dest, int len)
{
	char tmp[255];
	size_t nl = strnlen(name, 255);
	size_t dl = domain ? strnlen(domain, 255) : 0;
	if (!domain)
		return res_nquery(st, name, class, type, dest, len);
	if (nl + dl + 1 > 254) {
		h_errno = NO_RECOVERY;
		return -1;
	}
	memcpy(tmp, name, nl);
	tmp[nl] = '.';
	memcpy(tmp + nl + 1, domain, dl + 1);
	return res_nquery(st, tmp, class, type, dest, len);
}

/* The name as given when it has ndots dots or more (or ends in one),
 * then with each search domain, then as given if not tried yet. */
int res_nsearch(res_state st, const char *name, int class, int type, unsigned char *dest, int len)
{
	int dots = 0, tried = 0, r = -1;
	size_t n = strlen(name);
	for (const char *p = name; *p; p++)
		dots += *p == '.';
	if (n && name[n - 1] == '.')
		return res_nquery(st, name, class, type, dest, len);
	if (dots >= (st && st->ndots ? (int)st->ndots : 1)) {
		r = res_nquery(st, name, class, type, dest, len);
		if (r >= 0) return r;
		tried = 1;
	}
	if (st && (st->options & RES_DNSRCH)) {
		for (int i = 0; i < MAXDNSRCH && st->dnsrch[i]; i++) {
			r = res_nquerydomain(st, name, st->dnsrch[i], class, type, dest, len);
			if (r >= 0) return r;
		}
	}
	if (!tried)
		r = res_nquery(st, name, class, type, dest, len);
	return r;
}

/* --- name checks (BIND's, glibc 2.34): a host name is labels of letters,
 * digits and hyphens, none starting with a hyphen, each up to 63, the
 * whole up to 253 (a final dot allowed). */
static int label_ok(const char *s, size_t n)
{
	if (n == 0 || n > 63 || s[0] == '-')
		return 0;
	for (size_t i = 0; i < n; i++)
		if (!isalnum((unsigned char)s[i]) && s[i] != '-')
			return 0;
	return 1;
}

int res_hnok(const char *dn)
{
	size_t len = strlen(dn);
	if (len && dn[len - 1] == '.')
		len--;
	if (len == 0)
		return dn[0] == '.' || dn[0] == 0;  /* the root */
	if (len > 253)
		return 0;
	for (const char *p = dn, *end = dn + len; p < end;) {
		const char *q = memchr(p, '.', end - p);
		size_t n = q ? (size_t)(q - p) : (size_t)(end - p);
		if (!label_ok(p, n))
			return 0;
		p += n + 1;
	}
	return 1;
}

/* An owner name may start with a wildcard label. */
int res_ownok(const char *dn)
{
	if (dn[0] == '*' && (dn[1] == '.' || dn[1] == 0))
		return dn[1] == 0 || res_hnok(dn + 2);
	return res_hnok(dn);
}

/* A mailbox: its first label any printable text (an escaped dot in it
 * allowed), the rest a host name. */
int res_mailok(const char *dn)
{
	const char *p = dn;
	if (!*p)
		return 1;
	while (*p && *p != '.') {
		if (*p == '\\' && p[1])
			p++;
		if (!isgraph((unsigned char)*p))
			return 0;
		p++;
	}
	if (p - dn > 63)
		return 0;
	return *p ? res_hnok(p + 1) : 1;
}

/* Any domain name: printable labels of up to 63, up to 253 in all. */
int res_dnok(const char *dn)
{
	size_t len = strlen(dn), lab = 0;
	if (len > 254 || (len == 254 && dn[253] != '.'))
		return 0;
	for (const char *p = dn; *p; p++) {
		if (*p == '.') {
			if (lab == 0 && p[1])
				return 0;
			lab = 0;
		} else if (!isgraph((unsigned char)*p) || ++lab > 63) {
			return 0;
		}
	}
	return 1;
}
