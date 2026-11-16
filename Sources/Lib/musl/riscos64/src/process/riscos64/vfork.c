/* vfork is fork: OS_Process has no way to share the caller's memory with
 * the child until it execs, and fork's copy on write does what a correct
 * vfork caller needs. */

#define _GNU_SOURCE
#include <unistd.h>

pid_t vfork(void)
{
	return fork();
}
