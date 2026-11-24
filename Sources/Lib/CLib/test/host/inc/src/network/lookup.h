/* What glibc_resolv.c takes from musl's src/network/lookup.h, for the
 * host test (glibctest.c answers the two calls). */
#ifndef LOOKUP_H
#define LOOKUP_H
#include <stdint.h>
#define MAXNS 3
struct address {
	int family;
	unsigned scopeid;
	uint8_t addr[16];
	int sortkey;
};
struct resolvconf {
	struct address ns[MAXNS];
	unsigned nns, attempts, ndots;
	unsigned timeout;
};
int __get_resolv_conf(struct resolvconf *, char *, size_t);
int __res_msend_rc(int, const unsigned char *const *, const int *, unsigned char *const *, int *, int,
                   const struct resolvconf *);
#endif
