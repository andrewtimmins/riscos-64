/* sigismember: as musl's, but a number that is not a signal is EINVAL,
 * which POSIX requires (XSH sigismember, "shall fail"), where musl
 * answers 0 (Open POSIX sigismember 5-1, 16/11/2026). */

#include <errno.h>
#include <signal.h>

int sigismember(const sigset_t *set, int sig)
{
	unsigned s = sig - 1;
	if (s >= _NSIG - 1) {
		errno = EINVAL;
		return -1;
	}
	return !!(set->__bits[s / 8 / sizeof *set->__bits] & 1UL << (s & (8 * sizeof *set->__bits - 1)));
}
