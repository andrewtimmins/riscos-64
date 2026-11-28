#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <endian.h>
#include <errno.h>
#include "../lookup.h"

/* RiscOS-64 (txfix, 28/11/2026): glibc's IDN flags, which Debian programs
 * on the glibc front door pass (VLC with every lookup), are taken as
 * glibc takes them, not refused with EAI_BADFLAGS: AI_IDN converts the
 * name to its ASCII form, AI_CANONIDN (with AI_CANONNAME) the canonical
 * name back from it (src/riscos/net_idna.c); the two deprecated ones are
 * accepted and do nothing, as in glibc 2.41.  Values and EAI_IDN_ENCODE
 * are glibc's ABI. */
#define GLIBC_AI_IDN                       0x0040
#define GLIBC_AI_CANONIDN                  0x0080
#define GLIBC_AI_IDN_ALLOW_UNASSIGNED      0x0100
#define GLIBC_AI_IDN_USE_STD3_ASCII_RULES  0x0200
#define GLIBC_IDN_FLAGS (GLIBC_AI_IDN | GLIBC_AI_CANONIDN | \
	GLIBC_AI_IDN_ALLOW_UNASSIGNED | GLIBC_AI_IDN_USE_STD3_ASCII_RULES)
#define GLIBC_EAI_IDN_ENCODE               -105

hidden int __idna_to_ascii(const char *, char *, size_t);
hidden void __idna_to_unicode(const char *, char *, size_t);

int getaddrinfo(const char *restrict host, const char *restrict serv, const struct addrinfo *restrict hint, struct addrinfo **restrict res)
{
	struct service ports[MAXSERVS];
	struct address addrs[MAXADDRS];
	char canon[256], *outcanon;
	int nservs, naddrs, nais, canon_len, i, j, k;
	int family = AF_UNSPEC, flags = 0, proto = 0, socktype = 0;
	int no_family = 0, idn_flags = 0;
	struct aibuf *out;
	char idn_host[256], idn_canon[256];

	if (!host && !serv) return EAI_NONAME;

	if (hint) {
		family = hint->ai_family;
		flags = hint->ai_flags;
		proto = hint->ai_protocol;
		socktype = hint->ai_socktype;

		const int mask = AI_PASSIVE | AI_CANONNAME | AI_NUMERICHOST |
			AI_V4MAPPED | AI_ALL | AI_ADDRCONFIG | AI_NUMERICSERV |
			GLIBC_IDN_FLAGS;
		if ((flags & mask) != flags)
			return EAI_BADFLAGS;
		if ((flags & GLIBC_AI_CANONIDN) && !(flags & AI_CANONNAME))
			return EAI_BADFLAGS;
		idn_flags = flags & GLIBC_IDN_FLAGS;
		flags &= ~GLIBC_IDN_FLAGS;

		switch (family) {
		case AF_INET:
		case AF_INET6:
		case AF_UNSPEC:
			break;
		default:
			return EAI_FAMILY;
		}
	}

	if (flags & AI_ADDRCONFIG) {
		/* Define the "an address is configured" condition for address
		 * families via ability to create a socket for the family plus
		 * routability of the loopback address for the family. */
		static const struct sockaddr_in lo4 = {
			.sin_family = AF_INET, .sin_port = 65535,
			.sin_addr.s_addr = __BYTE_ORDER == __BIG_ENDIAN
				? 0x7f000001 : 0x0100007f
		};
		static const struct sockaddr_in6 lo6 = {
			.sin6_family = AF_INET6, .sin6_port = 65535,
			.sin6_addr = IN6ADDR_LOOPBACK_INIT
		};
		int tf[2] = { AF_INET, AF_INET6 };
		const void *ta[2] = { &lo4, &lo6 };
		socklen_t tl[2] = { sizeof lo4, sizeof lo6 };
		for (i=0; i<2; i++) {
			if (family==tf[1-i]) continue;
			int s = socket(tf[i], SOCK_CLOEXEC|SOCK_DGRAM,
				IPPROTO_UDP);
			if (s>=0) {
				int cs;
				pthread_setcancelstate(
					PTHREAD_CANCEL_DISABLE, &cs);
				int r = connect(s, ta[i], tl[i]);
				int saved_errno = errno;
				pthread_setcancelstate(cs, 0);
				close(s);
				if (!r) continue;
				errno = saved_errno;
			}
			switch (errno) {
			case EADDRNOTAVAIL:
			case EAFNOSUPPORT:
			case EHOSTUNREACH:
			case ENETDOWN:
			case ENETUNREACH:
				break;
			default:
				return EAI_SYSTEM;
			}
			if (family == tf[i]) no_family = 1;
			family = tf[1-i];
		}
	}

	if (host && (idn_flags & GLIBC_AI_IDN)) {
		if (__idna_to_ascii(host, idn_host, sizeof idn_host) < 0)
			return GLIBC_EAI_IDN_ENCODE;
		host = idn_host;
	}

	nservs = __lookup_serv(ports, serv, proto, socktype, flags);
	if (nservs < 0) return nservs;

	naddrs = __lookup_name(addrs, canon, host, family, flags);
	if (naddrs < 0) return naddrs;

	if (no_family) return EAI_NODATA;

	nais = nservs * naddrs;
	if ((idn_flags & GLIBC_AI_CANONIDN) && canon[0]) {
		__idna_to_unicode(canon, idn_canon, sizeof idn_canon);
		memcpy(canon, idn_canon, sizeof canon);
	}
	canon_len = strlen(canon);
	out = calloc(1, nais * sizeof(*out) + canon_len + 1);
	if (!out) return EAI_MEMORY;

	if (canon_len) {
		outcanon = (void *)&out[nais];
		memcpy(outcanon, canon, canon_len+1);
	} else {
		outcanon = 0;
	}

	for (k=i=0; i<naddrs; i++) for (j=0; j<nservs; j++, k++) {
		out[k].slot = k;
		out[k].ai = (struct addrinfo){
			.ai_family = addrs[i].family,
			.ai_socktype = ports[j].socktype,
			.ai_protocol = ports[j].proto,
			.ai_addrlen = addrs[i].family == AF_INET
				? sizeof(struct sockaddr_in)
				: sizeof(struct sockaddr_in6),
			.ai_addr = (void *)&out[k].sa,
			.ai_canonname = outcanon };
		if (k) out[k-1].ai.ai_next = &out[k].ai;
		switch (addrs[i].family) {
		case AF_INET:
			out[k].sa.sin.sin_family = AF_INET;
			out[k].sa.sin.sin_port = htons(ports[j].port);
			memcpy(&out[k].sa.sin.sin_addr, &addrs[i].addr, 4);
			break;
		case AF_INET6:
			out[k].sa.sin6.sin6_family = AF_INET6;
			out[k].sa.sin6.sin6_port = htons(ports[j].port);
			out[k].sa.sin6.sin6_scope_id = addrs[i].scopeid;
			memcpy(&out[k].sa.sin6.sin6_addr, &addrs[i].addr, 16);
			break;			
		}
	}
	out[0].ref = nais;
	*res = &out->ai;
	return 0;
}
