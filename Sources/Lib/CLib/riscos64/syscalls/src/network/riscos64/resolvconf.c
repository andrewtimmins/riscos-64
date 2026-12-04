#include "../lookup.h"
#include "stdio_impl.h"
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <netinet/in.h>
#include "../../riscos/riscos.h"

/* RiscOS-64: with no /etc/resolv.conf, the servers and the domain are the
 * Resolver module's own, Inet$Resolvers (addresses separated by spaces,
 * which DHCP or !Internet sets) and Inet$LocalDomain (Sources.Networking.
 * Resolver c.module), and the IPv6 servers in Inet$Resolvers6 (the
 * Internet module's, from router advertisements or DHCPv6), so a program
 * finds names as the desktop does. */
static size_t riscos_var(const char *name, char *to, size_t size)
{
	long r[10];
	__riscos_regs(r);
	r[0] = (long)name; r[1] = (long)to; r[2] = (long)size - 1; r[3] = 0; r[4] = 3;
	if (__riscos_call(OS_ReadVarVal, r) != 0) return 0;
	to[r[2]] = 0;
	return r[2];
}

int __get_resolv_conf(struct resolvconf *conf, char *search, size_t search_sz)
{
	char line[256];
	unsigned char _buf[256];
	FILE *f, _f;
	int nns = 0;

	conf->ndots = 1;
	conf->timeout = 5;
	conf->attempts = 2;
	if (search) *search = 0;

	f = __fopen_rb_ca("/etc/resolv.conf", &_f, _buf, sizeof _buf);
	if (!f) switch (errno) {
	case ENOENT:
	case ENOTDIR:
	case EACCES:
		goto no_resolv_conf;
	default:
		return -1;
	}

	while (fgets(line, sizeof line, f)) {
		char *p, *z;
		if (!strchr(line, '\n') && !feof(f)) {
			/* Ignore lines that get truncated rather than
			 * potentially misinterpreting them. */
			int c;
			do c = getc(f);
			while (c != '\n' && c != EOF);
			continue;
		}
		if (!strncmp(line, "options", 7) && isspace(line[7])) {
			p = strstr(line, "ndots:");
			if (p && isdigit(p[6])) {
				p += 6;
				unsigned long x = strtoul(p, &z, 10);
				if (z != p) conf->ndots = x > 15 ? 15 : x;
			}
			p = strstr(line, "attempts:");
			if (p && isdigit(p[9])) {
				p += 9;
				unsigned long x = strtoul(p, &z, 10);
				if (z != p) conf->attempts = x > 10 ? 10 : x;
			}
			p = strstr(line, "timeout:");
			if (p && (isdigit(p[8]) || p[8]=='.')) {
				p += 8;
				unsigned long x = strtoul(p, &z, 10);
				if (z != p) conf->timeout = x > 60 ? 60 : x;
			}
			continue;
		}
		if (!strncmp(line, "nameserver", 10) && isspace(line[10])) {
			if (nns >= MAXNS) continue;
			for (p=line+11; isspace(*p); p++);
			for (z=p; *z && !isspace(*z); z++);
			*z=0;
			if (__lookup_ipliteral(conf->ns+nns, p, AF_UNSPEC) > 0)
				nns++;
			continue;
		}

		if (!search) continue;
		if ((strncmp(line, "domain", 6) && strncmp(line, "search", 6))
		    || !isspace(line[6]))
			continue;
		for (p=line+7; isspace(*p); p++);
		size_t l = strlen(p);
		/* This can never happen anyway with chosen buffer sizes. */
		if (l >= search_sz) continue;
		memcpy(search, p, l+1);
	}

	__fclose_ca(f);

no_resolv_conf:
	if (!nns) {
		/* Inet$Resolvers (IPv4, DHCP's or !Internet's), then
		 * Inet$Resolvers6 (IPv6: RDNSS or DHCPv6, Doc.Plans.IPv6; a
		 * link-local one carries %ifname, which __lookup_ipliteral
		 * takes), up to MAXNS in all. */
		static const char *const vars[] = { "Inet$Resolvers", "Inet$Resolvers6" };
		int found = 0;
		for (int v = 0; v < 2 && nns < MAXNS; v++) {
			if (!riscos_var(vars[v], line, sizeof line)) continue;
			found = 1;
			char *p = line, *z;
			while (*p && nns < MAXNS) {
				while (*p == ' ' || *p == ',') p++;
				for (z = p; *z && *z != ' ' && *z != ','; z++);
				if (z == p) break;
				char c = *z; *z = 0;
				if (__lookup_ipliteral(conf->ns+nns, p, AF_UNSPEC) > 0) nns++;
				*z = c; p = z;
			}
		}
		if (found && search && !*search && riscos_var("Inet$LocalDomain", line, sizeof line)
		    && strlen(line) < search_sz)
			memcpy(search, line, strlen(line)+1);
	}
	if (!nns) {
		__lookup_ipliteral(conf->ns, "127.0.0.1", AF_UNSPEC);
		nns = 1;
	}

	conf->nns = nns;

	return 0;
}
