/* libt_tlsplug.so, for t_dltls: a plug-in whose code reaches its own
 * thread-local data and its dependency's (libt_tlsdep.so) through
 * initial-exec relocations (R_AARCH64_TLS_TPREL64), as Debian's VLC
 * plug-ins reach libgomp's. */
#define IE __attribute__((tls_model("initial-exec")))

extern __thread int dep_value IE;
extern __thread unsigned char dep_zero[96] IE;
int dep_get(void);

static __thread long own_value IE = 7;
static __thread long own_zero[12] IE;

/* In a thread that has not touched them: the initial values, all zero
 * where they should be.  0 if so, else a bit per wrong thing.  Then each
 * is given the thread's own value. */
int plug_check(int tag)
{
	int bad = 0, i;
	if (dep_value != 42) bad |= 1;
	if (dep_get() != 42) bad |= 2;
	for (i = 0; i < 96; i++) if (dep_zero[i]) bad |= 4;
	if (own_value != 7) bad |= 8;
	for (i = 0; i < 12; i++) if (own_zero[i]) bad |= 16;
	dep_value = 1000 + tag;
	dep_zero[tag % 96] = (unsigned char)tag;
	own_value = 2000 + tag;
	own_zero[tag % 12] = tag;
	return bad;
}

/* After every thread has set its own: still this thread's.  0 if so. */
int plug_verify(int tag)
{
	int bad = 0;
	if (dep_value != 1000 + tag || dep_get() != 1000 + tag) bad |= 1;
	if (dep_zero[tag % 96] != (unsigned char)tag) bad |= 2;
	if (own_value != 2000 + tag) bad |= 4;
	if (own_zero[tag % 12] != tag) bad |= 8;
	return bad;
}

/* Where this thread's copy is, to see the threads' copies differ. */
void *plug_where(void)
{
	return &own_value;
}
