/* musl's src/env/getenv.c for RiscOS-64: the program's environment, then,
 * for a RISC OS name, RISC OS's system variables.
 *
 * 5.30's C library has no environment block: its getenv is OS_ReadVarVal
 * as a string, the buffer grown by 256 bytes while the call says it is too
 * small (Lib.RISC_OSLib c.armsys, getenv); KernelLib's reads the
 * environment first and then the system variables (Sources.Lib.KernelLib
 * c.getenv).  So a RISC OS program's getenv("Choices$Write") or
 * getenv("Wimp$ScrapDir") finds the variable as the desktop has it now,
 * set by !Boot or by the Users module at log-in, whenever the program
 * asks; the kernel puts only the PosixEnv$ variables in a task's
 * environment block (Kernel c.environment, default_environment).
 *
 * A name is looked up among the system variables only if musl found it
 * nowhere in environ and it has a "$" in it, as every RISC OS variable a
 * program reads by name has (Choices$Write, Sys$Year, <App>$Dir): a
 * portable POSIX name (XBD 8.1: letters, digits and "_") never has, so
 * environ alone answers for it, and clearenv, unsetenv and a child's
 * envp mean what POSIX says they do.  Nor one with a wildcard ("*", "#"),
 * which OS_ReadVarVal would match against other names, or a control
 * character or space, which ends a variable's name.
 *
 * The value is returned in a copy kept for the rest of the program and
 * shared by every call that reads the same text, so a pointer one thread
 * was given is never overwritten by another thread's call (5.30's single
 * buffer was, by the next call). */

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "lock.h"
#include "../../riscos/riscos.h"

#define BUFFER_OVERFLOW 0x1E4    /* OS_ReadVarVal's "Buffer overflow" */
#define VALUE_MOST      65536    /* the longest value read */

struct kept {
	struct kept *next;
	char text[];
};

static struct kept *kept;
static volatile int lock[1];

static int riscos_name(const char *name, size_t l)
{
	int dollar = 0;
	for (size_t i = 0; i < l; i++) {
		unsigned char c = name[i];
		if (c <= ' ' || c == 127 || c == '*' || c == '#') return 0;
		if (c == '$') dollar = 1;
	}
	return dollar;
}

/* The value's text in a copy that lasts: an earlier one with the same
 * text, else a new one; NULL if there is no memory. */
static char *keep(const char *text, size_t n)
{
	struct kept *k;

	LOCK(lock);
	for (k = kept; k; k = k->next)
		if (!strncmp(k->text, text, n) && k->text[n] == 0) break;
	if (!k && (k = malloc(sizeof *k + n + 1))) {
		memcpy(k->text, text, n);
		k->text[n] = 0;
		k->next = kept;
		kept = k;
	}
	UNLOCK(lock);
	return k ? k->text : 0;
}

static char *system_variable(const char *name)
{
	size_t size = 256;
	char *buffer, *value;
	long r[10];

	for (;;) {
		if (!(buffer = malloc(size))) return 0;
		__riscos_regs(r);
		r[0] = (long)name;
		r[1] = (long)buffer;
		r[2] = (long)size - 1;
		r[3] = 0;
		r[4] = 3;                /* as a string: a number or macro expanded */
		if (!(__riscos_swi(OS_ReadVarVal | XOS_Bit, r) & RISCOS_V)) break;
		free(buffer);
		if (*(const unsigned *)r[0] != BUFFER_OVERFLOW || size >= VALUE_MOST)
			return 0;        /* not set, or too long to be wanted */
		size += 256;
	}
	value = keep(buffer, (size_t)r[2] < size ? (size_t)r[2] : size - 1);
	free(buffer);
	return value;
}

char *getenv(const char *name)
{
	size_t l = __strchrnul(name, '=') - name;
	if (l && !name[l] && __environ)
		for (char **e = __environ; *e; e++)
			if (!strncmp(name, *e, l) && l[*e] == '=')
				return *e + l+1;
	if (l && !name[l] && riscos_name(name, l))
		return system_variable(name);
	return 0;
}
