#include <unistd.h>
#include "syscall.h"
#include "libc.h"

/* RiscOS-64: a task's user and group ids are the task's, not each
 * thread's as on Linux, and the kernel changes them for every thread in
 * one step under the task's lock (OS_Process 21, Kernel h.cred), so
 * musl's __synccall round of the threads, and its kill if one thread's
 * call failed after another's had worked, have nothing to do: the one
 * call is the whole change (Doc.Plans.Users, step 1). */
int __setxid(int nr, int id, int eid, int sid)
{
	return __syscall_ret(__syscall(nr, id, eid, sid));
}
