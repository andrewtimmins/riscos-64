/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* CLib's reentrant resolver (riscos64/syscalls/ldso/riscos64/
 * glibc_resolv.c) on the host, with musl's two internal calls answered
 * here (inc/src/network/lookup.h): res_ninit fills glibc's res_state
 * from the configuration, res_nsend asks the state's servers (a caller's
 * own when it sets them), res_nquery maps the answer's code to h_errno,
 * res_nsearch tries the search list in order, and the BIND name checks. */

#define _GNU_SOURCE
#include <arpa/inet.h>
#include <netdb.h>
#include <resolv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef res_ninit
#undef res_nclose
#define __res_ninit t_res_ninit
#define __res_nclose t_res_nclose
#define res_nmkquery t_res_nmkquery
#define res_nsend t_res_nsend
#define res_nquery t_res_nquery
#define res_nquerydomain t_res_nquerydomain
#define res_nsearch t_res_nsearch
#define res_hnok t_res_hnok
#define res_ownok t_res_ownok
#define res_mailok t_res_mailok
#define res_dnok t_res_dnok
#include "../../riscos64/syscalls/ldso/riscos64/glibc_resolv.c"

static int failures;
static void check(int ok, const char *what)
{
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	failures += !ok;
}

int __get_resolv_conf(struct resolvconf *rc, char *search, size_t n)
{
	memset(rc, 0, sizeof *rc);
	rc->ns[0].family = AF_INET6;            /* not representable: skipped */
	rc->ns[1].family = AF_INET;
	inet_pton(AF_INET, "192.168.0.1", rc->ns[1].addr);
	rc->nns = 2;
	rc->attempts = 2;
	rc->timeout = 5;
	rc->ndots = 1;
	if (search)
		snprintf(search, n, " lan example.org");
	return 0;
}

static struct resolvconf last;
static char asked[8][256];
static int nasked, rcode = 3;               /* NXDOMAIN unless the name is wanted */
static const char *wanted = "host.example.org";

int __res_msend_rc(int nq, const unsigned char *const *q, const int *ql, unsigned char *const *a, int *al,
                   int asize, const struct resolvconf *rc)
{
	char name[256];
	(void)nq; (void)asize;
	last = *rc;
	dn_expand(q[0], q[0] + ql[0], q[0] + 12, name, sizeof name);
	if (nasked < 8)
		snprintf(asked[nasked++], 256, "%s", name);
	memcpy(a[0], q[0], ql[0]);
	a[0][2] |= 0x80;
	a[0][3] = !strcmp(name, wanted) ? 0 : rcode;
	a[0][7] = !strcmp(name, wanted);        /* one answer */
	*al = ql[0];
	return 0;
}

int main(void)
{
	struct __res_state st;
	unsigned char ans[512];
	int r;
	check(t_res_ninit(&st) == 0, "res_ninit");
	check(st.nscount == 1 && st.nsaddr_list[0].sin_family == AF_INET &&
	      st.nsaddr_list[0].sin_addr.s_addr == inet_addr("192.168.0.1") && ntohs(st.nsaddr_list[0].sin_port) == 53,
	      "res_ninit: the IPv4 server into nsaddr_list");
	check(st.retrans == 5 && st.retry == 2 && st.ndots == 1 && (st.options & RES_INIT), "res_ninit: timeouts, ndots, RES_INIT");
	check(st.dnsrch[0] && !strcmp(st.dnsrch[0], "lan") && !strcmp(st.dnsrch[1], "example.org") && !st.dnsrch[2],
	      "res_ninit: the search list");

	nasked = 0;
	r = t_res_nsearch(&st, "host", C_IN, T_A, ans, sizeof ans);
	check(r > 12 && nasked == 2 && !strcmp(asked[0], "host.lan") && !strcmp(asked[1], "host.example.org"),
	      "res_nsearch: a short name through the search list, in order");
	nasked = 0;
	r = t_res_nsearch(&st, "host.example.org.", C_IN, T_A, ans, sizeof ans);
	check(r > 12 && nasked == 1, "res_nsearch: a name with a final dot asked as it is");
	h_errno = 0;
	r = t_res_nquery(&st, "missing.example.org", C_IN, T_A, ans, sizeof ans);
	check(r == -1 && h_errno == HOST_NOT_FOUND && st.res_h_errno == HOST_NOT_FOUND, "res_nquery: NXDOMAIN is HOST_NOT_FOUND");
	rcode = 0;
	r = t_res_nquery(&st, "empty.example.org", C_IN, T_A, ans, sizeof ans);
	check(r == -1 && h_errno == NO_DATA, "res_nquery: no answers is NO_DATA");

	st.nsaddr_list[0].sin_addr.s_addr = inet_addr("10.1.2.3");
	st.retry = 4;
	r = t_res_nquerydomain(&st, "host", "example.org", C_IN, T_A, ans, sizeof ans);
	check(r > 12 && last.nns == 1 && !memcmp(last.ns[0].addr, "\x0a\x01\x02\x03", 4) && last.attempts == 4,
	      "res_nsend: the caller's own server and retries");
	r = t_res_nmkquery(&st, QUERY, "x.org", C_IN, T_TXT, 0, 0, 0, ans, sizeof ans);
	check(r > 12 && ans[r - 3] == T_TXT, "res_nmkquery");

	{
		/* The name checks against the host glibc's own. */
		static const char *const names[] = {
			"www.example.org", "a-b.c.", "-ab.org", "ab-.org", "a_b.org", "a..b", ".", "", "*.example.org",
			"a*.org", "*", "john\\\\.doe.example.org", "jo hn.example.org", "_sip._tcp.example.org", "a b.org",
			"x.123", "1.2.3.4", "caf\\xc3\\xa9.org",
		};
		int h = 1, o = 1, m = 1, d = 1;
		for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
			const char *n = names[i];
			if (!t_res_hnok(n) != !res_hnok(n)) { h = 0; printf("     hnok \"%s\": %d\n", n, t_res_hnok(n)); }
			if (!t_res_ownok(n) != !res_ownok(n)) { o = 0; printf("     ownok \"%s\": %d\n", n, t_res_ownok(n)); }
			if (!t_res_mailok(n) != !res_mailok(n)) { m = 0; printf("     mailok \"%s\": %d\n", n, t_res_mailok(n)); }
			if (!t_res_dnok(n) != !res_dnok(n)) { d = 0; printf("     dnok \"%s\": %d\n", n, t_res_dnok(n)); }
		}
		check(h, "res_hnok agrees with glibc's");
		check(o, "res_ownok agrees with glibc's");
		check(m, "res_mailok agrees with glibc's");
		check(d, "res_dnok agrees with glibc's");
	}
	t_res_nclose(&st);
	check(!(st.options & RES_INIT), "res_nclose");
	printf("resolvtest: %d failures\n", failures);
	return failures != 0;
}
